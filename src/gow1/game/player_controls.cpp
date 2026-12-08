// SuperMedo God of War Collection PC - decompiled GOW1: the hero's controls (the 0x108-byte channel set on
// the pad at PlayerCtl+8, vtable 0x4d1fd8 in rope/rope.cpp): each frame the pad's channels are read, the hero
// camera's matrix is copied and the left stick is turned into a world direction in the camera's frame (the
// frame tweened over a second after a camera cut), the right stick likewise, and the left stick once more
// in the frame of the hero's own up.
#include <cmath>

#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include "gow1/engine/channel_set.h"
#include "gow1/engine/object.h"
#include "gow1/game/player.h"
#include "gow1/platform/pad_state.h"
#include "gow1/render/view.h"

extern "C" {
extern gowc::be<gowc::u32> g_hero_cam;   // the hero camera (hero_camera.cpp): +8 its node
extern gowc::u8 g_00505120[0xc];          // the control tween: +0 threshold, +4 safety, +8 speed (player_vars.cpp)
extern gowc::u8 g_player_placed;          // player.cpp: 1 when the player was put somewhere this frame
}

namespace gowc::game {

using engine::Mat4;
using engine::Vec4;

namespace {

f32 tween(u32 off) { return f32(*reinterpret_cast<be<f32>*>(g_00505120 + off)); }

void identity(Mat4& m) {
    for (int i = 0; i < 16; ++i) m.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}

// rows 0..2 of the rotation of quaternion (x, y, z, w) (the game's inlined form)
void quat_rows(f32 x, f32 y, f32 z, f32 w, be<f32>* m) {
    const f32 x2 = x + x, y2 = y + y, z2 = z + z;
    const f32 xx = x * x2, yy = y * y2, zz = z * z2;
    const f32 wx = w * x2, wy = w * y2, wz = w * z2;
    const f32 xy = x * y2, xz = x * z2, yz = y * z2;
    m[0] = 1.0f - (zz + yy), m[1] = wz + xy, m[2] = xz - wy;
    m[4] = xy - wz, m[5] = 1.0f - (zz + xx), m[6] = yz + wx;
    m[8] = xz + wy, m[9] = yz - wx, m[10] = 1.0f - (yy + xx);
}

// the direction (dx, 0, dz) through the rows of m: row1 * 0, then dx * row0, dz * row2, row3 * 0 (in that
// fused order)
Vec4 through(const Mat4& m, f32 dx, f32 dz) {
    Vec4 v;
    for (int i = 0; i < 4; ++i) {
        f32 t = f32(m.m[4 + i]) * 0.0f;
        t = std::fmaf(dx, f32(m.m[i]), t);
        t = std::fmaf(dz, f32(m.m[8 + i]), t);
        t = std::fmaf(f32(m.m[12 + i]), 0.0f, t);
        (&v.x)[i] = t;
    }
    return v;
}

}  // namespace

// the controls (0x108 bytes)
struct PlayerControls {
    engine::ChannelSet pad;   // 0x000 owner: the pad's media::PadState
    Mat4 cam;                 // 0x020 the hero camera's world matrix this frame
    Mat4 basis;               // 0x060 the frame the left stick is read in (tweened after a camera change)
    Vec4 up;                  // 0x0a0 the hero's up (player_frame)
    Vec4 pos;                 // 0x0b0 the hero's position (player_frame)
    Vec4 stick;               // 0x0c0 left stick (sin, cos, 0, strength)
    Vec4 move;                // 0x0d0 left stick in basis (w: strength)
    Vec4 look;                // 0x0e0 right stick in the camera's frame (w: strength)
    Vec4 move_up;             // 0x0f0 left stick in the frame of the hero's up (w: strength)
    be<s32> hold;             // 0x100 frames of tween left (player_control_tween 0x7b76c)
    be<f32> angle;            // 0x104 the left stick's angle when the tween started
};
GOWC_SIZE(PlayerControls, 0x108);
GOWC_OFFSET(PlayerControls, move, 0xd0);

// @gow1 0007b720 @gow2 000971cc  the difference of two angles in degrees, 0..180
f32 angle_diff(f32 a, f32 b) {
    const f32 d = a - b;
    if (!(d >= -180.0f)) return std::fabs(d + 360.0f);
    if (d <= 180.0f) return std::fabs(d);
    return std::fabs(d - 360.0f);
}

// @gow1 0007b944  the camera's frame looking at the hero, then turned so its up row lies along up
void controls_frame(PlayerControls* s, Vec4 up, Mat4* out) {
    const Vec4 eye{s->cam.m[12], s->cam.m[13], s->cam.m[14], s->cam.m[15]};
    const Vec4 cam_up{s->cam.m[4], s->cam.m[5], s->cam.m[6], s->cam.m[7]};
    Mat4 view;
    engine::mat_look_at(&view, eye, s->pos, cam_up, 0.0f, out);
    out->m[12] = 0.0f, out->m[13] = 0.0f, out->m[14] = 0.0f, out->m[15] = 1.0f;

    const f32 ux = up.x, uy = up.y, uz = up.z;
    const f32 rx = out->m[4], ry = out->m[5], rz = out->m[6];
    // axis = up row x up, angle between them
    f32 ay = std::fmaf(rz, ux, -(rx * uz));
    f32 ax = std::fmaf(ry, uz, -(rz * uy));
    f32 az = std::fmaf(rx, uy, -(ry * ux));
    const f32 dot = std::fmaf(rz, uz, std::fmaf(rx, ux, ry * uy));
    const f32 len = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, ay * ay)));
    const f32 angle = math::atan2_xy(len, dot);
    if (len != 0.0f) {
        const f32 r = 1.0f / len;
        az *= r, ax *= r, ay *= r;
    }
    const f32 half = angle * 0.5f;
    const f32 c = math::sin_cos(half, 1);
    const f32 sn = math::sin_cos(half, 0);
    Mat4 rot;
    identity(rot);
    quat_rows(ax * sn, ay * sn, az * sn, c, rot.m);
    Mat4 t;
    render::mat4_mul(&t, out, &rot);
    *out = t;
}

// @gow1 0007bc70  the controls' frame (vtable slot 2)
void player_controls_update(PlayerControls* s) {
    engine::channel_set_update(&s->pad);
    auto* node = g_hero_cam ? ptr<engine::WorldNode>(u32(*ptr<be<u32>>(u32(g_hero_cam) + 8))) : nullptr;
    const Mat4* src = &node->local;
    if (s16(node->joint) != -1) {
        if (u64(node->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(node, engine::g_xform_stamp);
        src = &node->world;
    }
    s->cam = *src;

    const auto* pad = reinterpret_cast<const media::PadState*>(s->pad.owner.get());
    const media::PadStick& l = pad->sticks[0];
    const media::PadStick& r = pad->sticks[1];

    Mat4 m0;
    controls_frame(s, Vec4{0.0f, 1.0f, 0.0f, 0.0f}, &m0);

    if (s32(s->hold) == 0 || !(f32(l.strength) > 0.0f)) {
        s->hold = 0;
        s->angle = f32(l.angle);
        if (g_player_placed == 0) s->basis = m0;
    } else {
        f32 diff = angle_diff(l.angle, s->angle);
        if (diff > tween(4)) {
            be<f32> q[4], q1[4];
            math::mat3_to_quat(q, s->basis.m);
            math::mat3_to_quat(q1, m0.m);
            if (tween(4) < diff && s32(s->hold) != 0) {
                do {
                    diff -= tween(8);
                    be<f32> out[4];
                    math::quat_slerp(1.0f / f32(s32(s->hold)), 0.0f, out, q, q1);
                    for (int i = 0; i < 4; ++i) q[i] = f32(out[i]);
                    s->hold = s32(s->hold) - 1;
                } while (tween(4) < diff && s32(s->hold) != 0);
            }
            quat_rows(q[0], q[1], q[2], q[3], s->basis.m);
            s->basis.m[3] = 0.0f, s->basis.m[7] = 0.0f, s->basis.m[11] = 0.0f;
        }
    }

    const f32 sn = l.sin, cs = l.cos;
    s->stick = Vec4{sn, cs, 0.0f, l.strength};
    s->move = through(s->basis, sn, -cs);
    s->move.w = l.strength;
    s->look = through(m0, r.sin, -f32(r.cos));
    s->look.w = r.strength;
    Mat4 m1;
    controls_frame(s, s->up, &m1);
    s->move_up = through(m1, sn, -cs);
    s->move_up.w = l.strength;
    g_player_placed = 0;
}

}  // namespace gowc::game
