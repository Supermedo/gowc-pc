// SuperMedo God of War Collection PC - decompiled GOW1: rotation matrix -> quaternion (see quat.h).
#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include "gowc/game.h"

#include <bit>

#include <cmath>

namespace gowc::math {

// @gow1 001cb5d0 @gow2 002b7470 @gow1 001cb788 @gow2 002b7628
void mat3_to_quat(be<f32>* out, const be<f32>* rows) {
    const f32 m00 = rows[0], m01 = rows[1], m02 = rows[2];
    const f32 m10 = rows[4], m11 = rows[5], m12 = rows[6];
    const f32 m20 = rows[8], m21 = rows[9], m22 = rows[10];
    const f32 s01 = m11 + m00;
    const f32 trace = s01 + m22;
    if (trace >= 0.0f) {
        const f32 s = std::sqrt(trace + 1.0f);
        const f32 k = 0.5f / s;
        out[3] = k * (s * s);
        out[0] = k * (m12 - m21);
        out[1] = k * (m20 - m02);
        out[2] = k * (m01 - m10);
        return;
    }
    if (m11 > m00) {
        if (!(m22 >= m11)) {   // y is the largest
            const f32 s = std::sqrt((m11 - (m22 + m00)) + 1.0f);
            const f32 k = 0.5f / s;
            out[3] = k * (m20 - m02);
            out[0] = k * (m10 + m01);
            out[1] = k * (s * s);
            out[2] = k * (m21 + m12);
            return;
        }
    } else if (!(m22 >= m00)) {   // x is the largest
        const f32 s = std::sqrt((m00 - (m22 + m11)) + 1.0f);
        const f32 k = 0.5f / s;
        out[3] = k * (m12 - m21);
        out[0] = (s * s) * k;
        out[1] = k * (m10 + m01);
        out[2] = k * (m20 + m02);
        return;
    }
    // z is the largest
    const f32 s = std::sqrt((m22 - s01) + 1.0f);
    const f32 k = 0.5f / s;
    out[3] = k * (m01 - m10);
    out[0] = k * (m20 + m02);
    out[1] = k * (m21 + m12);
    out[2] = k * (s * s);
}

// @gow1 001cb940 @gow2 002b77e0  (GOW2 takes a / b by pointer and writes the flipped b back)
void quat_slerp(f32 t, f32 spins, be<f32>* out, const be<f32>* a, const be<f32>* b) {
    const f32 ax = a[0], ay = a[1], az = a[2], aw = a[3];
    f32 bx = b[0], by = b[1], bz = b[2], bw = b[3];
    f32 c = std::fmaf(bw, aw, std::fmaf(bz, az, std::fmaf(bx, ax, by * ay)));
    if (c < 0.0f) {
        c = -c;
        bw = -bw;
        bz = -bz;
        by = -by;
        bx = -bx;
    }
    f32 ka, kb;
    if (1.0f - c > std::bit_cast<f32>(0x33d6bf95u)) {   // TOC 0x500b88
        const f32 th = acos_poly(c);
        const f32 inv = 1.0f / sin_cos(th, 0);
        const f32 arc = t * std::fmaf(spins, std::bit_cast<f32>(0x40490fd8u), th);   // 0x500b8c
        ka = inv * sin_cos(th - arc, 0);
        kb = inv * sin_cos(arc, 0);
    } else {
        ka = 1.0f - t;
        kb = t;
    }
    out[0] = std::fmaf(ka, ax, kb * bx);
    out[3] = std::fmaf(ka, aw, kb * bw);
    out[2] = std::fmaf(ka, az, kb * bz);
    out[1] = std::fmaf(ka, ay, kb * by);
}

#if GOWC_GAME == 2
//  GOW1 quat_slerp 0x1cb940 with pi as 0x40490fdb (GOW1 0x40490fd8); b on the far side is flipped in
// its own memory
void quat_slerp2(f32 t, f32 spins, be<f32>* out, const be<f32>* a, be<f32>* b) {
    f32 c = std::fmaf(f32(a[3]), f32(b[3]), std::fmaf(f32(a[2]), f32(b[2]), std::fmaf(f32(a[0]), f32(b[0]), f32(a[1]) * f32(b[1]))));
    if (c < 0.0f) {
        c = -c;
        const f32 by = -f32(b[1]), bz = -f32(b[2]), bw = -f32(b[3]), bx = -f32(b[0]);
        b[1] = by;
        b[2] = bz;
        b[3] = bw;
        b[0] = bx;
    }
    f32 ka, kb = t;
    if (1.0f - c > std::bit_cast<f32>(0x33d6bf95u)) {   // TOC 0x53fe94
        const f32 th = acos_poly(c);
        const f32 inv = 1.0f / sin_cos(th, 0);
        const f32 arc = t * std::fmaf(spins, std::bit_cast<f32>(0x40490fdbu), th);   // 0x53fe98
        ka = inv * sin_cos(th - arc, 0);
        kb = inv * sin_cos(arc, 0);
    } else {
        ka = 1.0f - t;
    }
    out[3] = std::fmaf(ka, f32(a[3]), kb * f32(b[3]));
    out[0] = std::fmaf(ka, f32(a[0]), kb * f32(b[0]));
    out[1] = std::fmaf(ka, f32(a[1]), kb * f32(b[1]));
    out[2] = std::fmaf(ka, f32(a[2]), kb * f32(b[2]));
}
#endif

}  // namespace gowc::math
