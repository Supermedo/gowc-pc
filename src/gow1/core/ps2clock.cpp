// SuperMedo God of War Collection PC - decompiled GOW1: time in PS2 CPU cycles (see the header).
#include "gow1/core/ps2clock.h"

#include "platform/time.h"

namespace gowc::ps2clock {

Clock g_clock;   // @gow1 00698950 @gow2 007eef10

// @gow1 00165f44 @gow2 0025bc70 @gow1 00165f68 @gow2 0025bc94
void construct(Counters* c) {
    g_clock.ready = 1;
    g_clock.total_b = 0;
    g_clock.total_a = 0;
    c->b = 0;
    c->a = 0;
}

// @gow1 00165f8c @gow2 0025bcb8
void clear_a(Counters* c) {
    g_clock.total_a = 0;
    c->a = 0;
}

// @gow1 00165fa0 @gow2 0025bccc
void clear_b(Counters* c) {
    g_clock.total_b = 0;
    c->b = 0;
}

// The Cell timebase is read with mftb, retried while its low word is zero (a Cell erratum).
// @gow1 001660b4 @gow2 0025bde0
u64 timebase() {
    u64 tb;
    do {
        tb = platform::timebase();
    } while (u32(tb) == 0);
    return tb;
}

// @gow1 00166108 @gow2 0025be34
void init_tb_freq() {
    if (u64(g_clock.tb_freq) == 0) g_clock.tb_freq = platform::timebase_freq();
}

// @gow1 00165fb4 @gow2 0025bce0
u64 cycles() {
    u64 freq = g_clock.tb_freq;
    if (freq == 0) g_clock.tb_freq = freq = platform::timebase_freq();
    u64 tb = timebase();
    // the PPU code divides and multiplies in double precision (fdiv/fmul)
    f64 c = (f64(kPs2CyclesPerSecond) / f64(freq)) * f64(tb);
    return u64(c);
}

// @gow1-inline 001660c4 @gow2-inline 0025bdf0
// @gow1 001660e8 @gow2 0025be14
void static_init() { construct(&g_clock.counters); }

// @gow1 001660f8 @gow2 0025be24 @gow2-open 0026444c
void static_term() {}

}  // namespace gowc::ps2clock
