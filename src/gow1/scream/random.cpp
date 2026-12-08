// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, random numbers (see random.h).
#include "gow1/scream/random.h"

namespace gowc::snd {

// R250: word i ^= word i+103 (i.e. the word 147 back, circularly); the result is also the new word.
// @gow1 003d89e8 @gow2 00442cb8
u16 rand16() {
    s16 i = g_random_index;
    u16 r;
    if (i > 146) {
        r = u16(g_random_table[i] ^ g_random_table[i - 147]);
    } else {
        r = u16(g_random_table[i + 103] ^ g_random_table[i]);
    }
    g_random_table[i] = r;
    if (i > 248) {
        g_random_index = 0;
    } else {
        g_random_index = s16(i + 1);
    }
    return r;
}

// @gow1 003d8a78 @gow2 00442d48
u32 lcg_rand15() {
    g_random_seed = u32(g_random_seed) * 0x15a4e35u + 1;
    return (u32(g_random_seed) >> 16) & 0x7fff;
}

// @gow1 003d8aa0 @gow2 00442d70
void seed_random(u16 seed) {
    g_random_seed = seed;
    g_random_index = 0;
    for (int i = 0; i < 250; ++i) {
        g_random_table[i] = u16(lcg_rand15());
    }
    for (int i = 0; i < 250; ++i) {
        if (u16(lcg_rand15()) > 0x4000) {
            g_random_table[i] = u16(g_random_table[i] | 0x8000);
        }
    }
    // make 16 of the words linearly independent: word 3 + 11k keeps bits below 15 - k and gets bit 15 - k set
    u16 mask = 0xffff;
    u16 msb = 0x8000;
    for (int k = 3; k != 179; k += 11) {
        g_random_table[k] = u16((g_random_table[k] & mask) | msb);
        mask = u16(mask >> 1);
        msb = u16(msb >> 1);
    }
}

// @gow1 003d8b80 @gow2 00442e50
s32 get_random_index() {
    return g_random_index;
}

}  // namespace gowc::snd
