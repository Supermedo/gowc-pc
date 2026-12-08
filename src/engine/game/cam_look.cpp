// SuperMedo God of War Collection PC - decompiled GOW1/GOW2: the camera look math both games share (moved from
// src/gow1/game/camera_mode.cpp). The code is the same in both games except pi (GOW1 0x40490fd8,
// GOW2 0x40490fdb, read from each game's constant pool).
#include "gow1/game/hero_camera.h"
#include "gow1/core/trig.h"
#include "gowc/game.h"

#include <bit>
#include <cmath>

extern "C" {
gowc::be<gowc::f32> g_cam_up_pitch = 85.0f;   // @gow1 00505110 @gow2 005434e8 past this pitch a look's yaw comes from its up vector
}

namespace gowc::game {

namespace {

const f32 kPi = std::bit_cast<f32>(u32(GOWC_PICK(0x40490fd8u, 0x40490fdbu)));

f32 rad(f32 deg) { return deg / 180.0f * kPi; }
f32 deg(f32 r) { return r / kPi * 180.0f; }
f32 el(const engine::Mat4& m, int i) { return m.m[i]; }
V4 row(const engine::Mat4& m, int r) { return {el(m, 4 * r), el(m, 4 * r + 1), el(m, 4 * r + 2), el(m, 4 * r + 3)}; }
V4 neg(const V4& v) { return {-v.x, -v.y, -v.z, -v.w}; }
f32 dot_row(const V4& d, const engine::Mat4& m, int r) {
    return d.w * el(m, 4 * r + 3) + (d.z * el(m, 4 * r + 2) + (d.x * el(m, 4 * r) + d.y * el(m, 4 * r + 1)));
}

}  // namespace

// @gow1 000586c0 @gow2 0005a8d4  the rotation for the angles (degrees): about z (roll), then x (pitch), then y (yaw)
void cam_mat_from_angles(f32 pitch, f32 yaw, f32 roll, engine::Mat4* m) {
    for (int i = 0; i < 16; ++i) m->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    engine::mat_rotate_z(m, rad(roll));
    engine::mat_rotate_x(m, rad(pitch));
    engine::mat_rotate_y(m, rad(yaw));
}

// @gow1 000587a4 @gow2 0005a9b8  the direction a camera with these angles looks along (its -z row)
void cam_angles_dir(f32 yaw, f32 pitch, V4* out) {
    engine::Mat4 m;
    engine::mat_from_angles(rad(pitch), rad(yaw), 0.0f, &m);
    *out = neg(row(m, 2));
}

// @gow1 00058824 @gow2 0005a730  the angles (degrees) of a look direction: pitch from the horizontal; the yaw from -dir, or
// (looking almost straight up or down, past 85 degrees) from the up vector instead
void cam_dir_angles_up(const V4& dir, const V4& up, f32& yaw, f32& pitch) {
    const f32 p = deg(math::atan2_xy(dir.y, std::sqrt(dir.x * dir.x + dir.z * dir.z)));
    pitch = p;
    const f32 limit = g_cam_up_pitch;
    f32 x = up.x, z = up.z;
    if (!(p > limit)) {
        x = -up.x;
        z = -up.z;
        if (!(-limit > p)) {
            x = -dir.x;
            z = -dir.z;
        }
    }
    yaw = deg(math::atan2_xy(x, z));
}

// @gow1 000589b8 @gow2 0005a828  the angles (degrees) of a direction: pitch from the horizontal, yaw from -dir
void cam_dir_angles(const V4& dir, f32& yaw, f32& pitch) {
    pitch = deg(math::atan2_xy(dir.y, std::sqrt(dir.x * dir.x + dir.z * dir.z)));
    yaw = deg(math::atan2_xy(-dir.x, -dir.z));
}

// @gow1 00058514 @gow2 0005a458  the angle a kept inside [lo, hi] (degrees; a span of a whole turn keeps it as it is). The
// ends are first brought into -180..180; a span that then wraps keeps a on the nearer end, otherwise a is
// taken around the middle (to within half a turn) and clamped there
f32 cam_angle_clamp(f32 a, f32 lo, f32 hi) {
    if (hi - lo >= 360.0f) return a;
    if (lo < -180.0f) lo += 360.0f;
    if (hi > 180.0f) hi -= 360.0f;
    const f32 mid = (lo + hi) * 0.5f;
    if (lo > hi) {
        if (mid > a) return hi >= a ? a : hi;
        return lo <= a ? a : lo;
    }
    f32 d = a - mid;
    if (d >= -180.0f) {
        if (d > 180.0f) d -= 360.0f;
    } else {
        d += 360.0f;
    }
    lo -= mid;
    hi -= mid;
    if (!(d > lo)) d = lo;
    if (!(d < hi)) d = hi;
    return d + mid;
}

// @gow1 000585f4 @gow2 0005a538  how far the angle a lies outside [lo, hi] (0 inside, or for a span of a whole turn)
f32 cam_angle_excess(f32 a, f32 lo, f32 hi) {
    if (hi - lo >= 360.0f) return 0.0f;
    const f32 mid = (hi + lo) * 0.5f;
    if (hi < lo) {
        const f32 r = mid > a ? a - hi : lo - a;
        return r >= 0.0f ? r : 0.0f;
    }
    f32 d = a - mid;
    if (d >= -180.0f) {
        if (d > 180.0f) d -= 360.0f;
    } else {
        d += 360.0f;
    }
    const f32 r = d < 0.0f ? (lo - mid) - d : mid + (d - hi);
    return r >= 0.0f ? r : 0.0f;
}

// @gow1 0005891c @gow2 0005aa38  the angles of a camera matrix (its -z row looks, its y row is up; no roll)
void cam_mat_angles(const engine::Mat4* m, f32& pitch, f32& yaw, f32& roll) {
    cam_dir_angles_up(neg(row(*m, 2)), row(*m, 1), yaw, pitch);
    roll = 0.0f;
}

#if GOWC_GAME == 2
// @gow2 0005a604  the angles of a camera matrix with its roll: pitch from the z row's y; yaw and roll from the z and x
// rows, or (looking almost straight up or down: past +-0.9998) the yaw from the x row and no roll
void cam_mat_angles_roll2(const engine::Mat4* m, f32& pitch, f32& yaw, f32& roll) {
    const f32 s = el(*m, 9);
    pitch = deg(math::asin_poly(-s));
    if (s > 0.9998f || !(s >= -0.9998f)) {
        yaw = deg(math::atan2_xy(-el(*m, 2), el(*m, 0)));
        roll = 0.0f;
        return;
    }
    yaw = deg(math::atan2_xy(el(*m, 8), el(*m, 10)));
    roll = deg(math::atan2_xy(el(*m, 1), el(*m, 5)));
}
#endif

// @gow1 00058b10 @gow2 0005ace4  the look from a camera matrix: the camera's angles (GOW2: with its roll), and the
// point's angles and distance in the camera's frame (the up vector for the point's yaw is the camera's y axis crossed
// twice with it)
void cam_look_from_mat(const engine::Mat4* m, CamLook* l) {
    const V4 p = {l->point[0], l->point[1], l->point[2], l->point[3]};
    f32 pitch, yaw, roll;
#if GOWC_GAME == 2
    cam_mat_angles_roll2(m, pitch, yaw, roll);
#else
    cam_mat_angles(m, pitch, yaw, roll);
#endif
    l->pitch = pitch;
    l->yaw = yaw;
    l->roll = roll;
    const V4 d = {p.x - el(*m, 12), p.y - el(*m, 13), p.z - el(*m, 14), p.w - el(*m, 15)};
    const V4 c = {dot_row(d, *m, 0), dot_row(d, *m, 1), dot_row(d, *m, 2), dot_row(d, *m, 3)};
    const f32 k = 0.0f;   // the y axis (0, 1, 0) written out
    const f32 a = c.y * k - c.x;
    const f32 b = c.x * k - c.z * k;
    const f32 e = c.z - c.y * k;
    const V4 up = {c.y * a - c.z * b, c.z * e - c.x * a, c.x * b - c.y * e, 0.0f};
    l->dist = std::sqrt(c.z * c.z + (c.x * c.x + c.y * c.y));
    f32 ty, tp;
    cam_dir_angles_up(c, up, ty, tp);
    l->tyaw = ty;
    l->tpitch = tp;
}

// @gow1 00058cd4 @gow2 0005aad4  the camera matrix from a look: the rotation from the camera's angles, placed so the point
// lies along the point's direction at the distance
void cam_look_to_mat(engine::Mat4* m, const CamLook* l) {
    const V4 p = {l->point[0], l->point[1], l->point[2], l->point[3]};
    cam_mat_from_angles(l->pitch, l->yaw, l->roll, m);
    V4 dir;
    cam_angles_dir(l->tyaw, l->tpitch, &dir);
    const f32 dist = l->dist;
    f32 out[4];
    for (int c = 0; c < 4; ++c) {
        const f32 v = dir.w * el(*m, 12 + c) + (dir.z * el(*m, 8 + c) + (dir.x * el(*m, c) + dir.y * el(*m, 4 + c)));
        out[c] = v;
    }
    m->m[12] = p.x - dist * out[0];
    m->m[13] = p.y - dist * out[1];
    m->m[14] = p.z - dist * out[2];
    m->m[15] = p.w - out[3] * dist;
}

}  // namespace gowc::game
