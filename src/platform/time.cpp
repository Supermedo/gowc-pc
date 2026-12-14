// SuperMedo God of War Collection PC: monotonic clocks (Windows QPC / Linux CLOCK_MONOTONIC).
#include "platform/time.h"

#ifdef _WIN32
#include <windows.h>
#include <timeapi.h>
#else
#include <time.h>
#endif

namespace gowc::platform {

#ifdef _WIN32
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
#else
static u64 mono_ns() {
    struct timespec ts {};
    ::clock_gettime(CLOCK_MONOTONIC, &ts);
    return u64(ts.tv_sec) * 1000000000ull + u64(ts.tv_nsec);
}

static const u64 g_start = mono_ns();

u64 timebase() { return mono_ns() - g_start + 1; }
u64 timebase_freq() { return 1000000000ull; }
u64 system_time_us() { return (mono_ns() - g_start) / 1000ull; }
#endif

}  // namespace gowc::platform
