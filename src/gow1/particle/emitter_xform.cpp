// SuperMedo God of War Collection PC - decompiled GOW1: the emitters' orientation writers (the table at
// 0x531798, picked by emitter_bind from the particle format and the emitter's xform_kind). Each one gets
// the particle's new velocity, a basis and the particle's orientation field.
#include <cmath>

#include "gow1/core/quat.h"
#include "gow1/particle/emitter.h"

namespace gowc::particle {

using engine::Mat4;
using engine::Vec4;

namespace {

// @gow1 001ed064 @gow2 002ce08c @gow1 001ed070 @gow2 002ce0c8
void xform_none(Vec4, Mat4*, be<f32>*) {}

// @gow1 001ed6cc @gow2 002ce71c  the direction of v (w kept)
void xform_dir(Vec4 v, Mat4*, be<f32>* dst) {
    f32 x = v.x, y = v.y, z = v.z;
    const f32 w = v.w;
    const f32 l = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    if (l != 0.0f) {
        const f32 k = 1.0f / l;
        z = k * z;
        x = k * x;
        y = k * y;
    }
    dst[3] = w;
    dst[0] = x;
    dst[1] = y;
    dst[2] = z;
}

// @gow1 001ed69c @gow2 002ce098  the basis's row 2
void xform_row2(Vec4, Mat4* basis, be<f32>* dst) {
    const be<f32>* r = basis->m + 8;
    const f32 x = r[0], w = r[3], z = r[2];
    dst[1] = f32(r[1]);
    dst[3] = w;
    dst[0] = x;
    dst[2] = z;
}

// @gow1 001ed734 @gow2 002ce784  the basis's rows 0 and 1
void xform_rows01(Vec4, Mat4* basis, be<f32>* dst) {
    for (int i = 0; i < 8; ++i) dst[i] = f32(basis->m[i]);
}

// @gow1 001ed5c8 @gow2 002ce648  the basis as a quaternion
void xform_quat(Vec4, Mat4* basis, be<f32>* dst) {
    be<f32> q[4];
    math::mat3_to_quat(q, basis->m);
    dst[3] = f32(q[3]);
    dst[0] = f32(q[0]);
    dst[1] = f32(q[1]);
    dst[2] = f32(q[2]);
}

// @gow1 001ee270 @gow2 002cf34c  3 rows: c = a x b normalised (another axis when a and b are parallel), b x c... and b
void basis_from(Vec4 a, const Vec4* b, be<f32>* dst) {
    const f32 ax = a.x, ay = a.y, az = a.z;
    const f32 bx = b->x, by = b->y, bz = b->z, bw = b->w;
    f32 cy = std::fmaf(az, bx, -(bz * ax));
    f32 cx = std::fmaf(ay, bz, -(az * by));
    f32 cz = std::fmaf(by, ax, -(ay * bx));
    f32 l2 = std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy));
    if (!(std::sqrt(l2) >= 1e-4f)) {   // a parallel to b (or NaN): b x (0, 1, 0)
        const f32 bx0 = bx * 0.0f, by0 = by * 0.0f, bz0 = bz * 0.0f;
        cy = bx0 - bz;
        cz = by - bx0;
        cx = bz0 - by0;
        l2 = std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy));
        if (std::sqrt(l2) < 1e-4f) {   // then b x (1, 0, 0)
            cx = bz - by0;
            cy = bx0 - bz0;
            cz = by0 - bx;
            l2 = std::fmaf(cz, cz, std::fmaf(cy, cy, cx * cx));
        }
    }
    const f32 l = std::sqrt(l2);
    if (l != 0.0f) {
        const f32 k = 1.0f / l;
        cz = cz * k;
        cx = cx * k;
        cy = cy * k;
    }
    dst[0] = cx;
    dst[3] = 0.0f;
    dst[1] = cy;
    dst[2] = cz;
    dst[4] = std::fmaf(cz, by, -(cy * bz));
    dst[7] = 0.0f;
    dst[5] = std::fmaf(cx, bz, -(cz * bx));
    dst[6] = std::fmaf(cy, bx, -(cx * by));
    dst[8] = bx;
    dst[11] = bw;
    dst[9] = by;
    dst[10] = bz;
}

// @gow1 001ee578 @gow2 002cf654  basis_from((1, 0, 0), the direction of v)
void basis_from_dir(Vec4 v, be<f32>* dst) {
    const f32 x = v.x, y = v.y, z = v.z, w = v.w;
    const f32 l = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    Vec4 n;
    n.w = w;
    if (l == 0.0f) {
        n.z = z;
        n.y = y;
        n.x = x;
    } else {
        const f32 k = 1.0f / l;
        n.z = k * z;
        n.x = k * x;
        n.y = k * y;
    }
    Vec4 a;
    a.x = 1.0f;
    a.w = 0.0f;
    a.y = 0.0f;
    a.z = 0.0f;
    basis_from(a, &n, dst);
}

void xform_basis_dir_cb(Vec4 v, Mat4*, be<f32>* dst) { basis_from_dir(v, dst); }
void xform_basis_cb(Vec4 v, Mat4* basis, be<f32>* dst) {
    basis_from(v, reinterpret_cast<const Vec4*>(basis->m), dst);
}

// @gow1 001ee768 @gow2 002cf844  rows 0, 1 of basis_from_dir(v)
void xform_dir_rows01(Vec4 v, Mat4*, be<f32>* dst) {
    be<f32> t[12];
    basis_from_dir(v, t);
    for (int i = 0; i < 8; ++i) dst[i] = f32(t[i]);
}

// @gow1 001ee4cc @gow2 002cf5a8  rows 0, 1 of basis_from(v, basis row 0)
void xform_basis_rows01(Vec4 v, Mat4* basis, be<f32>* dst) {
    be<f32> t[12];
    basis_from(v, reinterpret_cast<const Vec4*>(basis->m), t);
    for (int i = 0; i < 8; ++i) dst[i] = f32(t[i]);
}

// @gow1 001ee6b4 @gow2 002cf790  the quaternion of basis_from_dir(v)
void xform_dir_quat(Vec4 v, Mat4*, be<f32>* dst) {
    Mat4 t;
    basis_from_dir(v, t.m);
    xform_quat(v, &t, dst);
}

// @gow1 001ee418 @gow2 002cf4f4  the quaternion of basis_from(v, basis row 0)
void xform_basis_quat(Vec4 v, Mat4* basis, be<f32>* dst) {
    Mat4 t;
    basis_from(v, reinterpret_cast<const Vec4*>(basis->m), t.m);
    xform_quat(v, &t, dst);
}

// @gow1 001ee660 @gow2 002cf73c  (computes basis_from_dir(v) into a local and drops it)
void xform_dir_dropped(Vec4 v, Mat4*, be<f32>*) {
    be<f32> t[12];
    basis_from_dir(v, t);
}

// @gow1 001ee3c4 @gow2 002cf4a0  (computes basis_from(v, basis row 0) into a local and drops it)
void xform_basis_dropped(Vec4 v, Mat4* basis, be<f32>*) {
    be<f32> t[12];
    basis_from(v, reinterpret_cast<const Vec4*>(basis->m), t);
}

}  // namespace

// rows: the field emitter_bind found (0: none, 1: format[6] alone, 2: format[4] alone, 3: [4] and [6],
// 4: [8], 5: [7]); columns: Emitter::xform_kind
const EmitterXform g_emitter_xforms[36] = {   // @gow1 00531798 @gow2 0056ca84
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    xform_dir, nullptr, xform_none, xform_row2, xform_none, xform_none,
    xform_dir_rows01, xform_basis_rows01, nullptr, xform_rows01, xform_none, xform_none,
    xform_basis_dir_cb, xform_basis_cb, xform_none, nullptr, xform_none, xform_none,
    xform_dir_quat, xform_basis_quat, xform_none, xform_quat, nullptr, xform_none,
    xform_dir_dropped, xform_basis_dropped, xform_none, xform_none, xform_none, nullptr,
};

}  // namespace gowc::particle
