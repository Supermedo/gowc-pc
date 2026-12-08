// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: class 39's (GOW2 27's) level records,
// packed record sets (moved from src/gow1/engine/stencil_volume.cpp).
#include <cstring>

#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/material.h"

namespace gowc::engine {

namespace {
be<u32>& word(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }
}  // namespace

// @gow1 0019d854 @gow2 00294fa4  the batch is deactivated with the volume, and destroyed with it (moved from
// gow1/engine/stencil_volume.cpp)
bool c27_can_deactivate(ObjClass*, ObjHdr* o) {
    auto* b = ptr<ObjHdr>(u32(word(o, 0x10c)));
    if (u16(b->state) & kObjStateActive) {
        ObjClass* c = obj_class_by_index(u16(u32(b->id) & 0xffff));
        c->vt->deactivate(c, b);
    }
    if (u16(o->state) & kObjStateDestroy) b->state = u16(u16(b->state) | kObjStateKill | kObjStateDestroy);
    return true;
}

// @gow1 0019d8f4 @gow2 002951c0  the batch (+0x10c, a class 28 object) takes the volume's slot (moved from
// gow1/engine/stencil_volume.cpp)
bool c27_can_activate(ObjClass*, ObjHdr* o) {
    auto* b = ptr<ObjHdr>(u32(word(o, 0x10c)));
    b->slot = u16(o->slot);
    return true;
}

// @gow1 0019ee1c @gow2 0029656c  slot 0x28 of class 39: a level record's packed record set, swapped in place and copied
// (its size at +0xc) into a block of the current heap
ObjHdr* c27_record_load(ObjClass*, void*, void* payload) {
    auto* p = static_cast<u8*>(payload);
    render::packed_record_set_swap(p);
    void* copy = mem::heap_alloc(mem::heap_current(), word(p, 0xc), 0x10);
    std::memcpy(copy, p, word(p, 0xc));
    return static_cast<ObjHdr*>(copy);
}

}  // namespace gowc::engine
