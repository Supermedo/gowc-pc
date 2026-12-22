// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the camera options (see pc_camera.h).
#include "platform/pc_camera.h"

#ifdef _WIN32
#include <windows.h>
#else
// (Linux, PR #67: the few Windows calls this file makes, on #67's keyboard state; the desktop cursor is not read,
// so photo mode looks with the right stick only there)
#include <chrono>
#include "platform/input_bindings.h"
#include "platform/linux_compat.h"
#ifndef VK_F2
#define VK_F2 0x71
#endif
#ifndef VK_F3
#define VK_F3 0x72
#endif
union LARGE_INTEGER { long long QuadPart; };
static inline void QueryPerformanceFrequency(LARGE_INTEGER* f) { f->QuadPart = 1000000000LL; }
static inline void QueryPerformanceCounter(LARGE_INTEGER* t) {
    t->QuadPart = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
using ULONGLONG = unsigned long long;
static inline unsigned long long GetTickCount64() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
static inline short GetAsyncKeyState(int vk) { return gowc::platform::bindings::key_down(uint16_t(vk)) ? short(0x8000) : 0; }
struct POINT { long x = 0, y = 0; };
static inline bool GetCursorPos(POINT*) { return false; }
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "platform/pc_menu.h"
#include "platform/settings.h"

namespace gowc::platform::pc_camera {
namespace {

namespace st = gowc::platform::settings;

// (PC test aid GOWC_FREECAM, never in the player's menu) the debug free camera: 1 F3 (or an R3 tap while photo
// mode is off) toggles it in play, 2 on at once. The world keeps running and the HUD stays.
int free_cam_var() {
    static const int v = [] { const char* e = std::getenv("GOWC_FREECAM"); if (!e || !*e || *e == '0') return 0; return std::atoi(e) > 1 ? std::atoi(e) : 1; }();
    return v;
}

constexpr float kPi = 3.14159265f;
constexpr float kDeg = kPi / 180.0f;

// PS3 libpad digital bits (input_bindings.cpp map())
constexpr uint32_t kD1Select = 0x01, kD1L3 = 0x02, kD1R3 = 0x04, kD1Start = 0x08, kD1Up = 0x10, kD1Right = 0x20,
                   kD1Down = 0x40, kD1Left = 0x80;
constexpr uint32_t kD2L2 = 0x01, kD2R2 = 0x02, kD2L1 = 0x04, kD2R1 = 0x08, kD2Triangle = 0x10, kD2Circle = 0x20,
                   kD2Cross = 0x40, kD2Square = 0x80;

// ---- small vector helpers (native floats)
struct V3 { float x, y, z; };
V3 row(const float* m, int r) { return {m[r * 4], m[r * 4 + 1], m[r * 4 + 2]}; }
void set_row(float* m, int r, V3 v) { m[r * 4] = v.x, m[r * 4 + 1] = v.y, m[r * 4 + 2] = v.z; }
V3 add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 mul(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float len(V3 a) { return std::sqrt(dot(a, a)); }
V3 norm(V3 a) {
    const float l = len(a);
    return l > 1e-12f ? mul(a, 1.0f / l) : a;
}
// v turned by `a` radians about the unit axis k (Rodrigues)
V3 rotate(V3 v, V3 k, float a) {
    const float c = std::cos(a), s = std::sin(a);
    return add(add(mul(v, c), mul(cross(k, v), s)), mul(k, dot(k, v) * (1.0f - c)));
}
// the matrix's axes turned about `axis` through `pivot` (the position too)
void orbit(float* m, V3 pivot, V3 axis, float a) {
    if (a == 0.0f) return;
    for (int r = 0; r < 3; ++r) set_row(m, r, rotate(row(m, r), axis, a));
    set_row(m, 3, add(pivot, rotate(sub(row(m, 3), pivot), axis, a)));
}
// the axes made orthonormal again (z kept, x from y x z)
void orthonormal(float* m) {
    const V3 z = norm(row(m, 2));
    const V3 x = norm(cross(row(m, 1), z));
    const V3 y = cross(z, x);
    set_row(m, 0, x), set_row(m, 1, y), set_row(m, 2, z);
}
bool finite(const float* m) {
    for (int i = 0; i < 16; ++i)
        if (!std::isfinite(m[i])) return false;
    return true;
}

// real seconds since the last call through this clock (capped: a hitch does not throw the camera)
struct Clock {
    LARGE_INTEGER last{};
    float step() {
        static LARGE_INTEGER freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(freq.QuadPart)) : 0.0f;
        last = now;
        return std::clamp(dt, 0.0f, 0.1f);
    }
    void reset() { last.QuadPart = 0; }
};

// ---- the input taken from the pad (filter_pad) for the cameras
struct Input {
    float lx = 0, ly = 0, rx = 0, ry = 0;   // -1..1, y up
    uint32_t d1 = 0, d2 = 0;                // held
    uint32_t e1 = 0, e2 = 0;                // pressed this read
    float mouse_dx = 0, mouse_dy = 0;       // pixels, dragging with the left mouse button (photo / free camera)
};
Input g_in;

float stick(uint8_t b, bool flip) {
    float f = (float(b) - 128.0f) / 127.0f;
    if (flip) f = -f;
    f = std::clamp(f, -1.0f, 1.0f);
    // a small dead zone over the bindings' own (a resting stick at 0x7f / 0x80 is 0)
    const float a = std::fabs(f);
    if (a < 0.12f) return 0.0f;
    return std::copysign((a - 0.12f) / 0.88f, f);
}

// ---- the flying camera (photo mode and the debug free camera)
enum Mode { kOff, kStarting, kFlying, kLanding };
std::atomic<int> g_photo{kOff};   // photo mode's state
std::atomic<int> g_free{kOff};    // the debug free camera's state (kOff / kStarting / kFlying)
std::atomic<bool> g_help{true};   // photo mode's help shown
uint64_t g_reads = 0, g_play_read = ~0ull >> 1;
std::atomic<uint64_t> g_play_ms{0};  // (issue #111) when the game last ran a playing frame (GetTickCount64)
std::atomic<uint64_t> g_ctl_ms{0};   // (the overlay) when the Controller Display was last drawn (GetTickCount64)
std::atomic<uint64_t> g_game_ms{0};  // when the game was last in play or a menu over it (note_flow)
std::atomic<bool> g_flow_seen{false};   // a game's flow runs (not the launcher, gamesel.exe, whose Back is Circle)
bool g_guard = false;             // after a toggle: the pad stays idle until everything is let go
bool g_f2_was = false, g_f3_was = false;

struct Fly {
    float m[16]{};
    float fov = 0.95f;
    V3 start{};
    float saved_m[16]{};
    float saved_fov = 0.95f;
    Clock clock;

    void begin(const float* cm, float cfov) {
        std::memcpy(m, cm, sizeof m);
        std::memcpy(saved_m, cm, sizeof saved_m);
        fov = saved_fov = cfov;
        orthonormal(m);
        start = row(m, 3);
        clock.reset();
        clock.step();
    }
    // one frame of the controls: LS moves, RS (or a left-button mouse drag) looks, L2 / R2 down / up, L1 slow, R1
    // fast, d-pad up / down the field of view, left / right roll, Triangle back to the start; `radius`: how far from
    // the start it may go (0: anywhere)
    void frame(const Input& in, float radius) {
        const float dt = clock.step();
        if (in.e2 & kD2Triangle) {
            std::memcpy(m, saved_m, sizeof m);
            orthonormal(m);
            fov = saved_fov;
            return;
        }
        float speed = 300.0f;   // world units a second (Kratos is about 100 high)
        if (in.d2 & kD2R1) speed *= 4.0f;
        if (in.d2 & kD2L1) speed *= 0.2f;
        const float turn = 1.6f * dt;   // radians a second at full stick
        float yaw = -in.rx * turn - in.mouse_dx * 0.003f;
        float pitch = in.ry * turn - in.mouse_dy * 0.003f;
        float roll = 0.0f;
        if (in.d1 & kD1Left) roll += 0.6f * dt;
        if (in.d1 & kD1Right) roll -= 0.6f * dt;
        const V3 pos = row(m, 3);
        orbit(m, pos, V3{0, 1, 0}, yaw);
        orbit(m, pos, norm(row(m, 0)), pitch);
        orbit(m, pos, norm(row(m, 2)), roll);
        orthonormal(m);
        const V3 x = row(m, 0), z = row(m, 2);
        float up = 0.0f;
        if (in.d2 & kD2R2) up += 1.0f;
        if (in.d2 & kD2L2) up -= 1.0f;
        // (on the level: the stick moves along the ground's plane, L2 / R2 alone change the height)
        V3 fwd = norm(V3{-z.x, 0.0f, -z.z}), side = norm(V3{x.x, 0.0f, x.z});
        if (len(V3{z.x, 0.0f, z.z}) < 1e-3f) fwd = norm(V3{row(m, 1).x, 0.0f, row(m, 1).z});   // looking straight down
        V3 move = add(add(mul(side, in.lx), mul(fwd, in.ly)), V3{0, up, 0});
        V3 p = add(pos, mul(move, speed * dt));
        if (radius > 0.0f) {
            const V3 d = sub(p, start);
            const float l = len(d);
            if (l > radius) p = add(start, mul(d, radius / l));
        }
        set_row(m, 3, p);
        m[3] = m[7] = m[11] = 0.0f;
        m[15] = 1.0f;
        // the field of view: 10 .. 120 degrees
        if (in.d1 & kD1Up) fov *= std::exp(-0.8f * dt);
        if (in.d1 & kD1Down) fov *= std::exp(0.8f * dt);
        fov = std::clamp(fov, 10.0f * kDeg, 120.0f * kDeg);
    }
};
Fly g_fly;
constexpr float kPhotoRadius = 2500.0f;   // photo mode stays near where it started (what is far may not be loaded)

// ---- the nudge
struct Nudge {
    float yaw = 0, pitch = 0;   // degrees now
    float tyaw = 0, tpitch = 0; // degrees wanted (from the stick, 0 when let go)
    Clock clock;
} g_nudge;
constexpr float kNudgeYaw = 14.0f, kNudgePitch = 9.0f;   // degrees at full stick

bool key_edge(int vk, bool focused, bool& was) {
    const bool now = focused && (GetAsyncKeyState(vk) & 0x8000) != 0;
    const bool e = now && !was;
    was = now;
    return e;
}

// ---- the controller presets as layouts
// the actions Custom moves between buttons: the ones the diagram labels on their own (R2 and the d-pad read "LOCKED"
// there and cannot be told apart); their pad bit (word 2), pressure byte and the PS3 input whose icon shows them
struct Remap { uint32_t bit; int press; int action; Label label; };
constexpr int kRemapCount = 7;
const Remap kRemap[kRemapCount] = {
    {kD2Triangle, 4, bindings::kTriangle, kLabelTriangle}, {kD2Circle, 5, bindings::kCircle, kLabelCircle},
    {kD2Cross, 6, bindings::kCross, kLabelCross},          {kD2Square, 7, bindings::kSquare, kLabelSquare},
    {kD2L1, 8, bindings::kL1, kLabelL1},                   {kD2R1, 9, bindings::kR1, kLabelR1},
    {kD2L2, 10, bindings::kL2, kLabelL2},
};
// the actions' names as the diagrams write them (GOW1, GOW2), in kRemap order
const char* const kActionNames[2][kRemapCount] = {
    {"Heavy Attack", "Grab", "Jump", "Normal Attack", "Block", "Action / Interact", "Use Magic"},
    {"Heavy Attack", "Grab", "Jump", "Light Attack", "Block", "Action/Interact", "Use Magic"},
};
std::atomic<int> g_game{1};   // which game draws the Controller Display (note_controller_screen)

struct Layout {
    int stick = 0;              // the right stick: 0 rolls, 1 the camera (L1 + left stick rolls), 2 Southpaw
    bool rage_r3 = false;       // R3 alone is Rage (L3 + R3 then photo mode)
    bool circle_back = false;   // Circle goes back in menus
    bool start_pause = false;   // Start pauses, Select opens the menus
    uint8_t on[kRemapCount];    // the button (kRemap index) each action is on
    bool moved() const {
        for (int i = 0; i < kRemapCount; ++i)
            if (on[i] != i) return true;
        return false;
    }
    bool classic() const { return !stick && !rage_r3 && !circle_back && !start_pause && !moved(); }
    int action_on(int button) const {   // the action on a button
        for (int i = 0; i < kRemapCount; ++i)
            if (on[i] == button) return i;
        return button;
    }
};

Layout layout_of(int pre) {
    Layout l;
    for (int i = 0; i < kRemapCount; ++i) l.on[i] = uint8_t(i);
    switch (pre) {
    case kClassicPlus: l.circle_back = l.start_pause = true; break;
    case kModern: l.stick = 1, l.rage_r3 = l.circle_back = l.start_pause = true; break;
    case kSouthpaw: l.stick = 2, l.rage_r3 = l.circle_back = l.start_pause = true; break;
    case kCustom: {
        const int f = st::get(st::kCustomFlags), b = st::get(st::kCustomButtons);
        l.stick = std::min(f & 3, 2);
        l.rage_r3 = (f & 4) != 0, l.circle_back = (f & 8) != 0, l.start_pause = (f & 16) != 0;
        bool used[8] = {};
        bool ok = true;
        for (int i = 0; i < kRemapCount; ++i) {
            const int k = (b >> (3 * i)) & 7;
            ok = ok && k < kRemapCount && !used[k];
            if (k < 8) used[k] = true;
            l.on[i] = uint8_t(k);
        }
        if (!ok)   // (not a permutation: each action back on its own button)
            for (int i = 0; i < kRemapCount; ++i) l.on[i] = uint8_t(i);
        break;
    }
    default: break;
    }
    return l;
}
Layout layout() { return layout_of(std::clamp(st::get(st::kControlPreset), 0, kPresets - 1)); }

void store_custom(const Layout& l) {
    int b = 0;
    for (int i = 0; i < kRemapCount; ++i) b |= l.on[i] << (3 * i);
    st::set(st::kCustomButtons, b);
    st::set(st::kCustomFlags, l.stick | (l.rage_r3 ? 4 : 0) | (l.circle_back ? 8 : 0) | (l.start_pause ? 16 : 0) | 0x80);
}

// a preset chosen; Custom, the first time, starts as a copy of the preset it was entered from
void set_preset(int pre) {
    if (pre == kCustom && !(st::get(st::kCustomFlags) & 0x80)) store_custom(layout());
    st::set(st::kControlPreset, pre);
}

// in play: each action pressed on the button it is on (the pad's actions put on the buttons Custom moved them to)
void apply_remap(bindings::Ps3Pad& p, const Layout& l) {
    uint32_t d2 = p.d2;
    uint8_t press[12];
    std::memcpy(press, p.press, sizeof press);
    for (int i = 0; i < kRemapCount; ++i) d2 &= ~kRemap[i].bit;
    for (int f = 0; f < kRemapCount; ++f) {
        const Remap& from = kRemap[l.on[f]];
        if (p.d2 & from.bit) d2 |= kRemap[f].bit;
        press[kRemap[f].press] = p.press[from.press];
    }
    p.d2 = d2;
    std::memcpy(p.press, press, sizeof press);
}

// ---- Custom's editor (on the Controller Display): rows 0..6 the actions, then the extras and the reset
enum EdRow { kEdStick = kRemapCount, kEdRage, kEdBack, kEdPause, kEdReset, kEdRows };
std::atomic<bool> g_ed_open{false}, g_ed_capture{false};
std::atomic<int> g_ed_row{0};
bool g_ed_guard = false;   // after closing: the screen sees nothing until everything is let go
ULONGLONG g_ed_capture_ms = 0;

void editor_input(const bindings::Ps3Pad& p, uint32_t e1, uint32_t e2, ULONGLONG now_ms) {
    Layout l = layout_of(kCustom);
    if (g_ed_capture) {
        // the next of the seven buttons pressed takes the row's action; the action that was on it goes where the row's
        // was (a swap: no action is left without a button). Start / Select (or 6 s) give up.
        for (int b = 0; b < kRemapCount; ++b)
            if (e2 & kRemap[b].bit) {
                const int f = g_ed_row, g = l.action_on(b);
                std::swap(l.on[f], l.on[g]);
                store_custom(l);
                g_ed_capture = false;
                return;
            }
        if ((e1 & (kD1Start | kD1Select)) || now_ms - g_ed_capture_ms > 6000) g_ed_capture = false;
        return;
    }
    int row = g_ed_row;
    if (e1 & kD1Up) row = (row + kEdRows - 1) % kEdRows;
    if (e1 & kD1Down) row = (row + 1) % kEdRows;
    g_ed_row = row;
    const bool change = (e1 & (kD1Left | kD1Right)) || (e2 & kD2Cross);
    const int dir = (e1 & kD1Left) ? -1 : 1;
    if (row < kRemapCount) {
        if (e2 & kD2Cross) g_ed_capture = true, g_ed_capture_ms = now_ms;
    } else if (row == kEdStick && change) {
        l.stick = (l.stick + dir + 3) % 3;
        store_custom(l);
    } else if (row == kEdRage && change) {
        l.rage_r3 = !l.rage_r3;
        store_custom(l);
    } else if (row == kEdBack && change) {
        l.circle_back = !l.circle_back;
        store_custom(l);
    } else if (row == kEdPause && change) {
        l.start_pause = !l.start_pause;
        store_custom(l);
    } else if (row == kEdReset && (e2 & kD2Cross)) {
        store_custom(layout_of(kClassic));
    }
    if (e2 & (kD2Circle | kD2Triangle)) {   // done
        g_ed_open = false;
        g_ed_guard = true;
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------
// the pad

void filter_pad(bindings::Ps3Pad& p, bool focused) {
    ++g_reads;
    const ULONGLONG now_ms = GetTickCount64();
    const bool in_play = g_reads - g_play_read <= 3;
    // the games' Controller Display is up (and the game is not in play): d-pad left / right step through the presets,
    // Square switches photo mode, Cross (Custom) opens its editor (the screen itself has only Back). Those buttons are
    // kept from the game while it is up, and all of them while the editor is.
    // (by time: the front end reads the pad more than once a frame)
    if (now_ms - g_ctl_ms.load() < 150 && !in_play) {
        static uint32_t was1 = 0, was2 = 0;
        const uint32_t e1 = p.d1 & ~was1, e2 = p.d2 & ~was2;
        was1 = p.d1, was2 = p.d2;
        auto idle = [&p] {
            p = bindings::Ps3Pad{};
            p.lx = p.ly = p.rx = p.ry = 0x80;
        };
        if (g_ed_open) {
            editor_input(p, e1, e2, now_ms);
            idle();
            return;
        }
        if (g_ed_guard) {
            if (!p.d1 && !p.d2) g_ed_guard = false;
            idle();
            return;
        }
        if (e1 & kD1Right) set_preset((preset() + 1) % kPresets);
        if (e1 & kD1Left) set_preset((preset() + kPresets - 1) % kPresets);
        if (e2 & kD2Square) st::set(st::kPhotoMode, st::get(st::kPhotoMode) ? 0 : 1);
        if (e1 & kD1Select) {   // the bindings (keys, controller inputs, icons) over the page
            pc_menu::open(pc_menu::kBindings);
            idle();
            return;
        }
        if (preset() == kCustom && (e2 & kD2Cross)) {
            g_ed_open = true, g_ed_capture = false, g_ed_row = 0;
            idle();
            return;
        }
        p.d1 &= ~(kD1Left | kD1Right);
        p.d2 &= ~kD2Square;
        p.press[0] = p.press[1] = p.press[7] = 0;   // (right, left, square pressures)
        if (preset() == kCustom) p.d2 &= ~kD2Cross, p.press[6] = 0;
        // (the screen's Back: the layout's Circle too)
        if (layout().circle_back && (p.d2 & kD2Circle)) {
            p.d2 = (p.d2 & ~kD2Circle) | kD2Triangle;
            p.press[4] = std::max(p.press[4], p.press[5]);
            p.press[5] = 0;
        }
        return;
    }
    g_ed_open = false;   // (the screen went away)
    const Layout lay = layout();
    const bool modern = lay.rage_r3;            // (R3 Rage, L3 + R3 photo mode)
    const bool photo_on = st::get(st::kPhotoMode) != 0;
    const int free_var = free_cam_var();
    // (all off: the pad is left as it is)
    if (!photo_on && !free_var && lay.classic() && g_photo == kOff && g_free == kOff && !g_guard) {
        g_f2_was = g_f3_was = false;
        return;
    }
    const bool in_game = now_ms - g_game_ms.load() < 250;   // in play or a menu over it (note_flow)

    // Classic+ and up: Start pauses and Select opens the menus, in the game and its menus (the games have them the
    // other way round: Select pauses, Start opens Power Up / the move list)
    if (lay.start_pause && in_game) {
        const uint32_t sel = p.d1 & kD1Select, sta = p.d1 & kD1Start;
        p.d1 = (p.d1 & ~(kD1Select | kD1Start)) | (sel ? kD1Start : 0) | (sta ? kD1Select : 0);
    }
    // Custom: the actions on the buttons they were moved to, in play
    if (lay.moved() && in_play) apply_remap(p, lay);
    // Southpaw: the sticks swapped in play
    if (lay.stick == 2 && in_play) {
        std::swap(p.lx, p.rx);
        std::swap(p.ly, p.ry);
    }

    // R3 / L3 + R3: photo mode's button (Classic, Classic+: an R3 tap; Modern, Southpaw: L3 + R3 together) and Modern's
    // Rage on R3 alone (sent to the game as L3 + R3)
    bool photo_button = false;
    bool rage_now = false;     // (Classic) L3 + R3 held: the game's Rage, R3 left to it
    bool l3r3_ours = false;    // (Modern) L3 / R3 kept from the game this read
    if (!modern) {
        static ULONGLONG down_at = 0;
        static bool r3_was = false, moved = false;
        rage_now = (p.d1 & kD1L3) != 0;
        const bool r3 = (p.d1 & kD1R3) != 0 && !rage_now;
        if (r3 && !r3_was) down_at = now_ms, moved = false;
        if (rage_now) moved = true;
        if (r3 && (stick(p.rx, false) != 0.0f || stick(p.ry, true) != 0.0f)) moved = true;
        if (!r3 && r3_was && !moved && now_ms - down_at < 350) photo_button = true;
        r3_was = r3;
    } else {
        // a lone R3 waits a moment for L3 (the two never land on the same read): L3 joins within kJoin ms (and 2 reads),
        // photo mode; else Rage, held for the game kRageHold ms and at least 4 reads (the game looks for L3 + R3 with
        // one of them new; by time and by reads, so it holds at any frame rate and when stepped)
        constexpr ULONGLONG kJoin = 120, kRageHold = 120;
        static ULONGLONG r3_at = 0, rage_until = 0;
        static uint64_t r3_read = 0, rage_read = 0;
        static bool r3_was = false, pending = false, combo = false;
        const bool l3 = (p.d1 & kD1L3) != 0, r3 = (p.d1 & kD1R3) != 0;
        if (r3 && !r3_was && !combo) pending = !l3, r3_at = now_ms, r3_read = g_reads;
        if (l3 && r3 && !combo && (pending || !r3_was)) {   // (R3 still waiting, or pressed onto a held L3)
            combo = true;
            pending = false;
            photo_button = true;
        }
        if (combo && !l3 && !r3) combo = false;
        if (pending && ((now_ms - r3_at >= kJoin && g_reads - r3_read >= 2) || !r3)) {
            pending = false;
            rage_until = now_ms + kRageHold;
            rage_read = g_reads;
        }
        r3_was = r3;
        l3r3_ours = true;
        p.d1 &= ~kD1R3;
        if (combo) p.d1 &= ~kD1L3;
        if (rage_read && (now_ms < rage_until || g_reads - rage_read < 4)) p.d1 |= kD1L3 | kD1R3;
    }
    const bool f2 = key_edge(VK_F2, focused, g_f2_was);
    const bool f3 = key_edge(VK_F3, focused, g_f3_was);

    // the cameras' input this read
    Input in;
    in.lx = stick(p.lx, false), in.ly = stick(p.ly, true);
    in.rx = stick(p.rx, false), in.ry = stick(p.ry, true);
    in.e1 = p.d1 & ~g_in.d1;
    in.e2 = p.d2 & ~g_in.d2;
    in.d1 = p.d1, in.d2 = p.d2;
    {
        static POINT last{};
        static bool dragging = false;
        POINT now{};
        const bool drag = focused && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 && GetCursorPos(&now);
        if (drag && dragging) in.mouse_dx = float(now.x - last.x), in.mouse_dy = float(now.y - last.y);
        dragging = drag;
        last = now;
    }

    // photo mode: on with its button / F2 in play; off with the same or Circle
    if (g_photo == kStarting || g_photo == kFlying) {
        if (photo_button || f2 || (in.e2 & kD2Circle)) {
            g_photo = kLanding;
            g_guard = true;
        } else if (in.e2 & kD2Square) {
            g_help = !g_help;
        }
    } else if (photo_on && in_play && g_free == kOff && g_photo == kOff && (photo_button || f2)) {
        g_photo = kStarting;
        g_help = true;
        g_guard = true;
    }
    // the debug free camera
    const bool photo_busy = g_photo != kOff;
    if (free_var >= 2 && g_free == kOff && !photo_busy) g_free = kStarting;
    else if (!free_var && g_free != kOff) g_free = kOff;
    else if (free_var == 1 && !photo_busy && (f3 || (photo_button && !photo_on)) && (g_free != kOff || in_play))
        g_free = g_free == kOff ? kStarting : kOff, g_guard = true;

    g_in = in;
    const bool flying = g_photo != kOff || g_free != kOff;
    if (g_guard) {
        // the press that toggled is not the game's (nor the camera's)
        if (!p.d1 && !p.d2) g_guard = false;
        if (!flying) {
            p = bindings::Ps3Pad{};
            p.lx = p.ly = p.rx = p.ry = 0x80;
            return;
        }
    }
    if (flying) {
        // the game sees an idle pad
        p = bindings::Ps3Pad{};
        p.lx = p.ly = p.rx = p.ry = 0x80;
        return;
    }
    // Classic+ and up: Circle goes back in menus (as Triangle, which still does too)
    if (lay.circle_back && g_flow_seen && !in_play && (p.d2 & kD2Circle)) {
        p.d2 = (p.d2 & ~kD2Circle) | kD2Triangle;
        p.press[4] = std::max(p.press[4], p.press[5]);   // (triangle, circle pressures)
        p.press[5] = 0;
    }
    if (lay.stick >= 1 && in_play) {
        // the right stick looks around (the nudge); L1 held, then the left stick tilted, rolls: the game gets it as
        // the right stick (L1 stays held, so Kratos rolls out of his block, which both games allow). Left to the game:
        // L1 + R1 (its own combinations, e.g. GOW2's under water) and a left stick already tilted when L1 went down
        // (running into a block stays a block).
        static bool armed = false;
        const bool l1 = (p.d2 & kD2L1) != 0 && (p.d2 & kD2R1) == 0;
        const bool ls_centred = in.lx == 0.0f && in.ly == 0.0f;
        if (!l1) armed = false;
        else if (ls_centred) armed = true;
        g_nudge.tyaw = -in.rx * kNudgeYaw;
        g_nudge.tpitch = in.ry * kNudgePitch;
        p.rx = p.ry = 0x80;
        if (armed && !ls_centred) {
            p.rx = p.lx, p.ry = p.ly;
            p.lx = p.ly = 0x80;
        }
    } else {
        g_nudge.tyaw = g_nudge.tpitch = 0.0f;
    }
    // (Classic, Classic+: the R3 taps above are not the game's while photo mode or the free camera is on; L3 + R3 held
    // stays the game's Rage)
    if (!l3r3_ours && !rage_now && (photo_on || free_var)) p.d1 &= ~kD1R3;
}

// ---------------------------------------------------------------------------------------------------------
// the games' hooks

void note_play_frame() {
    g_play_read = g_reads;
    g_play_ms = GetTickCount64();
}

float hud_opacity() {
    const int o = st::get(st::kHudOpacity);
    if (o >= 100) return 1.0f;
    return GetTickCount64() - g_play_ms.load() < 150 ? float(o < 0 ? 0 : o) / 100.0f : 1.0f;
}

void note_flow(bool in_game) {
    g_flow_seen = true;
    g_game_ms = in_game ? GetTickCount64() : 0;
}

int preset() { return std::clamp(st::get(st::kControlPreset), 0, kPresets - 1); }

bool back_is_circle() { return g_flow_seen && layout().circle_back && g_reads - g_play_read > 3; }

const char* diagram_label(Label which, bool compact) {
    const Layout l = layout();
    if (l.classic()) return nullptr;
    // (the labels other than the right stick's are common words: changed only while the screen is up)
    if (which != kLabelRightStick && GetTickCount64() - g_ctl_ms.load() >= 150) return nullptr;
    switch (which) {
    case kLabelRightStick: return l.stick == 2 ? "Walk / Run" : l.stick == 1 ? "Camera" : nullptr;
    case kLabelLeftStick: return l.stick == 2 ? "Camera" : nullptr;
    case kLabelSelect: return l.start_pause ? "Menus" : nullptr;
    case kLabelStart: return l.start_pause ? "Pause" : nullptr;
    default: break;
    }
    // a button's label: the action now on it (Block, when L1 + the left stick rolls: "Block / Roll")
    int b = 0;
    while (b < kRemapCount && kRemap[b].label != which) ++b;
    if (b == kRemapCount) return nullptr;
    const int f = l.action_on(b);
    const bool roll = f == 4 && l.stick >= 1;
    if (f == b && !roll) return nullptr;
    if (roll) return compact ? "Block/Roll" : "Block / Roll";
    return kActionNames[compact ? 1 : 0][f];
}

void note_controller_screen(int game) {
    g_game = game;
    // (just come to the page, the keyboard used last: its bindings at once, over the diagram)
    const ULONGLONG now = GetTickCount64();
    if (now - g_ctl_ms.load() > 500 && g_reads - g_play_read > 3 && bindings::last_device() == bindings::kDeviceKeyboard)
        pc_menu::open(pc_menu::kBindings);
    if (g_reads - g_play_read <= 3) return;   // (in play: a tutorial showing the same label, not the screen)
    g_ctl_ms = GetTickCount64();
}

bool photo_active() { return g_photo != kOff; }

bool hud_hidden() { return g_photo != kOff && g_photo != kLanding; }

bool gameplay(float m[16], float* fov, const float* focus, float weight) {
    if (!finite(m) || !std::isfinite(*fov)) return false;
    weight = std::isfinite(weight) ? std::clamp(weight, 0.0f, 1.0f) : 1.0f;
    float orig[16], orig_fov = *fov;
    std::memcpy(orig, m, sizeof orig);
    // the debug free camera replaces the whole view
    if (g_free == kStarting) {
        g_fly.begin(m, *fov);
        g_free = kFlying;
    }
    if (g_free == kFlying) {
        g_fly.frame(g_in, 0.0f);
        g_in.e1 = g_in.e2 = 0;
        g_in.mouse_dx = g_in.mouse_dy = 0;
        std::memcpy(m, g_fly.m, sizeof g_fly.m);
        *fov = g_fly.fov;
        return true;
    }
    bool changed = false;
    // the distance: along the line from the point looked at
    const int dist = st::get(st::kCameraDistance);
    if (focus && dist != 100) {
        const V3 f{focus[0], focus[1], focus[2]};
        set_row(m, 3, add(f, mul(sub(row(m, 3), f), float(dist) / 100.0f)));
        changed = true;
    }
    // the nudge: an orbit about the point (about the camera itself when there is none), springing back
    const float dt = g_nudge.clock.step();
    const bool nudge = layout().stick >= 1;   // (the Modern right stick)
    if (nudge || g_nudge.yaw != 0.0f || g_nudge.pitch != 0.0f) {
        if (!nudge) g_nudge.tyaw = g_nudge.tpitch = 0.0f;
        const float k = 1.0f - std::exp(-dt * 10.0f);
        g_nudge.yaw += (g_nudge.tyaw - g_nudge.yaw) * k;
        g_nudge.pitch += (g_nudge.tpitch - g_nudge.pitch) * k;
        if (std::fabs(g_nudge.yaw) < 0.01f && g_nudge.tyaw == 0.0f) g_nudge.yaw = 0.0f;
        if (std::fabs(g_nudge.pitch) < 0.01f && g_nudge.tpitch == 0.0f) g_nudge.pitch = 0.0f;
        if (g_nudge.yaw != 0.0f || g_nudge.pitch != 0.0f) {
            const V3 pivot = focus ? V3{focus[0], focus[1], focus[2]} : row(m, 3);
            orbit(m, pivot, V3{0, 1, 0}, g_nudge.yaw * kDeg);
            orbit(m, pivot, norm(row(m, 0)), g_nudge.pitch * kDeg);
            changed = true;
        }
    }
    // the field of view: the half angle's tangent scaled
    const int fov_pct = st::get(st::kCameraFov);
    if (fov_pct != 100 && *fov > 0.0f && *fov < kPi) {
        const float t = std::tan(*fov * 0.5f) * float(fov_pct) / 100.0f;
        *fov = 2.0f * std::atan(t);
        changed = true;
    }
    if (changed && weight < 1.0f) {   // (part way: back toward the game's own)
        for (int i = 0; i < 16; ++i) m[i] = orig[i] + (m[i] - orig[i]) * weight;
        orthonormal(m);
        *fov = orig_fov + (*fov - orig_fov) * weight;
        changed = weight > 0.0f;
        if (!changed) std::memcpy(m, orig, sizeof orig), *fov = orig_fov;
    }
    return changed;
}

bool photo_frame(float m[16], float* fov) {
    switch (g_photo.load()) {
    case kStarting:
        if (!finite(m) || !std::isfinite(*fov)) {
            g_photo = kOff;
            return false;
        }
        g_fly.begin(m, *fov);
        g_photo = kFlying;
        [[fallthrough]];
    case kFlying:
        g_fly.frame(g_in, kPhotoRadius);
        g_in.e1 = g_in.e2 = 0;
        g_in.mouse_dx = g_in.mouse_dy = 0;
        std::memcpy(m, g_fly.m, sizeof g_fly.m);
        *fov = g_fly.fov;
        return true;
    case kLanding:
        std::memcpy(m, g_fly.saved_m, sizeof g_fly.saved_m);
        *fov = g_fly.saved_fov;
        g_photo = kOff;
        return true;
    default:
        return false;
    }
}

void photo_abort() {
    if (g_photo != kOff) g_photo = kOff;
}

// ---------------------------------------------------------------------------------------------------------
// the overlay

namespace {
bool ctl_screen_up() { return GetTickCount64() - g_ctl_ms.load() < 150; }

// the Controller Display's hint row, under the diagram (above the screen's own Back hint): the preset and photo mode,
// and what the preset changes
void draw_ctl_row(ui::Canvas& c) {
    using namespace ui;
    namespace bd = bindings;
    const float k = float(c.h) / 720.0f;
    const int set = bd::icon_set();
    const float ih = 30 * k, tpx = 19 * k, gap = 8 * k, between = 48 * k, y = 606 * k;
    static const char* const kNames[kPresets] = {"Classic", "Classic+", "Modern", "Southpaw", "Custom"};
    // (what each preset is, in a line: the diagram above shows what it changes, highlighted)
    static const char* const kNotes[kPresets] = {
        "The original PlayStation 2 controls.",
        "The classic controls with a few modern additions.",
        "The full modern layout, like today's action games.",
        "The modern layout with the sticks swapped, for left-handed play.",
        "Your own layout.",
    };
    const int pre = preset();
    const bool photo = st::get(st::kPhotoMode) != 0;
    struct Item { int icons[2]; const char* label; const char* value; };
    const Item items[4] = {
        {{bd::kLeft, bd::kRight}, "Controls:", kNames[pre]},
        {{bd::kSquare, -100}, "Photo mode:", photo ? "On" : "Off"},
        {{bd::kSelect, -100}, "Bindings", ""},
        {{bd::kCross, -100}, "Edit", ""},
    };
    const int n_items = pre == kCustom ? 4 : 3;
    auto pass = [&](bool draw_it, float x) {
        for (int n = 0; n < n_items; ++n) {
            const Item& it = items[n];
            for (int a : it.icons) {
                if (a == -100) continue;
                const float w = action_icon_width(a, set, ih, true);
                if (draw_it) action_icon(c, x + w * 0.5f, y, ih, a, set, 1.0f, true);
                x += w + gap;
            }
            x += (draw_it ? text(c, x, y, it.label, tpx, kSelected, 0) : text_width(it.label, tpx)) + gap;
            if (*it.value) x += draw_it ? text(c, x, y, it.value, tpx, kGold, 0) : text_width(it.value, tpx);
            x += between;
        }
        return x - between;
    };
    const float w = pass(false, 0.0f);
    pass(true, (float(c.w) - w) * 0.5f);
    text(c, float(c.w) * 0.5f, y + 22 * k, kNotes[pre], 13 * k, kDim, 1);
}

// Custom's editor: a panel over the diagram, the actions with the buttons they are on and the extras
void draw_editor(ui::Canvas& c) {
    using namespace ui;
    namespace bd = bindings;
    const float k = float(c.h) / 720.0f;
    const int set = bd::icon_set();
    const Layout l = layout_of(kCustom);
    const int row = g_ed_row, game = std::clamp(g_game.load(), 1, 2) - 1;
    const bool capture = g_ed_capture;
    fill(c, 0, 0, float(c.w), float(c.h), Rgba{0, 0, 0, 0.45f});
    const float cx = float(c.w) * 0.5f, row_h = 36 * k;
    const float x0 = cx - 330 * k, x1 = cx + 330 * k, y0 = 70 * k, y1 = y0 + (118 + kEdRows * 36 + 60) * k;
    panel(c, x0, y0, x1, y1, 0.95f);
    text(c, cx, y0 + 40 * k, "Custom controls", 30 * k, kTitle, 1);
    rule(c, x0 + 50 * k, x1 - 50 * k, y0 + 68 * k);
    static const char* const kStick[3] = {"Roll", "Camera", "Southpaw"};
    const float name_x = x0 + 60 * k, val_x = x1 - 150 * k;
    for (int r = 0; r < kEdRows; ++r) {
        const float y = y0 + (100 + 36 * r) * k + (r >= kRemapCount ? 10 * k : 0.0f);
        const bool sel = r == row;
        if (sel) fill(c, x0 + 26 * k, y - row_h * 0.45f, x1 - 26 * k, y + row_h * 0.45f, Rgba{0.86f, 0.68f, 0.34f, 0.12f});
        const TextStyle ts = sel ? kSelected : kItem;
        if (r < kRemapCount) {
            const bool moved = l.on[r] != r;
            text(c, name_x, y, kActionNames[game][r], 21 * k, moved && !sel ? kGold : ts, 0);
            if (capture && sel) text(c, val_x, y, "Press a button", 16 * k, kSelected, 1);
            else action_icon(c, val_x, y, 30 * k, kRemap[l.on[r]].action, set, 1.0f, true);
            continue;
        }
        const char* name = r == kEdStick ? "Right stick" : r == kEdRage ? "Rage on R3" : r == kEdBack ? "Circle goes back"
                         : r == kEdPause ? "Start pauses" : "Reset to Classic";
        text(c, name_x, y, name, 21 * k, ts, 0);
        char v[40] = "";
        if (r == kEdStick) std::snprintf(v, sizeof v, "<  %s  >", kStick[l.stick]);
        else if (r == kEdRage) std::snprintf(v, sizeof v, "<  %s  >", l.rage_r3 ? "On" : "Off");
        else if (r == kEdBack) std::snprintf(v, sizeof v, "<  %s  >", l.circle_back ? "On" : "Off");
        else if (r == kEdPause) std::snprintf(v, sizeof v, "<  %s  >", l.start_pause ? "On" : "Off");
        if (*v) text(c, val_x, y, v, 20 * k, sel ? kSelected : kGold, 1);
    }
    // the hints
    const float hy = y1 - 34 * k, ih = 26 * k;
    float x = x0 + 60 * k;
    auto hint = [&](int action, const char* what) {
        const float w = action_icon_width(action, set, ih, true);
        action_icon(c, x + w * 0.5f, hy, ih, action, set, 1.0f, true);
        x += w + 8 * k;
        x += text(c, x, hy, what, 16 * k, kTitle, 0) + 26 * k;
    };
    if (capture) {
        hint(bd::kStart, "Cancel");
    } else {
        hint(bd::kCross, row < kRemapCount ? "Pick its button" : row == kEdReset ? "Reset" : "Change");
        hint(bd::kCircle, "Done");
    }
}
}  // namespace

bool overlay_wanted() { return (g_photo == kFlying && g_help) || ctl_screen_up(); }

void draw(ui::Canvas& c) {
    if (!overlay_wanted()) return;
    if (ctl_screen_up() && g_photo == kOff) {
        if (g_ed_open) draw_editor(c);
        else draw_ctl_row(c);
        return;
    }
    using namespace ui;
    namespace bd = bindings;
    const float k = float(c.h) / 720.0f;
    const int set = bd::icon_set();   // the icons the games show now: Xbox, keyboard or PlayStation
    const float ih = 26 * k, tpx = 15 * k, gap = 6 * k, entry_gap = 26 * k, pad = 22 * k, row_h = 34 * k;
    // an action has an icon to show when it is bound in the set in use (a stick: any of its four directions)
    auto bound = [&](int a) {
        auto one = [&](int x) {
            const bd::Binding b = bd::get(bd::Action(x));
            return set == 2 ? (b.key[0] || b.key[1]) : b.pad != bd::kPadNone;
        };
        if (set == 3) return true;   // (the PlayStation set shows the PS3 button itself)
        if (a == -1 || a == -2) {   // a whole stick
            const int base = a == -1 ? bd::kLsUp : bd::kRsUp;
            return one(base) || one(base + 1) || one(base + 2) || one(base + 3);
        }
        return one(a);
    };
    // (action ids: the PS3 inputs, -1 / -2 the whole left / right stick, kNone none)
    constexpr int kNone = -100;
    struct Entry { int icons[2]; const char* label; };
    const bool keys = set == 2;
    const Entry rows[4][3] = {
        {{{-1, kNone}, "Move"}, {{-2, kNone}, keys ? "Look (or drag the mouse)" : "Look"}, {{kNone, kNone}, nullptr}},
        {{{bd::kL2, bd::kR2}, "Down / up"}, {{bd::kL1, bd::kR1}, "Slow / fast"}, {{kNone, kNone}, nullptr}},
        {{{bd::kUp, bd::kDown}, "Zoom"}, {{bd::kLeft, bd::kRight}, "Roll"}, {{kNone, kNone}, nullptr}},
        {{{bd::kTriangle, kNone}, "Reset"}, {{bd::kSquare, kNone}, "Hide this"}, {{bd::kCircle, bd::kR3}, "Exit"}},
    };
    // one pass measures (draw false), the next draws at the measured size
    auto layout = [&](bool draw_it, float x0, float y0) {
        float widest = text_width("Photo mode", 22 * k);
        if (draw_it) text(c, x0 + pad, y0 + pad + 10 * k, "Photo mode", 22 * k, kTitle, 0);
        for (int r = 0; r < 4; ++r) {
            float x = x0 + pad;
            const float y = y0 + pad + 10 * k + 34 * k + r * row_h;
            for (const Entry& e : rows[r]) {
                if (!e.label) continue;
                for (int a : e.icons) {
                    if (a == kNone || !bound(a)) continue;
                    // (a whole stick on the keyboard shows its four keys together, "WASD": not the one-key cap)
                    const bool compact = a >= 0;
                    const float h = !compact && set == 2 ? ih * 1.4f : ih;   // (the two-row key cluster, a little larger)
                    const float w = action_icon_width(a, set, h, compact);
                    if (draw_it) action_icon(c, x + w * 0.5f, y, h, a, set, 1.0f, compact);
                    x += w + gap;
                }
                const float tw = draw_it ? text(c, x, y, e.label, tpx, kSelected, 0) : text_width(e.label, tpx);
                x += tw + entry_gap;
            }
            widest = std::max(widest, x - entry_gap - (x0 + pad));
        }
        return widest;
    };
    const float w = layout(false, 0, 0) + 2 * pad;
    const float h = pad * 2 + 10 * k + 34 * k + 3 * row_h + 8 * k;
    const float x0 = 28 * k, y1 = float(c.h) - 24 * k, y0 = y1 - h;
    panel(c, x0, y0, x0 + w, y1, 0.88f);
    layout(true, x0, y0);
}

}  // namespace gowc::platform::pc_camera
