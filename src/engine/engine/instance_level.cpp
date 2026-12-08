// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: an instance level's enter callback and
// its slots 0x5c / 0x60 / 0x64 (moved from src/gow1/engine/world_class.cpp).
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

namespace {
LevelLinkRing* ring_head(NodeLevel* l) { return reinterpret_cast<LevelLinkRing*>(&l->ring_next); }
void activate_hdr(ObjHdr* h) {
    if (!h) return;
    ObjClass* m = obj_class_of(h);
    m->vt->activate(m, h);
}
}  // namespace

// @gow1 0015ad84 @gow2 0024eed8  the world level a class 4 object's level was made in (that level's +0x88); its +8 flags
// say whether it is being torn down (moved from src/gow1/engine/instance.cpp)
ObjClass* c4_obj_parent_level(ObjHdr* o) {
    ObjClass* c = g_006cffd0[4].get();
    return static_cast<NodeLevel*>(c->vt->slot_50(c, o))->parent.get();
}

// @gow1 0015d4e4 @gow2 002520fc  the level's enter callback (instance_level_enter) and its argument
void instance_level_set_callback(InstanceLevel* l, u32 fn, u32 arg) {
    l->_a0 = arg;
    l->_9c = fn;
}

// what an instance level's handler (_9c) is told: 0x79 entered, 0x7a left
struct LevelEvent {
    be<u16> kind;   // 0x00
    u8 _02[2];
    be<u32> _04, _08, _0c, _10;
};
// @gow1 0015d508 @gow2 00252120
void instance_level_enter(InstanceLevel* l, void* ctx) {
    if (u32(l->_9c)) {
        reinterpret_cast<void (*)(InstanceLevel*, void*, u32)>(ptr(u32(l->_9c)))(l, ctx, u32(l->_a0));
    }
}

// @gow1 0015e92c @gow2 002541bc
bool instance_level_can_activate(ObjClass*, ObjHdr* o) {
    InstanceLevel* l = o ? reinterpret_cast<InstanceLevel*>(sub_of_hdr(o)) : nullptr;
    l->_78 = u32(l->_78) + 1;
    if (u16(o->state) & kObjStateActive) return false;
    LevelLinkRing* head = ring_head(static_cast<NodeLevel*>(l));
    for (LevelLinkRing* n = head->next; n != head; n = n->next) {
        if (ObjClass* child = n->object.get()) activate_hdr(&child->hdr);
    }
    LevelEvent ev{};
    ev.kind = 0x79;   // entered
    instance_level_enter(l, &ev);
    return true;
}

// @gow1 0015eb04 @gow2 00254394  slot 0x60: let go only by its last user (_78): then its objects still active are
// deactivated and the level's handler told (0x7a); while others use it: false (and a level marked for
// destruction counts one user less in _74)
bool instance_level_can_deactivate(ObjClass*, ObjHdr* o) {
    InstanceLevel* l = o ? reinterpret_cast<InstanceLevel*>(sub_of_hdr(o)) : nullptr;
    l->_78 = u32(l->_78) - 1;
    if (u32(l->_78) != 0) {
        if (u16(o->state) & kObjStateDestroy) l->_74 = u32(l->_74) - 1;
        return false;
    }
    LevelLinkRing* head = ring_head(static_cast<NodeLevel*>(l));
    for (LevelLinkRing* n = head->next; n != head;) {
        LevelLinkRing* next = n->next;
        ObjClass* child = n->object.get();
        ObjHdr* h = child ? &child->hdr : nullptr;
        if (h && (u16(h->state) & kObjStateActive)) {   // (the PS3 reads a null one at 4)
            ObjClass* m = obj_class_of(h);
            m->vt->deactivate(m, h);
        }
        n = next;
    }
    LevelEvent ev{};
    ev.kind = 0x7a;   // left
    instance_level_enter(l, &ev);
    return true;
}

// @gow1 0015f61c @gow2 00254f74  slot 0x5c: the level's handler always told (0x7b); the last definition gone (_74), the
// common free
bool instance_level_can_free(ObjClass* c, ObjHdr* o) {
    InstanceLevel* l = o ? reinterpret_cast<InstanceLevel*>(sub_of_hdr(o)) : nullptr;
    LevelEvent ev{};
    ev.kind = 0x7b;   // freed
    instance_level_enter(l, &ev);
    l->_74 = u32(l->_74) - 1;
    if (u32(l->_74) != 0) return false;
    level_free_common(c, o, ring_head(static_cast<NodeLevel*>(l)), s32(l->_20), l->def.get());
    return true;
}

// @gow1 00388b6c @gow2 00421164  slot 0x10: every instance of the tree marked kill + destroy and deactivated (pre-order;
// when one goes the walk starts again from the root, the tree having changed), then the root node with its
// child ring freed, the root definition freed and the manager table entry cleared if it is this level (GOW2 keeps the
// walk's stack index in a byte: the same walk)
void instance_level_obj_shutdown(ObjClass* c) {
    auto* l = reinterpret_cast<InstanceLevel*>(c);
    struct Frame {
        LevelNodeRing* head;
        LevelNodeRing* cursor;
    };
    Frame stack[32];
    s32 top = -1;
    auto start = [&] {
        top = -1;
        auto* root = static_cast<LevelNode*>(l->root.get());
        LevelNodeRing* r = root ? root->children.get() : nullptr;   // (the PS3 reads the root unchecked)
        if (r && r->next.get() != r) {
            top = 0;
            stack[0] = {r, r->next.get()};
        }
    };
    start();
    while (top >= 0) {
        u8* in = reinterpret_cast<u8*>(stack[top].cursor->node.get());
        auto* h = reinterpret_cast<ObjHdr*>(in);
        h->state = u16(u16(h->state) | kObjStateKill | kObjStateDestroy);
        if (c->vt->deactivate(c, h)) {
            start();
            continue;
        }
        LevelNodeRing* kids = *reinterpret_cast<bep<LevelNodeRing>*>(in + 0xb4);
        if (kids && kids->next.get() != kids) {
            ++top;
            stack[top] = {kids, kids->next.get()};
            continue;
        }
        stack[top].cursor = stack[top].cursor->next.get();
        while (stack[top].cursor == stack[top].head) {
            if (--top < 0) break;
            stack[top].cursor = stack[top].cursor->next.get();
        }
    }
    if (auto* root = static_cast<LevelNode*>(l->root.get())) {
        if (LevelNodeRing* ring = root->children.get()) {
            for (LevelNodeRing* n = ring->next.get(); n != ring;) {
                LevelNodeRing* next = n->next.get();
                mem::pool_free(mem::g_heaps.pool_12.get(), n);
                n = next;
            }
            ring->prev = ring;
            ring->next = ring;
            mem::free_checked(ring);
        }
        obj_detach(reinterpret_cast<Obj*>(root));
        mem::free(root);
    }
    mem::free_checked(const_cast<ObjDef*>(l->root_def.get()));
    bep<ObjClass>& entry = g_006cffd0[obj_class(u32(c->hdr.id))];
    if (entry.get() == c) entry = nullptr;
}

}  // namespace gowc::engine
