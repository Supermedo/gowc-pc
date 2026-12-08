// SuperMedo God of War Collection PC - decompiled GOW1: a camera mode set from a named
// definition (hero_cam_reset): its look and the place along the curve copied in, the look kept as the
// last one too, and the matrix built from it.
#include "gow1/game/hero_camera.h"

#include <cmath>

#include "gow1/core/trig.h"
#include "gow1/engine/camera.h"

namespace gowc::game {


// @gow1 0005cf2c  the mode's curve parameter from the definition's +0xb4 and its look from +0x30 (0x80
// bytes); the last look is the same, and the camera's matrix is built from the look
void cam_mode_from_def(CamMode* m, const u8* def) {
    m->curve_t = *reinterpret_cast<const be<f32>*>(def + 0xb4);
    m->look = *reinterpret_cast<const CamLook*>(def + 0x30);
    m->last = m->look;
    cam_look_to_mat(&m->xform, &m->look);
}

// camera_mode.cpp's search state (0x53a33c; this copy of the definition must stay token-identical to it)
struct CurveSearch {
    CurveScore inner;                       // 0x00 the score each target's rest point gets (0x58e38)
    const engine::CameraCurve* curve;       // 0x04 the curve searched
    u32 tangent;                            // 0x08 nonzero: the angles are taken in the curve tangent's frame
    f32 near_;                              // 0x0c range0_min x16: closer to the pivot costs the difference
    f32 far_;                               // 0x10 range0_max x16: further away costs the difference
    f32 pitch_lo, pitch_hi;                 // 0x14 the volume's pitch -+ its pitch range
    f32 yaw_lo, yaw_hi;                     // 0x1c the volume's yaw -+ its yaw range
};
extern CurveSearch g_curve_search;

// The score of a curve point with view limits, the excess form with the clamped distance (no caller left in
// GOW1): the pivot's pitch and yaw from the point in the curve's frame (the tangent frame when
// g_curve_search.tangent, else the world's z, x, y), their excess over the volume's ranges (yaw by
// cam_angle_excess; pitch below the low end or above the high end) times 1000, against the distance cost of
// the pivot along the clamped angles' direction (that direction is taken as is, not turned back into the
// world as curve_score_clamped does). The larger one is returned.
// @gow1 0005a0e0
f32 curve_score_limits_clamped(f32 t, const V4& p, const V4& pt) {
    const CurveSearch& s = g_curve_search;
    // the frame: a (the tangent; its w kept), b (side), and their squared lengths
    f32 ax = 0.0f, ay = 0.0f, az = 1.0f, aw = 0.0f;
    f32 bx = 1.0f, by = 0.0f, bz = 0.0f;
    f32 aa = 1.0f, bb = 1.0f;
    if (s.tangent) {
        const f32 t2 = t + t;
        const f32 t3 = t * (t * 3.0f);
        const engine::CameraCurve* c = s.curve;
        const s32 n = s32(u32(c->count));
        const be<f32>* knots = c->knots.get();
        u32 seg = 0;
        if (n > 1 && !(f32(knots[0]) >= t)) {
            seg = 1;
            while (s32(seg) < n - 1 && !(f32(knots[seg]) >= t)) ++seg;
        }
        const auto* m = reinterpret_cast<const be<f32>*>(&c->segments.get()[seg]);
        // the derivative's weights 3t^2, 2t, 1, 0 over the segment's rows
        auto der = [&](int j) {
            const f32 v = std::fmaf(t3, f32(m[j]), t2 * f32(m[4 + j])) + f32(m[8 + j]);
            return std::fmaf(f32(m[12 + j]), 0.0f, v);
        };
        ay = der(1);
        az = der(2);
        ax = der(0);
        aw = der(3);
        const f32 y0 = ay * 0.0f, z0 = az * 0.0f;
        bx = az - y0;
        by = std::fmaf(ax, 0.0f, -z0);
        bz = y0 - ax;
        aa = std::fmaf(az, az, std::fmaf(ay, ay, ax * ax));
        bb = std::fmaf(bz, bz, std::fmaf(by, by, bx * bx));
    }
    const f32 dw = p.w - pt.w;
    const f32 dx = p.x - pt.x;
    const f32 dz = p.z - pt.z;
    const f32 dy = p.y - pt.y;
    const f32 la_ = std::sqrt(aa);
    if (la_ != 0.0f) {
        const f32 k = 1.0f / la_;
        az = az * k;
        ax = ax * k;
        ay = ay * k;
    }
    const f32 lb_ = std::sqrt(bb);
    if (lb_ != 0.0f) {
        const f32 k = 1.0f / lb_;
        bz = bz * k;
        bx = bx * k;
        by = by * k;
    }
    // c = b x a
    f32 cy = std::fmaf(bx, az, -(bz * ax));
    f32 cx = std::fmaf(bz, ay, -(by * az));
    f32 cz = std::fmaf(by, ax, -(bx * ay));
    const f32 lc_ = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
    if (lc_ != 0.0f) {
        const f32 k = 1.0f / lc_;
        cz = cz * k;
        cx = cx * k;
        cy = cy * k;
    }
    const f32 dw0 = dw * 0.0f;
    const f32 la = std::fmaf(aw, dw, std::fmaf(dz, az, std::fmaf(dx, ax, dy * ay)));
    const f32 lb = std::fmaf(dz, bz, std::fmaf(dx, bx, dy * by)) + dw0;
    const f32 lc = dw0 + std::fmaf(dz, cz, std::fmaf(dx, cx, dy * cy));
    constexpr f32 kPi = 3.14159202575683594f;   // 0x40490fd8
    f32 pitch = math::atan2_xy(lc, std::sqrt(std::fmaf(lb, lb, la * la))) / kPi * 180.0f;
    const f32 yaw = math::atan2_xy(-lb, -la) / kPi * 180.0f;
    const f32 ey = cam_angle_excess(yaw, s.yaw_lo, s.yaw_hi);
    f32 ep;
    if (s.pitch_lo <= pitch) {
        ep = pitch - s.pitch_hi;
        if (!(ep > 0.0f)) ep = 0.0f;
    } else {
        ep = s.pitch_lo - pitch;
    }
    if (!(s.pitch_lo < pitch)) pitch = s.pitch_lo;
    if (!(pitch < s.pitch_hi)) pitch = s.pitch_hi;
    V4 o;
    cam_angles_dir(cam_angle_clamp(yaw, s.yaw_lo, s.yaw_hi), pitch, &o);
    const f32 along = std::fmaf(dz, o.z, std::fmaf(dx, o.x, dy * o.y));
    f32 cost;
    if (s.near_ > along) {
        cost = s.near_ - along;
    } else {
        cost = along - s.far_;
        if (!(cost >= 0.0f)) cost = 0.0f;
    }
    const f32 limit = (ep + ey) * 1000.0f;
    return cost > limit ? cost : limit;
}

}  // namespace gowc::game

