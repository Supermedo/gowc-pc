// SuperMedo God of War Collection PC - decompiled GOW1: the creature walker's steering (the 0xd7aec
// unit after A's game/creature_group_link.cpp). The walker (0x68 bytes, the creature's +0x30c) keeps:
//   +0x04 a matrix (rows +0x04 right, +0x14 up, +0x24 forward, +0x34 position)
//   +0x44 the turn rate of a ground walker (fraction of the angle per 1/60 s)
//   +0x48 the turn rate of a wall walker (slerp fraction per 1/60 s)
//   +0x4c / +0x50 how fast the speed rises / falls (per 1/60 s, x16)
//   +0x54 a wall walker's speed scale
// The creature's matrix is at +0x48 (rows +0x48 right, +0x58 up, +0x68 forward, +0x78 position) and its
// velocity at +0xd8. The creature faces away from its walking direction (the rows are built from -dir).
#include "gow1/foe/group_link.h"
#include "gow1/core/quat.h"
#include "gow1/engine/object.h"
#include "gow1/game/actor.h"

#include <cmath>

extern "C" {
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step (seconds)
}

namespace gowc::foe {

using engine::Vec4;

namespace {

template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

Vec4& row(void* base, u32 off) { return at<Vec4>(base, off); }

constexpr f32 kStep60 = 1.0f / 60.0f;   // 0x3c888889 (0x4fdc98)

}  // namespace

// @gow1 000d7fb8  the creature turned (flat, about the up axis) from its forward row towards -dir, by the
// walker's turn rate scaled by dt; the right / up rows rebuilt around it (up = 0,1,0)
void walker_turn_flat(f32 dt, u8* walker, u8* c, Vec4 dir) {
    const f32 t = (dt / kStep60) * f32(at<be<f32>>(walker, 0x44));
    const Vec4 pos = row(c, 0x78);
    Vec4 f;
    engine::turn_flat(t, &f, row(c, 0x68), Vec4{-f32(dir.x), -f32(dir.y), -f32(dir.z), 0.0f}, nullptr);
    f32 fx = f.x, fy = f.y, fz = f.z;
    const f32 fw = f.w;
    const f32 len = std::sqrt(std::fmaf(fz, fz, std::fmaf(fx, fx, fy * fy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        fz *= inv;
        fx *= inv;
        fy *= inv;
    }
    // right = (0,1,0) x forward, written out with the original's zero products
    f32 rx = fz - fy * 0.0f;
    f32 ry = std::fmaf(fx, 0.0f, -(fz * 0.0f));
    f32 rz = fy * 0.0f - fx;
    const f32 rl = std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, ry * ry)));
    if (rl != 0.0f) {
        const f32 inv = 1.0f / rl;
        rz *= inv;
        rx *= inv;
        ry *= inv;
    }
    row(c, 0x48) = Vec4{rx, ry, rz, 0.0f};
    row(c, 0x58) = Vec4{0.0f, 1.0f, 0.0f, 0.0f};
    row(c, 0x68) = Vec4{fx, fy, fz, fw};
    row(c, 0x78) = pos;
}

// @gow1 000d81a0  a ground walker's step: turned towards -a, the speed eased towards |a.w| (at most 1) x 240
// from lean.z; the velocity is -forward x speed, plus a fall (controls +0x30 bit 2 / bit 1: down / up at
// 160 x 60 dt). Returns lean with .z = the new speed.
Vec4* walker_step(Vec4* out, u8* walker, u8* c, Vec4 a, Vec4 lean) {
    const f32 dt = g_0052b750;
    walker_turn_flat(dt, walker, c, a);
    f32 aw = a.w;
    if (aw > 1.0f) aw = 1.0f;
    const f32 speed = engine::ease_speed(std::fabs(aw) * 15.0f * 16.0f, lean.z,
                                       dt * (f32(at<be<f32>>(walker, 0x4c)) * 16.0f),
                                       dt * (f32(at<be<f32>>(walker, 0x50)) * 16.0f), 0.0f);
    const u32 cmd = at<be<u32>>(engine::vcall<u8*>(c, 10), 0x30);
    f32 bx = 0.0f, by = 0.0f, bz = 0.0f, bw = 0.0f;
    if (cmd & 4) {
        const f32 d60 = dt * 60.0f;
        const f32 z = d60 * 0.0f * 10.0f * 16.0f;
        by = d60 * 10.0f * 16.0f;
        bx = bz = bw = z;
    } else if (cmd & 2) {
        const f32 d60 = dt * 60.0f;
        const f32 z = d60 * -0.0f * 10.0f * 16.0f;
        by = -d60 * 10.0f * 16.0f;
        bx = bz = bw = z;
    }
    const Vec4 fwd = row(c, 0x68);
    row(c, 0xd8) = Vec4{std::fmaf(speed, -f32(fwd.x), bx), std::fmaf(speed, -f32(fwd.y), by),
                        std::fmaf(speed, -f32(fwd.z), bz), std::fmaf(speed, -f32(fwd.w), bw)};
    *out = Vec4{lean.x, lean.y, speed, lean.w};
    return out;
}

// @gow1 000d8518  the walker's own matrix rows 0..2 turned (slerp) towards a frame facing -dir (up kept
// near (0,1,0); (1,0,0) when -dir is nearly vertical), by the walker's wall turn rate scaled by dt
void walker_turn_free(f32 dt, u8* walker, u8*, Vec4 dir) {
    const f32 rate = at<be<f32>>(walker, 0x48);
    f32 nx = -f32(dir.x), ny = -f32(dir.y), nz = -f32(dir.z);
    const f32 nl = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
    if (nl != 0.0f) {
        const f32 inv = 1.0f / nl;
        nz *= inv;
        nx *= inv;
        ny *= inv;
    }
    // right = (0,1,0) x n
    const f32 x0 = nx * 0.0f, z0 = nz * 0.0f, y0 = ny * 0.0f;
    f32 ax = nz - y0, ay = x0 - z0, az = y0 - nx;
    f32 len2 = std::fmaf(az, az, std::fmaf(ax, ax, ay * ay));
    if (std::sqrt(len2) != 0.0f) {
        const f32 inv = 1.0f / std::sqrt(len2);
        ax *= inv;
        ay *= inv;
        az *= inv;
        len2 = std::fmaf(az, az, std::fmaf(ay, ay, ax * ax));
    }
    f32 r0x = ax, r0y = ay, r0z = az;
    if (len2 < 0.5f) {
        // right = (1,0,0) x n
        f32 bx = z0 - y0, by = x0 - nz, bz = ny - x0;
        const f32 bl = std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, by * by)));
        if (bl != 0.0f) {
            const f32 inv = 1.0f / bl;
            bz *= inv;
            bx *= inv;
            by *= inv;
        }
        r0x = bx;
        r0y = by;
        r0z = bz;
    }
    // up = n x right
    f32 ux = std::fmaf(ny, r0z, -(nz * r0y));
    f32 uy = std::fmaf(nz, r0x, -(nx * r0z));
    f32 uz = std::fmaf(nx, r0y, -(ny * r0x));
    const f32 ul = std::sqrt(std::fmaf(uz, uz, std::fmaf(ux, ux, uy * uy)));
    if (ul != 0.0f) {
        const f32 inv = 1.0f / ul;
        uz *= inv;
        ux *= inv;
        uy *= inv;
    }
    be<f32> want_rows[12] = {r0x, r0y, r0z, 0.0f, ux, uy, uz, 0.0f, nx, ny, nz, -0.0f};
    be<f32> want[4], cur[4], q[4];
    math::mat3_to_quat(want, want_rows);
    be<f32> cur_rows[12];
    for (u32 i = 0; i < 12; ++i) cur_rows[i] = at<be<f32>>(walker, 4 + i * 4);
    math::mat3_to_quat(cur, cur_rows);
    math::quat_slerp(rate * (dt / kStep60), 0.0f, q, cur, want);

    f32 x = q[0], y = q[1], z = q[2], w = q[3];
    const f32 ql = std::sqrt(std::fmaf(w, w, std::fmaf(z, z, std::fmaf(x, x, y * y))));
    if (ql != 0.0f) {
        y /= ql;
        z /= ql;
        w /= ql;
        x /= ql;
    }
    const f32 z2 = z + z, y2 = y + y, x2 = x + x;
    const f32 zz = z * z2, yy = y * y2, xx = x * x2, wz = w * z2, xy = x * y2, wx = w * x2, xz = x * z2,
              wy = w * y2, yz = y * z2;
    row(walker, 0x04) = Vec4{1.0f - (zz + yy), wz + xy, xz - wy, 0.0f};
    row(walker, 0x14) = Vec4{xy - wz, 1.0f - (zz + xx), yz + wx, 0.0f};
    row(walker, 0x24) = Vec4{xz + wy, yz - wx, 1.0f - (yy + xx), 0.0f};
}

// @gow1 000d8934  a wall walker's step: the creature turned flat towards -face, the walker's frame turned
// towards -dir, the speed eased towards |dir.w| (at most 1) x the walker's +0x54 x 16 from lean.z; the
// velocity is -(walker forward) normalized x speed (w: unnormalized). Returns lean with .z = the speed.
Vec4* walker_step_wall(Vec4* out, u8* walker, u8* c, Vec4 dir, Vec4 face, Vec4 lean) {
    const f32 dt = g_0052b750;
    walker_turn_flat(dt, walker, c, face);
    walker_turn_free(dt, walker, c, dir);
    f32 dw = dir.w;
    if (dw > 1.0f) dw = 1.0f;
    const f32 speed = engine::ease_speed(std::fabs(dw) * f32(at<be<f32>>(walker, 0x54)) * 16.0f, lean.z,
                                       dt * (f32(at<be<f32>>(walker, 0x4c)) * 16.0f),
                                       dt * (f32(at<be<f32>>(walker, 0x50)) * 16.0f), 0.0f);
    f32 vx = -f32(at<be<f32>>(walker, 0x24)), vy = -f32(at<be<f32>>(walker, 0x28));
    f32 vz = -f32(at<be<f32>>(walker, 0x2c));
    const f32 vw = speed * -f32(at<be<f32>>(walker, 0x30));
    const f32 vl = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
    if (vl != 0.0f) {
        const f32 inv = 1.0f / vl;
        vz *= inv;
        vx *= inv;
        vy *= inv;
    }
    row(c, 0xd8) = Vec4{speed * vx, speed * vy, speed * vz, vw};
    *out = Vec4{lean.x, lean.y, speed, lean.w};
    return out;
}

}  // namespace gowc::foe
