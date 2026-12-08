// SuperMedo God of War Collection PC - decompiled GOW1 and GOW2: class 30's levels' (GOW2 class 25's) shared
// slots, moved from src/gow1/engine/world_class.cpp (the same code in both games).
#include "engine/engine/c30_level.h"

extern "C" gowc::u8 g_006d16c8[];   // class 30's node pool, then its factories by type (GOW2 0x82324c)

namespace gowc::engine {

namespace {
LevelLinkRing* ring_head(C30Level* l) { return reinterpret_cast<LevelLinkRing*>(&l->ring_next); }
void activate_hdr(ObjHdr* h) {
    if (!h) return;
    ObjClass* m = obj_class_of(h);
    m->vt->activate(m, h);
}
}  // namespace

// @gow1 0039f8ac @gow2 0042f0c4
bool c30_level_can_activate(ObjClass*, ObjHdr* o) {
    C30Level* l = o ? reinterpret_cast<C30Level*>(sub_of_hdr(o)) : nullptr;
    l->active_refs = u32(l->active_refs) + 1;
    if (u16(o->state) & kObjStateActive) return false;
    LevelLinkRing* head = ring_head(l);
    for (LevelLinkRing* n = head->next; n != head; n = n->next) {
        if (ObjClass* child = n->object.get()) activate_hdr(&child->hdr);
    }
    return true;
}

// @gow1 003a0470 @gow2 0042fca0  slot 0x5c: the last definition gone (refs), the common free
bool c30_level_can_free(ObjClass* c, ObjHdr* o) {
    C30Level* l = o ? reinterpret_cast<C30Level*>(sub_of_hdr(o)) : nullptr;
    l->refs = u32(l->refs) - 1;
    if (u32(l->refs) != 0) return false;
    level_free_common(c, o, ring_head(l), s32(l->_20), l->def.get());
    return true;
}

// @gow1 0039ede8 @gow2 0042e160  slot 0x60: the last user deactivates its active objects; while others use it: false (a
// level marked for destruction then counts one reference less)
bool c30_level_can_deactivate(ObjClass*, ObjHdr* o) {
    C30Level* l = o ? reinterpret_cast<C30Level*>(sub_of_hdr(o)) : nullptr;
    l->active_refs = u32(l->active_refs) - 1;
    if (u32(l->active_refs) != 0) {
        if (u16(o->state) & kObjStateDestroy) l->refs = u32(l->refs) - 1;
        return false;
    }
    LevelLinkRing* head = ring_head(l);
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
    return true;
}

// @gow1 0039ea9c @gow2 0042e4cc  slot 0x68: a shared definition hands out the level already made from it, one more user
ObjHdr* c30_level_find_existing(ObjClass*, const ObjDef* def) {
    auto* d = reinterpret_cast<const LevelObjDef*>(def);
    ObjHdr* o = d->level;
    if (!o || u32(d->unshared) != 0) return nullptr;
    auto* l = reinterpret_cast<C30Level*>(sub_of_hdr(o));
    l->refs = u32(l->refs) + 1;
    return o;
}

// @gow1 0039f150 @gow2 0042e6f8  slot 0x10: every object on the 14 type lists marked kill + destroy and deactivated (the
// walk starts again from the first list whenever one goes), then the manager table entry cleared if it is
// this level
void c30_obj_shutdown(ObjClass* c) {
    auto* l = reinterpret_cast<C30Level*>(c);
    auto first_link = [l](u32 t) -> ObjLink* {
        u8* box = ptr<u8>(u32(l->_24[t]));
        return box ? reinterpret_cast<bep<ObjLink>*>(box + 4)->get() : nullptr;
    };
    u32 t = 0;
    ObjLink* link = nullptr;
    auto seek = [&](u32 from) {
        for (t = from; t < 14; ++t)
            if ((link = first_link(t))) return;
    };
    seek(0);
    while (t < 14) {
        ObjHdr* o = obj_from_active_link(link);
        o->state = u16(u16(o->state) | kObjStateKill | kObjStateDestroy);
        if (c->vt->deactivate(c, o)) {
            seek(0);
            continue;
        }
        link = link->next.get();
        if (!link) seek(t + 1);
    }
    bep<ObjClass>& entry = g_006cffd0[obj_class(u32(c->hdr.id))];
    if (entry.get() == c) entry = nullptr;
}

// @gow1 001d7230 @gow2 002d03ec  factory[type]->alloc; ObjHdr sits at +8 of the C++ object
ObjHdr* c30_obj_alloc(ObjClass*, const ObjDef* def) {
    void* fact = reinterpret_cast<bep<void>*>(g_006d16c8 + obj_type(u32(def->id)) * 4 + 4)->get();
    void* obj = vcall<void*>(fact, 1, def);
    return obj ? reinterpret_cast<ObjHdr*>(static_cast<u8*>(obj) + 8) : nullptr;
}

// @gow1 001d69c8 @gow2 002cfb84  slot 0x64: the C++ object's slot 8 (ObjHdr at +8)
bool c30_obj_can_activate(ObjClass*, ObjHdr* o) {
    if (o) vcall<void>(reinterpret_cast<u8*>(o) - 8, 2);
    return true;
}

// @gow1 001d6b00 @gow2 002cfcbc  slot 0x0c: each type's list object (slot 0) updates its objects
void c30_obj_update_all(ObjClass* c) {
    auto* l = reinterpret_cast<C30Level*>(c);
    for (auto& list : l->_24)
        if (void* box = ptr<void>(u32(list))) vcall<void>(box, 0, c);
}

// @gow1 001d6a64 @gow2 002cfc20  slot 0x60: the C++ object's slot 3 (it is told), always allowed
bool c30_obj_can_deactivate(ObjClass*, ObjHdr* o) {
    vcall<void>(reinterpret_cast<u8*>(o) - 8, 3);
    return true;
}

// @gow1 001d6970 @gow2 002cfb2c  slot 0x54: the C++ object deletes itself (its slot 1)
void c30_obj_free(ObjClass*, ObjHdr* o) {
    if (o && addr_of(o) != 8) vcall<void>(reinterpret_cast<u8*>(o) - 8, 1);
}

// @gow1 0039e8e0 @gow2 0042e2d0  slot 0x20: (when it may) off its type's list, inactive; one marked for destruction goes
bool c30_obj_deactivate(ObjClass* c, ObjHdr* o) {
    if (!c->vt->can_deactivate(c, o)) return false;
    auto* l = reinterpret_cast<C30Level*>(c);
    if (u8* box = ptr<u8>(u32(l->_24[obj_type(u32(o->id))]))) {
        ObjLink* link = obj_link(o);
        ObjLink* next = link->next.get();
        ObjLink* prev = link->prev.get();
        if (!prev) *reinterpret_cast<bep<ObjLink>*>(box + 4) = next;
        else prev->next = next;
        if (!next) *reinterpret_cast<bep<ObjLink>*>(box + 8) = prev;
        else next->prev = prev;
        link->prev = nullptr;
        link->next = nullptr;
    }
    l->_60 = u32(l->_60) - 1;
    const u16 st = o->state;
    o->state = u16(st & ~(kObjStateKill | kObjStateActive));
    if (st & kObjStateDestroy) c->vt->destroy(c, o);
    return true;
}

// @gow1 001d73b4 @gow2 002d0570 @gow1 001d6d84 @gow2 002cff40  the 14 type lists back to the level's node pool (it is the class-30 pool g_006d16c8[0]
// while they go)
void c30_type_lists_free(C30Level* l) {
    auto& pool = *reinterpret_cast<bep<mem::Pool>*>(g_006d16c8);
    pool = l->nodes.get();
    for (u32 t = 0; t < 14; ++t) {
        if (u32 box = u32(l->_24[t])) {
            mem::pool_free(pool.get(), ptr<void>(box));
            l->_24[t] = 0;
        }
    }
    pool = nullptr;
}

// @gow1 001d7d6c @gow2 002d0ee4 @gow2 002d0f98 @gow1 001d7cb8  the destructor (vtables 0x4d7298, 0x4d76c8, 0x4d7740, 0x4d1770 on the way): the ring's
// nodes back to pool_12, the type lists freed
void c30_obj_dtor(ObjClass* c) {
    auto* l = reinterpret_cast<C30Level*>(c);
    auto* head = ring_head(l);
    for (LevelLinkRing* n = head->next; n != head;) {
        LevelLinkRing* next = n->next;
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        n = next;
    }
    head->prev = head;
    head->next = head;
    c30_type_lists_free(l);
}

// @gow1 001d7bec @gow2 002d0e18  the destructor, then freed
void c30_obj_destroy_self(ObjClass* c) {
    c30_obj_dtor(c);
    mem::free_checked(c);
}

// @gow1 001d68ec @gow2 002cfaa8  factory[type]->slot_08 into lists[type]; g_006d16c8[0] is the level's node pool
void c30_bind_type_list(be<u32>* lists, u32 type) {
    *reinterpret_cast<bep<mem::Pool>*>(g_006d16c8) =
        *reinterpret_cast<bep<mem::Pool>*>(reinterpret_cast<u8*>(lists) + 0x38);
    void* fact = reinterpret_cast<bep<void>*>(g_006d16c8 + 4 + type * 4)->get();
    lists[type] = addr_of(vcall<void*>(fact, 2));
    *reinterpret_cast<be<u32>*>(g_006d16c8) = 0;
}

}  // namespace gowc::engine
