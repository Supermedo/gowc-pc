// SuperMedo God of War Collection PC - decompiled GOW2: the creature's free (swim / wall) steer, GOW1's walker
// steps (src/gow1/foe/group_link.cpp) reworked: the turn rates and speeds come from the creature's template
// (+0x3ac: +0x16c turn rate, +0x160 speed, +0x164 / +0x168 rise / fall) and the walker frame (rows at +4) is the
// creature's +0x3b4. Checked against the asm.
#include "gowc/types.h"
#include <cmath>
#include "gow1/core/quat.h"
#include "gow1/engine/object.h"

extern "C" {
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
}

namespace gowc::engine {
f32 ease_speed(f32 target, f32 cur, f32 up, f32 down, f32 min_speed);   // 0x67b44 (src/engine/game/actor_fields.cpp)
}
namespace gowc::math {
void quat_slerp2(f32 t, f32 spins, be<f32>* out, const be<f32>* a, be<f32>* b);   // 0x2b77e0 (core/quat.cpp)
}

namespace gowc::game {
engine::Vec4* turn_flat2(f32 t, engine::Vec4* out, engine::Vec4 from, engine::Vec4 to, f32* turned);   // 0x67bf4

namespace {
be<f32>& fr(void* p, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(p) + off); }
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
engine::Vec4 vec(u8* p, u32 off) { return engine::Vec4{fr(p, off), fr(p, off + 4), fr(p, off + 8), fr(p, off + 12)}; }
void set(u8* p, u32 off, f32 x, f32 y, f32 z, f32 w) {
    fr(p, off) = x, fr(p, off + 4) = y, fr(p, off + 8) = z, fr(p, off + 12) = w;
}
}  // namespace

// @gow2 000e1f28  (GOW1 walker_turn_flat 0xd7fb8) creature c turned flat (turn_flat2) from its forward row +0x70
// toward -dir (w 0) by the template's +0x16c x t; row 0 = (0, 1, 0) x the normalized forward (normalized, w 0),
// row 1 (0, 1, 0, 0), row 2 the normalized forward (w the turn's), row 3 kept. (The walker r3 is not used.)
void swim_turn_flat_b177(u8* /*walker*/, u8* c, f32 t, engine::Vec4 dir) {
    const engine::Vec4 pos = vec(c, 0x80);
    engine::Vec4 f;
    turn_flat2(t * fr(ptr<u8>(word(c, 0x3ac)), 0x16c), &f, vec(c, 0x70),
               engine::Vec4{-f32(dir.x), -f32(dir.y), -f32(dir.z), 0.0f}, nullptr);
    f32 fx = f.x, fy = f.y, fz = f.z;
    const f32 fw = f.w;
    const f32 len = std::sqrt(std::fmaf(fz, fz, std::fmaf(fx, fx, fy * fy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        fz *= inv;
        fx *= inv;
        fy *= inv;
    }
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
    set(c, 0x50, rx, ry, rz, 0.0f);
    set(c, 0x60, 0.0f, 1.0f, 0.0f, 0.0f);
    set(c, 0x70, fx, fy, fz, fw);
    set(c, 0x80, pos.x, pos.y, pos.z, pos.w);
}

// @gow2 000e210c  (GOW1 walker_turn_free 0xd8518) the walker's frame (rows at +4) slerped toward the frame that
// faces -dir (up near (0, 1, 0); (1, 0, 0) x forward when that cross is shorter than 0.5^2) by c's template
// +0x16c x t, then rebuilt from the normalized quaternion (rows' w 0)
void swim_turn_free_b177(u8* walker, u8* c, f32 t, engine::Vec4 dir) {
    const f32 rate = fr(ptr<u8>(word(c, 0x3ac)), 0x16c);
    f32 nx = -f32(dir.x), ny = -f32(dir.y), nz = -f32(dir.z);
    const f32 nl = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
    if (nl != 0.0f) {
        const f32 inv = 1.0f / nl;
        nz *= inv;
        nx *= inv;
        ny *= inv;
    }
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
    for (u32 i = 0; i < 12; ++i) cur_rows[i] = fr(walker, 4 + i * 4);
    math::mat3_to_quat(cur, cur_rows);
    math::quat_slerp2(rate * t, 0.0f, q, cur, want);
    f32 x = q[0], y = q[1], z = q[2], w = q[3];
    const f32 ql = std::sqrt(std::fmaf(w, w, std::fmaf(z, z, std::fmaf(x, x, y * y))));
    if (ql != 0.0f) {
        y /= ql;
        z /= ql;
        w /= ql;
        x /= ql;
    }
    const f32 z2 = z + z, y2 = y + y, x2 = x + x;
    const f32 zz = z2 * z, yy = y2 * y, xx = x2 * x, wz = z2 * w, xy = y2 * x, xz = z2 * x, wx = x2 * w,
              yz = z2 * y, wy = y2 * w;
    set(walker, 0x04, 1.0f - (zz + yy), wz + xy, xz - wy, 0.0f);
    set(walker, 0x14, xy - wz, 1.0f - (zz + xx), yz + wx, 0.0f);
    set(walker, 0x24, xz + wy, yz - wx, 1.0f - (yy + xx), 0.0f);
}

// @gow2 000e251c  (GOW1 walker_step_wall 0xd8934) creature c's free steer: turned flat toward -aim, the walker
// frame toward -dir (both by the frame's rate x 60), the speed eased toward |dir.w| (at most 1) x template +0x160 x
// 16 from mv.z (up / down +0x164 / +0x168 x 16 per frame); the velocity +0xe0 = -(walker forward) normalized x the
// speed (w: -forward.w x speed). Returns mv with .z = the speed.
engine::Vec4* swim_steer_b177(engine::Vec4* out, u8* walker, u8* c, engine::Vec4 dir, engine::Vec4 aim,
                              engine::Vec4 mv) {
    const f32 rate = f32(g_0056bafc[0]) * f32(g_0056baf0);
    const f32 t = rate * 60.0f;
    swim_turn_flat_b177(walker, c, t, aim);
    swim_turn_free_b177(walker, c, t, dir);
    u8* tp = ptr<u8>(word(c, 0x3ac));
    f32 dw = dir.w;
    if (dw > 1.0f) dw = 1.0f;
    const f32 speed = engine::ease_speed((std::fabs(dw) * f32(fr(tp, 0x160))) * 16.0f, mv.z,
                                         rate * (f32(fr(tp, 0x164)) * 16.0f), rate * (f32(fr(tp, 0x168)) * 16.0f),
                                         0.0f);
    f32 vx = -f32(fr(walker, 0x24)), vy = -f32(fr(walker, 0x28)), vz = -f32(fr(walker, 0x2c));
    const f32 vw = speed * -f32(fr(walker, 0x30));
    const f32 vl = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
    if (vl != 0.0f) {
        const f32 inv = 1.0f / vl;
        vz *= inv;
        vx *= inv;
        vy *= inv;
    }
    set(c, 0xe0, speed * vx, speed * vy, speed * vz, vw);
    *out = engine::Vec4{mv.x, mv.y, speed, mv.w};
    return out;
}

}  // namespace gowc::game
