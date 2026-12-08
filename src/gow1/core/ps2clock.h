// SuperMedo God of War Collection PC - decompiled GOW1: time in PS2 CPU cycles.
//
// God of War was written for the PS2, whose code measured time with the EE cycle counter (294.912 MHz).
// The PS3 remaster keeps those units: it reads the Cell timebase and scales it to PS2 cycles.
#pragma once
#include "gowc/types.h"

namespace gowc::ps2clock {

constexpr f32 kPs2CyclesPerSecond = 294912000.0f;

// a pair of counters with static totals (only constructed and cleared in this build)
struct Counters {
    be<u32> a;   // 0x00
    be<u32> b;   // 0x04
};

struct Clock {
    be<u32> ready;         // 0x698950 set by the Counters constructor
    u8 _pad[4];
    be<u64> total_a;       // 0x698958
    be<u64> total_b;       // 0x698960
    be<u64> tb_freq;       // 0x698968 timebase ticks per second, read once
    Counters counters;     // 0x698970
};
extern Clock g_clock;

void construct(Counters* c);   // 0x165f44 / 0x165f68
void clear_a(Counters* c);     // 0x165f8c
void clear_b(Counters* c);     // 0x165fa0
u64 cycles();                  // 0x165fb4 PS2 cycles since boot
u64 timebase();                // 0x1660b4
void init_tb_freq();           // 0x166108
void static_init();            // 0x1660e8 (and 0x1660c4)
void static_term();            // 0x1660f8 (nothing to destroy)

}  // namespace gowc::ps2clock
