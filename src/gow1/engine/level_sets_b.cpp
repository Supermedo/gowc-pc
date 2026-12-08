// SuperMedo God of War Collection PC - decompiled GOW1: class 4 level leftovers: the
// pause / resume walks of class 4's object table 0x4d4ab8 (over the class 4 node tree) and the destructors
// of the class 4 level's base tables 0x4d4b30, 0x4d4ba8 and 0x4d4c20 (set on the way while one is made
// or destroyed).
#include "gowc/game.h"
#include <cmath>

#include "gow1/engine/model.h"
#include "gow1/engine/world_level.h"
#include "gow1/render/view.h"
#include "gow1/mem/heap.h"


namespace gowc::engine {

namespace {

// the class 4 node tree: a node's ring link is its header's +8; its children ring at +0x24
struct C4Ring {
    bep<C4Ring> next, prev;
};
ObjHdr* c4_node_of(C4Ring* link) { return link ? reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(link) - 8) : nullptr; }
C4Ring* c4_children(const void* node) { return *reinterpret_cast<const bep<C4Ring>*>(static_cast<const u8*>(node) + 0x24); }

// the PS3's 32-deep pre-order walk: each node visited, then its children, then its next sibling
template <class F>
void c4_walk(ObjClass* c, F visit) {
    struct Frame {
        C4Ring* head;
        C4Ring* cursor;
    };
    Frame stack[32];
    C4Ring* ring = c4_children(reinterpret_cast<NodeLevel*>(c)->root.get());   // (the root read unchecked)
    if (!ring || ring->next.get() == ring) return;
    s32 top = 0;
    stack[0] = {ring, ring->next.get()};
    while (top >= 0) {
        ObjHdr* h = c4_node_of(stack[top].cursor);
        visit(h);
        C4Ring* kids = c4_children(c4_node_of(stack[top].cursor));
        if (kids && kids->next.get() != kids) {
            ++top;
            stack[top] = {kids, kids->next.get()};
            continue;
        }
        stack[top].cursor = stack[top].cursor->next.get();
        while (stack[top].cursor == stack[top].head) {
            if (--top < 0) return;
            stack[top].cursor = stack[top].cursor->next.get();
        }
    }
}

}  // namespace

// @gow1 00384f38  slot 0x30: every class 4 node paused if it is new (state bit 5 copied into bit 4)
void c4_obj_pause_all(ObjClass* c) {
    c4_walk(c, [](ObjHdr* h) {
        const u16 s = h->state;
        h->state = u16(s | ((s >> 1) & kObjStatePaused));
    });
}

// @gow1 00384d94  slot 0x34: every class 4 node unpaused
void c4_obj_resume_all(ObjClass* c) {
    c4_walk(c, [](ObjHdr* h) { h->state = u16(u16(h->state) & ~kObjStatePaused); });
}

// ---- base table destructors

// @gow1 00384b20 @gow2 0041cf10  table 0x4d4b30 slot 0: the sub-level ring emptied (as node_level_dtor)
void c4_level_base_dtor(ObjClass* c) { node_level_dtor(c); }
// @gow1 00384a78 @gow2 0041ce68  slot 1
void c4_level_base_destroy_self(ObjClass* c) { node_level_destroy_self(c); }

// @gow1 00384954 @gow2 0041cfe8 @gow1 00384614 @gow2 0041cc94  tables 0x4d4ba8 / 0x4d4c20 slot 0: only the root base's table
void level_base_root_dtor(ObjClass* c) { c->vt = &g_obj_class_root_vt; }
// @gow1 00384620 @gow2 0041cfac @gow1 003845e4 @gow2 0041cc64 @gow1 00387728 @gow2 0041fcd8 @gow1 0038b838 @gow2 00423c74  slot 1 (the last two: more copies)
void level_base_root_destroy_self(ObjClass* c) {
    level_base_root_dtor(c);
    mem::free_checked(c);
}

// @gow1 003853c8  slot 0x0c of class 4's level bases 0x4d4b30 / 0x4d4ba8: the same
// pre-order walk, but each node is stepped past (its children pushed, or the cursor moved on) before it is
// handled: a live one (not paused) updated (slot 0x1c), a dying one (state bits 0/1) deactivated (slot 0x20)
void c4_level_base_update_all(ObjClass* c) {
    struct Frame {
        C4Ring* head;
        C4Ring* cursor;
    };
    Frame stack[32];
    s32 top = -1;
    C4Ring* ring = c4_children(reinterpret_cast<NodeLevel*>(c)->root.get());   // (the root read unchecked)
    if (ring && ring->next.get() != ring) {
        top = 0;
        stack[0] = {ring, ring->next.get()};
    }
    while (top >= 0) {
        ObjHdr* h = c4_node_of(stack[top].cursor);
        C4Ring* kids = c4_children(c4_node_of(stack[top].cursor));
        if (kids && kids->next.get() != kids) {
            ++top;
            stack[top] = {kids, kids->next.get()};
        } else {
            stack[top].cursor = stack[top].cursor->next.get();
            while (stack[top].cursor == stack[top].head) {
                if (--top < 0) break;
                stack[top].cursor = stack[top].cursor->next.get();
            }
        }
        const u16 s = h->state;
        if (s & kObjStatePaused) continue;
        if (s & 3) c->vt->deactivate(c, h);
        else c->vt->update(c, h);
    }
}

// the class 4 level bases' own register and can_deactivate

namespace {
// 1 when the class of `k` has a level in its current bank at k's slot
bool c4_has_level(const ObjHdr* k) {
    const u8* set = reinterpret_cast<const u8*>(g_006cffd0[u16(obj_class(k->id))].get());
    const u32 bank = *reinterpret_cast<const be<u32>*>(set + 0x44);
    const u32 slots = *ptr<be<u32>>(u32(*reinterpret_cast<const be<u32>*>(set + 0x24)) + bank * 0xc);
    return u32(*ptr<be<u32>>(slots + u32(u16(k->slot)) * 4)) != 0;
}
}  // namespace

// @gow1 0038309c @gow2 0041ae04  slot 0x60 of the bases 0x4d4b30 / 0x4d4ba8: an object being destroyed first takes its
// children (ring +0x24) down with it, those whose class has a level at their slot: marked kill | destroy and
// deactivated through this class; always true
bool c4_base_can_deactivate(ObjClass* c, ObjHdr* o) {
    if (!(u16(o->state) & kObjStateDestroy)) return true;
    ObjLink* head = reinterpret_cast<bep<ObjLink>*>(reinterpret_cast<u8*>(o) + 0x24)->get();
    if (!head) return true;
    for (ObjLink* l = head->next.get(); l != head;) {
        ObjHdr* k = l ? obj_from_active_link(l) : nullptr;
        l = l->next.get();
        if (!c4_has_level(k)) continue;
        k->state = u16(u16(k->state) | 3);
        c->vt->deactivate(c, k);
    }
    return true;
}

// @gow1 003835fc @gow2 0041d044  slot 8 of the bases 0x4d4ba8 / 0x4d4c20: the root node (0x28 bytes, from the root
// definition slot 0x38 gives) made with an empty child ring and pushed on the node stack; the level
// registered as its class's object (as obj_class_register)
void c4_base_register(ObjClass* c) {
    auto* l = reinterpret_cast<NodeLevel*>(c);
    l->root_def = ptr<const ObjDef>(l->vt->slot_38(c));   // (the PS3 passes a second argument, 0)
    u8* n = static_cast<u8*>(mem::alloc(0x28));
    const ObjDef* d = l->root_def;
    auto* h = reinterpret_cast<ObjHdr*>(n);
    h->id = (u32(d->id) & 0x0fffffff) | 0x40000000;
    h->state = kObjStateNew;
    h->next = nullptr;
    h->prev = nullptr;
    *reinterpret_cast<bep<const ObjDef>*>(n + 0x1c) = d;
    h->guard = 0xdeadbeef;
    *reinterpret_cast<be<u32>*>(n + 0x18) = 0;
    *reinterpret_cast<be<u32>*>(n + 0x24) = 0;
    *reinterpret_cast<be<u32>*>(n + 0x20) = 0;
    l->root = n;
    auto* head = static_cast<u8*>(mem::alloc(0xc));
    *reinterpret_cast<be<u32>*>(head + 4) = addr_of(head);
    *reinterpret_cast<be<u32>*>(head + 0) = addr_of(head);
    *reinterpret_cast<be<u32>*>(head + 8) = addr_of(head);
    *reinterpret_cast<be<u32>*>(n + 0x24) = addr_of(head);
#if GOWC_GAME == 2
    // GOW2 keeps the node stack's top as a byte at +0x6c (lbz / extsb / stb)
    s8& top = reinterpret_cast<s8*>(l)[0x6c];
    top = s8(top + 1);
    l->nodes[s32(top)] = l->root.get();
#else
    l->node_top = s32(l->node_top) + 1;
    l->nodes[s32(l->node_top)] = l->root.get();
#endif
    g_006cffd0[obj_type(l->hdr.id)] = c;
}

}  // namespace gowc::engine

// ==== class 20 (waypoints), 

namespace gowc::engine {

namespace {
// p (a row vector) times m, each component fused as fma(w, m[12+j], fma(z, m[8+j], fma(x, m[j], y * m[4+j])))
void row_times(f32& x, f32& y, f32& z, f32& w, const Mat4& mat) {
    auto m = [&mat](u32 i) { return f32(mat.m[i]); };
    const f32 x0 = std::fmaf(x, m(0), y * m(4));
    const f32 w0 = std::fmaf(x, m(3), y * m(7));
    const f32 y0 = std::fmaf(x, m(1), y * m(5));
    const f32 z0 = std::fmaf(x, m(2), y * m(6));
    const f32 x1 = std::fmaf(z, m(8), x0);
    const f32 w1 = std::fmaf(z, m(11), w0);
    const f32 y1 = std::fmaf(z, m(9), y0);
    const f32 z1 = std::fmaf(z, m(10), z0);
    const f32 ww = w;
    x = std::fmaf(ww, m(12), x1);
    w = std::fmaf(ww, m(15), w1);
    y = std::fmaf(ww, m(13), y1);
    z = std::fmaf(ww, m(14), z1);
}
}  // namespace

// The inverse of waypoint_point (0x1d14e4): a world point into the waypoint's frame. For a moving waypoint
// (its def's +0x20 +8 set) on an instance with a model: through the inverse of the model's root (its root
// joint's matrix when the skeleton's +0x18 is negative), then the inverse of the instance's local matrix
// (its world one, brought up to date, when it follows a joint). Otherwise the point as given.
// @gow1 001d12a0
Vec4* waypoint_point_local(Vec4* out, const u8* wp, Vec4 p) {
    auto word = [](const u8* q, u32 off) { return u32(*reinterpret_cast<const be<u32>*>(q + off)); };
    f32 x = p.x, y = p.y, z = p.z, w = p.w;
    if (word(ptr<u8>(word(wp, 0x20)), 8) != 0 && word(wp, 0x18) != 0 &&
        ptr<Instance>(word(wp, 0x18))->model) {
        Model* m = ptr<Instance>(word(wp, 0x18))->model.get();
        const Mat4* root = &m->root;
        if (s32(*reinterpret_cast<const be<s32>*>(m->skel.get() + 0x18)) < 0)
            root = &m->local_joints.get()[u16(m->root_joint)];
        Mat4 inv;
        render::mat4_inverse_affine(&inv, root);
        row_times(x, y, z, w, inv);
        auto* in = ptr<Instance>(word(wp, 0x18));
        const Mat4* n = &in->local;
        if (s16(in->joint) != -1) {
            if (u64(in->stamp) != u64(g_xform_stamp)) node_update_world(in, g_xform_stamp);
            n = &in->world;
        }
        Mat4 inv2;
        render::mat4_inverse_affine(&inv2, n);
        row_times(x, y, z, w, inv2);
    }
    out->w = w;
    out->z = z;
    out->y = y;
    out->x = x;
    return out;
}

}  // namespace gowc::engine
