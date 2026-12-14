// SuperMedo God of War Collection PC - PC feature: the controls screen (see pc_menu.h).
#include "platform/pc_menu.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "platform/rsx/upscale.h"
#include "platform/settings.h"

namespace gowc::platform::pc_menu {
namespace {

namespace bd = gowc::platform::bindings;
namespace st = gowc::platform::settings;
namespace ups = gowc::rsx::ups;

// the list: 0 the icon set, 1..3 the upscaler (PC: DLSS / FSR), 4..8 the camera and the right stick's layout (PC
// feature: pc_camera.h), the PS3
// inputs, then the controls key, reset, close
constexpr int kIconRow = 0, kUpsRow = 1, kUpsModeRow = 2, kSharpRow = 3, kFovRow = 4, kDistRow = 5, kNudgeRow = 6,
              kPhotoRow = 7, kStickRow = 8, kFirstAction = 9, kKeyRow = kFirstAction + bd::kActionCount,
              kResetRow = kKeyRow + 1, kCloseRow = kResetRow + 1, kRows = kCloseRow + 1;
constexpr int kVisible = 11;   // list lines shown at once

// (PC) the upscaler rows offer only what this PC can use; they apply at once (settings.ini Upscaler,
// UpscaleMode, Sharpness)
int ups_shown() { const int u = st::get(st::kUpscaler); return ups::available(u) ? u : 0; }
void ups_step(int row, int dir) {
    if (row == kUpsRow) {
        int u = ups_shown();
        for (int i = 0; i < 3; ++i) { u = (u + dir + 3) % 3; if (ups::available(u)) break; }
        st::set(st::kUpscaler, u);
    } else if (row == kUpsModeRow) {
        if (ups_shown()) st::set(st::kUpscaleMode, (st::get(st::kUpscaleMode) + dir + 5) % 5);
    } else if (row == kSharpRow) {
        st::set(st::kSharpness, (st::get(st::kSharpness) + dir + 11) % 11);
    }
}

// (PC feature) the camera rows: field of view and distance in steps of 5 %, the nudge and photo mode on / off;
// they apply at once (settings.ini CameraFov, CameraDistance, CameraNudge, PhotoMode, StickLayout)
st::Key cam_key(int row) {
    return row == kFovRow    ? st::kCameraFov
         : row == kDistRow   ? st::kCameraDistance
         : row == kNudgeRow  ? st::kCameraNudge
         : row == kPhotoRow  ? st::kPhotoMode
                             : st::kStickLayout;
}
void cam_step(int row, int dir) {
    const st::Key k = cam_key(row);
    if (row == kFovRow || row == kDistRow) st::set(k, st::get(k) + dir * 5);   // (clamped to the setting's range)
    else st::set(k, st::get(k) ? 0 : 1);
}

struct State {
    bool open = false;
    int sel = kFirstAction, col = 0, top = 0;
    int capture = 0;          // 0 none, 1 a key for (sel, col), 2 a controller input for sel, 3 the controls key
    bool armed = false;       // capture: everything was let go since it started
    int capture_frames = 0;
    bool reset_ask = false;
    int guard = 0;            // after closing: frames the game still sees an idle pad (until all is let go)
};
std::mutex g_lock;
State g;

const char* const kIconModes[4] = {"Auto", "Xbox", "Keyboard", "PlayStation"};

bool any_key_down() {
    for (int vk = 8; vk < 0xff; ++vk)
        if (vk > 6 && (GetAsyncKeyState(vk) & 0x8000)) return true;
    return false;
}
bool any_pad_down(const bd::RawPad* p) {
    if (!p) return false;
    for (uint8_t i = 1; i < bd::kPadInputCount; ++i)
        if (bd::pad_value(*p, i) > 0.3f) return true;
    return false;
}

struct Nav { bool up, down, left, right, ok, back, clear, menu; };

Nav read_nav(const bd::RawPad* p, bool focused) {
    Nav n{};
    auto k = [&](int vk) { return focused && (GetAsyncKeyState(vk) & 0x8000) != 0; };
    n.up = k(VK_UP);
    n.down = k(VK_DOWN);
    n.left = k(VK_LEFT);
    n.right = k(VK_RIGHT);
    n.ok = k(VK_RETURN) || k(VK_SPACE);
    n.back = k(VK_ESCAPE);
    n.clear = k(VK_DELETE);
    n.menu = k(bd::menu_key());
    if (p) {
        n.up |= bd::pad_value(*p, bd::kPadUp) > 0.5f || bd::pad_value(*p, bd::kPadLsUp) > 0.6f;
        n.down |= bd::pad_value(*p, bd::kPadDown) > 0.5f || bd::pad_value(*p, bd::kPadLsDown) > 0.6f;
        n.left |= bd::pad_value(*p, bd::kPadLeft) > 0.5f || bd::pad_value(*p, bd::kPadLsLeft) > 0.6f;
        n.right |= bd::pad_value(*p, bd::kPadRight) > 0.5f || bd::pad_value(*p, bd::kPadLsRight) > 0.6f;
        n.ok |= bd::pad_value(*p, bd::kPadA) > 0.5f;
        n.back |= bd::pad_value(*p, bd::kPadB) > 0.5f;
        n.clear |= bd::pad_value(*p, bd::kPadY) > 0.5f;
    }
    return n;
}

// edges, with repeat for up / down / left / right while held
struct Edges {
    Nav was{};
    int held[4] = {};
    Nav step(const Nav& n) {
        Nav e{};
        const bool now[4] = {n.up, n.down, n.left, n.right};
        bool* out[4] = {&e.up, &e.down, &e.left, &e.right};
        for (int i = 0; i < 4; ++i) {
            if (now[i]) {
                ++held[i];
                *out[i] = held[i] == 1 || (held[i] > 18 && held[i] % 5 == 0);
            } else {
                held[i] = 0;
            }
        }
        e.ok = n.ok && !was.ok;
        e.back = n.back && !was.back;
        e.clear = n.clear && !was.clear;
        e.menu = n.menu && !was.menu;
        was = n;
        return e;
    }
} g_edges;

void keep_visible() {
    if (g.sel < g.top) g.top = g.sel;
    if (g.sel >= g.top + kVisible) g.top = g.sel - kVisible + 1;
}

void close_menu() {
    g.open = false;
    g.capture = 0;
    g.reset_ask = false;
    g.guard = 1;
}

// a key bound by the capture: the generic Shift / Ctrl / Alt codes are left for their left / right ones
int captured_key() {
    for (int vk = 8; vk < 0xff; ++vk) {
        if (vk == VK_ESCAPE || vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN) continue;
        if (GetAsyncKeyState(vk) & 0x8000) return vk;
    }
    return 0;
}

void run(const bd::RawPad* p, bool focused) {
    const Nav raw = read_nav(p, focused);
    if (g.capture) {
        ++g.capture_frames;
        const bool anything = (focused && any_key_down()) || any_pad_down(p);
        if (!g.armed) {
            if (!anything) g.armed = true;
            g_edges.step(raw);
            return;
        }
        if (focused && (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {   // cancel
            g.capture = 0;
            g_edges.step(raw);
            return;
        }
        if (g.capture == 1 || g.capture == 3) {
            const int vk = focused ? captured_key() : 0;
            if (vk) {
                if (g.capture == 3) {
                    bd::set_menu_key(uint16_t(vk));
                } else {
                    const bd::Action a = bd::Action(g.sel - kFirstAction);
                    bd::Binding b = bd::get(a);
                    b.key[g.col] = uint16_t(vk);
                    if (b.key[1 - g.col] == vk) b.key[1 - g.col] = 0;
                    bd::set(a, b);
                }
                g.capture = 0;
            }
        } else if (p) {
            for (uint8_t i = 1; i < bd::kPadInputCount; ++i)
                if (bd::pad_value(*p, i) > 0.6f) {
                    const bd::Action a = bd::Action(g.sel - kFirstAction);
                    bd::Binding b = bd::get(a);
                    b.pad = i;
                    bd::set(a, b);
                    g.capture = 0;
                    break;
                }
        }
        if (g.capture_frames > 60 * 8) g.capture = 0;   // nothing pressed for 8 s: given up
        g_edges.was = raw;                              // the press that bound is not also a menu press
        return;
    }
    const Nav e = g_edges.step(raw);
    if (e.back || e.menu) {
        if (g.reset_ask) g.reset_ask = false;
        else close_menu();
        return;
    }
    if (e.up) g.sel = (g.sel + kRows - 1) % kRows, g.reset_ask = false;
    if (e.down) g.sel = (g.sel + 1) % kRows, g.reset_ask = false;
    const bool action_row = g.sel >= kFirstAction && g.sel < kKeyRow;
    if (g.sel == kIconRow && (e.left || e.right)) {
        bd::set_icon_mode((bd::icon_mode() + (e.right ? 1 : 3)) % 4);
    } else if (g.sel >= kUpsRow && g.sel <= kSharpRow && (e.left || e.right)) {
        ups_step(g.sel, e.right ? 1 : -1);
    } else if (g.sel >= kFovRow && g.sel <= kStickRow && (e.left || e.right)) {
        cam_step(g.sel, e.right ? 1 : -1);
    } else if (action_row) {
        if (e.left) g.col = (g.col + 2) % 3;
        if (e.right) g.col = (g.col + 1) % 3;
    }
    if (e.clear && action_row) {
        const bd::Action a = bd::Action(g.sel - kFirstAction);
        bd::Binding b = bd::get(a);
        if (g.col < 2) b.key[g.col] = 0;
        else b.pad = bd::kPadNone;
        bd::set(a, b);
    }
    if (e.ok) {
        if (g.sel == kIconRow) {
            bd::set_icon_mode((bd::icon_mode() + 1) % 4);
        } else if (g.sel >= kUpsRow && g.sel <= kSharpRow) {
            ups_step(g.sel, 1);
        } else if (g.sel == kNudgeRow || g.sel == kPhotoRow || g.sel == kStickRow) {
            cam_step(g.sel, 1);
        } else if (action_row) {
            g.capture = g.col < 2 ? 1 : 2;
            g.armed = false;
            g.capture_frames = 0;
        } else if (g.sel == kKeyRow) {
            g.capture = 3;
            g.armed = false;
            g.capture_frames = 0;
        } else if (g.sel == kResetRow) {
            if (g.reset_ask) {
                bd::reset_defaults();
                bd::set_icon_mode(0);
                for (int r = kFovRow; r <= kStickRow; ++r) st::set(cam_key(r), r <= kDistRow ? 100 : 0);   // (PC feature)
                g.reset_ask = false;
            } else {
                g.reset_ask = true;
            }
        } else if (g.sel == kCloseRow) {
            close_menu();
            return;
        }
    }
    keep_visible();
}

}  // namespace

void open() {
    std::lock_guard lk(g_lock);
    if (g.open) return;
    g.open = true;
    g.capture = 0;
    g.reset_ask = false;
    g_edges = Edges{};
    g_edges.was.ok = g_edges.was.back = g_edges.was.menu = true;   // the press that opened it is not a menu press
    keep_visible();
}

bool is_open() {
    std::lock_guard lk(g_lock);
    return g.open;
}

bool poll(const bd::RawPad* pad, bool focused) {
    static bool menu_was = false;
    const bool menu_now = focused && (GetAsyncKeyState(bd::menu_key()) & 0x8000) != 0;
    const bool menu_edge = menu_now && !menu_was;
    menu_was = menu_now;
    std::unique_lock lk(g_lock);
    if (!g.open) {
        if (g.guard) {   // just closed: idle until everything is let go
            if ((focused && any_key_down()) || any_pad_down(pad)) return true;
            g.guard = 0;
        }
        if (!menu_edge) return false;
        lk.unlock();
        open();
        return true;
    }
    run(pad, focused);
    return true;
}

void draw(ui::Canvas& c) {
    State s;
    {
        std::lock_guard lk(g_lock);
        if (!g.open) return;
        s = g;
    }
    using namespace ui;
    const float k = float(c.h) / 720.0f;
    const float cx = float(c.w) * 0.5f;
    // the game behind is darkened
    fill(c, 0, 0, float(c.w), float(c.h), Rgba{0, 0, 0, 0.55f});
    const float x0 = cx - 470 * k, x1 = cx + 470 * k, y0 = 34 * k, y1 = 690 * k;
    panel(c, x0, y0, x1, y1);
    text(c, cx, 78 * k, "Controls", 34 * k, kTitle, 1);
    rule(c, x0 + 60 * k, x1 - 60 * k, 108 * k);

    const int set = bd::icon_set();
    const float row_h = 41 * k;
    const float list_y = 182 * k;
    const float c_name = x0 + 60 * k, c_k1 = cx + 40 * k, c_k2 = cx + 190 * k, c_pad = cx + 345 * k;
    text(c, c_k1, 146 * k, "Key", 17 * k, kDim, 1);
    text(c, c_k2, 146 * k, "Key 2", 17 * k, kDim, 1);
    text(c, c_pad, 146 * k, "Controller", 17 * k, kDim, 1);

    for (int line = 0; line < kVisible; ++line) {
        const int row = s.top + line;
        if (row >= kRows) break;
        const float y = list_y + line * row_h;
        const bool selr = row == s.sel;
        if (selr) {
            // the selected row: a faint gold band
            fill(c, x0 + 30 * k, y - row_h * 0.46f, x1 - 30 * k, y + row_h * 0.46f, Rgba{0.86f, 0.68f, 0.34f, 0.10f});
        }
        const TextStyle ts = selr ? kSelected : kItem;
        if (row == kIconRow) {
            text(c, c_name, y, "Button icons", 22 * k, ts, 0);
            char v[48];
            std::snprintf(v, sizeof v, "<  %s  >", kIconModes[bd::icon_mode()]);
            text(c, c_k2, y, v, 22 * k, selr ? kSelected : kGold, 1);
        } else if (row >= kUpsRow && row <= kSharpRow) {   // (PC) DLSS / FSR
            static const char* const kUps[3] = {"Off", "NVIDIA DLSS", "AMD FSR"};
            static const char* const kModes[5] = {"", "Quality", "Balanced", "Performance", "Ultra Performance"};
            const int u = ups_shown(), m = st::get(st::kUpscaleMode);
            const bool none = !ups::available(ups::kDLSS) && !ups::available(ups::kFSR);
            const float wn = text(c, c_name, y, row == kUpsRow ? "Upscaler" : row == kUpsModeRow ? "Upscaler mode" : "Sharpness",
                                  22 * k, row == kUpsRow || u ? ts : kDim, 0);
            char v[48];
            if (row == kUpsRow && none) std::snprintf(v, sizeof v, "Not available");
            else if (row == kUpsRow) std::snprintf(v, sizeof v, "<  %s  >", kUps[u]);
            else if (!u) std::snprintf(v, sizeof v, "-");
            else if (row == kUpsModeRow) std::snprintf(v, sizeof v, "<  %s  >", m ? kModes[m] : u == ups::kDLSS ? "DLAA" : "Native AA");
            else std::snprintf(v, sizeof v, "<  %d  >", st::get(st::kSharpness));
            text(c, c_k2, y, v, 22 * k, (!u && row != kUpsRow) || none ? kDim : selr ? kSelected : kGold, 1);
            // (the note after the row's name: under Controller it ran into "<  NVIDIA DLSS  >")
            if (row == kUpsRow && !none) text(c, c_name + wn + 14 * k, y, "applies at once", 14 * k, kDim, 0);
        } else if (row >= kFovRow && row <= kStickRow) {   // (PC feature) the camera and the right stick
            static const char* const kNames[5] = {"Field of view", "Camera distance", "Camera nudge", "Photo mode",
                                                  "Right stick"};
            const bool modern = st::get(st::kStickLayout) != 0;
            const char* const notes[5] = {"gameplay camera", "gameplay camera",
                                          modern ? "on with Modern right stick" : "hold R3, right stick",
                                          "tap R3 or F2 in play",
                                          modern ? "camera; roll: L1 + left stick" : "rolls, as on PS3"};
            const st::Key key = cam_key(row);
            const int v = st::get(key);
            const float wn = text(c, c_name, y, kNames[row - kFovRow], 22 * k, ts, 0);
            text(c, c_name + wn + 14 * k, y, notes[row - kFovRow], 14 * k, kDim, 0);
            char val[48];
            if (row <= kDistRow) std::snprintf(val, sizeof val, v == 100 ? "<  %d%% (game)  >" : "<  %d%%  >", v);
            else if (row == kStickRow) std::snprintf(val, sizeof val, "<  %s  >", v ? "Modern" : "Classic");
            else std::snprintf(val, sizeof val, "<  %s  >", v ? "On" : "Off");
            text(c, c_k2 + 60 * k, y, val, 22 * k, selr ? kSelected : kGold, 1);
        } else if (row < kKeyRow) {
            const bd::Action a = bd::Action(row - kFirstAction);
            const bd::Binding b = bd::get(a);
            text(c, c_name, y, bd::action_name(a), 22 * k, ts, 0);
            const float ih = 32 * k;
            for (int col = 0; col < 3; ++col) {
                const float x = col == 0 ? c_k1 : col == 1 ? c_k2 : c_pad;
                const bool cell = selr && s.col == col;
                if (cell && s.capture) {
                    text(c, x, y, col < 2 ? "Press a key" : "Press a button", 15 * k, kSelected, 1);
                    continue;
                }
                if (col < 2) {
                    if (b.key[col]) key_icon(c, x, y, ih, bd::key_name(b.key[col]));
                    else text(c, x, y, "-", 20 * k, kDim, 1);
                } else {
                    // (a stick button bound to L3 / R3 shows as the pressed-in stick: pc_icons.cpp 0xfe / 0xff)
                    const uint8_t pin = (a == bd::kL3 && b.pad == bd::kPadLS) ? 0xfe
                                      : (a == bd::kR3 && b.pad == bd::kPadRS) ? 0xff : b.pad;
                    if (b.pad) pad_icon(c, x, y, ih, pin);
                    else text(c, x, y, "-", 20 * k, kDim, 1);
                }
                if (cell) {
                    // the selected cell: a gold frame
                    const float hw = 62 * k, hh = row_h * 0.47f;
                    fill(c, x - hw, y - hh, x + hw, y - hh + 2 * k, Rgba{0.95f, 0.78f, 0.38f, 1});
                    fill(c, x - hw, y + hh - 2 * k, x + hw, y + hh, Rgba{0.95f, 0.78f, 0.38f, 1});
                    fill(c, x - hw, y - hh, x - hw + 2 * k, y + hh, Rgba{0.95f, 0.78f, 0.38f, 1});
                    fill(c, x + hw - 2 * k, y - hh, x + hw, y + hh, Rgba{0.95f, 0.78f, 0.38f, 1});
                }
            }
        } else if (row == kKeyRow) {
            text(c, c_name, y, "Open this screen", 22 * k, ts, 0);
            if (s.capture == 3) text(c, c_k2, y, "Press a key", 15 * k, kSelected, 1);
            else key_icon(c, c_k2, y, 32 * k, bd::key_name(bd::menu_key()));
        } else if (row == kResetRow) {
            text(c, c_name, y, s.reset_ask ? "Reset to defaults? Press again" : "Reset to defaults", 22 * k, ts, 0);
        } else {
            text(c, c_name, y, "Close", 22 * k, ts, 0);
        }
    }
    // the scroll position
    if (kRows > kVisible) {
        const float sx = x1 - 34 * k, sy0 = list_y - row_h * 0.5f, sy1 = list_y + (kVisible - 0.5f) * row_h;
        fill(c, sx - 1 * k, sy0, sx + 1 * k, sy1, Rgba{0.55f, 0.42f, 0.2f, 0.6f});
        const float a = sy0 + (sy1 - sy0) * float(s.top) / kRows, b = sy0 + (sy1 - sy0) * float(s.top + kVisible) / kRows;
        fill(c, sx - 3 * k, a, sx + 3 * k, b, Rgba{0.95f, 0.78f, 0.38f, 0.9f});
    }
    rule(c, x0 + 60 * k, x1 - 60 * k, 640 * k);
    // the hints, with the icons of the set in use
    const float hy = 664 * k, ih = 26 * k;
    float x = x0 + 70 * k;
    auto hint = [&](uint8_t padin, const char* key, const char* what) {
        if (set == 2) {
            const float w = key_icon_width(key, ih);
            key_icon(c, x + w * 0.5f, hy, ih, key);
            x += w + 8 * k;
        } else {
            pad_icon(c, x + ih * 0.5f, hy, ih, padin);
            x += ih + 8 * k;
        }
        x += text(c, x, hy, what, 16 * k, kTitle, 0) + 28 * k;
    };
    hint(bd::kPadA, "Enter", s.capture ? "Waiting" : "Change");
    hint(bd::kPadY, "Del", "Clear");
    hint(bd::kPadB, "Esc", s.capture ? "Cancel (Esc)" : "Back");
    text(c, x1 - 70 * k, hy, "Saved in settings.ini", 14 * k, kDim, 2);
}

}  // namespace gowc::platform::pc_menu
