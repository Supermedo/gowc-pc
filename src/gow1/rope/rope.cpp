// SuperMedo God of War Collection PC - decompiled GOW1: skinned ropes (SCR_RopeSkinned; PS3 0x7c454-0x7ffa4,
// ). See rope.h. The float code keeps the PS3's fused multiply-adds (std::fmaf), its operand order
// and its NaN behaviour of the compares.
#include <cmath>
#include <cstring>

#include "gow1/foe/actor_util.h"
#include "gow1/rope/rope.h"
#include "gow1/rope/float_skiplist.h"
#include "gow1/engine/model.h"
#include "gow1/game/fog.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/vfs/vfs.h"
#include "gow1/engine/channel_set.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/pc_frames.h"
#include <cstdio>

namespace gowc::engine { void actor_root_destruct(void* a); }   // actor_root_b.cpp
namespace gowc::engine { void actor_root_destroy(void* a); }   // actor_root_b.cpp
namespace gowc::engine { struct C4Obj; } namespace gowc::game { void scr_far_clip_first_run(engine::C4Obj* o); }   // 0x353f64 (B)
extern "C" {
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053ae18;
extern gowc::be<gowc::f32> g_0052b750;                    // the frame's scaled step
extern gowc::bep<void> g_0053a6b4;                        // the object handle table (level_loader.cpp)
}

namespace gowc::game {
void game_instance_destruct(vfs::TemplateInstance* inst);   // game_templates_b.cpp
void rope_instance_destroy(vfs::TemplateInstance* inst);    // 0x357994 game_templates_b.cpp
extern engine::ChannelDesc g_pad_desc_play;   // 0x52bf4c control_descs.cpp
struct PlayerControls;
void player_controls_update(PlayerControls* s);   // 0x7bc70 player_controls.cpp
extern mem::Pool* g_rope_skinned_pool;   // 0x53ae14 (effects_misc.cpp): the RopeTweaks pool
}

namespace gowc::engine {
struct HandleTable;
be<u32>* obj_handle_create(be<u32>* out, HandleTable* t, Instance* in, void* obj, u32 kind);   // 0x66600 actor.cpp
}

namespace gowc::rope {

using ActorFn = void (*)();

struct RopeJointSet;
void rope_joint_set_destruct(RopeJointSet* s);       // 0x3574ac
void rope_joint_set_destroy(RopeJointSet* s);        // 0x357468
void scr_rope_skinned_first_run(engine::C4Obj* o);   // 0x357d78
void rope_skinned_slot3(SkinnedRope* r);             // 0x3574dc

// the same slots as 0x4d1af8 (written by the destructors; actor.cpp's table is internal to that file)
static const ActorFn k_actor_root_vt[] = {reinterpret_cast<void (*)()>(gowc::engine::actor_root_destruct), reinterpret_cast<void (*)()>(gowc::engine::actor_root_destroy), reinterpret_cast<void (*)()>(gowc::game::scr_far_clip_first_run),
                                     reinterpret_cast<ActorFn>(game::scr_fog_first_run),
                                     reinterpret_cast<ActorFn>(game::scr_layered_fog_first_run)};

static f32 len3(f32 x, f32 y, f32 z) { return std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); }

void rope_update_bounds(SkinnedRope* r);

// ---------------------------------------------------------------------------------------------------------
// the joint matrix set of a rope's model part (0x108 bytes, vtable 0x4d1fd8)

struct RopeJointSet {
    bep<const ActorFn> vt;    // 0x000
    u8 _04[0x1c];             // 0x004 the channel set base (engine::channel_set_construct)
    Mat4 a;                   // 0x020 identity
    Mat4 b;                   // 0x060 identity
    u8 _a0[0x20];
    Vec4 c[4];                // 0x0c0 0
    be<u32> _100;             // 0x100 0
    be<f32> _104;             // 0x104 0
};
GOWC_SIZE(RopeJointSet, 0x108);

extern const ActorFn k_rope_joint_set_vt[];
const ActorFn k_rope_joint_set_vt[] = {   // @gow1 004d1fd8
    reinterpret_cast<ActorFn>(rope_joint_set_destruct), reinterpret_cast<ActorFn>(rope_joint_set_destroy),
    reinterpret_cast<ActorFn>(game::player_controls_update), nullptr, reinterpret_cast<ActorFn>(scr_rope_skinned_first_run),
};

static void mat_identity(Mat4& m) {
    for (int i = 0; i < 16; ++i) m.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}

// @gow1 0007c454 @gow1 0007c59c  (C1 / C2)
void rope_joint_set_construct(RopeJointSet* s, void* owner) {
    engine::channel_set_construct(reinterpret_cast<engine::ChannelSet*>(s), owner, &game::g_pad_desc_play);
    s->vt = k_rope_joint_set_vt;
    mat_identity(s->a);
    mat_identity(s->b);
    for (Vec4& v : s->c) v.x = v.y = v.z = v.w = 0.0f;
    s->_104 = 0.0f;
    s->_100 = 0;
}

// ---------------------------------------------------------------------------------------------------------
// the tweaks

// @gow1 0007c6ec  a new instance's defaults
void rope_tweaks_defaults(RopeTweaks* t) {
    t->dir_type = 0;
    t->segment_mass = 0.2f;
    t->spring_k = 10000.0f;
    t->spring_d = 10.0f;
    t->spring_k2 = 500.0f;
    t->brace_k = 5000.0f;
    t->brace_d = 5.0f;
    t->global_damping = 0.003f;
    t->gravity = 9.82f;
    t->over_sample = 8;
    t->slide_sound[0] = 0;
    t->spring_d2 = 5.0f;
    t->swing_sound[0] = 0;
    t->initial_grab_sound[0] = 0;
    t->grab_effect[0] = 0;
    t->grab_sound[0] = 0;
}

// @gow1 0007c75c
void rope_tweaks_touch(RopeTweaks* t) { t->frame = u32(render::g_video.frame); }

// @gow1 0007c76c @gow2-twin 00131228  calls the object's virtual slot 2
void rope_call_slot2(void* o) { engine::vcall<void>(o, 2); }

// @gow1 0007ccb4  RopeTweaks operator delete (the 0xbc-byte pool)
void rope_tweaks_free(void* p) { mem::pool_free(game::g_rope_skinned_pool, p); }

// @gow1 0007cce4  RopeTweaks operator new: the pool of 0xbc-byte elements, found on first use
void* rope_tweaks_alloc() {
    if (!game::g_rope_skinned_pool) game::g_rope_skinned_pool = vfs::pool_for(0xbc);
    return mem::pool_alloc(game::g_rope_skinned_pool);
}

// ---------------------------------------------------------------------------------------------------------
// anchors

static RopeAnchor* anchor(SkinnedRope* r, s32 n) {
    return reinterpret_cast<RopeAnchor*>(reinterpret_cast<u8*>(r) + 0x5c + n * 0x24);
}

// @gow1 0007c7ac @gow2-twin 00131268  takes the first free anchor (NB: with all 16 in use the PS3 writes a 17th, over the counters)
s32 rope_anchor_add(SkinnedRope* r, f32 dist, f32 width) {
    s32 n = 0;
    for (; n < 16; ++n)
        if (!u32(r->anchors[n].used)) break;
    RopeAnchor* a = anchor(r, n);
    a->used = 1;
    a->width = width;
    a->dist = dist;
    r->settle = 0.0f;
    r->anchor_count = s32(r->anchor_count) + 1;
    return n;
}

// @gow1 0007c820 @gow2-twin 001312dc
void rope_anchor_remove(SkinnedRope* r, s32 n) {
    r->anchors[n].used = 0;
    r->settle = 0.0f;
    r->anchor_count = s32(r->anchor_count) - 1;
}

// @gow1 0007c858 @gow2-twin 00131314
f32 rope_anchor_dist(const SkinnedRope* r, s32 n) { return r->anchors[n].dist; }

// @gow1 0007c878 @gow2-twin 00131334  the point dist along the rope (model units): between the two points around it, the point
// itself when dist falls on the last point's index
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

// @gow1 0007c98c @gow2-twin 00131448
Vec4* rope_anchor_point(Vec4* out, const SkinnedRope* r, s32 n) {
    rope_point_at(out, r, r->anchors[n].dist);
    return out;
}

// @gow1 0007cdac @gow2-twin 001316d8  the distance along the rope closest to target: 16 samples from the nearer end, then 8
// around the best one with an eighth of the step, until the step is below 0.5 or (above 16) below the best
// distance. Returns that distance to the target.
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

// @gow1 0007cfec @gow2-twin 00131500  moves anchor n to dist, pushed off the anchors it would overlap, kept 0.25 from both ends;
// the distance it got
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

// @gow1 0007cd60 @gow2-twin 0013168c  sets anchor n's force (cleared again by the next simulation)
void rope_set_anchor(SkinnedRope* r, u32 n, Vec4 v) {
    RopeAnchor* a = &r->anchors[n];
    a->force.x = v.x;
    a->force.y = v.y;
    a->force.z = v.z;
    a->force.w = v.w;
    r->settle = 0.0f;
}

// @gow1 0007d724 @gow2-twin 00131d3c  whether anchor n can slide by delta (projected on the rope's end-to-end direction) without
// overlapping another anchor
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

// @gow1 0007d8cc @gow2-twin 0013234c  pins the point at or above dist at pos (model units); returns that point's distance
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
// construction

// the world matrix of the rope's joint (the model's cached one when it is current)
static void rope_joint_world(SkinnedRope* r, Mat4* out) {
    engine::Model* m = r->instance->model.get();
    if (u64(m->stamp) == u64(engine::g_xform_stamp))
        std::memcpy(out, &m->world_joints.get()[u32(r->joint)], sizeof *out);
    else
        engine::model_joint_world(out, m, s32(u32(r->joint)));
}

// @gow1 0007d96c  one point per flagged (0x20) child joint of the rope's joint, ordered by their distance from
// it; the points hang straight down from the joint, or reach to the pin when the script pins the rope
void rope_init_points(SkinnedRope* r) {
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
    const f32 segs = f32(s32(count) - 1);   // -1 without child joints (the PS3 loads the constant there)
    const f32 seg = f32(r->script->length) / segs;
    r->count = s32(count);
    r->seg_rest = seg;
    r->length = r->script->length;
    r->seg = seg;
    r->points = static_cast<RopePoint*>(mem::heap_alloc(mem::heap_current(), (count << 6) & 0xffffffc0u, 0x10));
    Mat4 world;
    rope_joint_world(r, &world);
    const f32 k = 0.0625f;
    const f32 x = f32(world.m[12]) * k, y = f32(world.m[13]) * k, z = f32(world.m[14]) * k, w = f32(world.m[15]) * k;
    const RopeScript* s = r->script.get();
    const s32 n = s32(r->count);
    f32 sx, sy, sz, sw;
    if (u32(s->pinned)) {
        const f32 dy = f32(s->pin[1]) - y;
        const f32 dx = f32(s->pin[0]) - x;
        const f32 dz = f32(s->pin[2]) - z;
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

extern const ActorFn k_skinned_rope_vt[];

// @gow1 0007ddd4 @gow1 0007e14c  (C1 / C2) the SCR_RopeSkinned object of script_obj's instance
void rope_skinned_construct(SkinnedRope* r, engine::Obj* script_obj, RopeScript* s) {
    r->vt = k_actor_root_vt;
    r->instance = script_obj->owner;
    r->frame = u32(-1);
    r->script = s;
    r->vt = k_skinned_rope_vt;
    engine::Instance* in = r->instance.get();
    in->flags = u32(in->flags) | 2;
    // the instance's +0xec (its children[13]) is a flag word for ropes
    auto ec = [&]() -> be<u32>& { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(r->instance.get()) + 0xec); };
    // a class 17 child whose +0x48 object has a +0x38 word marks the instance
    for (void* l = in->children[engine::child_slot(17)].get(); l; l = static_cast<bep<void>*>(l)->get()) {
        u8* o = reinterpret_cast<u8*>(engine::obj_from_link(l));
        if (u32(*ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(o + 0x48)) + 0x38)))
            ec() = u32(ec()) | 0x80000000u;
    }
    r->joint = u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(script_obj) + 0x46));
    // the class 15 model part (address math in 32 bits: without a part the bounds pointer is 0x124)
    auto part = [&]() -> u32 {
        const u32 l = addr_of(r->instance->children[engine::child_slot(15)].get());
        return l ? l - 0x14 : 0;
    };
    r->bounds = ptr<RopeBounds>(part() + 0x124);
    u8* p = ptr<u8>(part());
    const u32 e8 = u32(*reinterpret_cast<be<u32>*>(p + 0xe8));
    r->_48 = u32(*ptr<be<u32>>(u32(*ptr<be<u32>>(e8)) + 0x34));
    auto* node = reinterpret_cast<engine::WorldNode*>(p);
    const Mat4* mx = &node->local;
    if (s16(node->joint) != -1) {
        if (u64(node->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(node, engine::g_xform_stamp);
        mx = &node->world;
    }
    r->_18.x = mx->m[8];
    r->_18.w = mx->m[11];
    r->_18.y = mx->m[9];
    r->_18.z = mx->m[10];
    rope_init_points(r);
    be<u32> handle;
    engine::obj_handle_create(&handle, static_cast<engine::HandleTable*>(g_0053a6b4.get()), r->instance.get(), r, 1);
    r->damping = 0.2f;
    for (RopeAnchor& a : r->anchors) {
        a.used = 0;
        a.strength = u32(r->script->pinned) ? 10.0f : 100.0f;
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
    if (u32(s->frozen)) {
        r->flags = kRopeFrozen;
        ec() = u32(ec()) | 0x20;
    } else if (!u32(s->pinned)) {
        ec() = u32(ec()) | 0x10;
    } else {
        Vec4 pos;
        pos.y = f32(s->pin[1]) * 16.0f;
        pos.x = f32(s->pin[0]) * 16.0f;
        pos.z = f32(s->pin[2]) * 16.0f;
        pos.w = 1.0f;
        rope_pin(r, r->length, pos);
        if (u32(s->pin_hold)) {
            r->flags = u32(r->flags) | kRopePinHold;
            ec() = u32(ec()) | 0x40;
        } else {
            ec() = u32(ec()) | 0x80;
        }
    }
    r->tweaks = static_cast<RopeTweaks*>(vfs::template_instance(g_0053ae18.get(), u16(s32(s->tweaks)), true));
}

// the handle of kind 1 on the instance's handle ring (0 if none)
static u32 rope_find_handle(engine::Instance* in) {
    struct Node { bep<Node> next; bep<Node> prev; be<u32> handle; };
    Node* ring = static_cast<Node*>(in->_f4.get());
    if (!ring) return 0;
    for (Node* n = ring->next.get(); n != ring; n = n->next.get())
        if ((u32(n->handle) & 0xe0000000u) == 0x20000000u) return n->handle;
    return 0;
}

// @gow1 0007d178 @gow1 0007d258 @gow2-open 00131918 @gow2-open 001319f8  (complete / base destructor)
void rope_skinned_destruct(SkinnedRope* r) {
    r->vt = k_skinned_rope_vt;
    foe::handle_release(reinterpret_cast<engine::HandleTable*>(g_0053a6b4.get()), rope_find_handle(r->instance.get()));
    mem::free(r->points.get());
    r->vt = k_actor_root_vt;
}

// @gow1 0007d0ac @gow2-open 001315c0  deleting destructor
void rope_skinned_delete(SkinnedRope* r) {
    rope_skinned_destruct(r);
    mem::free(r);
}

// ---------------------------------------------------------------------------------------------------------
// simulation

// a damped spring between a and b (rest length rest): along the unit vector from a to b (w included),
// k * stretch + d * closing speed, added to a's force and taken from b's
static void spring(RopePoint* a, RopePoint* b, f32 rest, f32 k, f32 d) {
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

// @gow1 0007e4c4  one step of dt: the springs, then point 0 follows the joint, the others integrate (force /
// mass, gravity), the pin, then the anchors push the two points around them and brace them to point 0
void rope_step(SkinnedRope* r, f32 dt) {
    const s32 n = s32(r->count);
    const RopeTweaks* t = r->tweaks.get();
    const f32 seg = r->seg_rest;
    const f32 seg2 = seg + seg;
    const f32 k2 = t->spring_k2, d2 = t->spring_d2;
    f32 keep = 1.0f - f32(r->damping);
    // PC (issue #62): the PS3 runs over_sample steps per 1/60 s frame, each keeping (1 - damping) of the speed.
    // Unlocked, a frame has fewer, shorter steps but more of them a second (rope_simulate rounds the count up),
    // so the same share a step took far more speed a second: a pumped swing never got as high (at ~240 FPS
    // 270 units of travel instead of 327; the next rope out of reach). The share for this step's length instead.
    if (engine::g_pc_frames != 1.0f) {
        const s32 os = s32(t->over_sample);
        keep = std::pow(keep, dt * 60.0f * f32(os > 0 ? os : 1));
    }
    RopePoint* pts = r->points.get();
    const f32 k = t->spring_k, d = t->spring_d;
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
        const f32 g = -f32(r->tweaks->gravity);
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
            spring(&pts[0], &pts[i], (seg * fi) * 1.1f, c * f32(r->tweaks->brace_k), c * f32(r->tweaks->brace_d));
        }
        if (i + 1 >= s32(r->count)) continue;
        RopePoint* q = &r->points.get()[i] + 1;
        q->force.x = std::fmaf(frac, f32(a.force.x), f32(q->force.x));
        q->force.y = std::fmaf(frac, f32(a.force.y), f32(q->force.y));
        q->force.z = std::fmaf(frac, f32(a.force.z), f32(q->force.z));
        q->force.w = std::fmaf(frac, f32(a.force.w), f32(q->force.w));
        if (u32(r->flags) & kRopePinned) continue;
        const f32 c = frac * share;
        spring(&pts[0], &pts[i + 1], (seg * f32(i + 1)) * 1.1f, c * f32(r->tweaks->brace_k),
               c * f32(r->tweaks->brace_d));
    }
}

// a row (x, y, z, w) moved into the rope joint's space (inv), the PS3's order of the multiply-adds
static void skin_row(be<f32>* out, f32 x, f32 y, f32 z, f32 w, const Mat4& inv) {
    for (int j = 0; j < 4; ++j)
        out[j] = std::fmaf(z, f32(inv.m[8 + j]), std::fmaf(x, f32(inv.m[j]), y * f32(inv.m[4 + j]))) +
                 w * f32(inv.m[12 + j]);
}

static void cross(f32& ox, f32& oy, f32& oz, f32 ax, f32 ay, f32 az, f32 bx, f32 by, f32 bz) {
    ox = std::fmaf(ay, bz, -(az * by));
    oy = std::fmaf(az, bx, -(ax * bz));
    oz = std::fmaf(ax, by, -(ay * bx));
}

// one point's skin joint: rows (c, 0), (d, dw), (c x d, 0), (16 pos, 1) with d the unit direction down the
// rope (its w left as is) and c = d x (0, uy, uz) made unit
static void skin_joint(Mat4* out, f32 dx, f32 dy, f32 dz, f32 dw, const Vec4& pos, f32 uy, f32 uz, const Mat4& inv) {
    const f32 len = len3(dx, dy, dz);
    if (len != 0.0f) {
        const f32 il = 1.0f / len;
        dz = dz * il;
        dx = dx * il;
        dy = dy * il;
    }
    f32 cx, cy, cz;
    cross(cx, cy, cz, dx, dy, dz, 0.0f, uy, uz);
    const f32 cl = len3(cx, cy, cz);
    if (cl != 0.0f) {
        const f32 il = 1.0f / cl;
        cz = cz * il;
        cx = cx * il;
        cy = cy * il;
    }
    f32 bx, by, bz;
    cross(bx, by, bz, cx, cy, cz, dx, dy, dz);
    skin_row(&out->m[0], cx, cy, cz, 0.0f, inv);
    skin_row(&out->m[4], dx, dy, dz, dw, inv);
    skin_row(&out->m[8], bx, by, bz, 0.0f, inv);
    skin_row(&out->m[12], f32(pos.x) * 16.0f, f32(pos.y) * 16.0f, f32(pos.z) * 16.0f, 1.0f, inv);
}

// @gow1 0007ee58  the frame's simulation: follows the joint, stops after 0.2 s without movement, spreads the
// anchors' weights, runs over_sample steps per 1/60 s, then writes every point's skin joint matrix
void rope_simulate(SkinnedRope* r) {
    Mat4 world;
    rope_joint_world(r, &world);
    const f32 k = 0.0625f;
    const f32 jx = f32(world.m[12]) * k, jy = f32(world.m[13]) * k, jw = f32(world.m[15]) * k, jz = f32(world.m[14]) * k;
    if (f32(r->root.x) != jx || f32(r->root.y) != jy || f32(r->root.z) != jz || f32(r->root.w) != jw) {
        r->settle = 0.0f;
        r->root.x = jx;
        r->root.w = jw;
        r->root.y = jy;
        r->root.z = jz;
    }
    const f32 settle = f32(r->settle) + f32(g_0052b750);
    r->settle = settle;
    if (settle > 0.2f) {
        r->damping = r->tweaks->global_damping;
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
        const f32 mass = r->tweaks->segment_mass;
        for (s32 i = 0; i < n; ++i) pts[i].mass = mass;
    }
    const f32 share = (s32(r->anchor_count) > 2) ? 1.0f / f32(s32(r->anchor_count) - 2) : 1.0f;
    for (RopeAnchor& a : r->anchors) {
        const f32 rate = (f32(a.strength) * 0.5f) * f32(g_0052b750);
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
    const f32 dt = g_0052b750;
    const s32 steps = s32(std::fmaf(dt / 0.0166667f, f32(s32(r->tweaks->over_sample)), 0.99f));
    const f32 sub = dt / f32(steps);
    for (s32 i = 0; i < steps; ++i) rope_step(r, sub);
    for (RopeAnchor& a : r->anchors) {
        a.force.w = 0.0f;
        a.force.x = 0.0f;
        a.force.y = 0.0f;
        a.force.z = 0.0f;
    }
    f32 damp = std::fmaf(f32(g_0052b750) * 0.25f, -0.2f, f32(r->damping));
    r->damping = damp;
    const f32 gd = r->tweaks->global_damping;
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
    skin_joint(pts[0].joint.get(), f32(a.x) - f32(b.x), f32(a.y) - f32(b.y), f32(a.z) - f32(b.z),
               f32(a.w) - f32(b.w), a, uy, uz, inv);
    for (s32 i = 2; i < n; ++i) {
        const Vec4 c = pts[i].pos;
        skin_joint(pts[i - 1].joint.get(), f32(a.x) - f32(c.x), f32(a.y) - f32(c.y), f32(a.z) - f32(c.z),
                   f32(a.w) - f32(c.w), b, uy, uz, inv);
        a = b;
        b = c;
    }
    // the last point (point 1 with two or fewer points: the PS3 does not check the count)
    const s32 lastp = (n - 1 > 1) ? n - 1 : 1;
    const Vec4 c = pts[lastp].pos;
    const Vec4 prev = (n - 1 > 1) ? a : pts[0].pos;
    skin_joint(pts[lastp].joint.get(), f32(prev.x) - f32(c.x), f32(prev.y) - f32(c.y), f32(prev.z) - f32(c.z),
               f32(prev.w) - f32(c.w), c, uy, uz, inv);
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    r->instance->model->stamp = 0;
}

// @gow1 0007ff38 @gow2-open 00134650  SkinnedRope slot 2: once per game frame, simulate and move the bounding sphere
void rope_skinned_update(SkinnedRope* r) {
    if (u32(r->frame) == u32(render::g_video.frame)) return;
    r->frame = u32(render::g_video.frame);
    rope_simulate(r);
    rope_update_bounds(r);
}

const ActorFn k_skinned_rope_vt[] = {   // @gow1 004d1ff8 @gow2-twin 00512c50
    reinterpret_cast<ActorFn>(rope_skinned_destruct), reinterpret_cast<ActorFn>(rope_skinned_delete),
    reinterpret_cast<ActorFn>(rope_skinned_update), reinterpret_cast<ActorFn>(rope_skinned_slot3),
};

// @gow1 0007ca50  the bounding sphere: centred between the first and the last point, its radius half their
// distance or half the script's length (whichever is larger) plus 1.6, all in 1/16 units, moved into the
// joint's space
void rope_update_bounds(SkinnedRope* r) {
    const RopePoint* first = r->points.get();
    const RopePoint* last = first + (u32(r->count) - 1);
    const f32 half = 0.5f, scale = 16.0f;
    const f32 rest = f32(r->script->length) * half * scale;
    const f32 dx = f32(first->pos.x) - f32(last->pos.x);
    const f32 dy = f32(first->pos.y) - f32(last->pos.y);
    const f32 dz = f32(first->pos.z) - f32(last->pos.z);
    const f32 cx = ((f32(first->pos.x) + f32(last->pos.x)) * half) * scale;
    const f32 cy = ((f32(first->pos.y) + f32(last->pos.y)) * half) * scale;
    const f32 cz = ((f32(first->pos.z) + f32(last->pos.z)) * half) * scale;
    const f32 cw = ((f32(first->pos.w) + f32(last->pos.w)) * half) * scale;
    f32 radius = (len3(dx, dy, dz) * half) * scale;
    if (!(radius > rest)) radius = rest;
    // the space is the model part's joint (+0x48, 0x7cb38), not the rope's own joint (+0x40) as the other
    // rope_joint_world users take (checked against the asm)
    Mat4 world;
    {
        engine::Model* m = r->instance->model.get();
        const u32 j = u32(r->_48);
        if (u64(m->stamp) == u64(engine::g_xform_stamp))
            std::memcpy(&world, &m->world_joints.get()[j], sizeof world);
        else
            engine::model_joint_world(&world, m, s32(j));
    }
    Mat4 inv;
    render::mat4_inverse_rigid(&inv, &world);
    auto I = [&](u32 k) { return f32(inv.m[k]); };
    RopeBounds* b = r->bounds.get();
    b->radius = radius + 1.6f;
    b->centre[0] = std::fmaf(cw, I(12), std::fmaf(cz, I(8), std::fmaf(cx, I(0), cy * I(4))));
    b->centre[1] = std::fmaf(cw, I(13), std::fmaf(cz, I(9), std::fmaf(cx, I(1), cy * I(5))));
    b->centre[2] = std::fmaf(cw, I(14), std::fmaf(cz, I(10), std::fmaf(cx, I(2), cy * I(6))));
}

// @gow1 0007ff98
void rope_nop_0(void*) {}
// @gow1 0007ff9c
void rope_nop_1(void*) {}
// @gow1 0007ffa0
void rope_nop_2(void*) {}
// @gow1 0007ffa4
void rope_nop_3(void*) {}

// ---------------------------------------------------------------------------------------------------------
// the joint matrix set's table slots, SCR_RopeSkinned's first run and the "Rope" tweak template's slots
//

// @gow1 003574ac  RopeJointSet slot 0 (GOW2 0x3a0fb4 is the reactive kind 8 destructor, 0x3a0ee0 phys_actor_destruct2 in game/creature2.cpp)
void rope_joint_set_destruct(RopeJointSet* s) {
    s->vt = k_rope_joint_set_vt;
    engine::channel_set_destruct(reinterpret_cast<engine::ChannelSet*>(s));
}

// @gow1 00357468 @gow2-open 003a0e9c  slot 1
void rope_joint_set_destroy(RopeJointSet* s) {
    rope_joint_set_destruct(s);
    mem::free(s);
}

// @gow1 003574dc  SkinnedRope slot 3: nothing
void rope_skinned_slot3(SkinnedRope*) {}

// @gow1 00357678  SCR_RopeSkinned's run: the rope's slot 2 (rope_skinned_update)
void scr_rope_skinned_run(engine::C4Obj* o) { rope_call_slot2(o->type_state.get()); }

// the release (the same code as SCR_Fog's 0x3577b4 copy): the state destroyed
static void scr_rope_skinned_release(engine::C4Obj* o) {
    if (void* r = o->type_state.get()) engine::vcall<void>(r, 1);
    o->type_state = nullptr;
}

// @gow1 00357d78  SCR_RopeSkinned's first run: the rope made (0x2b8 bytes) over the script's words
void scr_rope_skinned_first_run(engine::C4Obj* o) {
    if (!o->type_state) {
        auto* s = reinterpret_cast<RopeScript*>(o->data.get() + u32(o->data_offset));
        auto* r = static_cast<SkinnedRope*>(mem::heap_alloc(mem::heap_current(), 0x2b8, 0x10));
        rope_skinned_construct(r, o, s);
        o->type_state = r;
    }
    o->release = scr_rope_skinned_release;
    if (!(u16(o->state) & 4)) return;
    engine::Instance* owner = o->owner.get();
    if (owner && (u16(owner->state) & 1)) return;
    o->run = scr_rope_skinned_run;
    if (s16(o->delay) < 0) return;
    rope_call_slot2(o->type_state.get());
}

// ---- the template's instances' directory (table 0x4d2050)

void rope_dir_destruct(vfs::Object* o);
void rope_dir_destroy(vfs::Object* o);
void rope_dir_changed(vfs::InstanceDir* d);

static const vfs::InstanceDirVt& rope_dir_vt() {   // @gow1 004d2050
    static const vfs::InstanceDirVt vt = [] {
        vfs::InstanceDirVt v = vfs::k_instance_dir_vt;
        v.dtor = rope_dir_destruct;
        v.destroy = rope_dir_destroy;
        v.changed = rope_dir_changed;
        return v;
    }();
    return vt;
}

// @gow1 00357bf0  (the instance directory's destructor, the rope table stored first)
void rope_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 00357c9c
void rope_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
// @gow1 003576cc  a value changed: the tweaks stamped with the frame
void rope_dir_changed(vfs::InstanceDir* d) { rope_tweaks_touch(static_cast<RopeTweaks*>(d->instance.get())); }

// the instances' table 0x4d2010 (its destructors are game_templates_b.cpp's)
static const vfs::TemplateInstanceVt& rope_instance_vt() {   // @gow1 004d2010
    static const vfs::TemplateInstanceVt vt = {game::game_instance_destruct, game::rope_instance_destroy,
                                               vfs::instance_nothing};
    return vt;
}

// the directory made and the defaults set (the PS3 also formats "<path>/<name>" for them; unused)
static void rope_instance_attach(vfs::TweakTemplate* t, const char* path, const char* name, RopeTweaks* tw) {
    vfs::instance_dir_create(path, name, t, tw, &rope_dir_vt());
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);   // @lib gow1 00324880 sprintf
    rope_tweaks_defaults(tw);
}

// @gow1 003579ec  template slot 0x10: a new instance (from the 0xbc pool, on the templates' heap)
vfs::TemplateInstance* rope_template_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* tw = static_cast<RopeTweaks*>(rope_tweaks_alloc());
    tw->vt = &vfs::g_template_instance_vt;
    tw->ref_num = u16(ref_num);
    tw->vt = &rope_instance_vt();
    std::memset(tw->_04, 0, sizeof tw->_04);
    tw->dir_block = nullptr;
    tw->dir_pool = nullptr;
    tw->uses = 0;
    rope_instance_attach(t, path, name, tw);
    mem::heap_pop();
    tw->uses = u16(u16(tw->uses) + 1);
    return tw;
}

// @gow1 00357818  template slot 0x14: another directory for an instance (one more use)
void rope_template_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* inst) {
    inst->uses = u16(u16(inst->uses) + 1);
    rope_instance_attach(t, path, name, static_cast<RopeTweaks*>(inst));
}

}  // namespace gowc::rope
