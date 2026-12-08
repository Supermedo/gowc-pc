// SuperMedo God of War Collection PC - decompiled GOW1 and GOW2: class 20's level objects (GOW2 class 18), the
// waypoint ("CLI_<name>") server, moved from src/gow1/engine/level_sets.cpp (the same code in both games).
#include <cstdio>
#include <cstring>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/mem/heap.h"
#include "gow1/render/material.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

void pooled_register(ObjClass*);                                 // render/texture_server.cpp
bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef*);
bool obj_class_can_deactivate(ObjClass*, ObjHdr*);              // obj_class.cpp
bool obj_class_can_activate(ObjClass*, ObjHdr*);
bool obj_class_can_free(ObjClass*);
ObjHdr* obj_class_find_existing(ObjClass*, const ObjDef*);
void obj_class_update_all(ObjClass*);
void obj_class_slot_2c(ObjClass*);
void* obj_class_slot_50(ObjClass*, ObjHdr*);

namespace {
// class 20's records: the record's copy is the definition (its id, the record's name, then the payload's
// blob of payload+0x58 bytes, offsets from the blob's start in its header)
struct C20Def {
    be<u32> id;     // 0x00
    char name[32];  // 0x04
    // 0x24 the blob
};
GOWC_OFFSET(C20Def, name, 4);
// a class 20 object (0x48 bytes): registered in the current frame as "CLI_<name>"
struct C20Obj : ObjHdr {
    u8 _14[4];
    bep<void> _18;             // 0x18 0
    bep<C20Def> def;           // 0x1c
    bep<u8> blob;              // 0x20 def+0x24
    bep<u8> parts[7];          // 0x24 the blob plus its words +0xc, +0x10, +0x14, +0x1c, +0x20, +0x24, +0x28
    bep<u8> part_18;           // 0x40 the blob plus its word +0x18
    be<u32> name_hash;         // 0x44 of "CLI_<name>"
};
GOWC_OFFSET(C20Obj, parts, 0x24);
GOWC_OFFSET(C20Obj, name_hash, 0x44);
GOWC_SIZE(C20Obj, 0x48);

// @gow1 001d1a04 @gow2 002bde80  slot 0x28: the record's copy (heap block of payload+0x58 + 0x24 bytes, 16-byte aligned)
ObjHdr* c20_server_load(ObjClass*, ObjHdr* record, void* payload) {
    auto* pl = static_cast<u8*>(payload);
    render::reloc_blob_swap_after_hdr(payload);
    const u32 n = *reinterpret_cast<be<u32>*>(pl + 0x58);
    auto* d = static_cast<C20Def*>(mem::heap_alloc(mem::heap_current(), n + 0x24, 0x10));
    std::memcpy(reinterpret_cast<u8*>(d) + 0x24, pl + 4, *reinterpret_cast<be<u32>*>(pl + 0x58));
    std::memcpy(d->name, reinterpret_cast<u8*>(record) + 8, 32);
    d->id = u32(*reinterpret_cast<be<u32>*>(pl));
    return reinterpret_cast<ObjHdr*>(d);
}

// @gow1 001d1170 @gow2 002bd6d4 @gow2 002bd804 @gow1 001d1040
void c20_obj_construct(C20Obj* o, C20Def* def) {
    obj_header_init(o, reinterpret_cast<const ObjDef*>(def));
    o->_18 = nullptr;
    o->def = def;
    u8* blob = reinterpret_cast<u8*>(def) + 0x24;
    o->blob = blob;
    auto word = [blob](u32 off) { return u32(*reinterpret_cast<be<u32>*>(blob + off)); };
    static constexpr u32 kParts[7] = {0xc, 0x10, 0x14, 0x1c, 0x20, 0x24, 0x28};
    for (u32 i = 0; i < 7; ++i) o->parts[i] = blob + word(kParts[i]);
    o->part_18 = blob + word(0x18);
    char name[64];
    std::snprintf(name, sizeof name, "CLI_%s", def->name);
    o->name_hash = frame_register(current_frame(), name, addr_of(o));
}

// @gow1 001d0f90 @gow1 001d0fe8 @gow2 002bd624 @gow2 002bd67c
void c20_obj_destruct(C20Obj* o) {
    frame_remove_hash(current_frame(), o->name_hash);
    obj_detach(reinterpret_cast<Obj*>(o));
}

// @gow1 00397dc0 @gow2 0042c744  slot 0x4c
ObjHdr* c20_server_alloc(ObjClass*, const ObjDef* def) {
    auto* o = static_cast<C20Obj*>(mem::alloc(sizeof(C20Obj)));
    c20_obj_construct(o, reinterpret_cast<C20Def*>(const_cast<ObjDef*>(def)));
    return o;
}

// @gow1 00397d78 @gow2 0042c6fc  slot 0x54
void c20_server_free(ObjClass*, ObjHdr* o) {
    if (!o) return;
    c20_obj_destruct(static_cast<C20Obj*>(o));
    mem::free_checked(o);
}

// @gow1 00397eec @gow2 0042c850  (no pool of its own: only the node ring)
void c20_server_dtor(ObjClass* c) { pooled_server_release_nodes(static_cast<PooledServer*>(c)); }
// @gow1 00397e14 @gow2 0042c798
void c20_server_destroy(ObjClass* c) {
    pooled_server_release_nodes(static_cast<PooledServer*>(c));
    mem::free_checked(c);
}
}  // namespace
const ObjClassVt g_c20_server_vt = {   // @gow1 004d7100 @gow2 00517708
    c20_server_dtor, c20_server_destroy, pooled_register, obj_class_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(c20_server_load), obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, c20_server_alloc, obj_class_slot_50, c20_server_free, pooled_construct,
    obj_class_can_free, obj_class_can_deactivate, obj_class_can_activate, obj_class_find_existing,
};

// @gow1 001d1d9c @gow2 002be218  (class 20's level alloc; GOW2 class 18's; GOW2 inlines the init the same way): a pooled manager without a pool (0x48 bytes)
ObjHdr* c20_server_make(ObjClass*, const ObjDef* def) {
    auto* s = static_cast<PooledServer*>(mem::alloc(0x48));   // (PooledServer::pool is not there)
    pooled_server_init(s, def, &g_c20_server_vt, 0);
    return &s->hdr;
}

}  // namespace gowc::engine
