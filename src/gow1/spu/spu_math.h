// SuperMedo God of War Collection PC - the SPU arithmetic idioms the decompiled SPU programs share.
//
// The SPU has no divide: a / b is the reciprocal estimate (frest + fi) refined by one Newton step,
//     y = est(b); q = a * y; q = fma(a - q * b, y, q)
// Here est(b) is the correctly rounded 1 / b (the SPU's table estimate is not reproduced; after the Newton
// step the two agree except in rare last-bit cases). fma / fnms / fms are fused like the SPU's.
#pragma once
#include <bit>
#include <cmath>

#include "gowc/types.h"

namespace gowc::spu {

inline f32 fma(f32 a, f32 b, f32 c) { return std::fmaf(a, b, c); }      // a * b + c
inline f32 fnms(f32 a, f32 b, f32 c) { return std::fmaf(-a, b, c); }    // c - a * b
inline f32 fms(f32 a, f32 b, f32 c) { return std::fmaf(a, b, -c); }     // a * b - c

inline f32 recip(f32 b) { return 1.0f / b; }   // frest + fi

// a / b the SPU way
inline f32 div(f32 a, f32 b) {
    const f32 y = recip(b);
    const f32 q = a * y;
    return fma(fnms(q, b, a), y, q);
}
// 1 / b refined (frest, fi, fnms, fma)
inline f32 inv(f32 b) { return div(1.0f, b); }

inline f32 fbits(u32 v) { return std::bit_cast<f32>(v); }

// sqrt(x) the SPU way: y = frsqest(|x|) (the correctly rounded 1 / sqrt here; 0 gives the largest float), t = y x,
// t + (1.0000001 - y t) * t / 2
inline f32 sqrt(f32 x) {
    const f32 ax = std::fabs(x);
    const f32 y = ax == 0.0f ? fbits(0x7f7fffff) : 1.0f / std::sqrt(ax);
    const f32 t = y * x;
    return fma(fnms(y, t, fbits(0x3f800001)), t * 0.5f, t);
}

constexpr u32 kTwoPiBits = 0x40c90fda;   // the SPU programs' 2 pi (one ulp below the float nearest 2 pi)

}  // namespace gowc::spu
