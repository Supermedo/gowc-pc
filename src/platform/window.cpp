// SuperMedo God of War Collection PC - the game window (Win32), see window.h.
#include "platform/window.h"

#ifdef _WIN32
#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cwchar>
#include <mutex>
#include <thread>

#include "gowc/arena.h"
#include "platform/exit_trace.h"
#include "platform/settings.h"

namespace gowc::platform::window {
namespace {

constexpr wchar_t kTitle[] = L"God of War — SuperMedo";
constexpr UINT WM_GOWC_TITLE = WM_APP + 1;      // set_status: update the title on the window thread
constexpr UINT WM_GOWC_FULLSCREEN = WM_APP + 2; // set_fullscreen: wparam = on
constexpr UINT WM_GOWC_SIZE = WM_APP + 3;       // set_window_size: wparam = width, lparam = height

std::atomic<HWND> g_hwnd{nullptr};
std::atomic<bool> g_failed{false}, g_fullscreen{false}, g_focus{false};
std::mutex g_create_lock, g_title_lock;
wchar_t g_status[160] = L"";
RECT g_saved_rect{};
LONG_PTR g_saved_style = 0;
std::atomic<MessageHook> g_hooks[8];
std::atomic<void (*)()> g_close{nullptr};
bool g_offscreen = false;   // PC harness: set once by window_thread before the window exists (see offscreen())

// (issue #106) the mouse pointer over the picture is hidden once the mouse has been still for kCursorIdleMs
// (settings HideCursor); any move shows it again. Window thread only.
constexpr UINT_PTR kCursorTimer = 0x676f;
constexpr ULONGLONG kCursorIdleMs = 2000;
ULONGLONG g_cursor_moved = 0;   // GetTickCount64 of the last real move over the picture
LPARAM g_cursor_at = -1;        // its client position (WM_MOUSEMOVE's lparam)
bool g_cursor_hidden = false;
bool cursor_idle() { return settings::get(settings::kHideCursor) && GetTickCount64() - g_cursor_moved >= kCursorIdleMs; }
// the pointer is over the picture (the client area, not covered by another window)
bool cursor_over(HWND h) {
    POINT pt{};
    if (!GetCursorPos(&pt) || WindowFromPoint(pt) != h) return false;
    RECT rc{};
    GetClientRect(h, &rc);
    ScreenToClient(h, &pt);
    return PtInRect(&rc, pt) != 0;
}

// PC harness (no PS3 counterpart): where an off-screen window goes, just right of every monitor, so no part of it
// is ever on a screen. Asked again on every move, in case monitors came or went.
POINT offscreen_origin() {
    return POINT{GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN) + 64,
                 GetSystemMetrics(SM_YVIRTUALSCREEN)};
}

void apply_title(HWND h) {
    wchar_t t[256];
    {
        std::lock_guard lk(g_title_lock);
        if (g_status[0]) std::swprintf(t, 256, L"%ls | %ls", kTitle, g_status);
        else std::swprintf(t, 256, L"%ls", kTitle);
    }
    SetWindowTextW(h, t);
}

void apply_fullscreen(HWND h, bool on) {
    if (on == g_fullscreen.load()) return;
    if (on) {
        GetWindowRect(h, &g_saved_rect);
        g_saved_style = GetWindowLongPtrW(h, GWL_STYLE);
        HMONITOR mon = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof mi};
        GetMonitorInfoW(mon, &mi);
        SetWindowLongPtrW(h, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(h, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    } else {
        SetWindowLongPtrW(h, GWL_STYLE, g_saved_style ? g_saved_style : (WS_OVERLAPPEDWINDOW | WS_VISIBLE));
        SetWindowPos(h, nullptr, g_saved_rect.left, g_saved_rect.top, g_saved_rect.right - g_saved_rect.left,
                     g_saved_rect.bottom - g_saved_rect.top, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOOWNERZORDER);
    }
    g_fullscreen = on;
}

// the windowed client size w x h, fitted into the monitor's work area (same shape), centred on it
void apply_size(HWND h, uint32_t w, uint32_t h_) {
    MONITORINFO mi{sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
    const RECT& work = mi.rcWork;
    const LONG style = LONG(g_fullscreen.load() && g_saved_style ? g_saved_style : GetWindowLongPtrW(h, GWL_STYLE));
    RECT frame{0, 0, 0, 0};
    AdjustWindowRect(&frame, DWORD(style), FALSE);
    const double max_w = double((work.right - work.left) - (frame.right - frame.left));
    const double max_h = double((work.bottom - work.top) - (frame.bottom - frame.top));
    double k = 1.0;
    if (double(w) > max_w && !g_offscreen) k = max_w / double(w);   // (off-screen: the exact size, no screen to fit)
    if (double(h_) * k > max_h && !g_offscreen) k = max_h / double(h_);
    const LONG cw = LONG(double(w) * k), ch = LONG(double(h_) * k);
    RECT r{0, 0, cw, ch};
    AdjustWindowRect(&r, DWORD(style), FALSE);
    const LONG ww = r.right - r.left, wh = r.bottom - r.top;
    const LONG x = work.left + ((work.right - work.left) - ww) / 2, y = work.top + ((work.bottom - work.top) - wh) / 2;
    if (g_fullscreen.load()) g_saved_rect = RECT{x, y, x + ww, y + wh};
    else SetWindowPos(h, nullptr, x, y, ww, wh, SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
    settings::set(settings::kWindowWidth, int(cw));
    settings::set(settings::kWindowHeight, int(ch));
}

// PC harness (no PS3 counterpart): keeps an off-screen window off every screen and never active. Every move
// (fullscreen, a new size, Windows moving lost windows back after a monitor change) is pinned to offscreen_origin()
// and made without activating, and any size up to 16384 is allowed (Windows limits windows to about the desktop).
// true: the message is answered (*result); false: the default handling follows (a move goes on, pinned).
bool offscreen_message(UINT m, LPARAM l, LRESULT& result) {
    switch (m) {
    case WM_WINDOWPOSCHANGING: {
        auto* wp = reinterpret_cast<WINDOWPOS*>(l);
        const POINT o = offscreen_origin();
        wp->x = o.x;
        wp->y = o.y;
        wp->flags = (wp->flags & ~UINT(SWP_NOMOVE)) | SWP_NOACTIVATE;
        return false;
    }
    case WM_GETMINMAXINFO: {
        auto* mm = reinterpret_cast<MINMAXINFO*>(l);
        mm->ptMaxTrackSize = POINT{16384 + 64, 16384 + 64};
        mm->ptMaxSize = mm->ptMaxTrackSize;
        result = 0;
        return true;
    }
    case WM_MOUSEACTIVATE:
        result = MA_NOACTIVATE;
        return true;
    }
    return false;
}

LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    for (auto& slot : g_hooks) {
        MessageHook hook = slot.load();
        if (!hook) break;
        intptr_t r = 0;
        if (hook(h, m, w, l, &r)) return r;
    }
    if (g_offscreen) {
        LRESULT r = 0;
        if (offscreen_message(m, l, r)) return r;
    }
    switch (m) {
    case WM_CLOSE:
        if (auto c = g_close.load()) {
            c();
        } else {
            exit_trace::note("window closed (WM_CLOSE), exit code 0");
            ExitProcess(0);
        }
        return 0;
    case WM_GOWC_TITLE:
        apply_title(h);
        return 0;
    case WM_GOWC_FULLSCREEN:
        apply_fullscreen(h, w != 0);
        return 0;
    case WM_GOWC_SIZE:
        apply_size(h, uint32_t(w), uint32_t(l));
        return 0;
    case WM_SYSKEYDOWN:
        if (w == VK_RETURN && (l & (1 << 29)) && !(l & (1 << 30))) {   // Alt+Enter, not auto-repeat
            apply_fullscreen(h, !g_fullscreen.load());
            settings::set(settings::kFullscreen, g_fullscreen.load() ? 1 : 0);
            return 0;
        }
        break;
    case WM_SYSCHAR:
        if (w == VK_RETURN) return 0;   // no beep for Alt+Enter
        break;
    case WM_KEYDOWN:
        if (w == VK_F11 && !(l & (1 << 30))) {
            apply_fullscreen(h, !g_fullscreen.load());
            settings::set(settings::kFullscreen, g_fullscreen.load() ? 1 : 0);
            return 0;
        }
        if (w == VK_F3 && !(l & (1 << 30))) {   // (issue #59) the frame rate counter on / off
            settings::set(settings::kShowFps, settings::get(settings::kShowFps) ? 0 : 1);
            return 0;
        }
        break;
    case WM_MOUSEMOVE:   // (issue #106) a real move (Windows also sends one when windows change under a still pointer)
        if (l != g_cursor_at) {
            g_cursor_at = l;
            g_cursor_moved = GetTickCount64();
            if (g_cursor_hidden) {
                g_cursor_hidden = false;
                SetCursor(LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW)));
            }
        }
        break;
    case WM_MOUSEWHEEL:   // (requests #8 #76) a notch: a press of WheelUp / WheelDn
        if (const short d = GET_WHEEL_DELTA_WPARAM(w)) note_wheel(d > 0 ? 1 : -1);
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT && cursor_idle()) {
            SetCursor(nullptr);
            g_cursor_hidden = true;
            return TRUE;
        }
        g_cursor_hidden = false;
        break;
    case WM_TIMER:
        if (w == kCursorTimer) {
            if (!g_cursor_hidden && cursor_idle() && cursor_over(h)) {
                SetCursor(nullptr);
                g_cursor_hidden = true;
            }
            return 0;
        }
        break;
    case WM_SETFOCUS:
        g_focus = true;
        break;
    case WM_KILLFOCUS:
        g_focus = false;
        break;
    case WM_ERASEBKGND:
        return 1;   // the renderer paints everything
    }
    return DefWindowProcW(h, m, w, l);
}

void window_thread(uint32_t width, uint32_t height) {
    SetThreadDescription(GetCurrentThread(), L"gowc window");
    // (PC) per-monitor DPI aware: otherwise Windows hands a scaled display a smaller desktop (2560x1440 at
    // 125 % is 2048x1152 to the game) and stretches the picture, so fullscreen and DLSS / FSR ran below the screen's
    // resolution and came out blurred. Window sizes are real pixels now.
    using SetDpiCtx = BOOL(WINAPI*)(HANDLE);
    if (auto set_ctx = reinterpret_cast<SetDpiCtx>(reinterpret_cast<void*>(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext"))))
        set_ctx(reinterpret_cast<HANDLE>(LONG_PTR(-4)));   // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    WNDCLASSEXW wc{sizeof wc};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = L"SuperMedoGoWC";
    RegisterClassExW(&wc);
    RECT r{0, 0, LONG(width), LONG(height)};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    // (PC test aid GOWC_NOACTIVATE=1: the window is shown without taking the focus, for scripted runs)
    const char* na = std::getenv("GOWC_NOACTIVATE");
    const bool no_activate = na && *na && *na != '0';
    // (PC test aid GOWC_OTHER_MONITOR=1: the window opens on the first monitor that is not the primary one, at the
    // top left of its work area; with one monitor it opens where Windows puts it)
    int wx = CW_USEDEFAULT, wy = CW_USEDEFAULT;
    if (const char* om = std::getenv("GOWC_OTHER_MONITOR"); om && *om && *om != '0') {
        RECT work{};
        bool found = false;
        struct Pick { RECT* work; bool* found; } pick{&work, &found};
        EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM lp) -> BOOL {
            MONITORINFO mi{sizeof mi};
            auto* pk = reinterpret_cast<Pick*>(lp);
            if (!GetMonitorInfoW(m, &mi) || (mi.dwFlags & MONITORINFOF_PRIMARY)) return TRUE;
            *pk->work = mi.rcWork;
            *pk->found = true;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&pick));
        if (found) {
            wx = work.left + 16;
            wy = work.top + 16;
        }
    }
    // (PC harness GOWC_OFFSCREEN=1, only with GOWC_HARNESS: the window is shown, so Direct3D 12 presents and
    // screenshots work as usual, but right of every monitor, without a taskbar button or Alt+Tab entry
    // (WS_EX_TOOLWINDOW), and never active (WS_EX_NOACTIVATE), so it takes no keyboard input: see offscreen())
    g_offscreen = offscreen();
    DWORD ex_style = no_activate ? WS_EX_NOACTIVATE : 0;
    if (g_offscreen) {
        const POINT o = offscreen_origin();
        wx = o.x;
        wy = o.y;
        ex_style = WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
    }
    const DWORD style = (no_activate || g_offscreen) ? WS_OVERLAPPEDWINDOW : (WS_OVERLAPPEDWINDOW | WS_VISIBLE);
    HWND h = CreateWindowExW(ex_style, wc.lpszClassName, kTitle, style, wx, wy, r.right - r.left, r.bottom - r.top,
                             nullptr, nullptr, wc.hInstance, nullptr);
    if (!h) {
        gowc::log("[window] CreateWindowEx failed (%lu)\n", GetLastError());
        g_failed = true;
        return;
    }
    if (no_activate || g_offscreen) ShowWindow(h, SW_SHOWNOACTIVATE);
    if (settings::get(settings::kFullscreen)) apply_fullscreen(h, true);   // the PC setting (settings.ini)
    g_focus = GetForegroundWindow() == h;
    g_cursor_moved = GetTickCount64();
    SetTimer(h, kCursorTimer, 250, nullptr);   // (issue #106)
    g_hwnd = h;
    gowc::log("[window] created %ux%u%s\n", width, height, g_offscreen ? " off-screen (GOWC_OFFSCREEN)" : "");
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

bool headless_env() {
    const char* e = std::getenv("GOWC_HEADLESS");
    return e && *e && *e != '0';
}

}  // namespace

bool create(uint32_t width, uint32_t height) {
    std::lock_guard lk(g_create_lock);
    if (g_hwnd.load()) return true;
    if (headless_env() || g_failed.load()) return false;
    // the window size from settings.ini when the caller asks for the default 1280x720
    if (width == 1280 && height == 720) {
        width = uint32_t(settings::get(settings::kWindowWidth));
        height = uint32_t(settings::get(settings::kWindowHeight));
    }
    std::thread(window_thread, width, height).detach();
    while (!g_hwnd.load() && !g_failed.load()) Sleep(1);
    return g_hwnd.load() != nullptr;
}

bool exists() { return g_hwnd.load() != nullptr; }

bool offscreen() {
    const char* harness = std::getenv("GOWC_HARNESS");
    if (!harness || !*harness || (harness[0] == '0' && !harness[1])) return false;   // the harness is off
    const char* e = std::getenv("GOWC_OFFSCREEN");
    return e && *e && *e != '0';
}

void* hwnd() { return g_hwnd.load(); }

void client_size(uint32_t& width, uint32_t& height) {
    RECT rc{};
    if (HWND h = g_hwnd.load()) GetClientRect(h, &rc);
    width = rc.right > 0 ? uint32_t(rc.right) : 1;
    height = rc.bottom > 0 ? uint32_t(rc.bottom) : 1;
}

bool fullscreen() { return g_fullscreen.load(); }

void set_fullscreen(bool on) {
    if (HWND h = g_hwnd.load()) PostMessageW(h, WM_GOWC_FULLSCREEN, on ? 1 : 0, 0);
}

void set_window_size(uint32_t width, uint32_t height) {
    if (HWND h = g_hwnd.load()) PostMessageW(h, WM_GOWC_SIZE, WPARAM(width), LPARAM(height));
}

bool has_focus() { return g_focus.load(); }

void set_status(const wchar_t* status) {
    {
        std::lock_guard lk(g_title_lock);
        std::swprintf(g_status, 160, L"%ls", status ? status : L"");
    }
    if (HWND h = g_hwnd.load()) PostMessageW(h, WM_GOWC_TITLE, 0, 0);   // never block the caller on the window thread
}

void add_message_hook(MessageHook hook) {
    for (auto& slot : g_hooks) {
        MessageHook expected = nullptr;
        if (slot.compare_exchange_strong(expected, hook)) return;
    }
    gowc::log("[window] too many message hooks\n");
}

void set_close_handler(void (*handler)()) { g_close = handler; }

// (issue #74) the window's own WM_CLOSE, handled on its thread like the close button; no window: the end at once
void request_close() {
    if (HWND h = g_hwnd.load()) {
        PostMessageW(h, WM_CLOSE, 0, 0);
        return;
    }
    exit_trace::note("closed from PC Settings (no window), exit code 0");
    ExitProcess(0);
}
#else
// Linux native SDL3 window, Vulkan surface, keyboard & gamepad input pump (PC feature, no PS3 counterpart).
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <string>
#include <thread>

#include "gowc/arena.h"
#include "platform/exit_trace.h"
#include "platform/linux_compat.h"
#include "platform/linux_sdl3.h"
#include "platform/settings.h"

namespace gowc::platform::window {

// (Linux, PR #67 with #70: the harness's off-screen switch, as on Windows; the SDL3 window does not use it yet)
bool offscreen() {
    const char* harness = std::getenv("GOWC_HARNESS");
    if (!harness || !*harness || (harness[0] == '0' && !harness[1])) return false;   // the harness is off
    const char* e = std::getenv("GOWC_OFFSCREEN");
    return e && *e && *e != '0';
}

namespace {

std::atomic<sdl3::SDL_Window*> g_win{nullptr};
std::atomic<bool> g_failed{false}, g_fullscreen{false}, g_focus{false}, g_minimized{false};
std::atomic<uint32_t> g_w{1280}, g_h{720};
std::atomic<void (*)()> g_close{nullptr};

std::mutex g_create_lock;
std::mutex g_cmd_lock;
std::condition_variable g_cmd_cv;
std::string g_pending_title;
bool g_title_dirty = false;
int g_pending_fs = -1;
uint32_t g_pending_w = 0, g_pending_h = 0;

// Surface creation marshaled onto the SDL thread (safe on both Wayland and X11)
bool g_surf_req = false;
void* g_surf_inst = nullptr;
uint64_t g_surf_out = 0;
bool g_surf_ok = false;
bool g_surf_done = false;

std::mutex g_pad_lock;
LinuxGamepadState g_pad_state{};
std::atomic<uint32_t> g_rumble_packed{0};
std::atomic<bool> g_rumble_dirty{false};

bool env_on(const char* name) {
    const char* e = std::getenv(name);
    return e && *e && *e != '0';
}

bool offscreen_or_headless() {
    if (env_on("GOWC_HEADLESS") || env_on("GOWC_VK_OFFSCREEN") || env_on("GOWC_OFFSCREEN")) return true;
    const char* disp = std::getenv("DISPLAY");
    const char* way = std::getenv("WAYLAND_DISPLAY");
    return (!disp || !*disp) && (!way || !*way);
}

void poll_sdl_gamepad(const sdl3::Api& s, sdl3::SDL_Gamepad*& gp) {
    if (!gp) {
        int count = 0;
        sdl3::SDL_JoystickID* ids = s.GetGamepads(&count);
        if (ids && count > 0) gp = s.OpenGamepad(ids[0]);
        if (ids) s.free_fn(ids);
    }
    LinuxGamepadState st{};
    if (gp) {
        st.connected = true;
        auto btn = [&](int b, uint16_t mask) { if (s.GetGamepadButton(gp, b)) st.buttons |= mask; };
        btn(sdl3::kBtnSouth, XINPUT_GAMEPAD_A);
        btn(sdl3::kBtnEast, XINPUT_GAMEPAD_B);
        btn(sdl3::kBtnWest, XINPUT_GAMEPAD_X);
        btn(sdl3::kBtnNorth, XINPUT_GAMEPAD_Y);
        btn(sdl3::kBtnBack, XINPUT_GAMEPAD_BACK);
        btn(sdl3::kBtnStart, XINPUT_GAMEPAD_START);
        btn(sdl3::kBtnLeftStick, XINPUT_GAMEPAD_LEFT_THUMB);
        btn(sdl3::kBtnRightStick, XINPUT_GAMEPAD_RIGHT_THUMB);
        btn(sdl3::kBtnLeftShoulder, XINPUT_GAMEPAD_LEFT_SHOULDER);
        btn(sdl3::kBtnRightShoulder, XINPUT_GAMEPAD_RIGHT_SHOULDER);
        btn(sdl3::kBtnDpadUp, XINPUT_GAMEPAD_DPAD_UP);
        btn(sdl3::kBtnDpadDown, XINPUT_GAMEPAD_DPAD_DOWN);
        btn(sdl3::kBtnDpadLeft, XINPUT_GAMEPAD_DPAD_LEFT);
        btn(sdl3::kBtnDpadRight, XINPUT_GAMEPAD_DPAD_RIGHT);
        st.lx = s.GetGamepadAxis(gp, sdl3::kAxisLeftX);
        // SDL3 Y axis is down-positive; XInput is up-positive (negate and clamp -32768)
        int ly = -int(s.GetGamepadAxis(gp, sdl3::kAxisLeftY));
        st.ly = int16_t(ly > 32767 ? 32767 : ly < -32768 ? -32768 : ly);
        st.rx = s.GetGamepadAxis(gp, sdl3::kAxisRightX);
        int ry = -int(s.GetGamepadAxis(gp, sdl3::kAxisRightY));
        st.ry = int16_t(ry > 32767 ? 32767 : ry < -32768 ? -32768 : ry);
        int lt = s.GetGamepadAxis(gp, sdl3::kAxisLeftTrigger);
        int rt = s.GetGamepadAxis(gp, sdl3::kAxisRightTrigger);
        st.lt = uint8_t(lt > 0 ? (lt * 255) / 32767 : 0);
        st.rt = uint8_t(rt > 0 ? (rt * 255) / 32767 : 0);
        if (g_rumble_dirty.exchange(false)) {
            uint32_t packed = g_rumble_packed.load();
            s.RumbleGamepad(gp, uint16_t(packed & 0xffff), uint16_t(packed >> 16), 2000);
        }
    }
    std::lock_guard lk(g_pad_lock);
    g_pad_state = st;
}

void window_thread(uint32_t width, uint32_t height) {
    gowc::linux_compat::set_thread_name("gowc window");
    const sdl3::Api& s = sdl3::api();
    if (!s.ok) {
        gowc::log("[window] libSDL3.so.0 not available\n");
        g_failed = true;
        return;
    }
    if (!sdl3::init_subsystem_locked(sdl3::kInitVideo | sdl3::kInitGamepad)) {
        gowc::log("[window] SDL_InitSubSystem(video|gamepad) failed: %s\n", s.GetError ? s.GetError() : "?");
        g_failed = true;
        return;
    }
    s.Vulkan_LoadLibrary(nullptr);
    sdl3::SDL_WindowFlags flags = sdl3::kWindowVulkan | sdl3::kWindowResizable | sdl3::kWindowHighPixelDensity;
    sdl3::SDL_Window* w = s.CreateWindow("God of War — SuperMedo", int(width), int(height), flags);
    if (!w) {
        gowc::log("[window] SDL_CreateWindow failed: %s\n", s.GetError ? s.GetError() : "?");
        g_failed = true;
        return;
    }
    if (settings::get(settings::kFullscreen)) {
        s.SetWindowFullscreen(w, true);
        g_fullscreen = true;
    }
    int pw = int(width), ph = int(height);
    s.GetWindowSizeInPixels(w, &pw, &ph);
    g_w = pw > 0 ? uint32_t(pw) : width;
    g_h = ph > 0 ? uint32_t(ph) : height;
    g_focus = (s.GetWindowFlags(w) & sdl3::kWindowInputFocus) != 0;
    g_win = w;
    gowc::log("[window] SDL3 Vulkan window created %ux%u\n", g_w.load(), g_h.load());

    sdl3::SDL_Gamepad* gp = nullptr;
    bool prev_f11 = false, prev_alt_enter = false, prev_f3 = false;
    auto cursor_moved = std::chrono::steady_clock::now();   // (issue #106)
    bool cursor_hidden = false;
    for (;;) {
        sdl3::SDL_Event ev{};
        while (s.PollEvent(&ev)) {
            if (ev.type == sdl3::kEventQuit || ev.type == sdl3::kEventWindowCloseRequested) {
                if (auto c = g_close.load()) {
                    c();
                } else {
                    exit_trace::note("window closed (SDL_EVENT_QUIT), exit code 0");
                    std::_Exit(0);
                }
            } else if (ev.type == sdl3::kEventWindowResized || ev.type == sdl3::kEventWindowPixelSizeChanged) {
                int nw = 0, nh = 0;
                if (s.GetWindowSizeInPixels(w, &nw, &nh) && nw > 0 && nh > 0) {
                    g_w = uint32_t(nw);
                    g_h = uint32_t(nh);
                }
            } else if (ev.type == sdl3::kEventWindowMinimized) {
                g_minimized = true;
            } else if (ev.type == sdl3::kEventWindowRestored || ev.type == sdl3::kEventWindowShown) {
                g_minimized = false;
                int nw = 0, nh = 0;
                if (s.GetWindowSizeInPixels(w, &nw, &nh) && nw > 0 && nh > 0) {
                    g_w = uint32_t(nw);
                    g_h = uint32_t(nh);
                }
            } else if (ev.type == sdl3::kEventWindowFocusGained) {
                g_focus = true;
            } else if (ev.type == sdl3::kEventWindowFocusLost) {
                g_focus = false;
            } else if (ev.type == sdl3::kEventGamepadRemoved) {
                if (gp) { s.CloseGamepad(gp); gp = nullptr; }
            } else if (ev.type == sdl3::kEventMouseWheel) {   // (requests #8 #76) SDL_MouseWheelEvent y, direction
                float y = 0.0f;
                uint32_t flipped = 0;
                std::memcpy(&y, ev.padding + 28, sizeof y);
                std::memcpy(&flipped, ev.padding + 32, sizeof flipped);
                if (flipped == 1) y = -y;
                if (y != 0.0f) note_wheel(y > 0.0f ? 1 : -1);
            } else if (ev.type == sdl3::kEventMouseMotion) {   // (issue #106)
                cursor_moved = std::chrono::steady_clock::now();
                if (cursor_hidden && s.ShowCursor) s.ShowCursor(), cursor_hidden = false;
            }
        }
        int num_keys = 0;
        const bool* ks = s.GetKeyboardState(&num_keys);
        sdl3::update_key_state_from_sdl(ks, num_keys);
        if (s.GetMouseState) {   // (requests #8 #76) the mouse buttons as their Windows keys (Mouse1..Mouse5)
            const uint32_t m = s.GetMouseState(nullptr, nullptr);
            auto& st = sdl3::key_state();
            st[0x01].store((m & 0x01) ? 1u : 0u, std::memory_order_relaxed);   // left
            st[0x02].store((m & 0x04) ? 1u : 0u, std::memory_order_relaxed);   // right
            st[0x04].store((m & 0x02) ? 1u : 0u, std::memory_order_relaxed);   // middle
            st[0x05].store((m & 0x08) ? 1u : 0u, std::memory_order_relaxed);   // X1
            st[0x06].store((m & 0x10) ? 1u : 0u, std::memory_order_relaxed);   // X2
        }
        // (issue #106) the pointer hidden over the window once the mouse has been still 2 s (settings HideCursor)
        if (s.HideCursor && s.ShowCursor) {
            const bool idle = settings::get(settings::kHideCursor) && g_focus.load() &&
                              std::chrono::steady_clock::now() - cursor_moved >= std::chrono::seconds(2);
            if (idle && !cursor_hidden) s.HideCursor(), cursor_hidden = true;
            else if (!idle && cursor_hidden) s.ShowCursor(), cursor_hidden = false;
        }
        // Fullscreen toggle on F11 or Alt+Enter; FPS counter toggle on F3 (matches Win32 wndproc)
        const bool f11 = sdl3::key_down(VK_F11);
        const bool alt_enter = sdl3::key_down(VK_MENU) && sdl3::key_down(VK_RETURN);
        const bool f3 = sdl3::key_down(VK_F3);
        if ((f11 && !prev_f11) || (alt_enter && !prev_alt_enter)) {
            const bool next_fs = !g_fullscreen.load();
            s.SetWindowFullscreen(w, next_fs);
            g_fullscreen = next_fs;
            settings::set(settings::kFullscreen, next_fs ? 1 : 0);
        }
        if (f3 && !prev_f3) {
            settings::set(settings::kShowFps, settings::get(settings::kShowFps) ? 0 : 1);
        }
        prev_f11 = f11;
        prev_alt_enter = alt_enter;
        prev_f3 = f3;

        poll_sdl_gamepad(s, gp);

        // Apply queued commands from other threads
        {
            std::lock_guard lk(g_cmd_lock);
            if (g_title_dirty) {
                s.SetWindowTitle(w, g_pending_title.c_str());
                g_title_dirty = false;
            }
            if (g_pending_fs >= 0) {
                s.SetWindowFullscreen(w, g_pending_fs != 0);
                g_fullscreen = (g_pending_fs != 0);
                g_pending_fs = -1;
            }
            if (g_pending_w && g_pending_h) {
                s.SetWindowSize(w, int(g_pending_w), int(g_pending_h));
                int nw = 0, nh = 0;
                if (s.GetWindowSizeInPixels(w, &nw, &nh) && nw > 0 && nh > 0) {
                    g_w = uint32_t(nw);
                    g_h = uint32_t(nh);
                }
                g_pending_w = g_pending_h = 0;
            }
            if (g_surf_req) {
                g_surf_out = 0;
                g_surf_ok = s.Vulkan_CreateSurface(w, g_surf_inst, nullptr, &g_surf_out);
                g_surf_req = false;
                g_surf_done = true;
                g_cmd_cv.notify_all();
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
}

}  // namespace

bool create(uint32_t width, uint32_t height) {
    std::lock_guard lk(g_create_lock);
    if (g_win.load()) return true;
    g_w = width ? width : 1280;
    g_h = height ? height : 720;
    if (offscreen_or_headless() || g_failed.load()) return false;
    if (width == 1280 && height == 720) {
        width = uint32_t(settings::get(settings::kWindowWidth));
        height = uint32_t(settings::get(settings::kWindowHeight));
    }
    std::thread(window_thread, width, height).detach();
    while (!g_win.load() && !g_failed.load()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return g_win.load() != nullptr;
}

bool exists() { return g_win.load() != nullptr; }
void* hwnd() { return g_win.load(); }
void client_size(uint32_t& width, uint32_t& height) {
    if (g_minimized.load()) { width = 0; height = 0; return; }
    width = g_w.load();
    height = g_h.load();
}
bool fullscreen() { return g_fullscreen.load(); }

void set_fullscreen(bool on) {
    if (!g_win.load()) { g_fullscreen = on; return; }
    std::lock_guard lk(g_cmd_lock);
    g_pending_fs = on ? 1 : 0;
}

void set_window_size(uint32_t width, uint32_t height) {
    if (!g_win.load()) {
        g_w = width ? width : 1;
        g_h = height ? height : 1;
        return;
    }
    // Let window_thread apply SetWindowSize and read back physical pixel size via GetWindowSizeInPixels
    std::lock_guard lk(g_cmd_lock);
    g_pending_w = width;
    g_pending_h = height;
}

bool has_focus() { return g_focus.load(); }

void set_status(const wchar_t* status) {
    if (!g_win.load()) return;
    char utf8[256] = {};
    if (status && *status) {
        char st[160] = {};
        std::wcstombs(st, status, sizeof(st) - 1);
        std::snprintf(utf8, sizeof utf8, "God of War — SuperMedo | %s", st);
    } else {
        std::snprintf(utf8, sizeof utf8, "God of War — SuperMedo");
    }
    std::lock_guard lk(g_cmd_lock);
    g_pending_title = utf8;
    g_title_dirty = true;
}

void add_message_hook(MessageHook) {}
void set_close_handler(void (*handler)()) { g_close = handler; }

// (issue #74) as the window's close request
void request_close() {
    if (auto c = g_close.load()) {
        c();
        return;
    }
    exit_trace::note("closed from PC Settings, exit code 0");
    std::_Exit(0);
}

bool vulkan_instance_extensions(const char* const*& out_exts, uint32_t& out_count) {
    const sdl3::Api& s = sdl3::api();
    if (!g_win.load() || !s.ok) return false;
    out_exts = s.Vulkan_GetInstanceExtensions(&out_count);
    return out_exts != nullptr && out_count > 0;
}

bool create_vulkan_surface(void* vk_instance, uint64_t* out_surface) {
    if (!g_win.load() || !out_surface) return false;
    std::unique_lock lk(g_cmd_lock);
    g_surf_inst = vk_instance;
    g_surf_done = false;
    g_surf_req = true;
    g_cmd_cv.wait(lk, [] { return g_surf_done; });
    *out_surface = g_surf_out;
    return g_surf_ok;
}

void* vulkan_get_instance_proc_addr() {
    const sdl3::Api& s = sdl3::api();
    return (g_win.load() && s.ok) ? s.Vulkan_GetVkGetInstanceProcAddr() : nullptr;
}

bool poll_gamepad(LinuxGamepadState& out) {
    std::lock_guard lk(g_pad_lock);
    out = g_pad_state;
    return out.connected;
}

void set_gamepad_rumble(uint16_t left, uint16_t right) {
    g_rumble_packed.store(uint32_t(left) | (uint32_t(right) << 16));
    g_rumble_dirty.store(true);
}
#endif

// (PC feature, requests #8 #76) the wheel's presses (window.h): per direction the first press's start and how many
namespace {
std::atomic<int64_t> g_wheel_t0[2];
std::atomic<int> g_wheel_n[2];
constexpr int64_t kWheelEvery = 130, kWheelHeld = 80;
int64_t wheel_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}  // namespace

void note_wheel(int dir) {
    const int i = dir > 0 ? 0 : 1;
    const int64_t now = wheel_ms(), t0 = g_wheel_t0[i].load();
    const int n = g_wheel_n[i].load();
    if (n == 0 || now >= t0 + n * kWheelEvery) {   // (the last queued press is over: a new run)
        g_wheel_t0[i] = now;
        g_wheel_n[i] = 1;
    } else if (n < 8) {
        g_wheel_n[i] = n + 1;
    }
}

bool wheel_pulse(int dir) {
    const int i = dir > 0 ? 0 : 1;
    const int n = g_wheel_n[i].load();
    if (n == 0) return false;
    const int64_t e = wheel_ms() - g_wheel_t0[i].load();
    return e >= 0 && e / kWheelEvery < n && e % kWheelEvery < kWheelHeld;
}

}  // namespace gowc::platform::window
