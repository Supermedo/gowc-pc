// SuperMedo God of War Collection PC - Dinkumware _Dtest / _Dint-style double classify+truncate.
#include <cstring>

#include "gowc/types.h"

namespace gowc::ps3std {

// Return codes match Dinkumware: 0 zero, 1 inf, 2 NaN, -1 finite (and may have truncated).
enum : s16 {
    kDZero = 0,
    kDInf = 1,
    kDNan = 2,
    kDFinite = -1,
};

static u64 d_bits(const f64* px) {
    u64 u;
    std::memcpy(&u, px, sizeof(u));
    return u;
}

static void d_store(f64* px, u64 u) { std::memcpy(px, &u, sizeof(u)); }

// Classify only (no truncate). Used by fmod / pow helpers.
// @gow1 0031a394 @gow2 002ed904
s16 dtest_classify(f64* px) {
    u64 u = d_bits(px);
    u64 exp = (u >> 52) & 0x7ff;
    u64 frac = u & ((1ull << 52) - 1);
    if (exp == 0x7ff) return frac ? kDNan : kDInf;
    if (exp == 0 && frac == 0) return kDZero;
    return kDFinite;
}

// Classify; when `bits` is the Dinkumware _Dint scale (0 = make integer), truncate toward 0 in place.
// Mid-function entry 0x31a388 clears halfwords and returns -1 (only valid with r0=0, r11=-1).
// @gow1 0031a208 @gow2 002ed778  (GOW2 has the cold part with the mid-function entry inline: the same code)
s16 dtest(f64* px, s64 bits) {
    u64 u = d_bits(px);
    u64 exp = (u >> 52) & 0x7ff;
    u64 frac = u & ((1ull << 52) - 1);

    if (exp == 0x7ff) {
        if (frac == 0) return kDInf;
        return kDNan;
    }
    if (exp == 0 && frac == 0) return kDZero;

    // shift = -bits - exp + 0x433; number of low bits to clear to leave `bits` fraction bits.
    s16 shift = s16(-bits - s64(exp) + 0x433);
    if (shift < 1) return kDZero;   // already integral at this scale (Dinkumware returns 0)
    if (shift > 0x34) {
        // |x| < 1 → signed zero; fraction existed.
        d_store(px, (u & (1ull << 63)));
        return kDFinite;
    }

    u64 mask = (shift >= 64) ? ~0ull : ((1ull << u32(shift)) - 1ull);
    u64 cleared = u & mask;
    u &= ~mask;
    d_store(px, u);
    if (cleared == 0) return kDZero;
    return kDFinite;
}

}  // namespace gowc::ps3std

extern "C" {
gowc::s16 fn_0031a208(gowc::f64* px, gowc::s64 bits) { return gowc::ps3std::dtest(px, bits); }
gowc::s16 fn_0031a394(gowc::f64* px) { return gowc::ps3std::dtest_classify(px); }
// Mid-_Dtest entry: clear BE halfwords [1] and [2], then return -1 (r11).
// @gow1 0031a388
gowc::s16 fn_0031a388(gowc::u16* words) {
    words[1] = 0;
    words[2] = 0;
    return -1;
}
}
