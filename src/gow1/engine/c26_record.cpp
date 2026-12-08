// SuperMedo God of War Collection PC - decompiled GOW1: class 26's level records (slot 28 of 0x4d6190).
// Four 0x18-byte names at payload +0x50 become named objects (or 0 if empty/"None"); the record's own
// name is stored as "RSE_...".
#include <cstring>
#include <utility>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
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

}  // namespace

struct C24Named {
    be<u32> id;     // 0x00 (type << 16) | 0x18
    be<u32> _04;    // 0x04
    be<u32> hash;   // 0x08
    be<u32> _0c;    // 0x0c
};
GOWC_SIZE(C24Named, 0x10);

struct C26RecordObj {
    ObjDef def;            // 0x00
    be<u32> named[4];      // 0x10
    be<f32> a[4];          // 0x20 payload +0xb0
    be<f32> b[4];          // 0x30 payload +0xc0
    be<u32> _40;           // 0x40 payload +0xd0
    u8 _44, _45;           // 0x44
    be<u16> _46;           // 0x46 payload +0xd6
    be<u32> _48;           // 0x48 payload +0xd8
    be<u32> _4c;           // 0x4c payload +0xdc
    char recname[0x18];    // 0x50
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(C26RecordObj, named, 0x10);
GOWC_OFFSET(C26RecordObj, recname, 0x50);
#pragma clang diagnostic pop
GOWC_SIZE(C26RecordObj, 0x68);

// @gow1 001b27d4
void c24_named_init_id(C24Named* o, u32 type) {
    o->_04 = 0;
    o->id = (type << 16) | 0x18;
}

// @gow1 001b354c @gow1 001b36bc  (GOW2 0x2a73c4 / 0x2a79f0: src/gow2/engine/c26_record2.cpp)
void c24_named_construct(C24Named* o, const char* name) {
    c24_named_init_id(o, 2);
    o->_0c = 0;
    o->hash = name_hash(name, 0);
}

// @gow1 001b2a20  the named object of a name hash: found, or made (an empty named record, type 2) and put in
// the current frame
void* c24_hashed_find_or_make(u32 hash) {
    if (void* existing = find_hashed(hash)) return existing;
    auto* o = static_cast<C24Named*>(mem::alloc(sizeof(C24Named)));
    c24_named_init_id(o, 2);
    o->_0c = 0;
    o->hash = hash;
    frame_register_hash(current_frame(), hash, addr_of(o));
    return o;
}

// @gow1 001b35a4
// @lib gow1 00324134 strncpy
void* c24_named_find_or_make(const char* name) {
    if (void* existing = find_named(name)) return existing;
    char buf[0x20] = {};
    std::strncpy(buf, name, 0x18);
    auto* o = static_cast<C24Named*>(mem::alloc(sizeof(C24Named)));
    c24_named_construct(o, buf);
    frame_register(current_frame(), name, addr_of(o));
    return o;
}

// @gow1 001af760 @gow1 001afd3c
// @lib gow1 00323d20 strcpy
void c26_obj_construct(C26RecordObj* o, u8* p, u8* rec) {
    objdef_init_from(&o->def, reinterpret_cast<const ObjDefSrc*>(p), 0);
    if (!rec) {
        o->recname[0] = 0;
    } else {
        std::strcpy(o->recname, reinterpret_cast<char*>(rec + 8));
        o->recname[0] = 'R';
        o->recname[1] = 'S';
        o->recname[2] = 'E';
        o->recname[3] = '_';
    }
    for (u32 i = 0; i < 4; ++i) {
        const char* n = reinterpret_cast<char*>(p + 0x50 + i * 0x18);
        if (n[0] == 0 || sdk::stricmp(n, "None") == 0) o->named[i] = 0;
        else o->named[i] = addr_of(c24_named_find_or_make(n));
    }
    for (u32 i = 0; i < 4; ++i) o->a[i] = f32(*reinterpret_cast<be<f32>*>(p + 0xb0 + i * 4));
    for (u32 i = 0; i < 4; ++i) o->b[i] = f32(*reinterpret_cast<be<f32>*>(p + 0xc0 + i * 4));
    o->_40 = *reinterpret_cast<be<u32>*>(p + 0xd0);
    o->_44 = p[0xd4];
    o->_45 = p[0xd5];
    o->_46 = *reinterpret_cast<be<u16>*>(p + 0xd6);
    o->_48 = *reinterpret_cast<be<u32>*>(p + 0xd8);
    o->_4c = *reinterpret_cast<be<u32>*>(p + 0xdc);
}

// @gow1 001af908
ObjHdr* c26_record_load(ObjClass*, void* rec, void* payload) {
    auto* p = static_cast<u8*>(payload);
    swap32(p + 4);
    swap16(p + 8);
    swap16(p + 0xa);
    swap32(p + 0xc);
    swap32s(p + 0x10, 16);
    swap32s(p + 0xb0, 4);
    swap32s(p + 0xc0, 4);
    swap32(p + 0xd0);
    swap16(p + 0xd6);
    swap32(p + 0xd8);
    swap32(p + 0xdc);
    auto* o = static_cast<C26RecordObj*>(mem::heap_alloc(mem::heap_current(), sizeof(C26RecordObj), 0x10));
    c26_obj_construct(o, p, static_cast<u8*>(rec));
    return reinterpret_cast<ObjHdr*>(o);
}

}  // namespace gowc::engine
