// SuperMedo God of War Collection PC - decompiled GOW2: the skinned rope's simulation step (GOW1 rope_step 0x7e4c4,
// src/gow1/rope/rope.cpp). The GOW2 rope keeps GOW1's layout up to +0x2ac, but its tweaks pointer is at +0x2b8 (one
// word more before it) and the tweak block has no template-instance header: GOW1's RopeTweaks fields sit 0x14 lower
// (+0x00 segment mass, +0x04 / +0x08 spring k / d, +0x0c / +0x10 the next-but-one spring, +0x14 / +0x18 the brace,
// +0x1c global damping, +0x20 gravity). GOW2's skinned rope class (construct 0x1323ec, vt 0x512c50,
// slot 2 rope_skinned_update2 -> rope_simulate2) and SCR_RopeSkinned are below, with GOW2 build copies of the rope
// primitives (rope.cpp is not shared with gow2). Also here: the bounding sphere (0x131ad8) and
// the points' set-up (0x131ee4). GOW2's script words (RopeScript) sit 0x14 later: +0x18 the length, +0x20 pinned,
// +0x2c the pin.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/rope/rope.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/render/view.h"
#include "gow1/rope/float_skiplist.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/engine/object.h"
#include "gow2/engine/pc_frames2.h"
#include "engine/game/obj_handles.h"
#include "gow1/game/actor.h"

extern "C" {
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
}

namespace gowc::rope {

namespace {

f32 len3(f32 x, f32 y, f32 z) { return std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); }

// GOW2's tweak block (see above)
f32 tweak(const SkinnedRope* r, u32 off) {
    const u8* t = reinterpret_cast<const u8*>(ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(r) + 0x2b8))));
    return f32(*reinterpret_cast<const be<f32>*>(t + off));
}

// a damped spring between a and b (as GOW1's, inlined in the step)
void spring(RopePoint* a, RopePoint* b, f32 rest, f32 k, f32 d) {
    f32 dy = f32(b->pos.y) - f32(a->pos.y);
    f32 dx = f32(b->pos.x) - f32(a->pos.x);
    f32 dz = f32(b->pos.z) - f32(a->pos.z);
    f32 dw = f32(b->pos.w) - f32(a->pos.w);
    const f32 vy = f32(b->vel.y) - f32(a->vel.y);
    const f32 vx = f32(b->vel.x) - f32(a->vel.x);
    const f32 vz = f32(b->vel.z) - f32(a->vel.z);
    const f32 len = len3(dx, dy, dz);
    dx = dx / len;
    dz = dz / len;
    dw = dw / len;
    dy = dy / len;
    const f32 f = std::fmaf(k, len - rest, d * std::fmaf(vz, dz, std::fmaf(vx, dx, vy * dy)));
    dw = dw * f;
    dx = dx * f;
    dy = dy * f;
    dz = dz * f;
    a->force.w = dw + f32(a->force.w);
    a->force.x = dx + f32(a->force.x);
    a->force.y = dy + f32(a->force.y);
    a->force.z = dz + f32(a->force.z);
    b->force.x = f32(b->force.x) - dx;
    b->force.y = f32(b->force.y) - dy;
    b->force.z = f32(b->force.z) - dz;
    b->force.w = f32(b->force.w) - dw;
}

}  // namespace

// @gow2 00132bb4  (GOW1 rope_step 0x7e4c4: the same code, the tweaks at +0x2b8 with the fields 0x14 lower; checked
// against the asm, only those offsets, TOC slots and branch targets differ) one step of dt: the springs, then point 0
// follows the joint, the others integrate (force / mass, gravity), the pin, then the anchors push the two points
// around them and brace them to point 0
void rope_step2(SkinnedRope* r, f32 dt) {
    const s32 n = s32(r->count);
    const f32 seg = r->seg_rest;
    const f32 seg2 = seg + seg;
    const f32 k2 = tweak(r, 0x0c), d2 = tweak(r, 0x10);
    f32 keep = 1.0f - f32(r->damping);
    // PC (issue #62, as GOW1's rope_step): unlocked, the share kept for this step's length (the PS3 ran over_sample
    // steps per 1/60 s frame, each keeping 1 - damping; more steps a second took more speed off a swing)
    if (engine::g_pc_frames2 != 1.0f) {
        const u8* tw = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(r) + 0x2b8)));
        const s32 os = s32(s8(tw[0x24]));
        keep = std::pow(keep, dt * 60.0f * f32(os > 0 ? os : 1));
    }
    RopePoint* pts = r->points.get();
    const f32 k = tweak(r, 0x04), d = tweak(r, 0x08);
    s32 last = 0;
    if (n - 2 > 0) {
        for (s32 i = 0; i < n - 2; ++i) {
            spring(&pts[i], &pts[i + 1], seg, k, d);
            spring(&pts[i], &pts[i + 2], seg2, k2, d2);
        }
        last = n - 2;
    }
    spring(&pts[last], &pts[last + 1], seg, k, d);
    RopePoint* p0 = r->points.get();
    p0->pos.x = r->root.x;
    p0->pos.w = r->root.w;
    p0->pos.y = r->root.y;
    p0->pos.z = r->root.z;
    for (s32 i = 1; i < n; ++i) {
        RopePoint* p = &r->points.get()[i];
        const f32 g = -tweak(r, 0x20);
        const f32 m = p->mass;
        const f32 im = dt / m;
        const f32 fx = p->force.x, fy = p->force.y, fz = p->force.z, fw = p->force.w;
        p->force.x = 0.0f;
        p->force.z = 0.0f;
        p->force.w = 0.0f;
        p->force.y = m * g;
        const f32 vx = std::fmaf(im, fx, f32(p->vel.x));
        const f32 vy = std::fmaf(im, fy, f32(p->vel.y));
        const f32 vw = std::fmaf(im, fw, f32(p->vel.w));
        const f32 vz = std::fmaf(im, fz, f32(p->vel.z));
        p->vel.x = vx;
        p->vel.y = vy;
        p->vel.w = vw;
        p->vel.z = vz;
        p->pos.x = std::fmaf(dt, vx, f32(p->pos.x));
        p->pos.y = std::fmaf(dt, vy, f32(p->pos.y));
        p->pos.z = std::fmaf(dt, vz, f32(p->pos.z));
        p->pos.w = std::fmaf(dt, vw, f32(p->pos.w));
        p->vel.x = keep * f32(p->vel.x);
        p->vel.y = keep * f32(p->vel.y);
        p->vel.z = keep * f32(p->vel.z);
        p->vel.w = keep * f32(p->vel.w);
    }
    if (u32(r->flags) & kRopePinned) {
        RopePoint* p = &r->points.get()[s32(r->pin_point)];
        p->pos.w = r->pin.w;
        p->pos.x = r->pin.x;
        p->pos.y = r->pin.y;
        p->pos.z = r->pin.z;
        p = &r->points.get()[s32(r->pin_point)];
        p->vel.w = 0.0f;
        p->vel.x = 0.0f;
        p->vel.y = 0.0f;
        p->vel.z = 0.0f;
    }
    for (RopeAnchor& a : r->anchors) {
        if (!(f32(a.weight) > 0.0f)) continue;
        const f32 sg = r->seg;
        const s32 i = s32(f32(a.dist) / sg);
        const f32 fi = f32(i);
        RopePoint* p = &r->points.get()[i];
        const f32 frac = (f32(a.dist) - sg * fi) / sg;
        const f32 rest = 1.0f - frac;
        p->force.x = std::fmaf(rest, f32(a.force.x), f32(p->force.x));
        p->force.w = std::fmaf(rest, f32(a.force.w), f32(p->force.w));
        p->force.y = std::fmaf(rest, f32(a.force.y), f32(p->force.y));
        p->force.z = std::fmaf(rest, f32(a.force.z), f32(p->force.z));
        const f32 share = f32(a.weight) / f32(a.strength);
        if (!(u32(r->flags) & kRopePinned) && i > 0) {
            const f32 c = rest * share;
            spring(&pts[0], &pts[i], (seg * fi) * 1.1f, c * tweak(r, 0x14), c * tweak(r, 0x18));
        }
        if (i + 1 >= s32(r->count)) continue;
        RopePoint* q = &r->points.get()[i] + 1;
        q->force.x = std::fmaf(frac, f32(a.force.x), f32(q->force.x));
        q->force.y = std::fmaf(frac, f32(a.force.y), f32(q->force.y));
        q->force.z = std::fmaf(frac, f32(a.force.z), f32(q->force.z));
        q->force.w = std::fmaf(frac, f32(a.force.w), f32(q->force.w));
        if (u32(r->flags) & kRopePinned) continue;
        const f32 c = frac * share;
        spring(&pts[0], &pts[i + 1], (seg * f32(i + 1)) * 1.1f, c * tweak(r, 0x14), c * tweak(r, 0x18));
    }
}

// @gow2 00131ad8  (GOW1 rope_update_bounds 0x7ca50; GOW2: the script at +0x2b4 with its length at +0x18, the model's
// world joints at its GOW2 offset; checked against the asm) the bounding sphere: centred between the first and the
// last point, its radius half their distance or half the script's length (whichever is larger) plus 1.6, all in
// 1/16 units, moved into the joint's space. The joint is the rope's +0x48 word (the model part's +0xe8 -> +0 ->
// +0x34), as on GOW1's PS3 (GOW1's C++ reads +0x40 there: see HANDOFF).
void rope_update_bounds2(SkinnedRope* r) {
    const RopePoint* first = r->points.get();
    const RopePoint* last = first + (u32(r->count) - 1);
    const f32 half = 0.5f, scale = 16.0f;
    const u8* script = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(r) + 0x2b4)));
    const f32 rest = f32(*reinterpret_cast<const be<f32>*>(script + 0x18)) * half * scale;
    const f32 dx = f32(first->pos.x) - f32(last->pos.x);
    const f32 dy = f32(first->pos.y) - f32(last->pos.y);
    const f32 dz = f32(first->pos.z) - f32(last->pos.z);
    const f32 cx = ((f32(first->pos.x) + f32(last->pos.x)) * half) * scale;
    const f32 cy = ((f32(first->pos.y) + f32(last->pos.y)) * half) * scale;
    const f32 cz = ((f32(first->pos.z) + f32(last->pos.z)) * half) * scale;
    const f32 cw = ((f32(first->pos.w) + f32(last->pos.w)) * half) * scale;
    f32 radius = (len3(dx, dy, dz) * half) * scale;
    if (!(radius > rest)) radius = rest;
    Mat4 world;
    engine::Model* m = r->instance->model.get();
    const u32 joint = r->_48;
    if (u64(m->stamp) == u64(engine::g_xform_stamp))
        std::memcpy(&world, &m->world_joints.get()[joint], sizeof world);
    else
        engine::model_joint_world(&world, m, s32(joint));
    Mat4 inv;
    render::mat4_inverse_rigid(&inv, &world);
    auto I = [&](u32 k) { return f32(inv.m[k]); };
    RopeBounds* b = r->bounds.get();
    b->radius = radius + 1.6f;
    b->centre[0] = std::fmaf(cw, I(12), std::fmaf(cz, I(8), std::fmaf(cx, I(0), cy * I(4))));
    b->centre[1] = std::fmaf(cw, I(13), std::fmaf(cz, I(9), std::fmaf(cx, I(1), cy * I(5))));
    b->centre[2] = std::fmaf(cw, I(14), std::fmaf(cz, I(10), std::fmaf(cx, I(2), cy * I(6))));
}

namespace {
// the world matrix of the rope's joint (+0x40; the model's cached one when it is current)
void rope_joint_world2(SkinnedRope* r, Mat4* out) {
    engine::Model* m = r->instance->model.get();
    if (u64(m->stamp) == u64(engine::g_xform_stamp))
        std::memcpy(out, &m->world_joints.get()[u32(r->joint)], sizeof *out);
    else
        engine::model_joint_world(out, m, s32(u32(r->joint)));
}
}  // namespace

// @gow2 00131ee4  (GOW1 rope_init_points 0x7d96c; GOW2: the script at +0x2b4 with its words 0x14 later, the model's
// GOW2 layout; checked against the asm) one point per flagged (0x20) child joint of the rope's joint, ordered by
// their distance from it; the points hang straight down from the joint, or reach to the pin when the script pins
// the rope
void rope_init_points2(SkinnedRope* r) {
    engine::Model* m = r->instance->model.get();
    const engine::JointDef* joints = m->joints.get();
    Mat4* local = m->local_joints.get();
    s32 j = s16(joints[u32(r->joint)].child);
    const Mat4& root = local[u32(r->joint)];
    const f32 rx = root.m[12], rz = root.m[14], ry = root.m[13];
    FloatSkipList list;
    list.head = nullptr;
    list.update = nullptr;
    float_skiplist_init(&list, 1);
    u32 count = 0;
    for (; j != -1; j = s16(joints[j].sibling)) {
        if (!(u32(joints[j].flags) & 0x20)) continue;
        ++count;
        Mat4* lj = &local[j];
        be<f32> key;
        key = -len3(f32(lj->m[12]) - rx, f32(lj->m[13]) - ry, f32(lj->m[14]) - rz);
        float_skiplist_insert(&list, &key, lj);
    }
    const u8* script = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(r) + 0x2b4)));
    auto sf = [&](u32 off) { return f32(*reinterpret_cast<const be<f32>*>(script + off)); };
    const f32 segs = f32(s32(count) - 1);   // -1 without child joints
    const f32 seg = sf(0x18) / segs;
    r->count = s32(count);
    r->seg_rest = seg;
    r->length = sf(0x18);
    r->seg = seg;
    r->points = static_cast<RopePoint*>(mem::heap_alloc(mem::heap_current(), (count << 6) & 0xffffffc0u, 0x10));
    Mat4 world;
    rope_joint_world2(r, &world);
    const f32 k = 0.0625f;
    const f32 x = f32(world.m[12]) * k, y = f32(world.m[13]) * k, z = f32(world.m[14]) * k, w = f32(world.m[15]) * k;
    const s32 n = s32(r->count);
    f32 sx, sy, sz, sw;
    if (u32(*reinterpret_cast<const be<u32>*>(script + 0x20))) {
        const f32 dy = sf(0x30) - y;
        const f32 dx = sf(0x2c) - x;
        const f32 dz = sf(0x34) - z;
        const f32 nseg = f32(n - 1);
        sy = dy / nseg;
        sx = dx / nseg;
        sz = dz / nseg;
        sw = 0.0f;
        const f32 len = len3(dx, dy, dz);
        r->length = len;
        r->seg = len / nseg;
    } else {
        const f32 sg = r->seg;
        sy = -sg;
        sw = sg * 0.0f;
        sz = sw;
        sx = sw;
    }
    for (s32 i = 0; i < n; ++i) {
        RopePoint* p = &r->points.get()[i];
        const f32 fi = f32(i);
        p->pos.w = std::fmaf(sw, fi, w);
        p->pos.x = std::fmaf(fi, sx, x);
        p->pos.y = std::fmaf(fi, sy, y);
        p->pos.z = std::fmaf(sz, fi, z);
        p->vel.x = p->vel.y = p->vel.z = p->vel.w = 0.0f;
        p->force.x = p->force.y = p->force.z = p->force.w = 0.0f;
    }
    if (FloatSkipNode* head = list.head.get()) {
        u32 i = 0;
        for (FloatSkipNode* node = head->next[0].get(); node; node = node->next[0].get())
            r->points.get()[i++].joint = static_cast<Mat4*>(node->value.get());
    }
    if (list.head) float_skiplist_free(&list);
}

namespace {
// a row (x, y, z, w) moved into the rope joint's space (inv), the PS3's order of the multiply-adds (GOW1 skin_row)
void skin_row2(be<f32>* out, f32 x, f32 y, f32 z, f32 w, const Mat4& inv) {
    for (int j = 0; j < 4; ++j)
        out[j] = std::fmaf(z, f32(inv.m[8 + j]), std::fmaf(x, f32(inv.m[j]), y * f32(inv.m[4 + j]))) +
                 w * f32(inv.m[12 + j]);
}
void cross2(f32& ox, f32& oy, f32& oz, f32 ax, f32 ay, f32 az, f32 bx, f32 by, f32 bz) {
    ox = std::fmaf(ay, bz, -(az * by));
    oy = std::fmaf(az, bx, -(ax * bz));
    oz = std::fmaf(ax, by, -(ay * bx));
}
// one point's skin joint (GOW1 skin_joint): rows (c, 0), (d, dw), (c x d, 0), (16 pos, 1) with d the unit direction
// down the rope (its w as is) and c = d x (0, uy, uz) made unit. `xy_first`: d's length summed x, y, z (GOW2's last
// point) instead of y, x, z.
void skin_joint2(Mat4* out, f32 dx, f32 dy, f32 dz, f32 dw, const Vec4& pos, f32 uy, f32 uz, const Mat4& inv,
                 bool xy_first = false) {
    const f32 len = xy_first ? std::sqrt(std::fmaf(dz, dz, std::fmaf(dy, dy, dx * dx))) : len3(dx, dy, dz);
    if (len != 0.0f) {
        const f32 il = 1.0f / len;
        dz = dz * il;
        dx = dx * il;
        dy = dy * il;
    }
    f32 cx, cy, cz;
    cross2(cx, cy, cz, dx, dy, dz, 0.0f, uy, uz);
    const f32 cl = len3(cx, cy, cz);
    if (cl != 0.0f) {
        const f32 il = 1.0f / cl;
        cz = cz * il;
        cx = cx * il;
        cy = cy * il;
    }
    f32 bx, by, bz;
    cross2(bx, by, bz, cx, cy, cz, dx, dy, dz);
    skin_row2(&out->m[0], cx, cy, cz, 0.0f, inv);
    skin_row2(&out->m[4], dx, dy, dz, dw, inv);
    skin_row2(&out->m[8], bx, by, bz, 0.0f, inv);
    skin_row2(&out->m[12], f32(pos.x) * 16.0f, f32(pos.y) * 16.0f, f32(pos.z) * 16.0f, 1.0f, inv);
}
// GOW2's frame time: the time-scale group 0's rate * the frame step
f32 rope_dt2() { return f32(g_0056bafc[0]) * f32(g_0056baf0); }
}  // namespace

// @gow2 00133548  (GOW1 rope_simulate 0x7ee58; GOW2: the time is the group-0 rate * the frame step (0x56bafc /
// 0x56baf0; the settle time adds it fused), the sub steps dt * 60 * over_sample (a signed byte at tweaks +0x24), the
// tweaks at +0x2b8 (segment mass +0, global damping +0x1c), the model's world joints at its GOW2 offset, and the
// last point's direction length summed x, y, z; checked against the asm) the frame's simulation: follows the joint,
// stops after 0.2 without movement, spreads the anchors' weights, runs the sub steps, then writes every point's skin
// joint matrix
void rope_simulate2(SkinnedRope* r) {
    Mat4 world;
    rope_joint_world2(r, &world);
    const f32 k = 0.0625f;
    const f32 jx = f32(world.m[12]) * k, jy = f32(world.m[13]) * k, jw = f32(world.m[15]) * k, jz = f32(world.m[14]) * k;
    if (f32(r->root.x) != jx || f32(r->root.y) != jy || f32(r->root.z) != jz || f32(r->root.w) != jw) {
        r->settle = 0.0f;
        r->root.x = jx;
        r->root.w = jw;
        r->root.y = jy;
        r->root.z = jz;
    }
    const f32 settle = std::fmaf(f32(g_0056bafc[0]), f32(g_0056baf0), f32(r->settle));
    r->settle = settle;
    if (settle > 0.2f) {
        r->damping = tweak(r, 0x1c);
        return;
    }
    if (u32(r->flags) & kRopeFrozen) {
        RopePoint* p = r->points.get();
        p->pos.x = r->root.x;
        p->pos.w = r->root.w;
        p->pos.y = r->root.y;
        p->pos.z = r->root.z;
        const f32 x = r->root.x, y = r->root.y, z = r->root.z, w = r->root.w;
        const f32 zero = 0.0f;
        RopePoint* q = r->points.get() + 1;
        q->pos.y = y - f32(r->seg);
        q->pos.x = x + zero;
        q->pos.z = z + zero;
        q->pos.w = w + zero;
        return;
    }
    const s32 n = s32(r->count);
    RopePoint* pts = r->points.get();
    if (n > 0) {
        for (s32 i = 0; i < n; ++i) {
            const Vec4& v = pts[i].vel;
            if (std::fmaf(f32(v.z), f32(v.z), std::fmaf(f32(v.x), f32(v.x), f32(v.y) * f32(v.y))) > 0.0004f) {
                r->settle = 0.0f;
                break;
            }
        }
        const f32 mass = tweak(r, 0);
        for (s32 i = 0; i < n; ++i) pts[i].mass = mass;
    }
    const f32 share = (s32(r->anchor_count) > 2) ? 1.0f / f32(s32(r->anchor_count) - 2) : 1.0f;
    for (RopeAnchor& a : r->anchors) {
        const f32 rate = (f32(a.strength) * 0.5f) * rope_dt2();
        a.weight = u32(a.used) ? rate + f32(a.weight) : f32(a.weight) - rate;
        f32 w = a.weight;
        const f32 strength = a.strength;
        if (w <= 0.0f) w = 0.0f;
        if (!(w < strength)) w = strength;
        a.weight = w;
        if (w <= 0.0f) continue;
        const f32 sg = r->seg;
        const f32 wm = w * share;
        const s32 i = s32(f32(a.dist) / sg);
        RopePoint* p = &pts[i];
        const f32 frac = (f32(a.dist) - sg * f32(i)) / sg;
        p->mass = std::fmaf(wm, 1.0f - frac, f32(p->mass));
        if (i + 1 >= s32(r->count)) continue;
        p[1].mass = std::fmaf(frac, wm, f32(p[1].mass));
    }
    const f32 dt = rope_dt2();
    const u8* tw = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(r) + 0x2b8)));
    const s32 over = s32(s8(tw[0x24]));
    const s32 steps = s32(std::fmaf(dt * 60.0f, f32(over), 0.99f));
    const f32 sub = dt / f32(steps);
    for (s32 i = 0; i < steps; ++i) rope_step2(r, sub);
    for (RopeAnchor& a : r->anchors) {
        a.force.w = 0.0f;
        a.force.x = 0.0f;
        a.force.y = 0.0f;
        a.force.z = 0.0f;
    }
    f32 damp = std::fmaf(rope_dt2() * 0.25f, -0.2f, f32(r->damping));
    r->damping = damp;
    const f32 gd = tweak(r, 0x1c);
    if (!(damp > gd)) damp = gd;
    if (!(damp < 1.0f)) damp = 1.0f;
    r->damping = damp;
    // the up hint: y while pinned, z otherwise
    f32 uy = 1.0f, uz = 0.0f;
    if (!(u32(r->flags) & kRopePinned)) {
        uy = 0.0f;
        uz = 1.0f;
    }
    Mat4 inv;
    render::mat4_inverse_rigid(&inv, &world);
    // point 0 looks at point 1, the inner points across their two neighbours, the last at the one before it
    Vec4 a = pts[0].pos;
    Vec4 b = pts[1].pos;
    skin_joint2(pts[0].joint.get(), f32(a.x) - f32(b.x), f32(a.y) - f32(b.y), f32(a.z) - f32(b.z),
                f32(a.w) - f32(b.w), a, uy, uz, inv);
    for (s32 i = 2; i < n; ++i) {
        const Vec4 c = pts[i].pos;
        skin_joint2(pts[i - 1].joint.get(), f32(a.x) - f32(c.x), f32(a.y) - f32(c.y), f32(a.z) - f32(c.z),
                    f32(a.w) - f32(c.w), b, uy, uz, inv);
        a = b;
        b = c;
    }
    // the last point (point 1 with two or fewer points: the PS3 does not check the count)
    const s32 lastp = (n - 1 > 1) ? n - 1 : 1;
    const Vec4 c = pts[lastp].pos;
    const Vec4 prev = (n - 1 > 1) ? a : pts[0].pos;
    skin_joint2(pts[lastp].joint.get(), f32(prev.x) - f32(c.x), f32(prev.y) - f32(c.y), f32(prev.z) - f32(c.z),
                f32(prev.w) - f32(c.w), c, uy, uz, inv, true);
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    r->instance->model->stamp = 0;
}

// @gow2 00134650  (GOW1 rope_skinned_update 0x7ff38) SkinnedRope slot 2: once per game frame, simulate and move the
// bounding sphere (slot 2 of k_skinned_rope_vt2 below).
void rope_skinned_update2(SkinnedRope* r) {
    if (u32(r->frame) == u32(render::g_video.frame)) return;
    r->frame = u32(render::g_video.frame);
    rope_simulate2(r);
    rope_update_bounds2(r);
    static const int ropelog = [] { const char* e = std::getenv("GOWC_ROPELOG"); return e ? std::atoi(e) : 0; }();
    if (ropelog > 0 && u32(r->frame) % u32(ropelog) == 0) {   // (PC test aid: each rope's ends,
        // middle, flags and length, world units)
        const u32 in = addr_of(r->instance.get());
        const u32 d = in ? u32(*ptr<be<u32>>(in + 0x1c)) : 0u;
        const s32 n = s32(r->count);
        const RopePoint* p = r->points.get();
        if (p && n > 0) {
            const RopePoint* m = p + n / 2;
            const RopePoint* l = p + (n - 1);
            std::fprintf(stderr, "[rope] %08x [%s] n %d fl %x len %.1f p0 %.0f %.0f %.0f mid %.0f %.0f %.0f end %.0f %.0f %.0f\n",
                         addr_of(r), d ? ptr<const char>(d + 8) : "?", n, u32(r->flags), f32(r->length) * 16.0f,
                         f32(p->pos.x) * 16.0f, f32(p->pos.y) * 16.0f, f32(p->pos.z) * 16.0f, f32(m->pos.x) * 16.0f,
                         f32(m->pos.y) * 16.0f, f32(m->pos.z) * 16.0f, f32(l->pos.x) * 16.0f, f32(l->pos.y) * 16.0f,
                         f32(l->pos.z) * 16.0f);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// The rope primitives, GOW2 build copies. The PS3 code is identical to GOW1's (pairs "closed"; the @gow2 tags are on
// the GOW1 functions in src/gow1/rope/rope.cpp, which the GOW2 build does not compile, so these are the GOW2 build's
// bodies, same code). Candidates for a later move of both into src/engine.

namespace {
RopeAnchor* anchor2(SkinnedRope* r, s32 n) {
    return reinterpret_cast<RopeAnchor*>(reinterpret_cast<u8*>(r) + 0x5c + n * 0x24);
}
}  // namespace

// @gow2 00131268 (= GOW1 0x7c7ac) takes the first free anchor (with all 16 in use the PS3 writes a 17th)
s32 rope_anchor_add(SkinnedRope* r, f32 dist, f32 width) {
    s32 n = 0;
    for (; n < 16; ++n)
        if (!u32(r->anchors[n].used)) break;
    RopeAnchor* a = anchor2(r, n);
    a->used = 1;
    a->width = width;
    a->dist = dist;
    r->settle = 0.0f;
    r->anchor_count = s32(r->anchor_count) + 1;
    return n;
}

// @gow2 001312dc (= GOW1 0x7c820)
void rope_anchor_remove(SkinnedRope* r, s32 n) {
    r->anchors[n].used = 0;
    r->settle = 0.0f;
    r->anchor_count = s32(r->anchor_count) - 1;
}

// @gow2 00131334 (= GOW1 0x7c878) the point dist along the rope (model units)
void rope_point_at(Vec4* out, const SkinnedRope* r, f32 dist) {
    const f32 seg = r->seg;
    const s32 i = s32(dist / seg);
    const f32 k = 16.0f;
    const RopePoint* p = &r->points.get()[i];
    if (s32(r->count) - 1 == i) {
        out->x = f32(p->pos.x) * k;
        out->y = f32(p->pos.y) * k;
        out->z = f32(p->pos.z) * k;
        out->w = f32(p->pos.w) * k;
        return;
    }
    const RopePoint* q = p + 1;
    const f32 ax = f32(p->pos.x) * k, ay = f32(p->pos.y) * k, az = f32(p->pos.z) * k, aw = f32(p->pos.w) * k;
    const f32 dx = std::fmaf(f32(q->pos.x), k, -ax);
    const f32 dy = std::fmaf(f32(q->pos.y), k, -ay);
    const f32 dz = std::fmaf(f32(q->pos.z), k, -az);
    const f32 dw = std::fmaf(f32(q->pos.w), k, -aw);
    const f32 t = (dist - seg * f32(i)) / seg;
    out->x = std::fmaf(t, dx, ax);
    out->y = std::fmaf(t, dy, ay);
    out->z = std::fmaf(t, dz, az);
    out->w = std::fmaf(t, dw, aw);
}

// @gow2 001316d8 (= GOW1 0x7cdac) the distance along the rope closest to target (returns the distance to it)
f32 rope_closest(SkinnedRope* r, Vec4 target, f32* dist_out) {
    const f32 length = r->length;
    f32 step = length / 15.0f;
    f32 t = 0.0f;
    Vec4 a, b;
    rope_point_at(&a, r, t);
    rope_point_at(&b, r, length);
    f32 dir = step;
    const f32 x = target.x, y = target.y, z = target.z;
    const f32 da = len3(f32(a.x) - x, f32(a.y) - y, f32(a.z) - z);
    const f32 db = len3(f32(b.x) - x, f32(b.y) - y, f32(b.z) - z);
    if (!(da < db)) {
        dir = -step;
        t = length;
    }
    u32 samples = 16;
    f32 best_t = 0.0f;
    f32 best;
    for (;;) {
        best = 1e6f;
        u32 i = 0;
        for (;;) {
            Vec4 p;
            ++i;
            rope_point_at(&p, r, t);
            const f32 d = len3(f32(p.x) - x, f32(p.y) - y, f32(p.z) - z);
            if (best > d) {
                best = d;
                best_t = t;
            }
            if (samples <= i) break;
            t = t + dir;
        }
        if (step < 0.5f) break;
        if (step > 16.0f && step < best) break;
        t = std::fmaf(step, -0.5f, best_t);
        const f32 hi = length - step;
        if (t <= 0.0f) t = 0.0f;
        if (!(t < hi)) t = hi;
        step = step * 0.125f;
        samples = 8;
        dir = step;
    }
    *dist_out = best_t;
    return best;
}

// @gow2 00131500 (= GOW1 0x7cfec) moves anchor n to dist, off the anchors it would overlap, 0.25 from both ends
f32 rope_anchor_move(SkinnedRope* r, s32 n, f32 dist) {
    RopeAnchor* me = &r->anchors[n];
    const f32 w = me->width;
    for (int i = 0; i < 16; ++i) {
        RopeAnchor* o = &r->anchors[i];
        if (!u32(o->used) || o == me) continue;
        const f32 sum = w + f32(o->width);
        const f32 od = o->dist;
        const f32 d = od - dist;
        if (sum <= std::fabs(d)) continue;
        dist = (d < 0.0f) ? od + sum : od - sum;
    }
    const f32 hi = f32(r->length) - 0.25f;
    if (!(dist > 0.25f)) dist = 0.25f;
    if (dist >= hi) dist = hi;
    me->dist = dist;
    r->settle = 0.0f;
    return dist;
}

// @gow2 0013168c (= GOW1 0x7cd60) sets anchor n's force
void rope_set_anchor(SkinnedRope* r, u32 n, Vec4 v) {
    RopeAnchor* a = &r->anchors[n];
    a->force.x = v.x;
    a->force.y = v.y;
    a->force.z = v.z;
    a->force.w = v.w;
    r->settle = 0.0f;
}

// @gow2 00131314 (= GOW1 0x7c858) anchor n's distance along the rope
f32 rope_anchor_dist(const SkinnedRope* r, s32 n) { return r->anchors[n].dist; }

// @gow2 00131448 (= GOW1 0x7c98c) anchor n's point
Vec4* rope_anchor_point(Vec4* out, const SkinnedRope* r, s32 n) {
    rope_point_at(out, r, r->anchors[n].dist);
    return out;
}

// @gow2 00131d3c (= GOW1 0x7d724) whether anchor n can slide by delta without overlapping another anchor
bool rope_anchor_can_move(SkinnedRope* r, s32 n, Vec4 delta) {
    RopeAnchor* me = &r->anchors[n];
    Vec4 end, start;
    rope_point_at(&end, r, r->length);
    rope_point_at(&start, r, 0.0f);
    f32 dy = f32(end.y) - f32(start.y);
    f32 dx = f32(end.x) - f32(start.x);
    f32 dz = f32(end.z) - f32(start.z);
    const f32 len = len3(dx, dy, dz);
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }
    const f32 moved = std::fmaf(f32(delta.z), dz, std::fmaf(f32(delta.x), dx, f32(delta.y) * dy)) + f32(me->dist);
    const f32 w = me->width;
    for (int i = 0; i < 16; ++i) {
        RopeAnchor* o = &r->anchors[i];
        if (!u32(o->used) || o == me) continue;
        if (w + f32(o->width) > std::fabs(f32(o->dist) - moved)) return false;
    }
    return true;
}

// @gow2 0013234c (= GOW1 0x7d8cc) pins the point at or above dist at pos (model units)
f32 rope_pin(SkinnedRope* r, f32 dist, Vec4 pos) {
    if (u32(r->flags) & kRopeFrozen) return dist;
    const f32 seg = r->seg;
    const s32 i = s32(dist / seg);
    r->pin_point = i;
    r->pin.x = f32(pos.x) * 0.0625f;
    r->pin.w = f32(pos.w) * 0.0625f;
    r->pin.y = f32(pos.y) * 0.0625f;
    r->pin.z = f32(pos.z) * 0.0625f;
    r->settle = 0.0f;
    r->flags = u32(r->flags) | kRopePinned;
    return f32(i) * seg;
}

// ---------------------------------------------------------------------------------------------------------
// GOW2's skinned rope class (vt 0x512c50) and SCR_RopeSkinned

}  // namespace gowc::rope
namespace gowc::engine {
struct C4Obj;
extern const ActorFn k_actor_root_vt[5];   // 0x5117f0 (gow2/game/creature2.cpp)
void* find_named2(const char* name, u8* level);   // 0x23301c (named_find.cpp)
}
namespace gowc::game {
void handle_release2(u32 t, u32 handle);   // 0x7240c (creature2.cpp)
}
extern "C" {
extern gowc::be<gowc::u32> g_00577518;     // the object handle table
extern gowc::be<gowc::u32> g_007eec74[];   // the instances' child-list slots by class
}
namespace gowc::rope {

void rope_skinned_destruct2(SkinnedRope* r);
void rope_skinned_delete2(SkinnedRope* r);
namespace {
void rope_skinned_nop2(SkinnedRope*) {}   // slot 3 (0x3b6454, an empty function)
template <class T>
T& fld2(void* p, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(p) + off); }
}  // namespace

// the class table 0x512c50
using engine::ActorFn;
const ActorFn k_skinned_rope_vt2[4] = {
    reinterpret_cast<ActorFn>(rope_skinned_destruct2), reinterpret_cast<ActorFn>(rope_skinned_delete2),
    reinterpret_cast<ActorFn>(rope_skinned_update2), reinterpret_cast<ActorFn>(rope_skinned_nop2)};

// @gow2 001323ec @gow2 001327d0  (C1 / C2, identical; GOW1 rope_skinned_construct 0x7ddd4) the SCR_RopeSkinned
// object of script_obj's instance (+0x18). GOW2: the script object kept at +0x2b0 and the script at +0x2b4; the
// instance's flag word is a half at +0xf0; the class 16 children (g_007eec74[16]) whose +0x44 object has a +0x38 word
// mark the instance (+0xec bit 31); the joint is the script object's +0x2e half; the class 15 part (+0x128 the
// bounds; its +0xe8 -> +0 -> +0x14 half the bounds' joint; its world / local row 2 the rope's +0x18); the tweaks are
// the object named by the script's start, else "ROP_Default". Checked against the asm.
void rope_skinned_construct2(SkinnedRope* r, u8* script_obj, u8* s) {
    fld2<be<u32>>(r, 0) = addr_of(engine::k_actor_root_vt);
    fld2<be<u32>>(r, 4) = u32(fld2<be<u32>>(script_obj, 0x18));
    r->frame = u32(-1);
    fld2<be<u32>>(r, 0x2b0) = addr_of(script_obj);
    fld2<be<u32>>(r, 0x2b4) = addr_of(s);
    fld2<be<u32>>(r, 0) = addr_of(k_skinned_rope_vt2);
    u8* in = ptr<u8>(u32(fld2<be<u32>>(r, 4)));
    fld2<be<u16>>(in, 0xf0) = u16(u16(fld2<be<u16>>(in, 0xf0)) | 2);
    for (u32 l = fld2<be<u32>>(in, 0xb8 + u32(g_007eec74[16]) * 4); l; l = *ptr<be<u32>>(l)) {
        u8* o = ptr<u8>(l - 0x14);
        if (u32(*ptr<be<u32>>(u32(fld2<be<u32>>(o, 0x44)) + 0x38))) {
            u8* in2 = ptr<u8>(u32(fld2<be<u32>>(r, 4)));
            fld2<be<u32>>(in2, 0xec) = u32(fld2<be<u32>>(in2, 0xec)) | 0x80000000u;
        }
    }
    r->joint = u16(fld2<be<u16>>(script_obj, 0x2e));
    auto part = [&]() -> u32 {   // (address math in 32 bits)
        const u32 l = fld2<be<u32>>(ptr<u8>(u32(fld2<be<u32>>(r, 4))), 0xb8 + u32(g_007eec74[15]) * 4);
        return l ? l - 0x14 : 0;
    };
    fld2<be<u32>>(r, 0x44) = part() + 0x128;
    u8* p = ptr<u8>(part());
    r->_48 = u16(*ptr<be<u16>>(u32(*ptr<be<u32>>(u32(fld2<be<u32>>(p, 0xe8)))) + 0x14));
    u8* mx = p + 0x20;
    if (s16(fld2<be<u16>>(p, 0x60)) != -1) {
        if (u64(fld2<be<u64>>(p, 0x68)) != u64(engine::g_xform_stamp))
            engine::node_update_world(reinterpret_cast<engine::WorldNode*>(p), engine::g_xform_stamp);
        mx = p + 0x70;
    }
    r->_18.x = fld2<be<f32>>(mx, 0x20);
    r->_18.w = fld2<be<f32>>(mx, 0x2c);
    r->_18.y = fld2<be<f32>>(mx, 0x24);
    r->_18.z = fld2<be<f32>>(mx, 0x28);
    rope_init_points2(r);
    be<u32> handle;
    engine::obj_handle_create(&handle, ptr<engine::HandleTable>(u32(g_00577518)),
                              ptr<engine::Instance>(u32(fld2<be<u32>>(r, 4))), r, 1);
    r->damping = 0.2f;   // (0x53cc40)
    for (RopeAnchor& a : r->anchors) {
        a.used = 0;
        a.strength = u32(fld2<be<u32>>(s, 0x20)) ? 10.0f : 100.0f;   // (0x53cc48 / 0x53cc44)
        a.force.w = 0.0f;
        a.weight = 0.0f;
        a.force.x = 0.0f;
        a.force.y = 0.0f;
        a.force.z = 0.0f;
    }
    r->flags = 0;
    r->pin_point = -1;
    r->settle = 0.0f;
    r->anchor_count = 0;
    auto ec_or = [&](u32 bit) {
        u8* in2 = ptr<u8>(u32(fld2<be<u32>>(r, 4)));
        fld2<be<u32>>(in2, 0xec) = u32(fld2<be<u32>>(in2, 0xec)) | bit;
    };
    if (u32(fld2<be<u32>>(s, 0x28))) {
        r->flags = kRopeFrozen;
        ec_or(0x20);
    } else if (!u32(fld2<be<u32>>(s, 0x20))) {
        ec_or(0x10);
    } else {
        Vec4 pos;
        pos.y = f32(fld2<be<f32>>(s, 0x30)) * 16.0f;
        pos.x = f32(fld2<be<f32>>(s, 0x2c)) * 16.0f;
        pos.z = f32(fld2<be<f32>>(s, 0x34)) * 16.0f;
        pos.w = 1.0f;
        rope_pin(r, r->length, pos);
        if (u32(fld2<be<u32>>(s, 0x24))) {
            r->flags = u32(r->flags) | kRopePinHold;
            ec_or(0x40);
        } else {
            ec_or(0x80);
        }
    }
    void* t = engine::find_named2(reinterpret_cast<const char*>(s), nullptr);
    fld2<be<u32>>(r, 0x2b8) = addr_of(t);
    if (!t) fld2<be<u32>>(r, 0x2b8) = addr_of(engine::find_named2("ROP_Default", nullptr));
}

// @gow2 00131918 @gow2 001319f8  (complete / base destructor, identical; GOW1 rope_skinned_destruct 0x7d178) the
// instance's kind-1 handle (the first on its +0xf4 ring with top bits 001, else 0) released, the points freed
void rope_skinned_destruct2(SkinnedRope* r) {
    fld2<be<u32>>(r, 0) = addr_of(k_skinned_rope_vt2);
    u32 handle = 0;
    const u32 ring = fld2<be<u32>>(ptr<u8>(u32(fld2<be<u32>>(r, 4))), 0xf4);
    if (ring) {
        for (u32 n = *ptr<be<u32>>(ring); n != ring; n = *ptr<be<u32>>(n)) {
            if ((u32(*ptr<be<u32>>(n + 8)) & 0xe0000000u) == 0x20000000u) {
                handle = *ptr<be<u32>>(n + 8);
                break;
            }
        }
    }
    game::handle_release2(u32(g_00577518), handle);
    mem::free(r->points.get());
    fld2<be<u32>>(r, 0) = addr_of(engine::k_actor_root_vt);
}

// @gow2 001315c0  (GOW1 rope_skinned_delete 0x7d0ac) deleting destructor
void rope_skinned_delete2(SkinnedRope* r) {
    rope_skinned_destruct2(r);
    mem::free(r);
}

// @gow2 00131228 (= GOW1 rope_call_slot2 0x7c76c, tagged there) the object's virtual slot 2
void rope_call_slot2(void* o) { engine::vcall<void>(o, 2); }

namespace {
// @gow2 003b65cc  SCR_RopeSkinned's run: the rope's slot 2
void scr_rope_skinned_run2(u8* o) { rope_call_slot2(ptr<void>(u32(fld2<be<u32>>(o, 0x50)))); }
}  // namespace
// @gow2 003b65d8 @gow2 003b60a8  the release: the rope deleted (its slot 1; 0x3b60a8 is the same code)
void scr_rope_skinned_release2(u8* o) {
    if (const u32 r = fld2<be<u32>>(o, 0x50)) engine::vcall<void>(ptr<void>(r), 1);
    fld2<be<u32>>(o, 0x50) = 0u;
}

// @gow2 003b663c  (GOW1 scr_rope_skinned_first_run 0x357d78) SCR_RopeSkinned's first run: the rope made (0x2bc
// bytes) over the script's words (+0x54 + +0x5c); the run set when active and the owner shown, run now unless delayed
void scr_rope_skinned_first_run2(engine::C4Obj* obj) {
    u8* o = reinterpret_cast<u8*>(obj);
    if (!u32(fld2<be<u32>>(o, 0x50))) {
        u8* s = ptr<u8>(u32(fld2<be<u32>>(o, 0x54)) + u32(fld2<be<u32>>(o, 0x5c)));
        auto* r = static_cast<SkinnedRope*>(mem::heap_alloc(mem::heap_current(), 0x2bc, 0x10));
        rope_skinned_construct2(r, o, s);
        fld2<be<u32>>(o, 0x50) = addr_of(r);
    }
    fld2<bfn<void(u8*)>>(o, 0x48) = scr_rope_skinned_release2;
    if (!(u16(fld2<be<u16>>(o, 4)) & 4)) return;
    const u32 owner = fld2<be<u32>>(o, 0x18);
    if (owner && (u16(*ptr<be<u16>>(owner + 4)) & 1)) return;
    fld2<bfn<void(u8*)>>(o, 0x3c) = scr_rope_skinned_run2;
    if (s16(fld2<be<s16>>(o, 0x2a)) < 0) return;
    rope_call_slot2(ptr<void>(u32(fld2<be<u32>>(o, 0x50))));
}

}  // namespace gowc::rope
