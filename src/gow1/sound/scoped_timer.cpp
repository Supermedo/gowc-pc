// SuperMedo God of War Collection PC - decompiled GOW1: the double-precision stopwatch read and a scoped timer
// next to the sound event queue (two
// identical out-of-line copies of its destructor, 0x2730dc and 0x273244; no callers are left in GOW1).
//
// The timer holds a name, two thresholds in seconds and the timebase at construction. Leaving the scope
// prints the elapsed time when it reaches the lower threshold: through the game log when that is the
// warning one (+0x08 below +0x10), else through the debug report. The unit is chosen by size.
#include <cstdint>

#include "gow1/core/log.h"
#include "gow1/engine/stopwatch.h"
#include "gow1/sound/scoped_timer.h"
#include "gowc/types.h"
#include "platform/time.h"

// the stopwatch unit's guarded static: +8 the timebase frequency (engine/stopwatch.cpp)
extern "C" gowc::u8 g_00810360[0x10];

namespace gowc::assets {
void report_first(const char* fmt, ...);   // 0x10aea0
}

namespace gowc::sound {

struct ScopedTimer {
    bep<const char> name;   // 0x00
    u8 _04[4];
    be<f64> warn;           // 0x08 seconds
    be<f64> error;          // 0x10 seconds
    be<u64> start;          // 0x18 timebase
};
GOWC_OFFSET(ScopedTimer, start, 0x18);
GOWC_SIZE(ScopedTimer, 0x20);

namespace {
// 0x274e90 (engine/stopwatch.cpp): the timebase register, read until its low word is non-zero
u64 timebase_nonzero() {
    u64 tb;
    do {
        tb = platform::timebase();
    } while (u32(tb) == 0);
    return tb;
}
}  // namespace

// @gow1 00272fd4 @gow2 0019444c  a stopwatch's seconds since it started, in double precision (engine::stopwatch_elapsed is
// the single-precision one)
f64 stopwatch_seconds(const engine::Stopwatch* w) {
    const u64 now = timebase_nonzero();
    const s64 freq = s64(u64(*reinterpret_cast<const be<u64>*>(g_00810360 + 8)));
    return f64(s64(now - u64(w->start))) / f64(freq);
}

// @gow1 002730dc @gow2 001946bc @gow2 00194554 @gow1 00273244
void scoped_timer_destruct(ScopedTimer* t) {
    const u64 now = timebase_nonzero();
    const s64 freq = s64(u64(*reinterpret_cast<const be<u64>*>(g_00810360 + 8)));
    const f64 dt = f64(s64(now - u64(t->start))) / f64(freq);
    f64 limit = t->warn;
    void (*print)(const char*, ...) = core::game_log;
    if (f64(t->warn) >= f64(t->error)) {
        limit = t->error;
        print = assets::report_first;
    }
    if (limit > dt) return;
    if (dt < 1e-6) {
        print("%s: %0.4fns\n", t->name.get(), dt * f64(1e9f));
    } else if (dt < 1e-3) {
        print("%s: %0.4fus\n", t->name.get(), dt * f64(1e6f));
    } else if (dt < f64(1.0f)) {
        print("%s: %0.4fms\n", t->name.get(), dt * f64(1000.0f));
    } else {
        print("%s: %0.4fs\n", t->name.get(), dt);
    }
}

}  // namespace gowc::sound
