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
#include "platform/pc_menu.h"
#include "platform/pc_ui.h"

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

}  // namespace

void add_icon(int action, float x0, float y0, float x1, float y1, float alpha, bool solid, float r, float g, float b) {
    if (alpha <= 0.004f || x1 <= x0 || y1 <= y0) return;
    if (x1 < 0 || y1 < 0 || x0 > 1 || y0 > 1) return;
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
    if (open_at >= 0 && frames++ == open_at) pc_menu::open();
}

static_assert(kAtlasPage == ui::atlas::kPage && kAtlasPages == ui::atlas::kMaxPages);
void atlas_uploads(UploadFn fn, void* ctx) { ui::atlas::take_uploads(fn, ctx); }

int icon_quads(int w, int h, Quad* out, int max) {
    take_shown();
    g_stat_icons = g_ndraw;
    g_stat_maxpx = 0;
    if (pc_menu::is_open() || g_icons_cpu) return 0;   // (the controls screen covers the game and its icons)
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
    return n;
}

bool compose(uint32_t* px, int w, int h, int stride) {
    const bool menu = pc_menu::is_open();
    bool texts = false;
    for (int k = 0; k < g_ndraw && !texts; ++k) texts = g_draw[k].action == -100 || g_icons_cpu;
    if (!texts && !menu) return false;
    ui::Canvas c{px, w, h, stride};
    ui::clear(c);
    const int set = bindings::icon_set();
    if (!menu)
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
    return true;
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
