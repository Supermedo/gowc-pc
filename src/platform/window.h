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

// Text after the title ("God of War - SuperMedo | <status>"); empty for the plain title. Thread-safe.
void set_status(const wchar_t* status);

// Called on the window thread for every message before the default handling; return true to swallow
// it (*result is then the window procedure's result). At most 8 hooks.
using MessageHook = bool (*)(void* hwnd, uint32_t msg, uintptr_t wparam, intptr_t lparam, intptr_t* result);
void add_message_hook(MessageHook hook);

// What closing the window does (default: log and end the process). Called on the window thread.
void set_close_handler(void (*handler)());

}  // namespace gowc::platform::window
