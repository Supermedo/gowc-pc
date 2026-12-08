// SuperMedo God of War Collection PC - decompiled GOW1: quat→matrix helpers used by component
// spline / orientation evaluators.
#include "gowc/types.h"
#include "gow1/component/quat_lib.h"

namespace gowc::component {


static void quat_to_m3x4(f32 x, f32 y, f32 z, f32 w, be<f32>* m) {
    f32 x2 = x + x, y2 = y + y;
    f32 zz = z * (z + z);
    f32 wz = w * (z + z);
    f32 one = 1.0f;
    f32 t = one - x * x2;
    m[9] = 0.0f;
    m[11] = 0.0f;
    m[10] = 0.0f;
    m[5] = w * x2 + y2 * z;
    m[7] = y2 * z - w * x2;
    m[1] = wz + x2 * y;
    m[3] = x2 * y - wz;
    m[2] = x2 * z - w * y2;
    m[6] = w * y2 + x2 * z;
    m[0] = (one - y * y2) - zz;
    m[4] = t - zz;
    m[8] = t - y * y2;
}

// @gow1 002ef0b8 @gow2 00202ad8
// Limit the rotation from `from` toward the quat currently in `m` to `max_deg` degrees, then
// overwrite `m` with the corresponding 3×4 rotation matrix (translation column cleared).
void quat_delta_to_matrix3x4(f32 max_deg, be<f32>* from, void* /*unused*/, be<f32>* m) {
    f32 a[4], b[4];
    mat34_to_quat(a, from);
    mat34_to_quat(b, m);
    quat_align(b, a);
    const f32 ang = quat_angle_acos(a, b);
    f32 x = a[0], y = a[1], z = a[2], w = a[3];
    const f32 lim = max_deg * 0.017453292f;
    if (lim < ang) {
        f32 out[4];
        quat_slerp(lim / ang, out, b, a);
        x = out[0];
        y = out[1];
        z = out[2];
        w = out[3];
    }
    quat_to_m3x4(x, y, z, w, m);
}

// @gow1 002ef264 @gow2 00202c84  the outer Catmull-Rom points: a missing a becomes p0 - n, a missing b p1 - n, n the unit
// p0 -> p1 (both minus, as on the PS3)
void catmull_endpoints(f32* out_a, f32* out_b, f32* a, f32* p0, f32* p1, f32* b) {
    if (a && b) {
        for (int i = 0; i < 3; ++i) out_a[i] = a[i];
        for (int i = 0; i < 3; ++i) out_b[i] = b[i];
        return;
    }
    f32 n[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
    vec3_normalize(n);
    if (!a) {
        for (int i = 0; i < 3; ++i) out_a[i] = p0[i] - n[i];
        if (b) {
            for (int i = 0; i < 3; ++i) out_b[i] = b[i];
            return;
        }
    } else {
        for (int i = 0; i < 3; ++i) out_a[i] = a[i];
    }
    for (int i = 0; i < 3; ++i) out_b[i] = p1[i] - n[i];
}

}  // namespace gowc::component
