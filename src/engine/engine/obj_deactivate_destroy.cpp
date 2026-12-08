// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: an object held in a cell put away for good (moved from
// src/gow1/engine/small_engine_b.cpp: GOW2's hero effect destructors use it).
#include "gow1/engine/object.h"

namespace gowc::engine {

// @gow1 000d5590 @gow2 000df654  the object `*h` deactivated (when active) and destroyed
void obj_deactivate_destroy(bep<ObjHdr>* h) {
    ObjHdr* o = h->get();
    if (u16(o->state) & kObjStateActive) {
        ObjClass* c = obj_class_of(o);
        c->vt->deactivate(c, o);
    }
    o = h->get();
    ObjClass* c = obj_class_of(o);
    c->vt->destroy(c, o);
}

}  // namespace gowc::engine
