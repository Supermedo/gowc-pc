// SuperMedo God of War Collection PC - the game window (Win32).
//
// The window lives on its own thread, which runs the message pump, so the game threads never block on it.
// Alt+Enter (or F11) toggles borderless fullscreen. The renderer presents into it; input and audio code
// get the HWND from hwnd() and can watch window messages with add_message_hook().
// With GOWC_HEADLESS=1 no window is created (create() returns false, hwnd() is null).
#pragma once
#include <cstdint>

namespace gowc::platform::window {

// Creates the window (client area w x h) and its thread; returns once it exists. Safe to call again
// (returns the existing state). false when headless or when creation failed.
bool create(uint32_t width = 1280, uint32_t height = 720);

bool exists();
// (PC harness, no PS3 counterpart) true when GOWC_OFFSCREEN=1 and the harness is on (GOWC_HARNESS set, not 0): the
// window is shown right of every monitor, without a taskbar button, never active, so a test run on a desktop is
// never seen and takes no keyboard input, while Direct3D 12 presents and screenshots work as usual. Message boxes
// are not shown either (as with GOWC_HEADLESS). Always false when the harness is off.
bool offscreen();
void* hwnd();                                  // the HWND (void* keeps <windows.h> out of this header)
void client_size(uint32_t& width, uint32_t& height);
bool fullscreen();
void set_fullscreen(bool on);                  // borderless fullscreen on the window's monitor
// (PC Resolution setting) the windowed size made width x height, made smaller (keeping its shape) to fit the
// monitor's work area, centred on it; in fullscreen it is the size the window returns to. Saved in settings.ini.
void set_window_size(uint32_t width, uint32_t height);
bool has_focus();
// (PC feature, requests #8 #76) the mouse wheel as two bindable keys: each notch up (dir > 0) or down is a short
// press (80 ms; notches in a row queue up as presses 130 ms apart, at most 8). note_wheel: the window's thread.
bool wheel_pulse(int dir);
void note_wheel(int dir);

// Text after the title ("God of War - SuperMedo | <status>"); empty for the plain title. Thread-safe.
void set_status(const wchar_t* status);

// Called on the window thread for every message before the default handling; return true to swallow
// it (*result is then the window procedure's result). At most 8 hooks.
using MessageHook = bool (*)(void* hwnd, uint32_t msg, uintptr_t wparam, intptr_t lparam, intptr_t* result);
void add_message_hook(MessageHook hook);

// What closing the window does (default: log and end the process). Called on the window thread.
void set_close_handler(void (*handler)());
// (PC feature, issue #74) closes the game as the window's close button does (PC Settings' Exit to desktop / Exit to
// launcher): the close handler, or the logged end of the process. Any thread.
void request_close();

#ifndef _WIN32
// Linux PC feature: Vulkan surface + SDL3 gamepad bridge (no PS3 counterpart)
bool vulkan_instance_extensions(const char* const*& out_exts, uint32_t& out_count);
bool create_vulkan_surface(void* vk_instance, uint64_t* out_surface);
void* vulkan_get_instance_proc_addr();
struct LinuxGamepadState {
    bool connected = false;
    uint16_t buttons = 0;   // XINPUT_GAMEPAD_* bits
    uint8_t lt = 0, rt = 0;
    int16_t lx = 0, ly = 0, rx = 0, ry = 0;
};
bool poll_gamepad(LinuxGamepadState& out);
void set_gamepad_rumble(uint16_t left, uint16_t right);
#endif

}  // namespace gowc::platform::window
