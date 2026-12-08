// SuperMedo God of War Collection PC - decompiled GOW2: class 1's level records (slot 0x28 of the instance levels'
// table; GOW1 src/gow1/engine/instance_record.cpp instance_record_load 0x15ee28). GOW2 has three kinds:
//   type 1    a level root (0x40 bytes): GOW1's LevelRootDef without the named parent, the header 0x18 bytes shorter
//   type 0x2a a table of 0x40-byte entries copied whole and kept on the level's world level (+0x1dc); no object
//   other     an instance definition (0x70 bytes): the payload's +0x1c..+0x68 copied to +0x20, the named model at
//             +0x6c (type 3: none)
#include <cstring>
#include <utility>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

void geom_endian_swap(u8* p, s32 to_native);   // src/engine/engine/geom_swap.cpp

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap64(u8* p) {
    for (u32 i = 0; i < 4; ++i) std::swap(p[i], p[7 - i]);
}
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}

u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }

// a level root (type 1)
struct LevelRootDef2 {
    be<u32> id;          // 0x00 (type bits) | 1
    be<u32> _04;         // 0x04
    char name[0x18];     // 0x08 the record's name
    HeapBuffer buffer;   // 0x20 16-byte items from the payload
    bep<u32> hashes;     // 0x30 name hashes after those items
    bep<u8> geom;        // 0x34 endian-swapped geometry copy
    be<u32> _38;         // 0x38 payload +8
    be<u32> _3c;         // 0x3c payload +0xc
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(LevelRootDef2, buffer, 0x20);
#pragma clang diagnostic pop
GOWC_SIZE(LevelRootDef2, 0x40);

}  // namespace

// @gow2 002546b8  a type-0x2a table in place: 0x40-byte entries (two 4-word groups and a doubleword at +0x20) up
// to one whose doubleword is 0, then (after that entry) 0x1c-byte entries whose first word is swapped, up to a
// first word of 0
void level_table_swap2(u8* t) {
    u32 i = 1;
    if (*reinterpret_cast<be<u64>*>(t + 0x20) != 0) {
        u32 n = 0;
        u32 last;
        do {
            last = n;
            u8* e = t + last * 0x40;
            swap32s(e, 4);
            swap32s(e + 0x10, 4);
            swap64(e + 0x20);
            n = last + 1;
        } while (*reinterpret_cast<be<u64>*>(t + n * 0x40 + 0x20) != 0);
        i = last + 2;
    }
    u8* e = t + i * 0x40;
    while (*reinterpret_cast<be<u32>*>(e) != 0) {
        swap32(e);
        e += 0x1c;
    }
}

namespace {

ObjHdr* load_table(ObjClass* c, u8* rec, u8* p) {
    const u32 size = word(rec, 4) - 4;
    auto* t = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    std::memcpy(t, p + 4, size);
    level_table_swap2(t);
    u8* world = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x88)));
    *reinterpret_cast<be<u32>*>(world + 0x1dc) = addr_of(t);
    return nullptr;
}

u8* load_instance(u8* p) {
    swap16(p + 0x1c);
    swap16(p + 0x1e);
    swap32s(p + 0x20, 12);
    swap32s(p + 0x50, 3);
    swap32(p + 0x5c);
    swap16(p + 0x60);
    swap16(p + 0x66);
    swap16(p + 0x62);
    swap16(p + 0x64);
    auto* o = static_cast<u8*>(mem::alloc(0x70));
    *reinterpret_cast<be<u32>*>(o + 4) = 0;
    *reinterpret_cast<be<u32>*>(o) = (word(p, 0) & 0x0fff0000) | 1;
    std::memcpy(o + 0x20, p + 0x1c, 0x4c);
    if (obj_type(word(p, 0)) != 3) {
        auto& model = *reinterpret_cast<be<u32>*>(o + 0x6c);
        model = p[4] ? addr_of(find_named(reinterpret_cast<char*>(p + 4))) : 0;
    }
    return o;
}

u8* load_root(u8* p) {
    swap32(p + 4);
    swap32(p + 8);
    swap32(p + 0xc);
    swap32(p + 0x10);
    const u32 count = word(p, 4);
    for (u32 i = 0; i < count; ++i) {
        u8* item = p + 0x14 + i * 16;
        swap16(item + 0xa);
        swap32(item);
        swap16(item + 4);
        swap16(item + 6);
        swap16(item + 8);
        swap32(item + 0xc);
    }
    auto* o = static_cast<LevelRootDef2*>(mem::alloc(sizeof(LevelRootDef2)));
    o->_04 = 0;
    o->id = (word(p, 0) & 0x0fff0000) | 1;
    HeapBuffer& b = o->buffer;
    b.size = 0;
    b.vt = &g_heap_buffer_base_vt;
    b.heap = mem::heap_current();
    b.vt = &g_heap_buffer_vt;
    b.data = nullptr;
    b.size = count;
    if (count) {
        mem::Heap* cur = mem::heap_current();
        if (cur) mem::heap_set_current(b.heap ? b.heap.get() : mem::g_root_heap.get());
        const u32 bytes = (count & 0x0fffffff) << 4;
        auto* data = static_cast<u8*>(mem::alloc(bytes));
        for (u32 i = 0; i < count; ++i) {
            u8* s = data + i * 16;
            *reinterpret_cast<be<u16>*>(s + 8) = 0xffff;
            *reinterpret_cast<be<u16>*>(s + 6) = 0xffff;
            *reinterpret_cast<be<u16>*>(s + 4) = 0xffff;
            *reinterpret_cast<be<u16>*>(s + 0xa) = 0xffff;
            *reinterpret_cast<be<f32>*>(s + 0xc) = -2147483648.0f;   // 0xcf000000
            *reinterpret_cast<be<u32>*>(s) = 0;
        }
        if (cur) mem::heap_set_current(cur);
        b.data = data;
        std::memmove(data, p + 0x14, bytes);
    }
    if (u32(b.size) == 0) {
        o->_38 = 0;
        o->hashes = nullptr;
        o->geom = nullptr;
        o->_3c = 0;
    } else {
        const u32 n = b.size;
        const char* names = reinterpret_cast<char*>(p + 0x14 + (count << 4));
        auto* hashes = static_cast<be<u32>*>(mem::heap_alloc(mem::heap_current(), (n & 0x3fffffff) << 2, 8));
        o->hashes = reinterpret_cast<u32*>(hashes);
        for (u32 i = 0; i < n; ++i) hashes[i] = name_hash(names + i * 0x18, 0);
        u8* geom = p + word(p, 0x10);
        geom_endian_swap(geom, 1);
        const u32 n0 = word(geom, 0);
        const u32 n2 = word(geom, 8);
        const u32 n4 = word(geom, 0x10);
        const u32 size = (n0 * 2 + n2 + n4) * 0x40 + 0x70;
        u8* dst = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
        std::memset(dst, 0, size);
        const u32 e = n2 * 0x40 + n0 * 0x40 + 0x50;
        const u32 f = e + n4 * 0x40;
        auto* d = reinterpret_cast<be<u32>*>(dst);
        d[1] = n0 * 0x40 + 0x30;
        d[0] = n0;
        d[2] = n2;
        d[0xb] = f + n0 * 0x30;
        d[4] = n4;
        d[3] = e;
        d[8] = f;
        d[9] = f + n0 * 0x10;
        d[10] = f + n0 * 0x20;
        o->geom = dst;
        std::memcpy(dst, geom, (word(geom, 0) * 2 + word(geom, 8) + word(geom, 0x10)) * 0x40 + 0x70);
        o->_38 = word(p, 8);
    }
    o->_3c = word(p, 0xc);
    return reinterpret_cast<u8*>(o);
}

}  // namespace

// @gow2 0025484c  slot 0x28 of the instance levels (GOW1 instance_record_load 0x15ee28)
// @lib gow2 0036ade0 memcpy
// @lib gow2 0036b3a4 memmove
// @lib gow2 00376e44 memset
ObjHdr* instance_record_load2(ObjClass* c, void* rec, void* payload) {
    auto* p = static_cast<u8*>(payload);
    auto* r = static_cast<u8*>(rec);
    const u32 type = obj_type(word(p, 0));
    if (type == 0x2a) return load_table(c, r, p);
    u8* o = type == 1 ? load_root(p) : load_instance(p);
    std::strcpy(reinterpret_cast<char*>(o + 8), reinterpret_cast<char*>(r + 8));
    return reinterpret_cast<ObjHdr*>(o);
}

namespace {
struct LinkNode {
    bep<LinkNode> next, prev;
    bep<ObjHdr> item;
};
}  // namespace

// @gow2 00252ce8  slot 0x2c of the instance levels (GOW1: none, obj_class_slot_2c): at its level's end an
// instance definition of type 3 takes the first object of its ring (+4) whose id's low half is 1 as its model
// (+0x6c), and that node leaves the ring
void instance_level_end2(ObjClass*, void*, ObjHdr* o) {
    auto* d = reinterpret_cast<u8*>(o);
    if (obj_type(word(d, 0)) != 3) return;
    auto* head = ptr<LinkNode>(word(d, 4));
    if (!head) return;
    for (LinkNode* n = head->next; n != head; n = n->next) {
        if (u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(n->item.get()) + 2)) != 1) continue;
        *reinterpret_cast<be<u32>*>(d + 0x6c) = addr_of(n->item.get());
        LinkNode* prev = n->prev;
        prev->next = n->next;
        LinkNode* next = n->next;
        n->next = nullptr;
        next->prev = prev;
        n->prev = nullptr;
        link_free(n);
        return;
    }
}

}  // namespace gowc::engine
