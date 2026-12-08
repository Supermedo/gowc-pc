// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, random numbers (0x3d89e8..0x3d8b90).
// An R250 shift-register generator over the 250 words of g_random_table (taps 103 / 147), seeded by a
// linear congruential generator. rand16 (0x3d89e8) is declared in scream.h.
#pragma once
#include "gow1/scream/scream.h"

namespace gowc::snd {

u32 lcg_rand15();                          // 0x3d8a78 next value of the seeding LCG, 15 bits
void seed_random(u16 seed);                // 0x3d8aa0 refills g_random_table from seed
s32 get_random_index();                    // 0x3d8b80

}  // namespace gowc::snd
