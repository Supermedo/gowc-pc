// SuperMedo God of War Collection PC - decompiled GOW1: node level class slots not in world_class.cpp
//: the tree walks of the node levels' tables 0x4d4df0 / 0x4d4e68 / 0x4d4ee0 /
// 0x4d4f58 (pause, resume, update every instance of the level's tree), and the node level base table
// 0x4d4fd0's own slots 0x58..0x64 (an instance level carries it while it is being constructed).
#include "gow1/engine/world_level.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/mem/heap.h"

extern "C" {
}

namespace gowc::engine {

namespace {

LevelNodeRing* tree_of(ObjClass* c) {
    return static_cast<LevelNode*>(reinterpret_cast<NodeLevel*>(c)->root.get())->children.get();
}
ObjHdr* hdr_of(Instance* in) { return reinterpret_cast<ObjHdr*>(in); }

}  // namespace

// @gow1 003887ec  slot 0x30: every instance of the tree paused if it is new (state bit 5 copied into bit 4)
void node_level_pause_all(ObjClass* c) {
    for (NodeWalk w(tree_of(c)); !w.done(); w.advance()) {
        ObjHdr* h = hdr_of(w.node());
        const u16 s = h->state;
        h->state = u16(s | ((s >> 1) & kObjStatePaused));
    }
}

// @gow1 00388668  slot 0x34: every instance of the tree unpaused
void node_level_resume_all(ObjClass* c) {
    for (NodeWalk w(tree_of(c)); !w.done(); w.advance()) {
        ObjHdr* h = hdr_of(w.node());
        h->state = u16(u16(h->state) & ~kObjStatePaused);
    }
}

// @gow1 00388974  slot 0x0c of the node level bases (0x4d4e68, 0x4d4ee0, 0x4d4f58): the walk steps past
// each instance first, then a live one (not paused) is updated (slot 0x1c), a dying one (state bits 0/1)
// deactivated (slot 0x20)
void node_level_update_all(ObjClass* c) {
    for (NodeWalk w(tree_of(c)); !w.done();) {
        ObjHdr* h = hdr_of(w.node());
        w.advance();
        const u16 s = h->state;
        if (s & kObjStatePaused) continue;
        if (!(s & (kObjStateKill | kObjStateDestroy)))
            c->vt->update(c, h);
        else
            c->vt->deactivate(c, h);
    }
}

// ---- the node level base table 0x4d4fd0: slot 0x58 and 0x5c are byte-identical copies of class 4's level
// slots; 0x60 / 0x64 are instance_level_can_deactivate / _can_activate without the level events

// @gow1 00386ed4  slot 0x58 (the same code as 0x383e30)
bool node_level_base_construct_obj(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    return node_level_construct_obj(c, o, def);
}

// @gow1 003873a4 @gow2 0041f1b0  slot 0x5c: the last definition gone (_74), the common free (the same code as 0x38465c)
bool node_level_base_can_free(ObjClass* c, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<NodeLevel*>(sub_of_hdr(o)) : nullptr;
    l->_74 = u32(l->_74) - 1;
    if (u32(l->_74) != 0) return false;
    level_free_common(c, o, reinterpret_cast<LevelLinkRing*>(&l->ring_next), s32(l->_20), l->def.get());
    return true;
}

// @gow1 0038593c @gow2 0041def0 @gow1 0038335c @gow2 0041b0c4  slot 0x60: let go only by its last user (_78): its active objects deactivated; while others
// use it: false (a level marked for destruction: _74 one less)
bool node_level_base_can_deactivate(ObjClass*, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<NodeLevel*>(sub_of_hdr(o)) : nullptr;
    l->_78 = u32(l->_78) - 1;
    if (u32(l->_78) != 0) {
        if (u16(o->state) & kObjStateDestroy) l->_74 = u32(l->_74) - 1;
        return false;
    }
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring_next);
    for (LevelLinkRing* n = head->next; n != head;) {
        ObjClass* child = n->object.get();
        n = n->next;
        ObjHdr* h = child ? &child->hdr : nullptr;
        if (h && (u16(h->state) & kObjStateActive)) {   // (the PS3 reads a null one at 8)
            ObjClass* m = obj_class_of(h);
            m->vt->deactivate(m, h);
        }
    }
    return true;
}

// @gow1 0038663c @gow2 0041ed18 @gow1 00383260 @gow2 0041afc8  slot 0x64: the first user activates its objects
bool node_level_base_can_activate(ObjClass*, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<NodeLevel*>(sub_of_hdr(o)) : nullptr;
    l->_78 = u32(l->_78) + 1;
    if (u16(o->state) & kObjStateActive) return false;
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring_next);
    for (LevelLinkRing* n = head->next; n != head;) {
        ObjClass* child = n->object.get();
        n = n->next;
        ObjHdr* h = child ? &child->hdr : nullptr;   // (the PS3 reads a null one at 2)
        if (!h) continue;
        ObjClass* m = obj_class_of(h);
        m->vt->activate(m, h);
    }
    return true;
}

// ---- the same two slots of the world level base (no table refers to them any more; ring at +0x38)

// @gow1 00391ad8 @gow2 004297d0  slot 0x5c: the last definition gone (_2c), the common free
bool world_level_base_can_free(ObjClass* c, ObjHdr* o) {
    WorldLevel* l = o ? reinterpret_cast<WorldLevel*>(sub_of_hdr(o)) : nullptr;
    l->_2c = u32(l->_2c) - 1;
    if (u32(l->_2c) != 0) return false;
    level_free_common(c, o, reinterpret_cast<LevelLinkRing*>(&l->ring), s32(l->_20), l->def.get());
    return true;
}

// @gow1 003919dc @gow2 004296d4  slot 0x64: the first user (_30) activates its objects
bool world_level_base_can_activate(ObjClass*, ObjHdr* o) {
    WorldLevel* l = o ? reinterpret_cast<WorldLevel*>(sub_of_hdr(o)) : nullptr;
    l->_30 = u32(l->_30) + 1;
    if (u16(o->state) & kObjStateActive) return false;
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring);
    for (LevelLinkRing* n = head->next; n != head;) {
        ObjClass* child = n->object.get();
        n = n->next;
        ObjHdr* h = child ? &child->hdr : nullptr;   // (the PS3 reads a null one at 2)
        if (!h) continue;
        ObjClass* m = obj_class_of(h);
        m->vt->activate(m, h);
    }
    return true;
}

// a new node at the front of a world level's ring (+0x38)
static void world_ring_add(WorldLevel* l, ObjClass* object) {
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring);
    auto* n = static_cast<LevelLinkRing*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->object = object;
    n->next = nullptr;
    LevelLinkRing* first = head->next;
    n->prev = head;
    head->next = n;
    n->next = first;
    first->prev = n;
}

#if GOWC_GAME == 1   // GOW2 has its own (src/gow2/engine/world_level2.cpp 0x429b50)
// @gow1 003922fc  slot 0x58: world_level_construct_obj (0x397858) without noting the
// set's current level: a slot in the level set's bank, the parent level's ring, then the objects the
// definition lists made inside it
bool world_level_base_construct_obj(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    auto* l = reinterpret_cast<WorldLevel*>(sub_of_hdr(o));   // (the PS3 calls through a null level; never gets one)
    auto* d = reinterpret_cast<LevelObjDef*>(const_cast<ObjDef*>(def));
    l->vt->register_class(reinterpret_cast<ObjClass*>(l));
    auto* lc = static_cast<LevelClass*>(c);
    ClassSet* w = ptr<ClassSet>(lc->world);
    ObjClass* ws = ptr<ObjClass>(lc->world);
    u32 slot;
    if (u32(w->free_count) == u32(w->free_used)) {
        Bank& b = w->banks.get()[u32(w->bank)];
        slot = b.count;
        b.items.get()[slot] = o;
        b.count = slot + 1;
    } else {
        slot = w->free_slots.get()[u32(w->free_used)];
        w->free_used = u32(w->free_used) + 1;
        w->banks.get()[u32(w->bank)].items.get()[slot] = o;
    }
    l->_20 = s32(slot);
    ObjClass* wc = world_class();
    l->parent = ptr<ObjClass>(wc->vt->slot_48(wc));
    l->hdr.slot = u16(c->hdr.slot);
    if (u32(d->unshared) == 0) d->level = o;
    l->def = d;
    if (d->parent[0] != 0 && ws->vt->slot_48(ws)) {
        WorldLevel* parent;
        if (d->parent[0] == '*') {
            LevelSet* ls = reinterpret_cast<LevelSet*>(w);
            parent = reinterpret_cast<WorldLevel*>(ls->levels[s32(ls->top)].get());
        } else {
            auto* pd = static_cast<LevelObjDef*>(find_named(d->parent));
            parent = pd && pd->level ? reinterpret_cast<WorldLevel*>(sub_of_hdr(pd->level.get())) : nullptr;
        }
        // (an unknown name: the PS3 links into the ring offset of address 0; it never gets one)
        if (parent) world_ring_add(parent, reinterpret_cast<ObjClass*>(l));
    }
    auto* deps = static_cast<LevelLinkRing*>(d->deps.get());
    if (deps) {
        ws->vt->slot_40(ws, o);
        for (LevelLinkRing* n = deps->next; n != deps; n = n->next) {
            auto* od = reinterpret_cast<const ObjDef*>(n->object.get());   // a {next, prev, ObjDef*} ring
            ObjClass* m = g_006cffd0[obj_class(od->id)];
            ObjHdr* h = m->vt->create(m, od);
            if (s32(u32(od->id)) >= 0) {
                ObjClass* hm = obj_class_of(h);
                hm->vt->activate(hm, h);
            } else {
                // a level of another class: one of this level's, entered now
                world_ring_add(l, sub_of_hdr(h));
                if (obj_class(h->id) != obj_type(c->hdr.id)) {
                    ObjClass* hm = obj_class_of(h);
                    hm->vt->slot_40(hm, h);
                }
            }
        }
        ws->vt->slot_44(ws);
    }
    return true;
}
#endif

// ---- the base tables a level passes through while it is constructed: their
// destructors (only reached if a constructor stopped there) and the node level bases' register slot

// world_class.cpp
void set_dtor(ObjClass* c);                   // 0x3518b8 the class set's destructor
void instance_level_obj_register(ObjClass* c);   // 0x385c24
void c30_obj_dtor(ObjClass* c);               // 0x1d7d6c

static void to_root(ObjClass* c) { c->vt = &g_obj_class_root_vt; }

// @gow1 003876cc @gow2 0041fe68 @gow1 00387890 @gow2 0041fd14 @gow1 003a0864 @gow2 00430038 @gow1 00392d40 @gow2 0042a7d4 @gow1 0038d454 @gow2 004259f4 @gow1 00384a44 @gow2 0041cd60  the destructors of the plain bases
// 0x4d4ee0 / 0x4d4fd0 / 0x4d7310 / 0x4d6658 / 0x4d5e28 / 0x4d4c98 (each stores its own table first): nothing but the root table
void level_base_dtor_plain(ObjClass* c) { to_root(c); }

// @gow1 00387818 @gow2 0041fd28 @gow1 00387854 @gow2 0041fd64 @gow1 003a0828 @gow2 0043006c @gow1 00392d68 @gow2 0042a798 @gow1 00384a08 @gow2 0041ce2c  and freed
void level_base_destroy_plain(ObjClass* c) {
    to_root(c);
    mem::free_checked(c);
}

// @gow1 0038794c @gow2 0042096c  the node level base 0x4d4e68's destructor: node_level_dtor (0x387758) from its own table
// on (sub-level ring nodes back to pool_12, the ring empty, then 0x4d4ee0 and the root table)
void node_level_base_dtor(ObjClass* c) { node_level_dtor(c); }

// @gow1 003878a4 @gow2 0041fda0  and freed
void node_level_base_destroy(ObjClass* c) {
    node_level_dtor(c);
    mem::free_checked(c);
}

// @gow1 00388574 @gow2 00420aa8 @gow1 003a0a58 @gow2 00430288  the class set mid tables 0x4d5048 / 0x4d7660: set_dtor (0x3518b8) from their own
// table on (the free-slot and +0x28 tables freed, then the root table)
void level_set_mid_dtor(ObjClass* c) { set_dtor(c); }

// @gow1 003884ec @gow2 00420b9c @gow1 003a09d0 @gow2 00430200  and freed
void level_set_mid_destroy(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}

// @gow1 003a092c @gow2 0043015c  class 30's level base 0x4d76c8: c30_obj_dtor (ring nodes and type lists freed), then 0x4d7740
// and the root table
void c30_level_base_dtor(ObjClass* c) {
    c30_obj_dtor(c);
    to_root(c);
}

// @gow1 003a0878 @gow2 004300a8  and freed
void c30_level_base_destroy(ObjClass* c) {
    c30_level_base_dtor(c);
    mem::free_checked(c);
}

struct C30Level;
void c30_type_lists_free(C30Level* l);   // world_class.cpp 0x1d73b4

// @gow1 003a077c @gow2 0042ffac  class 30's level base 0x4d7740: the 14 type lists freed, then the root
// table
void c30_type_base_dtor(ObjClass* c) {
    // (the PS3 stores its own table 0x4d7740 first; not modelled, the root table follows)
    c30_type_lists_free(reinterpret_cast<C30Level*>(c));
    to_root(c);
}

// @gow1 003a0720 @gow2 0042ff50  and freed
void c30_type_base_destroy(ObjClass* c) {
    c30_type_base_dtor(c);
    mem::free_checked(c);
}

#if GOWC_GAME == 2
void instance_level_obj_register2(ObjClass* c);   // src/gow2/engine/instance_level2.cpp 0x420878
#endif

// @gow1 003883e4 @gow2 0041e1c8  slot 8 of the node level bases 0x4d4ee0 / 0x4d4f58: the root node made and pushed
// (instance_level_obj_register 0x385c24, inlined), then the level is its type's manager. GOW2 inlines its own
// register (0x420878: the node stack's top is a byte at +0x6c)
void node_level_base_register(ObjClass* c) {
#if GOWC_GAME == 2
    instance_level_obj_register2(c);
#else
    instance_level_obj_register(c);
#endif
    g_006cffd0[obj_type(u32(c->hdr.id))] = c;
}

// ---- class 30's levels: the walks over their 14 type lists (+0x24: a box per type, +4 its first link;
// an object's link is 8 bytes into its header)

template <class F>
static void c30_lists_walk(ObjClass* c, F f) {
    auto* lists = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x24);
    for (u32 t = 0; t < 14; ++t) {
        u8* box = ptr<u8>(u32(lists[t]));
        if (!box) continue;
        for (ObjLink* l = reinterpret_cast<bep<ObjLink>*>(box + 4)->get(); l;) {
            ObjHdr* h = obj_from_active_link(l);
            l = l->next.get();   // stepped past first
            f(h);
        }
    }
}

// @gow1 0039f068 @gow2 0042eaa0  slot 0x30: every object paused if it is new (state bit 5 copied into bit 4)
void c30_level_pause_all(ObjClass* c) {
    c30_lists_walk(c, [](ObjHdr* h) {
        const u16 s = h->state;
        h->state = u16(s | ((s >> 1) & kObjStatePaused));
    });
}

// @gow1 0039ef84 @gow2 0042e614  slot 0x34: every object unpaused
void c30_level_resume_all(ObjClass* c) {
    c30_lists_walk(c, [](ObjHdr* h) { h->state = u16(u16(h->state) & ~kObjStatePaused); });
}

// @gow1 0039ec54 @gow2 0042e90c  slot 0x0c of the bases 0x4d76c8 / 0x4d7740: a live object (not paused) updated (slot 0x1c),
// a dying one (state bits 0/1) deactivated (slot 0x20)
void c30_level_base_update_all(ObjClass* c) {
    c30_lists_walk(c, [c](ObjHdr* h) {
        const u16 s = h->state;
        if (s & kObjStatePaused) return;
        if (s & 3) c->vt->deactivate(c, h);
        else c->vt->update(c, h);
    });
}

// @gow1 003856c0 @gow2 0041dc70  slot 0x60 of the node level bases 0x4d4e68 / 0x4d4ee0: an instance
// being destroyed first takes its children (ring +0xb4 of {next, prev, object}) down with it, those whose
// class has a level in its current bank at their slot: marked kill | destroy and deactivated through this
// class; always true
bool node_base_can_deactivate(ObjClass* c, ObjHdr* o) {
    if (!(u16(o->state) & kObjStateDestroy)) return true;
    const u32 head = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0xb4);
    if (!head) return true;
    for (u32 n = *ptr<be<u32>>(head); n != head;) {
        auto* k = ptr<ObjHdr>(*ptr<be<u32>>(n + 8));
        n = *ptr<be<u32>>(n);
        const u8* set = reinterpret_cast<const u8*>(g_006cffd0[u16(obj_class(k->id))].get());
        const u32 bank = *reinterpret_cast<const be<u32>*>(set + 0x44);
        const u32 slots = *ptr<be<u32>>(u32(*reinterpret_cast<const be<u32>*>(set + 0x24)) + bank * 0xc);
        if (u32(*ptr<be<u32>>(slots + u32(u16(k->slot)) * 4)) == 0) continue;
        k->state = u16(u16(k->state) | 3);
        c->vt->deactivate(c, k);
    }
    return true;
}

}  // namespace gowc::engine
