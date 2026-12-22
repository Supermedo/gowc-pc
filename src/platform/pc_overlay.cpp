// SuperMedo God of War Collection PC - PC feature: the overlay drawn over each shown frame (see pc_overlay.h).
#include "platform/pc_overlay.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "platform/input_bindings.h"
#include "platform/pc_camera.h"
#include "platform/pc_menu.h"
#include "platform/pc_ui.h"
#include "platform/settings.h"
#include "platform/trophies.h"

namespace gowc::platform::overlay {
namespace {

// (fixed arrays, so adding an icon or showing a frame never allocates)
struct Icon {
    int action;   // -100: a text
    float x0, y0, x1, y1, alpha;
    bool solid;
    float tint[3];   // the game's colour multipliers of the art replaced
    int button_action = -1;
    float text_x = 0, suffix_x = 0;
    bool button_icon_ready = false;
    bool centered = false;
    char text[48];
    char suffix[48];
};
constexpr int kMax = 256;
std::mutex g_lock;
Icon g_building[kMax], g_shown[kMax];
int g_nbuilding = 0, g_nshown = 0;
unsigned g_serial = 0;   // frame_done calls
// (test aid) what the last frame drew: icons, the largest icon's height in pixels
int g_stat_icons = 0, g_stat_maxpx = 0;

// (the RSX thread) the shown frame's icons, copied out of the lock
Icon g_draw[kMax];
int g_ndraw = 0;
// (test aid GOWC_ICONS_CPU=1: the icons drawn as earlier versions did, on the CPU canvas with the synchronous
// cache, for side-by-side shots and timings against the atlas)
const bool g_icons_cpu = [] { const char* e = std::getenv("GOWC_ICONS_CPU"); return e && *e && *e != '0'; }();

void take_shown() {
    std::lock_guard lk(g_lock);
    g_ndraw = g_nshown;
    std::memcpy(g_draw, g_shown, sizeof(Icon) * size_t(g_nshown));
}


// (issue #59) the frame rate counter (settings ShowFPS, F3): the flips of the last half second, as segment digits
// (solid quads: nothing to bake, nothing drawn on the CPU) on a dark box at the picture's top left. Called once a
// flip (icon_quads), so it counts the frames shown.
int fps_quads(int h, Quad* out, int max) {
    using clock = std::chrono::steady_clock;
    static clock::time_point t0 = clock::now();
    static int frames = 0, shown = 0;
    ++frames;
    const double ms = std::chrono::duration<double, std::milli>(clock::now() - t0).count();
    if (ms >= 500.0) {
        shown = int(std::lround(frames * 1000.0 / ms));
        frames = 0;
        t0 = clock::now();
    }
    if (!settings::get(settings::kShowFps) || max <= 0) return 0;
    char digits[8];
    const int nd = std::snprintf(digits, sizeof digits, "%d", std::clamp(shown, 0, 9999));
    // a digit dh high, dh / 2 wide, segments dh / 8 thick; a gap of dh / 4. (issue #79) FPSCounterSize: Large is the
    // first size, Medium and Small 70 % and 50 % of it
    static const float kSize[3] = {0.5f, 0.7f, 1.0f};
    const float scale = kSize[std::clamp(settings::get(settings::kFpsCounterSize), 0, 2)];
    const float dh = std::max(8.0f, std::round(float(h) * 0.028f * scale)), dw = std::round(dh * 0.5f), t = std::max(1.0f, std::round(dh / 8.0f));
    const float gap = std::round(dh * 0.25f), pad = std::round(dh * 0.35f);
    const float x0 = std::round(dh * 0.5f), y0 = std::round(dh * 0.5f);
    int n = 0;
    auto box = [&](float ax, float ay, float bx, float by, float r, float g, float b, float a) {
        if (n >= max) return;
        Quad& q = out[n++];
        q = Quad{};
        q.x0 = ax, q.y0 = ay, q.x1 = bx, q.y1 = by;
        q.r = r, q.g = g, q.b = b, q.a = a;
        q.solid = true;
    };
    box(x0 - pad, y0 - pad, x0 + nd * dw + (nd - 1) * gap + pad, y0 + dh + pad, 0.0f, 0.0f, 0.0f, 0.6f);
    // segments a b c d e f g as bits 0..6
    static const unsigned char kSeg[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    for (int k = 0; k < nd; ++k) {
        const unsigned m = kSeg[digits[k] - '0'];
        const float x = x0 + k * (dw + gap), y = y0, mid = y + std::round((dh - t) * 0.5f);
        const float r = 1.0f, g = 0.92f, b = 0.55f, a = 1.0f;
        if (m & 0x01) box(x, y, x + dw, y + t, r, g, b, a);                        // a
        if (m & 0x02) box(x + dw - t, y, x + dw, mid + t, r, g, b, a);             // b
        if (m & 0x04) box(x + dw - t, mid, x + dw, y + dh, r, g, b, a);            // c
        if (m & 0x08) box(x, y + dh - t, x + dw, y + dh, r, g, b, a);              // d
        if (m & 0x10) box(x, mid, x + t, y + dh, r, g, b, a);                      // e
        if (m & 0x20) box(x, y, x + t, mid + t, r, g, b, a);                       // f
        if (m & 0x40) box(x, mid, x + dw, mid + t, r, g, b, a);                    // g
    }
    return n;
}
}  // namespace

void add_icon(int action, float x0, float y0, float x1, float y1, float alpha, bool solid, float r, float g, float b) {
    alpha *= pc_camera::hud_opacity();   // (issue #111) the prompts with the HUD they sit in
    if (alpha <= 0.004f || x1 <= x0 || y1 <= y0) return;
    if (x1 < 0 || y1 < 0 || x0 > 1 || y0 > 1) return;
    // PC feature: a controller preset makes Circle the menus' Back (platform/pc_camera.h): the Back hints show it
    if (action == bindings::kTriangle && pc_camera::back_is_circle()) action = bindings::kCircle;
    std::lock_guard lk(g_lock);
    if (g_nbuilding >= kMax) return;
    Icon& i = g_building[g_nbuilding++];
    i = {};
    i.action = action;
    i.x0 = x0;
    i.y0 = y0;
    i.x1 = x1;
    i.y1 = y1;
    i.alpha = alpha;
    i.solid = solid;
    i.tint[0] = r;
    i.tint[1] = g;
    i.tint[2] = b;
}

void add_text(const char* s, float x, float y, float cap, float alpha) {
    alpha *= pc_camera::hud_opacity();   // (issue #111)
    if (alpha <= 0.004f || !s) return;
    std::lock_guard lk(g_lock);
    if (g_nbuilding >= kMax) return;
    Icon& i = g_building[g_nbuilding++];
    i = {};
    i.action = -100;
    i.x0 = x;
    i.y0 = y;
    i.x1 = x;
    i.y1 = y + cap;
    i.alpha = alpha;
    std::snprintf(i.text, sizeof i.text, "%s", s);
}

void add_action_text(const char* before, int action, const char* after, float x, float y, float cap, float alpha,
                     bool centered) {
    if (alpha <= 0.004f || !before || !after) return;
    std::lock_guard lk(g_lock);
    if (g_nbuilding >= kMax) return;
    Icon& i = g_building[g_nbuilding++];
    i = {};
    i.action = -100;
    i.x0 = x;
    i.y0 = y;
    i.x1 = x;
    i.y1 = y + cap;
    i.alpha = alpha;
    i.button_action = action;
    i.centered = centered;
    std::snprintf(i.text, sizeof i.text, "%s", before);
    std::snprintf(i.suffix, sizeof i.suffix, "%s", after);
}

unsigned frame_serial() {
    std::lock_guard lk(g_lock);
    return g_serial;
}

void darken_added(float k) {
    std::lock_guard lk(g_lock);
    for (int n = 0; n < g_nbuilding; ++n)
        for (float& t : g_building[n].tint) t *= k;
}

void frame_done() {
    {
        std::lock_guard lk(g_lock);
        std::memcpy(g_shown, g_building, sizeof(Icon) * size_t(g_nbuilding));
        g_nshown = g_nbuilding;
        g_nbuilding = 0;
        ++g_serial;
    }
    // (test aid GOWC_PCMENU_AT=<frame>: the controls screen opens at that shown frame, for scripted shots)
    static const long open_at = [] { const char* e = std::getenv("GOWC_PCMENU_AT"); return e ? std::atol(e) : -1L; }();
    static long frames = 0;
    if (open_at >= 0 && frames++ == open_at) pc_menu::open(pc_menu::kSettings);
}

static_assert(kAtlasPage == ui::atlas::kPage && kAtlasPages == ui::atlas::kMaxPages);
void atlas_uploads(UploadFn fn, void* ctx) { ui::atlas::take_uploads(fn, ctx); }

int icon_quads(int w, int h, Quad* out, int max) {
    take_shown();
    g_stat_icons = g_ndraw;
    g_stat_maxpx = 0;
    if (pc_camera::hud_hidden()) return 0;             // (photo mode: no HUD, no prompts, no frame counter)
    if (pc_menu::is_open() || g_icons_cpu) return fps_quads(h, out, max);   // (the controls screen covers the game and its icons)
    const int set = bindings::icon_set();
    int n = 0;
    for (int k = 0; k < g_ndraw; ++k) {
        Icon& i = g_draw[k];
        if (i.action == -100) {
            i.button_icon_ready = false;
            if (i.button_action < 0) continue;
            const float cap = (i.y1 - i.y0) * h;
            const float prefix_width = ui::text_width(i.text, cap);
            const float gap = cap * 0.2f;
            ui::atlas::Sprite s;
            float scale = 1.0f;
            if (!ui::atlas::find(i.button_action, set, cap, false, s, scale)) continue;
            float icon_width = s.width * scale;
            if (icon_width > cap * 1.65f) {
                ui::atlas::Sprite compact_sprite;
                float compact_scale = 1.0f;
                if (ui::atlas::find(i.button_action, set, cap, true, compact_sprite, compact_scale)) {
                    s = compact_sprite;
                    scale = compact_scale;
                    icon_width = s.width * scale;
                }
            }
            const float suffix_width = ui::text_width(i.suffix, cap);
            const float total_width = prefix_width + gap + icon_width + gap + suffix_width;
            const float text_x = i.centered ? (w - total_width) * 0.5f : i.x0 * w;
            if (n >= max) continue;
            const float cx = text_x + prefix_width + gap + icon_width * 0.5f;
            const float cy = i.y0 * h;
            Quad& q = out[n++];
            q.x0 = cx - s.cx * scale;
            q.y0 = cy - s.cy * scale;
            q.x1 = q.x0 + float(s.w) * scale;
            q.y1 = q.y0 + float(s.h) * scale;
            q.u0 = float(s.x);
            q.v0 = float(s.y);
            q.u1 = float(s.x + s.w);
            q.v1 = float(s.y + s.h);
            q.a = std::clamp(i.alpha, 0.0f, 1.0f);
            q.texels = 1.0f / scale;
            q.page = s.page;
            q.solid = false;
            i.text_x = text_x / w;
            i.suffix_x = (cx + icon_width * 0.5f + gap) / w;
            i.button_icon_ready = true;
            g_stat_maxpx = std::max(g_stat_maxpx, int(cap + 0.5f));
            continue;
        }
        const float bx0 = i.x0 * w, by0 = i.y0 * h, bx1 = i.x1 * w, by1 = i.y1 * h;
        const float bw = bx1 - bx0, bh = by1 - by0;
        float cx = (bx0 + bx1) * 0.5f;
        const float cy = (by0 + by1) * 0.5f;
        // the games' boxes are the 4:3 art stretched to 16:9 (wider than high): the icon keeps its own shape
        const float ih = std::min(bh * 1.22f, bw);
        if (ih < 6.0f || ih > float(h) * 0.3f) continue;   // (a box from a zoom-in / off-screen animation step)
        g_stat_maxpx = std::max(g_stat_maxpx, int(ih + 0.5f));
        // a key cap wider than the box: the compact cap (one button wide, a key-top sign for Space / Enter / ...),
        // and what is still wider grows mostly to the right (the text before it ends at the box)
        ui::atlas::Sprite s;
        float scale = 1.0f;
        if (!ui::atlas::find(i.action, set, ih, false, s, scale)) continue;
        float iw = s.width * scale;
        if (iw > bw * 1.08f) {
            if (!ui::atlas::find(i.action, set, ih, true, s, scale)) continue;
            iw = s.width * scale;
        }
        if (iw > bw) cx += (iw - bw) * 0.3f;
        if (i.solid && n < max) {
            // cover the art underneath (the launcher's picture has its PS icons drawn in)
            Quad& q = out[n++];
            q = Quad{};
            q.x0 = bx0;
            q.y0 = by0;
            q.x1 = bx1;
            q.y1 = by1;
            q.r = q.g = q.b = 0.0f;
            q.a = i.alpha;
            q.solid = true;
        }
        if (n >= max) break;
        Quad& q = out[n++];
        // at its own size on whole pixels, as the CPU blit put it; scaled (a size not baked yet) where it falls
        if (scale == 1.0f) {
            q.x0 = float(std::lround(cx - s.cx));
            q.y0 = float(std::lround(cy - s.cy));
        } else {
            q.x0 = cx - s.cx * scale;
            q.y0 = cy - s.cy * scale;
        }
        q.x1 = q.x0 + float(s.w) * scale;
        q.y1 = q.y0 + float(s.h) * scale;
        q.u0 = float(s.x);
        q.v0 = float(s.y);
        q.u1 = float(s.x + s.w);
        q.v1 = float(s.y + s.h);
        q.r = std::clamp(i.tint[0], 0.0f, 1.0f);
        q.g = std::clamp(i.tint[1], 0.0f, 1.0f);
        q.b = std::clamp(i.tint[2], 0.0f, 1.0f);
        q.a = std::clamp(i.alpha, 0.0f, 1.0f);
        q.texels = 1.0f / scale;
        q.page = s.page;
        q.solid = false;
    }
    return n + fps_quads(h, out + n, max - n);
}

static void draw_all(ui::Canvas& c, bool menu, bool texts, bool photo, bool trophy);

int compose(uint32_t* px, int w, int h, int stride, bool redraw) {
    const bool menu = pc_menu::is_open();
    const bool photo = !menu && pc_camera::overlay_wanted();   // (PC feature: photo mode's help)
    bool texts = false;
    for (int k = 0; k < g_ndraw && !texts; ++k) texts = g_draw[k].action == -100 || g_icons_cpu;
    if (pc_camera::hud_hidden()) texts = false;   // (PC feature: photo mode hides the prompts)
    // (PC feature: trophies.h) a trophy's pop-up (photo mode: not shown, its time runs on)
    const bool trophy = trophies::popup_tick() && !pc_camera::hud_hidden();
    static uint64_t last_sig = 0;
    static bool have_last = false;
    if (!texts && !menu && !photo && !trophy) {
        have_last = false;
        return 0;
    }
    // (issue #28) a first pass draws nothing and only sums up what would be drawn: the same as the last frame's
    // picture, it is not drawn (nor uploaded) again
    uint64_t sig = 0x6a09e667f3bcc908ull ^ (uint64_t(uint32_t(w)) << 32 | uint32_t(h));
    ui::Canvas probe{nullptr, w, h, stride, &sig};
    draw_all(probe, menu, texts, photo, trophy);
    if (have_last && !redraw && sig == last_sig) return 2;
    ui::Canvas c{px, w, h, stride};
    draw_all(c, menu, texts, photo, trophy);
    last_sig = sig;
    have_last = true;
    return 1;
}

static void draw_all(ui::Canvas& c, bool menu, bool texts, bool photo, bool trophy) {
    const int w = c.w, h = c.h;
    ui::clear(c);
    const int set = bindings::icon_set();
    if (!menu && texts)
        for (int k = 0; k < g_ndraw; ++k) {
            const Icon& i = g_draw[k];
            if (i.action == -100) {
                const float x = i.x0 * w, y = i.y0 * h, cap = (i.y1 - i.y0) * h;
                float text_x = x, suffix_x = i.suffix_x * w;
                float icon_cx = 0, icon_width = 0;
                bool compact = false, draw_cpu_icon = false, draw_fallback = false;
                char binding_label[24]{};
                if (i.button_action >= 0) {
                    if (g_icons_cpu) {
                        const float gap = cap * 0.2f;
                        const float prefix_width = ui::text_width(i.text, cap);
                        icon_width = ui::action_icon_width(i.button_action, set, cap);
                        if (icon_width > cap * 1.65f) {
                            compact = true;
                            icon_width = ui::action_icon_width(i.button_action, set, cap, true);
                        }
                        const float suffix_width = ui::text_width(i.suffix, cap);
                        const float total_width = prefix_width + gap + icon_width + gap + suffix_width;
                        text_x = i.centered ? (w - total_width) * 0.5f : x;
                        icon_cx = text_x + prefix_width + gap + icon_width * 0.5f;
                        suffix_x = icon_cx + icon_width * 0.5f + gap;
                        draw_cpu_icon = true;
                    } else if (!i.button_icon_ready) {
                        const float gap = cap * 0.2f;
                        const float prefix_width = ui::text_width(i.text, cap);
                        const char* label = "Cross";
                        const bindings::Binding binding = bindings::get(bindings::Action(i.button_action));
                        if (set == 2) {
                            const uint16_t key = binding.key[0] ? binding.key[0] : binding.key[1];
                            label = key ? bindings::key_name(key) : "Unbound";
                        } else if (set == 1) {
                            label = binding.pad ? bindings::pad_name(binding.pad) : "Unbound";
                        }
                        std::snprintf(binding_label, sizeof binding_label, "%s", label);
                        const float label_width = ui::text_width(binding_label, cap);
                        const float suffix_width = ui::text_width(i.suffix, cap);
                        const float total_width = prefix_width + gap + label_width + gap + suffix_width;
                        text_x = i.centered ? (w - total_width) * 0.5f : x;
                        suffix_x = text_x + prefix_width + gap + label_width + gap;
                        draw_fallback = true;
                    } else {
                        text_x = i.text_x * w;
                    }
                }
                ui::text(c, text_x, y, i.text, cap, ui::kSelected, 0, i.alpha);
                if (draw_cpu_icon)
                    ui::action_icon(c, icon_cx, y, cap, i.button_action, set, i.alpha, compact);
                if (draw_fallback)
                    ui::text(c, text_x + ui::text_width(i.text, cap) + cap * 0.2f, y, binding_label, cap,
                             ui::kSelected, 0, i.alpha);
                if (i.button_action >= 0)
                    ui::text(c, suffix_x, y, i.suffix, cap, ui::kSelected, 0, i.alpha);
                continue;
            }
            if (!g_icons_cpu) continue;
            // (GOWC_ICONS_CPU: the earlier drawing, unchanged)
            const float bx0 = i.x0 * w, by0 = i.y0 * h, bx1 = i.x1 * w, by1 = i.y1 * h;
            const float bw = bx1 - bx0, bh = by1 - by0;
            float cx = (bx0 + bx1) * 0.5f;
            const float cy = (by0 + by1) * 0.5f;
            const float ih = std::min(bh * 1.22f, bw);
            if (ih < 6.0f || ih > float(h) * 0.3f) continue;
            g_stat_maxpx = std::max(g_stat_maxpx, int(ih + 0.5f));
            bool compact = false;
            float iw = ui::action_icon_width(i.action, set, ih);
            if (iw > bw * 1.08f) {
                compact = true;
                iw = ui::action_icon_width(i.action, set, ih, true);
            }
            if (iw > bw) cx += (iw - bw) * 0.3f;
            if (i.solid) ui::fill(c, bx0, by0, bx1, by1, ui::Rgba{0.0f, 0.0f, 0.0f, i.alpha});
            ui::action_icon(c, cx, cy, ih, i.action, set, i.alpha, compact, i.tint);
        }
    if (menu) pc_menu::draw(c);
    if (photo) pc_camera::draw(c);
    if (trophy) trophies::draw_popup(c);   // (PC feature: a trophy unlocked, over everything)
}

// (test aid) GOWC_FRAMETIME=<file>: one line per shown frame, "<frame> <ms since the last> <overlay ms>
// <icons> <largest icon px>", for frame-time checks around the button prompts (work/k4/ft.py reads it)
void frame_timing(double overlay_ms) {
    static FILE* f = [] {
        const char* e = std::getenv("GOWC_FRAMETIME");
        FILE* fp = e && *e ? std::fopen(e, "w") : nullptr;
        if (fp) std::setvbuf(fp, nullptr, _IOFBF, 1 << 16);
        return fp;
    }();
    if (!f) return;
    static auto last = std::chrono::steady_clock::now();
    static unsigned long n = 0;
    const auto now = std::chrono::steady_clock::now();
    const double dt = std::chrono::duration<double, std::milli>(now - last).count();
    last = now;
    std::fprintf(f, "%lu %.3f %.3f %d %d\n", ++n, dt, overlay_ms, g_stat_icons, g_stat_maxpx);
    if (n % 30 == 0) std::fflush(f);
}

}  // namespace gowc::platform::overlay
