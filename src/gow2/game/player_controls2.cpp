// SuperMedo God of War Collection PC - decompiled GOW2: the player's pad channel set (GOW1 src/gow1/rope/rope.cpp
// RopeJointSet 0x7c454: a channel set on the pads with two matrices; its update slot is player_controls_update).
// GOW2's is 0x130 bytes on the 0x28-byte channel set, with the description at 0x56bf64 (19 channels).
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/engine/object.h"
#include "gow2/engine/channel_set2.h"
#include "gow2/game/follow_cam2.h"
#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include <cmath>

extern "C" {
// GOW2 globals (not named yet)
extern gowc::u8 g_00822544[];   // (no size: at 0x82253c + 8, not 16-byte aligned) the two pads (data_static_init.cpp)
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block (+0xb4 a turn the controls follow at once)
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[]; // the time-scale groups' rates
gowc::be<gowc::f32> g_controls_turn_time2 = 1.0f;   // @gow2 005434f8 the controls keep the old camera this long (60ths)
gowc::be<gowc::u32> g_player_placed2;   // @gow2 00577aa0 1: the player was put somewhere (GOW1 g_player_placed)
gowc::be<gowc::u32> g_pad_channels2;   // @gow2 00577aa4 the player's channel set (the follow camera's pad without a player)
}

namespace gowc::render {
void mat4_mul(engine::Mat4* out, const engine::Mat4* a, const engine::Mat4* b);   // 0x2b7cc0
}
namespace gowc::engine {
void channel_set_update2(ChannelSet2* s);   // 0x2b2c6c (channel_set2.cpp)
struct ChannelSet;
void channel_set_destruct(ChannelSet* s);   // 0x2b301c (src/gow1/engine/channel_set.cpp)
}
namespace gowc::math {
void quat_slerp2(f32 t, f32 spins, be<f32>* out, const be<f32>* a, be<f32>* b);   // 0x2b77e0 (core/quat.cpp)
}

namespace gowc::game {

// @gow2 00097208  GOW1 player_note_placed 0x7b75c: the player was put somewhere
void player_note_placed2(u32) { g_player_placed2 = 1u; }

// the pads' channel description (GOW2's layout: no analog inputs; 19 button records, each one pad bit to one
// channel; 19 channel ranges, all 0..1)
struct PadButton2 {
    u8 pad_bit, channel, _2[2];
    be<u32> kind;   // 0x04 0
};
struct PadRange2 {
    be<f32> lo, hi;
    be<u32> _8;
};
struct PadDesc2 {
    bep<const void> inputs;           // 0x00 none
    be<u32> input_count;              // 0x04 0
    bep<const PadButton2> buttons;    // 0x08 0x5434fc
    be<u32> button_count;             // 0x0c 19
    bep<const PadRange2> ranges;      // 0x10 0x543594
    be<u32> channels;                 // 0x14 19
    be<u32> _18;                      // 0x18 0xffff
    be<u32> _1c;                      // 0x1c 0
};
GOWC_SIZE(PadDesc2, 0x20);

namespace {
#define B(pad, ch) {pad, ch, {0, 0}, 0}
const PadButton2 k_pad_buttons2[19] = {   // @gow2 005434fc
    B(6, 0), B(6, 1), B(6, 2), B(3, 3), B(5, 4), B(3, 5), B(2, 6), B(3, 7), B(7, 8), B(4, 9),
    B(6, 10), B(5, 11), B(3, 12), B(0, 13), B(3, 14), B(13, 15), B(15, 16), B(12, 17), B(14, 18),
};
#undef B
#define R {0.0f, 1.0f, 0}
const PadRange2 k_pad_ranges2[19] = {R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R};   // @gow2 00543594
#undef R
}  // namespace

extern const PadDesc2 g_pad_desc2;
const PadDesc2 g_pad_desc2 = {nullptr, 0, k_pad_buttons2, 19, k_pad_ranges2, 19, 0xffff, 0};   // @gow2 0056bf64

namespace {

struct Vec4 {
    be<f32> x, y, z, w;
};

struct PlayerControls2 : engine::ChannelSet2 {
    Vec4 a[4];         // 0x028 identity
    Vec4 b[4];         // 0x068 identity
    Vec4 c;            // 0x0a8 0
    u8 _b8[0x20];
    Vec4 d;            // 0x0d8 0
    Vec4 e;            // 0x0e8 0
    u8 _f8[0x20];
    be<u32> _118;      // 0x118 0
    be<f32> _11c;      // 0x11c 0
};
GOWC_SIZE(PlayerControls2, 0x130 - 0x10);   // (the allocation is 0x130)

void player_controls_update2(PlayerControls2* s);
void player_controls_destruct2(engine::ChannelSet2* s);   // 0x972dc (below)
void player_controls_destroy2(engine::ChannelSet2* s);    // 0x9728c (below)
using VFn = void (*)();
const VFn k_player_controls_vt2[] = {   // GOW2 0x511d20
    reinterpret_cast<VFn>(player_controls_destruct2), reinterpret_cast<VFn>(player_controls_destroy2), reinterpret_cast<VFn>(player_controls_update2),
    nullptr, nullptr, nullptr,
};

// @gow2 000972dc @gow2 00097250  slot 0 (GOW1 RopeJointSet's destructor): the set's own table back, the player's channel set
// (0x577aa4) forgotten, then the channel set's destructor
void player_controls_destruct2(engine::ChannelSet2* s) {
    *reinterpret_cast<be<u32>*>(s) = addr_of(k_player_controls_vt2);
    g_pad_channels2 = 0u;
    engine::channel_set_destruct(reinterpret_cast<engine::ChannelSet*>(s));
}
// @gow2 0009728c  slot 1: the destructor, then the set freed
void player_controls_destroy2(engine::ChannelSet2* s) {
    player_controls_destruct2(s);
    mem::free(s);
}

void set(Vec4& v, f32 x, f32 y, f32 z, f32 w) {
    v.x = x;
    v.y = y;
    v.z = z;
    v.w = w;
}

// @gow2 000976cc  two identity matrices, three zero vectors and the two words
void player_controls_reset2(PlayerControls2* s) {
    for (int i = 0; i < 4; ++i) set(s->a[i], i == 0, i == 1, i == 2, i == 3);
    for (int i = 0; i < 4; ++i) set(s->b[i], i == 0, i == 1, i == 2, i == 3);
    set(s->c, 0, 0, 0, 0);
    set(s->d, 0, 0, 0, 0);
    set(s->e, 0, 0, 0, 0);
    s->_11c = 0.0f;
    s->_118 = 0;
}

// @gow2 000977c0 @gow2 00097858  (C1 / C2) GOW1 rope_joint_set_construct 0x7c454
void player_controls_construct2(PlayerControls2* s, void* owner) {
    engine::channel_set_construct2(s, owner, &g_pad_desc2);
    s->vt = k_player_controls_vt2;
    player_controls_reset2(s);
}

}  // namespace

// 0x976cc for other files (the controls' type is local here)
void player_controls_reset2(u8* s) { player_controls_reset2(reinterpret_cast<PlayerControls2*>(s)); }

// @gow2 00097800  the player's channel set on the pads
void player_controls_create2() {
    auto* s = static_cast<PlayerControls2*>(mem::heap_alloc(mem::heap_current(), 0x130, 0x10));
    player_controls_construct2(s, g_00822544);
    g_pad_channels2 = addr_of(s);
}

// ---- the controls' frame

f32 angle_diff(f32 a, f32 b);              // 0x971cc (src/gow1/game/player_controls.cpp, shared)
void pad_channels_hold_reset2(u8* p);      // 0x97218 (follow_cam2.cpp)

namespace {
u8* gbl() { return ptr<u8>(u32(g_00576790)); }
f32 gbl_f(u32 off) { return *reinterpret_cast<be<f32>*>(gbl() + off); }
be<f32>& F(PlayerControls2* s, u32 off) { return *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(s) + off); }
be<f32>* M(PlayerControls2* s, u32 off) { return reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(s) + off); }

// rows 0..2 of the rotation of quaternion (x, y, z, w), their w left as they are
void quat_rows(f32 x, f32 y, f32 z, f32 w, be<f32>* m) {
    const f32 x2 = x + x, y2 = y + y, z2 = z + z;
    const f32 xx = x * x2, yy = y * y2, zz = z * z2;
    const f32 wx = w * x2, wy = w * y2, wz = w * z2;
    const f32 xy = x * y2, xz = x * z2, yz = y * z2;
    m[0] = 1.0f - (zz + yy), m[1] = wz + xy, m[2] = xz - wy;
    m[4] = xy - wz, m[5] = 1.0f - (zz + xx), m[6] = yz + wx;
    m[8] = xz + wy, m[9] = yz - wx, m[10] = 1.0f - (yy + xx);
}

// the direction (dx, 0, dz) through the rows of m (+0 .. +0x3c): row1 * 0, then dx * row0, dz * row2, row3 * 0 (in
// that fused order)
void through(const be<f32>* m, f32 dx, f32 dz, be<f32>* out) {
    for (int i = 0; i < 4; ++i) {
        f32 t = f32(m[4 + i]) * 0.0f;
        t = std::fmaf(dx, f32(m[i]), t);
        t = std::fmaf(dz, f32(m[8 + i]), t);
        t = std::fmaf(f32(m[12 + i]), 0.0f, t);
        out[i] = t;
    }
}
}  // namespace

// @gow2 00097318  (GOW1 controls_frame 0x7b944) the camera's frame looking at the hero (+0xc8), then rows 0 / 2 made
// square to `up` (row 2 = up x row 0, row 0 = row 1 x up, row 1 = row 2 x row 0; row 1 turned over first when the
// frame's row 2 points against up)
void controls_frame2(PlayerControls2* s, engine::Vec4 up, engine::Mat4* out) {
    const be<f32>* cam = M(s, 0x28);
    const engine::Vec4 eye{cam[12], cam[13], cam[14], cam[15]};
    const engine::Vec4 pos{F(s, 0xc8), F(s, 0xcc), F(s, 0xd0), F(s, 0xd4)};
    const engine::Vec4 cam_up{cam[4], cam[5], cam[6], cam[7]};
    engine::Mat4 view;
    engine::mat_look_at(&view, eye, pos, cam_up, 0.0f, out);
    const f32 ux = up.x, uy = up.y, uz = up.z;
    be<f32>* o = out->m;
    const f32 d = std::fmaf(uz, o[10], std::fmaf(ux, o[8], uy * f32(o[9])));
    f32 r1x = o[4], r1y = o[5], r1z = o[6];
    if (d < 0.0f) {
        r1z = -r1z;
        r1y = -r1y;
        r1x = -r1x;
    }
    const f32 r0x = o[0], r0y = o[1], r0z = o[2];
    f32 ay = std::fmaf(r0x, uz, -(r0z * ux));
    f32 ax = std::fmaf(r0z, uy, -(r0y * uz));
    f32 az = std::fmaf(r0y, ux, -(r0x * uy));
    f32 len = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, ay * ay)));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        az = az * k;
        ax = ax * k;
        ay = ay * k;
    }
    f32 by = std::fmaf(ux, r1z, -(uz * r1x));
    f32 bx = std::fmaf(uz, r1y, -(uy * r1z));
    f32 bz = std::fmaf(uy, r1x, -(ux * r1y));
    len = std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, by * by)));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        bz = bz * k;
        bx = bx * k;
        by = by * k;
    }
    o[8] = ax, o[9] = ay, o[10] = az, o[11] = 0.0f;
    o[0] = bx, o[1] = by, o[2] = bz, o[3] = 0.0f;
    o[4] = std::fmaf(bz, ay, -(by * az));
    o[5] = std::fmaf(bx, az, -(bz * ax));
    o[6] = std::fmaf(by, ax, -(bx * ay));
    o[7] = 0.0f;
}

namespace {
// @gow2 00097898  (GOW1 player_controls_update 0x7bc70, the set's slot 2) the controls' frame: the channels; the camera
// (the follow camera's +0x50); the camera frame square to the hero's up (+0xb8). The stick's frame (+0x68) takes it
// when nothing holds the old one (+0x118 counts down, or the stick is let go) and the player was not just placed;
// while held, it turns with the hero's up when that changed by more than 0.5 (the up it was made for, +0x120), and
// eases towards the camera frame by GBL_Global's +0xb0 degrees a step while the stick turned more than +0xac from
// where it was (+0x11c). Then the left stick (+0xa8: sin, cos, 0, strength) through that frame (+0xd8) and the right
// one (+0xe8), and the placed note cleared.
void player_controls_update2(PlayerControls2* s) {
    engine::channel_set_update2(s);
    const auto* cam = reinterpret_cast<const be<f32>*>(ptr<u8>(u32(g_follow_vols2.state)) + 0x50);
    for (int i = 0; i < 16; ++i) M(s, 0x28)[i] = f32(cam[i]);
    const u8* pad = s->owner.get();
    const be<f32>* l = reinterpret_cast<const be<f32>*>(pad + 0x38);   // +8 angle, +0xc strength, +0x10 sin, +0x14 cos
    engine::Mat4 m0;
    controls_frame2(s, engine::Vec4{F(s, 0xb8), F(s, 0xbc), F(s, 0xc0), F(s, 0xc4)}, &m0);
    be<f32>* basis = M(s, 0x68);
    if (u32(s->_118) == 0 || !(f32(l[3]) > 0.0f)) {
        pad_channels_hold_reset2(reinterpret_cast<u8*>(s));
        if (u32(g_player_placed2) == 0)
            for (int i = 0; i < 16; ++i) basis[i] = f32(m0.m[i]);
    } else {
        // the hero's up turned since the frame was made: the frame turned with it
        const f32 nx = F(s, 0xb8), ny = F(s, 0xbc), nz = F(s, 0xc0);
        const f32 ox = F(s, 0x120), oy = F(s, 0x124), oz = F(s, 0x128);
        f32 cy = std::fmaf(ox, nz, -(oz * nx));
        f32 cx = std::fmaf(oz, ny, -(oy * nz));
        f32 cz = std::fmaf(oy, nx, -(ox * ny));
        const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
        if (len > 0.5f) {
            const f32 angle = math::atan2_xy(len, std::fmaf(oz, nz, std::fmaf(ox, nx, oy * ny)));
            if (len != 0.0f) {
                const f32 k = 1.0f / len;
                cz = cz * k;
                cy = cy * k;
                cx = cx * k;
            }
            const f32 half = -angle * 0.5f;
            const f32 c = math::sin_cos(half, 1);
            const f32 sn = math::sin_cos(half, 0);
            engine::Mat4 rot;
            for (int i = 0; i < 16; ++i) rot.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;   // (row 3: the PS3 leaves it unset)
            quat_rows(cx * sn, cy * sn, cz * sn, c, rot.m);
            engine::Mat4 t;
            render::mat4_mul(&t, &rot, reinterpret_cast<const engine::Mat4*>(basis));
            for (int i = 0; i < 16; ++i) basis[i] = f32(t.m[i]);
            F(s, 0x120) = f32(F(s, 0xb8));
            F(s, 0x12c) = f32(F(s, 0xc4));
            F(s, 0x124) = f32(F(s, 0xbc));
            F(s, 0x128) = f32(F(s, 0xc0));
        }
        f32 diff = angle_diff(l[2], s->_11c);
        if (gbl_f(0xac) < diff) {
            be<f32> q[4], qm[4];
            math::mat3_to_quat(q, basis);
            math::mat3_to_quat(qm, m0.m);
            if (gbl_f(0xac) < diff && u32(s->_118) != 0) {
                do {
                    diff = diff - gbl_f(0xb0);
                    be<f32> b[4] = {qm[0], qm[1], qm[2], qm[3]};
                    be<f32> out[4];
                    math::quat_slerp2(1.0f / f32(s64(s32(u32(s->_118)))), 0.0f, out, q, b);
                    s->_118 = u32(s->_118) - 1;
                    for (int i = 0; i < 4; ++i) q[i] = f32(out[i]);
                } while (gbl_f(0xac) < diff && u32(s->_118) != 0);
            }
            quat_rows(q[0], q[1], q[2], q[3], basis);
            basis[3] = 0.0f, basis[7] = 0.0f, basis[11] = 0.0f;
        }
    }
    const f32 sn = l[4], cs = l[5];
    F(s, 0xa8) = sn;
    F(s, 0xb4) = f32(l[3]);
    F(s, 0xac) = cs;
    F(s, 0xb0) = 0.0f;
    through(basis, sn, cs, M(s, 0xd8));
    F(s, 0xe4) = f32(l[3]);
    const be<f32>* r = reinterpret_cast<const be<f32>*>(pad + 0x58);
    through(basis, r[4], r[5], M(s, 0xe8));
    F(s, 0xf4) = f32(r[3]);
    g_player_placed2 = 0u;
}
}  // namespace

// @gow2 00097548  the camera changed by a turn a (degrees; the follow camera's turn) or by the matrix mat: with mat the
// controls' matrix (+0x68) is turned by it; either way (without mat only when GBL_Global's +0xb4 is at least a) the
// controls keep their old frame for g_controls_turn_time2's frames (+0x118, counted in this frame's steps)
void player_controls_turn2(void* set, f32 a, const u8* mat) {
    auto* s = static_cast<PlayerControls2*>(set);
    if (!mat && !(f32(*ptr<be<f32>>(u32(g_00576790) + 0xb4)) >= a)) return;
    s->_118 = u32(s32(f32(g_controls_turn_time2) / (f32(g_0056baf0) * f32(g_0056bafc[0]))));
    if (!mat) return;
    engine::Mat4 out;
    render::mat4_mul(&out, reinterpret_cast<const engine::Mat4*>(s->b), reinterpret_cast<const engine::Mat4*>(mat));
    std::memcpy(s->b, &out, sizeof out);
}

}  // namespace gowc::game
