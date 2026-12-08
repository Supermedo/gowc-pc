// SuperMedo God of War Collection PC - decompiled GOW1: class 1's level records (slot 28 of 0x4d4df0).
// Type 2 is an InstanceDef (file layout without the 0x18 name). Anything else is a LevelRootDef: a
// counted list of 16-byte items, name hashes, and a geometry blob endian-swapped in place then copied.
#include <cstring>
#include <utility>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

namespace gowc::engine {

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}
void swap32s_if(u8* p, u32 n) {
    if (s32(n) != 0) swap32s(p, n);
}

u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }

}  // namespace

// geom_endian_swap (0x387aa0) and its header/array swaps moved to src/engine/engine/geom_swap.cpp
void geom_endian_swap(u8* p, s32 to_native);

namespace {

void swap_instance_payload(u8* p) {
    // node_id and flags: two halfwords (lhzu 0x1c / lhz 2, 0x15ee84). (This was one swap32, which
    // exchanged them: every InstanceDef had its flags as node_id and its node_id as flags, so attach_to found no
    // parent, e.g. gosparkle21 -> gospike1 (node 298) in CXT_bvboss.)
    swap16(p + 0x1c);
    swap16(p + 0x1e);
    swap32s(p + 0x20, 4);
    swap32s(p + 0x30, 3);
    swap32(p + 0x3c);
    swap32s(p + 0x40, 4);
    swap32(p + 0x50);
    swap16(p + 0x54);
    swap16(p + 0x56);
    swap16(p + 0x58);
    swap16(p + 0x5a);
}

ObjHdr* load_instance(u8* rec, u8* p) {
    swap_instance_payload(p);
    auto* o = static_cast<InstanceDef*>(mem::alloc(sizeof(InstanceDef)));
    o->id = (word(p, 0) & 0x0fff0000) | 1;
    o->_04 = 0;
    o->model_def = nullptr;
    if (p[4]) o->model_def = static_cast<const u8*>(find_named(reinterpret_cast<char*>(p + 4)));
    std::memcpy(reinterpret_cast<u8*>(o) + 0x24, p + 0x1c, 0x40);
    std::strcpy(reinterpret_cast<char*>(o) + 0xc, reinterpret_cast<char*>(rec + 8));
    return reinterpret_cast<ObjHdr*>(o);
}

void heap_buffer_fill(HeapBuffer* b, u32 n, const u8* src) {
    mem::Heap* cur = mem::heap_current();
    if (cur) mem::heap_set_current(b->heap ? b->heap.get() : mem::g_root_heap.get());
    auto* data = static_cast<u8*>(mem::alloc(n << 4));
    for (u32 i = 0; i < n; ++i) {
        u8* s = data + i * 16;
        *reinterpret_cast<be<u32>*>(s) = 0;
        *reinterpret_cast<be<u16>*>(s + 4) = 0xffff;
        *reinterpret_cast<be<u16>*>(s + 6) = 0xffff;
        *reinterpret_cast<be<u16>*>(s + 8) = 0xffff;
        *reinterpret_cast<be<u16>*>(s + 0xa) = 0xffff;
        *reinterpret_cast<be<u32>*>(s + 0xc) = 0xcf000000;
    }
    if (cur) mem::heap_set_current(cur);
    b->data = data;
    std::memmove(data, src, n << 4);
}

ObjHdr* load_root(u8* rec, u8* p) {
    swap32(p + 0x1c);
    swap32(p + 0x20);
    swap32(p + 0x24);
    swap32(p + 0x28);
    const u32 count = word(p, 0x1c);
    if (count) {
        for (u32 i = 0; i < count; ++i) {
            u8* item = p + 0x2c + i * 16;
            swap32(item);
            swap16(item + 4);
            swap16(item + 6);
            swap16(item + 8);
            swap16(item + 0xa);
            swap32(item + 0xc);
        }
    }
    auto* o = static_cast<LevelRootDef*>(mem::alloc(sizeof(LevelRootDef)));
    o->id = (word(p, 0) & 0x0fff0000) | 1;
    o->_08 = 0;
    o->deps = nullptr;
    if (p[4]) o->deps = find_named(reinterpret_cast<char*>(p + 4));
    o->buffer.vt = &g_heap_buffer_base_vt;
    o->buffer.size = 0;
    o->buffer.heap = mem::heap_current();
    o->buffer.vt = &g_heap_buffer_vt;
    o->buffer.data = nullptr;
    o->buffer.size = count;
    if (count) {
        heap_buffer_fill(&o->buffer, count, p + 0x2c);
        auto* hashes = static_cast<be<u32>*>(mem::heap_alloc(mem::heap_current(), count << 2, 8));
        o->hashes = reinterpret_cast<u32*>(hashes);
        const char* names = reinterpret_cast<char*>(p + 0x2c + (count << 4));
        for (u32 i = 0; i < count; ++i) hashes[i] = name_hash(names + i * 0x18, 0);
        u8* geom = p + word(p, 0x28);
        geom_endian_swap(geom, 1);
        const u32 n0 = word(geom, 0);
        const u32 n2 = word(geom, 8);
        const u32 n4 = word(geom, 0x10);
        const u32 bytes = ((n0 + n2 + n0 + n4) << 6) + 0x70;
        u8* dst = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), bytes, 0x10));
        std::memset(dst, 0, bytes);
        const u32 a = n0 << 6;
        const u32 b = n2 << 6;
        const u32 c = n4 << 6;
        const u32 d = n0 << 4;
        *reinterpret_cast<be<u32>*>(dst) = n0;
        *reinterpret_cast<be<u32>*>(dst + 4) = a + 0x30;
        *reinterpret_cast<be<u32>*>(dst + 8) = n2;
        *reinterpret_cast<be<u32>*>(dst + 0xc) = a + b + 0x50;
        *reinterpret_cast<be<u32>*>(dst + 0x10) = n4;
        *reinterpret_cast<be<u32>*>(dst + 0x20) = a + b + c + 0x50;
        *reinterpret_cast<be<u32>*>(dst + 0x24) = a + b + c + 0x50 + d;
        *reinterpret_cast<be<u32>*>(dst + 0x28) = a + b + c + 0x50 + d + d;
        *reinterpret_cast<be<u32>*>(dst + 0x2c) = a + b + c + 0x50 + d + d + d;
        o->geom = dst;
        std::memcpy(dst, geom, bytes & ~0xfu);
        o->_3c = word(p, 0x20);
    } else {
        o->hashes = nullptr;
        o->geom = nullptr;
        o->_3c = 0;
        o->_40 = 0;
    }
    o->_40 = word(p, 0x24);
    std::strcpy(o->name, reinterpret_cast<char*>(rec + 8));
    return reinterpret_cast<ObjHdr*>(o);
}

}  // namespace

// @gow1 0015ee28
// @lib gow1 0031c028 memcpy
// @lib gow1 0031c5ec memmove
// @lib gow1 0032808c memset
// @lib gow1 00323d20 strcpy
ObjHdr* instance_record_load(ObjClass*, void* rec, void* payload) {
    auto* p = static_cast<u8*>(payload);
    auto* r = static_cast<u8*>(rec);
    if (obj_type(word(p, 0)) == 2) return load_instance(r, p);
    return load_root(r, p);
}

}  // namespace gowc::engine
