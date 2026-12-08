// SuperMedo God of War Collection PC - GOW1's single-precision libm (Dinkumware, 0x232bc8..0x234128),
// re-implemented on the host's <cmath>. The PS3 code is software float math (polynomials, its own sqrt);
// the host gives the same values to the last bit or two. sin/cos are in core/trig.h.
#pragma once
#include "gowc/types.h"

namespace gowc::libm {

// _Feraise's exception bits
inline constexpr u32 kInvalid = 0x20000000;
inline constexpr u32 kDivByZero = 0x04000000;
inline constexpr u32 kOverflow = 0x10000000;
inline constexpr u32 kUnderflow = 0x08000000;

// _FDtest / _FDint / _FExp return codes
inline constexpr s16 kFinite = -1, kZero = 0, kInf = 1, kNan = 2;

f32 acosf(f32 x);                // 0x232bc8
f32 atan2f(f32 y, f32 x);        // 0x232ca8
f32 powf(f32 x, f32 y);          // 0x232e20
f32 sqrtf(f32 x);                // 0x23343c
f32 fmodf(f32 x, f32 y);         // 0x233ef4
// base 0: natural log, < 0: log2, > 0: log10
f32 log_base(f32 x, s32 base);   // 0x2339bc

// the internal helpers (also used by the libm functions at 0x319xxx)
// atan(x) folded by an octant code: bit 1 negates, (idx & 7) adds a multiple of pi/6, bit 3 negates the sum
f32 atan_octant(f32 x, u32 idx);          // 0x23357c _FAtan
s16 classify(const f32* x);               // 0x233730 _FDtest
// drops the bits of *x worth less than 2^-xexp: kFinite if any were set, else 0 (or kInf / kNan)
s16 drop_fraction(f32* x, s16 xexp);      // 0x23361c _FDint
// *x = y * e^*x * 2^eoff: 0 when it underflows (or y is 0), kInf when it overflows, else the scale's code
s16 exp_scaled(f32* x, f32 y, s16 eoff);  // 0x23384c _FExp
void raise(u32 except);                   // 0x23379c _Feraise (errno; the FPSCR part has no effect here)

}  // namespace gowc::libm
