// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the server class, a class manager with a ring of
// members instead of the active list. Moved verbatim from src/gow1/engine/server_class.cpp;
// GOW2 drops server_add's max_active check, and its vtable allocates members through its own class switch.
#include "gowc/game.h"
#include "gow1/mem/heap.h"
#include "engine/engine/server.h"


namespace gowc::engine {

#if GOWC_GAME == 1
ObjHdr* class_manager_alloc(ObjClass*, const ObjDef* def);    // 0x1bbf84 server_class.cpp
#else
ObjHdr* class_manager_alloc2(ObjClass*, const ObjDef* def);   // 0x2b0dcc src/gow2/engine/class_manager.cpp
#endif

namespace {

// the ring's links are the members' ObjHdr+8; a member is itself a class manager (ObjClass+4 is its header)
ObjHdr* hdr_of(ObjLink* l) { return reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(l) - 8); }
ObjClass* member_of(ObjHdr* o) { return reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(o) - 4); }
Server* srv(ObjClass* c) { return reinterpret_cast<Server*>(c); }
ObjLink* head_of(ObjClass* c) { return &srv(c)->members; }

// @gow1 00391d88 @gow2 0042a110
void server_dtor(ObjClass* c) { c->vt = &g_obj_class_root_vt; }
// @gow1 00391d9c @gow2 00429b14
void server_destroy_self(ObjClass* c) {
    c->vt = &g_obj_class_root_vt;
    mem::free_checked(c);
}
// @gow1 0038b274 @gow2 004238dc
void server_register(ObjClass* c) { g_006cffd0[obj_type(c->hdr.id)] = c; }

// @gow1 0038b68c @gow2 004239b0
void server_update_all(ObjClass* c) {
    ObjLink* head = head_of(c);
    for (ObjLink* l = head->next; l != head;) {
        ObjHdr* o = hdr_of(l);
        l = l->next;
        const u16 st = o->state;
        if (st & kObjStatePaused) continue;
        if (st & (kObjStateKill | kObjStateDestroy)) c->vt->deactivate(c, o);
        else c->vt->update(c, o);
    }
}

// @gow1 0038b3f4 @gow2 00423b6c  (deactivate answers 0, so the PS3 walks on from the unlinked link, whose next is null)
void server_shutdown(ObjClass* c) {
    ObjLink* head = head_of(c);
    for (ObjLink* l = head->next; l && l != head;) {
        ObjHdr* o = hdr_of(l);
        o->state = u16(o->state) | kObjStateKill | kObjStateDestroy;
        l = c->vt->deactivate(c, o) ? head->next.get() : l->next.get();
    }
    const u32 t = obj_type(c->hdr.id);
    if (g_006cffd0[t].get() == c) g_006cffd0[t] = nullptr;
}

// @gow1 0038b0c0 @gow2 0042db54 @gow2 00423728
ObjHdr* server_create(ObjClass* c, const ObjDef* def) {
    if (ObjHdr* o = c->vt->find_existing(c, def)) return o;
    ObjHdr* o = c->vt->alloc(c, def);
    c->vt->construct(c, o, def);
    return o;
}

// @gow1 0038ac90 @gow2 0042332c  onto the ring in falling priority (the header's +0x10); the cursor is the last added
bool server_add(ObjClass* c, ObjHdr* o) {
    Server* s = srv(c);
#if GOWC_GAME == 1
    if (u32(s->_30) >= u32(s->max_active) || !c->vt->can_activate(c, o)) return false;
#else
    if (!c->vt->can_activate(c, o)) return false;   // GOW2 has no max_active check
#endif
    s->_30 = u32(s->_30) + 1;
    const u32 key = o->guard;
    ObjLink* head = head_of(c);
    ObjLink* link = obj_link(o);
    if (head->next.get() != head && key < u32(hdr_of(head->next)->guard)) {
        if (key < u32(hdr_of(head->prev)->guard)) {   // the lowest: at the tail
            ObjLink* tail = head->prev;
            head->prev = link;
            link->next = head;
            link->prev = tail;
            tail->next = link;
        } else {   // from the cursor: after the last one above it
            ObjLink* n = s->_2c;
            while (u32(hdr_of(n)->guard) > key) n = n->next;
            while (u32(hdr_of(n)->guard) <= key) n = n->prev;
            ObjLink* next = n->next;
            link->prev = n;
            n->next = link;
            link->next = next;
            next->prev = link;
        }
    } else {   // the highest: at the front
        ObjLink* first = head->next;
        head->next = link;
        link->prev = head;
        link->next = first;
        first->prev = link;
    }
    s->_2c = link;
    o->state = u16(o->state) | kObjStateActive;
    return true;
}
// @gow1 0038aed0 @gow2-open 0003f298 @gow2 00423538
bool server_activate(ObjClass* c, ObjHdr* o) { return server_add(c, o); }

// @gow1 0038a9d0 @gow2 00422fa4  a member's frame: all its objects
void server_update(ObjClass*, ObjHdr* o) {
    ObjClass* m = member_of(o);
    m->vt->update_all(m);
}

// @gow1 0038aef8 @gow2 00423560
bool server_remove(ObjClass* c, ObjHdr* o) {
    Server* s = srv(c);
    if (!c->vt->can_deactivate(c, o)) return false;
    ObjLink* link = obj_link(o);
    if (link == s->_2c.get()) s->_2c = link->next.get() == head_of(c) ? link->prev.get() : link->next.get();
    ObjLink* prev = link->prev;
    ObjLink* next = link->next;
    prev->next = next;
    link->next = nullptr;
    next->prev = prev;
    link->prev = nullptr;
    s->_30 = u32(s->_30) - 1;
    const u16 st = o->state;
    o->state = u16(st & 0xfffa);
    if (st & kObjStateDestroy) c->vt->destroy(c, o);
    return true;
}
// @gow1 0038b098 @gow2 00423700
bool server_deactivate(ObjClass* c, ObjHdr* o) {
    server_remove(c, o);
    return false;
}

}  // namespace
// @gow1 0038b1c4 @gow2 0042dab8 @gow2 0042382c  (this class's can_free already shuts the member down and frees it)
// (outside the anonymous namespace: GOW2's class 25 level objects use it too, src/gow2/engine/c30_level2.cpp)
void server_destroy(ObjClass* c, ObjHdr* o) {
    using CanFree = bool (*)(ObjClass*, ObjHdr*);
    if (reinterpret_cast<CanFree>(c->vt->can_free)(c, o)) c->vt->free(c, o);
}
namespace {

// @gow1 0038abb4 @gow2 00423188  slot 0x28: made from a record and put on the ring
ObjHdr* server_make(ObjClass* c, void*, const ObjDef* def) {
    ObjHdr* o = c->vt->create(c, def);
    c->vt->activate(c, o);
    return o;
}

// @gow1 0038b288
void server_slot_2c(ObjClass*) {}

// @gow1 0038b5c4 @gow2 0042320c
void server_pause_all(ObjClass* c) {
    ObjLink* head = head_of(c);
    for (ObjLink* l = head->next; l != head; l = l->next) {
        ObjClass* m = member_of(hdr_of(l));
        m->vt->pause_all(m);
    }
}
// @gow1 0038b4fc @gow2 00423aa4
void server_resume_all(ObjClass* c) {
    ObjLink* head = head_of(c);
    for (ObjLink* l = head->next; l != head; l = l->next) {
        ObjClass* m = member_of(hdr_of(l));
        m->vt->resume_all(m);
    }
}

// @gow1 0038b28c
void* server_slot_50(ObjClass*, ObjHdr*) { return nullptr; }
// @gow1 0038ac38 @gow2 004232d4
void server_free(ObjClass*, ObjHdr* o) {
    if (o) {
        ObjClass* m = member_of(o);
        m->vt->destroy_self(m);
    }
}
// @gow1 0038aa64 @gow2 00423038  a member becomes its class's manager
bool server_construct(ObjClass*, ObjHdr* o, const ObjDef*) {
    ObjClass* m = member_of(o);
    m->vt->register_class(m);
    return true;
}
// @gow1 0038ab00 @gow2 004230d4
bool server_can_free(ObjClass* c, ObjHdr* o) {
    ObjClass* m = member_of(o);
    m->vt->shutdown(m);
    c->vt->free(c, o);
    return true;
}
// @gow1 0038b1bc
bool server_can_deactivate(ObjClass*, ObjHdr*) { return true; }
// @gow1 0038b1b4
bool server_can_activate(ObjClass*, ObjHdr*) { return true; }
// @gow1 0038b250
ObjHdr* server_find_existing(ObjClass*, const ObjDef*) { return nullptr; }

}  // namespace

const ObjClassVt g_server_vt = {   // @gow1 004d6360 @gow2 00516f78
    server_dtor, server_destroy_self, server_register, server_update_all, server_shutdown, server_create,
    server_activate, server_update, server_deactivate, server_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(server_make), server_slot_2c, server_pause_all,
    server_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48,
#if GOWC_GAME == 1
    class_manager_alloc,
#else
    class_manager_alloc2,
#endif
    server_slot_50, server_free, server_construct,
    reinterpret_cast<bool (*)(ObjClass*)>(server_can_free), server_can_deactivate, server_can_activate,
    server_find_existing,
};

// @gow1 001bd9bc @gow2 002b24d0  (the PS3 sets the base tables 0x4d1770 and 0x4d58a8 first)
ObjHdr* server_alloc(ObjClass*, const ObjDef* def) {
    return server_alloc_in(static_cast<Server*>(mem::alloc(sizeof(Server))), def);
}

// server_alloc's construction, in place
ObjHdr* server_alloc_in(Server* s, const ObjDef* def) {
    auto* w = reinterpret_cast<const be<u32>*>(def);
    s->hdr.id = (u32(w[0]) & 0x0fff0000) | (u32(w[0]) & 0xffff) | 0x40000000;
    s->hdr.state = 0x20;
    s->hdr.prev = nullptr;
    s->hdr.next = nullptr;
    s->hdr.guard = 0xdeadbeef;
    s->max_active = u32(w[3]);
    s->_1c = u32(w[2]);
    s->_20 = -1;
    s->_2c = &s->members;
    s->members.next = &s->members;
    s->members.prev = &s->members;
    s->_30 = 0;
    s->hdr.guard = u32(w[4]);
    s->vt = &g_server_vt;
    return &s->hdr;
}


}  // namespace gowc::engine
