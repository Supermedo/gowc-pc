// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: object handles (moved from src/gow1/game/actor.cpp).
#include "engine/game/obj_handles.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

// @gow1 00066600 @gow2 00072558  a handle {kind:3, serial:20, index:9} for obj, noted on the instance's handle ring
be<u32>* obj_handle_create(be<u32>* out, HandleTable* t, Instance* in, void* obj, u32 kind) {
    u32 serial = u32(t->serial) + 0x1000;
    t->serial = serial;
    if ((serial & 0xfffff000) == 0) {   // the serial part never becomes 0
        serial += 0x1000;
        t->serial = serial;
    }
    const u32 index = u32(t->free);
    const u32 handle = (kind << 29) | ((serial >> 3) & 0x1ffffe00) | (index & 0x1ff);
    *out = handle;
    HandleEntry& e = t->entries[index];
    t->free = s32(u32(e.handle) << 3) >> 3;
    e.obj = obj;
    e.instance = in;
    e.handle = handle;
    if (in) {
        auto* ring = static_cast<HandleNode*>(in->_f4.get());
        if (!ring) {
            ObjClass* c = g_006cffd0[1];
            auto* level = static_cast<u8*>(c->vt->slot_50(c, in));
            ring = static_cast<HandleNode*>(mem::pool_alloc(*reinterpret_cast<bep<mem::Pool>*>(level + 0x94)));
            ring->prev = ring;
            ring->next = ring;
            in->_f4 = ring;
        }
        auto* n = static_cast<HandleNode*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
        n->handle = handle;
        n->prev = nullptr;
        HandleNode* tail = ring->prev.get();
        n->next = ring;
        ring->prev = n;
        n->prev = tail;
        tail->next = n;
    }
    return out;
}

}  // namespace gowc::engine
