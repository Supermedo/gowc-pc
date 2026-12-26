// SuperMedo God of War Collection PC - PC feature: play assists (see pc_assist.h).
#include "platform/pc_assist.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "platform/pc_camera.h"
#include "platform/settings.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace gowc::platform::pc_assist {
namespace {

namespace bd = bindings;
using Clock = std::chrono::steady_clock;

// the prompt seen last and when (a prompt counts for kFresh after it was last drawn: one frame at 15 FPS)
std::atomic<int> g_kind{kQteNone}, g_action{-1};
std::atomic<int64_t> g_seen_ns{0};
std::atomic<int> g_slot{-1};      // (issue #130) the HUD prompt slot that is up
std::atomic<int> g_kind_slot{-1}; // (issue #130) the slot that was up when the prompt seen last was drawn
constexpr int kHoldSlot = 2;
constexpr int64_t kFresh = 70'000'000;
int64_t now_ns() { return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch()).count(); }

// a button's place in the PS3 read: the digital word 3 bit, its pressure byte (bindings::Ps3Pad.press order)
struct Button { uint32_t d2; int press; };
bool button_of(int action, Button& b) {
    switch (action) {
    case bd::kTriangle: b = {0x10, 4}; return true;
    case bd::kCircle: b = {0x20, 5}; return true;
    case bd::kCross: b = {0x40, 6}; return true;
    case bd::kSquare: b = {0x80, 7}; return true;
    case bd::kL1: b = {0x04, 8}; return true;
    case bd::kR1: b = {0x08, 9}; return true;
    case bd::kL2: b = {0x01, 10}; return true;
    case bd::kR2: b = {0x02, 11}; return true;
    default: return false;
    }
}

uint8_t stick_byte(float v) {   // -1..1 to 0..255 (0x80 centred)
    const int b = int(std::lround(128.0f + v * 127.0f));
    return uint8_t(b < 0 ? 0 : b > 255 ? 255 : b);
}

}  // namespace

bool auto_qte() { return settings::get(settings::kAutoQte) != 0; }

int costume_count() {
    // the game from the exe's name (gow1.exe, gow2.exe, a test copy gow2_k22.exe): its folder name's 4th character
    static const int n = [] {
        char path[1024] = {};
#ifdef _WIN32
        GetModuleFileNameA(nullptr, path, sizeof path - 1);
        const char* name = std::strrchr(path, '\\');
#else
        const ssize_t k = readlink("/proc/self/exe", path, sizeof path - 1);
        if (k > 0) path[k] = 0;
        const char* name = std::strrchr(path, '/');
#endif
        name = name ? name + 1 : path;
        const bool gow = (name[0] | 0x20) == 'g' && (name[1] | 0x20) == 'o' && (name[2] | 0x20) == 'w';
        return gow && name[3] == '1' ? 5 : gow && name[3] == '2' ? 7 : 0;
    }();
    return n;
}

int costume() {
    const int c = settings::get(settings::kCostume);
    return c >= 1 && c <= costume_count() ? c : 0;
}

bool cheat(Cheat c) {
    static constexpr settings::Key kKeys[3] = {settings::kCheatHealth, settings::kCheatMagic, settings::kCheatRage};
    return c >= 0 && c < 3 && settings::get(kKeys[c]) != 0;
}

float orb_multiplier() {
    static constexpr float kTimes[4] = {1.0f, 2.0f, 5.0f, 10.0f};
    const int m = settings::get(settings::kOrbMultiplier);
    return kTimes[m < 0 ? 0 : m > 3 ? 3 : m];
}

void note_qte(Qte kind, int action) {
    if (kind == kQteNone) return;
    g_kind = kind;
    g_action = action;
    g_kind_slot = g_slot.load();   // (its slot kept with it: a hold prompt let go stays the player's for kFresh too)
    g_seen_ns = now_ns();
}

void note_prompt_slot(int slot) { g_slot = slot; }

void filter_pad(bd::Ps3Pad& p) {
    static uint64_t reads = 0;
    ++reads;
    if (!auto_qte() || pc_camera::photo_active()) return;
    const int64_t t = now_ns();
    if (t - g_seen_ns.load() > kFresh) return;
    const int kind = g_kind.load();
    const int slot = g_kind_slot.load();
    if (static const bool log = std::getenv("GOWC_QTELOG") != nullptr; log) {   // (PC test aid, issue #130)
        static int last_kind = -1, last_slot = -9;
        if (kind != last_kind || slot != last_slot)
            std::fprintf(stderr, "[qte] kind %d slot %d action %d -> %s\n", kind, slot, g_action.load(),
                         slot == kHoldSlot && kind != kQteMash ? "left to the player" : "assisted");
        last_kind = kind, last_slot = slot;
    }
    if (slot == kHoldSlot && kind != kQteMash) return;   // (issue #130) a held thing's stick prompt: not a QTE
    const double secs = double(t) * 1e-9;
    switch (kind) {
    case kQteMash: {
        // down for two reads, up for two: a press the game sees at any frame rate (it reads the pad once a frame)
        Button b{};
        if (!button_of(g_action.load(), b)) return;
        if ((reads / 2) % 2 == 0) {
            p.d2 |= b.d2;
            p.press[b.press] = 0xff;
        } else {
            p.d2 &= ~b.d2;
            p.press[b.press] = 0;
        }
        break;
    }
    case kQteRotateCW:
    case kQteRotateCCW: {
        // three turns a second, from up: clockwise is up, right, down, left (the stick's y byte grows downward)
        const double a = std::fmod(secs * 3.0, 1.0) * 6.283185307 * (kind == kQteRotateCW ? 1.0 : -1.0);
        p.lx = stick_byte(float(std::sin(a)));
        p.ly = stick_byte(float(-std::cos(a)));
        break;
    }
    case kQteShakeX:
    case kQteShakeY: {
        const float v = std::fmod(secs * 8.0, 1.0) < 0.5 ? -1.0f : 1.0f;   // eight pushes a second
        if (kind == kQteShakeX) p.lx = stick_byte(v), p.ly = 0x80;
        else p.ly = stick_byte(v), p.lx = 0x80;
        break;
    }
    default: break;
    }
}

}  // namespace gowc::platform::pc_assist
