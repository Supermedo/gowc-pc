// SuperMedo God of War Collection PC - decompiled GOW1 and GOW2: class 1's set (the instance levels being loaded)
// and its levels' small slots (moved from src/gow1/engine/world_class.cpp; the same code in both games, the set's
// level index a byte in GOW2: LevelSet::top).
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

extern "C" {
}

namespace gowc::engine {

LevelSet* lset(ObjClass* c);    // class_set.cpp
void set_dtor(ObjClass* c);

// @gow1 00387654 @gow2 0041fc18
void instance_set_dtor(ObjClass* c) { set_dtor(c); }
// @gow1 003885e4 @gow2 00420b18
void instance_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}

void tell_level_classes(ObjClass* lvl, bool enter) {
    auto* head = reinterpret_cast<LevelLinkRing*>(reinterpret_cast<u8*>(lvl) + 0x80);
    const u32 type = obj_type(lvl->hdr.id);
    for (LevelLinkRing* r = head->next; r != head; r = r->next) {
        ObjClass* o = r->object;
        const u32 id = o->hdr.id;
        if (obj_type(id) == type) continue;
        if (enter) {
            ObjClass* m = g_006cffd0[obj_class(id)];
            m->vt->slot_40(m, &o->hdr);
        } else {
            ObjClass* m = g_006cffd0[obj_type(id)];
            m->vt->slot_44(m);
        }
    }
}
// @gow1 00386ad0 @gow2 0041ebf0  (the PS3 reads through a null level; it never gets one)
void instance_set_push(ObjClass* c, ObjHdr* level) {
    LevelSet* w = lset(c);
    ObjClass* lvl = sub_of_hdr(level);
    w->top = s32(w->top) + 1;
    w->levels[s32(w->top)] = lvl;
    tell_level_classes(lvl, true);
}
// @gow1 00386968 @gow2 0041ee14
ObjHdr* instance_set_pop(ObjClass* c) {
    LevelSet* w = lset(c);
    const s32 t = w->top;
    w->top = t - 1;
    ObjClass* lvl = t < 0 ? nullptr : w->levels[t].get();
    tell_level_classes(lvl, false);
    return hdr_of_sub(lvl);
}

// @gow1 003877f8 @gow2 0041fe48
void instance_level_dtor(ObjClass* c) { c->vt = &g_obj_class_root_vt; }
// @gow1 003876e0 @gow2 0041fc90
void instance_level_destroy_self(ObjClass* c) {
    instance_level_dtor(c);
    mem::free_checked(c);
}
// @gow1 00385ab8 @gow2 0041e068
void instance_level_register(ObjClass*) {}

}  // namespace gowc::engine
