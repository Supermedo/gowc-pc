// SuperMedo God of War Collection PC - decompiled GOW1: the rest of the SPURS manager
// unit (spurs_manager.cpp makes it): its destructor, its job-slot words, the thread priority query and the
// atomic wait helper that logs "AtomicWaitForValue" every 20 ms it keeps waiting. None of these is called in
// this build.
#include "gow1/core/log.h"
#include "gow1/engine/stopwatch.h"
#include "gow1/mem/heap.h"
#include "gowc/types.h"
#include "platform/time.h"
#include "sdk/ps3_api.h"
#include "sdk/spurs.h"

#include <atomic>

extern "C" gowc::bep<void> g_00810340;   // the manager (spurs_manager.cpp)
// stopwatch.cpp's timebase frequency static: guard byte, then the value at +8 (0x810368)
struct TimebaseFreqStatic { gowc::u8 guard, _pad[7]; gowc::be<gowc::u64> value; };
extern "C" TimebaseFreqStatic g_00810360;

namespace gowc::ps3std { s32 console_close(); }   // 0x326918 libc_console.cpp

namespace gowc::engine {

namespace {
// spurs_manager.cpp's SpursManager (0x38 bytes)
struct SpursMgr {
    be<u32> count;                 // 0x00
    bep<ps3::CellSpurs> misc;      // 0x04
    bep<ps3::CellSpurs> ren_frag;  // 0x08
    bep<ps3::CellSpurs> ren_particle;   // 0x0c
    be<u32> _10[4];                // 0x10
    be<u32> slots[6];              // 0x20 job slot words (bit 7 of each: a second half in use)
};
GOWC_SIZE(SpursMgr, 0x38);
}  // namespace

// the three instances finalized, the console closed, the global cleared, the instances freed (last first)
// @gow1 00272754 @gow2 00193bcc @gow1 002727fc @gow2 00193c74
void spurs_manager_destruct(void* self) {
    auto* m = static_cast<SpursMgr*>(self);
    ps3::cellSpursFinalize(m->misc.get());
    ps3::cellSpursFinalize(m->ren_frag.get());
    ps3::cellSpursFinalize(m->ren_particle.get());
    ps3std::console_close();
    g_00810340 = nullptr;
    mem::free_checked(m->ren_particle.get());
    mem::free_checked(m->ren_frag.get());
    mem::free_checked(m->misc.get());
}

// @gow1 002725c8 @gow2 00193a40
void spurs_manager_clear(void* self) {
    auto* m = static_cast<SpursMgr*>(self);
    for (auto& w : m->_10) w = 0;
    for (auto& w : m->slots) w = 0;
}

// slot i's index pair: 2i, +1 when bit 7 of its word is set
// @gow1 002725f8 @gow2 00193a70
s32 spurs_manager_slot_index(void* self, s32 i) {
    auto* m = static_cast<SpursMgr*>(self);
    return s32(i * 2 + ((u32(m->slots[i]) >> 7) & 1));
}

// @gow1 0027273c @gow2 00193bb4
void spurs_manager_slot_clear(void* self, s32 i) { static_cast<SpursMgr*>(self)->slots[i] = 0; }

// the calling thread's priority
// @gow1 0027261c @gow2 00193a94
s32 thread_priority() {
    be<u64> id;
    be<s32> prio;
    sys_ppu_thread_get_id(&id);
    sys_ppu_thread_get_priority(id, &prio);
    return s32(prio);
}

// an atomic (lwarx/stwcx.) read compared with the value
// @gow1 0027258c @gow2 00193a04
s32 atomic_equals(be<s32>* p, s32 v) {
    std::atomic_thread_fence(std::memory_order_seq_cst);
    const s32 cur = s32(*p);
    return cur == v ? 1 : 0;
}

// milliseconds since the stopwatch started
// @gow1 00272f88 @gow2 00194400
u32 stopwatch_elapsed_ms(const Stopwatch* w) {
    u64 now;
    do now = platform::timebase();   // read_timebase 0x274e90 (stopwatch.cpp): until the low word is non-zero
    while (u32(now) == 0);
    return u32(s64((now - u64(w->start)) * 1000) / s64(u64(g_00810360.value)));
}

// waits (5 us sleeps) until *p == v; past each further 20 ms it logs how long it has waited
// @gow1 0027265c @gow2 00193ad4
void atomic_wait_for_value(be<s32>* p, s32 v) {
    Stopwatch w;
    stopwatch_construct(&w);
    u32 n = 1;
    for (;;) {
        std::atomic_thread_fence(std::memory_order_seq_cst);
        if (s32(*p) == v) return;
        sys_timer_usleep(5);
        if (n * 20 >= stopwatch_elapsed_ms(&w)) continue;
        core::game_log("AtomicWaitForValue %d: %dms\n", v, stopwatch_elapsed_ms(&w));
        ++n;
    }
}

}  // namespace gowc::engine
