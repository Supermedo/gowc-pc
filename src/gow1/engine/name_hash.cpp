// SuperMedo God of War Collection PC - decompiled GOW1: case-insensitive name hash (unit 91).
#include "gow1/engine/name_hash.h"

namespace gowc::engine {

// @gow1 001b695c @gow2 002aa6b4
u32 name_hash(const char* name, u32 seed) {
    u32 h = seed;
    for (const char* p = name; *p; p++) {
        s8 c = s8(*p);
        if (u8(*p - 'a') <= 'z' - 'a') c = s8(*p - 0x20);
        h = h * 127 + u32(s32(c));
    }
    return h;
}

// @gow1 001b6928 @gow2 002aa680
u32 name_hash_cased(const char* s, u32 h) {
    for (; *s; ++s) h = h * 0x7f + u32(s32(*s));
    return h;
}

// @gow1 001739e0 @gow2 00268c08  a number as decimal text, in a static buffer (the next call overwrites it)
TextScratch g_text_scratch;   // @gow1 0069e658 @gow2 007f0c50

const char* int_to_text(s32 n) {
    char* const buf = g_text_scratch.number;
    const bool neg = n < 0;
    u32 v = neg ? u32(-n) : u32(n);
    int i = 0x1f;
    buf[i] = 0;
    do {
        buf[--i] = char('0' + v % 10);
        v /= 10;
    } while (v);
    if (neg) buf[--i] = '-';
    return buf + i;
}

}  // namespace gowc::engine
