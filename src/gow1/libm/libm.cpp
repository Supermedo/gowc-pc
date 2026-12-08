// SuperMedo God of War Collection PC - GOW1's single-precision libm on the host (see libm.h).
#include "gow1/libm/libm.h"

#include <bit>
#include <cerrno>
#include <cmath>
#include <limits>

namespace gowc::libm {

namespace {
constexpr f32 kNaN = std::numeric_limits<f32>::quiet_NaN();   // _FNan 0x52bcc8
constexpr f32 kHuge = std::numeric_limits<f32>::infinity();   // _FInf 0x52bcb8
constexpr f32 kPi = 3.14159265358979323846f;
}  // namespace

// @lib gow1 0023379c _Feraise @lib gow2 002edd44 _Feraise
// @lib gow1 00233d90 _Feraise_fpscr @lib gow2 002ee760 _Feraise_fpscr (sets the FPSCR sticky bits; exceptions are masked, nothing reads them)
// @lib gow1 00233e7c _Feraise_divide @lib gow2 002ee84c _Feraise_divide (a division that raises the bits in hardware)
// @lib gow1 00233eb8 _Feraise_nop @lib gow2 002ee888 _Feraise_nop (returns 0)
// @lib gow1 00234128 fegetenv @lib gow2 002eeaf8 fegetenv (mffs)
void raise(u32 except) {
    if (except & (kOverflow | kUnderflow)) except |= 0x2000000;   // inexact
    // the PS3 stores 0x8001001b / 0x8001001c (EDOM / ERANGE) in its thread's errno
    if (except & (kInvalid | kDivByZero))
        errno = EDOM;
    else if (except & (kOverflow | kUnderflow))
        errno = ERANGE;
}

// @lib gow1 00233730 _FDtest @lib gow2 002edcd8 _FDtest
s16 classify(const f32* x) {
    switch (std::fpclassify(*x)) {
    case FP_NAN: return kNan;
    case FP_INFINITE: return kInf;
    case FP_ZERO: return kZero;
    default: return kFinite;
    }
}

// @lib gow1 0023361c _FDint @lib gow2 002edbc4 _FDint
s16 drop_fraction(f32* x, s16 xexp) {
    u32 bits = std::bit_cast<u32>(*x);
    const s32 e = (bits >> 23) & 0xff;
    if (e == 0xff) return bits & 0x7fffff ? kNan : kInf;
    if ((bits & 0x7fffffff) == 0) return kZero;
    const s16 drop = s16(0x96 - xexp - e);   // fraction bits below 2^-xexp
    if (drop <= 0) return kZero;
    if (drop > 23) {
        *x = std::bit_cast<f32>(bits & 0x80000000);
        return kFinite;
    }
    const u32 mask = (1u << drop) - 1;
    const u32 lost = bits & mask;
    *x = std::bit_cast<f32>(bits & ~mask);
    return lost ? kFinite : kZero;
}

// @lib gow1 0023357c _FAtan @lib gow2 002edb24 _FAtan
f32 atan_octant(f32 x, u32 idx) {
    static const f32 offsets[8] = {0, kPi / 6, kPi / 2, kPi / 3, kPi / 2, 2 * kPi / 3, kPi, 5 * kPi / 6};
    // the PS3 folds x > tan(pi/12) by pi/6 (setting bit 0); the host's atan needs no folding
    f32 r = std::atan(x);
    if (idx & 2) r = -r;
    r += offsets[idx & 6];
    return idx & 8 ? -r : r;
}

// @lib gow1 0023384c _FExp @lib gow2 002eddf4 _FExp
s16 exp_scaled(f32* x, f32 y, s16 eoff) {
    const f32 v = *x;
    if (v < -229.0f || y == 0.0f) {
        *x = v < -229.0f ? 0.0f : y;
        return kZero;
    }
    if (v > 229.0f) {
        *x = kHuge;
        return kInf;
    }
    *x = std::ldexp(f32(y * std::exp(v)), eoff);
    return std::isinf(*x) ? kInf : *x == 0.0f ? kZero : kFinite;
}

// @lib gow1 00232bc8 acosf @lib gow2 002ebe78 acosf
f32 acosf(f32 x) {
    if (std::fabs(x) > 1.0f) {
        raise(kInvalid);
        return kNaN;
    }
    return std::acos(x);
}

// @lib gow1 00232ca8 atan2f @lib gow2 002ec0dc atan2f
f32 atan2f(f32 y, f32 x) { return std::atan2(y, x); }

// @lib gow1 00232e20 powf @lib gow2 002ecc7c powf
f32 powf(f32 x, f32 y) {
    const f32 r = std::pow(x, y);
    if (std::isnan(r) && !std::isnan(x) && !std::isnan(y))
        raise(kInvalid);
    else if (std::isinf(r) && std::isfinite(x) && std::isfinite(y))
        raise(x == 0.0f ? kDivByZero : kOverflow);
    return r;
}

// @lib gow1 0023343c sqrtf @lib gow2 002ed3f4 sqrtf
f32 sqrtf(f32 x) {
    if (x < 0.0f) {
        raise(kInvalid);
        return kNaN;
    }
    return std::sqrt(x);
}

// @lib gow1 002339bc _FLog @lib gow2 002edf64 _FLog
f32 log_base(f32 x, s32 base) {
    if (x == 0.0f) {
        raise(kDivByZero);
        return -kHuge;
    }
    if (x < 0.0f) {
        raise(kInvalid);
        return kNaN;
    }
    return base == 0 ? std::log(x) : base < 0 ? std::log2(x) : std::log10(x);
}

// @lib gow1 00233ef4 fmodf @lib gow2 002ec354 fmodf
f32 fmodf(f32 x, f32 y) {
    if (std::isfinite(x) && !std::isnan(y) && y == 0.0f) {
        raise(kInvalid);
        return kNaN;
    }
    return std::fmod(x, y);
}

}  // namespace gowc::libm
