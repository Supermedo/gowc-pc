// SuperMedo God of War Collection PC - decompiled GOW1: a timebase stopwatch (P30 timers) and the unit
// that constructs a global one at start-up (0x810348). The timebase frequency is read once, on first
// construction, into a guarded static (0x810360 guard byte, 0x810368 value).
#include "gow1/engine/stopwatch.h"
#include "gowc/types.h"
#include "platform/time.h"
#include "sdk/ps3_api.h"

namespace gowc::engine {

struct TimebaseFrequency {
    u8 guard;        // 0x810360 the function-local static's guard
    u8 _pad[7];
    be<u64> value;   // 0x810368
};

}  // namespace gowc::engine

extern "C" gowc::engine::Stopwatch g_00810348;
extern "C" gowc::engine::TimebaseFrequency g_00810360;

namespace gowc::engine {

// @gow1 00274e90 @gow2 00195958  the timebase register, read until its low word is non-zero
static u64 read_timebase() {
    u64 tb;
    do {
        tb = platform::timebase();
    } while (u32(tb) == 0);
    return tb;
}

// @gow1 00272ef0 @gow2 00194368
static void stopwatch_reset(Stopwatch* w) { w->start = read_timebase(); }

// @gow1 00274ea0
void stopwatch_construct(Stopwatch* w) {
    if (!g_00810360.guard) {
        g_00810360.value = sys_time_get_timebase_frequency();
        g_00810360.guard = 1;
    }
    stopwatch_reset(w);
}

// @gow1 00273030 @gow2 001944a8  seconds since construction / reset
f32 stopwatch_elapsed(const Stopwatch* w) {
    const u64 now = read_timebase();
    return f32(s64(now - u64(w->start))) / f32(s64(u64(g_00810360.value)));
}

// @gow1 00272e18 @gow2 00194290
static void stopwatch_init_and_destruction(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff)
        stopwatch_construct(&g_00810348);
}
// @gow1 00272e68 @gow2 001942e0
void stopwatch_static_init() { stopwatch_init_and_destruction(1, 0xffff); }

}  // namespace gowc::engine
