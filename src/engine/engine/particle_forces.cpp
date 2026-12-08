// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2 (moved from src/gow1/engine): the particle force handlers of the fieldtest table
// (0x6d1608, six per force row: old / new alone, chain first / mid, chain end old / new; see c13_frame.cpp
// force_entry_make; GOW2's table: src/gow2/engine/fieldtest_table.cpp). A handler moves n particles (strides in qwords) from the source streams to the
// destination ones and returns the sphere around them (grown half way, as sphere_grow).
#include <cmath>

#include "engine/engine/particle_forces.h"
#include "gow1/engine/object.h"
#include "sdk/libc.h"

namespace gowc::engine {

using namespace forces;

// ---------------------------------------------------------------------------------------------------------
// row 5 (kind 6): a constant acceleration b.w * b (the direction made by force_entry_make)

// @gow1 003996bc @gow1 0039abac @gow2 00414398 @gow2 00417374  (row 2's copy)  the particles of earlier frames: one step (position += velocity * step, velocity += the
// acceleration * step, its w 1)
void force_accel_old(f32 step, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                     s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 dvz = step * (f32(b.w) * f32(b.z));
    const f32 dvx = step * (f32(b.w) * f32(b.x));
    const f32 dvy = step * (f32(b.w) * f32(b.y));
    const s32 ps_step = pos_qw * 16, vs_step = vel_qw * 16;
    for (s32 i = 0; i < n; ++i) {
        be<f32>* ps = f4(pos_src);
        be<f32>* vs = f4(vel_src);
        be<f32>* pd = f4(pos_dst);
        be<f32>* vd = f4(vel_dst);
        const f32 vx = vs[0], vy = vs[1], vz = vs[2];
        const f32 x = std::fmaf(vx, step, ps[0]);
        const f32 y = std::fmaf(vy, step, ps[1]);
        const f32 z = std::fmaf(vz, step, ps[2]);
        pd[3] = f32(ps[3]);
        pd[0] = x;
        pd[1] = y;
        pd[2] = z;
        vd[3] = 1.0f;
        vd[2] = vz + dvz;
        vd[0] = vx + dvx;
        vd[1] = vy + dvy;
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
    }
}

// @gow1 0039d3e8 @gow2 00414178 @gow2 00417154 @gow1 0039a98c  (row 2's copy)  the particles born since the last frame, at the block's time t: each by its age (t less the
// position's w), as force_accel_old
void force_accel_new(f32 t, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                     s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 ax = f32(b.w) * f32(b.x);
    const f32 az = f32(b.w) * f32(b.z);
    const f32 ay = f32(b.w) * f32(b.y);
    const s32 ps_step = pos_qw * 16, vs_step = vel_qw * 16;
    for (s32 i = 0; i < n; ++i) {
        be<f32>* ps = f4(pos_src);
        be<f32>* vs = f4(vel_src);
        be<f32>* pd = f4(pos_dst);
        be<f32>* vd = f4(vel_dst);
        const f32 birth = ps[3];
        const f32 age = t - birth;
        const f32 vx = vs[0], vy = vs[1], vz = vs[2];
        pd[3] = birth;
        const f32 x = std::fmaf(vx, age, ps[0]);
        const f32 y = std::fmaf(vy, age, ps[1]);
        const f32 z = std::fmaf(vz, age, ps[2]);
        pd[0] = x;
        pd[1] = y;
        pd[2] = z;
        vd[0] = std::fmaf(ax, age, vx);
        vd[1] = std::fmaf(ay, age, vy);
        vd[2] = std::fmaf(az, age, vz);
        vd[3] = 1.0f;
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
    }
}

// rows 5 and 2 in a chain: the first and middle forces add their acceleration to each particle's scratch qword
// (w: b.w squared), the last one moves the particles with its own plus the scratch's

// @gow1 003980c4 @gow2 00412d6c @gow2 00412ecc @gow1 00398318  (row 2 (kind 3) has its own copy)  the first: each scratch qword set to (b.w * b.xyz, b.w * b.w)
void force_accel_chain_first(Vec4, Vec4 b, u8*, u8*, u8* scratch, s32, s32, s32 n) {
    if (n == 0) return;
    const f32 w = b.w;
    const f32 x = w * f32(b.x), y = w * f32(b.y), z = w * f32(b.z), ww = w * w;
    for (s32 i = 0; i < n; ++i, scratch += 16) {
        be<f32>* s = f4(scratch);
        s[0] = x;
        s[1] = y;
        s[2] = z;
        s[3] = ww;
    }
}

// @gow1 00398218 @gow2 00412dcc @gow1 00398298 @gow2 00412e4c  (row 2 (kind 3) has its own copy)  a middle one: the same added
void force_accel_chain_mid(Vec4, Vec4 b, u8*, u8*, u8* scratch, s32, s32, s32 n) {
    if (n == 0) return;
    const f32 w = b.w;
    const f32 x = w * f32(b.x), y = w * f32(b.y), z = w * f32(b.z), ww = w * w;
    for (s32 i = 0; i < n; ++i, scratch += 16) {
        be<f32>* s = f4(scratch);
        s[0] = f32(s[0]) + x;
        s[1] = f32(s[1]) + y;
        s[2] = f32(s[2]) + z;
        s[3] = ww + f32(s[3]);
    }
}

namespace {
// the chain's last force on n particles (as force_accel_old / force_accel_new): `aged` takes each particle's
// time from its birth (position w) to t, else the step t
void force_accel_chain_end(bool aged, f32 t, Vec4* out, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                           u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 kx = f32(b.w) * f32(b.x), ky = f32(b.w) * f32(b.y), kz = f32(b.w) * f32(b.z);
    const s32 ps_step = pos_qw * 16, vs_step = vel_qw * 16;
    for (s32 i = 0; i < n; ++i) {
        be<f32>* ps = f4(pos_src);
        be<f32>* vs = f4(vel_src);
        be<f32>* pd = f4(pos_dst);
        be<f32>* vd = f4(vel_dst);
        be<f32>* sc = f4(scratch);
        const f32 ax = kx + f32(sc[0]), ay = ky + f32(sc[1]), az = kz + f32(sc[2]);
        const f32 birth = ps[3];
        const f32 dt = aged ? t - birth : t;
        const f32 vx = vs[0], vy = vs[1], vz = vs[2];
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
        scratch += 16;
    }
}
}  // namespace

// @gow1 0039d180 @gow2 00413f10 @gow2 00416eec @gow1 0039a72c  (row 2 (kind 3) has its own copy)  the last, on the particles of earlier frames (one step)
void force_accel_chain_end_old(f32 step, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                               u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    force_accel_chain_end(false, step, out, b, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n);
}

// @gow1 0039cf18 @gow2 00413ca8 @gow2 00416c84 @gow1 0039a4c4  (row 2 (kind 3) has its own copy)  the last, on the particles born since (each by its age)
void force_accel_chain_end_new(f32 t, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                               u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    force_accel_chain_end(true, t, out, b, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n);
}

// row 0 (kind 1, b.w = -16 * the strength) in a chain: a pull against the velocity

// @gow1 00398124 @gow2 00412cfc  the first: each scratch qword set to (b.w * the particle's velocity, b.w)
void force_drag_chain_first(Vec4, Vec4 b, u8*, u8* vel_src, u8* scratch, s32, s32 vel_qw, s32 n) {
    if (n == 0) return;
    const f32 k = b.w;
    for (s32 i = 0; i < n; ++i, scratch += 16, vel_src += vel_qw * 16) {
        const be<f32>* v = f4(vel_src);
        be<f32>* s = f4(scratch);
        const f32 x = k * f32(v[0]), y = k * f32(v[1]), z = k * f32(v[2]);
        s[3] = k;
        s[0] = x;
        s[1] = y;
        s[2] = z;
    }
}

// @gow1 00398194 @gow2 00412c78  a middle one: the same added
void force_drag_chain_mid(Vec4, Vec4 b, u8*, u8* vel_src, u8* scratch, s32, s32 vel_qw, s32 n) {
    if (n == 0) return;
    const f32 k = b.w;
    for (s32 i = 0; i < n; ++i, scratch += 16, vel_src += vel_qw * 16) {
        const be<f32>* v = f4(vel_src);
        be<f32>* s = f4(scratch);
        const f32 w = k + f32(s[3]);
        const f32 x = std::fmaf(k, v[0], s[0]), y = std::fmaf(k, v[1], s[1]), z = std::fmaf(k, v[2], s[2]);
        s[3] = w;
        s[0] = x;
        s[1] = y;
        s[2] = z;
    }
}

// force_move: particle_forces.h

// row 0 (kind 1) alone and as a chain's last: the acceleration b.w * the velocity (plus the scratch's)

// @gow1 0039b55c @gow2 00413aa4  the particles of earlier frames (one step)
void force_drag_old(f32 step, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                    s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 k = b.w;
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [k](const be<f32>*, f32 vx, f32 vy, f32 vz, const be<f32>*, f32& ax, f32& ay, f32& az) {
                   ax = k * vx;
                   ay = k * vy;
                   az = k * vz;
               });
}

// @gow1 0039be48 @gow2 00415430  the particles born since (each by its age)
void force_drag_new(f32 t, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                    s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 k = b.w;
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [k](const be<f32>*, f32 vx, f32 vy, f32 vz, const be<f32>*, f32& ax, f32& ay, f32& az) {
                   ax = k * vx;
                   ay = k * vy;
                   az = k * vz;
               });
}

// @gow1 0039bc08 @gow2 004151f0  a chain's last, earlier particles
void force_drag_chain_end_old(f32 step, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                              u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 k = b.w;
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [k](const be<f32>*, f32 vx, f32 vy, f32 vz, const be<f32>* s, f32& ax, f32& ay, f32& az) {
                   ax = std::fmaf(k, vx, s[0]);
                   ay = std::fmaf(k, vy, s[1]);
                   az = std::fmaf(k, vz, s[2]);
               });
}

// @gow1 0039b9bc @gow2 00414fa4  a chain's last, new particles
void force_drag_chain_end_new(f32 t, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                              u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 k = b.w;
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [k](const be<f32>*, f32 vx, f32 vy, f32 vz, const be<f32>* s, f32& ax, f32& ay, f32& az) {
                   ax = std::fmaf(k, vx, s[0]);
                   ay = std::fmaf(k, vy, s[1]);
                   az = std::fmaf(k, vz, s[2]);
               });
}

// ---------------------------------------------------------------------------------------------------------
// The other rows. Each row's force is an acceleration per particle; its six handlers are: alone on earlier
// particles (one step) / on new ones (by age), a chain's first (scratch = the force) / middle (scratch +=
// the force), and a chain's last on earlier / new particles (the force plus the scratch's).

namespace {

using P = const be<f32>*;

// row 1 (kind 2, b.w = -16 * the strength): drag along the direction b, b * d with d = b . (b.w * velocity)
f32 axis_drag(const Vec4& b, f32 vx, f32 vy, f32 vz) {
    const f32 w = b.w;
    return std::fmaf(f32(b.z), w * vz, std::fmaf(f32(b.x), w * vx, f32(b.y) * (w * vy)));
}

// row 3 (kind 4): a pull toward the point a, falling off with the distance squared: b.w * (a - p) / |a - p|^2
f32 point_dist2(const Vec4& a, P p, f32& dx, f32& dy, f32& dz) {
    dx = f32(a.x) - f32(p[0]);
    dy = f32(a.y) - f32(p[1]);
    dz = f32(a.z) - f32(p[2]);
    const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    return d * d;
}

// row 4 (kind 5): a push of strength b.w away from the point a: b.w * normalize(p - a)
void point_dir(const Vec4& a, P p, f32& nx, f32& ny, f32& nz) {
    nx = f32(p[0]) - f32(a.x);
    ny = f32(p[1]) - f32(a.y);
    nz = f32(p[2]) - f32(a.z);
    const f32 d = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
    if (d != 0.0f) {
        const f32 inv = 1.0f / d;
        nz = nz * inv;
        nx = nx * inv;
        ny = ny * inv;
    }
}

// row 6 (kind 7): a swirl about the axis b through a: b x (p - a), times b.w
void swirl(const Vec4& a, const Vec4& b, P p, f32& cx, f32& cy, f32& cz) {
    const f32 dx = f32(p[0]) - f32(a.x), dy = f32(p[1]) - f32(a.y), dz = f32(p[2]) - f32(a.z);
    const f32 bx = b.x, by = b.y, bz = b.z;
    cy = std::fmaf(bz, dx, -(bx * dz));
    cx = std::fmaf(by, dz, -(bz * dy));
    cz = std::fmaf(bx, dy, -(by * dx));
}

// row 7 (kind 0 and above 7): a random jitter, rand() (30 bits) mapped to [-0.5, 0.5); b is not used
f32 rand_half() { return std::fmaf(f32(sdk::rand()), 0x1p-30f, -0.5f); }

}  // namespace

// ---- row 1

// @gow1 0039b760 @gow2 00414d48  earlier particles
void force_axis_old(f32 step, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                    s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [&b](P, f32 vx, f32 vy, f32 vz, P, f32& ax, f32& ay, f32& az) {
                   const f32 d = axis_drag(b, vx, vy, vz);
                   ax = f32(b.x) * d;
                   ay = f32(b.y) * d;
                   az = f32(b.z) * d;
               });
}

// @gow1 0039b2f8 @gow2 00414ae4  new particles
void force_axis_new(f32 t, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                    s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [&b](P, f32 vx, f32 vy, f32 vz, P, f32& ax, f32& ay, f32& az) {
                   const f32 d = axis_drag(b, vx, vy, vz);
                   ax = f32(b.x) * d;
                   ay = f32(b.y) * d;
                   az = f32(b.z) * d;
               });
}

// @gow1 00398420 @gow2 0041315c  a chain's first: (b * d, b.w * d)
void force_axis_chain_first(Vec4, Vec4 b, u8*, u8* vel_src, u8* scratch, s32, s32 vel_qw, s32 n) {
    for (s32 i = 0; i < n; ++i, scratch += 16, vel_src += vel_qw * 16) {
        P v = f4(vel_src);
        be<f32>* s = f4(scratch);
        const f32 d = axis_drag(b, v[0], v[1], v[2]);
        s[3] = f32(b.w) * d;
        s[0] = f32(b.x) * d;
        s[1] = f32(b.y) * d;
        s[2] = f32(b.z) * d;
    }
}

// @gow1 00398378 @gow2 004130b4  a middle one: the same added
void force_axis_chain_mid(Vec4, Vec4 b, u8*, u8* vel_src, u8* scratch, s32, s32 vel_qw, s32 n) {
    for (s32 i = 0; i < n; ++i, scratch += 16, vel_src += vel_qw * 16) {
        P v = f4(vel_src);
        be<f32>* s = f4(scratch);
        const f32 d = axis_drag(b, v[0], v[1], v[2]);
        s[3] = std::fmaf(f32(b.w), d, s[3]);
        s[0] = std::fmaf(f32(b.x), d, s[0]);
        s[1] = std::fmaf(f32(b.y), d, s[1]);
        s[2] = std::fmaf(f32(b.z), d, s[2]);
    }
}

// @gow1 0039b06c @gow2 00414858  a chain's last, earlier particles
void force_axis_chain_end_old(f32 step, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                              u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [&b](P, f32 vx, f32 vy, f32 vz, P s, f32& ax, f32& ay, f32& az) {
                   const f32 d = axis_drag(b, vx, vy, vz);
                   ax = std::fmaf(f32(b.x), d, s[0]);
                   ay = std::fmaf(f32(b.y), d, s[1]);
                   az = std::fmaf(f32(b.z), d, s[2]);
               });
}

// @gow1 0039adcc @gow2 004145b8  a chain's last, new particles
void force_axis_chain_end_new(f32 t, Vec4* out, Vec4, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                              u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [&b](P, f32 vx, f32 vy, f32 vz, P s, f32& ax, f32& ay, f32& az) {
                   const f32 d = axis_drag(b, vx, vy, vz);
                   ax = std::fmaf(f32(b.x), d, s[0]);
                   ay = std::fmaf(f32(b.y), d, s[1]);
                   az = std::fmaf(f32(b.z), d, s[2]);
               });
}

// ---- row 3 (the scratch's w gets b.w * (a.w - p.w) / |a - p|^2 too)

// @gow1 0039d89c @gow2 00418210  earlier particles
void force_point_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                     s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P, f32& ax, f32& ay, f32& az) {
                   f32 dx, dy, dz;
                   const f32 d2 = point_dist2(a, p, dx, dy, dz);
                   ax = (w * dx) / d2;
                   ay = (w * dy) / d2;
                   az = (w * dz) / d2;
               });
}

// @gow1 0039d608 @gow2 00418578  new particles
void force_point_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                     s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P, f32& ax, f32& ay, f32& az) {
                   f32 dx, dy, dz;
                   const f32 d2 = point_dist2(a, p, dx, dy, dz);
                   ax = (w * dx) / d2;
                   ay = (w * dy) / d2;
                   az = (w * dz) / d2;
               });
}

// @gow1 00398e80 @gow2 0041360c  a chain's first
void force_point_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n) {
    const f32 w = b.w;
    for (s32 i = 0; i < n; ++i, scratch += 16, pos_src += pos_qw * 16) {
        P p = f4(pos_src);
        be<f32>* s = f4(scratch);
        f32 dx, dy, dz;
        const f32 d2 = point_dist2(a, p, dx, dy, dz);
        const f32 dw = f32(a.w) - f32(p[3]);
        s[0] = (w * dx) / d2;
        s[1] = (w * dy) / d2;
        s[2] = (w * dz) / d2;
        s[3] = (w * dw) / d2;
    }
}

// @gow1 0039e108 @gow2 00418490  a middle one: the same added
void force_point_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n) {
    const f32 w = b.w;
    for (s32 i = 0; i < n; ++i, scratch += 16, pos_src += pos_qw * 16) {
        P p = f4(pos_src);
        be<f32>* s = f4(scratch);
        f32 dx, dy, dz;
        const f32 d2 = point_dist2(a, p, dx, dy, dz);
        const f32 dw = f32(a.w) - f32(p[3]);
        s[0] = (w * dx) / d2 + f32(s[0]);
        s[1] = (w * dy) / d2 + f32(s[1]);
        s[2] = (w * dz) / d2 + f32(s[2]);
        s[3] = (w * dw) / d2 + f32(s[3]);
    }
}

// @gow1 0039db24 @gow2 0041880c  a chain's last, earlier particles
void force_point_chain_end_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                               u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P s, f32& ax, f32& ay, f32& az) {
                   f32 dx, dy, dz;
                   const f32 d2 = point_dist2(a, p, dx, dy, dz);
                   ax = (w * dx) / d2 + f32(s[0]);
                   ay = (w * dy) / d2 + f32(s[1]);
                   az = (w * dz) / d2 + f32(s[2]);
               });
}

// @gow1 0039de10 @gow2 00417f18  a chain's last, new particles
void force_point_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                               u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P s, f32& ax, f32& ay, f32& az) {
                   f32 dx, dy, dz;
                   const f32 d2 = point_dist2(a, p, dx, dy, dz);
                   ax = (w * dx) / d2 + f32(s[0]);
                   ay = (w * dy) / d2 + f32(s[1]);
                   az = (w * dz) / d2 + f32(s[2]);
               });
}

// ---- row 4 (the scratch's w gets b.w * (p.w - a.w))

// @gow1 0039a200  earlier particles
void force_push_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                    s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P, f32& ax, f32& ay, f32& az) {
                   f32 nx, ny, nz;
                   point_dir(a, p, nx, ny, nz);
                   ax = nx * w;
                   ay = ny * w;
                   az = nz * w;
               });
}

// @gow1 00399f1c  new particles
void force_push_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                    s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P, f32& ax, f32& ay, f32& az) {
                   f32 nx, ny, nz;
                   point_dir(a, p, nx, ny, nz);
                   ax = nx * w;
                   ay = ny * w;
                   az = nz * w;
               });
}

// @gow1 0039873c  a chain's first
void force_push_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n) {
    const f32 w = b.w;
    for (s32 i = 0; i < n; ++i, scratch += 16, pos_src += pos_qw * 16) {
        P p = f4(pos_src);
        be<f32>* s = f4(scratch);
        const f32 dw = f32(p[3]) - f32(a.w);
        f32 nx, ny, nz;
        point_dir(a, p, nx, ny, nz);
        s[3] = w * dw;
        s[0] = nx * w;
        s[1] = ny * w;
        s[2] = nz * w;
    }
}

// @gow1 0039864c  a middle one: the same added
void force_push_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n) {
    const f32 w = b.w;
    for (s32 i = 0; i < n; ++i, scratch += 16, pos_src += pos_qw * 16) {
        P p = f4(pos_src);
        be<f32>* s = f4(scratch);
        const f32 dw = f32(p[3]) - f32(a.w);
        f32 nx, ny, nz;
        point_dir(a, p, nx, ny, nz);
        s[0] = std::fmaf(nx, w, s[0]);
        s[1] = std::fmaf(ny, w, s[1]);
        s[2] = std::fmaf(nz, w, s[2]);
        s[3] = std::fmaf(w, dw, s[3]);
    }
}

// @gow1 00399c04  a chain's last, earlier particles
void force_push_chain_end_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                              u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P s, f32& ax, f32& ay, f32& az) {
                   f32 nx, ny, nz;
                   point_dir(a, p, nx, ny, nz);
                   ax = std::fmaf(nx, w, s[0]);
                   ay = std::fmaf(ny, w, s[1]);
                   az = std::fmaf(nz, w, s[2]);
               });
}

// @gow1 003998dc  a chain's last, new particles
void force_push_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                              u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    const f32 w = b.w;
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [&a, w](P p, f32, f32, f32, P s, f32& ax, f32& ay, f32& az) {
                   f32 nx, ny, nz;
                   point_dir(a, p, nx, ny, nz);
                   ax = std::fmaf(nx, w, s[0]);
                   ay = std::fmaf(ny, w, s[1]);
                   az = std::fmaf(nz, w, s[2]);
               });
}

// ---- row 6 (the scratch's w gets b.w * 0)

// @gow1 0039cc84 @gow2 004169f0  earlier particles
void force_swirl_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                     s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [&a, &b](P p, f32, f32, f32, P, f32& ax, f32& ay, f32& az) {
                   f32 cx, cy, cz;
                   swirl(a, b, p, cx, cy, cz);
                   ax = f32(b.w) * cx;
                   ay = f32(b.w) * cy;
                   az = f32(b.w) * cz;
               });
}

// @gow1 0039c9dc @gow2 00416748  new particles
void force_swirl_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                     s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [&a, &b](P p, f32, f32, f32, P, f32& ax, f32& ay, f32& az) {
                   f32 cx, cy, cz;
                   swirl(a, b, p, cx, cy, cz);
                   ax = f32(b.w) * cx;
                   ay = f32(b.w) * cy;
                   az = f32(b.w) * cz;
               });
}

// @gow1 0039859c @gow2 004132d8  a chain's first
void force_swirl_chain_first(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n) {
    const f32 w0 = f32(b.w) * 0.0f;
    for (s32 i = 0; i < n; ++i, scratch += 16, pos_src += pos_qw * 16) {
        be<f32>* s = f4(scratch);
        f32 cx, cy, cz;
        swirl(a, b, f4(pos_src), cx, cy, cz);
        s[3] = w0;
        s[1] = f32(b.w) * cy;
        s[2] = f32(b.w) * cz;
        s[0] = f32(b.w) * cx;
    }
}

// @gow1 003984b8 @gow2 004131f4  a middle one: the same added
void force_swirl_chain_mid(Vec4 a, Vec4 b, u8* pos_src, u8*, u8* scratch, s32 pos_qw, s32, s32 n) {
    const f32 w0 = f32(b.w) * 0.0f;
    for (s32 i = 0; i < n; ++i, scratch += 16, pos_src += pos_qw * 16) {
        be<f32>* s = f4(scratch);
        s[3] = f32(s[3]) + w0;
        f32 cx, cy, cz;
        swirl(a, b, f4(pos_src), cx, cy, cz);
        s[1] = std::fmaf(f32(b.w), cy, s[1]);
        s[2] = std::fmaf(f32(b.w), cz, s[2]);
        s[0] = std::fmaf(f32(b.w), cx, s[0]);
    }
}

// @gow1 0039c6f0 @gow2 00416464  a chain's last, earlier particles
void force_swirl_chain_end_old(f32 step, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                               u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [&a, &b](P p, f32, f32, f32, P s, f32& ax, f32& ay, f32& az) {
                   f32 cx, cy, cz;
                   swirl(a, b, p, cx, cy, cz);
                   ax = std::fmaf(f32(b.w), cx, s[0]);
                   ay = std::fmaf(f32(b.w), cy, s[1]);
                   az = std::fmaf(f32(b.w), cz, s[2]);
               });
}

// @gow1 0039c3fc @gow2 00416170  a chain's last, new particles
void force_swirl_chain_end_new(f32 t, Vec4* out, Vec4 a, Vec4 b, u8* pos_src, u8* vel_src, u8* pos_dst,
                               u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [&a, &b](P p, f32, f32, f32, P s, f32& ax, f32& ay, f32& az) {
                   f32 cx, cy, cz;
                   swirl(a, b, p, cx, cy, cz);
                   ax = std::fmaf(f32(b.w), cx, s[0]);
                   ay = std::fmaf(f32(b.w), cy, s[1]);
                   az = std::fmaf(f32(b.w), cz, s[2]);
               });
}

// ---- row 7: x in [-72, 72), y and z in [-36, 36) (three rand() calls per particle, x first)

// @gow1 0039c058 @gow2 00415dcc  earlier particles
void force_jitter_old(f32 step, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                      s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [](P, f32, f32, f32, P, f32& ax, f32& ay, f32& az) {
                   const f32 ux = rand_half(), uy = rand_half(), uz = rand_half();
                   ax = ux * 144.0f;
                   ay = uy * 72.0f;
                   az = uz * 72.0f;
               });
}

// @gow1 00399310 @gow2 00415a18  new particles
void force_jitter_new(f32 t, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst, u8* vel_dst,
                      s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, nullptr, pos_qw, vel_qw, n,
               [](P, f32, f32, f32, P, f32& ax, f32& ay, f32& az) {
                   const f32 ux = rand_half(), uy = rand_half(), uz = rand_half();
                   ax = ux * 144.0f;
                   ay = uy * 72.0f;
                   az = uz * 72.0f;
               });
}

// @gow1 00398968 @gow2 004134d4  a chain's first (w 0)
void force_jitter_chain_first(Vec4, Vec4, u8*, u8*, u8* scratch, s32, s32, s32 n) {
    for (s32 i = 0; i < n; ++i, scratch += 16) {
        be<f32>* s = f4(scratch);
        const f32 ux = rand_half(), uy = rand_half(), uz = rand_half();
        s[3] = 0.0f;
        s[0] = ux * 144.0f;
        s[1] = uy * 72.0f;
        s[2] = uz * 72.0f;
    }
}

// @gow1 0039881c @gow2 00413388  a middle one: the same added
void force_jitter_chain_mid(Vec4, Vec4, u8*, u8*, u8* scratch, s32, s32, s32 n) {
    for (s32 i = 0; i < n; ++i, scratch += 16) {
        be<f32>* s = f4(scratch);
        const f32 ux = rand_half(), uy = rand_half(), uz = rand_half();
        s[0] = std::fmaf(ux, 144.0f, s[0]);
        s[3] = f32(s[3]) + 0.0f;
        s[1] = std::fmaf(uy, 72.0f, s[1]);
        s[2] = std::fmaf(uz, 72.0f, s[2]);
    }
}

// @gow1 00398f38 @gow2 00415640  a chain's last, earlier particles
void force_jitter_chain_end_old(f32 step, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst,
                                u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(false, step, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [](P, f32, f32, f32, P s, f32& ax, f32& ay, f32& az) {
                   const f32 ux = rand_half(), uy = rand_half(), uz = rand_half();
                   ax = std::fmaf(ux, 144.0f, s[0]);
                   ay = std::fmaf(uy, 72.0f, s[1]);
                   az = std::fmaf(uz, 72.0f, s[2]);
               });
}

// @gow1 00398aa0 @gow2 004136c4  a chain's last, new particles
void force_jitter_chain_end_new(f32 t, Vec4* out, Vec4, Vec4, u8* pos_src, u8* vel_src, u8* pos_dst,
                                u8* vel_dst, u8* scratch, s32 pos_qw, s32 vel_qw, s32 n) {
    force_move(true, t, out, pos_src, vel_src, pos_dst, vel_dst, scratch, pos_qw, vel_qw, n,
               [](P, f32, f32, f32, P s, f32& ax, f32& ay, f32& az) {
                   const f32 ux = rand_half(), uy = rand_half(), uz = rand_half();
                   ax = std::fmaf(ux, 144.0f, s[0]);
                   ay = std::fmaf(uy, 72.0f, s[1]);
                   az = std::fmaf(uz, 72.0f, s[2]);
               });
}

}  // namespace gowc::engine
