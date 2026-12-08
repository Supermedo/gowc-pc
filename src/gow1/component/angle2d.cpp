// SuperMedo God of War Collection PC - decompiled GOW1: signed angle between two 2D vectors.
#include "gowc/types.h"

#include <cmath>

#include "gow1/libm/libm.h"

namespace gowc::component {


// @gow1 002ef6f0 @gow2 00203110
// Writes the signed angle (radians) from a→b into *out_angle. Returns 1 on success, 0 if a
// vector is too short to normalize.
u32 angle2d_between(f32* a, f32* b, f32* out_angle) {
    f32 ax = a[0], ay = a[1];
    f32 bx = b[0], by = b[1];
    f32 la = std::sqrt(ax * ax + ay * ay);
    if (la < 1.192093e-07f || la == 0.0f) return 0;
    f32 lb = std::sqrt(bx * bx + by * by);
    if (lb < 1.192093e-07f || lb == 0.0f) return 0;
    ax = (1.0f / la) * ax;
    ay = (1.0f / la) * ay;
    bx = (1.0f / lb) * bx;
    by = (1.0f / lb) * by;
    // atan2(cross, dot)
    *out_angle = libm::atan2f(ax * by - bx * ay, ax * bx + by * ay);   // fsqrts / fdivs: single precision
    return 1;
}

}  // namespace gowc::component
