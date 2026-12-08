// SuperMedo God of War Collection PC - decompiled GOW1: the libm single-precision sine/cosine core.
#pragma once
#include "gowc/types.h"

namespace gowc::math {

// sin (which 0) or cos (which 1) of a float angle in radians
f32 sin_cos(f32 angle, u32 which);   // 0x233bb8
// the sign of x as 1.0 / -1.0 (0.0 for either zero)
f32 sign_unit(f32 x);                // 0x1cb30c
// the game's float arctangent (a 9th-order odd polynomial, folded through 1/x above 1)
f32 atan_poly(f32 x);                // 0x1cb344
// the angle of (x, y) measured from +y towards +x: atan(x / y) put in the right half turn
f32 atan2_xy(f32 x, f32 y);          // 0x1cb3e0
// the game's float arcsine (pi/2 less a square root times a cubic; 0 for |x| > 1)
f32 asin_poly(f32 x);                // 0x1cb56c
// the game's float arccosine (a square root times a cubic, folded for x < 0; 0 for |x| > 1)
f32 acos_poly(f32 x);                // 0x1cb49c

}  // namespace gowc::math
