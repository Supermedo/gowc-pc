// SuperMedo God of War Collection PC - decompiled GOW1: squad-interpolated quat → 3×4 matrix
// with Catmull translation (0x2efa8c / 0x2efdbc).
#include "gowc/types.h"
#include "gow1/component/quat_lib.h"

#include <cstring>

namespace gowc::component {


// Transform with translation at +0x24/+0x28/+0x2c (quat loaded via helper from the object).
struct XformQuat {
    u8 _00[0x24];
    be<f32> tx;  // +0x24
    be<f32> ty;  // +0x28
    be<f32> tz;  // +0x2c
};

static void quat_to_rot(f32 x, f32 y, f32 z, f32 w, be<f32>* m) {
    f32 x2 = x + x, y2 = y + y;
    f32 zz = z * (z + z);
    f32 wz = w * (z + z);
    f32 one = 1.0f;
    f32 t = one - x * x2;
    m[0] = (one - y * y2) - zz;
    m[1] = wz + x2 * y;
    m[2] = x2 * z - w * y2;
    m[3] = x2 * y - wz;
    m[4] = t - zz;
    m[5] = w * x2 + y2 * z;
    m[6] = w * y2 + x2 * z;
    m[7] = y2 * z - w * x2;
    m[8] = t - y * y2;
}

// @gow1 002efa8c @gow2 002034ac  the rotation squad-interpolated between x1 and x2 (x0 / x3 the outer keys; with `negate`
// the first key's quaternion is negated first), the translation Catmull-Rom
be<f32>* quat_squad_matrix3x4(be<f32>* out_m3x4, XformQuat* x0, XformQuat* x1, XformQuat* x2, XformQuat* x3, f32 t,
                          bool negate) {
    f32 q0[4], q1[4], q2[4], q3[4], qs[4];
    mat34_to_quat(q0, reinterpret_cast<const be<f32>*>(x0));
    mat34_to_quat(q1, reinterpret_cast<const be<f32>*>(x1));
    mat34_to_quat(q2, reinterpret_cast<const be<f32>*>(x2));
    mat34_to_quat(q3, reinterpret_cast<const be<f32>*>(x3));
    if (negate) {
        q0[2] = -q0[2];
        q0[0] = -q0[0];
        q0[1] = -q0[1];
        q0[3] = -q0[3];
    }
    quat_align(q1, q0);
    quat_align(q2, q1);
    quat_align(q3, q2);
    quat_squad4(t, qs, q0, q1, q2, q3);
    quat_to_rot(qs[0], qs[1], qs[2], qs[3], out_m3x4);

    f32 t2 = t * t;
    f32 t3 = t * t2;
    f32 w0 = f32(t * -0.5 + f64(t3 * -0.5 + t2));
    f32 w1 = f32(t3 * 1.5 + f64(t2 * -2.5)) + 1.0f;
    f32 w2 = f32(t * 0.5 + f64(t3 * -1.5 + f64(t2 + t2)));
    f32 w3 = f32(t3 * 0.5 + f64(t2 * -0.5));
    out_m3x4[9] = w3 * f32(x3->tx) + w2 * f32(x2->tx) + w0 * f32(x0->tx) + w1 * f32(x1->tx);
    out_m3x4[10] = w3 * f32(x3->ty) + w2 * f32(x2->ty) + w0 * f32(x0->ty) + w1 * f32(x1->ty);
    out_m3x4[11] = w3 * f32(x3->tz) + w2 * f32(x2->tz) + w0 * f32(x0->tz) + w1 * f32(x1->tz);
    return out_m3x4;
}

// @gow1 002efdbc @gow2 002037dc  the same with optional outer keys: a missing one is the inner key moved back (a) or on
// (d) by the inner span c - b (normalised)
be<f32>* quat_squad_matrix3x4_ends(be<f32>* out, XformQuat* a, XformQuat* b, XformQuat* c, XformQuat* d, f32 t,
                               bool negate) {
    if (a && d) return quat_squad_matrix3x4(out, a, b, c, d, t, negate);
    f32 delta[3] = {f32(c->tx) - f32(b->tx), f32(c->ty) - f32(b->ty), f32(c->tz) - f32(b->tz)};
    vec3_normalize(delta);
    XformQuat x0;
    XformQuat x3;
    if (a) {
        x0 = *a;
    } else {
        x0 = *b;
        x0.tx = f32(b->tx) - delta[0];
        x0.ty = f32(b->ty) - delta[1];
        x0.tz = f32(b->tz) - delta[2];
    }
    if (d) {
        x3 = *d;
    } else {
        x3 = *c;
        x3.tx = f32(c->tx) + delta[0];
        x3.ty = f32(c->ty) + delta[1];
        x3.tz = f32(c->tz) + delta[2];
    }
    return quat_squad_matrix3x4(out, &x0, b, c, &x3, t, negate);
}

}  // namespace gowc::component
