// SuperMedo God of War Collection PC - decompiled GOW1: the level base's (0x4d1680) object slots, shared by
// the default levels of the level sets. A default level's objects are levels (LevelObj): each takes a slot
// in its level set's banks, links itself into its parent level's ring and brings the objects its definition
// lists; it is freed when the last definition using it lets go.
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

namespace {

// a definition's list of the objects it brings
struct DefRing {
    bep<DefRing> next, prev;
    bep<const ObjDef> def;
};

LevelClass* lclass(ObjClass* c) { return static_cast<LevelClass*>(c); }
ClassSet* world_of(ObjClass* c) { return ptr<ClassSet>(lclass(c)->world); }
LevelObj* level_of(ObjHdr* o) { return static_cast<LevelObj*>(sub_of_hdr(o)); }
LevelLinkRing* ring_head(LevelObj* l) { return reinterpret_cast<LevelLinkRing*>(&l->ring_next); }

// a new node at the front of a level's ring
void ring_add(LevelObj* l, ObjClass* object) {
    LevelLinkRing* head = ring_head(l);
    auto* n = static_cast<LevelLinkRing*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->object = object;
    n->next = nullptr;
    LevelLinkRing* first = head->next;
    n->prev = head;
    head->next = n;
    n->next = first;
    first->prev = n;
}

ObjHdr* ring_hdr(LevelLinkRing* r) { return hdr_of_sub(r->object.get()); }

}  // namespace

// @gow1 0035051c @gow1 00391dd8 @gow2 0039d61c @gow2 0041b9b4 @gow2 0041e504 @gow2 00429a80 @gow2 0042e010  slot 0x38: a class definition for a new level of this class, with the set's limits
// (identical copies: @gow1 00383978  @gow1 00385e58  @gow1 0039e794)
u32 level_base_slot_38(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    auto* d = static_cast<LevelObjDef*>(mem::alloc(sizeof(LevelObjDef)));
    d->_08 = u32(lclass(c)->_38);
    d->id = ((type | 0x8000) << 16) | type;
    d->max_active = u32(lclass(c)->_34);
    d->deps = nullptr;
    d->_10 = 0;
    d->name[0] = 0;
    d->parent[0] = 0;
    d->unshared = 0;
    d->level = nullptr;
#if GOWC_GAME == 2
    d->cls = 0;
#endif
    return addr_of(d);
}

// @gow1 00351a28 @gow2 0039ee10  slot 0x58: a new level takes a slot in the set's bank, hangs under its parent level and
// makes the objects its definition lists (inside it)
bool level_base_construct_obj(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    LevelObj* l = level_of(o);   // (the PS3 calls through a null level; it never gets one)
    auto* d = reinterpret_cast<LevelObjDef*>(const_cast<ObjDef*>(def));
    l->vt->register_class(l);
    ClassSet* w = world_of(c);
    ObjClass* ws = ptr<ObjClass>(lclass(c)->world);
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
    if (d->parent[0] != 0) {
        if (ws->vt->slot_48(ws)) {
            LevelObj* parent;
            if (d->parent[0] == '*') {
                LevelSet* ls = reinterpret_cast<LevelSet*>(w);
                parent = static_cast<LevelObj*>(ls->levels[s32(ls->top)].get());
            } else {
                auto* pd = static_cast<LevelObjDef*>(find_named(d->parent));
                parent = pd && pd->level ? level_of(pd->level.get()) : nullptr;
            }
            // (an unknown name: the PS3 links into address 0x3c; it never gets one)
            if (parent) ring_add(parent, l);
        }
    }
    auto* deps = static_cast<DefRing*>(d->deps.get());
    if (deps) {
        ws->vt->slot_40(ws, o);
        for (DefRing* n = deps->next; n != deps; n = n->next) {
            const ObjDef* od = n->def;
            ObjClass* m = g_006cffd0[obj_class(od->id)];
            ObjHdr* h = m->vt->create(m, od);
            if (s32(u32(n->def->id)) >= 0) {
                ObjClass* hm = obj_class_of(h);
                hm->vt->activate(hm, h);
            } else {
                // a level of another class: one of this level's, entered now
                ring_add(l, sub_of_hdr(h));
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

// @gow1 003512c0 @gow2 0039da94  @gow1 001b5e94 (the sound levels' identical copy)  slot 0x5c (gets the object too): the last reference gone, the level shuts down, destroys
// what it brought, leaves the set's stack if current and gives its slot back
bool level_base_can_free(ObjClass* c, ObjHdr* o) {
    LevelObj* l = level_of(o);
    l->refs = u32(l->refs) - 1;
    if (u32(l->refs) != 0) return false;
    l->vt->shutdown(l);
    LevelLinkRing* head = ring_head(l);
    for (LevelLinkRing* r = head->next; r != head;) {
        ObjHdr* h = ring_hdr(r);
        r = r->next;
        ObjClass* m = obj_class_of(h);
        m->vt->destroy(m, h);
    }
    for (LevelLinkRing* r = head->next; r != head;) {
        LevelLinkRing* next = r->next;
        mem::pool_free(mem::g_heaps.pool_12.get(), r);
        r = next;
    }
    head->prev = head;
    head->next = head;
    auto* ws = ptr<ObjClass>(lclass(c)->world);
    if (hdr_of_sub(ptr<ObjClass>(ws->vt->slot_48(ws))) == o) ws->vt->slot_44(ws);
    ClassSet* w = world_of(c);
    const u32 slot = u32(l->_20);
    w->banks.get()[u32(w->bank)].items.get()[slot] = nullptr;
    w->free_used = u32(w->free_used) - 1;
    w->free_slots.get()[u32(w->free_used)] = slot;
    l->def->level = nullptr;
    return true;
}

// @gow1 00351570 @gow2 0039ed14  slot 0x64: the first activation activates what the level brought
bool level_base_can_activate(ObjClass*, ObjHdr* o) {
    LevelObj* l = level_of(o);
    l->active_refs = u32(l->active_refs) + 1;
    if (u16(o->state) & kObjStateActive) return false;
    LevelLinkRing* head = ring_head(l);
    for (LevelLinkRing* r = head->next; r != head;) {
        ObjHdr* h = ring_hdr(r);
        r = r->next;
        ObjClass* m = obj_class_of(h);
        m->vt->activate(m, h);
    }
    return true;
}

// @gow1 0035166c @gow2 0039e79c  slot 0x60: the last one deactivates them; otherwise a level being destroyed drops a reference
bool level_base_can_deactivate(ObjClass*, ObjHdr* o) {
    LevelObj* l = level_of(o);
    l->active_refs = u32(l->active_refs) - 1;
    if (u32(l->active_refs) == 0) {
        LevelLinkRing* head = ring_head(l);
        for (LevelLinkRing* r = head->next; r != head;) {
            ObjHdr* h = ring_hdr(r);
            r = r->next;
            if (u16(h->state) & kObjStateActive) {
                ObjClass* m = obj_class_of(h);
                m->vt->deactivate(m, h);
            }
        }
        return true;
    }
    if (u16(o->state) & kObjStateDestroy) l->refs = u32(l->refs) - 1;
    return false;
}

}  // namespace gowc::engine
