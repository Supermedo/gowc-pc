// SuperMedo God of War Collection PC - decompiled GOW1: static initializers of packages P01-P02 (hero
// control, viewport/patrol: 0x1b574-0x4e8f4) and the shared std::list clear.
#include <initializer_list>
#include "gow1/engine/heap_array.h"
#include "gow1/engine/touch_slots.h"
#include "gow1/game/statics.h"
#include "gow1/engine/object.h"

// not decompiled yet
extern "C" {
// virtual functions of the heap-backed arrays in the viewport file
}

namespace gowc::game {

void array32_root_delete(engine::HeapArray* a);   // 34edf8 below
void array32_root_dtor(engine::HeapArray* a);   // 34ee28 below
void array32_dtor(engine::HeapArray* a);   // 34ee70 below
void array32_base_delete(engine::HeapArray* a);   // 34ef80 below
void array32_base_dtor(engine::HeapArray* a);   // 34efe8 below
void array32_delete(engine::HeapArray* a);   // 34f0a8 below
void array16_root_delete(engine::HeapArray* a);   // 34ee34 below
void array16_root_dtor(engine::HeapArray* a);   // 34ee64 below
void array16_base_delete(engine::HeapArray* a);   // 34eec8 below
void array16_base_dtor(engine::HeapArray* a);   // 34ef30 below
void array16_delete(engine::HeapArray* a);   // 34f038 below
void array16_dtor(engine::HeapArray* a);   // 34f118 below

void list12_clear(ListHead* head) {
    ListHead* node = head->next;
    while (node != head) {
        ListHead* next = node->next;
        mem::pool_free(mem::g_heaps.pool_12, node);
        node = next;
    }
    head->prev = head;
    head->next = head;
}

// =========================================================================================================
// hero (0x1b574-0x3a794): 32 slots with an id (0xffff = free), a slot count and a std::list

struct HeroSlot {
    be<u16> id;          // +0x00 0xffff = free
    u8 _unk_02[0x12];
};
GOWC_SIZE(HeroSlot, 0x14);

struct HeroStatics {
    HeroSlot slots[32];        // +0x000 (0x539c70)
    u8 _unk_280[0x108];
    be<u16> slot_count;        // +0x388 (0x539ff8)
    u8 _pad_38a[2];
    ListHead list;             // +0x38c (0x539ffc) std::list, nodes from the 12-byte pool
};
GOWC_OFFSET(HeroStatics, slot_count, 0x388);
GOWC_OFFSET(HeroStatics, list, 0x38c);
GOWC_SIZE(HeroStatics, 0x394);
HeroStatics g_hero_statics;   // @gow1 00539c70 @gow2-twin 00576868

// marks every slot free; returns the new slot count
// @gow1 00039be4 @gow2-twin 00044ce4
static u16 hero_reset_slots() {
    for (HeroSlot& s : g_hero_statics.slots) s.id = 0xffff;
    return 0;
}

// @gow1 0003a6a8 @gow1 0003a784 @gow2-open 0002f3a8
void hero_static_init() {
    g_hero_statics.slot_count = hero_reset_slots();
    init(&g_hero_statics.list);
}

// destroy path of 0x3a6a8
// @gow1 0003a774 @gow2-open 0002f398
void hero_static_term() { list12_clear(&g_hero_statics.list); }

// @gow1 0003b23c  a level goes: every object of the list (node +8) has its actor (+4) told (its slot 31)
void hero_list_level_gone(engine::ObjClass* level) {
    ListHead* head = &g_hero_statics.list;
    for (ListHead* n = head->next.get(); n != head;) {
        auto* node = reinterpret_cast<u8*>(n);
        n = n->next.get();
        u8* obj = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(node + 8)));
        void* actor = ptr<void>(u32(*reinterpret_cast<be<u32>*>(obj + 4)));
        engine::vcall<void>(actor, 31, level);
    }
}

// =========================================================================================================
// viewport (0x3a794-0x46c2c): three heap-backed arrays of 0x100 elements and an 0x2000-byte buffer

using engine::HeapArray;
using engine::HeapArrayVt;

const HeapArrayVt g_array16_vt = {   // @gow1 004d1428 @gow2-twin 005113e8
    reinterpret_cast<void (*)()>(array16_dtor), reinterpret_cast<void (*)()>(array16_delete), gowc::engine::heap_array_grow_halves,
};
const HeapArrayVt g_array16_base_vt = {   // @gow1 004d1440 @gow2-twin 00511400
    reinterpret_cast<void (*)()>(array16_base_dtor), reinterpret_cast<void (*)()>(array16_base_delete), nullptr,
};
const HeapArrayVt g_array16_base2_vt = {   // @gow1 004d1450 @gow2-twin 00511410
    reinterpret_cast<void (*)()>(array16_root_dtor), reinterpret_cast<void (*)()>(array16_root_delete), nullptr,
};
const HeapArrayVt g_array32_vt = {   // @gow1 004d1460 @gow2-twin 00511420
    reinterpret_cast<void (*)()>(array32_dtor), reinterpret_cast<void (*)()>(array32_delete), gowc::engine::heap_array_grow_words,
};
const HeapArrayVt g_array32_base_vt = {   // @gow1 004d1478 @gow2-twin 00511438
    reinterpret_cast<void (*)()>(array32_base_dtor), reinterpret_cast<void (*)()>(array32_base_delete), nullptr,
};
const HeapArrayVt g_array32_base2_vt = {   // @gow1 004d1488 @gow2-twin 00511448
    reinterpret_cast<void (*)()>(array32_root_dtor), reinterpret_cast<void (*)()>(array32_root_delete), nullptr,
};

struct ViewportArrays {
    u8 _unk_00[4];             // +0x00 (0x53a018)
    HeapArray words_a;         // +0x04 0x100 words
    bep<u8> buffer;            // +0x1c 0x2000 bytes
    be<u32> buffer_unk_20;     // +0x20 0x400
    be<u32> buffer_unk_24;     // +0x24 0x400
    HeapArray words_b;         // +0x28 0x100 words
    HeapArray halves;          // +0x40 0x100 halfwords
};
GOWC_OFFSET(ViewportArrays, words_a, 0x04);
GOWC_OFFSET(ViewportArrays, buffer, 0x1c);
GOWC_OFFSET(ViewportArrays, words_b, 0x28);
GOWC_OFFSET(ViewportArrays, halves, 0x40);
GOWC_SIZE(ViewportArrays, 0x58);
ViewportArrays g_viewport_arrays;   // @gow1 0053a018

// The array constructor, inlined three times: remember the current heap, then allocate the storage from
// it (or from Root when it was null) while keeping the caller's current heap.
static void construct_heap_array(HeapArray* a, const HeapArrayVt* vt, u32 bytes) {
    a->heap = mem::heap_current();
    a->vt = vt;
    a->capacity = 0x100;
    a->count = 0;
    a->data = nullptr;
    void* p;
    mem::Heap* current = mem::heap_current();
    if (!current) {
        p = mem::alloc(bytes);
    } else {
        mem::Heap* h = a->heap;
        if (!h) h = mem::g_root_heap;
        mem::heap_set_current(h);
        p = mem::alloc(bytes);
        mem::heap_set_current(current);
    }
    a->data = static_cast<u8*>(p);
    a->grow_by = 0;
}

// @gow1 000468d8 @gow1 00046c1c @gow2-open 00046d44
void viewport_static_init() {
    ViewportArrays& v = g_viewport_arrays;
    construct_heap_array(&v.halves, &g_array16_vt, 0x200);
    construct_heap_array(&v.words_b, &g_array32_vt, 0x400);
    construct_heap_array(&v.words_a, &g_array32_vt, 0x400);
    v.buffer = static_cast<u8*>(mem::alloc(0x2000));
    v.buffer_unk_20 = 0x400;
    v.buffer_unk_24 = 0x400;
}

// destroy path of 0x468d8 (the array destructors inlined: each base class resets the vtable)
// @gow1 00046c0c @gow2-open 00046d34 @gow2-open 00053c48 @gow2-open 00071b48 @gow2-open 00073db0 @gow2-open 00078da8 @gow2-open 00079724 @gow2-open 0007c124 @gow2-open 000814f0 @gow2-open 00098ff8 @gow2-open 0009c97c @gow2-open 0010fa88 @gow2-open 001125c8 @gow2-open 0011904c @gow2-open 0011e35c
void viewport_static_term() {
    ViewportArrays& v = g_viewport_arrays;
    mem::free_checked(v.buffer);
    for (HeapArray* a : {&v.words_a, &v.words_b}) {
        if (a->data) {
            a->vt = &g_array32_base_vt;
            mem::free_checked(a->data);
        }
        a->vt = &g_array32_base2_vt;
    }
    v.halves.vt = &g_array16_base_vt;
    if (v.halves.data) mem::free_checked(v.halves.data);
    v.halves.vt = &g_array16_base2_vt;
}

// =========================================================================================================
// 0x46c2c-0x46d6c: nothing to construct

// @gow1 00046d68
void tu_00046c2c_static_init() {}

// =========================================================================================================
// 0x46d6c-0x4e8f4

mem::Pool* g_tu_00046d6c_pool;   // @gow1 0053a094

// @gow1 0004e5f8
static mem::Pool* tu_00046d6c_no_pool() { return nullptr; }

// @gow1 0004e894 @gow1 0004e8e4 @gow2-open 00053c58
void tu_00046d6c_static_init() { g_tu_00046d6c_pool = tu_00046d6c_no_pool(); }

}  // namespace gowc::game

// =========================================================================================================
// the two viewport array classes' destructor families (0x34edf8-0x34f118). Down the
// chain each class writes its own vtable: the array's, the base's (which frees the storage), the root's
// (base2). The deleting ones free the object last. The fn_ names in the vtables above are bridged in
// libm/lib_bridges.cpp until they use these names.

namespace gowc::game {

namespace {
void viewport_array_chain(engine::HeapArray* a, const engine::HeapArrayVt* base,
                          const engine::HeapArrayVt* root) {
    a->vt = base;
    if (a->data) mem::free_checked(a->data.get());
    a->vt = root;
}
}  // namespace

// ---- the 4-byte element array (0x4d1460 / 0x4d1478 / 0x4d1488)

// @gow1 0034ee28 @gow2-twin 0039c628
void array32_root_dtor(engine::HeapArray* a) { a->vt = &g_array32_base2_vt; }
// @gow1 0034edf8 @gow2-twin 0039c5f8
void array32_root_delete(engine::HeapArray* a) {
    a->vt = &g_array32_base2_vt;
    mem::free_checked(a);
}
// @gow1 0034efe8 @gow2-twin 0039c7e8
void array32_base_dtor(engine::HeapArray* a) { viewport_array_chain(a, &g_array32_base_vt, &g_array32_base2_vt); }
// @gow1 0034ef80 @gow2-twin 0039c780
void array32_base_delete(engine::HeapArray* a) {
    viewport_array_chain(a, &g_array32_base_vt, &g_array32_base2_vt);
    mem::free_checked(a);
}
// @gow1 0034ee70 @gow2-twin 0039c670
void array32_dtor(engine::HeapArray* a) {
    a->vt = &g_array32_vt;
    viewport_array_chain(a, &g_array32_base_vt, &g_array32_base2_vt);
}
// @gow1 0034f0a8 @gow2-twin 0039c838
void array32_delete(engine::HeapArray* a) {
    a->vt = &g_array32_vt;
    viewport_array_chain(a, &g_array32_base_vt, &g_array32_base2_vt);
    mem::free_checked(a);
}

// ---- the 2-byte element array (0x4d1428 / 0x4d1440 / 0x4d1450)

// @gow1 0034ee64 @gow2-twin 0039c664
void array16_root_dtor(engine::HeapArray* a) { a->vt = &g_array16_base2_vt; }
// @gow1 0034ee34 @gow2-twin 0039c634
void array16_root_delete(engine::HeapArray* a) {
    a->vt = &g_array16_base2_vt;
    mem::free_checked(a);
}
// @gow1 0034ef30 @gow2-twin 0039c730
void array16_base_dtor(engine::HeapArray* a) { viewport_array_chain(a, &g_array16_base_vt, &g_array16_base2_vt); }
// @gow1 0034eec8 @gow2-twin 0039c6c8
void array16_base_delete(engine::HeapArray* a) {
    viewport_array_chain(a, &g_array16_base_vt, &g_array16_base2_vt);
    mem::free_checked(a);
}
// @gow1 0034f118 @gow2-twin 0039c918
void array16_dtor(engine::HeapArray* a) {
    a->vt = &g_array16_vt;
    viewport_array_chain(a, &g_array16_base_vt, &g_array16_base2_vt);
}
// @gow1 0034f038 @gow2-twin 0039c8a8
void array16_delete(engine::HeapArray* a) {
    a->vt = &g_array16_vt;
    viewport_array_chain(a, &g_array16_base_vt, &g_array16_base2_vt);
    mem::free_checked(a);
}

}  // namespace gowc::game
