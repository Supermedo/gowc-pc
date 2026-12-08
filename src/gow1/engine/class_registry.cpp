// SuperMedo God of War Collection PC - decompiled GOW1 (P22): the manager of class 0, whose objects are the
// other class managers (vtable 0x4d6828). Updating it updates every class; pausing it pauses every class.
// Its table g_obj_classes (0x6cffd0, 256 entries) is followed by its definition (+0x400), two words and
// the "everything paused" flag (+0x41c).
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::be<gowc::u32> g_006d03e4;   // the level stack's top index (class_loader.cpp)
extern gowc::be<gowc::u32> g_006d03e8;
extern gowc::be<gowc::u32> g_006d03ec;   // every class paused
}

namespace gowc::engine {

ObjHdr* server_alloc(ObjClass*, const ObjDef* def);   // server_class.cpp

namespace {

// a class definition (as camera.h's ObjClassDef)
struct ObjClassDefWords {
    be<u32> id, _04, _08, max_active, _10;
};


u8* table_bytes() { return reinterpret_cast<u8*>(g_006cffd0); }


// a managed manager from its ObjHdr (ObjClass+4) or from its active-list link (ObjClass+0xc)
ObjClass* manager_of(ObjHdr* o) { return reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(o) - 4); }
ObjClass* manager_of_link(ObjLink* l) {
    return l == reinterpret_cast<ObjLink*>(8) ? nullptr : reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(l) - 0xc);
}

}  // namespace


// @gow1 00393638 @gow2 0042ae88
void class_registry_dtor(ObjClass* c) { c->vt = &g_obj_class_root_vt; }
// @gow1 00393778 @gow2 0042afc8
void class_registry_destroy_self(ObjClass* c) {
    c->vt = &g_obj_class_root_vt;
    mem::free_checked(c);
}

// @gow1 0039345c @gow2 0042acac
void class_registry_update(ObjClass*, ObjHdr* o) {
    ObjClass* m = manager_of(o);
    m->vt->update_all(m);
}

// creates a manager from its definition and activates it
// @gow1 0039358c @gow2 0042addc
ObjHdr* class_registry_create_active(ObjClass* c, ObjHdr*, const ObjDef* def) {
    ObjHdr* o = c->vt->create(c, def);
    c->vt->activate(c, o);
    return o;
}

// @gow1 0039364c @gow2 0042ae9c
void class_registry_pause_all(ObjClass* c) {
    for (ObjLink* link = c->active; link; link = link->next) {
        ObjClass* m = manager_of_link(link);
        m->vt->pause_all(m);
    }
    static_cast<ClassRegistry*>(c)->pause_requested = 0;
    g_006d03ec = 1;
}

// @gow1 003936e4 @gow2 0042af34
void class_registry_resume_all(ObjClass* c) {
    for (ObjLink* link = c->active; link; link = link->next) {
        ObjClass* m = manager_of_link(link);
        m->vt->resume_all(m);
    }
    static_cast<ClassRegistry*>(c)->resume_requested = 0;
    g_006d03ec = 0;
}

// @gow1 00393610 @gow2 0042ae60
void class_registry_free(ObjClass*, ObjHdr* o) { mem::free_checked(o); }

// @gow1 003934f0 @gow2 0042ad40
bool class_registry_construct(ObjClass*, ObjHdr* o, const ObjDef*) {
    ObjClass* m = manager_of(o);
    m->vt->register_class(m);
    return true;
}

const ObjClassVt g_class_registry_vt = {   // @gow1 004d6828 @gow2 005172f8
    class_registry_dtor, class_registry_destroy_self, obj_class_register, obj_class_update_all,
    obj_class_shutdown, obj_class_create, obj_class_activate, class_registry_update, obj_class_deactivate,
    obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(class_registry_create_active), obj_class_slot_2c, class_registry_pause_all, class_registry_resume_all,
    obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48,
    server_alloc, obj_class_slot_50,
    class_registry_free, class_registry_construct, obj_class_can_free, obj_class_can_deactivate,
    obj_class_can_activate, obj_class_find_existing,
};

// builds the class-0 manager from the definition after the table
// @gow1 001bda98 @gow2 002b25ac
void class_registry_init() {
    for (int i = 0; i < 256; ++i) g_006cffd0[i] = nullptr;
    auto* def = reinterpret_cast<const ObjClassDefWords*>(table_bytes() + 0x400);
    auto* m = static_cast<ClassRegistry*>(mem::alloc(sizeof(ClassRegistry)));
    // ObjClass base (vtables 0x4d1770, then 0x4d16f8)
    m->hdr.id = (u32(def->id) & 0x0fffffff) | kObjLive;
    m->hdr.state = kObjStateNew;
    m->hdr.prev = nullptr;
    m->hdr.next = nullptr;
    m->hdr.guard = 0xdeadbeef;
    m->max_active = u32(def->max_active);
    m->_1c = u32(def->_08);
    m->_20 = -1;
    m->active_tail = nullptr;
    m->active = nullptr;
    m->active_count = 0;
    m->hdr.guard = u32(def->_10);
    m->vt = &g_class_registry_vt;
    m->resume_requested = 0;
    m->pause_requested = 0;
    g_006d03ec = 0;
    g_006cffd0[0] = m;
    g_006d03e4 = 0x10;
    g_006d03e8 = 0;
}

}  // namespace gowc::engine
