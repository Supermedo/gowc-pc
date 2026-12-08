// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: class c13's and the HFSM class's levels let their
// objects go (moved from src/gow1/engine/level_sets.cpp and world_class.cpp: GOW2's level
// teardown reaches them).
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

// @gow1 00197540 @gow2 0028deb0  each active object of the level let go through the level's own slot 0x60
void c13_level_release_active(ObjClass* l) {
    for (ObjLink* n = l->active.get(); n;) {
        l->vt->can_deactivate(l, obj_from_active_link(n));
        n = n->next.get();
    }
}

// @gow1 00199684 @gow2 00290184  slot 0x60: the level's objects let go, then the base's deactivate (inlined)
bool c13_level_can_deactivate(ObjClass* c, ObjHdr* o) {
    c13_level_release_active(o ? sub_of_hdr(o) : nullptr);
    return level_base_can_deactivate(c, o);
}


// @gow1 0013bf98 @gow2 0022e600  the HFSM class vtable's extra slot 0x6c (0x4d45fc, past the 27 the port's ObjClassVt
// has): each active HFSM let go through the level's own slot 0x60
void hfsm_class_release_active(ObjClass* l) {
    for (ObjLink* n = l->active.get(); n;) {
        l->vt->can_deactivate(l, obj_from_active_link(n));
        n = n->next.get();
    }
}

// @gow1 0013cb78 @gow2 0022f408  slot 0x60: the level's HFSMs let go (its vtable's slot 0x6c, always the HFSM class's),
// then the base's deactivate (inlined)
bool hfsm_level_can_deactivate(ObjClass* c, ObjHdr* o) {
    hfsm_class_release_active(o ? sub_of_hdr(o) : nullptr);
    return level_base_can_deactivate(c, o);
}

}  // namespace gowc::engine
