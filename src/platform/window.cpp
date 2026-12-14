// SuperMedo God of War Collection PC - the game window (Win32), see window.h.
#include "platform/window.h"

#include <windows.h>

#include <atomic>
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

}  // namespace gowc::platform::window
