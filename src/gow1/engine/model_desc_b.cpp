// SuperMedo God of War Collection PC - decompiled GOW1: an empty model description (// class 15's server table 0x4d5b90 slot 0x38 in A's pooled_server.cpp). The layout is A's ModelDesc
// (model_record.cpp, 0xa8 bytes); only the fields set here are named.
#include "gow1/engine/heap_array.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

extern const HeapArrayVt g_model_data_array_vt;   // 0x4d5ae8 model_record.cpp
extern const HeapArrayVt g_class4_array_vt;       // 0x4d5c10 model_record.cpp

namespace {
struct EmptyModelDesc {
    be<u32> id;          // 0x00 0x2000f
    be<u32> ring;        // 0x04 none
    HeapArray class8;    // 0x08
    HeapArray model_data;   // 0x20
    HeapArray class4;    // 0x38
    be<u32> _50;         // 0x50
    be<u32> _54;         // 0x54
    be<u64> _58;         // 0x58
    be<u64> _60;         // 0x60
    u8 _68[0x40];        // 0x68 (not set)
};
static_assert(sizeof(EmptyModelDesc) == 0xa8);
}  // namespace

// A model description with no record behind it: no link ring, the three arrays empty (on the current heap),
// +0x58 = 0, +0x60 = ~0, +0x50 = 0; the rest is left as allocated.
// @gow1 0038cd20
u32 model_desc_make_empty(ObjClass*) {
    auto* d = static_cast<EmptyModelDesc*>(mem::alloc(sizeof(EmptyModelDesc)));
    d->ring = 0;
    d->id = 0x2000f;
    heap_array_init(&d->class8, &g_class8_array_vt, 0);
    heap_array_init(&d->model_data, &g_model_data_array_vt, 0);
    heap_array_init(&d->class4, &g_class4_array_vt, 0);
    d->_58 = 0;
    d->_60 = ~u64(0);
    d->_50 = 0;
    return addr_of(d);
}

}  // namespace gowc::engine

