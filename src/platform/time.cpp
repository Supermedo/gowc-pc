// SuperMedo God of War Collection PC: clocks on Windows (QueryPerformanceCounter).
#include "platform/time.h"

#include <windows.h>
#include <timeapi.h>

namespace gowc::platform {

// The PS3's sleeps (sys_timer_usleep, std::this_thread::sleep_for) need about 1 ms precision. With Windows' default
// 15.6 ms timer the sound's 60 Hz tick (16.7 ms asked) slept 30.5 ms, so the mixer made only about 80% of the sound
// blocks the port played: streamed sound ran slow and movies, which follow their sound's clock, played at 0.7x
// (about 21 of their 30 pictures a second). 1 ms for the whole process, from start-up.
static const bool g_timer_1ms = timeBeginPeriod(1) == TIMERR_NOERROR;

static u64 qpc() {
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return u64(v.QuadPart);
}

static const u64 g_start = qpc();

u64 timebase() { return qpc() - g_start + 1; }

u64 timebase_freq() {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return u64(f.QuadPart);
}

u64 system_time_us() {
    static const u64 freq = timebase_freq();
    u64 t = qpc() - g_start;
    return t / freq * 1000000 + t % freq * 1000000 / freq;
}

}  // namespace gowc::platform
