// SuperMedo God of War Collection PC - decompiled GOW1: SCR_GhostTrail (the address
// range sits between A's game_templates.cpp and actor.cpp).
//
// A ghost trail bends a model's chain of joints along the path a head joint (the script's +0x46) took:
// every 8 units the head moves, its position and rotation are pushed onto a list (one point per 8 units of
// the chain's length, plus 3), and each frame the flagged (0x20) child joints of the head are put on that
// path at their distance down the chain (a Catmull-Rom spline through the points, the matching spline of
// the rotations), as local matrices under the head. Raise the Dead's soldiers trail like this.
#include "gow1/core/quat.h"
#include "gow1/engine/c4_object.h"
#include "gow1/game/ghost_trail.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "gow1/rope/float_skiplist.h"

#include <cmath>

namespace gowc::game {

using engine::C4Obj;
using engine::Instance;
using engine::Mat4;
using engine::Model;

namespace {

constexpr f32 kStep = 8.0f;   // the path's spacing

Model* trail_model(GhostTrail* g) {
    Model* m = g->instance->model.get();
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    return m;
}

be<f32>* rot(GhostTrail* g, s32 i) { return g->rots.get() + 4 * i; }
be<f32>* point(GhostTrail* g, s32 i) { return g->points.get() + 4 * i; }

// the rotation matrix of the quaternion q (x, y, z, w) with the position row p
void quat_pos_matrix(Mat4* out, const be<f32>* q, const f32 p[4]) {
    const f32 x = q[0], y = q[1], z = q[2], w = q[3];
    const f32 x2 = x + x, y2 = y + y, z2 = z + z;
    const f32 xx = x2 * x, yy = y2 * y, zz = z2 * z;
    const f32 zw = z2 * w, zx = z2 * x, xw = x2 * w, zy = z2 * y, yw = y2 * w, yx = y2 * x;
    out->m[0] = 1.0f - (zz + yy);
    out->m[1] = zw + yx;
    out->m[2] = zx - yw;
    out->m[3] = 0.0f;
    out->m[4] = yx - zw;
    out->m[5] = 1.0f - (zz + xx);
    out->m[6] = zy + xw;
    out->m[7] = 0.0f;
    out->m[8] = zx + yw;
    out->m[9] = zy - xw;
    out->m[10] = 1.0f - (yy + xx);
    out->m[11] = 0.0f;
    out->m[12] = p[0];
    out->m[13] = p[1];
    out->m[14] = p[2];
    out->m[15] = p[3];
}

f32 catmull(f32 t, f32 t2, f32 t3, f32 a, f32 b, f32 c, f32 d) {
    const f32 k1 = std::fma(t, -a + c, b + b);
    const f32 k2 = std::fma(c, 4.0f, (a + a) - b * 5.0f) - d;
    const f32 k3 = d + (std::fma(b, 3.0f, -a) - c * 3.0f);
    return std::fma(t3, k3, std::fma(t2, k2, k1)) * 0.5f;
}
}  // namespace

// The Catmull-Rom point at t (0..1) between b and c, a and d the points either side.
// @gow1 0006496c @gow2 0010c244
void trail_catmull(f32 out[4], f32 t, const be<f32>* a, const be<f32>* b, const be<f32>* c, const be<f32>* d) {
    const f32 t2 = t * t;
    const f32 t3 = t * t2;
    for (int k = 0; k < 4; ++k) out[k] = catmull(t, t2, t3, a[k], b[k], c[k], d[k]);
}

// The same spline for rotations: the Barry-Goldman pyramid of slerps (t + 1, t, t - 1; then (t + 1) / 2,
// t / 2; then t).
// @gow1 00064b5c
be<f32>* trail_quat_spline(be<f32>* out, f32 t, const be<f32>* q0, const be<f32>* q1, const be<f32>* q2,
                           const be<f32>* q3) {
    be<f32> a1[4], a2[4], a3[4], b1[4], b2[4];
    math::quat_slerp(t + 1.0f, 0.0f, a1, q0, q1);
    math::quat_slerp(t, 0.0f, a2, q1, q2);
    math::quat_slerp(t - 1.0f, 0.0f, a3, q2, q3);
    math::quat_slerp((t + 1.0f) * 0.5f, 0.0f, b1, a1, a2);
    math::quat_slerp(t * 0.5f, 0.0f, b2, a2, a3);
    math::quat_slerp(t, 0.0f, out, b1, b2);
    return out;
}

// The state's arrays.
// @gow1 00064e60 @gow1 00064eac @gow2 0010c764 @gow2 0010c718
void ghost_trail_dtor(GhostTrail* g) {
    mem::free(g->points.get());
    mem::free(g->rots.get());
    mem::free(g->segs.get());
}

// Every point of the path at the head joint as it is now.
// @gow1 00064ef8 @gow2 0010c7b0
void ghost_trail_reset(GhostTrail* g) {
    Model* m = trail_model(g);
    const Mat4& j = m->world_joints.get()[s32(g->joint)];
    be<f32> q[4];
    math::mat3_to_quat(q, j.m);
    const f32 x = j.m[12], y = j.m[13], z = j.m[14], w = j.m[15];
    for (s32 i = 0; i < s32(g->count); ++i) {
        be<f32>* r = rot(g, i);
        r[0] = q[0];
        r[1] = q[1];
        r[2] = q[2];
        r[3] = q[3];
        be<f32>* p = point(g, i);
        p[0] = x;
        p[1] = y;
        p[2] = z;
        p[3] = w;
    }
}

// (C4Obj::enter) the level entered: the path starts over at the head
// @gow1 0006510c
void ghost_trail_enter(C4Obj* o) { ghost_trail_reset(static_cast<GhostTrail*>(o->type_state.get())); }

// The chain: the head's children flagged 0x20, farthest from the head first (a skip list keyed by the
// negated distance), each with its distance from the one before; returns their sum.
// @gow1 00065114 @gow2 0010c9cc
f32 ghost_trail_measure(GhostTrail* g) {
    Model* m = trail_model(g);
    const engine::JointDef* jd = m->joints.get();
    Mat4* local = m->local_joints.get();
    const Mat4& head = m->world_joints.get()[s32(g->joint)];
    const f32 bx = head.m[12], by = head.m[13], bz = head.m[14];
    rope::FloatSkipList list{};
    rope::float_skiplist_init(&list, 1);
    s32 count = 0;
    for (s16 c = jd[s32(g->joint)].child; c != -1; c = jd[c].sibling) {
        if (!(u32(jd[c].flags) & 0x20)) continue;
        ++count;
        m = trail_model(g);
        const Mat4& wj = m->world_joints.get()[c];
        const f32 dy = wj.m[13] - by, dx = wj.m[12] - bx, dz = wj.m[14] - bz;
        const be<f32> key = -std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
        rope::float_skiplist_insert(&list, &key, &local[c]);
    }
    g->seg_count = count;
    g->segs = static_cast<TrailSeg*>(mem::heap_alloc(mem::heap_current(), u32(count * 8) & ~7u, 16));
    f32 total = 0.0f;
    if (list.head) {
        f32 px = bx, py = by, pz = bz;
        s32 i = 0;
        for (rope::FloatSkipNode* n = list.head->next[0].get(); n; n = n->next[0].get(), ++i) {
            TrailSeg& s = g->segs.get()[i];
            void* v = n->value.get();
            s.joint = static_cast<Mat4*>(v);
            m = trail_model(g);
            const Mat4& wj = m->world_joints.get()[(addr_of(v) - addr_of(local)) >> 6];
            const f32 x = wj.m[12], y = wj.m[13], z = wj.m[14];
            const f32 dy = y - py, dx = x - px, dz = z - pz;
            px = x;
            py = y;
            pz = z;
            const f32 d = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
            s.len = d;
            total += d;
        }
        if (list.head) rope::float_skiplist_free(&list);
    }
    return total;
}

// SCR_GhostTrail's state: the script's owner and head joint, the chain measured, the path made (one point
// per 8 units, plus 3) and reset; the script's enter callback restarts it.
// @gow1 000655e0 @gow1 000656b4
void ghost_trail_construct(GhostTrail* g, C4Obj* o) {
    g->instance = o->owner.get();
    g->joint = s32(u16(o->_46));
    const f32 len = ghost_trail_measure(g);
    g->length = len;
    const s32 n = s32(len * 0.125f) + 3;
    g->count = n;
    g->rots = static_cast<be<f32>*>(mem::heap_alloc(mem::heap_current(), u32(n) << 4, 16));
    g->points = static_cast<be<f32>*>(mem::heap_alloc(mem::heap_current(), (u32(s32(g->count)) << 4) & ~0xfu, 16));
    g->on = 1;
    ghost_trail_reset(g);
    o->enter = reinterpret_cast<void*>(ghost_trail_enter);
}

// The matrix at distance s down the path: before the newest point (s < 0) between the head and that point,
// else on the splines at s / 8 (the first stretch extrapolated back from the second).
// @gow1 00065788
Mat4* ghost_trail_sample(Mat4* out, GhostTrail* g, f32 s, const Mat4* head) {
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
        math::quat_slerp(t, 0.0f, qs, rot(g, 0), q);
        quat_pos_matrix(out, qs, p);
        return out;
    }
    s32 i = s32(s * 0.125f);
    f32 base;
    if (i <= 0) {
        i = 1;
        base = kStep;
    } else {
        base = f32(i) * kStep;
    }
    const f32 t = (s - base) * 0.125f;
    f32 p[4];
    trail_catmull(p, t, point(g, i - 1), point(g, i), point(g, i + 1), point(g, i + 2));
    be<f32> q[4];
    trail_quat_spline(q, t, rot(g, i - 1), rot(g, i), rot(g, i + 1), rot(g, i + 2));
    quat_pos_matrix(out, q, p);
    return out;
}

// The frame: for every 8 units the head joint moved since the newest point a new point (and rotation) is
// pushed; then each chain joint's local matrix (under the head) is set from the path at its distance, and
// the model's world matrices are made stale.
// @gow1 00065d28
void ghost_trail_update(GhostTrail* g) {
    Model* m = trail_model(g);
    Mat4 w;
    engine::mat4_orthonormalize(&w, &m->world_joints.get()[s32(g->joint)]);
    Mat4 inv;
    render::mat4_inverse_rigid(&inv, &w);
    f32 d;
    {
        const be<f32>* p0 = point(g, 0);
        const f32 dy = w.m[13] - p0[1], dx = w.m[12] - p0[0], dz = w.m[14] - p0[2];
        d = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
    }
    while (d > kStep) {
        const f32 t = kStep / d;
        const f32 u = 1.0f - t;
        be<f32> q[4];
        math::mat3_to_quat(q, w.m);
        const be<f32>* p0 = point(g, 0);
        const f32 ox = p0[0], oy = p0[1], oz = p0[2], ow = p0[3];
        be<f32> qs[4];
        math::quat_slerp(t, 0.0f, qs, rot(g, 0), q);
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
        d -= kStep;
    }
    const s32 n = g->seg_count;
    if (n > 0) {
        f32 s = -d;
        for (s32 i = 0; i < n; ++i) {
            TrailSeg& sg = g->segs.get()[i];
            s += sg.len;
            Mat4 at;
            ghost_trail_sample(&at, g, s, &w);
            Mat4 loc;
            render::mat4_mul(&loc, &at, &inv);
            *sg.joint.get() = loc;
        }
    }
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    m->stamp = 0;
}

// The frame, then the owner's class 15 child (its glow) gets 1.5 times the chain's length.
// @gow1 000661f8
void ghost_trail_frame(void* state) {
    auto* g = static_cast<GhostTrail*>(state);
    ghost_trail_update(g);
    void* link = g->instance->children[engine::child_slot(15)].get();
    // NB the PS3 writes through a null object (address 0x128) when there is no class 15 child
    if (!link) return;
    engine::Obj* glow = engine::obj_from_link(link);
    *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(glow) + 0x128) = f32(g->length) * 1.5f;
}

// @gow1 00066268 @gow2 0010dc8c  the frame while the state is on (GOW2: its own frame, src/gow2/game/ghost_trail2.cpp)
void ghost_trail_run_state(GhostTrail* g) {
    if (u32(g->on) == 0) return;
#if GOWC_GAME == 2
    ghost_trail_frame2(g);
#else
    ghost_trail_frame(g);
#endif
}

// @gow1 003555c0  (C4Obj::run)
void scr_ghost_trail_run(C4Obj* o) { ghost_trail_run_state(static_cast<GhostTrail*>(o->type_state.get())); }

// @gow1 00355208  (C4Obj::release) the state destroyed
void scr_ghost_trail_release(C4Obj* o) {
    if (auto* g = static_cast<GhostTrail*>(o->type_state.get())) {
        ghost_trail_dtor(g);
        mem::free_checked(g);
    }
    o->type_state = nullptr;
}

// @gow1 003555cc  SCR_GhostTrail's first run: the state made, the release set, and (when the object runs:
// active and its owner not off) the run set and done now unless delayed
void scr_ghost_trail_first_run(C4Obj* o) {
    if (!o->type_state) {
        auto* g = static_cast<GhostTrail*>(mem::alloc(sizeof(GhostTrail)));
        ghost_trail_construct(g, o);
        o->type_state = g;
    }
    o->release = scr_ghost_trail_release;
    if (!(u16(o->state) & 4)) return;
    if (Instance* owner = o->owner.get(); owner && (u16(owner->state) & 1)) return;
    o->run = scr_ghost_trail_run;
    if (s16(o->delay) < 0) return;
    ghost_trail_run_state(static_cast<GhostTrail*>(o->type_state.get()));
}

}  // namespace gowc::game
