// SuperMedo God of War Collection PC - decompiled GOW1: the materials' layer pages (class 8). Every
// material takes layer_count consecutive slots of a 0x400-slot page table (its first slot is the low 15
// bits of Material::flags). When a material is made or cloned (0x18b494, 0x18cea8: not decompiled yet)
// the layout is marked dirty, and the next class-8 update lays every page out again: five bands by the
// first layer's flag bits 32-36, packed from the top and the bottom, then each band split into kinds
// (Material::_3e) and the materials that share textures moved next to each other.
#include "gow1/engine/material_pages.h"

#include "gow1/engine/level_set.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/camera.h"
#include "gow1/render/material.h"
#include "gow1/render/view.h"

extern "C" gowc::u8 g_006a0fe4[8];   // the viewport list head {next, prev} (game_init.cpp)

namespace gowc::ps3std {
void qsort_wrap(void* base, u32 n, u32 width, int (*cmp)(const void*, const void*));   // 0x31e874
}

namespace gowc::engine {

// the page layout (g_material_pages, sub_pages .. material_pages_layout 0x18aef4..0x18b9a0) moved to the shared
// src/engine/engine/material_pages.cpp

namespace {
ObjClass* pages_base_level(ObjClass* set) { return base_level(set); }
}  // namespace

// moved to src/engine/engine/material_pages.cpp (GOW2 shares it): c8_set_update_all (0x38c0cc)

// moved to src/engine/engine/class_updates.cpp: c8_level_update_all (0x18c490)

// a link of the viewport list 0x6a0fe4 (12 bytes)
struct ViewportLink {
    bep<ViewportLink> next;     // 0x00
    bep<ViewportLink> prev;     // 0x04
    bep<render::View> view;     // 0x08
};

// first_live_view (0x18a670) moved to src/engine/engine/material_pages.cpp (GOW2 shares it)

// ---- class 8 material table caches (render/material.cpp material_instance_fill): per object definition, n
// private copies of a model's material table

namespace {
// the cache's head; n * count material pointers follow at +0x18, then the caller's extra bytes
struct MatTableCache {
    be<s32> copies;        // 0x00 n
    be<s32> count;         // 0x04 materials per copy
    bep<ObjClass> server;  // 0x08 the level's class 8 server the clones are activated on
    bep<be<s32>> ids;      // 0x0c the free copy indices (a stack: next counts down)
    be<s32> next;          // 0x10
    be<s32> end;           // 0x14 n
};
GOWC_SIZE(MatTableCache, 0x18);

// the level's class 8 server of the table's first material
ObjClass* table_server(HeapArray* table) {
    ObjClass* c = g_006cffd0[8].get();
    auto* first = reinterpret_cast<bep<ObjHdr>*>(table->data.get())->get();
    return static_cast<ObjClass*>(c->vt->slot_50(c, first));
}
}  // namespace

// @gow1 0018cea8 @gow1 0018b494  n copies of every material of the table, cloned (render::material_clone) and activated on the
// server; every copy index starts free. The material pages are marked dirty.
void mat_table_cache_init(u8* buf, HeapArray* table, u32 n, render::CloneMap* map, ObjClass* server) {
    auto* c = reinterpret_cast<MatTableCache*>(buf);
    c->ids = static_cast<be<s32>*>(mem::alloc(n * 4));
    c->end = s32(n);
    c->next = s32(n);
    const u32 count = table->count;
    c->copies = s32(n);
    c->server = server;
    c->count = s32(count);
    auto* slots = reinterpret_cast<bep<render::Material>*>(buf + 0x18);
    for (u32 i = 0; i < n; ++i) {
        const s32 at = s32(c->next) - 1;
        c->next = at;
        c->ids.get()[at] = s32(i);
        for (u32 j = 0; j < count; ++j) {
            auto* m = reinterpret_cast<bep<render::Material>*>(table->data.get())[j].get();
            const u32 layers = u32(s32(s16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(m) + 0x40))));
            auto* d = static_cast<render::Material*>(mem::alloc((layers * 4 + 0x64) & ~3u));
            render::material_clone(d, m, reinterpret_cast<u8*>(server), map);
            server->vt->activate(server, reinterpret_cast<ObjHdr*>(d));
            slots[i * count + j] = d;
        }
    }
    g_material_pages.dirty = 1u;
}

// @gow1 0018d3dc  a new cache of n copies of the table (kind: the clone flags) on the current heap, entered in
// the map under the definition; `extra` bytes are left after its material pointers
void* mat_table_cache_new(SkipMap* map, const ObjDef* def, HeapArray* table, u32 n, u32 kind, u32 extra) {
    ObjClass* server = table_server(table);
    // the clone map: only its flags (kind) and two zero words are set up, on the stack. The PS3 frame gives it
    // 0x414 bytes (sp+0x74..0x488): room for 0x41 texture pairs after the 0x20c header (texture_clone appends
    // them), so it is not a bare CloneMap (one pair; the copies wrote over the return address).
    alignas(8) u8 clone_room[0x414];
    auto& clone = *reinterpret_cast<render::CloneMap*>(clone_room);
    clone.flags = kind;
    clone._04 = 0u;
    clone.texture_count = 0u;
    const u32 size = extra + u32(table->count) * 0x70 + 0x18;
    u8* buf = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 8));
    mat_table_cache_init(buf, table, n, &clone, server);
    const be<u32> key = addr_of(def);
    skipmap_insert(map, &key, buf);
    return buf;
}

}  // namespace gowc::engine
