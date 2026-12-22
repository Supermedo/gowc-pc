// SuperMedo God of War Collection PC - PC feature: the controls (see input_bindings.h).
#include "platform/input_bindings.h"

#ifdef _WIN32
#include <windows.h>
#include <xinput.h>
#else
#include "platform/linux_compat.h"
#include "platform/linux_sdl3.h"
using WORD = uint16_t;
static inline short GetAsyncKeyState(int vk) {
    return (vk > 0 && vk < 256 && gowc::platform::sdl3::key_state()[vk]) ? short(0x8000) : 0;
}
#endif

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "platform/harness/harness.h"
#include "platform/settings.h"
#include "platform/window.h"

namespace gowc::platform::bindings {
namespace {

struct ActionDef {
    const char* id;
    const char* name;
    Binding def;   // the maps src/sdk/pad.cpp had
};
const ActionDef kActions[kActionCount] = {
    {"Cross", "Cross", {{VK_SPACE, 'K'}, kPadA}},
    {"Circle", "Circle", {{'L', 0}, kPadB}},
    {"Square", "Square", {{'J', 0}, kPadX}},
    {"Triangle", "Triangle", {{'I', 0}, kPadY}},
    {"L1", "L1", {{'Q', 0}, kPadLB}},
    {"R1", "R1", {{'E', 0}, kPadRB}},
    {"L2", "L2", {{'1', 0}, kPadLT}},
    {"R2", "R2", {{'3', 0}, kPadRT}},
    {"L3", "L3", {{0, 0}, kPadLS}},
    {"R3", "R3", {{0, 0}, kPadRS}},
    {"Start", "Start", {{VK_RETURN, 0}, kPadMenu}},
    {"Select", "Select", {{VK_BACK, 0}, kPadView}},
    {"Up", "D-pad up", {{VK_UP, 0}, kPadUp}},
    {"Down", "D-pad down", {{VK_DOWN, 0}, kPadDown}},
    {"Left", "D-pad left", {{VK_LEFT, 0}, kPadLeft}},
    {"Right", "D-pad right", {{VK_RIGHT, 0}, kPadRight}},
    {"LsUp", "Left stick up", {{'W', 0}, kPadLsUp}},
    {"LsDown", "Left stick down", {{'S', 0}, kPadLsDown}},
    {"LsLeft", "Left stick left", {{'A', 0}, kPadLsLeft}},
    {"LsRight", "Left stick right", {{'D', 0}, kPadLsRight}},
    {"RsUp", "Right stick up", {{0, 0}, kPadRsUp}},
    {"RsDown", "Right stick down", {{0, 0}, kPadRsDown}},
    {"RsLeft", "Right stick left", {{0, 0}, kPadRsLeft}},
    {"RsRight", "Right stick right", {{0, 0}, kPadRsRight}},
};

const char* const kPadNames[kPadInputCount] = {
    "-", "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "Menu", "View", "D-pad up", "D-pad down",
    "D-pad left", "D-pad right", "Left stick up", "Left stick down", "Left stick left", "Left stick right",
    "Right stick up", "Right stick down", "Right stick left", "Right stick right",
};
const char* const kPadIds[kPadInputCount] = {
    "None", "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "Menu", "View", "DUp", "DDown", "DLeft",
    "DRight", "LsUp", "LsDown", "LsLeft", "LsRight", "RsUp", "RsDown", "RsLeft", "RsRight",
};

std::mutex g_lock;
Binding g_bind[kActionCount];
bool g_loaded = false;
std::atomic<int> g_device{kDevicePad};
std::atomic<int> g_icon_mode{0};
std::atomic<uint16_t> g_menu_key{VK_F1};

void init_defaults() {
    if (g_loaded) return;
    for (int a = 0; a < kActionCount; ++a) g_bind[a] = kActions[a].def;
    g_loaded = true;
}

// settings.ini is read on first use of any setting
void ensure() { (void)settings::get(settings::kVibration); }

}  // namespace

Binding default_binding(Action a) { return kActions[a].def; }

Binding get(Action a) {
    ensure();
    std::lock_guard lk(g_lock);
    init_defaults();
    return g_bind[a];
}

void set(Action a, const Binding& b) {
    ensure();
    {
        std::lock_guard lk(g_lock);
        init_defaults();
        g_bind[a] = b;
    }
    settings::save_now();
}

void reset_defaults() {
    ensure();
    {
        std::lock_guard lk(g_lock);
        for (int a = 0; a < kActionCount; ++a) g_bind[a] = kActions[a].def;
        g_loaded = true;
    }
    g_menu_key = VK_F1;
    settings::save_now();
}

const char* action_name(Action a) { return kActions[a].name; }
const char* action_id(Action a) { return kActions[a].id; }
const char* pad_name(uint8_t p) { return p < kPadInputCount ? kPadNames[p] : "?"; }

const char* key_name(uint16_t vk) {
    static const struct { uint16_t vk; const char* name; } kNames[] = {
        {VK_SPACE, "Space"}, {VK_RETURN, "Enter"}, {VK_BACK, "Bksp"}, {VK_TAB, "Tab"}, {VK_ESCAPE, "Esc"},
        {VK_UP, "Up"}, {VK_DOWN, "Down"}, {VK_LEFT, "Left"}, {VK_RIGHT, "Right"}, {VK_SHIFT, "Shift"},
        {VK_LSHIFT, "LShift"}, {VK_RSHIFT, "RShift"}, {VK_CONTROL, "Ctrl"}, {VK_LCONTROL, "LCtrl"},
        {VK_RCONTROL, "RCtrl"}, {VK_MENU, "Alt"}, {VK_LMENU, "LAlt"}, {VK_RMENU, "RAlt"}, {VK_CAPITAL, "Caps"},
        {VK_INSERT, "Ins"}, {VK_DELETE, "Del"}, {VK_HOME, "Home"}, {VK_END, "End"}, {VK_PRIOR, "PgUp"},
        {VK_NEXT, "PgDn"}, {VK_OEM_1, ";"}, {VK_OEM_2, "/"}, {VK_OEM_3, "`"}, {VK_OEM_4, "["}, {VK_OEM_5, "\\"},
        {VK_OEM_6, "]"}, {VK_OEM_7, "'"}, {VK_OEM_COMMA, ","}, {VK_OEM_PERIOD, "."}, {VK_OEM_MINUS, "-"},
        {VK_OEM_PLUS, "="}, {VK_LBUTTON, "Mouse1"}, {VK_RBUTTON, "Mouse2"}, {VK_MBUTTON, "Mouse3"},
        {VK_XBUTTON1, "Mouse4"}, {VK_XBUTTON2, "Mouse5"}, {kVkWheelUp, "WheelUp"}, {kVkWheelDown, "WheelDn"},
        {VK_NUMPAD0, "Num0"}, {VK_NUMPAD1, "Num1"},
        {VK_NUMPAD2, "Num2"}, {VK_NUMPAD3, "Num3"}, {VK_NUMPAD4, "Num4"}, {VK_NUMPAD5, "Num5"},
        {VK_NUMPAD6, "Num6"}, {VK_NUMPAD7, "Num7"}, {VK_NUMPAD8, "Num8"}, {VK_NUMPAD9, "Num9"},
        {VK_ADD, "Num+"}, {VK_SUBTRACT, "Num-"}, {VK_MULTIPLY, "Num*"}, {VK_DIVIDE, "Num/"}, {VK_DECIMAL, "Num."},
    };
    if (vk == 0) return "";
    for (const auto& k : kNames)
        if (k.vk == vk) return k.name;
    static char buf[8][8];
    static std::atomic<int> slot{0};
    char* b = buf[slot++ & 7];
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        b[0] = char(vk);
        b[1] = 0;
    } else if (vk >= VK_F1 && vk <= VK_F24) {
        std::snprintf(b, 8, "F%d", vk - VK_F1 + 1);
    } else {
        std::snprintf(b, 8, "#%u", vk);
    }
    return b;
}

uint16_t key_from_name(const char* s) {
    if (!s || !*s || std::strcmp(s, "-") == 0) return 0;
    if (s[0] == '#') return uint16_t(std::atoi(s + 1));
    for (int vk = 1; vk < 256; ++vk)
        if (_stricmp(key_name(uint16_t(vk)), s) == 0) return uint16_t(vk);
    return 0;
}

float pad_value(const RawPad& p, uint8_t input) {
    auto pos = [](int v) { return v > 0 ? float(v) / 32767.0f : 0.0f; };
    auto neg = [](int v) { return v < 0 ? float(-v) / 32768.0f : 0.0f; };
    auto bit = [&](WORD b) { return (p.buttons & b) ? 1.0f : 0.0f; };
    switch (input) {
        case kPadA: return bit(XINPUT_GAMEPAD_A);
        case kPadB: return bit(XINPUT_GAMEPAD_B);
        case kPadX: return bit(XINPUT_GAMEPAD_X);
        case kPadY: return bit(XINPUT_GAMEPAD_Y);
        case kPadLB: return bit(XINPUT_GAMEPAD_LEFT_SHOULDER);
        case kPadRB: return bit(XINPUT_GAMEPAD_RIGHT_SHOULDER);
        case kPadLT: return p.lt / 255.0f;
        case kPadRT: return p.rt / 255.0f;
        case kPadLS: return bit(XINPUT_GAMEPAD_LEFT_THUMB);
        case kPadRS: return bit(XINPUT_GAMEPAD_RIGHT_THUMB);
        case kPadMenu: return bit(XINPUT_GAMEPAD_START);
        case kPadView: return bit(XINPUT_GAMEPAD_BACK);
        case kPadUp: return bit(XINPUT_GAMEPAD_DPAD_UP);
        case kPadDown: return bit(XINPUT_GAMEPAD_DPAD_DOWN);
        case kPadLeft: return bit(XINPUT_GAMEPAD_DPAD_LEFT);
        case kPadRight: return bit(XINPUT_GAMEPAD_DPAD_RIGHT);
        case kPadLsUp: return pos(p.ly);
        case kPadLsDown: return neg(p.ly);
        case kPadLsLeft: return neg(p.lx);
        case kPadLsRight: return pos(p.lx);
        case kPadRsUp: return pos(p.ry);
        case kPadRsDown: return neg(p.ry);
        case kPadRsLeft: return neg(p.rx);
        case kPadRsRight: return pos(p.rx);
        default: return 0.0f;
    }
}

// (issue #80) A key counts as down only once it has been read up: some PCs report keys down for good (a virtual
// HID device or a driver; one report listed F1, F4, F12, PgDn, NumPad+, Scroll Lock and more, held in every
// program). Such a key held PC Settings' close guard (all keys let go) for ever, so the game never saw input
// again, and it opened PC Settings by itself (the F1 edge on the first focused read). A key already held when
// the game starts counts after it is let go and pressed again.
namespace {
std::atomic<bool> g_seen_up[256];
bool async_down(uint16_t vk) {
    if (vk == kVkWheelUp || vk == kVkWheelDown) return window::wheel_pulse(vk == kVkWheelUp ? 1 : -1);
    const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    if (vk >= 256) return down;
    if (!down) {
        g_seen_up[vk].store(true, std::memory_order_relaxed);
        return false;
    }
    return g_seen_up[vk].load(std::memory_order_relaxed);
}
}  // namespace

bool key_down(uint16_t vk) { return vk && async_down(vk); }
bool key_down(uint16_t vk, bool focused) {
    if (!vk) return false;
    if (focused && async_down(vk)) return true;
    return gowc::harness::injected_key_down(vk);
}

// (issue #35) The games turn a stick into a push strength: its length times (1 + cos a) / 2, a its angle from the
// nearest axis, then 0.33..1 stretched to 0..1 (pads.cpp pad_stick_update). That is made for the DualShock's
// square-ish range, where a full diagonal push reads about 0.83 on both axes. A round stick (XInput, DualSense)
// reads 0.71 there: a full diagonal push gave 0.78 and a 90% one 0.67, under the 0.8 at which GOW1 aims Kratos at
// the enemy he pushes toward (target_pick 0x72ff4). Grabs only take the aimed enemy (hit event flag 1), so they
// slid off the soldier in front of him while an old target stood far behind. Widened by 2 / (1 + cos a) the
// strength is the push at every angle; the direction is kept, a full diagonal push reads 0.83 on each axis.
void dualshock_stick(float& x, float& y) {
    const float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    const float r = std::sqrt(x * x + y * y);
    if (!(r > 0.0f)) return;
    const float k = 2.0f * r / (r + (ax > ay ? ax : ay));
    auto clamp1 = [](float v) { return v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v; };
    x = clamp1(x * k);
    y = clamp1(y * k);
}

Ps3Pad map(const RawPad* pad, bool focused) {
    Binding b[kActionCount];
    for (int a = 0; a < kActionCount; ++a) b[a] = get(Action(a));
    float v[kActionCount] = {};
    bool any_key = false;
    // the pad: an input counts as "used" past a third of its range (triggers / sticks), for the icons
    static bool pad_was_used = false, key_was_used = false;
    bool pad_used = false;
    for (int a = 0; a < kActionCount; ++a) {
        for (uint16_t k : b[a].key)
            if (key_down(k, focused)) v[a] = 1.0f, any_key = true;
        if (pad && b[a].pad) {
            const float pv = pad_value(*pad, b[a].pad);
            if (pv > v[a]) v[a] = pv;
        }
    }
    if (pad) {
        for (uint8_t i = 1; i < kPadInputCount; ++i)
            if (pad_value(*pad, i) > 0.35f) pad_used = true;
    }
    // a device counts when it starts being used (so a held key does not fight a moving stick)
    if (any_key && !key_was_used) note_device(kDeviceKeyboard);
    else if (pad_used && !pad_was_used) note_device(pad->ps ? kDevicePsPad : kDevicePad);
    key_was_used = any_key;
    pad_was_used = pad_used;

    Ps3Pad o{};
    auto on = [&](Action a) { return v[a] > 0.5f; };
    auto press = [&](Action a) { return uint8_t((v[a] > 1.0f ? 1.0f : v[a]) * 255.0f); };
    if (on(kSelect)) o.d1 |= 0x01;
    if (on(kL3)) o.d1 |= 0x02;
    if (on(kR3)) o.d1 |= 0x04;
    if (on(kStart)) o.d1 |= 0x08;
    if (on(kUp)) o.d1 |= 0x10;
    if (on(kRight)) o.d1 |= 0x20;
    if (on(kDown)) o.d1 |= 0x40;
    if (on(kLeft)) o.d1 |= 0x80;
    // L2 / R2: the pad map's trigger threshold (XINPUT_GAMEPAD_TRIGGER_THRESHOLD 30 of 255)
    if (v[kL2] > 30.0f / 255.0f) o.d2 |= 0x01;
    if (v[kR2] > 30.0f / 255.0f) o.d2 |= 0x02;
    if (on(kL1)) o.d2 |= 0x04;
    if (on(kR1)) o.d2 |= 0x08;
    if (on(kTriangle)) o.d2 |= 0x10;
    if (on(kCircle)) o.d2 |= 0x20;
    if (on(kCross)) o.d2 |= 0x40;
    if (on(kSquare)) o.d2 |= 0x80;
    // sticks: the old map's bytes ((v + 32768) >> 8, y flipped), in the DualShock's range (issue #35)
    auto axis = [](float f, bool flip) {
        if (f > 1) f = 1;
        if (f < -1) f = -1;
        const int raw = f >= 0 ? int(f * 32767.0f) : int(f * 32768.0f);
        int byte = (raw + 32768) >> 8;
        if (flip) byte = 255 - byte;
        return uint8_t(byte);
    };
    float lx = v[kLsRight] - v[kLsLeft], ly = v[kLsUp] - v[kLsDown];
    float rx = v[kRsRight] - v[kRsLeft], ry = v[kRsUp] - v[kRsDown];
    dualshock_stick(lx, ly);
    dualshock_stick(rx, ry);
    o.lx = axis(lx, false);
    o.ly = axis(ly, true);
    o.rx = axis(rx, false);
    o.ry = axis(ry, true);
    // idle sticks read 0x80 (pad.cpp's idle pad sets y to -1, which flips to 0x80)
    if (v[kLsDown] == 0 && v[kLsUp] == 0) o.ly = 0x80;
    if (v[kRsDown] == 0 && v[kRsUp] == 0) o.ry = 0x80;
    const Action order[12] = {kRight, kLeft, kUp, kDown, kTriangle, kCircle, kCross, kSquare, kL1, kR1, kL2, kR2};
    for (int i = 0; i < 12; ++i) o.press[i] = (i < 10) ? (on(order[i]) ? 0xff : 0) : press(order[i]);
    return o;
}

Device last_device() { return Device(g_device.load()); }
void note_device(Device d) { g_device = d; }

int icon_mode() {
    ensure();
    static const int env = [] {
        const char* e = std::getenv("GOWC_ICON_MODE");   // test aid: auto / xbox / keyboard / ps
        if (!e) return -1;
        if (!_stricmp(e, "xbox")) return 1;
        if (!_stricmp(e, "keyboard")) return 2;
        if (!_stricmp(e, "ps")) return 3;
        return 0;
    }();
    return env >= 0 ? env : g_icon_mode.load();
}
void set_icon_mode(int m) {
    ensure();
    g_icon_mode = m < 0 || m > 3 ? 0 : m;
    settings::save_now();
}
int icon_set() {
    const int m = icon_mode();
    if (m) return m;
    const Device d = last_device();
    return d == kDeviceKeyboard ? 2 : d == kDevicePsPad ? 3 : 1;
}

uint16_t menu_key() {
    ensure();
    return g_menu_key.load();
}
void set_menu_key(uint16_t vk) {
    ensure();
    g_menu_key = vk ? vk : uint16_t(VK_F1);
    settings::save_now();
}

bool load_line(const char* name, const char* value) {
    if (_stricmp(name, "ButtonIcons") == 0) {
        const int m = std::atoi(value);
        g_icon_mode = m < 0 || m > 3 ? 0 : m;
        return true;
    }
    if (_stricmp(name, "ControlsKey") == 0) {
        const uint16_t k = key_from_name(value);
        g_menu_key = k ? k : uint16_t(VK_F1);
        return true;
    }
    if (_strnicmp(name, "Bind.", 5) != 0) return false;
    std::lock_guard lk(g_lock);
    init_defaults();
    for (int a = 0; a < kActionCount; ++a) {
        if (_stricmp(name + 5, kActions[a].id) != 0) continue;
        // "key1,key2,pad"
        char buf[96];
        std::snprintf(buf, sizeof buf, "%s", value);
        char* f[3] = {buf, nullptr, nullptr};
        for (int i = 1; i < 3; ++i) {
            f[i] = f[i - 1] ? std::strchr(f[i - 1], ',') : nullptr;
            if (f[i]) *f[i]++ = 0;
        }
        auto trim = [](char* s) {
            if (!s) return s;
            while (*s == ' ') ++s;
            for (size_t n = std::strlen(s); n && (s[n - 1] == ' ' || s[n - 1] == '\r' || s[n - 1] == '\n'); --n) s[n - 1] = 0;
            return s;
        };
        Binding b{};
        b.key[0] = key_from_name(trim(f[0]));
        b.key[1] = key_from_name(trim(f[1]));
        if (char* p = trim(f[2]))
            for (uint8_t i = 0; i < kPadInputCount; ++i)
                if (_stricmp(p, kPadIds[i]) == 0) b.pad = i;
        g_bind[a] = b;
        return true;
    }
    return true;
}

// a key's name in the file ("#<code>" for names the line's syntax uses)
const char* key_token(uint16_t vk) {
    if (!vk) return "-";
    const char* n = key_name(vk);
    if (std::strpbrk(n, ",=;#") || !*n) {
        static char buf[4][8];
        static int slot = 0;
        char* b = buf[slot++ & 3];
        std::snprintf(b, 8, "#%u", vk);
        return b;
    }
    return n;
}

void save_lines(FILE* f) {
    std::lock_guard lk(g_lock);
    init_defaults();
    std::fputs("; controls (PC): Bind.<PS3 input>=key,key,controller  (keys by name, '-' none; F1 screen in game)\r\n", f);
    std::fprintf(f, "ButtonIcons=%d\r\n", g_icon_mode.load());
    std::fprintf(f, "ControlsKey=%s\r\n", key_token(g_menu_key.load()));
    for (int a = 0; a < kActionCount; ++a) {
        const Binding& b = g_bind[a];
        std::fprintf(f, "Bind.%s=%s,%s,%s\r\n", kActions[a].id, key_token(b.key[0]), key_token(b.key[1]),
                     kPadIds[b.pad < kPadInputCount ? b.pad : 0]);
    }
}

}  // namespace gowc::platform::bindings
