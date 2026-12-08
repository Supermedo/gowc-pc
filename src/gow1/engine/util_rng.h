// SuperMedo God of War Collection PC - decompiled GOW1: the game's random number generator.
//
// Marsaglia and Zaman's "universal" generator (the classic RANMAR): a lagged Fibonacci sequence of 97
// floats combined with an arithmetic sequence, all in single precision. One global instance is seeded from
// the frame counter at startup.
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

struct Rng {
    be<s32> i97;           // 0x00
    be<s32> j97;           // 0x04
    be<f32> c;             // 0x08
    be<f32> cd;            // 0x0c
    be<f32> cm;            // 0x10
    be<f32> u[98];         // 0x14 u[1..97] (u[0] unused)
};
GOWC_SIZE(Rng, 0x19c);

extern Rng g_rng;          // 0x69df70

void rng_init(Rng* r, u32 ij, u32 kl);     // 0x16e3d4 ij < 31329, kl < 30082
void rng_seed(Rng* r, u32 seed);           // 0x16e578
s32 rng_seed_from_frame(Rng* r);           // 0x16e5c4 returns the seed
f32 rng_next(Rng* r);                      // 0x16e608 [0, 1)
s32 rng_below(Rng* r, u32 n);              // 0x16e6bc [0, n)
bool rng_self_test(Rng* r);                // 0x16e710 Marsaglia's published test values
void rng_static_init();                    // 0x16e854

}  // namespace gowc::engine
