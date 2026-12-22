// SuperMedo God of War Collection PC - cellPad (libio): the controllers. The PC maps the keyboard and XInput
// pads onto port 0 (see the getters as they are added).
#include "sdk/ps3_api.h"
#include "platform/rsx/gcm_state.h"
#include "platform/input_bindings.h"
#include "platform/pc_assist.h"
#include "platform/pc_camera.h"
#include "platform/pc_menu.h"
#include "platform/ps_pad.h"
#include "platform/sdl_pad.h"
#include "platform/settings.h"
#include "platform/harness/harness.h"

#ifdef _WIN32
#include <windows.h>
#include <xinput.h>
#else
#include <chrono>
#include "platform/linux_compat.h"
#include "platform/window.h"
using WORD = uint16_t;
using SHORT = int16_t;
using ULONGLONG = uint64_t;
#define XINPUT_GAMEPAD_TRIGGER_THRESHOLD 30
struct XINPUT_GAMEPAD {
    WORD wButtons = 0;
    uint8_t bLeftTrigger = 0;
    uint8_t bRightTrigger = 0;
    SHORT sThumbLX = 0;
    SHORT sThumbLY = 0;
    SHORT sThumbRX = 0;
    SHORT sThumbRY = 0;
};
struct XINPUT_STATE { uint32_t dwPacketNumber = 0; XINPUT_GAMEPAD Gamepad{}; };
struct XINPUT_VIBRATION { WORD wLeftMotorSpeed = 0; WORD wRightMotorSpeed = 0; };
static inline ULONGLONG GetTickCount64() {
    return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}
static inline uint32_t XInputGetState(uint32_t idx, XINPUT_STATE* st) {
    if (idx != 0 || !st) return 1167;
    gowc::platform::window::LinuxGamepadState gp{};
    if (!gowc::platform::window::poll_gamepad(gp)) return 1167;
    st->Gamepad.wButtons = gp.buttons;
    st->Gamepad.bLeftTrigger = gp.lt;
    st->Gamepad.bRightTrigger = gp.rt;
    st->Gamepad.sThumbLX = gp.lx;
    st->Gamepad.sThumbLY = gp.ly;
    st->Gamepad.sThumbRX = gp.rx;
    st->Gamepad.sThumbRY = gp.ry;
    return 0;
}
static inline uint32_t XInputSetState(uint32_t idx, XINPUT_VIBRATION* v) {
    if (idx == 0 && v) gowc::platform::window::set_gamepad_rumble(v->wLeftMotorSpeed, v->wRightMotorSpeed);
    return 0;
}
#ifndef ERROR_SUCCESS
#define ERROR_SUCCESS 0
#endif
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace gowc;
using namespace gowc::ps3;
namespace bindings = gowc::platform::bindings;
namespace pc_menu = gowc::platform::pc_menu;

namespace {

enum : u32 {
    CELL_PAD_ERROR_ALREADY_INITIALIZED = 0x80121102,
    CELL_PAD_ERROR_UNINITIALIZED = 0x80121103,
    CELL_PAD_ERROR_INVALID_PARAMETER = 0x80121104,
};

u32 g_max_connect = 0;   // 0: not initialized

}  // namespace

// @sdk cellPadInit
s32 cellPadInit(u32 max_connect) {
    if (g_max_connect) return s32(CELL_PAD_ERROR_ALREADY_INITIALIZED);
    if (max_connect == 0 || max_connect > 7) return s32(CELL_PAD_ERROR_INVALID_PARAMETER);
    g_max_connect = max_connect;
    return 0;
}

// @sdk cellPadEnd
s32 cellPadEnd() {
    if (!g_max_connect) return s32(CELL_PAD_ERROR_UNINITIALIZED);
    g_max_connect = 0;
    return 0;
}

// @sdk cellPadGetInfo2
// The PC has one pad on port 0 (keyboard / XInput / a PlayStation controller): connected, PS3-conformant with
// pressure buttons, motion sensors and motors, never intercepted by the system.
s32 cellPadGetInfo2(CellPadInfo2* info) {
    if (!g_max_connect) return s32(CELL_PAD_ERROR_UNINITIALIZED);
    if (!info) return s32(CELL_PAD_ERROR_INVALID_PARAMETER);
    *info = CellPadInfo2{};
    info->max_connect = g_max_connect;
    info->now_connect = 1;
    info->system_info = 0;
    info->port_status[0] = 1;            // CELL_PAD_STATUS_CONNECTED
    // PS3 conformity | press mode | sensor mode | actuator. (issue #25) Without the actuator bit (0x10) the games never
    // drive the motors (pads.cpp pad_read): no vibration in v0.1-v0.1.4
    info->device_capability[0] = 0x17;
    info->device_type[0] = 0;            // standard
    return 0;
}

namespace {

// an XInput stick axis (-32768..32767, y up) as a libpad byte (0..255, 0x80 centred, y down when `flip`)
u16 axis_byte(SHORT v, bool flip) {
    s32 b = (s32(v) + 32768) >> 8;
    if (flip) b = 255 - b;
    return u16(b);
}

u16 pressure(bool on) { return on ? 0xff : 0; }

// PC input beside XInput, as XInput button bits (so one mapping below serves all three):
//  - the keyboard while one of the port's windows has the focus: Enter start, Backspace select, arrows the
//    d-pad, Space / K cross, L circle, J square, I triangle, Q / E L1 / R1, 1 / 3 L2 / R2;
//  - GOWC_PADSCRIPT (tests): "N+M:button[,button];..." holds the buttons during reads N..N+M-1 of port 0
//    (one read per game frame), e.g. "1100+6:cross;1300+6:start"; ls_up / ls_down / ls_left / ls_right and
//    rs_* push a stick all the way (e.g. "2000+300:ls_up" walks forward for 300 frames). W/A/S/D on the
//    keyboard push the left stick. A step whose number starts with 'f' ("f5000+400:ls_up") counts shown
//    frames instead (the clock of GOWC_SHOT): the reads run far ahead of the frames while a level loads.
struct ScriptStep {
    bool flips;          // 'f' before the number: counted in shown frames (the GOWC_SHOT numbers), not reads
    bool ms;             // 't' before the number: counted in milliseconds since the first pad read
    u32 from, count;
    WORD buttons;
    bool l2, r2;
    SHORT lx, ly, rx, ry;
};
bool stick_dir(const char* name, size_t n, ScriptStep& st) {
    static const struct { const char* name; int stick; SHORT x, y; } kDirs[] = {
        {"ls_up", 0, 0, 32767}, {"ls_down", 0, 0, -32768}, {"ls_left", 0, -32768, 0}, {"ls_right", 0, 32767, 0},
        {"rs_up", 1, 0, 32767}, {"rs_down", 1, 0, -32768}, {"rs_left", 1, -32768, 0}, {"rs_right", 1, 32767, 0},
    };
    for (const auto& d : kDirs) {
        if (strlen(d.name) != n || strncmp(d.name, name, n)) continue;
        SHORT& x = d.stick ? st.rx : st.lx;
        SHORT& y = d.stick ? st.ry : st.ly;
        if (d.x) x = d.x;
        if (d.y) y = d.y;
        return true;
    }
    return false;
}
WORD button_bit(const char* name, size_t n, bool& l2, bool& r2) {
    static const struct { const char* name; WORD bit; } kNames[] = {
        {"cross", XINPUT_GAMEPAD_A}, {"circle", XINPUT_GAMEPAD_B}, {"square", XINPUT_GAMEPAD_X},
        {"triangle", XINPUT_GAMEPAD_Y}, {"start", XINPUT_GAMEPAD_START}, {"select", XINPUT_GAMEPAD_BACK},
        {"up", XINPUT_GAMEPAD_DPAD_UP}, {"down", XINPUT_GAMEPAD_DPAD_DOWN}, {"left", XINPUT_GAMEPAD_DPAD_LEFT},
        {"right", XINPUT_GAMEPAD_DPAD_RIGHT}, {"l1", XINPUT_GAMEPAD_LEFT_SHOULDER},
        {"r1", XINPUT_GAMEPAD_RIGHT_SHOULDER}, {"l3", XINPUT_GAMEPAD_LEFT_THUMB}, {"r3", XINPUT_GAMEPAD_RIGHT_THUMB},
        // PC: the controller's own names too (for GOWC_RAWPADSCRIPT: "b" is the B button)
        {"a", XINPUT_GAMEPAD_A}, {"b", XINPUT_GAMEPAD_B}, {"x", XINPUT_GAMEPAD_X}, {"y", XINPUT_GAMEPAD_Y},
        {"lb", XINPUT_GAMEPAD_LEFT_SHOULDER}, {"rb", XINPUT_GAMEPAD_RIGHT_SHOULDER}, {"menu", XINPUT_GAMEPAD_START},
        {"view", XINPUT_GAMEPAD_BACK},
    };
    if (n == 2 && !strncmp(name, "l2", 2)) { l2 = true; return 0; }
    if (n == 2 && !strncmp(name, "r2", 2)) { r2 = true; return 0; }
    for (const auto& k : kNames)
        if (strlen(k.name) == n && !strncmp(k.name, name, n)) return k.bit;
    return 0;
}
// a stick axis set to a value: "lx=-12000" (also ly / rx / ry; y up)
bool stick_value(const char* name, size_t n, ScriptStep& st) {
    if (n < 4 || name[2] != '=') return false;
    SHORT* a = !strncmp(name, "lx", 2) ? &st.lx : !strncmp(name, "ly", 2) ? &st.ly : !strncmp(name, "rx", 2) ? &st.rx
             : !strncmp(name, "ry", 2) ? &st.ry : nullptr;
    if (!a) return false;
    long v = strtol(name + 3, nullptr, 10);
    *a = SHORT(v < -32768 ? -32768 : v > 32767 ? 32767 : v);
    return true;
}
// "N+M:button[,button];..." into steps (numbers + `base`)
void parse_script(const char* p, std::vector<ScriptStep>& out, u32 base) {
    while (p && *p) {
        ScriptStep st{};
        char* e;
        while (*p == ' ' || *p == 10 || *p == 13) ++p;   // spaces / line ends between steps
        if (!*p) break;
        if (*p == 'f') st.flips = true, ++p;
        else if (*p == 't') st.ms = true, ++p;
        st.from = u32(strtoul(p, &e, 10)) + base;
        st.count = 1;
        if (*e == '+') st.count = u32(strtoul(e + 1, &e, 10));
        if (*e == ':') ++e;
        while (*e && *e != ';' && *e != 10 && *e != 13) {
            const char* b = e;
            while (*e && *e != ',' && *e != ';' && *e != 10 && *e != 13 && *e != ' ' && *e != '#') ++e;
            if (!stick_dir(b, size_t(e - b), st) && !stick_value(b, size_t(e - b), st))
                st.buttons |= button_bit(b, size_t(e - b), st.l2, st.r2);
            // s76: a space or "# comment" ends the button name (the scripts' unique tails were read as part of
            // the last name, so "0+6:cross # tag" never pressed cross); a comment runs to the step's end
            if (*e == ' ' || *e == '#') {
                while (*e == ' ') ++e;
                if (*e == '#') while (*e && *e != ';' && *e != 10 && *e != 13) ++e;
            }
            if (*e == ',') ++e;
        }
        out.push_back(st);
        p = *e ? e + 1 : e;
    }
}
const std::vector<ScriptStep>& pad_script() {
    static const std::vector<ScriptStep> steps = [] {
        std::vector<ScriptStep> out;
        parse_script(std::getenv("GOWC_PADSCRIPT"), out, 0);
        return out;
    }();
    return steps;
}
// PC test aid GOWC_RAWPADSCRIPT: the same syntax, but its steps are a controller held in front of the PC
// controls (they go through the player's bindings and the controls screen, like a real XInput pad, even with
// GOWC_SCRIPT_ONLY): a remap test presses "b" and sees what B is bound to
const std::vector<ScriptStep>& raw_pad_script() {
    static const std::vector<ScriptStep> steps = [] {
        std::vector<ScriptStep> out;
        parse_script(std::getenv("GOWC_RAWPADSCRIPT"), out, 0);
        return out;
    }();
    return steps;
}
// GOWC_PADFILE (tests, live steering): a file read again whenever it changes (checked every 50 ms); its text is a
// pad script whose numbers count shown frames from the moment the change was seen ("0+6:cross;10+300:ls_up").
const std::vector<ScriptStep>& pad_file_script() {
    static std::vector<ScriptStep> steps;
    static const char* path = std::getenv("GOWC_PADFILE");
    static ULONGLONG last_check = 0;
    static std::string last_text;
    if (!path) return steps;
    const ULONGLONG now = GetTickCount64();
    if (now - last_check < 50) return steps;
    last_check = now;
    FILE* f = std::fopen(path, "rb");
    if (!f) return steps;
    // (b189) the whole file: a 4 KB read cut a long attack script, so a later rewrite that only changed its
    // tail ("# <random>") was never seen and the steps ran out.
    std::string buf;
    char chunk[4096];
    for (size_t got; (got = std::fread(chunk, 1, sizeof chunk, f)) > 0;) buf.append(chunk, got);
    std::fclose(f);
    const size_t n = buf.size();
    // a writer truncates the file before writing it, so a read can see it empty for a moment;
    // that dropped every held step (an R2 hold let go of a grab). An empty file counts only when it is still
    // empty at the next check (clearing the file still stops the steps).
    static bool empty_seen = false;
    if (n == 0 && !last_text.empty() && !empty_seen) {
        empty_seen = true;
        return steps;
    }
    empty_seen = false;
    if (last_text == buf) return steps;
    last_text = buf;
    steps.clear();
    parse_script(buf.c_str(), steps, u32(rsx::g.flip_count.load()));
    for (ScriptStep& st : steps) st.flips = true;
    std::fprintf(stderr, "padfile at flip %u: %.4095s%c", u32(rsx::g.flip_count.load()), buf.c_str(), 10);
    return steps;
}
// PC harness: pad steps queued by the "pad" command (relative to this read / flip / ms)
const std::vector<ScriptStep>& harness_pad_script(u32 read, u32 flip, u32 now_ms) {
    static std::vector<ScriptStep> steps;
    if (!gowc::harness::enabled()) return steps;
    std::string text;
    bool append = false;
    if (gowc::harness::take_pad_script(text, append)) {
        if (!append) {
            steps.clear();
        } else {
            // drop steps that already ended so repeated appends cannot grow the list without bound
            std::erase_if(steps, [&](const ScriptStep& s) {
                const u32 t = s.flips ? flip : s.ms ? now_ms : read;
                return t >= s.from && t - s.from >= s.count;
            });
        }
        const size_t start = steps.size();
        parse_script(text.c_str(), steps, 0);
        for (size_t i = start; i < steps.size(); ++i)
            steps[i].from += steps[i].flips ? flip : steps[i].ms ? now_ms : read;
    }
    return steps;
}
bool own_window_focused() {
#ifdef _WIN32
    DWORD pid = 0;
    HWND w = GetForegroundWindow();
    if (!w) return false;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
#else
    return gowc::platform::window::has_focus();
#endif
}
// (PC: the keyboard map that was here - Enter start, Backspace select, arrows the d-pad, Space / K cross,
// L circle, J square, I triangle, Q / E L1 / R1, 1 / 3 L2 / R2, W/A/S/D the left stick - is now the default of the
// PC controls, platform/input_bindings.cpp, which maps the keyboard and the XInput pad)

// the pad script's buttons as the PS3 sees them: the fixed map the port always had (cross = A, ...), so scripts
// keep naming PS3 buttons whatever the player bound
bindings::Ps3Pad script_ps3(const XINPUT_GAMEPAD& g) {
    bindings::Ps3Pad o{};
    const WORD b = g.wButtons;
    auto bit = [&](WORD m) { return (b & m) != 0; };
    if (bit(XINPUT_GAMEPAD_BACK)) o.d1 |= 0x01;
    if (bit(XINPUT_GAMEPAD_LEFT_THUMB)) o.d1 |= 0x02;
    if (bit(XINPUT_GAMEPAD_RIGHT_THUMB)) o.d1 |= 0x04;
    if (bit(XINPUT_GAMEPAD_START)) o.d1 |= 0x08;
    if (bit(XINPUT_GAMEPAD_DPAD_UP)) o.d1 |= 0x10;
    if (bit(XINPUT_GAMEPAD_DPAD_RIGHT)) o.d1 |= 0x20;
    if (bit(XINPUT_GAMEPAD_DPAD_DOWN)) o.d1 |= 0x40;
    if (bit(XINPUT_GAMEPAD_DPAD_LEFT)) o.d1 |= 0x80;
    if (g.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) o.d2 |= 0x01;
    if (g.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) o.d2 |= 0x02;
    if (bit(XINPUT_GAMEPAD_LEFT_SHOULDER)) o.d2 |= 0x04;
    if (bit(XINPUT_GAMEPAD_RIGHT_SHOULDER)) o.d2 |= 0x08;
    if (bit(XINPUT_GAMEPAD_Y)) o.d2 |= 0x10;
    if (bit(XINPUT_GAMEPAD_B)) o.d2 |= 0x20;
    if (bit(XINPUT_GAMEPAD_A)) o.d2 |= 0x40;
    if (bit(XINPUT_GAMEPAD_X)) o.d2 |= 0x80;
    // (issue #35) script sticks stand for a pad's: in the DualShock's range like the pads' (input_bindings.cpp)
    auto widen = [](SHORT& x, SHORT& y) {
        auto to_f = [](SHORT v) { return v >= 0 ? f32(v) / 32767.0f : f32(v) / 32768.0f; };
        auto to_s = [](f32 v) { return SHORT(v >= 0.0f ? v * 32767.0f : v * 32768.0f); };
        f32 fx = to_f(x), fy = to_f(y);
        bindings::dualshock_stick(fx, fy);
        x = to_s(fx);
        y = to_s(fy);
    };
    SHORT lx = g.sThumbLX, ly = g.sThumbLY, rx = g.sThumbRX, ry = g.sThumbRY;
    widen(lx, ly);
    widen(rx, ry);
    o.rx = u8(axis_byte(rx, false));
    o.ry = u8(axis_byte(ry, true));
    o.lx = u8(axis_byte(lx, false));
    o.ly = u8(axis_byte(ly, true));
    const bool p[10] = {bit(XINPUT_GAMEPAD_DPAD_RIGHT), bit(XINPUT_GAMEPAD_DPAD_LEFT), bit(XINPUT_GAMEPAD_DPAD_UP),
                        bit(XINPUT_GAMEPAD_DPAD_DOWN), bit(XINPUT_GAMEPAD_Y), bit(XINPUT_GAMEPAD_B),
                        bit(XINPUT_GAMEPAD_A), bit(XINPUT_GAMEPAD_X), bit(XINPUT_GAMEPAD_LEFT_SHOULDER),
                        bit(XINPUT_GAMEPAD_RIGHT_SHOULDER)};
    for (int i = 0; i < 10; ++i) o.press[i] = u8(pressure(p[i]));
    o.press[10] = g.bLeftTrigger;
    o.press[11] = g.bRightTrigger;
    return o;
}

u32 g_reads = 0;   // reads of port 0 (the script's clock)

}  // namespace

// @sdk cellPadGetData
// Port 0 reads the first XInput pad and the keyboard through the PC controls (by default cross = A, circle = B,
// square = X, triangle = Y, L1/R1 the shoulders, L2/R2 the triggers, select = Back). Without them the pad reads as idle.
s32 cellPadGetData(u32 port, CellPadData* data) {
    if (!g_max_connect) return s32(CELL_PAD_ERROR_UNINITIALIZED);
    if (!data || port >= g_max_connect) return s32(CELL_PAD_ERROR_INVALID_PARAMETER);
    *data = CellPadData{};
    data->len = 24;
    for (u32 i = 4; i < 8; ++i) data->button[i] = 0x80;
    if (port != 0) return 0;
    gowc::harness::game_tick();   // PC harness: run queued game-thread commands, or park while paused
    XINPUT_STATE st{};
    // (PC test aid GOWC_SCRIPT_ONLY=1 / PC harness "input_mode": only scripts drive the pad; the keyboard and a real
    // pad are not read, so typing into the window of a scripted run changes nothing)
    const bool script_only = gowc::harness::script_only();
    bool have_pad = !script_only && XInputGetState(0, &st) == ERROR_SUCCESS;
    // (issue #22) a PlayStation controller read directly (ps_pad.h), as the XInput pad, or merged with it (Steam's
    // own copy of the same controller); the icons follow the PlayStation one while it is the one moving
    bindings::RawPad ps{};
    const bool have_ps = !script_only && platform::ps_pad::read(ps);
    // (issue #60) a DirectInput controller (sdl_pad.h), merged the same way
    bindings::RawPad dp{};
    const bool have_dp = !script_only && platform::sdl_pad::read(dp);
    const u32 read = g_reads++;
    static const bool pad_log = std::getenv("GOWC_HEROLOG") != nullptr;   // port debug aid: the script clock
    if (pad_log && read % 1000 == 0) std::fprintf(stderr, "padlog read %u\n", read);
    // the pad script's steps (PS3 buttons, through the port's fixed map: never remapped)
    const std::vector<ScriptStep>& file_steps = pad_file_script();
    static const ULONGLONG t0 = GetTickCount64();
    const u32 flip = u32(rsx::g.flip_count.load());
    const u32 now_ms = u32(GetTickCount64() - t0);
    const std::vector<ScriptStep>& harness_steps = harness_pad_script(read, flip, now_ms);
    XINPUT_GAMEPAD sg{};
    sg.sThumbLY = sg.sThumbRY = -1;   // centred: 0x80 after the y flip, like the idle pad
    bool set_lx = false, set_ly = false, set_rx = false, set_ry = false;
    for (const std::vector<ScriptStep>* list : {&pad_script(), &file_steps, &harness_steps})
        for (const ScriptStep& s : *list) {
            const u32 t = s.flips ? flip : s.ms ? now_ms : read;
            if (t < s.from || t - s.from >= s.count) continue;
            sg.wButtons |= s.buttons;
            if (s.l2) sg.bLeftTrigger = 0xff;
            if (s.r2) sg.bRightTrigger = 0xff;
            if (s.lx) sg.sThumbLX = s.lx, set_lx = true;
            if (s.ly) sg.sThumbLY = s.ly, set_ly = true;
            if (s.rx) sg.sThumbRX = s.rx, set_rx = true;
            if (s.ry) sg.sThumbRY = s.ry, set_ry = true;
        }
    const bindings::Ps3Pad sp = script_ps3(sg);
    // PC harness: advance injected raw keyboard / XInput scripts before pc_menu::poll and bindings::map
    gowc::harness::raw_input_step(read, flip, now_ms);
    // PC: the keyboard and the XInput pad through the player's bindings (platform/input_bindings.h; the defaults are
    // the maps this function had); the controls screen (F1, platform/pc_menu.h) takes the input
    // while it is open
    bindings::RawPad raw{};
    if (have_pad) {
        raw.buttons = st.Gamepad.wButtons;
        raw.lt = st.Gamepad.bLeftTrigger;
        raw.rt = st.Gamepad.bRightTrigger;
        raw.lx = st.Gamepad.sThumbLX;
        raw.ly = st.Gamepad.sThumbLY;
        raw.rx = st.Gamepad.sThumbRX;
        raw.ry = st.Gamepad.sThumbRY;
    }
    if (have_ps) {
        auto busy = [](const bindings::RawPad& p) {
            auto pushed = [](int v) { return v > 12000 || v < -12000; };
            return p.buttons || p.lt > 80 || p.rt > 80 || pushed(p.lx) || pushed(p.ly) || pushed(p.rx) || pushed(p.ry);
        };
        const bool xi_busy = have_pad && busy(raw);
        if (!have_pad) {
            raw = ps;
        } else {
            auto len2 = [](int16_t x, int16_t y) { return s64(x) * x + s64(y) * y; };
            raw.buttons |= ps.buttons;
            raw.lt = raw.lt > ps.lt ? raw.lt : ps.lt;
            raw.rt = raw.rt > ps.rt ? raw.rt : ps.rt;
            // a stick from the controller that pushes it further
            if (len2(ps.lx, ps.ly) > len2(raw.lx, raw.ly)) raw.lx = ps.lx, raw.ly = ps.ly;
            if (len2(ps.rx, ps.ry) > len2(raw.rx, raw.ry)) raw.rx = ps.rx, raw.ry = ps.ry;
        }
        raw.ps = busy(ps) || !xi_busy;
        have_pad = true;
    }
    if (have_dp) {
        if (!have_pad) {
            dp.ps = false;
            raw = dp;
        } else {
            auto len2 = [](int16_t x, int16_t y) { return s64(x) * x + s64(y) * y; };
            raw.buttons |= dp.buttons;
            raw.lt = raw.lt > dp.lt ? raw.lt : dp.lt;
            raw.rt = raw.rt > dp.rt ? raw.rt : dp.rt;
            if (len2(dp.lx, dp.ly) > len2(raw.lx, raw.ly)) raw.lx = dp.lx, raw.ly = dp.ly;
            if (len2(dp.rx, dp.ry) > len2(raw.rx, raw.ry)) raw.rx = dp.rx, raw.ry = dp.ry;
        }
        have_pad = true;
    }
    // (the test aid above: its steps held on the raw pad)
    for (const ScriptStep& s : raw_pad_script()) {
        const u32 t = s.flips ? u32(rsx::g.flip_count.load()) : read;
        if (t < s.from || t - s.from >= s.count) continue;
        raw.buttons |= s.buttons;
        if (s.l2) raw.lt = 0xff;
        if (s.r2) raw.rt = 0xff;
        if (s.lx) raw.lx = s.lx;
        if (s.ly) raw.ly = s.ly;
        if (s.rx) raw.rx = s.rx;
        if (s.ry) raw.ry = s.ry;
    }
    // PC harness: overlay injected raw XInput state (delivered even when script_only is true)
    const bool injected_xpad = gowc::harness::sample_injected_xpad(
        raw.buttons, raw.lt, raw.rt, raw.lx, raw.ly, raw.rx, raw.ry);
    const bool raw_on = have_pad || !raw_pad_script().empty() || injected_xpad;
    const bool focused = !script_only && own_window_focused();
    bindings::Ps3Pad mp{};
    mp.lx = mp.ly = mp.rx = mp.ry = 0x80;
    if (!script_only || raw_on || gowc::harness::enabled()) {
        if (pc_menu::poll(raw_on ? &raw : nullptr, focused)) {
            // the controls screen is open: the game sees an idle pad (pad script steps still go through)
        } else {
            mp = bindings::map(raw_on ? &raw : nullptr, focused);
        }
    }
    bindings::Ps3Pad all{};
    all.d1 = mp.d1 | sp.d1;
    all.d2 = mp.d2 | sp.d2;
    all.rx = set_rx ? sp.rx : mp.rx;
    all.ry = set_ry ? sp.ry : mp.ry;
    all.lx = set_lx ? sp.lx : mp.lx;
    all.ly = set_ly ? sp.ly : mp.ly;
    for (int i = 0; i < 12; ++i) all.press[i] = mp.press[i] > sp.press[i] ? mp.press[i] : sp.press[i];
    // PC feature: the camera options take their controls out of the read (platform/pc_camera.h; nothing when off)
    gowc::platform::pc_camera::filter_pad(all, focused);
    gowc::platform::pc_assist::filter_pad(all);   // PC feature: Auto QTE (platform/pc_assist.h; nothing when off)
    data->button[2] = u16(all.d1);
    data->button[3] = u16(all.d2);
    data->button[4] = all.rx;
    data->button[5] = all.ry;
    data->button[6] = all.lx;
    data->button[7] = all.ly;
    for (int i = 0; i < 12; ++i) data->button[8 + i] = u16(all.press[i]);
    return 0;
}

// (PC feature) the motors at the Vibration strength setting. Both games' hits are one large-motor pulse of 200 for
// 0.1-0.2 s and the small motor stays off (measured, GOWC_RUMBLELOG): strong on a DualShock 3, faint on XInput pads and
// the DualSense. Light 0.6x; Original as the game asks; Strong 1.5x (a hit at full) with the right motor at half the
// left's; Max 2x with the right motor at the left's level. The small motor's on / off stays full, except Light.
static void vibration_levels(u8 game_large, bool game_small, u8& large, u8& small) {
    namespace st = gowc::platform::settings;
    static constexpr struct { u16 large, right; } kLevels[4] = {{154, 0}, {256, 0}, {384, 128}, {512, 256}};   // /256
    const int s = st::get(st::kVibrationStrength);
    const auto& l = kLevels[s < 0 ? 0 : s > 3 ? 3 : s];
    const u32 big = u32(game_large) * l.large / 256, right = u32(game_large) * l.right / 256;
    large = u8(big > 255 ? 255 : big);
    small = u8(right > 255 ? 255 : right);
    if (game_small) small = l.large < 256 ? u8(255 * l.large / 256) : 255;
}

// @sdk cellPadSetActDirect
// The motors go to the first XInput pad and the PlayStation controller (ps_pad.h): the small motor (on / off) to the
// right motor, the large one to the left. (issue #25) Sent when they change (the games ask every frame).
s32 cellPadSetActDirect(u32 port, CellPadActParam* param) {
    if (!g_max_connect) return s32(CELL_PAD_ERROR_UNINITIALIZED);
    if (!param || port >= g_max_connect) return s32(CELL_PAD_ERROR_INVALID_PARAMETER);
    if (port == 0) {
        u8 large = 0, small = 0;
        if (gowc::platform::settings::get(gowc::platform::settings::kVibration))   // PC setting (Options > Vibration)
            vibration_levels(u8(param->motor[1]), param->motor[0] != 0, large, small);
        static u32 last = ~0u;
        static ULONGLONG last_t = 0;
        const u32 now = u32(large) << 8 | small;
        const ULONGLONG t = GetTickCount64();
        // (again every second: a pad plugged in meanwhile gets the motors too)
        if (now != last || t - last_t > 1000) {
            XINPUT_VIBRATION v{};
            v.wLeftMotorSpeed = WORD(large * 257);
            v.wRightMotorSpeed = WORD(small * 257);
            XInputSetState(0, &v);
            platform::ps_pad::rumble(large, small);
            platform::sdl_pad::rumble(large, small);
            // (test aid GOWC_RUMBLELOG=1: each change of the motors, with the shown frame)
            static const bool log_on = [] { const char* e = std::getenv("GOWC_RUMBLELOG"); return e && *e && *e != '0'; }();
            if (log_on && now != last)
                std::fprintf(stderr, "rumble at flip %u: large %u small %u\n", u32(rsx::g.flip_count.load()), u32(large), u32(small));
            last = now;
            last_t = t;
        }
    }
    return 0;
}
