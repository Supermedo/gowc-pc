// SuperMedo God of War Collection PC - decompiled GOW1: the quaternion / small-vector library at
// 0x1000c0..0x1027fc. Quaternions are (x, y, z, w) native floats (the callers' stack copies);
// matrices are game data (big-endian): 3x3 with rows of 3 floats (0x24 bytes), a "Mat34" adds the
// translation at +0x24. Vectors given to the vec3 helpers are native, except vec3_write's.
#pragma once
#include "gowc/types.h"

namespace gowc::core {
struct Reader;
struct Stream;
}

namespace gowc::component {

be<f32>* mat34_blend(f32 t, be<f32>* out, const be<f32>* a, const be<f32>* b);   // 0x1000c0 slerp the rotations, lerp the positions
void mat34_read(be<f32>* m, core::Reader* r);                      // 0x1003d0 (= 0x100564) 12 floats
void mat34_write(const be<f32>* m, core::Stream* s);                // 0xfff2c twelve floats
s32 quat_same_hemisphere(const f32* a, const f32* b);              // 0x1006f8 a.b >= 0
void quat_align(f32* a, const f32* b);                             // 0x100748 negates a when a.b < 0
f32 quat_angle_acos(const f32* a, const f32* b);                   // 0x1007bc 2 acos(a.b)
f32* mat3_to_quat(f32* q, const f32* m);                           // 0x100814 (the wrappers' native copy)
f32* mat4_rows_to_quat(f32* q, const be<f32>* m);                  // 0x100a60 rows of 4 floats
f32* mat34_to_quat(f32* q, const be<f32>* m);                      // 0x100ae4
f32* quat_from_rotvec(f32* q, const f32* v);                       // 0x100b68 axis * angle
f32* quat_exp(f32* q, const f32* v);                               // 0x100c8c
f32* quat_log(f32* out, const f32* q);                             // 0x100d6c
f32* quat_from_axis_angle(f32 angle, f32* q, const f32* axis);     // 0x100eac
f32 quat_angle(const f32* a, const f32* b);                        // 0x100f98 2 atan2(|a-b|, |a+b|)
f32* quat_slerp(f32 t, f32* out, const f32* a, const f32* b);      // 0x101028
f32* quat_squad(f32 t, f32* out, const f32* q0, const f32* a, const f32* b, const f32* q1);   // 0x1012cc
f32* quat_slerp_short(f32 t, f32* out, const f32* a, const f32* b);   // 0x10137c
f32* quat_squad_tangent(f32* out, const f32* prev, const f32* q, const f32* next);   // 0x101438
f32* quat_squad4(f32 t, f32* out, const f32* q0, const f32* q1, const f32* q2, const f32* q3);   // 0x101878
f32* quat_turn_tilt(f32* out, const f32* a, const f32* b);         // 0x101970 a -> b as a turn then a tilt
s32 vec3_max_axis(const f32* v);                                   // 0x102488 0 x, 1 y, 2 z
be<f32>* look_at(be<f32>* out, const be<f32>* eye, const be<f32>* target, const be<f32>* up);   // 0xffc64 3x4
be<f32>* mat34_rotate_from_to(be<f32>* out, const be<f32>* from, const be<f32>* to);   // 0xff810
s32 vec3_axis_pick(const f32* v);                                  // 0x1024d0
s32 vec3_axis_test(const f32* v);                                  // 0x10251c
f32 vec3_normalize(f32* v);                                        // 0x102588 (lengths under 0.0012: 0, untouched)
f32 vec3_normalize_eps(f32* v);                                    // 0x1026b0 (under FLT_EPSILON)
void vec3_write(const be<f32>* v, core::Stream* s);                // 0x102764
f32* vec3_length_to(f32* out, const f32* v);                       // 0x10f95c

}  // namespace gowc::component
