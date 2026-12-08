// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the particle force handlers' common
// code (src/engine/engine/particle_forces.cpp; GOW2's own row: src/gow2/engine/particle_forces2.cpp).
#pragma once
#include <cmath>

#include "gow1/engine/object.h"

namespace gowc::engine::forces {

inline be<f32>* f4(u8* p) { return reinterpret_cast<be<f32>*>(p); }

// frsqrte (an estimate on the PS3; exact here)
inline f32 rsqrt_est(f32 v) { return f32(1.0 / std::sqrt(f64(v))); }

// the sphere grows (half way) to take in (x, y, z)
inline void sphere_grow(Vec4* s, f32 x, f32 y, f32 z) {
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

// moves n particles (as force_accel_old / force_accel_new) with the acceleration accel(velocity, scratch
// qword or null); `aged` takes each particle's time from its birth (position w) to t, else the step t
template <class Accel>
inline void force_move(bool aged, f32 t, Vec4* out, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst, u8* scratch,
                s32 pos_qw, s32 vel_qw, s32 n, Accel accel) {
    const s32 ps_step = pos_qw * 16, vs_step = vel_qw * 16;
    for (s32 i = 0; i < n; ++i) {
        be<f32>* ps = f4(pos_src);
        be<f32>* vs = f4(vel_src);
        be<f32>* pd = f4(pos_dst);
        be<f32>* vd = f4(vel_dst);
        const f32 birth = ps[3];
        const f32 dt = aged ? t - birth : t;
        const f32 vx = vs[0], vy = vs[1], vz = vs[2];
        f32 ax, ay, az;
        accel(ps, vx, vy, vz, scratch ? f4(scratch) : nullptr, ax, ay, az);
        const f32 x = std::fmaf(vx, dt, ps[0]);
        const f32 y = std::fmaf(vy, dt, ps[1]);
        const f32 z = std::fmaf(vz, dt, ps[2]);
        pd[3] = birth;
        pd[0] = x;
        pd[1] = y;
        pd[2] = z;
        vd[3] = 1.0f;
        vd[2] = std::fmaf(dt, az, vz);
        vd[0] = std::fmaf(dt, ax, vx);
        vd[1] = std::fmaf(dt, ay, vy);
        if (i == 0) {
            out->x = x;
            out->y = y;
            out->z = z;
            out->w = 0.0f;
        } else {
            sphere_grow(out, x, y, z);
        }
        pos_src += ps_step;
        vel_src += vs_step;
        pos_dst += ps_step;
        vel_dst += vs_step;
        if (scratch) scratch += 16;
    }
}

}  // namespace gowc::engine::forces
