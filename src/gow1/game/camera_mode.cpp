// SuperMedo God of War Collection PC - decompiled GOW1: a hero camera mode's frame (the unit 0x58514-0x5d2ac
// of the hero camera): the angle helpers, the look worked out from the camera's matrix and back, the volume's
// follow camera (pivot, distance, the right stick, the limits the definition sets) and the mode's frame.
#include "gow1/engine/pc_frames.h"
#include "gow1/game/hero_camera.h"
#include "gow1/core/trig.h"
#include "gow1/engine/camera.h"
#include "gow1/game/camera_target.h"

#include <cmath>
#include <cstring>

extern "C" {
extern gowc::be<gowc::u32> g_player_obj;   // the player controller (player.cpp)
extern gowc::be<gowc::u32> g_hero_cam;   // the hero camera (hero_camera.cpp)
extern gowc::be<gowc::f32> g_0052b74c;   // the frame time (seconds)
extern gowc::be<gowc::f32> g_0052b750;   // the frame step (60ths)
extern gowc::u8 g_006d0754[];            // the pad: +0x70 / +0x74 the right stick
gowc::be<gowc::f32> g_cam_stick_yaw_speed = -1.0f;  // @gow1 00505078 the right stick's yaw speed (degrees a 60th)
gowc::be<gowc::f32> g_cam_stick_pitch_speed = 1.0f;   // @gow1 0050507c its pitch speed
gowc::be<gowc::f32> g_cam_stick_zoom_speed = -4.0f;  // @gow1 00505080 its zoom speed
gowc::be<gowc::u32> g_cam_curves_drawn;          // @gow1 0053a1f0 the camera curves drawn (debug, off)
// g_cam_up_pitch (0x505110) moved to src/engine/game/cam_look.cpp (GOW2 shares it)
gowc::be<gowc::f32> g_cam_reach_cap = 100.0f; // @gow1 0052b5dc a mode's reach cap
gowc::be<gowc::f32> g_cam_reach_blend = 0.75f;  // @gow1 0052b5e0 a mode's reach blend (without its own)
// @gow1 0052bf00 the Ares camera: its name, the object and the joint it hangs from
gowc::bep<const char> g_ares_camera[3] = {"AresCamera1", "BAR01JOCVEC1", "vertebrae4"};
// not decompiled yet
}

namespace gowc::engine {
void camera_curve_nop();   // 0x16e01c camera.cpp (a debug draw, empty)
}

namespace gowc::game {
void ares_cam_frame(CamMode* m);   // 0x5715c camera_b.cpp (B): the "AresCamera1" mode

namespace {

constexpr f32 kPi = 3.14159202575683594f;   // 0x40490fd8

f32 rad(f32 deg) { return deg / 180.0f * kPi; }
f32 deg(f32 r) { return r / kPi * 180.0f; }
f32 cosd(f32 d) { return math::sin_cos(rad(d), 1); }

f32 el(const engine::Mat4& m, int i) { return m.m[i]; }

// d in the matrix's frame: its dot with each row (y first, then x, z, w as the PS3 code adds them)
f32 dot_row(const V4& d, const engine::Mat4& m, int r) {
    return d.w * el(m, 4 * r + 3) + (d.z * el(m, 4 * r + 2) + (d.x * el(m, 4 * r) + d.y * el(m, 4 * r + 1)));
}

V4 row(const engine::Mat4& m, int r) { return {el(m, 4 * r), el(m, 4 * r + 1), el(m, 4 * r + 2), el(m, 4 * r + 3)}; }
V4 neg(const V4& v) { return {-v.x, -v.y, -v.z, -v.w}; }

// x kept between lo and hi the way the PS3 code tests it (lo wins a tie, then hi)
f32 clamp_range(f32 x, f32 lo, f32 hi) {
    if (lo >= x) return lo < hi ? lo : hi;
    return x >= hi ? hi : x;
}

// x kept between a maximum and a minimum (the maximum tested first)
f32 clamp_max_min(f32 x, f32 mx, f32 mn) {
    if (x >= mx) return mx > mn ? mx : mn;
    return x <= mn ? mn : x;
}

// the curve segment for the parameter t: the first whose end is at or past t (the last one otherwise)
u32 curve_segment(const engine::CameraCurve* c, f32 t) {
    const s32 n = s32(u32(c->count));
    const be<f32>* knots = c->knots.get();
    u32 i = 0;
    while (s32(i) < n - 1 && !(f32(knots[i]) >= t)) ++i;
    return i;
}

// the curve's point at t (the rational cubic of its segment)
V4 curve_point(const engine::CameraCurve* c, f32 t) {
    const f32 t2 = t * t, t3 = t * t2;
    const engine::Mat4& s = c->segments.get()[curve_segment(c, t)];
    const f32 w = t * el(s, 11) + (t3 * el(s, 3) + t2 * el(s, 7)) + el(s, 15);
    const f32 x = t * el(s, 8) + (t3 * el(s, 0) + t2 * el(s, 4)) + el(s, 12);
    const f32 y = t * el(s, 9) + (t3 * el(s, 1) + t2 * el(s, 5)) + el(s, 13);
    const f32 z = t * el(s, 10) + (t3 * el(s, 2) + t2 * el(s, 6)) + el(s, 14);
    const f32 k = 1.0f / w;
    return {x * k, y * k, z * k, w * k};
}

}  // namespace

const engine::CameraParams& cam_params(const engine::Camera* vol) {
    return static_cast<const engine::CameraDef*>(vol->def.get())->params;
}

const engine::Mat4& cam_node_world(engine::WorldNode* n) {
    if (s16(n->joint) == -1) return n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return n->world;
}

// cam_angle_clamp 0x58514 and cam_angle_excess 0x585f4 moved to src/engine/game/cam_look.cpp (// GOW2 shares them)

// cam_mat_from_angles 0x586c0, cam_angles_dir 0x587a4, cam_dir_angles_up 0x58824 and cam_mat_angles 0x5891c moved to
// src/engine/game/cam_look.cpp (GOW2 shares them, pi per game)

// cam_dir_angles 0x589b8 moved to src/engine/game/cam_look.cpp (GOW2 shares it, pi per game)

// @gow1 00058a64  the look direction (-z row) and the up axis (y row) for the angles
void cam_angles_axes(f32 yaw, f32 pitch, V4* dir, V4* up) {
    engine::Mat4 m;
    engine::mat_from_angles(rad(pitch), rad(yaw), 0.0f, &m);
    *dir = neg(row(m, 2));
    *up = row(m, 1);
}

// cam_look_from_mat 0x58b10 moved to src/engine/game/cam_look.cpp (GOW2 shares it; its angles
// function differs per game)

// cam_look_to_mat 0x58cd4 moved to src/engine/game/cam_look.cpp (GOW2 shares it)

// ---------------------------------------------------------------------------------------------------------
// the camera curve search: the parameter on a volume's curve whose point scores best for the pivot

// @gow1 0053a33c  what the score functions read (set by curve_search_begin). On the PS3 +0x00 holds the OPD
// of the score each camera target is scored with (several targets); here it is a native function pointer,
// so this struct (used by these functions only) keeps the PS3 order but not its size.
struct CurveSearch {
    CurveScore inner;                       // 0x00 the score each target's rest point gets (0x58e38)
    const engine::CameraCurve* curve;       // 0x04 the curve searched
    u32 tangent;                            // 0x08 nonzero: the angles are taken in the curve tangent's frame
    f32 near_;                              // 0x0c range0_min x16: closer to the pivot costs the difference
    f32 far_;                               // 0x10 range0_max x16: further away costs the difference
    f32 pitch_lo, pitch_hi;                 // 0x14 the volume's pitch -+ its pitch range
    f32 yaw_lo, yaw_hi;                     // 0x1c the volume's yaw -+ its yaw range
};
CurveSearch g_curve_search;
// @gow1 00505114  the search's first step along the curve, and the squared distance it stops at
f32 g_curve_step[2] = {0.05f, 0.0015f};

namespace {

// -1, 0 or 1 (0 also for NaN), as the PS3 code compares
int fsign(f32 v) { return v < 0.0f ? -1 : (v > 0.0f ? 1 : 0); }

// the frame the angle scores measure in: with the tangent flag the curve's tangent at t (a, its w left
// unnormalized), its side (up x a: b) and the up of the two (a x b: c); without it the world's z, x and y
struct CurveFrame {
    V4 a, b, c;
};

CurveFrame curve_score_frame(f32 t) {
    f32 dx = 0.0f, dy = 0.0f, dz = 1.0f, dw = 0.0f;
    f32 bx = 1.0f, by = 0.0f, bz = 0.0f;
    f32 dd = 1.0f, bb = 1.0f;
    if (g_curve_search.tangent) {
        const engine::CameraCurve* c = g_curve_search.curve;
        const engine::Mat4& s = c->segments.get()[curve_segment(c, t)];
        const f32 t3 = t * (t * 3.0f), t2 = t + t;   // the derivative's weights: 3t^2, 2t, 1, 0
        auto der = [&](int j) {
            return el(s, 12 + j) * 0.0f + ((t3 * el(s, j) + t2 * el(s, 4 + j)) + el(s, 8 + j));
        };
        dx = der(0);
        dy = der(1);
        dz = der(2);
        dw = der(3);
        bx = dz - dy * 0.0f;
        by = dx * 0.0f - dz * 0.0f;
        bz = dy * 0.0f - dx;
        dd = dz * dz + (dx * dx + dy * dy);
        bb = bz * bz + (bx * bx + by * by);
    }
    CurveFrame f;
    f.a = {dx, dy, dz, dw};
    const f32 la = std::sqrt(dd);
    if (la != 0.0f) {
        const f32 k = 1.0f / la;
        f.a.z = dz * k;
        f.a.x = dx * k;
        f.a.y = dy * k;
    }
    f.b = {bx, by, bz, 0.0f};
    const f32 lb = std::sqrt(bb);
    if (lb != 0.0f) {
        const f32 k = 1.0f / lb;
        f.b.z = bz * k;
        f.b.x = bx * k;
        f.b.y = by * k;
    }
    const V4& A = f.a;
    const V4& B = f.b;
    f.c = {B.z * A.y - B.y * A.z, B.x * A.z - B.z * A.x, B.y * A.x - B.x * A.y, 0.0f};
    const f32 lc = std::sqrt(f.c.z * f.c.z + (f.c.x * f.c.x + f.c.y * f.c.y));
    if (lc != 0.0f) {
        const f32 k = 1.0f / lc;
        f.c.z = f.c.z * k;
        f.c.x = f.c.x * k;
        f.c.y = f.c.y * k;
    }
    return f;
}

// the pitch and yaw (degrees) of d = the pivot - the curve's point, measured in the frame
void curve_score_angles(const CurveFrame& f, const V4& d, f32& pitch, f32& yaw) {
    const f32 la = ((d.y * f.a.y + d.x * f.a.x) + d.z * f.a.z) + f.a.w * d.w;
    const f32 lb = ((d.y * f.b.y + d.x * f.b.x) + d.z * f.b.z) + d.w * 0.0f;
    const f32 lc = d.w * 0.0f + ((d.y * f.c.y + d.x * f.c.x) + d.z * f.c.z);
    pitch = deg(math::atan2_xy(lc, std::sqrt(lb * lb + la * la)));
    yaw = deg(math::atan2_xy(-lb, -la));
}

// the distance cost: how far d lies outside [near, far]
f32 curve_range_cost(f32 d) {
    if (g_curve_search.near_ > d) return g_curve_search.near_ - d;
    const f32 r = d - g_curve_search.far_;
    return r >= 0.0f ? r : 0.0f;
}

}  // namespace

// @gow1 00058f8c  the score of a curve point: how far the pivot's distance from it lies outside the range
f32 curve_score_range(f32 /*t*/, const V4& p, const V4& pt) {
    const f32 dy = p.y - pt.y, dx = p.x - pt.x, dz = p.z - pt.z;
    return curve_range_cost(std::sqrt(dz * dz + (dx * dx + dy * dy)));
}

// @gow1 00058e38  the score with several camera targets: each live target's (or one without flag 4) rest
// point scored with the inner score, weighted by its +0x44 (the pivot itself is not used)
f32 curve_score_targets(f32 t, const V4& /*p*/, const V4& pt) {
    f32 total = 0.0f;
    for (CamTarget& tg : g_cam_targets.slots) {
        if (!cam_target_live(&tg) && (u32(tg._48) & 4)) continue;
        const CurveScore inner = g_curve_search.inner;
        const f32 w = tg._44;
        be<f32> r[4];
        cam_target_rest(r, &tg);
        total = w * inner(t, V4{r[0], r[1], r[2], r[3]}, pt) + total;
    }
    return total;
}

// @gow1 00059004  the score of a curve point with view limits: the pivot's direction from the point is
// clamped to the volume's pitch / yaw range (in the curve's frame), and the pivot's distance along the
// clamped direction is scored against the range
f32 curve_score_clamped(f32 t, const V4& p, const V4& pt) {
    const CurveFrame f = curve_score_frame(t);
    const V4 d = {p.x - pt.x, p.y - pt.y, p.z - pt.z, p.w - pt.w};
    f32 pitch, yaw;
    curve_score_angles(f, d, pitch, yaw);
    if (!(g_curve_search.pitch_lo < pitch)) pitch = g_curve_search.pitch_lo;
    if (!(pitch < g_curve_search.pitch_hi)) pitch = g_curve_search.pitch_hi;
    yaw = cam_angle_clamp(yaw, g_curve_search.yaw_lo, g_curve_search.yaw_hi);
    V4 o;
    cam_angles_dir(yaw, pitch, &o);
    const f32 ow = o.w * 0.0f;
    const f32 wx = ((o.y * f.c.x + o.x * f.b.x) + o.z * f.a.x) + ow;
    const f32 wy = ow + ((o.y * f.c.y + o.x * f.b.y) + o.z * f.a.y);
    const f32 wz = ow + ((o.y * f.c.z + o.x * f.b.z) + o.z * f.a.z);
    const f32 along = d.z * wz + (d.x * wx + d.y * wy);
    if (g_curve_search.near_ > along) return g_curve_search.near_ - along;
    const f32 r = along - g_curve_search.far_;
    return r >= 0.0f ? r : 0.0f;
}

// @gow1 00059ce8  the score of a curve point with view limits (params flag 0x200): the larger of the
// distance cost and 1000 x how far the pivot's direction lies outside the pitch / yaw range
f32 curve_score_limits(f32 t, const V4& p, const V4& pt) {
    const V4 d = {p.x - pt.x, p.y - pt.y, p.z - pt.z, p.w - pt.w};
    const f32 cost = curve_range_cost(std::sqrt(d.z * d.z + (d.x * d.x + d.y * d.y)));
    const CurveFrame f = curve_score_frame(t);
    f32 pitch, yaw;
    curve_score_angles(f, d, pitch, yaw);
    const f32 ey = cam_angle_excess(yaw, g_curve_search.yaw_lo, g_curve_search.yaw_hi);
    f32 ep;
    if (g_curve_search.pitch_lo > pitch) {
        ep = g_curve_search.pitch_lo - pitch;
    } else {
        ep = pitch - g_curve_search.pitch_hi;
        if (!(ep > 0.0f)) ep = 0.0f;
    }
    const f32 s = (ep + ey) * 1000.0f;
    return cost > s ? cost : s;
}

// the search's set-up (inlined at the start of 0x594c4 and 0x5a558; 0x5a558 stores the tangent flag's 1
// before the rest, with the same result): the volume's look and ranges, and the score used when none is
// given: the distance alone when the view is not limited (yaw range 180 and pitch range 90), else with the
// limits (0x200: the excess form); with several targets (params 0x10000) through each target
CurveScore curve_search_begin(engine::Camera* vol, const engine::CameraCurve* curve, CurveScore score) {
    const engine::CameraParams& p = cam_params(vol);
    const engine::Mat4& w = cam_node_world(vol);
    f32 yaw, pitch;
    cam_dir_angles_up(neg(row(w, 2)), row(w, 1), yaw, pitch);
    CurveSearch& s = g_curve_search;
    s.curve = curve;
    s.near_ = f32(p.range0_min) * 16.0f;
    s.far_ = f32(p.range0_max) * 16.0f;
    s.pitch_lo = pitch - f32(p.pitch_range);
    s.pitch_hi = f32(p.pitch_range) + pitch;
    s.yaw_lo = yaw - f32(p.yaw_range);
    s.yaw_hi = f32(p.yaw_range) + yaw;
    s.tangent = 1;   // a score given keeps the tangent frame on (as the PS3 code does)
    if (!score) {
        const u32 flags = p.flags;
        s.tangent = flags & 0x400;
        if (!(f32(p.yaw_range) < 180.0f) && !(f32(p.pitch_range) < 90.0f)) {
            score = curve_score_range;
        } else {
            score = (flags & 0x200) ? curve_score_limits : curve_score_clamped;
        }
        if (s32(g_cam_targets.count) > 1 && (flags & 0x10000)) {
            s.inner = score;
            score = curve_score_targets;
        }
    }
    return score;
}

// @gow1 000594c4  the curve parameter near t0 that scores best: steps of 0.05 from t0 (towards the end that
// is in range; a looped curve wraps), a better point keeps the step, a worse one halves it and turns back,
// until two points lie within sqrt(0.0015) or the step is 0; the result is wrapped / clamped to the curve.
// A better candidate's parameter is kept as stepped (before the wrap / clamp), as the PS3 code does.
f32 curve_search_near(f32 t0, engine::Camera* vol, const engine::CameraCurve* curve, const V4& p,
                      CurveScore score) {
    score = curve_search_begin(vol, curve, score);
    const bool looped = (u32(curve->_04) & 1) != 0;
    auto total = [curve] { return f32(curve->knots.get()[u32(curve->count) - 1]); };
    f32 dt = g_curve_step[0];
    f32 next = dt + t0;
    if (next > total() && !looped) {
        dt = -dt;
        next = t0 + dt;
    }
    if (!(total() >= next) && !looped) dt = -dt;

    f32 best_t = t0;
    f32 cand = dt + best_t;
    V4 best_pt = curve_point(curve, t0);
    f32 best = score(t0, p, best_pt);
    for (;;) {
        const f32 tot = total();
        f32 t = cand;
        if (looped) {
            if (!(t >= 0.0f)) {
                do t = t + tot; while (t < 0.0f);
            }
            while (tot < t) t = t - tot;
        } else {
            if (!(t > 0.0f)) t = 0.0f;
            if (!(t < tot)) t = tot;
        }
        const V4 pt = curve_point(curve, t);
        const f32 s = score(t, p, pt);
        const int sb = fsign(best_t - t0), sd = fsign(dt);
        const bool better = !(best < s) && (best != s || (sb != sd && sb != 0));
        const f32 ex = best_pt.x - pt.x, ey = best_pt.y - pt.y, ez = best_pt.z - pt.z;
        if (better) {
            best_t = cand;
            best = s;
        } else {
            dt = dt * -0.5f;
        }
        if (ez * ez + (ex * ex + ey * ey) <= g_curve_step[1]) break;
        if (std::fabs(dt) <= 0.0f) break;
        if (better) best_pt = pt;
        cand = dt + best_t;
    }
    const f32 tot = total();
    f32 r = best_t;
    if (looped) {
        while (r < 0.0f) r = r + tot;
        while (tot < r) r = r - tot;
    } else if (r > 0.0f) {
        if (r >= tot) r = tot;
    } else {
        r = 0.0f;
        if (!(r < tot)) r = tot;
    }
    return r;
}

// @gow1 0005a558  the curve parameter to start from: the best scoring of 4 x count + 1 even steps over the
// whole curve; when blending in, a point the camera would have to turn towards (against dir, the camera's
// look) also costs 100 x the cosine. cam (the camera's position) is passed but not used.
f32 curve_search_first(engine::Camera* vol, const engine::CameraCurve* curve, const V4& p, const V4& /*cam*/,
                       const V4& dir, u32 blended, CurveScore score) {
    score = curve_search_begin(vol, curve, score);
    const s32 steps = s32(u32(curve->count)) * 4;
    const f32 total = curve->knots.get()[u32(curve->count) - 1];
    f32 best_t = 0.0f;
    if (steps < 0) return best_t;
    f32 best = 0.0f;
    s32 best_i = -1;
    for (s32 i = 0; i != steps + 1; ++i) {
        const f32 t = total * f32(i) / f32(steps);
        const V4 pt = curve_point(curve, t);
        f32 s = score(t, p, pt);
        if (u8(blended)) {
            f32 dy = p.y - pt.y, dx = p.x - pt.x, dz = p.z - pt.z;
            const f32 len = std::sqrt(dz * dz + (dx * dx + dy * dy));
            if (len != 0.0f) {
                const f32 k = 1.0f / len;
                dz = dz * k;
                dx = dx * k;
                dy = dy * k;
            }
            s = (dz * -dir.z + (dy * -dir.y - dir.x * dx)) * 100.0f + s;
        }
        if (best_i < 0 || !(s >= best)) {
            best = s;
            best_i = i;
            best_t = t;
        }
    }
    return best_t;
}

// @gow1 0005ace0  the point's height while the hero jumps (the creature's +0x160 in 0x4c but not 0x40, and
// the definition's 0x800, or 0x4000 with the creature's +0x2c0 bit 8): the height at the jump is kept and the
// drop from it eases back (0.95 a frame) once in the air; on the ground the drop eases out (0.9 a frame)
V4 cam_jump_follow(CamMode* m, const V4& p, const V4& prev, u32 flags) {
    u8* creature = ptr<u8>(u32(*ptr<be<u32>>(u32(g_player_obj) + 4)));
    const u32 cf = *reinterpret_cast<be<u32>*>(creature + 0x160);
    const u32 c2c0 = *reinterpret_cast<be<u32>*>(creature + 0x2c0);
    const bool jumping = (cf & 0x4c) && !(cf & 0x40) && ((flags & 0x800) || ((flags & 0x4000) && (c2c0 & 8)));
    if (!jumping) {
        if (u32(m->jump)) {
            f32 drop = p.y - f32(m->base_y);
            if (drop < 0.0f) drop = 0.0f;
            m->drop = drop;
            m->jump = 0u;
            return {p.x, p.y - drop, p.z, p.w};
        }
        m->drop = f32(m->drop) * engine::pc_decay(0.9f);   // (PC: 0.9 a 60 Hz frame)
        return {p.x, p.y - f32(m->drop), p.z, p.w};
    }
    switch (u32(m->jump)) {
    case 0:
        m->base_y = prev.y;
        m->jump = 1u;
        [[fallthrough]];
    case 1:
        if (!(c2c0 & 8) || (flags & 0x4000)) {
            f32 drop = p.y - f32(m->base_y);
            if (drop < 0.0f) drop = 0.0f;
            m->drop = drop;
            break;
        }
        m->base_y = prev.y;
        m->jump = 2u;
        [[fallthrough]];
    case 2:
        m->drop = f32(m->drop) * engine::pc_decay(0.95f);   // (PC: 0.95 a 60 Hz frame)
        break;
    default:
        break;
    }
    return {p.x, p.y - f32(m->drop), p.z, p.w};
}

// @gow1 0005b218  the point the camera follows: the hero's camera target; while the focus is on, blended
// towards the focus point by its blend; with the definition's 0x10000 the weighted mean of the live camera
// targets (flag 1) instead
V4 cam_targets_point(CamMode* /*m*/, u32 flags) {
    const CamTarget* hero = g_player_cam_target.get();
    const f32 hx = hero->pos[0], hz = hero->pos[2], hy = hero->pos[1];
    V4 out = {0.0f, 0.0f, 0.0f, 0.0f};
    if (cam_focus_on(&g_cam_focus)) {
        be<f32> f[4];
        cam_focus_point(f, &g_cam_focus);
        const f32 b = g_cam_focus.blend;
        out.y = b * (f32(f[1]) - hy) + hy;
        out.z = b * (f32(f[2]) - hz) + hz;
        out.x = b * (f32(f[0]) - hx) + hx;
        out.w = b * (f32(f[3]) - 1.0f) + 1.0f;
        return out;
    }
    if (!(flags & 0x10000)) return {hx, hy, hz, 1.0f};
    f32 total = 0.0f;
    for (CamTarget& t : g_cam_targets.slots) {
        if (!cam_target_live(&t) || !(u32(t._48) & 1)) continue;
        be<f32> p[4];
        cam_target_rest(p, &t);
        const f32 w = t._44;
        total = total + w;
        out.y = w * f32(p[1]) + out.y;
        out.x = w * f32(p[0]) + out.x;
        out.z = w * f32(p[2]) + out.z;
        out.w = w * f32(p[3]) + out.w;
    }
    out.w = 1.0f;
    const f32 k = 1.0f / total;
    out.z = out.z * k;
    out.x = out.x * k;
    out.y = out.y * k;
    return out;
}

// @gow1 0005b4d8  the follow camera of a volume: the point kept on screen (the definition's view limits,
// as fractions of the half view), the pivot ahead of the camera at its old horizontal distance, the angles
// each axis takes (0: as turned, 1: the volume's, 2/3: from the target to the pivot, 4 and 0: the right
// stick), the distance (from the pivot's follow factor, capped), and the camera kept within the volume's
// pitch / yaw range; along the definition's curve (mode 3) the target is the curve's point and with 0x400
// the camera turns with the curve's tangent
void cam_mode_follow(CamMode* m) {
    engine::Camera* vol = m->volume.get();
    const engine::CameraParams& p = cam_params(vol);
    CamLook& L = m->look;
    const engine::Mat4& X = m->xform;

    f32 hd = f32(L.dist) * (cosd(L.tyaw) * cosd(L.tpitch));   // the old horizontal distance
    L.roll = 0.0f;
    {
        const V4 d = {f32(L.point[0]) - el(X, 12), f32(L.point[1]) - el(X, 13), f32(L.point[2]) - el(X, 14),
                      f32(L.point[3]) - el(X, 15)};
        const V4 c = {dot_row(d, X, 0), dot_row(d, X, 1), dot_row(d, X, 2), dot_row(d, X, 3)};
        L.dist = std::sqrt(c.z * c.z + (c.x * c.x + c.y * c.y));
        f32 ty, tp;
        cam_dir_angles(c, ty, tp);
        L.tyaw = ty;
        L.tpitch = tp;
    }

    // the point's limits on screen as angles
    const f32 half = f32(L.fov) * 0.5f;
    const f32 cs = math::sin_cos(half, 1);
    const f32 tn = math::sin_cos(half, 0) / cs;
    const f32 tv = tn * 0.75f;
    const f32 p_hi = math::atan_poly(tv * f32(p.range2_max)) / kPi * 180.0f;
    f32 p_lo = math::atan_poly(tv * f32(p.range2_min)) / kPi * 180.0f;
    const f32 y_hi = math::atan_poly(tn * f32(p.range3_min)) / kPi * -180.0f;
    f32 y_lo = math::atan_poly(tn * f32(p.range3_max)) / kPi * -180.0f;
    if (p_hi < p_lo) p_lo = p_hi;
    if (y_hi < y_lo) y_lo = y_hi;
    {
        const f32 tp = L.tpitch;
        bool out = p_lo > tp || !(p_hi >= tp);
        if (!out) {
            const f32 ty = L.tyaw;
            out = y_lo > ty || !(y_hi >= ty);
        }
        if (out) {
            const f32 ty = L.tyaw;
            L.tpitch = clamp_range(tp, p_lo, p_hi);
            L.tyaw = clamp_range(ty, y_lo, y_hi);
            cam_look_to_mat(&m->xform, &L);
        }
    }

    const s16 pm = s16(u16(p.pitch_mode));
    const u16 ym = p.yaw_mode;
    const bool any3 = pm == 3 || ym == 3;
    const bool any2 = pm == 2 || ym == 2;
    const bool any1 = pm == 1 || ym == 1;
    const bool any0 = pm == 0 || ym == 0;

    // the pivot: ahead of the camera at its horizontal distance
    const V4 r3 = row(X, 3);
    const f32 hd2 = f32(L.dist) * (cosd(L.tyaw) * cosd(L.tpitch));
    const V4 r1 = row(X, 1);
    const V4 r2 = row(X, 2);
    const V4 P = {r3.x - hd2 * r2.x, r3.y - hd2 * r2.y, r3.z - hd2 * r2.z, r3.w - hd2 * r2.w};
    const engine::Mat4& Vw = cam_node_world(vol);
    V4 T = row(Vw, 3);
    engine::CameraCurve* curve = m->curve.get();
    if (curve && any3) {
        if (u32(g_cam_curves_drawn)) engine::camera_curve_nop();
        const f32 t0 = m->curve_t;
        f32 t;
        if (t0 < 0.0f) {
            t = curve_search_first(vol, curve, P, r3, neg(r2), f32(m->blend) > 0.0f ? 1u : 0u, nullptr);
        } else {
            const f32 found = curve_search_near(t0, vol, curve, P, nullptr);
            const f32 delta = found - t0;
            const f32 ad = std::fabs(delta);
            const f32 total = curve->knots.get()[u32(curve->count) - 1];
            if ((u32(curve->_04) & 1) && !(total * 0.5f >= ad)) {
                // a looped curve the short way round
                const f32 step = (total - ad) * (1.0f - f32(p.damping));
                t = delta <= 0.0f ? t0 + step : t0 - step;
                if (t < 0.0f) t += total;
                if (t > total) t -= total;
            } else {
                t = delta * (1.0f - f32(p.damping)) + t0;
            }
        }
        m->curve_t = t;
        T = curve_point(curve, m->curve_t);
    }

    const bool limited = f32(p.yaw_range) < 180.0f || f32(p.pitch_range) < 90.0f;
    const V4 D = {P.x - T.x, P.y - T.y, P.z - T.z, P.w - T.w};
    const bool reset = ptr<u8>(u32(g_hero_cam))[0] != 0;
    const V4 Dn = f32(p.follow) < 0.0f ? neg(D) : D;
    f32 yaw_a = 0, pitch_a = 0, yaw_b = 0, pitch_b = 0, yaw_c = 0, pitch_c = 0;
    if (any2 || any3) cam_dir_angles_up(Dn, r1, yaw_a, pitch_a);   // from the target to the pivot
    if (any1 || limited || reset) cam_dir_angles_up(neg(row(Vw, 2)), row(Vw, 1), yaw_b, pitch_b);   // the volume
    if (any0) {
        if (!reset) {
            cam_dir_angles_up({P.x - r3.x, P.y - r3.y, P.z - r3.z, P.w - r3.w}, r1, yaw_c, pitch_c);   // as turned
        } else {
            yaw_c = yaw_b;
            pitch_c = pitch_b;
        }
    }
    if (pm == 1)
        L.pitch = pitch_b;
    else if (pm == 0)
        L.pitch = pitch_c;
    else if (pm == 2 || pm == 3)
        L.pitch = pitch_a;
    const s16 ys = s16(ym);
    if (ys == 1)
        L.yaw = yaw_b;
    else if (ys == 0)
        L.yaw = yaw_c;
    else if (ys == 2 || ys == 3)
        L.yaw = yaw_a;

    // the right stick on the free axes (the camera's +4 input mode: 0 zoom, 1 pitch, 2 both, 3 none)
    const bool pfree = pm == 0 || pm == 4;
    const bool yfree = ys == 0 || ys == 4;
    if (pfree || yfree) {
        f32 dp = 0.0f, dz = 0.0f, dy = 0.0f;
        const s16 input = s16(*ptr<be<u16>>(u32(g_hero_cam) + 4));
        if (input != 3) {
            const f32 frames = f32(g_0052b74c) * 60.0f;
            const f32 sx = *reinterpret_cast<be<f32>*>(g_006d0754 + 0x70);
            const f32 sy = *reinterpret_cast<be<f32>*>(g_006d0754 + 0x74);
            if (pfree) {
                if (input == 0) {
                    dz = frames * (sy * f32(g_cam_stick_zoom_speed));
                } else if (input == 2) {
                    dz = (sy * f32(g_cam_stick_zoom_speed)) * frames;
                    dp = frames * (sy * f32(g_cam_stick_pitch_speed));
                } else if (input == 1) {
                    dp = frames * (-sy * f32(g_cam_stick_pitch_speed));
                }
            } else {
                dz = frames * (sy * f32(g_cam_stick_zoom_speed));
            }
            if (yfree) dy = frames * (sx * f32(g_cam_stick_yaw_speed));
        }
        hd = hd + dz;
        L.pitch = dp + f32(L.pitch);
        L.yaw = dy + f32(L.yaw);
    }

    // the distance
    f32 dist = hd;
    if (any2) {
        const f32 len = std::sqrt(D.z * D.z + (D.x * D.x + D.y * D.y));
        f32 keep = len * (1.0f - f32(p.follow));
        if (!any3) keep = clamp_max_min(keep, f32(p.range0_max) * 16.0f, f32(p.range0_min) * 16.0f);
        dist = len - keep;
    } else if (any3) {
        const f32 len = std::sqrt(D.z * D.z + (D.x * D.x + D.y * D.y));
        dist = len - len * (1.0f - f32(p.follow));
    }
    if (f32(p.follow) < 0.0f) {
        const f32 lo = f32(p.range1_max) * -16.0f;
        if (!(dist > lo)) dist = lo;
        const f32 hi = f32(p.range1_min) * -16.0f;
        if (!(dist < hi)) dist = hi;
    } else {
        dist = clamp_max_min(dist, f32(p.range1_max) * 16.0f, f32(p.range1_min) * 16.0f);
    }
    dist = std::fabs(dist);

    if (!limited) {
        L.dist = dist / (cosd(L.tpitch) * cosd(L.tyaw));
        cam_look_to_mat(&m->xform, &L);
        return;
    }
    L.dist = dist;
    engine::Mat4 tmp;
    if (!(curve && any3 && (u32(p.flags) & 0x400))) {
        // within the volume's pitch / yaw range
        cam_look_to_mat(&tmp, &L);
        const f32 lo = pitch_b - f32(p.pitch_range), hi = pitch_b + f32(p.pitch_range);
        const f32 pc = clamp_range(L.pitch, lo, hi);
        const V4 keep = row(tmp, 3);
        const f32 yc = cam_angle_clamp(L.yaw, yaw_b - f32(p.yaw_range), yaw_b + f32(p.yaw_range));
        engine::mat_from_angles(rad(pc), rad(yc), 0.0f, &tmp);
        tmp.m[12] = keep.x;
        tmp.m[13] = keep.y;
        tmp.m[14] = keep.z;
        tmp.m[15] = keep.w;
        cam_look_from_mat(&tmp, &L);
        cam_look_to_mat(&m->xform, &L);
        return;
    }

    // along the curve: the range is taken in the frame of the curve's tangent
    const f32 t = m->curve_t;
    const f32 t2 = t + t;
    const f32 t3 = t * (t * 3.0f);
    const engine::Mat4& S = curve->segments.get()[curve_segment(curve, t)];
    const f32 zero = 0.0f;
    const f32 gx = el(S, 12) * zero + ((t3 * el(S, 0) + t2 * el(S, 4)) + el(S, 8));
    const f32 gy = el(S, 13) * zero + ((t3 * el(S, 1) + t2 * el(S, 5)) + el(S, 9));
    const f32 gz = el(S, 14) * zero + ((t3 * el(S, 2) + t2 * el(S, 6)) + el(S, 10));
    const f32 gw = el(S, 15) * zero + ((t3 * el(S, 3) + t2 * el(S, 7)) + el(S, 11));
    cam_look_to_mat(&tmp, &L);
    // n: the tangent, s: up x tangent, u: n x s (all normalized when not zero)
    f32 nx = gx, ny = gy, nz = gz;
    if (const f32 len = std::sqrt(gz * gz + (gx * gx + gy * gy)); len != zero) {
        const f32 k = 1.0f / len;
        nz = gz * k;
        nx = gx * k;
        ny = gy * k;
    }
    f32 sx = gz - gy * zero, sy = gx * zero - gz * zero, sz = gy * zero - gx;
    if (const f32 len = std::sqrt(sz * sz + (sx * sx + sy * sy)); len != zero) {
        const f32 k = 1.0f / len;
        sz = sz * k;
        sx = sx * k;
        sy = sy * k;
    }
    f32 uy = sx * nz - sz * nx, ux = sz * ny - sy * nz, uz = sy * nx - sx * ny;
    if (const f32 len = std::sqrt(uz * uz + (ux * ux + uy * uy)); len != zero) {
        const f32 k = 1.0f / len;
        uz = uz * k;
        ux = ux * k;
        uy = uy * k;
    }
    const f32 fx = -el(tmp, 8), fy = -el(tmp, 9), fz = -el(tmp, 10), fw = -el(tmp, 11);
    const V4 a = {(fz * sz + (fx * sx + fy * sy)) + fw * zero, fw * zero + (fz * uz + (fx * ux + fy * uy)),
                  gw * fw + (fz * nz + (fx * nx + fy * ny)), fw + (fz * zero + (fx * zero + fy * zero))};
    f32 yaw_s, pitch_s;
    cam_dir_angles(a, yaw_s, pitch_s);
    const f32 lo = pitch_b - f32(p.pitch_range), hi = pitch_b + f32(p.pitch_range);
    f32 pc = pitch_s;
    if (!(lo < pc)) pc = lo;
    if (!(pc < hi)) pc = hi;
    const f32 yc = cam_angle_clamp(yaw_s, yaw_b - f32(p.yaw_range), yaw_b + f32(p.yaw_range));
    V4 dir;
    cam_angles_dir(yc, pc, &dir);
    const f32 bx = -dir.x, by = -dir.y, bz = -dir.z, bw = -dir.w;
    // back to the world: the camera's new z row, then x = up x z, y = z x x
    const f32 wx = (bz * nx + (bx * sx + by * ux)) + bw * zero;
    const f32 wy = bw * zero + (bz * ny + (bx * sy + by * uy));
    const f32 wz = bw * zero + (bz * nz + (bx * sz + by * uz));
    const f32 ww = bw + (gw * bz + (bx * zero + by * zero));
    f32 r0x = wz - wy * zero, r0y = wx * zero - wz * zero, r0z = wy * zero - wx;
    if (const f32 len = std::sqrt(r0z * r0z + (r0x * r0x + r0y * r0y)); len != zero) {
        const f32 k = 1.0f / len;
        r0z = r0z * k;
        r0x = r0x * k;
        r0y = r0y * k;
    }
    tmp.m[8] = wx;
    tmp.m[9] = wy;
    tmp.m[10] = wz;
    tmp.m[11] = ww;
    tmp.m[0] = r0x;
    tmp.m[1] = r0y;
    tmp.m[2] = r0z;
    tmp.m[3] = 0.0f;
    tmp.m[4] = r0z * wy - r0y * wz;
    tmp.m[5] = r0x * wz - r0z * wx;
    tmp.m[6] = r0y * wx - r0x * wy;
    tmp.m[7] = 0.0f;
    cam_look_from_mat(&tmp, &L);
    cam_look_to_mat(&m->xform, &L);
}

// @gow1 0005c914  a camera mode's frame: the point looked at (the volume's fixed point, or the hero's
// target point with the jump follow), then the camera itself ("AresCamera1"'s own mode, the follow camera,
// or a fixed volume's matrix looking at the point; with `keep` and the definition's 0x2000 the camera is not
// moved), its reach (the distance to the point / 16 by the blend factor, capped at 100), and the look kept
// as the frame's last
void cam_mode_frame(CamMode* m, u32 keep) {
    if (engine::Camera* vol = m->volume.get()) {
        const engine::CameraParams* p = &cam_params(vol);
        const u32 flags = p->flags;
        if (!(flags & 0x100) && (flags & 0x40000)) {
            // a fixed point in the volume's space
            const engine::Mat4& w = cam_node_world(vol);
            const f32 ox = f32(p->offset[0]) * 16.0f, oy = f32(p->offset[1]) * 16.0f, oz = f32(p->offset[2]) * 16.0f;
            for (int c = 0; c < 4; ++c)
                m->look.point[c] = oz * el(w, 8 + c) + (ox * el(w, c) + oy * el(w, 4 + c)) + el(w, 12 + c);
        } else {
            const V4 prev = {m->look.point[0], m->look.point[1], m->look.point[2], m->look.point[3]};
            V4 pt = cam_targets_point(m, flags);
            for (int c = 0; c < 4; ++c) m->look.point[c] = (&pt.x)[c];
            const u32 f2 = p->flags;
            if (f2 & 0x4800) {
                const V4 cur = {m->look.point[0], m->look.point[1], m->look.point[2], m->look.point[3]};
                pt = cam_jump_follow(m, cur, prev, f2);
                for (int c = 0; c < 4; ++c) m->look.point[c] = (&pt.x)[c];
            }
        }
        vol = m->volume.get();
        if (!keep || !(u32(cam_params(vol).flags) & 0x2000)) {
            m->look.fov = f32(vol->fov);
            const engine::CameraDef* def = static_cast<const engine::CameraDef*>(vol->def.get());
            if (std::strcmp(def->name + 4, g_ares_camera[0].get()) == 0) {
                ares_cam_frame(m);
            } else if (u32(def->params.flags) & 0x100) {
                cam_mode_follow(m);
            } else {
                m->xform = cam_node_world(vol);
                cam_look_from_mat(&m->xform, &m->look);
            }
        }
        const engine::CameraParams& q = cam_params(m->volume.get());
        const u32 f3 = q.flags;
        const f32 k = (f3 & 0x100000) ? f32(q.dist_blend) : f32(g_cam_reach_blend);
        const f32 dy = el(m->xform, 13) - f32(m->look.point[1]);
        const f32 dx = el(m->xform, 12) - f32(m->look.point[0]);
        const f32 dz = el(m->xform, 14) - f32(m->look.point[2]);
        f32 reach = std::sqrt(dz * dz + (dx * dx + dy * dy)) * (1.0f - k) * 0.0625f;
        const f32 cap = g_cam_reach_cap;
        if (!(f3 & 0x80000) && !(reach < cap)) reach = cap;
        m->look.reach = reach;
    }
    std::memcpy(&m->last, &m->look, sizeof m->last);
}

// @gow1 0005ae70  the cubic Hermite from (a, da) to (b, db) at t: the value and its derivative
void cam_hermite(f32 a, f32 da, f32 b, f32 db, f32 t, be<f32>* value, be<f32>* slope) {
    const f32 t2 = t * t, t3 = t * t2;
    const f32 h_a = std::fmaf(t2, -3.0f, t3 + t3);                    // 2t3 - 3t2
    const f32 h_b = std::fmaf(t3, -2.0f, t2 * 3.0f);                  // -2t3 + 3t2
    const f32 h_da = t + std::fmaf(t2, -2.0f, t3);                    // t3 - 2t2 + t
    const f32 h_db = t3 - t2;
    const f32 d_ab = std::fmaf(a, std::fmaf(t2, 6.0f, t * -6.0f), b * std::fmaf(t2, -6.0f, t * 6.0f));
    const f32 d_da = std::fmaf(t, -4.0f, t2 * 3.0f) + 1.0f;           // 3t2 - 4t + 1
    const f32 d_db = std::fmaf(t, -2.0f, t2 * 3.0f);                  // 3t2 - 2t
    const f32 v = std::fmaf(h_db, db, std::fmaf(h_da, da, std::fmaf(h_b, b, std::fmaf(h_a, a, a))));
    *value = v;
    *slope = std::fmaf(db, d_db, std::fmaf(da, d_da, d_ab));
}

// @gow1 0005af10  out = the blend at t from mode a to mode b: every float of the look follows a Hermite
// from a's to b's (each one's slope its last-frame change over the frame step), out's last frame put one
// step back along the slope; the yaw again, wrapped to +-180 (its slopes unscaled, as on the PS3)
void cam_mode_blend(f32 t, CamMode* a, CamMode* b, CamMode* out) {
    const f32 step = g_0052b750;
    const f32 inv = 1.0f / step;
    auto* la = reinterpret_cast<be<f32>*>(&a->look);
    auto* pa = reinterpret_cast<be<f32>*>(&a->last);
    auto* lb = reinterpret_cast<be<f32>*>(&b->look);
    auto* pb = reinterpret_cast<be<f32>*>(&b->last);
    auto* lo = reinterpret_cast<be<f32>*>(&out->look);
    auto* po = reinterpret_cast<be<f32>*>(&out->last);
    f32 ya = a->look.yaw, yb = b->look.yaw;
    f32 sa = f32(a->last.yaw) - ya, sb = f32(b->last.yaw) - yb;
    for (int i = 0; i < 32; ++i) {
        cam_hermite(la[i], inv * (f32(pa[i]) - f32(la[i])), lb[i], inv * (f32(pb[i]) - f32(lb[i])), t, &lo[i], &po[i]);
        po[i] = f32(lo[i]) - step * f32(po[i]);
    }
    const f32 d = yb - ya;
    if (d > 180.0f) yb -= 360.0f;
    else if (d < -180.0f) yb += 360.0f;
    if (sa > 180.0f) sa -= 360.0f;
    else if (sa < -180.0f) sa += 360.0f;
    if (sb > 180.0f) sb -= 360.0f;
    else if (sb < -180.0f) sb += 360.0f;
    be<f32> v, dv;
    cam_hermite(ya, sa, yb, sb, t, &v, &dv);
    f32 y = v;
    if (y > 180.0f) y -= 360.0f;
    else if (y < -180.0f) y += 360.0f;
    out->last._78 = 1.0f;
    out->look.yaw = y;
    out->last.yaw = y - step * f32(dv);
}

}  // namespace gowc::game
