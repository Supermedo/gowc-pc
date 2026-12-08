// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the particle motion of the render frame
// begin and the force entries (see c13_motion.h). Moved from src/gow1/engine/c13_frame.cpp.
// GOW2's force_entry_make is GOW1's with the force object's kind / parameters 8 bytes earlier (+0x78 / +0x7c).
#include <cmath>
#include <cstring>

#include "engine/engine/c13_motion.h"
#include "gowc/game.h"

extern "C" gowc::u8 g_006d15b8[];   // the fieldtest object: its handler table at +0x50 (fieldtest_table.cpp)

namespace gowc::engine {

// @gow1 001d60e0 @gow2 00235584  a class-30 force object (kind: +0x80 low 4 bits; parameters at +0x84; GOW2 +0x78 / +0x7c) as one force entry:
// its a / b vectors and the six functions of its row of the fieldtest table. Returns 1.
//   0 / >7 (row 7) and 1 (row 0): a uniform pull, b.w = +/-16 * p[0], a.w = p[1]
//   4 (row 3, x256) and 5 (row 4, x32): a point force at the node's position, b.w = k * p[0]
//   2 (row 1, negated), 3 (row 2), 6 (row 5): a direction force, b = the node's rotation of p[2..4]
//   normalised, b.w = 16 * p[0]; 7 (row 6): the same at the node's position with x10
s32 force_entry_make(u8* f, ForceEntry* out) {
    const u32 kind = u32(*reinterpret_cast<const be<u32>*>(f + GOWC_PICK(0x80, 0x78))) & 0xf;
    const auto* p = ptr<const be<f32>>(u32(*reinterpret_cast<const be<u32>*>(f + GOWC_PICK(0x84, 0x7c))));
    f32 ax = 0.0f, ay = 0.0f, az = 0.0f, aw, bx = 0.0f, by = 0.0f, bz = 0.0f, bw;
    u32 row;
    Mat4 m;
    const auto direction = [&](f32 k, f32 px, f32 py, f32 pz, bool neg) {
        // the node's rotation of p[2..4] (+ position * 0: kept for its NaN / infinity)
        const f32 x0 = std::fmaf(f32(p[4]), m.m[8], std::fmaf(f32(p[2]), m.m[0], f32(p[3]) * m.m[4]));
        const f32 y0 = std::fmaf(f32(p[4]), m.m[9], std::fmaf(f32(p[2]), m.m[1], f32(p[3]) * m.m[5]));
        const f32 z0 = std::fmaf(f32(p[4]), m.m[10], std::fmaf(f32(p[2]), m.m[2], f32(p[3]) * m.m[6]));
        const f32 y = std::fmaf(py, 0.0f, y0);
        const f32 x = std::fmaf(px, 0.0f, x0);
        const f32 z = std::fmaf(pz, 0.0f, z0);
        const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        bx = x;
        by = y;
        bz = z;
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            bz = z * inv;
            bx = x * inv;
            by = y * inv;
        }
        bw = k * f32(p[0]);
        if (neg) bw = -bw;
        aw = p[1];
    };
    switch (kind) {
    case 1:
        row = 0;
        bw = -(f32(p[0]) * 16.0f);
        aw = p[1];
        break;
    case 2:
    case 3:
    case 6:
        row = kind == 2 ? 1 : kind == 3 ? 2 : 5;
        node_get_world(reinterpret_cast<Node*>(f + 8), &m);
        direction(16.0f, m.m[12], m.m[13], m.m[14], kind == 2);
        break;
    case 4:
    case 5:
        row = kind == 4 ? 3 : 4;
        node_get_world(reinterpret_cast<Node*>(f + 8), &m);
        ax = m.m[12];
        ay = m.m[13];
        az = m.m[14];
        bw = (kind == 4 ? 256.0f : 32.0f) * f32(p[0]);
        aw = p[1];
        break;
    case 7:
        row = 6;
        node_get_world(reinterpret_cast<Node*>(f + 8), &m);
        ax = m.m[12];
        ay = m.m[13];
        az = m.m[14];
        direction(10.0f, ax, ay, az, false);
        break;
    default:   // 0 and above 7
        row = 7;
        bw = f32(p[0]) * 16.0f;
        aw = p[1];
        break;
    }
    out->a.x = ax;
    out->a.y = ay;
    out->a.z = az;
    out->a.w = aw;
    out->b.x = bx;
    out->b.y = by;
    out->b.z = bz;
    out->b.w = bw;
    std::memcpy(&out->old_fn, g_006d15b8 + 0x50 + row * 24, 24);
    return 1;
}

namespace {

// frsqrte (an estimate on the PS3; exact here)
f32 rsqrt_est(f32 v) { return f32(1.0 / std::sqrt(f64(v))); }

// the sphere grows (half way) to take in (x, y, z)
void sphere_grow(Vec4* s, f32 x, f32 y, f32 z) {
    const f32 cx = s->x, cy = s->y, cz = s->z, r = s->w;
    const f32 dy = y - cy, dx = x - cx, dz = z - cz;
    const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    const f32 d = std::sqrt(d2);
    f32 nx = cx, ny = cy, nz = cz, nr = r;
    if (!(d <= r)) {
        nr = (d + r) * 0.5f;
        const f32 k = rsqrt_est(d2) * (nr - r);
        nz = std::fmaf(dz, k, cz);
        nx = std::fmaf(dx, k, cx);
        ny = std::fmaf(dy, k, cy);
    }
    s->x = nx;
    s->z = nz;
    s->w = nr;
    s->y = ny;
}


be<f32>* f4(u8* p) { return reinterpret_cast<be<f32>*>(p); }

}  // namespace

// @gow1 001d65dc @gow2 00235a80  the n particles born since the last frame, at the block's time t: where they were born plus
// their velocity times their age (t less the position's w), written with the velocity to the destination;
// out: the sphere around them. Strides in qwords.
void particles_place_new(f32 t, Vec4* out, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw,
                         s32 vel_qw, s32 n) {
    {
        be<f32>* ps = f4(pos_src);
        be<f32>* vs = f4(vel_src);
        const f32 age = t - f32(ps[3]);
        const f32 vx = vs[0], vy = vs[1], vz = vs[2];
        const f32 z = std::fmaf(vz, age, ps[2]);
        const f32 x = std::fmaf(vx, age, ps[0]);
        const f32 y = std::fmaf(vy, age, ps[1]);
        be<f32>* pd = f4(pos_dst);
        be<f32>* vd = f4(vel_dst);
        pd[2] = z;
        pd[0] = x;
        pd[1] = y;
        vd[2] = vz;
        vd[0] = vx;
        vd[1] = vy;
        out->x = x;
        out->y = y;
        out->z = z;
        out->w = 0.0f;
    }
    const s32 ps_step = pos_qw * 16, vs_step = vel_qw * 16;
    for (s32 i = 1; i < n; ++i) {
        pos_src += ps_step;
        vel_src += vs_step;
        pos_dst += ps_step;
        vel_dst += vs_step;
        be<f32>* ps = f4(pos_src);
        be<f32>* vs = f4(vel_src);
        const f32 birth = ps[3];
        const f32 age = t - birth;
        const f32 vx = vs[0], vy = vs[1], vz = vs[2], vw = vs[3];
        const f32 z = std::fmaf(age, vz, ps[2]);
        const f32 x = std::fmaf(age, vx, ps[0]);
        const f32 y = std::fmaf(age, vy, ps[1]);
        be<f32>* pd = f4(pos_dst);
        be<f32>* vd = f4(vel_dst);
        pd[3] = birth;
        pd[2] = z;
        pd[0] = x;
        pd[1] = y;
        vd[3] = vw;
        vd[2] = vz;
        vd[0] = vx;
        vd[1] = vy;
        sphere_grow(out, x, y, z);
    }
}

// @gow1 001d676c @gow2 00235c10  the n particles of earlier frames moved one step (position += velocity * step), written with
// the velocity to the destination; out: the sphere around them
void particles_move(f32 step, Vec4* out, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, s32 pos_qw,
                    s32 vel_qw, s32 n) {
    {
        be<f32>* ps = f4(pos_src);
        be<f32>* vs = f4(vel_src);
        const f32 vx = vs[0], vy = vs[1], vz = vs[2], vw = vs[3];
        const f32 z = std::fmaf(vz, step, ps[2]);
        const f32 x = std::fmaf(vx, step, ps[0]);
        const f32 y = std::fmaf(vy, step, ps[1]);
        const f32 w = ps[3];
        be<f32>* pd = f4(pos_dst);
        be<f32>* vd = f4(vel_dst);
        pd[3] = w;
        pd[2] = z;
        pd[0] = x;
        pd[1] = y;
        vd[3] = vw;
        vd[0] = vx;
        vd[1] = vy;
        vd[2] = vz;
        out->x = x;
        out->y = y;
        out->z = z;
        out->w = 0.0f;
    }
    const s32 ps_step = pos_qw * 16, vs_step = vel_qw * 16;
    for (s32 i = 1; i < n; ++i) {
        pos_src += ps_step;
        vel_src += vs_step;
        pos_dst += ps_step;
        vel_dst += vs_step;
        be<f32>* ps = f4(pos_src);
        be<f32>* vs = f4(vel_src);
        const f32 vx = vs[0], vz = vs[2], vy = vs[1];
        const f32 z = std::fmaf(step, vz, ps[2]);
        const f32 x = std::fmaf(step, vx, ps[0]);
        const f32 y = std::fmaf(step, vy, ps[1]);
        be<f32>* pd = f4(pos_dst);
        be<f32>* vd = f4(vel_dst);
        pd[2] = z;
        pd[0] = x;
        pd[1] = y;
        vd[1] = vy;
        vd[2] = vz;
        vd[0] = vx;
        sphere_grow(out, x, y, z);
    }
}

}  // namespace gowc::engine
