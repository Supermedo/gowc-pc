// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the heap arrays' grow and the
// model description's array classes (class 8 / model data / class 4 arrays, their destructor families), and
// the model record free callbacks. Moved here from src/gow1/engine/touch_slots.cpp (the
// grow), src/gow1/engine/model_record.cpp (the rest). Down the chain each class writes its own vtable: the
// array's, the base's (which frees the storage), the root's; the deleting ones free the object last.
// GOW2 has two copies of the model data array class (tables 0x5167f0 and 0x516828, one per description array);
// both use these functions, so a GOW2 destructor writes g_model_data_array_vt (nothing reads it afterwards).
#include <cstring>

#include "gowc/game.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/object.h"
#include "gow1/engine/touch_slots.h"
#include "gow1/mem/heap.h"
#include "gow1/render/model_instance.h"

namespace gowc::engine {

// (declared extern so the const tables below have external linkage; model_record.cpp and others name them)
extern const HeapArrayVt g_model_data_array_vt, g_model_data_array_base_vt, g_model_data_array_root_vt;
extern const HeapArrayVt g_class4_array_vt, g_class4_array_base_vt, g_class4_array_root_vt;
#if GOWC_GAME == 2
extern const HeapArrayVt g_model_data_array_vt_b;
#endif

namespace {

// the grow, written once: `shift` is log2 of the element size
void grow(HeapArray* a, u32 by, u32 shift) {
    const u32 more = u32(a->grow_by) < by ? by : u32(a->grow_by);
    const u32 cap = u32(a->capacity) + more;
    a->capacity = cap;
    mem::Heap* cur = mem::heap_current();
    if (cur) mem::heap_set_current(a->heap ? a->heap.get() : mem::g_root_heap.get());
    void* data = cap ? mem::alloc(cap << shift) : nullptr;
    if (cur) mem::heap_set_current(cur);
    if (u32(a->count) == 0) {
        a->data = static_cast<u8*>(data);   // (the old storage is not freed: as on the PS3)
        return;
    }
    std::memmove(data, a->data.get(), u32(a->count) << shift);   // @lib gow1 0031c5ec memmove
    if (a->data) mem::free_checked(a->data.get());
    a->data = static_cast<u8*>(data);
}

}  // namespace

// @gow1 003817a4 @gow1 0035a028 @gow2 003a6954 @gow1 0038c728 @gow2 00424c38 @gow2 00424dec @gow1 0038cfd8 @gow1 0034f324 @gow2 0039cb24 @gow1 0034eb1c  (identical copies)
void heap_array_grow_words(HeapArray* a, u32 by) { grow(a, by, 2); }
// @gow1 0034f170 @gow2 0039c970
void heap_array_grow_halves(HeapArray* a, u32 by) { grow(a, by, 1); }

void class8_array_dtor(HeapArray* a);
void class8_array_delete(HeapArray* a);
void model_data_array_dtor(HeapArray* a);
void model_data_array_delete(HeapArray* a);
void class4_array_dtor(HeapArray* a);
void class4_array_delete(HeapArray* a);

const HeapArrayVt g_class8_array_vt = {   // @gow1 004d22d0 @gow2 00511fa8
    reinterpret_cast<void (*)()>(class8_array_dtor), reinterpret_cast<void (*)()>(class8_array_delete), gowc::engine::heap_array_grow_words,
};
const HeapArrayVt g_model_data_array_vt = {   // @gow1 004d5ae8
    reinterpret_cast<void (*)()>(model_data_array_dtor), reinterpret_cast<void (*)()>(model_data_array_delete), gowc::engine::heap_array_grow_words,
};
const HeapArrayVt g_class4_array_vt = {   // @gow1 004d5c10
    reinterpret_cast<void (*)()>(class4_array_dtor), reinterpret_cast<void (*)()>(class4_array_delete), gowc::engine::heap_array_grow_words,
};
#if GOWC_GAME == 2
// GOW2's second copy of the model data array class (the description's array at +0x48)
const HeapArrayVt g_model_data_array_vt_b = {   // @gow2 00516828
    reinterpret_cast<void (*)()>(model_data_array_dtor), reinterpret_cast<void (*)()>(model_data_array_delete), gowc::engine::heap_array_grow_words,
};
#endif

// @gow1 0021f6b8 @gow2 001810b0  a kind 3 object destroyed (its vtable's slot 1, the deleting destructor)
void model_obj_delete(void* obj) {
    if (obj) vcall<void>(obj, 1);
}
// @gow1 0021f948 @gow2 00181340  a model instance freed
void model_instance_free(render::GameModelInstance* inst) { mem::free_checked(inst); }
// @gow1 00191308 @gow2 00287580
void model_obj_free(void* obj) { model_obj_delete(obj); }


void class8_array_root_dtor(HeapArray* a);
void class8_array_root_delete(HeapArray* a);
void class8_array_base_dtor(HeapArray* a);
void class8_array_base_delete(HeapArray* a);
void model_data_array_root_dtor(HeapArray* a);
void model_data_array_root_delete(HeapArray* a);
void model_data_array_base_dtor(HeapArray* a);
void model_data_array_base_delete(HeapArray* a);
void class4_array_root_dtor(HeapArray* a);
void class4_array_root_delete(HeapArray* a);
void class4_array_base_dtor(HeapArray* a);
void class4_array_base_delete(HeapArray* a);

namespace {
template <class F> void (*array_slot(F* f))() { return reinterpret_cast<void (*)()>(f); }
}  // namespace


const HeapArrayVt g_class8_array_base_vt = {   // @gow1 004d22e8 @gow2 00511fc0
    array_slot(class8_array_base_dtor), array_slot(class8_array_base_delete), nullptr,
};
// (+8 is the next object's first word, 0x4d2300; a root array never grows)
const HeapArrayVt g_class8_array_root_vt = {   // @gow1 004d22f8 @gow2 00511fd0
    array_slot(class8_array_root_dtor), array_slot(class8_array_root_delete), nullptr,
};
const HeapArrayVt g_model_data_array_base_vt = {   // @gow1 004d5b00
    array_slot(model_data_array_base_dtor), array_slot(model_data_array_base_delete), nullptr,
};
const HeapArrayVt g_model_data_array_root_vt = {   // @gow1 004d5b10
    array_slot(model_data_array_root_dtor), array_slot(model_data_array_root_delete), nullptr,
};
const HeapArrayVt g_class4_array_base_vt = {   // @gow1 004d5c28
    array_slot(class4_array_base_dtor), array_slot(class4_array_base_delete), nullptr,
};
const HeapArrayVt g_class4_array_root_vt = {   // @gow1 004d5c38 @gow2 00516f68
    array_slot(class4_array_root_dtor), array_slot(class4_array_root_delete), nullptr,
};

namespace {
void desc_array_chain(HeapArray* a, const HeapArrayVt* base, const HeapArrayVt* root) {
    a->vt = base;
    if (a->data) mem::free_checked(a->data.get());
    a->vt = root;
}
}  // namespace

// ---- the class-8 array (0x4d22d0 / 0x4d22e8 / 0x4d22f8)

// @gow1 00359e90 @gow2 003a67c8
void class8_array_root_dtor(HeapArray* a) { a->vt = &g_class8_array_root_vt; }
// @gow1 00359e60 @gow2 003a6798
void class8_array_root_delete(HeapArray* a) {
    a->vt = &g_class8_array_root_vt;
    mem::free_checked(a);
}
// @gow1 00359f04 @gow2 003a67d4
void class8_array_base_dtor(HeapArray* a) { desc_array_chain(a, &g_class8_array_base_vt, &g_class8_array_root_vt); }
// @gow1 00359e9c @gow2 003a6824
void class8_array_base_delete(HeapArray* a) {
    desc_array_chain(a, &g_class8_array_base_vt, &g_class8_array_root_vt);
    mem::free_checked(a);
}
// @gow1 00359f54 @gow2 003a688c
void class8_array_dtor(HeapArray* a) {
    a->vt = &g_class8_array_vt;
    desc_array_chain(a, &g_class8_array_base_vt, &g_class8_array_root_vt);
}
// @gow1 00359fb8 @gow2 003a68e4
void class8_array_delete(HeapArray* a) {
    a->vt = &g_class8_array_vt;
    desc_array_chain(a, &g_class8_array_base_vt, &g_class8_array_root_vt);
    mem::free_checked(a);
}

// ---- the model data array (0x4d5ae8 / 0x4d5b00 / 0x4d5b10)

// @gow1 0038c59c @gow2 004248f0 @gow2 0042492c
void model_data_array_root_dtor(HeapArray* a) { a->vt = &g_model_data_array_root_vt; }
// @gow1 0038c56c @gow2 004248c0 @gow2 004248fc
void model_data_array_root_delete(HeapArray* a) {
    a->vt = &g_model_data_array_root_vt;
    mem::free_checked(a);
}
// @gow1 0038c668 @gow2 00424aa0 @gow2 004249e8
void model_data_array_base_dtor(HeapArray* a) {
    desc_array_chain(a, &g_model_data_array_base_vt, &g_model_data_array_root_vt);
}
// @gow1 0038c600 @gow2 00424a38 @gow2 00424af0
void model_data_array_base_delete(HeapArray* a) {
    desc_array_chain(a, &g_model_data_array_base_vt, &g_model_data_array_root_vt);
    mem::free_checked(a);
}
// @gow1 0038c5a8 @gow2 00424938 @gow2 00424990
void model_data_array_dtor(HeapArray* a) {
    a->vt = &g_model_data_array_vt;
    desc_array_chain(a, &g_model_data_array_base_vt, &g_model_data_array_root_vt);
}
// @gow1 0038c6b8 @gow2 00424bc8 @gow2 00424b58
void model_data_array_delete(HeapArray* a) {
    a->vt = &g_model_data_array_vt;
    desc_array_chain(a, &g_model_data_array_base_vt, &g_model_data_array_root_vt);
    mem::free_checked(a);
}

// ---- the class-4 array (0x4d5c10 / 0x4d5c28 / 0x4d5c38)

// @gow1 0038ca48 @gow2 00428c7c
void class4_array_root_dtor(HeapArray* a) { a->vt = &g_class4_array_root_vt; }
// @gow1 0038ca18 @gow2 00428c4c
void class4_array_root_delete(HeapArray* a) {
    a->vt = &g_class4_array_root_vt;
    mem::free_checked(a);
}
// @gow1 0038ccd0
void class4_array_base_dtor(HeapArray* a) { desc_array_chain(a, &g_class4_array_base_vt, &g_class4_array_root_vt); }
// @gow1 0038cc68
void class4_array_base_delete(HeapArray* a) {
    desc_array_chain(a, &g_class4_array_base_vt, &g_class4_array_root_vt);
    mem::free_checked(a);
}
// @gow1 0038cc10
void class4_array_dtor(HeapArray* a) {
    a->vt = &g_class4_array_vt;
    desc_array_chain(a, &g_class4_array_base_vt, &g_class4_array_root_vt);
}
// @gow1 0038cf68
void class4_array_delete(HeapArray* a) {
    a->vt = &g_class4_array_vt;
    desc_array_chain(a, &g_class4_array_base_vt, &g_class4_array_root_vt);
    mem::free_checked(a);
}

// @gow1 0018e938 @gow2 00283604  model data `k` becomes a private heap copy (+0x114 |= 0x20000)
// @lib gow1 0031c028 memcpy
void model_obj_own_data(u8* o, u32 k) {
    auto& slot = ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(o + 0xe8)))[k];
    const u32 size = *reinterpret_cast<be<u32>*>(ptr<u8>(u32(slot)) + 4);
    void* copy = mem::heap_alloc(mem::heap_current(), size, 0x10);
    const u8* src = ptr<u8>(u32(slot));
    std::memcpy(copy, src, *reinterpret_cast<const be<u32>*>(src + 4));
    slot = addr_of(copy);
    auto& flags = *reinterpret_cast<be<u32>*>(o + 0x114);
    flags = u32(flags) | 0x20000;
}

}  // namespace gowc::engine
