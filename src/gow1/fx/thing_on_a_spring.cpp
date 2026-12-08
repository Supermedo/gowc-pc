// SuperMedo God of War Collection PC - decompiled GOW1: SCR_ThingOnASpring (code unit 0x99b84..0x9aa4c and the
// script type's entry points at 0x359b9c / 0x359ba0 / 0x359bfc): a chain of joints that trails behind a
// moving joint like a spring (the Medusa gaze beam runs it, magic/medusa_gaze.cpp).
//
// The object names one joint of its owner (the object's +0x46); the chain is that joint's flagged (0x20)
// child joints, nearest first. Each frame every chain joint swings towards the line from the joint before
// it (stiffer the more it is bent) and keeps its rest distance; the joints' local matrices are written
// directly and the model's world joints are marked stale.
#include "gow1/fx/thing_on_a_spring.h"

#include <cmath>

#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/magic/magic.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "gow1/rope/float_skiplist.h"

extern "C" gowc::u8 g_00505710[8];   // the GlobGame "Thing On A Spring Factor" 1 and 2 (20, 0.05)

namespace gowc::game {
extern mem::Pool* g_tu_00092efc_pool;   // effects_misc.cpp
}

namespace gowc::fx {

using engine::C4Obj;
using engine::Instance;
using engine::Mat4;
using engine::Model;
using engine::Vec4;
using magic::fld;

// one joint of the chain (0x20 bytes)
struct SpringPoint {
    Vec4 pos;              // 0x00 its world position
    be<f32> rest;          // 0x10 its rest distance from the joint before it
    bep<Mat4> local;       // 0x14 its local matrix (written by the frame)
    be<u32> joint;         // 0x18
    be<u32> _1c;
};
GOWC_SIZE(SpringPoint, 0x20);

// the script type's state (0x14 bytes)
struct Spring {
    bep<Instance> owner;          // 0x00
    be<u32> joint;                // 0x04 the joint the chain hangs from (the object's +0x46)
    be<f32> length;               // 0x08 the chain's rest length
    be<s32> count;                // 0x0c
    bep<SpringPoint> points;      // 0x10 [0] the first chain joint (it follows its own joint)
};
GOWC_SIZE(Spring, 0x14);

namespace {

const Mat4& world_joint(Model* m, u32 j) {
    if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
    return m->world_joints.get()[j];
}

f32 len3(f32 x, f32 y, f32 z) { return std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); }

}  // namespace

// @gow1 00099b84  the "Sold" template instances' delete (game_templates.cpp's 0x359590 calls it)
void sold_instance_delete(void* p) { mem::pool_free(game::g_tu_00092efc_pool, p); }

// @gow1 00099d70 @gow1 00099d98
void spring_destruct(Spring* s) { mem::free(s->points.get()); }

// @gow1 00099e1c  the chain joints (all but the first) back at their joints' world positions
void spring_reset(Spring* s) {
    const s32 n = s->count;
    Model* m = s->owner->model.get();
    for (s32 i = 1; i < n; ++i) {
        SpringPoint* p = &s->points.get()[i];
        const Mat4& w = world_joint(m, p->joint);
        p->pos.y = f32(w.m[13]);
        p->pos.w = f32(w.m[15]);
        p->pos.x = f32(w.m[12]);
        p->pos.z = f32(w.m[14]);
    }
}

// @gow1 00099f04  the object's enter callback
void spring_obj_enter(C4Obj* o) { spring_reset(static_cast<Spring*>(o->type_state.get())); }

// @gow1 00099f0c  the chain: the joint's flagged children sorted by distance (nearest first), each with its
// world position and its distance from the one before; returns the summed distances
f32 spring_build(Spring* s) {
    Model* m = s->owner->model.get();
    const u32 joint = s->joint;
    Mat4* locals = m->local_joints.get();
    const engine::JointDef* defs = m->joints.get();
    const Mat4 root = world_joint(m, joint);
    const f32 rx = root.m[12], ry = root.m[13], rz = root.m[14];
    s16 c = defs[joint].child;
    rope::FloatSkipList list;
    list.update = nullptr;
    list.head = nullptr;
    rope::float_skiplist_init(&list, 1);
    u32 count = 0;
    for (; c != -1; c = defs[c].sibling) {
        if (!(u32(defs[c].flags) & 0x20)) continue;
        ++count;
        const Mat4& w = world_joint(m, u32(c));
        be<f32> key;
        key = -len3(f32(w.m[12]) - rx, f32(w.m[13]) - ry, f32(w.m[14]) - rz);
        rope::float_skiplist_insert(&list, &key, &locals[c]);
    }
    s->count = s32(count);
    s->points = static_cast<SpringPoint*>(mem::heap_alloc(mem::heap_current(), (count << 5) & 0xffffffe0u, 0x10));
    f32 total = 0.0f;
    if (rope::FloatSkipNode* head = list.head.get()) {
        f32 px = rx, py = ry, pz = rz;
        s32 i = 0;
        for (rope::FloatSkipNode* n = head->next[0].get(); n; n = n->next[0].get(), ++i) {
            SpringPoint* p = &s->points.get()[i];
            p->local = static_cast<Mat4*>(n->value.get());
            const u32 j = u32(s32(addr_of(n->value.get()) - addr_of(locals)) >> 6);
            const Mat4& w = world_joint(m, j);
            const f32 x = w.m[12], y = w.m[13], z = w.m[14], ww = w.m[15];
            const f32 d = len3(x - px, y - py, z - pz);
            px = x, py = y, pz = z;
            p->rest = d;
            total = total + d;
            p->pos.w = ww;
            p->pos.x = x;
            p->pos.y = y;
            p->pos.z = z;
            p->joint = j;
        }
    }
    if (list.head) rope::float_skiplist_free(&list);
    return total;
}

// @gow1 0009a40c @gow1 0009a460  the chain of the object's joint; the enter callback
void spring_construct(Spring* s, C4Obj* o) {
    s->owner = o->owner.get();
    s->joint = u32(u16(o->_46));
    s->length = spring_build(s);
    o->enter = reinterpret_cast<void*>(spring_obj_enter);
}

// @gow1 0009a4b4  one frame: the first chain joint follows its joint; each next one takes the direction from
// it towards the joint before it, bent back towards the previous direction (by 20 * (1 - cos) + 0.05), sits
// its rest distance away along that direction, and gets an orthonormal basis (row 2 the direction, row 0
// across the previous row 1) written as its local matrix (relative to the hanging joint)
void spring_frame(Spring* s) {
    Model* m = s->owner->model.get();
    Mat4 ortho, inv;
    engine::mat4_orthonormalize(&ortho, &world_joint(m, s->joint));
    render::mat4_inverse_rigid(&inv, &ortho);

    SpringPoint* first = s->points.get();
    const Mat4 w = world_joint(m, first->joint);
    first->pos.x = f32(w.m[12]);
    first->pos.w = f32(w.m[15]);
    first->pos.y = f32(w.m[13]);
    first->pos.z = f32(w.m[14]);
    const s32 n = s->count;
    if (n > 1) {
        // the joint before: its row 1, its row 2 (with w) and its position
        f32 r1x = w.m[4], r1y = w.m[5], r1z = w.m[6];
        f32 r2x = w.m[8], r2y = w.m[9], r2z = w.m[10], r2w = w.m[11];
        f32 px = w.m[12], py = w.m[13], pz = w.m[14], pw = w.m[15];
        const f32 k_bend = fld<be<f32>>(g_00505710, 0), k_min = fld<be<f32>>(g_00505710, 4);
        for (s32 i = 1; i < n; ++i) {
            SpringPoint* q = &s->points.get()[i];
            const f32 dy = py - f32(q->pos.y);
            const f32 dx = px - f32(q->pos.x);
            const f32 dz = pz - f32(q->pos.z);
            const f32 qw = q->pos.w;
            f32 ux = dx, uy = dy, uz = dz;
            f32 len = len3(dx, dy, dz);
            if (len != 0.0f) {
                const f32 inv_len = 1.0f / len;
                uz = dz * inv_len;
                ux = dx * inv_len;
                uy = dy * inv_len;
            }
            const f32 dot = std::fmaf(r2z, uz, std::fmaf(r2x, ux, r2y * uy));
            const f32 dw = pw - qw;
            const f32 t = std::fmaf(1.0f - dot, k_bend, k_min);
            const f32 ay = std::fmaf(r2y, t, uy);
            const f32 ax = std::fmaf(r2x, t, ux);
            const f32 az = std::fmaf(r2z, t, uz);
            const f32 nw = std::fmaf(r2w, t, dw);
            f32 nx = ax, ny = ay, nz = az;   // the new row 2
            len = len3(ax, ay, az);
            if (len != 0.0f) {
                const f32 inv_len = 1.0f / len;
                nz = az * inv_len;
                nx = ax * inv_len;
                ny = ay * inv_len;
            }
            const f32 rest = q->rest;
            const f32 cy = std::fmaf(r1z, nx, -(r1x * nz));
            const f32 cx = std::fmaf(r1y, nz, -(r1z * ny));
            const f32 cz = std::fmaf(r1x, ny, -(r1y * nx));
            const f32 qpw = pw - nw * rest;
            const f32 qpx = px - nx * rest;
            const f32 qpy = py - ny * rest;
            const f32 qpz = pz - nz * rest;
            f32 r0x = cx, r0y = cy, r0z = cz;   // row 1 x row 2
            len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
            if (len != 0.0f) {
                const f32 inv_len = 1.0f / len;
                r0z = cz * inv_len;
                r0x = cx * inv_len;
                r0y = cy * inv_len;
            }
            Mat4 basis;
            basis.m[0] = r0x;
            basis.m[1] = r0y;
            basis.m[2] = r0z;
            basis.m[3] = 0.0f;
            const f32 b1y = std::fmaf(nz, r0x, -(nx * r0z));
            const f32 b1x = std::fmaf(ny, r0z, -(nz * r0y));
            const f32 b1z = std::fmaf(nx, r0y, -(ny * r0x));
            basis.m[4] = b1x;
            basis.m[5] = b1y;
            basis.m[6] = b1z;
            basis.m[7] = 0.0f;
            basis.m[8] = nx;
            basis.m[9] = ny;
            basis.m[10] = nz;
            basis.m[11] = nw;
            basis.m[12] = qpx;
            basis.m[13] = qpy;
            basis.m[14] = qpz;
            basis.m[15] = qpw;
            Mat4 local;
            render::mat4_mul(&local, &basis, &inv);
            *q->local.get() = local;
            q->pos.x = qpx;
            q->pos.y = qpy;
            q->pos.w = qpw;
            q->pos.z = qpz;
            r1x = b1x, r1y = b1y, r1z = b1z;
            r2x = nx, r2y = ny, r2z = nz, r2w = nw;
            px = qpx, py = qpy, pz = qpz, pw = qpw;
        }
    }
    engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
    m->stamp = 0;
}

// @gow1 0009a9e0  a frame, then the owner's model gets 1.5 * the rest length at +0x128 (the beam length)
void spring_frame_beam(Spring* s) {
    spring_frame(s);
    const u32 link = addr_of(s->owner->children[engine::child_slot(15)].get());
    u8* model = link ? ptr<u8>(link - 0x14) : nullptr;
    fld<be<f32>>(model, 0x128) = f32(s->length) * 1.5f;
}

// @gow1 00359b9c @gow2-twin 003b60a4 @gow2-twin 003b6454 @gow2-twin 003b69f0  the run (nothing: the gaze runs the chain itself)
void scr_spring_run(C4Obj*) {}

// @gow1 00359ba0
void scr_spring_release(C4Obj* o) {
    if (auto* s = static_cast<Spring*>(o->type_state.get())) {
        spring_destruct(s);
        mem::free_checked(s);
    }
    o->type_state = nullptr;
}

// @gow1 00359bfc  the state made on the first run; the (empty) run installed while the object runs
void scr_spring_first_run(C4Obj* o) {
    if (!o->type_state) {
        auto* s = static_cast<Spring*>(mem::alloc(sizeof(Spring)));
        spring_construct(s, o);
        o->type_state = s;
    }
    o->release = scr_spring_release;
    if (!(u16(o->state) & 4)) return;
    Instance* owner = o->owner.get();
    if (owner && (u16(owner->state) & 1)) return;
    o->run = scr_spring_run;
}

}  // namespace gowc::fx

