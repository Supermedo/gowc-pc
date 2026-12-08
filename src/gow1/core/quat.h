// SuperMedo God of War Collection PC - decompiled GOW1: rotation matrix -> quaternion.
#pragma once
#include "gowc/types.h"

namespace gowc::math {

// The quaternion (x, y, z, w) of the rotation in rows 0..2 of a row-major matrix (12 floats; the PS3 passes
// the three rows by value). Picks the largest of w / x / y / z to divide by, as usual.
void mat3_to_quat(be<f32>* out, const be<f32>* rows);   // 0x1cb5d0
// The spherical blend from a to b at t (b flipped to a's side first; a straight blend when they are within
// 1e-7); spins adds spins * pi to the arc. a and b are (x, y, z, w).
void quat_slerp(f32 t, f32 spins, be<f32>* out, const be<f32>* a, const be<f32>* b);   // 0x1cb940

}  // namespace gowc::math
