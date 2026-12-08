// SuperMedo God of War Collection PC - decompiled GOW1: the class manager base (ObjClass, vtable 0x4d16f8,
// code 0x34fc88-0x3509c0 and 0x351920). A manager keeps its active objects in a doubly linked list through
// ObjHdr+8 and drives them: activate, update every frame, deactivate (and destroy on request).
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gowc/game.h"
#include "sdk/cxxrt.h"

namespace gowc::engine {

// the root base (vtable 0x4d1770) has only the destructors; the rest of its slots are pure (0x341a70) or
// trivial, and 0x4c..0x54 are empty. The PS3 table holds OPD addresses: defined here with host functions.
namespace {
template <class R, class... A>
[[noreturn]] R root_pure(A...) { sdk::pure_virtual_called(); }
}  // namespace
void obj_class_root_dtor(ObjClass* c);
void obj_class_root_destroy_self(ObjClass* c);
void obj_class_update(ObjClass*, ObjHdr*);
u32 obj_class_slot_38(ObjClass*);
void obj_class_slot_3c(ObjClass*);
void obj_class_slot_40(ObjClass*, ObjHdr*);
u32 obj_class_slot_44(ObjClass*);
u32 obj_class_slot_48(ObjClass*);
const ObjClassVt g_obj_class_root_vt = {   // @gow1 004d1770 @gow2 00511630
    obj_class_root_dtor,
    obj_class_root_destroy_self,
    root_pure<void, ObjClass*>,                          // 0x08
    root_pure<void, ObjClass*>,                          // 0x0c
    root_pure<void, ObjClass*>,                          // 0x10
    root_pure<ObjHdr*, ObjClass*, const ObjDef*>,        // 0x14
    root_pure<bool, ObjClass*, ObjHdr*>,                 // 0x18
    obj_class_update,                                    // 0x1c 0x34fc88
    root_pure<bool, ObjClass*, ObjHdr*>,                 // 0x20
    root_pure<void, ObjClass*, ObjHdr*>,                 // 0x24
    root_pure<void, ObjClass*, ObjHdr*>,                 // 0x28
    root_pure<void, ObjClass*>,                          // 0x2c
    root_pure<void, ObjClass*>,                          // 0x30
    root_pure<void, ObjClass*>,                          // 0x34
    obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48,
    nullptr, nullptr, nullptr,                           // 0x4c..0x54 empty (the table ends at 0x58)
    nullptr, nullptr, nullptr, nullptr, nullptr,
};

// @gow1 00351920 @gow2 0039e90c
void obj_class_dtor(ObjClass* c) { c->vt = &g_obj_class_root_vt; }
// @gow1 0035192c @gow2 0039ea00 @gow2 0041cc64 @gow2 0041fcd8 @gow2 00423c74
void obj_class_destroy_self(ObjClass* c) {
    c->vt = &g_obj_class_root_vt;
    mem::free_checked(c);
}
// the root's own pair (same bodies)
// @gow1 0035048c @gow2 0039d58c
void obj_class_root_dtor(ObjClass* c) { c->vt = &g_obj_class_root_vt; }
// @gow1 0035094c @gow2 0039da64
void obj_class_root_destroy_self(ObjClass* c) {
    c->vt = &g_obj_class_root_vt;
    mem::free_checked(c);
}

// @gow1 003502ac @gow2 0039d970
void obj_class_register(ObjClass* c) { g_006cffd0[obj_type(c->hdr.id)] = c; }

// @gow1 0034ff58 @gow2 0039cfa8  @gow1 003834dc @gow2 0041b244  @gow1 00385abc @gow2 0041e06c  @gow1 0039e320
ObjHdr* obj_class_create(ObjClass* c, const ObjDef* def) {
    if (ObjHdr* o = c->vt->find_existing(c, def)) return o;
    ObjHdr* o = c->vt->alloc(c, def);
    c->vt->construct(c, o, def);
    return o;
}

// @gow1 0035004c @gow2 0039d09c
bool obj_class_activate(ObjClass* c, ObjHdr* o) {
#if GOWC_GAME == 1
    if (u32(c->active_count) >= u32(c->max_active)) return false;
#endif
    if (!c->vt->can_activate(c, o)) return false;   // (GOW2 0x39d09c: no max_active check)
    c->active_count = u32(c->active_count) + 1;
    ObjLink* link = o ? obj_link(o) : nullptr;
    ObjLink* tail = c->active_tail;
    if (tail) tail->next = link;
    else c->active = link;
    link->prev = tail;
    c->active_tail = link;
    o->state = u16(o->state) | kObjStateActive;
    return true;
}

// @gow1 0034fc88 @gow2 0039ccd8
void obj_class_update(ObjClass*, ObjHdr*) {}

// @gow1 003509c0 @gow2 0039dd44
bool obj_class_deactivate(ObjClass* c, ObjHdr* o) {
    if (!c->vt->can_deactivate(c, o)) return false;
    ObjLink* link = o ? obj_link(o) : nullptr;
    if (ObjLink* p = link->prev) p->next = link->next;
    else c->active = link->next;
    if (ObjLink* n = link->next) n->prev = link->prev;
    else c->active_tail = link->prev;
    link->prev = nullptr;
    link->next = nullptr;
    c->active_count = u32(c->active_count) - 1;
    u16 state = o->state;
    o->state = u16(state & ~(u32(kObjStateKill) | u32(kObjStateActive)));
    if (state & kObjStateDestroy) c->vt->destroy(c, o);
    return true;
}

// @gow1 00350208 @gow2 0039d308
void obj_class_destroy(ObjClass* c, ObjHdr* o) {
    using CanFree = bool (*)(ObjClass*, ObjHdr*);   // o stays in r4: the level base's can_free reads it
    if (reinterpret_cast<CanFree>(c->vt->can_free)(c, o)) c->vt->free(c, o);
}

// @gow1 00350870 @gow2 0039d224
void obj_class_update_all(ObjClass* c) {
    for (ObjLink* link = c->active; link;) {
        ObjHdr* o = obj_from_active_link(link);
        ObjLink* next = link->next;
        u16 state = o->state;
        if (!(state & kObjStatePaused)) {
            if (state & (kObjStateKill | kObjStateDestroy)) c->vt->deactivate(c, o);
            else c->vt->update(c, o);
        }
        link = next;
    }
}

// deactivates (and destroys) every active object, then leaves g_obj_classes
// @gow1 00350740 @gow2 0039d884
void obj_class_shutdown(ObjClass* c) {
    ObjLink* link = c->active;
    while (link) {
        ObjHdr* o = obj_from_active_link(link);
        o->state = u16(o->state) | kObjStateKill | kObjStateDestroy;
        if (c->vt->deactivate(c, o)) link = c->active;   // the list changed: start over
        else link = link->next;
    }
    u32 type = obj_type(c->hdr.id);
    if (g_006cffd0[type].get() == c) g_006cffd0[type] = nullptr;
}

// @gow1 003506fc @gow2 0039d840
void obj_class_pause_all(ObjClass* c) {
    for (ObjLink* link = c->active; link; link = link->next) {
        ObjHdr* o = obj_from_active_link(link);
        u16 s = o->state;
        o->state = u16(s | ((s >> 1) & kObjStatePaused));   // objects still new (0x20) get paused
    }
}

// @gow1 0035082c @gow2 0039d800
void obj_class_resume_all(ObjClass* c) {
    for (ObjLink* link = c->active; link; link = link->next) {
        ObjHdr* o = obj_from_active_link(link);
        o->state = u16(o->state & ~kObjStatePaused);
    }
}

// ---- the base's trivial slots
// @gow1 003502c0 @gow2 0039d39c @gow2 0039d3a8
void obj_class_slot_28(ObjClass*, ObjHdr*) {}   // returns 0 (unused)
// @gow1 003502a0 @gow2 0039d394 @gow2 0039d398 @gow2 0039d3a4 @gow1 00385bb0 @gow2 0041e178 @gow2 0041e598
void obj_class_slot_2c(ObjClass*) {}
// @gow1 0034fc8c @gow2 0039ccdc
u32 obj_class_slot_38(ObjClass*) { return 0; }
// @gow1 0034fc94 @gow2 0039cce4
void obj_class_slot_3c(ObjClass*) {}
// @gow1 0034fc98 @gow2 0039cce8
void obj_class_slot_40(ObjClass*, ObjHdr*) {}
// @gow1 0034fc9c @gow2 0039ccec
u32 obj_class_slot_44(ObjClass*) { return 0; }
// @gow1 0034fca4 @gow2 0039ccf4
u32 obj_class_slot_48(ObjClass*) { return 0; }
// @gow1 003501e8
ObjHdr* obj_class_alloc(ObjClass*, const ObjDef*) { return nullptr; }
// @gow1 003502a4 @gow1 00385bb4 @gow2 0041e160 @gow2 0041e168
void* obj_class_slot_50(ObjClass*, ObjHdr*) { return nullptr; }
// @gow1 0035029c
void obj_class_free(ObjClass*, ObjHdr*) {}
// @gow1 003501f0 @gow2 0039d174 @gow2 0039d214 @gow2 0039d21c @gow1 00446cd0 @gow2 0048c050 @gow1 00446cc8 @gow2 0048c048 @gow1 00446cc0 @gow2 0048c040 @gow1 0039e444 @gow1 0039e43c @gow1 0039e27c @gow1 0038b268 @gow2 0042dab0 @gow2 0042db44 @gow2 0042dc70 @gow2 0042dc78 @gow2 0042381c @gow2 00423824 @gow2 004238c8 @gow2 004238d0 @gow1 0038b260 @gow1 00385bd4 @gow2 0041e184 @gow1 00385aac @gow2 0041e060 @gow1 0038587c @gow2 0041de2c @gow1 003856b8 @gow2 0041dc68 @gow1 003835f4 @gow2 0041b35c @gow1 003831cc @gow2 0041af34 @gow1 00383094 @gow2 0041adfc @gow1 0034ece0 @gow2 0039c550 @gow2 0039c558 @gow2 0039c560 @gow1 0034ecd8 @gow1 0034ecd0 @gow1 001beab4 @gow2 002b3478
bool obj_class_construct(ObjClass*, ObjHdr*, const ObjDef*) { return true; }
// @gow1 00350294  @gow1 003834cc @gow2 0041b234  @gow1 0039e310
bool obj_class_can_free(ObjClass*) { return true; }
// @gow1 00350200 @gow2 0039d300
bool obj_class_can_deactivate(ObjClass*, ObjHdr*) { return true; }
// @gow1 003501f8
bool obj_class_can_activate(ObjClass*, ObjHdr*) { return true; }
// @gow1 003501e0 @gow2 0039d204 @gow2 0039d20c @gow1 00385bbc @gow2 0041e170 @gow1 003835dc @gow2 0041b344 @gow1 0039e41c
ObjHdr* obj_class_find_existing(ObjClass*, const ObjDef*) { return nullptr; }

const ObjClassVt g_obj_class_vt = {   // @gow1 004d16f8 @gow2 005115b8
    obj_class_dtor, obj_class_destroy_self, obj_class_register, obj_class_update_all, obj_class_shutdown,
    obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    obj_class_slot_28, obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, obj_class_slot_38,
    obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, obj_class_alloc,
    obj_class_slot_50, obj_class_free, obj_class_construct, obj_class_can_free, obj_class_can_deactivate,
    obj_class_can_activate, obj_class_find_existing,
};

}  // namespace gowc::engine
