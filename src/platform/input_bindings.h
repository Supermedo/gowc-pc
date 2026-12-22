// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the controls. Every PS3 pad input ("action":
// a button or a stick direction) can be bound to two keys and one controller input (an XInput button, trigger or
// stick direction). Saved in settings.ini beside the exe (platform/settings.cpp writes the "Bind.*" lines), shared
// by gow1.exe, gow2.exe and gamesel.exe. src/sdk/pad.cpp maps the keyboard and the XInput pad through these;
// GOWC_PADSCRIPT / GOWC_PADFILE steps are not remapped (they name PS3 buttons).
//
// Also the last input device used (the in-game button icons follow it) and the icon mode.
#pragma once
#include <cstdint>
#include <cstdio>

namespace gowc::platform::bindings {

enum Action : int {
    kCross, kCircle, kSquare, kTriangle, kL1, kR1, kL2, kR2, kL3, kR3, kStart, kSelect,
    kUp, kDown, kLeft, kRight,                    // the d-pad
    kLsUp, kLsDown, kLsLeft, kLsRight,            // the left stick
    kRsUp, kRsDown, kRsLeft, kRsRight,            // the right stick
    kActionCount
};

// controller inputs (XInput)
enum PadInput : uint8_t {
    kPadNone, kPadA, kPadB, kPadX, kPadY, kPadLB, kPadRB, kPadLT, kPadRT, kPadLS, kPadRS, kPadMenu, kPadView,
    kPadUp, kPadDown, kPadLeft, kPadRight,
    kPadLsUp, kPadLsDown, kPadLsLeft, kPadLsRight, kPadRsUp, kPadRsDown, kPadRsLeft, kPadRsRight,
    kPadInputCount
};

// (PC feature, requests #8 #76) the mouse wheel's notches as keys: two codes Windows leaves unassigned
// (window::wheel_pulse). The mouse buttons are their Windows keys, VK_LBUTTON .. VK_XBUTTON2 (Mouse1 .. Mouse5).
constexpr uint16_t kVkWheelUp = 0x0e, kVkWheelDown = 0x0f;

struct Binding {
    uint16_t key[2];   // Windows virtual-key codes (0: none)
    uint8_t pad;       // PadInput
};

Binding get(Action a);
void set(Action a, const Binding& b);   // applied at once and saved
void reset_defaults();                  // the port's original maps (pad.cpp before k1), saved
Binding default_binding(Action a);

const char* action_name(Action a);      // "Cross", "L1", "Left stick up" (file names: action_id)
const char* action_id(Action a);        // "Cross", "LsUp" (settings.ini: Bind.<id>=...)
const char* key_name(uint16_t vk);      // "Space", "K", "Enter", "Up" (short, for key caps)
const char* pad_name(uint8_t p);        // "A", "LB", "LT", "Left stick up", ...
uint16_t key_from_name(const char* s);

// the raw inputs: pad.cpp hands them in, the mapping gives PS3 values
struct RawPad {
    uint16_t buttons;          // XInput wButtons
    uint8_t lt, rt;            // triggers 0..255
    int16_t lx, ly, rx, ry;    // sticks, y up
    bool ps = false;           // (issue #22) it is a PlayStation controller's (ps_pad.h): the icons follow it
};
// how strongly a controller input is pressed: 0..1 (sticks by their deflection in that direction)
float pad_value(const RawPad& p, uint8_t input);
bool key_down(uint16_t vk);   // GetAsyncKeyState (the caller checks the window focus)
// PC harness: real key when `focused`, or harness-injected raw key (even unfocused / script_only)
bool key_down(uint16_t vk, bool focused);

// the PS3 view of one read: digital buttons, pressures and the stick bytes
struct Ps3Pad {
    uint32_t d1, d2;           // libpad digital words 2 / 3
    uint8_t lx, ly, rx, ry;    // 0..255, 0x80 centred, y down
    uint8_t press[12];         // right, left, up, down, triangle, circle, cross, square, L1, R1, L2, R2
};
// `focused`: the keyboard is read. Returns the mapped pad, and notes the device last used.
Ps3Pad map(const RawPad* pad, bool focused);
// (issue #35) a stick (x, y in -1..1) widened from a round range to the DualShock's (see the .cpp)
void dualshock_stick(float& x, float& y);

// the device the player used last (icons follow it)
enum Device { kDevicePad, kDeviceKeyboard, kDevicePsPad };   // (kDevicePsPad: issue #22)
Device last_device();
void note_device(Device d);
// which icons the games show: 0 auto (last device: a PlayStation controller the games' own), 1 Xbox, 2 keyboard,
// 3 PlayStation (the games' own)
int icon_mode();
void set_icon_mode(int m);
// the icon set in use now: 1 Xbox, 2 keyboard, 3 PlayStation
int icon_set();

// the key that opens the controls screen in game (F1 by default)
uint16_t menu_key();
void set_menu_key(uint16_t vk);

// settings.ini lines (platform/settings.cpp): one "name=value" line read (true: it was a controls line); all
// controls lines written
bool load_line(const char* name, const char* value);
void save_lines(FILE* f);

}  // namespace gowc::platform::bindings
