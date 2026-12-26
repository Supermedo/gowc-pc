// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: class 30's 0xa4-byte record object
// (see c30_objects.h).
#include "engine/engine/c30_objects.h"

#include <algorithm>
#include <cstring>

#include "gow1/engine/c30_factory.h"
#include "gow1/engine/camera.h"
#include "gow1/mem/heap.h"
#include "sdk/cxxrt.h"
#include "gow1/render/record_table.h"

extern "C" gowc::u8 g_006d16c8[];   // class 30's node pool, then its factories by type (GOW2 0x82324c)

namespace gowc::engine {

// @gow1 001edc34 @gow2 002cecd8 @gow1 001ed888 @gow2 002cead8
// @lib gow1 0031c028 memcpy
// @lib gow1 00323d20 strcpy
void c30_obj_a4_construct(C30ObjA4* o, u8* p) {
    objdef_init_from(&o->def, reinterpret_cast<const ObjDefSrc*>(p), 0);
    o->src_04 = *reinterpret_cast<be<u32>*>(p + 4);
    std::memcpy(o->body, p + 0x84, 0x58);
    o->_9c = f32(*reinterpret_cast<be<f32>*>(p + 0xdc));
    o->_a0 = f32(*reinterpret_cast<be<f32>*>(p + 0xe0));
    // (issue #149, as #118 in c13_obj_construct) the PS3 strcpy: a 24-character name fills name[0x18] and the copy
    // goes on into the next field (name2, then body), which the PS3 and the Windows build do without harm. Copied
    // through the object's bytes so the native Linux build's fortified strcpy does not stop the game on it (its
    // "buffer overflow detected" abort here while a GOW2 level loaded).
    auto ps3_strcpy = [o](u32 at, const u8* src) {
        const size_t n = std::min(std::strlen(reinterpret_cast<const char*>(src)) + 1, size_t(sizeof(C30ObjA4) - at));
        std::memcpy(reinterpret_cast<u8*>(o) + at, src, n);
    };
    ps3_strcpy(0x14, p + 0x54);   // name
    ps3_strcpy(0x2c, p + 0x6c);   // name2
}

// @gow1 001e8e60 @gow2 002e7a28 @gow2 002e7b28 @gow1 001e8d60
// @lib gow1 00323d20 strcpy
void c30_obj_34_construct(C30Obj34* o, u8* p) {
    objdef_init_from(&o->def, reinterpret_cast<const ObjDefSrc*>(p), 0);
    o->src_04 = *reinterpret_cast<be<u32>*>(p + 4);
    o->flags = *reinterpret_cast<be<u32>*>(p + 0x54);
    {   // (issue #149, as in c30_obj_a4_construct) the PS3 strcpy through the object's bytes: a 24-character name's
        // 0 lands on flags' first byte as on the PS3, without the Linux build's fortified strcpy stopping the game
        const char* src = reinterpret_cast<const char*>(p + 0x70);
        std::memcpy(reinterpret_cast<u8*>(o) + 0x14, src, std::min(std::strlen(src) + 1, size_t(sizeof(C30Obj34) - 0x14)));
    }
    const u32 kind = u32(o->flags) & 3;
    if (kind == 0) {
        o->extra = camera_curve_find(reinterpret_cast<char*>(p + 0x58));
        return;
    }
    if (kind != 1) return;
    o->extra = static_cast<void*>(render::record_table_find(reinterpret_cast<char*>(p + 0x58)));
}

// ---- the class-30 C++ objects' base (from src/gow1/engine/c30_factory.cpp)

// @gow1 00381ec8 @gow2 00418af8 @gow1 00381ecc @gow1 00381ed0 @gow2 00412c34 @gow2 00412c38 @gow2 00412c3c @gow1 001edf54 @gow2 002cb168 @gow2 002cdbb0 @gow2 002cdbb4 @gow2 002cf134  (empty slots)
void c30_obj_nop(u8*) {}

// @gow1 00381f24 @gow2 00412c40
void c30_obj_base_dtor(u8* o) { obj_detach(reinterpret_cast<Obj*>(o + 8)); }

// @gow1 00381ed4 @gow2 00413064
void c30_obj_base_destroy(u8* o) {
    c30_obj_base_dtor(o);
    mem::free(o);
}

const C30ObjVt g_c30_obj_base_vt = {   // @gow1 004d4a20 @gow2 00515648
    c30_obj_base_dtor, c30_obj_base_destroy, c30_obj_nop, c30_obj_nop, c30_obj_nop,
};

// ---- the type lists

static const C30ListVt g_c30_list_base_vt = {gowc::sdk::pure_virtual_called};   // @gow1 004d4a10 @gow2 005156c8

// @gow1 0039e824 @gow2 0042d978 @gow2 0042e0a4 @gow1 003ac4bc  the plain type list's frame: its killed objects deactivated (paused ones skipped)
static void c30_list_update(C30TypeList* l, ObjClass* c) {
    for (ObjLink* link = l->head.get(); link;) {
        auto* hdr = reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(link) - 8);
        link = link->next.get();
        const u16 state = hdr->state;
        if (state & kObjStatePaused) continue;
        if (!(state & (kObjStateKill | kObjStateDestroy))) continue;
        c->vt->deactivate(c, hdr);
    }
}
static const C30ListVt g_c30_list_vt_7650 = {reinterpret_cast<void (*)()>(c30_list_update)};   // @gow1 004d7650 @gow2 00517d60
static const C30ListVt g_c30_list_vt_7ca8 = {reinterpret_cast<void (*)()>(c30_list_update)};   // @gow1 004d7ca8 (GOW2 0x5178b0)

// a 12-byte type list from the class-30 pool (g_006d16c8[0])
C30TypeList* c30_list_alloc(const C30ListVt* vt) {
    mem::Pool* pool = (*reinterpret_cast<bep<mem::Pool>*>(g_006d16c8)).get();
    auto* l = static_cast<C30TypeList*>(mem::pool_alloc(pool));
    l->head = nullptr;
    l->tail = nullptr;
    l->vt = const_cast<C30ListVt*>(&g_c30_list_base_vt);
    l->vt = const_cast<C30ListVt*>(vt);
    return l;
}

// The factories' slot 8: their type's list.
// @gow1 001d6e1c @gow2 002cffd8 @gow1 0039e4d4 @gow2 0042dd0c @gow2 0042dd10 @gow1 0039e4d8
void* c30_list_alloc_7650() { return c30_list_alloc(&g_c30_list_vt_7650); }
// @gow1 001ed1c0 @gow2 002ce218 @gow1 0039e5b4 @gow2 0042de00
void* c30_list_alloc_7ca8() { return c30_list_alloc(&g_c30_list_vt_7ca8); }

// @gow1 003a6f40 @gow2 004365a0
void c30_obj90_dtor(u8* p) { c30_obj_base_dtor(p); }

// @gow1 003a6ee8 @gow2 00436548
void c30_obj90_destroy(u8* p) {
    c30_obj_base_dtor(p);
    mem::free(p);
}

}  // namespace gowc::engine
