// SuperMedo God of War Collection PC - decompiled GOW2: SCR_GhostTrail. GOW1's is
// src/gow1/game/ghost_trail_b.cpp; the state (ghost_trail.h), the spline, the reset and the chain's measure are
// shared (and the run state, which calls GOW2's frame here). GOW2 differs in two ways:
//   - the script object's layout: the head joint is +0x2e, the enter callback +0x38, the run +0x3c, the release
//     +0x48 and the state +0x50 (GOW1 +0x46, +0x34, +0x2c, +0x30, +0x4c);
//   - the trail follows a scaled head: the scale is the length of the head joint's first row; the path's spacing
//     (8), the chain's distances and the rotation rows of the sampled matrices are all multiplied by it, and the
//     local matrices are made under the inverse of the head's own (not orthonormalized) matrix.
// GOW2's slerp (math::quat_slerp2) flips its second quaternion in place, so the code hands it copies.
#include <cmath>

#include "gow1/core/quat.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/game/ghost_trail.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"

namespace gowc::engine { struct C4Obj; }
namespace gowc::math {
void quat_slerp2(f32 t, f32 spins, be<f32>* out, const be<f32>* a, be<f32>* b);   // 0x2b77e0 (core/quat.cpp)
}

namespace gowc::game {

using engine::Mat4;
using engine::Model;

namespace {

template <class T> T& fld(u8* p, u32 off) { return *reinterpret_cast<T*>(p + off); }

GhostTrail* state_of(u8* o) { return ptr<GhostTrail>(u32(fld<be<u32>>(o, 0x50))); }

Model* trail_model(GhostTrail* g) {
    Model* m = g->instance->model.get();
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    return m;
}

be<f32>* rot(GhostTrail* g, s32 i) { return g->rots.get() + 4 * i; }
be<f32>* point(GhostTrail* g, s32 i) { return g->points.get() + 4 * i; }

// GOW2's slerp on a copy of b
void slerp(f32 t, be<f32>* out, const be<f32>* a, const be<f32>* b) {
    be<f32> bc[4] = {b[0], b[1], b[2], b[3]};
    math::quat_slerp2(t, 0.0f, out, a, bc);
}

// the rotation matrix of the quaternion q (x, y, z, w) times `scale`, the rows' fourth words scale * 0, with the
// position row p
void quat_pos_matrix_scaled(Mat4* out, const be<f32>* q, const f32 p[4], f32 scale) {
    const f32 x = q[0], y = q[1], z = q[2], w = q[3];
    const f32 x2 = x + x, y2 = y + y, z2 = z + z;
    const f32 xx = x2 * x, yy = y2 * y, zz = z2 * z;
    const f32 zw = z2 * w, zx = z2 * x, xw = x2 * w, zy = z2 * y, yw = y2 * w, yx = y2 * x;
    const f32 zero = scale * 0.0f;
    out->m[12] = p[0];
    out->m[13] = p[1];
    out->m[15] = p[3];
    out->m[14] = p[2];
    out->m[3] = zero;
    out->m[7] = zero;
    out->m[11] = zero;
    out->m[9] = (zy - xw) * scale;
    out->m[8] = (zx + yw) * scale;
    out->m[4] = (yx - zw) * scale;
    out->m[6] = (zy + xw) * scale;
    out->m[1] = (zw + yx) * scale;
    out->m[2] = (zx - yw) * scale;
    out->m[0] = (1.0f - (zz + yy)) * scale;
    out->m[10] = (1.0f - (yy + xx)) * scale;
    out->m[5] = (1.0f - (zz + xx)) * scale;
}

}  // namespace

// The rotation spline (GOW1 trail_quat_spline 0x64b5c): the Barry-Goldman pyramid of slerps (t + 1, t, t - 1; then
// (t + 1) / 2, t / 2; then t), each slerp on copies.
// @gow2 0010c434
be<f32>* trail_quat_spline2(be<f32>* out, f32 t, const be<f32>* q0, const be<f32>* q1, const be<f32>* q2,
                            const be<f32>* q3) {
    be<f32> a1[4], a2[4], a3[4], b1[4], b2[4];
    const f32 t1 = t + 1.0f;
    slerp(t1, a1, q0, q1);
    slerp(t, a2, q1, q2);
    slerp(t - 1.0f, a3, q2, q3);
    slerp(t1 * 0.5f, b1, a1, a2);
    slerp(t * 0.5f, b2, a2, a3);
    slerp(t, out, b1, b2);
    return out;
}

// (C4Obj::enter, +0x38) the level entered: the path starts over at the head
// @gow2 0010c9c4
void ghost_trail_enter2(u8* o) { ghost_trail_reset(state_of(o)); }

// SCR_GhostTrail's state (GOW1 ghost_trail_construct 0x655e0): as GOW1, with the head joint from +0x2e and the
// enter callback at +0x38.
// @gow2 0010cf6c @gow2 0010ce98
void ghost_trail_construct2(GhostTrail* g, u8* o) {
    g->instance = ptr<engine::Instance>(u32(fld<be<u32>>(o, 0x18)));
    g->joint = s32(u16(fld<be<u16>>(o, 0x2e)));
    const f32 len = ghost_trail_measure(g);
    g->length = len;
    const s32 n = s32(len * 0.125f) + 3;
    g->count = n;
    g->rots = static_cast<be<f32>*>(mem::heap_alloc(mem::heap_current(), u32(n) << 4, 16));
    g->points = static_cast<be<f32>*>(mem::heap_alloc(mem::heap_current(), (u32(s32(g->count)) << 4) & ~0xfu, 16));
    g->on = 1;
    ghost_trail_reset(g);
    fld<bfn<void(u8*)>>(o, 0x38) = ghost_trail_enter2;
}

// The matrix at distance s down the path for a head of size `scale` (GOW1 ghost_trail_sample 0x65788): before the
// newest point (s < 0) between the head and that point, else on the splines at s / (8 * scale) (the first stretch
// extrapolated back from the second); the rotation rows scaled.
// @gow2 0010d040
Mat4* ghost_trail_sample2(Mat4* out, GhostTrail* g, f32 s, f32 scale, const Mat4* head) {
    if (s < 0.0f) {
        const f32 r = -s;
        be<f32> q[4];
        math::mat3_to_quat(q, head->m);
        const be<f32>* p0 = point(g, 0);
        const f32 hx = head->m[12], hy = head->m[13], hz = head->m[14], hw = head->m[15];
        const f32 x0 = p0[0], y0 = p0[1], z0 = p0[2], w0 = p0[3];
        const f32 dy = y0 - hy, dx = x0 - hx, dz = z0 - hz;
        const f32 t = r / std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
        const f32 u = 1.0f - t;
        const f32 p[4] = {std::fma(u, x0, hx * t), std::fma(u, y0, hy * t), std::fma(u, z0, hz * t),
                          std::fma(u, w0, t * hw)};
        be<f32> qs[4];
        slerp(t, qs, rot(g, 0), q);
        quat_pos_matrix_scaled(out, qs, p, scale);
        return out;
    }
    const f32 step = scale * 8.0f;
    s32 i = s32(s / step);
    if (i <= 0) i = 1;
    const f32 t = (s - step * f32(i)) / step;
    f32 p[4];
    trail_catmull(p, t, point(g, i - 1), point(g, i), point(g, i + 1), point(g, i + 2));
    be<f32> q[4];
    trail_quat_spline2(q, t, rot(g, i - 1), rot(g, i), rot(g, i + 1), rot(g, i + 2));
    quat_pos_matrix_scaled(out, q, p, scale);
    return out;
}

// The frame (GOW1 ghost_trail_update 0x65d28): the head's scale is the length of its first row; for every 8 * scale
// units the head moved since the newest point a new point (and rotation) is pushed; then each chain joint's local
// matrix (under the inverse of the head's matrix) is set from the path at its scaled distance, and the model's world
// matrices are made stale.
// @gow2 0010d628
void ghost_trail_update2(GhostTrail* g) {
    Model* m = trail_model(g);
    Mat4 w = m->world_joints.get()[s32(g->joint)];
    const f32 scale = std::sqrt(std::fma(f32(w.m[2]), f32(w.m[2]), std::fma(f32(w.m[0]), f32(w.m[0]), f32(w.m[1]) * f32(w.m[1]))));
    Mat4 inv;
    render::mat4_inverse_affine(&inv, &w);
    {
        Mat4 o;
        engine::mat4_orthonormalize(&o, &w);
        w = o;
    }
    const f32 step = scale * 8.0f;
    f32 d;
    {
        const be<f32>* p0 = point(g, 0);
        const f32 dy = w.m[13] - p0[1], dx = w.m[12] - p0[0], dz = w.m[14] - p0[2];
        d = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
    }
    while (d > step) {
        const f32 t = step / d;
        be<f32> q[4];
        math::mat3_to_quat(q, w.m);
        const be<f32>* p0 = point(g, 0);
        const f32 ox = p0[0], oy = p0[1], oz = p0[2], ow = p0[3];
        const f32 u = 1.0f - t;
        be<f32> qs[4];
        slerp(t, qs, rot(g, 0), q);
        for (s32 i = s32(g->count) - 1; i >= 1; --i) {
            for (int k = 0; k < 4; ++k) rot(g, i)[k] = f32(rot(g, i - 1)[k]);
            for (int k = 0; k < 4; ++k) point(g, i)[k] = f32(point(g, i - 1)[k]);
        }
        for (int k = 0; k < 4; ++k) rot(g, 0)[k] = f32(qs[k]);
        be<f32>* p = point(g, 0);
        p[0] = std::fma(u, ox, t * f32(w.m[12]));
        p[1] = std::fma(u, oy, t * f32(w.m[13]));
        p[2] = std::fma(u, oz, t * f32(w.m[14]));
        p[3] = std::fma(u, ow, t * f32(w.m[15]));
        d -= step;
    }
    const s32 n = g->seg_count;
    if (n > 0) {
        f32 s = -d;
        for (s32 i = 0; i < n; ++i) {
            TrailSeg& sg = g->segs.get()[i];
            s = std::fma(scale, f32(sg.len), s);
            Mat4 at;
            ghost_trail_sample2(&at, g, s, scale, &w);
            Mat4 loc;
            render::mat4_mul(&loc, &at, &inv);
            *sg.joint.get() = loc;
        }
    }
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    m->stamp = 0;
}

// The frame, then the owner's class 15 child (its glow) gets 1.5 times the chain's length at +0x12c (GOW1 +0x128).
// @gow2 0010dc1c
void ghost_trail_frame2(GhostTrail* g) {
    ghost_trail_update2(g);
    void* link = g->instance->children[engine::child_slot(15)].get();
    // NB the PS3 writes through a null object (address 0x12c) when there is no class 15 child
    if (!link) return;
    u8* glow = reinterpret_cast<u8*>(engine::obj_from_link(link));
    *reinterpret_cast<be<f32>*>(glow + 0x12c) = f32(g->length) * 1.5f;
}

// @gow2 003b5954  (+0x3c, the run)
void scr_ghost_trail_run2(u8* o) { ghost_trail_run_state(state_of(o)); }

// @gow2 003b559c  (+0x48, the release) the state destroyed
void scr_ghost_trail_release2(u8* o) {
    if (GhostTrail* g = state_of(o)) {
        ghost_trail_dtor(g);
        mem::free_checked(g);
    }
    fld<be<u32>>(o, 0x50) = 0u;
}

// @gow2 003b5960  SCR_GhostTrail's first run (GOW1 0x3555cc): the state made, the release set, and (when the object
// runs: active and its owner not off) the run set and done now unless delayed
void scr_ghost_trail_first_run2(engine::C4Obj* obj) {
    u8* o = reinterpret_cast<u8*>(obj);
    if (u32(fld<be<u32>>(o, 0x50)) == 0) {
        auto* g = static_cast<GhostTrail*>(mem::alloc(sizeof(GhostTrail)));
        ghost_trail_construct2(g, o);
        fld<be<u32>>(o, 0x50) = addr_of(g);
    }
    fld<bfn<void(u8*)>>(o, 0x48) = scr_ghost_trail_release2;
    if (!(u16(fld<be<u16>>(o, 4)) & 4)) return;
    if (const u32 owner = fld<be<u32>>(o, 0x18); owner != 0 && (u16(*ptr<be<u16>>(owner + 4)) & 1)) return;
    fld<bfn<void(u8*)>>(o, 0x3c) = scr_ghost_trail_run2;
    if (s16(u16(fld<be<u16>>(o, 0x2a))) < 0) return;
    ghost_trail_run_state(state_of(o));
}

}  // namespace gowc::game
