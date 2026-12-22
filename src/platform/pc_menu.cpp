// SuperMedo God of War Collection PC - PC feature: the controls screen (see pc_menu.h).
#include "platform/pc_menu.h"

#ifdef _WIN32
#include <windows.h>
#else
#include "platform/linux_compat.h"
static inline short GetAsyncKeyState(int) { return 0; }
#endif

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>
#include <vector>

#include "platform/pc_assist.h"
#include "platform/rsx/upscale.h"
#include "platform/settings.h"
#include "platform/trophies.h"
#include "platform/window.h"

namespace gowc::platform::pc_menu {
namespace {

namespace bd = gowc::platform::bindings;
namespace st = gowc::platform::settings;
namespace ups = gowc::rsx::ups;
using Clock = std::chrono::steady_clock;
constexpr auto kGuardMax = std::chrono::seconds(1);   // (issue #80) the close guard's longest (poll)

// the list: 0 the icon set, 1..3 the upscaler (PC: DLSS / FSR), 4..5 the camera (PC feature: pc_camera.h; the right
// stick's layout and photo mode are on the games' own Controller Display screen), 6..15 the display and game
// settings (PC feature, k20: what the other launcher's Game Settings page offered, here instead), the PS3
// inputs, then the controls key, reset, close
constexpr int kIconRow = 0, kUpsRow = 1, kUpsModeRow = 2, kDlssRow = 3, kSharpRow = 4, kFovRow = 5, kDistRow = 6,
              kDispRow = 7, kWinRow = 8, kResRow = 9, kVsyncRow = 10, kFpsRow = 11, kMaxFpsRow = 12, kAaRow = 13,
              kTexRow = 14, kVibRow = 15, kAudioRow = 16, kFpsShowRow = 17, kHudRow = 18, kCursorRow = 19, kChimeRow = 20,
              kQteRow = 21, kHpRow = 22, kMpRow = 23, kRageRow = 24, kOrbRow = 25, kWideRow = 26, kCostumeRow = 27, kFirstAction = 28, kKeyRow = kFirstAction + bd::kActionCount,
              kResetRow = kKeyRow + 1, kCloseRow = kResetRow + 1, kExtraRow = kCloseRow + 1, kExtraMax = 4,
              kTrophyRow = kExtraRow + kExtraMax, kRows = kTrophyRow + 1;
constexpr int kVisible = 11;   // list lines shown at once
constexpr int kTrophyVisible = 7;   // (PC feature: trophies) trophies shown at once on the Trophies page
using Mode = pc_menu::Mode;
constexpr Mode kModeSettings = pc_menu::kSettings, kModeBindings = pc_menu::kBindings, kModeTrophies = pc_menu::kTrophies;

// (PC) the upscaler rows offer only what this PC can use; they apply at once (settings.ini Upscaler,
// UpscaleMode, Sharpness)
// (PC feature) the program's own rows (pc_menu.h add_extra_row): row kExtraRow + i is g_extra[i]
ExtraRow g_extra[kExtraMax];
int g_extra_count = 0;
bool extra_row(int row) { return row >= kExtraRow && row < kExtraRow + g_extra_count; }

int ups_shown() { const int u = st::get(st::kUpscaler); return ups::available(u) ? u : 0; }
void ups_step(int row, int dir) {
    if (row == kUpsRow) {
        int u = ups_shown();
        for (int i = 0; i < 3; ++i) { u = (u + dir + 3) % 3; if (ups::available(u)) break; }
        st::set(st::kUpscaler, u);
    } else if (row == kUpsModeRow) {
        if (ups_shown()) st::set(st::kUpscaleMode, (st::get(st::kUpscaleMode) + dir + 5) % 5);
    } else if (row == kDlssRow) {   // (PC test feature) the DLSS model: only while DLSS is the upscaler
        if (ups_shown() == ups::kDLSS) st::set(st::kDlssModel, (st::get(st::kDlssModel) + dir + 4) % 4);
    } else if (row == kSharpRow) {
        st::set(st::kSharpness, (st::get(st::kSharpness) + dir + 11) % 11);
    }
}

// (PC feature) the camera rows: field of view and distance in steps of 5 %, applied at once (settings.ini CameraFov,
// CameraDistance)
st::Key cam_key(int row) { return row == kFovRow ? st::kCameraFov : st::kCameraDistance; }
void cam_step(int row, int dir) { st::set(cam_key(row), st::get(cam_key(row)) + dir * 5); }   // (clamped to the range)

// (PC feature, k20) the display and game rows (settings.ini Fullscreen, WindowWidth / WindowHeight, RenderScale /
// RenderHeight, VSync, UnlockedFPS, MaxFPS, AntiAliasing, TextureFilter, Vibration, BackgroundAudio). They apply at
// once; the texture filter only to the samplers the renderer makes from then on (all of them at the next start).
bool game_row(int row) { return row >= kDispRow && row <= kCostumeRow; }
struct WinSize { int w, h; };
constexpr WinSize kSizes[] = {{1280, 720}, {1280, 800}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {3840, 2160}};
constexpr int kSizeCount = int(sizeof kSizes / sizeof kSizes[0]);
constexpr int kMaxFpsSteps[] = {0, 60, 90, 120, 144, 165, 240};   // 0: the monitor's refresh rate
constexpr int kMaxFpsCount = int(sizeof kMaxFpsSteps / sizeof kMaxFpsSteps[0]);
constexpr int kResLines[] = {720, 1080, 1440, 2160};   // RenderScale 1, RenderHeight 1080, RenderScale 2, 3
constexpr int kResCount = 4;

int nearest_size() {
    const long long a = 1LL * st::get(st::kWindowWidth) * st::get(st::kWindowHeight);
    int best = 0;
    for (int i = 1; i < kSizeCount; ++i)
        if (std::llabs(1LL * kSizes[i].w * kSizes[i].h - a) < std::llabs(1LL * kSizes[best].w * kSizes[best].h - a)) best = i;
    return best;
}
int max_fps_index() {
    const int v = st::get(st::kMaxFps);
    int best = 0;
    for (int i = 1; i < kMaxFpsCount; ++i)
        if (std::abs(kMaxFpsSteps[i] - v) < std::abs(kMaxFpsSteps[best] - v)) best = i;
    return best;
}
int res_lines() { const int h = st::get(st::kRenderHeight); return h ? h : 720 * st::get(st::kRenderScale); }
int res_index() {
    const int lines = res_lines();
    int best = 0;
    for (int i = 1; i < kResCount; ++i)
        if (std::abs(kResLines[i] - lines) < std::abs(kResLines[best] - lines)) best = i;
    return best;
}
void res_set(int i) {
    if (kResLines[i] == 1080) {   // (issue #51) 1080p is RenderHeight; the window goes to 1920x1080 as RenderScale's do
        st::set(st::kRenderHeight, 1080);
        window::set_window_size(1920, 1080);
    } else {
        st::set(st::kRenderHeight, 0);
        st::set(st::kRenderScale, kResLines[i] / 720);
    }
}
void toggle(st::Key k) { st::set(k, st::get(k) ? 0 : 1); }
// win_idx: the size picked while the screen is open (the window may come out smaller, fitted to the screen)
void game_step(int row, int dir, int& win_idx) {
    switch (row) {
    case kDispRow: toggle(st::kFullscreen); break;
    case kWinRow:
        if (win_idx < 0) win_idx = nearest_size();
        win_idx = (win_idx + dir + kSizeCount) % kSizeCount;
        window::set_window_size(uint32_t(kSizes[win_idx].w), uint32_t(kSizes[win_idx].h));
        break;
    case kResRow:   // (a resolution sizes the window too: the Window size row shows the window's own size again)
        res_set((res_index() + dir + kResCount) % kResCount);
        win_idx = -1;
        break;
    case kVsyncRow: toggle(st::kVSync); break;
    case kFpsRow: toggle(st::kUnlockedFps); break;
    case kMaxFpsRow: st::set(st::kMaxFps, kMaxFpsSteps[(max_fps_index() + dir + kMaxFpsCount) % kMaxFpsCount]); break;
    case kAaRow: toggle(st::kAntiAliasing); break;
    case kTexRow: st::set(st::kTextureFilter, (st::get(st::kTextureFilter) + dir + 3) % 3); break;
    case kVibRow: {   // (PC feature) one row: Off, then the strengths (Vibration on)
        const int cur = st::get(st::kVibration) ? 1 + st::get(st::kVibrationStrength) : 0, next = (cur + dir + 5) % 5;
        st::set(st::kVibration, next ? 1 : 0);
        if (next) st::set(st::kVibrationStrength, next - 1);
        break;
    }
    case kAudioRow: toggle(st::kBackgroundAudio); break;
    case kFpsShowRow: {   // (issue #79) one row: Off, then the counter's sizes (ShowFPS on; F3 still turns it on / off)
        const int cur = st::get(st::kShowFps) ? 1 + st::get(st::kFpsCounterSize) : 0, next = (cur + dir + 4) % 4;
        st::set(st::kShowFps, next ? 1 : 0);
        if (next) st::set(st::kFpsCounterSize, next - 1);
        break;
    }
    case kHudRow: st::set(st::kHudOpacity, ((st::get(st::kHudOpacity) / 10 + dir + 11) % 11) * 10); break;   // (issue #111)
    case kCursorRow: toggle(st::kHideCursor); break;   // (issue #106)
    case kChimeRow: toggle(st::kTrophySound); break;   // (issue #97)
    case kQteRow: toggle(st::kAutoQte); break;         // (request #11)
    case kHpRow: toggle(st::kCheatHealth); break;      // (request #13) the cheats
    case kMpRow: toggle(st::kCheatMagic); break;
    case kRageRow: toggle(st::kCheatRage); break;
    case kOrbRow: st::set(st::kOrbMultiplier, (st::get(st::kOrbMultiplier) + dir + 4) % 4); break;
    case kWideRow: toggle(st::kWideScreen); break;     // (requests #31 #48 #116)
    case kCostumeRow: {                                // (request #87)
        const int n = platform::pc_assist::costume_count() + 1;
        st::set(st::kCostume, (std::clamp(st::get(st::kCostume), 0, n - 1) + dir + n) % n);
        break;
    }
    default: break;
    }
}

// (PC feature) the two screens the list makes: PC Settings (F1 and the Options lists' "PC Settings" row: the upscaler and
// the camera) and Bindings (the Controls page's Select, the launcher's CONTROLS: the icons, every PS3 input's keys and
// controller input, the PC Settings key)
std::vector<int> rows_of(int mode) {
    std::vector<int> r;
    if (mode == kModeSettings) {
        // (k20) display first, then the picture, the frame rate, the camera, the rest
        for (int i : {kDispRow, kWinRow, kWideRow, kResRow, kUpsRow, kUpsModeRow, kDlssRow, kSharpRow, kAaRow, kTexRow, kVsyncRow, kFpsRow,
                      kMaxFpsRow, kFpsShowRow, kFovRow, kDistRow, kHudRow, kQteRow, kCostumeRow, kHpRow, kMpRow, kRageRow, kOrbRow, kVibRow, kAudioRow,
                      kChimeRow, kCursorRow})
            r.push_back(i);
        if (trophies::loaded()) r.push_back(kTrophyRow);   // (PC feature: the game's trophies, once its set is read)
        for (int i = 0; i < g_extra_count; ++i)
            if (!g_extra[i].last) r.push_back(kExtraRow + i);
    } else {
        r.push_back(kIconRow);
        for (int i = kFirstAction; i <= kKeyRow; ++i) r.push_back(i);
    }
    r.push_back(kResetRow);
    r.push_back(kCloseRow);
    if (mode == kModeSettings)
        for (int i = 0; i < g_extra_count; ++i)
            if (g_extra[i].last) r.push_back(kExtraRow + i);
    return r;
}
int index_of(const std::vector<int>& r, int row) {
    for (int i = 0; i < int(r.size()); ++i)
        if (r[i] == row) return i;
    return 0;
}

struct State {
    bool open = false;
    int mode = kModeSettings;
    int sel = kFirstAction, col = 0, top = 0;
    int capture = 0;          // 0 none, 1 a key for (sel, col), 2 a controller input for sel, 3 the controls key
    bool armed = false;       // capture: everything was let go since it started
    Clock::time_point capture_start;   // (when a binding capture began)
    int ask = -1;             // the row showing its "press again" question (Reset to defaults, an extra row's ask)
    int guard = 0;            // after closing: frames the game still sees an idle pad (until all is let go)
    Clock::time_point guard_start;   // (issue #80) when the guard began: it ends after kGuardMax at the latest
    int win_idx = -1;         // (k20) the window size picked on the Window size row since the screen opened
    int tsel = 0, ttop = 0;   // (PC feature) the Trophies page: the trophy selected, the first one shown
    // (PC feature) one-time modal pop-up when trying to change experimental camera/FOV settings
    bool exp_popup = false;
    int exp_sel = 0;          // 0 I Understand, 1 Cancel
    int exp_row = -1;         // pending row (kFovRow / kDistRow)
    int exp_dir = 0;          // -1 left, +1 right, 0 wrap-step (Enter/Cross)
};
std::mutex g_lock;
State g;

const char* const kIconModes[4] = {"Auto", "Xbox", "Keyboard", "PlayStation"};

bool any_key_down(bool focused) {
    for (int vk = 1; vk < 0xff; ++vk)
        if (vk != 3 && (vk <= 6 || vk >= 8) && bd::key_down(uint16_t(vk), focused)) return true;   // (3: Cancel, 7: none)
    return false;
}
bool any_pad_down(const bd::RawPad* p) {
    if (!p) return false;
    for (uint8_t i = 1; i < bd::kPadInputCount; ++i)
        if (bd::pad_value(*p, i) > 0.3f) return true;
    return false;
}

// (PC feature) the controller's way to PC Settings and its Exit rows, beside the menu key (F1): Select + Start held
// together (Back + Start, View + Menu, Share/Create + Options). Fixed, not a binding, so no binding can take it away
bool pad_combo(const bd::RawPad* p) {
    return p && bd::pad_value(*p, bd::kPadView) > 0.5f && bd::pad_value(*p, bd::kPadMenu) > 0.5f;
}

struct Nav { bool up, down, left, right, ok, back, clear, menu; };

Nav read_nav(const bd::RawPad* p, bool focused) {
    Nav n{};
    auto k = [&](int vk) { return bd::key_down(uint16_t(vk), focused); };
    n.up = k(VK_UP);
    n.down = k(VK_DOWN);
    n.left = k(VK_LEFT);
    n.right = k(VK_RIGHT);
    n.ok = k(VK_RETURN) || k(VK_SPACE);
    n.back = k(VK_ESCAPE);
    n.clear = k(VK_DELETE);
    n.menu = k(bd::menu_key()) || pad_combo(p);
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

// edges, with repeat for up / down / left / right while held. (issue #72) The repeat goes by real time, not by reads:
// the menu is read once a frame, so counted reads repeated 3x faster at 180 FPS than at 60 (and fast even there)
constexpr auto kRepeatDelay = std::chrono::milliseconds(400);   // held this long before the first repeat
constexpr auto kRepeatEvery = std::chrono::milliseconds(125);   // then a step this often
struct Edges {
    Nav was{};
    bool held[4] = {};
    Clock::time_point next[4];
    Nav step(const Nav& n) {
        Nav e{};
        const Clock::time_point t = Clock::now();
        const bool now[4] = {n.up, n.down, n.left, n.right};
        bool* out[4] = {&e.up, &e.down, &e.left, &e.right};
        for (int i = 0; i < 4; ++i) {
            if (!now[i]) {
                held[i] = false;
            } else if (!held[i]) {   // the press: one step at once
                held[i] = true;
                *out[i] = true;
                next[i] = t + kRepeatDelay;
            } else if (t >= next[i]) {
                *out[i] = true;
                next[i] = t + kRepeatEvery;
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
    const int i = index_of(rows_of(g.mode), g.sel);
    if (i < g.top) g.top = i;
    if (i >= g.top + kVisible) g.top = i - kVisible + 1;
}
void move_sel(int dir) {
    const std::vector<int> r = rows_of(g.mode);
    g.sel = r[(index_of(r, g.sel) + dir + int(r.size())) % int(r.size())];
}

void close_menu() {
    g.open = false;
    g.capture = 0;
    g.ask = -1;
    g.exp_popup = false;
    g.exp_row = -1;
    g.exp_dir = 0;
    g.guard = 1;
    g.guard_start = Clock::now();
}

bool exp_row(int row) { return row == kFovRow || row == kDistRow || row == kWideRow; }

void apply_exp_row(int row, int dir) {
    if (row == kWideRow) {
        toggle(st::kWideScreen);
    } else if (dir != 0) {
        cam_step(row, dir);
    } else {
        const st::Key k = cam_key(row);
        const int hi = row == kFovRow ? 150 : 130, lo = row == kFovRow ? 75 : 80;
        const int cur = st::get(k);
        st::set(k, cur + 5 > hi ? lo : cur + 5);
    }
}

void request_exp_change(int row, int dir) {
    if (st::get(st::kExperimentalWarned)) {
        apply_exp_row(row, dir);
        return;
    }
    g.exp_popup = true;
    g.exp_sel = 0;
    g.exp_row = row;
    g.exp_dir = dir;
}

// a key bound by the capture: the generic Shift / Ctrl / Alt codes are left for their left / right ones. `mouse`:
// the mouse buttons and wheel count too (requests #8 #76: an action's keys, not the PC Settings key)
int captured_key(bool focused, bool mouse) {
    if (mouse)
        for (int vk : {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2})
            if (bd::key_down(uint16_t(vk), focused)) return vk;
    for (int vk = 8; vk < 0xff; ++vk) {
        if (vk == VK_ESCAPE || vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN) continue;
        if (!mouse && (vk == bd::kVkWheelUp || vk == bd::kVkWheelDown)) continue;
        if (bd::key_down(uint16_t(vk), focused)) return vk;
    }
    return 0;
}

void run(const bd::RawPad* p, bool focused) {
    const Nav raw = read_nav(p, focused);
    if (g.capture) {
        const bool anything = any_key_down(focused) || any_pad_down(p);
        if (!g.armed) {
            if (!anything) g.armed = true;
            g_edges.step(raw);
            return;
        }
        if (bd::key_down(VK_ESCAPE, focused)) {   // cancel
            g.capture = 0;
            g_edges.step(raw);
            return;
        }
        if (g.capture == 1 || g.capture == 3) {
            const int vk = captured_key(focused, g.capture == 1);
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
        if (Clock::now() - g.capture_start > std::chrono::seconds(8)) g.capture = 0;   // nothing pressed for 8 s: given up
        g_edges.was = raw;                              // the press that bound is not also a menu press
        return;
    }
    const Nav e = g_edges.step(raw);
    if (g.exp_popup) {
        if (e.left || e.right || e.up || e.down) g.exp_sel = 1 - g.exp_sel;
        if (e.back || e.menu) {
            g.exp_popup = false;
            return;
        }
        if (e.ok) {
            if (g.exp_sel == 0 && exp_row(g.exp_row)) {
                st::set(st::kExperimentalWarned, 1);
                apply_exp_row(g.exp_row, g.exp_dir);
            }
            g.exp_popup = false;
        }
        return;
    }
    if (g.mode == kModeTrophies) {   // (PC feature) the trophy list: up / down (left / right a page), Back to PC Settings
        const int n = trophies::count();
        if (e.menu) {
            close_menu();
            return;
        }
        if (e.back) {
            g.mode = kModeSettings;
            g.sel = kTrophyRow;
            keep_visible();
            return;
        }
        if (n > 0) {
            if (e.up) g.tsel = (g.tsel + n - 1) % n;
            if (e.down) g.tsel = (g.tsel + 1) % n;
            if (e.left) g.tsel = std::max(0, g.tsel - kTrophyVisible);
            if (e.right) g.tsel = std::min(n - 1, g.tsel + kTrophyVisible);
            if (g.tsel < g.ttop) g.ttop = g.tsel;
            if (g.tsel >= g.ttop + kTrophyVisible) g.ttop = g.tsel - kTrophyVisible + 1;
        }
        return;
    }
    if (g.sel == kTrophyRow && (e.ok || e.right)) {   // (PC feature) opens the Trophies page
        g.mode = kModeTrophies;
        g.tsel = g.ttop = 0;
        g.ask = -1;
        return;
    }
    if (e.back || e.menu) {
        if (g.ask >= 0) g.ask = -1;
        else close_menu();
        return;
    }
    if (e.up) move_sel(-1), g.ask = -1;
    if (e.down) move_sel(1), g.ask = -1;
    const bool action_row = g.sel >= kFirstAction && g.sel < kKeyRow;
    if (g.sel == kIconRow && (e.left || e.right)) {
        bd::set_icon_mode((bd::icon_mode() + (e.right ? 1 : 3)) % 4);
    } else if (g.sel >= kUpsRow && g.sel <= kSharpRow && (e.left || e.right)) {
        ups_step(g.sel, e.right ? 1 : -1);
    } else if (exp_row(g.sel) && (e.left || e.right)) {
        request_exp_change(g.sel, e.right ? 1 : -1);
    } else if (game_row(g.sel) && (e.left || e.right)) {
        game_step(g.sel, e.right ? 1 : -1, g.win_idx);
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
        } else if (exp_row(g.sel)) {   // (PC feature: Enter/Cross steps experimental camera/aspect rows too)
            request_exp_change(g.sel, 0);
        } else if (game_row(g.sel)) {
            game_step(g.sel, 1, g.win_idx);
        } else if (action_row) {
            g.capture = g.col < 2 ? 1 : 2;
            g.armed = false;
            g.capture_start = Clock::now();
        } else if (g.sel == kKeyRow) {
            g.capture = 3;
            g.armed = false;
            g.capture_start = Clock::now();
        } else if (g.sel == kResetRow) {
            if (g.ask == kResetRow) {
                if (g.mode == kModeBindings) {
                    bd::reset_defaults();
                    bd::set_icon_mode(0);
                } else {
                    for (int r = kFovRow; r <= kDistRow; ++r) st::set(cam_key(r), 100);   // (PC feature)
                    // (k20) every other row of the screen too, the window size and fullscreen last
                    for (st::Key key : {st::kUpscaler, st::kUpscaleMode, st::kDlssModel, st::kSharpness, st::kRenderHeight,
                                        st::kRenderScale, st::kVSync, st::kUnlockedFps, st::kMaxFps,
                                        st::kAntiAliasing, st::kTextureFilter, st::kVibration, st::kVibrationStrength, st::kBackgroundAudio,
                                        st::kShowFps, st::kFpsCounterSize, st::kHudOpacity, st::kHideCursor, st::kTrophySound, st::kAutoQte,
                                        st::kCheatHealth, st::kCheatMagic, st::kCheatRage, st::kOrbMultiplier,
                                        st::kWideScreen, st::kCostume, st::kExperimentalWarned,
                                        st::kFullscreen})
                        st::set(key, st::default_value(key));
                    window::set_window_size(uint32_t(st::default_value(st::kWindowWidth)),
                                            uint32_t(st::default_value(st::kWindowHeight)));
                    g.win_idx = -1;
                }
                g.ask = -1;
            } else {
                g.ask = kResetRow;
            }
        } else if (g.sel == kCloseRow) {
            close_menu();
            return;
        } else if (extra_row(g.sel)) {
            const ExtraRow& x = g_extra[g.sel - kExtraRow];
            if (x.ask && g.ask != g.sel) {
                g.ask = g.sel;
            } else {
                g.ask = -1;
                if (x.press) x.press();
            }
        }
    }
    keep_visible();
}

}  // namespace

int resolution_step() { return res_index(); }
void set_resolution_step(int step) {
    if (step >= 0 && step < kResCount) res_set(step);
}

void add_extra_row(const ExtraRow& row) {
    std::lock_guard lk(g_lock);
    if (g_extra_count < kExtraMax) g_extra[g_extra_count++] = row;
}

void open(Mode mode) {
    std::lock_guard lk(g_lock);
    if (g.open) return;
    g.open = true;
    g.mode = mode;
    g.sel = mode == kModeBindings ? kFirstAction : mode == kModeTrophies ? kTrophyRow : rows_of(mode).front();
    g.top = 0;
    g.tsel = g.ttop = 0;
    g.win_idx = -1;
    g.capture = 0;
    g.ask = -1;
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
    const bool menu_now = bd::key_down(bd::menu_key(), focused) || pad_combo(pad);
    const bool menu_edge = menu_now && !menu_was;
    menu_was = menu_now;
    std::unique_lock lk(g_lock);
    if (!g.open) {
        if (g.guard) {   // just closed: idle until everything is let go
            // (issue #80, as PR #83 by LuPauloz) at most kGuardMax: an input that never reads let go (a stick or
            // trigger resting past 0.3, a key some device holds; input_bindings.cpp ignores keys never seen up)
            // must not keep the game's input idle for good
            if (Clock::now() - g.guard_start < kGuardMax && (any_key_down(focused) || any_pad_down(pad))) return true;
            g.guard = 0;
        }
        if (!menu_edge) return false;
        lk.unlock();
        open(kModeSettings);
        return true;
    }
    run(pad, focused);
    return true;
}

// (PC feature: trophies.h) the Trophies page: the game's trophies from its own trophy pack, each with its icon (grey
// while locked), name, description, grade and the day it was unlocked; a hidden one stays hidden until unlocked
static void draw_trophies(ui::Canvas& c, const State& s) {
    using namespace ui;
    const float k = float(c.h) / 720.0f, cx = float(c.w) * 0.5f;
    fill(c, 0, 0, float(c.w), float(c.h), Rgba{0, 0, 0, 0.55f});
    const float x0 = cx - 470 * k, x1 = cx + 470 * k, y0 = 34 * k, y1 = 690 * k;
    panel(c, x0, y0, x1, y1);
    text(c, cx, 78 * k, "Trophies", 34 * k, kTitle, 1);
    rule(c, x0 + 60 * k, x1 - 60 * k, 108 * k);
    const int n = trophies::count(), got = trophies::unlocked_count();
    text(c, x0 + 60 * k, 134 * k, trophies::set_title(), 17 * k, kGold, 0);
    char prog[64];
    std::snprintf(prog, sizeof prog, "%d of %d unlocked  (%d%%)", got, n, n ? got * 100 / n : 0);
    text(c, x1 - 60 * k, 134 * k, prog, 17 * k, kTitle, 2);
    const float bx0 = x0 + 60 * k, bx1 = x1 - 60 * k, by = 156 * k;
    fill(c, bx0, by - 2 * k, bx1, by + 2 * k, Rgba{0.22f, 0.16f, 0.08f, 0.9f});
    if (n && got) fill(c, bx0, by - 2 * k, bx0 + (bx1 - bx0) * float(got) / float(n), by + 2 * k, Rgba{0.95f, 0.78f, 0.38f, 1.0f});

    const float row_h = 62 * k, list_y = 198 * k;   // (row centres)
    const float ih = 50 * k, ix = x0 + 56 * k, tx = ix + ih + 18 * k, gx = x1 - 186 * k;
    for (int line = 0; line < kTrophyVisible; ++line) {
        const int i = s.ttop + line;
        trophies::Info t;
        if (i >= n || !trophies::info(i, t)) break;
        const float y = list_y + float(line) * row_h, iy = y - ih * 0.5f;
        const bool selr = i == s.tsel, secret = t.hidden && !t.unlocked;
        if (selr) fill(c, x0 + 30 * k, y - row_h * 0.47f, x1 - 30 * k, y + row_h * 0.47f, Rgba{0.86f, 0.68f, 0.34f, 0.10f});
        // the icon in a frame of its grade's colour (dark while locked)
        Rgba frame = trophies::grade_colour(t.grade);
        if (!t.unlocked) frame = Rgba{0.30f, 0.24f, 0.16f, 1.0f};
        fill(c, ix - 2 * k, iy - 2 * k, ix + ih + 2 * k, iy + ih + 2 * k, frame);
        fill(c, ix, iy, ix + ih, iy + ih, Rgba{0.05f, 0.03f, 0.02f, 1.0f});
        if (secret) text(c, ix + ih * 0.5f, y, "?", 26 * k, kDim, 1);
        else if (t.icon) image(c, ix, iy, ix + ih, iy + ih, t.icon, t.icon_w, t.icon_h, t.unlocked ? 1.0f : 0.5f,
                               uint64_t(t.id) + 1, t.unlocked ? 0.0f : 1.0f);
        // the name and description (smaller letters when one would run into the grade)
        const char* name = secret ? "Hidden trophy" : t.name;
        const char* detail = secret ? "Unlock it to see what it is" : t.detail;
        const float room = gx - 24 * k - tx;
        float npx = 19 * k, dpx = 13 * k;
        if (const float w = text_width(name, npx); w > room) npx *= room / w;
        if (const float w = text_width(detail, dpx); w > room) dpx *= room / w;
        text(c, tx, y - 11 * k, name, npx, selr ? kSelected : t.unlocked ? kTitle : kDim, 0);
        text(c, tx, y + 13 * k, detail, dpx, kDim, 0);
        // the grade, and the day it was unlocked
        trophies::grade_gem(c, gx + 6 * k, y - 11 * k, 6 * k, t.grade, t.unlocked ? 1.0f : 0.45f);
        text(c, gx + 20 * k, y - 11 * k, trophies::grade_name(t.grade), 15 * k, t.unlocked ? kGold : kDim, 0);
        char when[32] = "Locked";
        if (t.unlocked) {
            std::snprintf(when, sizeof when, "Unlocked");
            if (t.time > 0) {
                const std::time_t tt = std::time_t(t.time);
                std::tm tm{};
#ifdef _WIN32
                localtime_s(&tm, &tt);
#else
                localtime_r(&tt, &tm);
#endif
                std::strftime(when, sizeof when, "%Y-%m-%d", &tm);
            }
        }
        text(c, gx + 20 * k, y + 13 * k, when, 12 * k, kDim, 0);
    }
    if (n == 0) text(c, cx, 360 * k, "No trophies: the game copy has no trophy pack", 18 * k, kDim, 1);
    // the scroll position
    if (n > kTrophyVisible) {
        const float sx = x1 - 34 * k, sy0 = list_y - row_h * 0.5f, sy1 = list_y + (kTrophyVisible - 0.5f) * row_h;
        fill(c, sx - 1 * k, sy0, sx + 1 * k, sy1, Rgba{0.55f, 0.42f, 0.2f, 0.6f});
        const float a = sy0 + (sy1 - sy0) * float(s.ttop) / float(n), b = sy0 + (sy1 - sy0) * float(s.ttop + kTrophyVisible) / float(n);
        fill(c, sx - 3 * k, a, sx + 3 * k, b, Rgba{0.95f, 0.78f, 0.38f, 0.9f});
    }
    rule(c, x0 + 60 * k, x1 - 60 * k, y1 - 50 * k);
    const float hy = y1 - 26 * k, hih = 26 * k;
    float x = x0 + 70 * k;
    if (bd::icon_set() == 2) {
        const float w = key_icon_width("Esc", hih);
        key_icon(c, x + w * 0.5f, hy, hih, "Esc");
        x += w + 8 * k;
    } else {
        pad_icon(c, x + hih * 0.5f, hy, hih, bd::kPadB);
        x += hih + 8 * k;
    }
    text(c, x, hy, "Back", 16 * k, kTitle, 0);
    text(c, x1 - 70 * k, hy, "Kept in userdata/trophies", 14 * k, kDim, 2);
}

void draw(ui::Canvas& c) {
    State s;
    {
        std::lock_guard lk(g_lock);
        if (!g.open) return;
        s = g;
    }
    using namespace ui;
    if (s.mode == kModeTrophies) {
        draw_trophies(c, s);
        return;
    }
    const float k = float(c.h) / 720.0f;
    const float cx = float(c.w) * 0.5f;
    // the game behind is darkened
    fill(c, 0, 0, float(c.w), float(c.h), Rgba{0, 0, 0, 0.55f});
    const std::vector<int> rows = rows_of(s.mode);
    const bool binds = s.mode == kModeBindings;
    // (the panel as tall as its rows: the bindings fill the screen, PC Settings' few rows a shorter one)
    const int shown = std::min(int(rows.size()), kVisible);
    const float x0 = cx - 470 * k, x1 = cx + 470 * k, y0 = 34 * k, y1 = binds ? 690 * k : (182 + shown * 41 + 70) * k;
    panel(c, x0, y0, x1, y1);
    text(c, cx, 78 * k, binds ? "Bindings" : "PC Settings", 34 * k, kTitle, 1);
    rule(c, x0 + 60 * k, x1 - 60 * k, 108 * k);

    const int set = bd::icon_set();
    const float row_h = 41 * k;
    const float list_y = 182 * k;
    const float c_name = x0 + 60 * k, c_k1 = cx + 40 * k, c_k2 = cx + 190 * k, c_pad = cx + 345 * k;
    if (binds) {
        text(c, c_k1, 146 * k, "Key", 17 * k, kDim, 1);
        text(c, c_k2, 146 * k, "Key 2", 17 * k, kDim, 1);
        text(c, c_pad, 146 * k, "Controller", 17 * k, kDim, 1);
    }

    for (int line = 0; line < kVisible; ++line) {
        const int at = s.top + line;
        if (at >= int(rows.size())) break;
        const int row = rows[at];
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
            // (PC test feature) the DLSS model row: the NGX preset (Auto: the DLSS DLL's own); "-" unless DLSS is on
            static const char* const kModels[4] = {"Auto", "DLSS 4 (K)", "DLSS 4.5 (M)", "DLSS 4.5 (L)"};
            const bool off = row == kDlssRow ? u != ups::kDLSS : !u;
            const float wn = text(c, c_name, y, row == kUpsRow ? "Upscaler" : row == kUpsModeRow ? "Upscaler mode" : row == kDlssRow ? "DLSS model" : "Sharpness",
                                  22 * k, row == kUpsRow || !off ? ts : kDim, 0);
            char v[48];
            if (row == kUpsRow && none) std::snprintf(v, sizeof v, "Not available");
            else if (row == kUpsRow) std::snprintf(v, sizeof v, "<  %s  >", kUps[u]);
            else if (off) std::snprintf(v, sizeof v, "-");
            else if (row == kUpsModeRow) std::snprintf(v, sizeof v, "<  %s  >", m ? kModes[m] : u == ups::kDLSS ? "DLAA" : "Native AA");
            else if (row == kDlssRow) std::snprintf(v, sizeof v, "<  %s  >", kModels[std::clamp(st::get(st::kDlssModel), 0, 3)]);
            else std::snprintf(v, sizeof v, "<  %d  >", st::get(st::kSharpness));
            text(c, c_k2, y, v, 22 * k, (off && row != kUpsRow) || none ? kDim : selr ? kSelected : kGold, 1);
            // (the note after the row's name: under Controller it ran into "<  NVIDIA DLSS  >")
            if (row == kUpsRow && !none) text(c, c_name + wn + 14 * k, y, "applies at once", 14 * k, kDim, 0);
        } else if (game_row(row)) {   // (PC feature, k20) the display and game rows
            static const char* const kNames[] = {"Display mode", "Window size", "Resolution", "VSync", "Frame rate",
                                                 "Max FPS", "Anti-aliasing", "Texture filtering", "Vibration",
                                                 "Background audio", "FPS counter", "HUD opacity", "Mouse pointer",
                                                 "Trophy sound", "Auto QTE", "Infinite health", "Infinite magic",
                                                 "Infinite rage", "Red orbs", "Aspect ratio", "New game costume"};
            static const char* const kTex[3] = {"Game's own", "8x", "16x"};   // (anisotropic)
            const bool ups_on = ups_shown() != 0, unlocked = st::fps_unlocked(), full = st::get(st::kFullscreen) != 0;
            // (dim: the row does nothing now. Resolution and anti-aliasing with an upscaler on, Max FPS at 60, the
            // window size in fullscreen; they can still be set)
            const bool dim = ((row == kResRow || row == kAaRow) && ups_on) || (row == kMaxFpsRow && !unlocked) ||
                             (row == kWinRow && full);
            const float wn = text(c, c_name, y, kNames[row - kDispRow], 22 * k, dim ? kDim : ts, 0);
            char v[64];
            switch (row) {
            case kDispRow: std::snprintf(v, sizeof v, "<  %s  >", full ? "Fullscreen" : "Windowed"); break;
            case kWinRow: {
                const int w = s.win_idx >= 0 ? kSizes[s.win_idx].w : st::get(st::kWindowWidth);
                const int h = s.win_idx >= 0 ? kSizes[s.win_idx].h : st::get(st::kWindowHeight);
                std::snprintf(v, sizeof v, "<  %d x %d  >", w, h);
                break;
            }
            case kResRow: std::snprintf(v, sizeof v, "<  %dp  >", res_lines()); break;
            case kVsyncRow: std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kVSync) ? "On" : "Off"); break;
            case kFpsRow: std::snprintf(v, sizeof v, "<  %s  >", unlocked ? "Unlocked" : "60 FPS"); break;
            case kMaxFpsRow: {
                const int m = st::get(st::kMaxFps);
                if (m) std::snprintf(v, sizeof v, "<  %d FPS  >", m);
                else std::snprintf(v, sizeof v, "<  Refresh rate  >");
                break;
            }
            case kAaRow: std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kAntiAliasing) ? "FXAA" : "Game's own"); break;
            case kTexRow: std::snprintf(v, sizeof v, "<  %s  >", kTex[std::clamp(st::get(st::kTextureFilter), 0, 2)]); break;
            case kVibRow: {
                static const char* const kVib[4] = {"Light", "Original", "Strong", "Max"};
                std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kVibration) ? kVib[std::clamp(st::get(st::kVibrationStrength), 0, 3)] : "Off");
                break;
            }
            case kFpsShowRow: {
                static const char* const kFpsSize[3] = {"Small", "Medium", "Large"};
                std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kShowFps) ? kFpsSize[std::clamp(st::get(st::kFpsCounterSize), 0, 2)] : "Off");
                break;
            }
            case kHudRow: {
                const int o = st::get(st::kHudOpacity);
                std::snprintf(v, sizeof v, o >= 100 ? "<  %d%% (game)  >" : "<  %d%%  >", o);
                break;
            }
            case kCursorRow: std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kHideCursor) ? "Hidden when still" : "Always shown"); break;
            case kChimeRow: std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kTrophySound) ? "On" : "Off"); break;
            case kQteRow: std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kAutoQte) ? "On" : "Off"); break;
            case kHpRow: std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kCheatHealth) ? "On" : "Off"); break;
            case kMpRow: std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kCheatMagic) ? "On" : "Off"); break;
            case kRageRow: std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kCheatRage) ? "On" : "Off"); break;
            case kCostumeRow:
                if (const int c = platform::pc_assist::costume()) std::snprintf(v, sizeof v, "<  Costume %d  >", c);
                else std::snprintf(v, sizeof v, "<  Game's choice  >");
                break;
            case kWideRow: std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kWideScreen) ? "Fill the screen" : "16:9 (game)"); break;
            case kOrbRow: {
                static const char* const kTimes[4] = {"x1 (game)", "x2", "x5", "x10"};
                std::snprintf(v, sizeof v, "<  %s  >", kTimes[std::clamp(st::get(st::kOrbMultiplier), 0, 3)]);
                break;
            }
            default: std::snprintf(v, sizeof v, "<  %s  >", st::get(st::kBackgroundAudio) ? "On" : "Muted"); break;
            }
            text(c, c_k2 + 60 * k, y, v, 22 * k, dim ? kDim : selr ? kSelected : kGold, 1);
            const char* note = row == kResRow && ups_on ? "upscaler on"
                             : row == kTexRow                ? "anisotropic, next start"
                             : row == kFpsShowRow            ? "F3"
                             : row == kHudRow                ? "in play"
                             : row == kQteRow                ? "button prompts done for you"
                             : row >= kHpRow && row <= kOrbRow ? "cheat"
                             : row == kWideRow               ? "wide screens, experimental"
                             : row == kCostumeRow            ? "any mode, its effects stay"
                             : nullptr;
            if (note) text(c, c_name + wn + 14 * k, y, note, 14 * k, kDim, 0);
        } else if (row >= kFovRow && row <= kDistRow) {   // (PC feature) the camera
            const int v = st::get(cam_key(row));
            const float wn = text(c, c_name, y, row == kFovRow ? "Field of view" : "Camera distance", 22 * k, ts, 0);
            text(c, c_name + wn + 14 * k, y, "experimental", 14 * k, kGold, 0);
            char val[48];
            std::snprintf(val, sizeof val, v == 100 ? "<  %d%% (game)  >" : "<  %d%%  >", v);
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
            text(c, c_name, y, "Open PC Settings", 22 * k, ts, 0);
            if (s.capture == 3) text(c, c_k2, y, "Press a key", 15 * k, kSelected, 1);
            else key_icon(c, c_k2, y, 32 * k, bd::key_name(bd::menu_key()));
            // (the controller's fixed Select + Start, pad_combo)
            const float pih = 28 * k;
            pad_icon(c, c_pad - 26 * k, y, pih, bd::kPadView);
            text(c, c_pad, y, "+", 18 * k, kDim, 1);
            pad_icon(c, c_pad + 26 * k, y, pih, bd::kPadMenu);
        } else if (row == kTrophyRow) {   // (PC feature) the game's trophies: how many are unlocked, Enter the list
            const float wn = text(c, c_name, y, "Trophies", 22 * k, ts, 0);
            text(c, c_name + wn + 14 * k, y, "the game's own", 14 * k, kDim, 0);
            char v[48];
            std::snprintf(v, sizeof v, "%d / %d  >", trophies::unlocked_count(), trophies::count());
            text(c, c_k2 + 60 * k, y, v, 22 * k, selr ? kSelected : kGold, 1);
        } else if (extra_row(row)) {   // (PC feature) the program's own rows
            const ExtraRow& x = g_extra[row - kExtraRow];
            const bool asking = x.ask && s.ask == row;
            text(c, c_name, y, asking ? x.ask : x.name, 22 * k, ts, 0);
            const char* v = asking ? x.ask_note : x.value ? x.value() : nullptr;
            if (v) text(c, x1 - 50 * k, y, v, 17 * k, selr ? kSelected : kGold, 2);   // (its notes run long)
        } else if (row == kResetRow) {
            text(c, c_name, y, s.ask == kResetRow ? "Reset to defaults? Press again" : "Reset to defaults", 22 * k, ts, 0);
        } else {
            text(c, c_name, y, "Close", 22 * k, ts, 0);
        }
    }
    // the scroll position
    if (int(rows.size()) > kVisible) {
        const float sx = x1 - 34 * k, sy0 = list_y - row_h * 0.5f, sy1 = list_y + (kVisible - 0.5f) * row_h;
        fill(c, sx - 1 * k, sy0, sx + 1 * k, sy1, Rgba{0.55f, 0.42f, 0.2f, 0.6f});
        const float a = sy0 + (sy1 - sy0) * float(s.top) / float(rows.size()), b = sy0 + (sy1 - sy0) * float(s.top + kVisible) / float(rows.size());
        fill(c, sx - 3 * k, a, sx + 3 * k, b, Rgba{0.95f, 0.78f, 0.38f, 0.9f});
    }
    rule(c, x0 + 60 * k, x1 - 60 * k, y1 - 50 * k);
    // the hints, with the icons of the set in use
    const float hy = y1 - 26 * k, ih = 26 * k;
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
    if (binds) hint(bd::kPadY, "Del", "Clear");   // (only a binding clears)
    hint(bd::kPadB, "Esc", s.capture ? "Cancel (Esc)" : "Back");
    text(c, x1 - 70 * k, hy, "Saved in settings.ini", 14 * k, kDim, 2);

    // PC feature: modal confirmation pop-up before changing experimental camera/FOV settings
    if (s.exp_popup) {
        fill(c, 0, 0, float(c.w), float(c.h), Rgba{0, 0, 0, 0.65f});
        const float mx0 = cx - 390 * k, mx1 = cx + 390 * k;
        const float my0 = float(c.h) * 0.5f - 175 * k, my1 = float(c.h) * 0.5f + 175 * k;
        panel(c, mx0, my0, mx1, my1);
        text(c, cx, my0 + 40 * k, "Experimental Setting", 28 * k, kTitle, 1);
        rule(c, mx0 + 44 * k, mx1 - 44 * k, my0 + 68 * k);
        text(c, cx, my0 + 106 * k, "Camera, FOV, and aspect overrides are experimental", 17 * k, kTitle, 1);
        text(c, cx, my0 + 132 * k, "and alter the game's original framing and look.", 17 * k, kTitle, 1);
        text(c, cx, my0 + 168 * k, "Not every scene has been tested - visual bugs or", 16 * k, kDim, 1);
        text(c, cx, my0 + 192 * k, "clipping may occur. Consider yourself warned!", 16 * k, kGold, 1);
        text(c, cx, my0 + 228 * k, "Please report any issues you find on GitHub:", 15 * k, kDim, 1);
        text(c, cx, my0 + 252 * k, "github.com/Supermedo/gowc-pc/issues", 16 * k, kGold, 1);
        rule(c, mx0 + 44 * k, mx1 - 44 * k, my1 - 68 * k);
        const float by = my1 - 35 * k;
        const float bx[2] = {cx - 155 * k, cx + 155 * k};
        const char* const blbl[2] = {"I Understand", "Cancel"};
        for (int b = 0; b < 2; ++b) {
            const bool active = (s.exp_sel == b);
            const float bw = 128 * k, bh = 20 * k;
            if (active) {
                fill(c, bx[b] - bw, by - bh, bx[b] + bw, by + bh, Rgba{0.86f, 0.68f, 0.34f, 0.16f});
                fill(c, bx[b] - bw, by - bh, bx[b] + bw, by - bh + 2 * k, Rgba{0.95f, 0.78f, 0.38f, 1});
                fill(c, bx[b] - bw, by + bh - 2 * k, bx[b] + bw, by + bh, Rgba{0.95f, 0.78f, 0.38f, 1});
                fill(c, bx[b] - bw, by - bh, bx[b] - bw + 2 * k, by + bh, Rgba{0.95f, 0.78f, 0.38f, 1});
                fill(c, bx[b] + bw - 2 * k, by - bh, bx[b] + bw, by + bh, Rgba{0.95f, 0.78f, 0.38f, 1});
            }
            text(c, bx[b], by, blbl[b], 20 * k, active ? kSelected : kGold, 1);
        }
    }
}

}  // namespace gowc::platform::pc_menu
