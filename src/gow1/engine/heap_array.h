// SuperMedo God of War Collection PC - decompiled GOW1: an array that allocates its storage from the heap
// that was current when it was constructed (0x18 bytes). Every element type is its own class (vtable); the
// constructors and the push are inlined everywhere.
#pragma once
#include "gow1/mem/heap.h"

namespace gowc::engine {

struct HeapArray;
struct HeapArrayVt {
    void (*slot_00)();                    // 0x00
    void (*slot_04)();                    // 0x04
    void (*grow)(HeapArray* a, u32 by);   // 0x08 (only the most derived classes have it)
};

struct HeapArray {
    bep<const HeapArrayVt> vt;   // 0x00
    be<u32> count;               // 0x04
    bep<u8> data;                // 0x08
    bep<mem::Heap> heap;         // 0x0c the heap current at construction
    be<u32> capacity;            // 0x10 elements
    be<u32> grow_by;             // 0x14 elements added when full; 0: the push writes past the end
};
GOWC_SIZE(HeapArray, 0x18);

extern const HeapArrayVt g_class8_array_vt;   // 0x4d22d0
extern const HeapArrayVt g_class8_array_base_vt;   // 0x4d22e8 (model_record.cpp)
extern const HeapArrayVt g_class8_array_root_vt;   // 0x4d22f8

// the array constructor (inlined everywhere): room for `n` words on the array's heap (the root heap when
// none was current)
inline void heap_array_init(HeapArray* a, const HeapArrayVt* vt, u32 n) {
    a->vt = vt;   // (the base class's vtable is written first, then this one)
    a->count = 0;
    a->heap = mem::heap_current();
    a->data = nullptr;
    a->capacity = n;
    mem::Heap* cur = mem::heap_current();
    if (cur) mem::heap_set_current(a->heap ? a->heap.get() : mem::g_root_heap.get());
    void* data = n ? mem::alloc(n << 2) : nullptr;
    if (cur) mem::heap_set_current(cur);
    a->grow_by = 0;
    a->data = static_cast<u8*>(data);
}

// the array destructor (inlined): its storage freed (the vtables of the destructor chain are written on
// the way, 0x4d22e8 then the base's 0x4d22f8; nothing calls through them)
inline void heap_array_destruct(HeapArray* a) {
    if (a->data) mem::free_checked(a->data.get());
}

inline void heap_array_push(HeapArray* a, u32 v) {
    if (u32(a->count) >= u32(a->capacity) && u32(a->grow_by)) a->vt->grow(a, a->grow_by);
    reinterpret_cast<be<u32>*>(a->data.get())[u32(a->count)] = v;
    a->count = u32(a->count) + 1;
}

}  // namespace gowc::engine
