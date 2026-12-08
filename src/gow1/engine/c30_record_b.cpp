// SuperMedo God of War Collection PC - decompiled GOW1: class 30's record done (slot 0x2c of its levels'
// vtable 0x4d7298). Like class 13's (c13_obj_finish 0x195a4c): the objects linked to the record hear of it,
// then the link ring goes back to its pool.
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

namespace {
// a ring from the link pool: the head's third word is its pool, the others' an object
struct RecordRing {
    bep<RecordRing> next, prev;   // 0x00
    bep<void> item;               // 0x08
};
}  // namespace

// @gow1 001d729c  slot 0x2c: the record's link ring (o + 4): each class 4 object on it gets `o` in the word its
// +0x24 points to; then the links freed into the ring's pool, the head (emptied) into the link pool, o + 4 cleared
void c30_record_done(ObjClass*, void*, ObjHdr* o) {
    auto& ring_word = *reinterpret_cast<bep<RecordRing>*>(reinterpret_cast<u8*>(o) + 4);
    RecordRing* ring = ring_word.get();
    if (!ring) return;
    for (RecordRing* n = ring->next.get(); n != ring; n = n->next.get()) {
        auto* item = static_cast<u8*>(n->item.get());
        if (obj_class(*reinterpret_cast<be<u32>*>(item)) != 4) continue;
        bep<ObjHdr>* owner = reinterpret_cast<bep<bep<ObjHdr>>*>(item + 0x24)->get();
        *owner = o;
    }
    ring = ring_word.get();
    if (ring) {
        set_link_pool(static_cast<mem::Pool*>(ring->item.get()));
        for (RecordRing* n = ring->next.get(); n != ring;) {
            RecordRing* next = n->next.get();
            link_free(n);
            n = next;
        }
        ring->prev = ring;
        ring->next = ring;
        mem::pool_free(link_pool(), ring);
    }
    ring_word = nullptr;
}

}  // namespace gowc::engine
