// SuperMedo God of War Collection PC - decompiled GOW1: the actor's smoothed placement (0x62734). Every
// creature move (rope/bar_soldier.cpp, rope/creature_climb.cpp, rope/creature_wall.cpp) ends here: the new
// position and rotation are eased into the transform the instance is drawn with.
//
// Actor fields it uses (game/actor.h):
//   +0x048 xf       the target transform (row 3 = the target position)
//   +0x088 xf_prev  the smoothed transform the instance shows
//   +0x0c8 pos_prev the smoothed position at the last call
//   +0x0f8 / +0x108 the last move (p - old p) and the last p
//   +0x128 point    a point in the actor's frame (its centre) that p is measured to
//   +0x13c x: rotation weight (1: rotation snaps), y: its growth per blend
//          z: position weight (1: position snaps), w: its growth per blend
//   +0x14c bit 0: the height is not smoothed
//   +0x154 the instance scale
//   +0x158 the actor's speed (times slot 25 eased into 0.75..1)
//   +0x160 state: 0x40000000 position snaps this call, 0x20000000 rotation is never snapped early;
//          both bits are cleared at the end
#include <cmath>

#include "gow1/engine/pc_frames.h"
#include "gow1/core/quat.h"
#include "gow1/engine/object.h"
#include "gow1/game/actor.h"
#include "gow1/foe/actor_util.h"

extern "C" {
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step
}

namespace gowc::foe {

using engine::Actor;
using engine::Mat4;
using engine::Vec4;

namespace {

Vec4& row(Mat4& m, u32 r) { return *reinterpret_cast<Vec4*>(&m.m[r * 4]); }

}  // namespace

// @gow1 00062734  the actor placed at p (its centre point) with rotation X (rows 0..2), eased from where it was
// shown by the frame's blend (the scaled step at the actor's speed, per 1/60 s, in 0..1). Then the shown
// transform, lowered by `lift` along its up row, becomes the instance's local matrix (scaled by +0x154).
void actor_place_smooth(f32 lift, Actor* a, Vec4 p, Mat4 X) {
    const f32 speed = std::fmaf(engine::vcall<f32>(a, 25), 0.25f, 0.75f) * f32(a->_158);
    f32 blend = f32(g_0052b750) * speed / (1.0f / 60.0f);
    if (blend <= 0.0f) {
        blend = 0.0f;
    } else if (!(blend < 1.0f)) {
        blend = 1.0f;
    }
    const f32 px = p.x, py = p.y, pz = p.z, pw = p.w;
    a->_0f8.x = px - f32(a->_108.x);
    a->_0f8.y = py - f32(a->_108.y);
    a->_0f8.z = pz - f32(a->_108.z);
    a->_0f8.w = pw - f32(a->_108.w);
    a->_108.x = px;
    a->_108.w = pw;
    a->_108.y = py;
    a->_108.z = pz;

    // d = p less the centre point carried by the current transform
    const Vec4& r0 = row(a->xf, 0);
    const Vec4& r1 = row(a->xf, 1);
    const Vec4& r2 = row(a->xf, 2);
    const Vec4& r3 = row(a->xf, 3);
    const f32 cx = a->point.x, cy = a->point.y, cz = a->point.z, cw = a->point.w;
    const f32 tx = std::fmaf(cw, r3.x, std::fmaf(cz, r2.x, std::fmaf(cx, r0.x, cy * f32(r1.x))));
    const f32 ty = std::fmaf(cw, r3.y, std::fmaf(cz, r2.y, std::fmaf(cx, r0.y, cy * f32(r1.y))));
    const f32 tz = std::fmaf(cw, r3.z, std::fmaf(cz, r2.z, std::fmaf(cx, r0.z, cy * f32(r1.z))));
    const f32 tw = std::fmaf(cw, r3.w, std::fmaf(cz, r2.w, std::fmaf(cx, r0.w, cy * f32(r1.w))));
    const f32 dx = px - tx, dy = py - ty, dz = pz - tz, dw = pw - tw;

    Vec4& w = a->_13c;
    Mat4& shown = a->xf_prev;

    // rotation
    if (f32(w.x) == 1.0f) {
        for (u32 i = 0; i < 12; ++i) shown.m[i] = f32(X.m[i]);
    } else {
        be<f32> qx[4], qs[4], q[4];
        math::mat3_to_quat(qx, X.m);
        math::mat3_to_quat(qs, shown.m);
        math::quat_slerp(engine::pc_share(w.x, blend), 0.0f, q, qs, qx);   // (PC: blend * w.x at 60 FPS)
        f32 x = q[0], y = q[1], z = q[2], qw = q[3];
        const f32 len = std::sqrt(std::fmaf(qw, qw, std::fmaf(z, z, std::fmaf(x, x, y * y))));
        if (len != 0.0f) {
            y = y / len;
            z = z / len;
            qw = qw / len;
            x = x / len;
        }
        const f32 z2 = z + z, y2 = y + y, x2 = x + x;
        const f32 zz = z * z2, yy = y * y2, xx = x * x2;
        const f32 wz = qw * z2, xy = x * y2, wx = qw * x2, wy = qw * y2, xz = x * z2, yz = y * z2;
        shown.m[3] = 0.0f;
        shown.m[4] = xy - wz;
        shown.m[1] = wz + xy;
        shown.m[2] = xz - wy;
        shown.m[0] = 1.0f - (zz + yy);
        shown.m[5] = 1.0f - (zz + xx);
        shown.m[6] = yz + wx;
        shown.m[7] = 0.0f;
        shown.m[8] = xz + wy;
        shown.m[11] = 0.0f;
        shown.m[9] = yz - wx;
        shown.m[10] = 1.0f - (yy + xx);

        const f32 k = engine::pc_grow(w.y, blend) * f32(w.x);   // (PC: 1 + blend * (w.y - 1) at 60 FPS)
        w.x = k;
        bool snap = k >= 1.0f;
        // close enough to the target on every row (dots above 0.999): snap too, unless state bit 0x20000000
        if (!snap && !(u32(a->state) & 0x20000000)) {
            auto dot = [&](u32 r) {
                return std::fmaf(f32(X.m[r * 4 + 2]), shown.m[r * 4 + 2],
                                 std::fmaf(f32(X.m[r * 4]), shown.m[r * 4], f32(X.m[r * 4 + 1]) * f32(shown.m[r * 4 + 1])));
            };
            snap = !(dot(1) <= 0.999f) && !(dot(2) <= 0.999f) && !(dot(0) <= 0.999f);
        }
        if (snap) {
            w.x = 1.0f;
            w.y = 1.0f;
        }
    }

    // position
    Vec4& xr3 = row(a->xf, 3);
    Vec4& sr3 = row(shown, 3);
    if (f32(w.z) == 1.0f) {
        xr3.x = dx;
        xr3.w = dw;
        xr3.y = dy;
        xr3.z = dz;
        sr3 = xr3;
    } else {
        sr3 = a->pos_prev;
        if (u32(a->state) & 0x40000000) {
            xr3.x = dx;
            xr3.w = dw;
            xr3.z = dz;
            xr3.y = dy;
        } else {
            // the shown position keeps its distance to the target as the target moves
            const f32 ny = (dy - f32(xr3.y)) + f32(sr3.y);
            const f32 nz = (dz - f32(xr3.z)) + f32(sr3.z);
            const f32 nw = (dw - f32(xr3.w)) + f32(sr3.w);
            const f32 nx = (dx - f32(xr3.x)) + f32(sr3.x);
            sr3.y = ny;
            sr3.z = nz;
            sr3.w = nw;
            sr3.x = nx;
            xr3.x = dx;
            xr3.w = dw;
            xr3.z = dz;
            xr3.y = dy;
        }
        const f32 sx = sr3.x, sz = sr3.z, sw = sr3.w;
        const f32 sy = (u32(*reinterpret_cast<const be<u32>*>(a->_14c)) & 1) ? dy : f32(sr3.y);
        const f32 k = engine::pc_share(w.z, blend);   // (PC: blend * w.z at 60 FPS)
        sr3.y = std::fmaf(f32(xr3.y) - sy, k, sy);
        sr3.z = std::fmaf(f32(xr3.z) - sz, k, sz);
        sr3.w = std::fmaf(f32(xr3.w) - sw, k, sw);
        sr3.x = std::fmaf(f32(xr3.x) - sx, k, sx);
        const f32 kz = engine::pc_grow(w.w, blend) * f32(w.z);   // (PC: 1 + blend * (w.w - 1) at 60 FPS)
        w.z = kz;
        bool snap = kz >= 1.0f;
        // within 0.8 of the target: snap (not while state bit 0x40000000)
        if (!snap && !(u32(a->state) & 0x40000000)) {
            const f32 ey = f32(sr3.y) - f32(xr3.y);
            const f32 ex = f32(sr3.x) - f32(xr3.x);
            const f32 ez = f32(sr3.z) - f32(xr3.z);
            snap = !(std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))) >= 0.8f);
        }
        if (snap) {
            w.w = 1.0f;
            w.z = 1.0f;
        }
    }

    // the shown transform to the instance, lowered by `lift` along its up row
    a->state = u32(a->state) & ~0x60000000u;
    a->pos_prev = sr3;
    const Vec4& up = row(shown, 1);
    const f32 ux = f32(sr3.x) + 0.0f, uy = lift + f32(sr3.y), uz = f32(sr3.z) + 0.0f, uw = f32(sr3.w) + 0.0f;
    sr3.y = uy - lift * f32(up.y);
    sr3.z = uz - lift * f32(up.z);
    sr3.w = uw - lift * f32(up.w);
    sr3.x = ux - lift * f32(up.x);

    engine::Instance* in = a->instance.get();
    const f32 s = a->_154;
    for (u32 i = 0; i < 12; ++i) in->local.m[i] = s * f32(shown.m[i]);
    in->local.m[12] = f32(sr3.x);
    in->local.m[13] = f32(sr3.y);
    in->local.m[14] = f32(sr3.z);
    in->local.m[15] = 1.0f;
    engine::node_touch(in);
}

}  // namespace gowc::foe
