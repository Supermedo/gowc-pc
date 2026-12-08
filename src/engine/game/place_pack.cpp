// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a place (a matrix) packed into a position,
// a scale word and a quaternion of bytes, and back (moved here from
// src/gow1/game/script_spawn.cpp; declared in gow1/game/saved_level_obj.h).
#include <cmath>

#include "gow1/core/quat.h"
#include "gow1/game/saved_level_obj.h"

namespace gowc::game {

// @gow1 0002455c @gow2 0002334c  a place packed: its position, its uniform scale (the first axis' length x 64000 / 100) and
// its rotation as a quaternion of bytes (x 127)
void place_pack(const engine::Mat4* m, be<f32>* x, be<f32>* y, be<f32>* z, be<u16>* scale, s8* qx, s8* qy,
                s8* qz, s8* qw) {
    const f32 m0 = m->m[0], m1 = m->m[1], m2 = m->m[2];
    const f32 len = std::sqrt(m2 * m2 + m0 * m0 + m1 * m1);
    *scale = u16(s32((len * 64000.0f) / 100.0f));
    be<f32> rows[12];
    for (int i = 0; i < 12; ++i) rows[i] = f32(m->m[i]) / len;
    be<f32> q[4];
    math::mat3_to_quat(q, rows);
    *qx = s8(s32(f32(q[0]) * 127.0f));
    *qy = s8(s32(f32(q[1]) * 127.0f));
    *qz = s8(s32(f32(q[2]) * 127.0f));
    *qw = s8(s32(f32(q[3]) * 127.0f));
    *x = f32(m->m[12]);
    *y = f32(m->m[13]);
    *z = f32(m->m[14]);
}

// @gow1 000153b0 @gow2 00023188  a packed place unpacked into a matrix (the quaternion normalized, the scale x 100 / 64000)
engine::Mat4* place_unpack(f32 x, f32 y, f32 z, engine::Mat4* out, u16 scale, s8 bx, s8 by, s8 bz, s8 bw) {
    f32 qy = f32(by) / 127.0f;
    f32 qx = f32(bx) / 127.0f;
    f32 qz = f32(bz) / 127.0f;
    f32 qw = f32(bw) / 127.0f;
    const f32 n = std::sqrt(qw * qw + qz * qz + qx * qx + qy * qy);
    if (n != 0.0f) {
        qy /= n;
        qz /= n;
        qw /= n;
        qx /= n;
    }
    const f32 z2 = qz + qz;
    const f32 y2 = qy + qy;
    auto* m = out->m;
    m[14] = z;
    m[13] = y;
    m[12] = x;
    m[15] = 1.0f;
    const f32 xx = (qx + qx) * qx;
    const f32 xw = (qx + qx) * qw;
    const f32 s = (f32(scale) * 100.0f) / 64000.0f;
    const f32 zero = s * 0.0f;
    m[11] = zero;
    m[4] = (y2 * qx - z2 * qw) * s;
    m[1] = s * (z2 * qw + y2 * qx);
    m[3] = zero;
    m[7] = zero;
    m[8] = (z2 * qx + y2 * qw) * s;
    m[9] = s * (z2 * qy - xw);
    m[2] = s * (z2 * qx - y2 * qw);
    m[0] = (1.0f - (z2 * qz + y2 * qy)) * s;
    m[5] = s * (1.0f - (z2 * qz + xx));
    m[10] = s * (1.0f - (y2 * qy + xx));
    m[6] = s * (z2 * qy + xw);
    return out;
}

}  // namespace gowc::game
