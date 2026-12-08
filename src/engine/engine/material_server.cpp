// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: class 8's server (GOW2 class 8 too), the
// materials' pooled server (render/material.h), split from src/gow1/engine/pooled_server.cpp. GOW2's materials
// and layers have their own layouts (material.h), its layers are 0x50 bytes and the record's data goes through
// GOW2's record table (src/gow2/engine/record_types.cpp).
#include "gowc/game.h"
#include "gow1/engine/pooled_server.h"

#include <cstddef>
#include <cstring>

#include "gow1/engine/camera.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/material_pages.h"
#include "gow1/engine/record_types.h"
#include "gow1/engine/view_camera.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow1/render/material.h"
#include "gow1/render/view.h"

extern "C" {
extern char g_006a20b0[];                 // the material being loaded: its name
extern gowc::be<gowc::u32> g_006d084c;    // the record writer's buffer (server_setup.cpp): none, data is little-endian
}

namespace gowc::render {
void material_nop_1e272c();   // material.cpp (0x1e272c)
}

namespace gowc::engine {

#if GOWC_GAME == 2
void* record_material_keep(const void* data, u32 size);   // src/gow2/engine/record_types.cpp (0x2b9904)
void record_material_done();                               // (0x2b96fc)
#endif

// ==== class 8's server (table 0x4d5a08): 0xb0-byte objects (16-byte aligned), a ring and a pointer array

struct C8Server : PooledServer {
    be<u16> _4c;          // 0x4c
    u8 _4e[2];
    ObjLink ring;         // 0x50 (empty: points at itself)
    be<f32> _58;          // 0x58 1.0
    SkipMap items;        // 0x5c 5 levels
};
GOWC_SIZE(C8Server, 0x70);

namespace {
// @gow1 0018be38 @gow2 0028133c  a material record: its name and data are kept (the data is what the record yields)
void* c8_server_load(ObjClass*, ObjHdr* rec, const void* data) {
    std::strcpy(g_006a20b0, reinterpret_cast<const char*>(rec) + 8);
    const u32 size = *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(rec) + 4);
#if GOWC_GAME == 2
    return record_material_keep(data, size);
#else
    g_types.material_loaded = 1;
    std::memmove(g_types.material, data, size);
    return g_types.material;
#endif
}
// @gow1 0018c584 @gow2 00281a44  ... made and activated, and named in the current frame
void c8_server_slot_2c(ObjClass* c, ObjHdr* rec, const ObjDef* data) {
    ObjHdr* o = c->vt->create(c, data);
    c->vt->activate(c, o);
    frame_set(current_frame(), reinterpret_cast<const char*>(rec) + 8, addr_of(o));
#if GOWC_GAME == 2
    record_material_done();
#else
    g_types.material_loaded = 0;
#endif
}
// @gow1 0018c7c0 @gow2 00281c7c  a material from its (little-endian, unless a record writer is active) def
ObjHdr* c8_server_alloc(ObjClass* c, const ObjDef* data) {
    auto* s = static_cast<C8Server*>(c);
    auto* def = reinterpret_cast<render::MaterialDef*>(const_cast<ObjDef*>(data));
    if (u32(g_006d084c) == 0) render::material_def_swap(def);
    const u32 size = (u32(s16(u32(def->layer_count))) * 4 + u32(offsetof(render::Material, layers))) & ~3u;   // (100 / 0x54)
    auto* m = static_cast<render::Material*>(mem::alloc(size));
    render::material_construct(m, def, g_006a20b0, &s->_4c, s->pool.get());
    return reinterpret_cast<ObjHdr*>(m);
}
// @gow1 0038ba54 @gow2 0042426c  activates the linked object; a material with an animated texture joins the server's ring
bool c8_server_can_activate(ObjClass* c, ObjHdr* o) {
    auto* s = static_cast<C8Server*>(c);
    auto* m = reinterpret_cast<render::Material*>(o);
    if (ObjHdr* l = m->linked; l && (m->_43 & 1)) {
        ObjClass* lc = g_006cffd0[*reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(l) + 2)];
        lc->vt->activate(lc, l);
    }
    const s16 n = m->layer_count;
    for (s32 i = 0; i < n; ++i) {
        const u32 tex = m->layers[i]->texture;
        if (tex && u32(*ptr<be<u32>>(tex + 0x18)) != 0) {
            // a 12-byte {next, prev, material} node at the ring's tail
            auto* node = static_cast<bep<void>*>(mem::pool_alloc(mem::g_heaps.pool_12));
            node[1] = nullptr;
            node[2] = m;
            ObjLink* tail = s->ring.prev;
            node[0] = &s->ring;
            s->ring.prev = reinterpret_cast<ObjLink*>(node);
            node[1] = tail;
            tail->next = reinterpret_cast<ObjLink*>(node);
            return true;
        }
    }
    return true;
}
// @gow1 0018c63c @gow2 00281af8  class 8's update_all: when the live view's camera scale changed, every animated
// material's textures get the mip shift for it (-16 * floor(log2(scale' / scale)), at most 0) and a tick
void c8_server_update_all(ObjClass* c) {
    auto* s = static_cast<C8Server*>(c);
    render::View* v = first_live_view();
    if (!v) return;
    render::ViewLink* first = v->cameras.next.get();
    if (first == reinterpret_cast<render::ViewLink*>(&v->cameras)) return;
    Camera* cam = first->camera.get();
    if (!cam) return;
    const f32 scale = camera_focal_scale(cam);
    if (f32(s->_58) == scale) return;
    for (ObjLink* n = s->ring.next.get(); n != &s->ring; n = n->next.get()) {
        auto* m = reinterpret_cast<bep<render::Material>*>(n)[2].get();
        const s32 count = m->layer_count;
        bool animated = false;
        for (s32 i = 0; i < count && !animated; ++i) {
            const u32 tex = m->layers[i]->texture;
            animated = tex && u32(*ptr<be<u32>>(tex + 0x18)) != 0;
        }
        if (!animated) continue;
        const f32 k = 1.0f / scale;
        for (s32 i = 0; i < count; ++i) {
            const u32 tex = m->layers[i]->texture;   // (not checked here)
            auto* ticks = ptr<be<u32>>(tex + 0x60);
            *ticks = u32(*ticks) + 1;
            const f32 r = k * f32(*ptr<be<f32>>(tex + 0x5c));
            u32 bits;
            std::memcpy(&bits, &r, 4);
            s32 e = s32((bits >> 23) & 0xff) - 0x7f;
            if (e < 0) e = 0;
            *ptr<be<s32>>(tex + 0x58) = -e * 16;
        }
    }
    s->_58 = scale;
}
}  // namespace

// @gow1 0038b9ac @gow2 004238d8 @gow2 004238f0 @gow2 00423cf8  slot 0x1c: nothing a frame
void c8_server_update(ObjClass*, ObjHdr*) {}
// @gow1 0038ba0c @gow2 00423d58  slot 0x54: a material freed (render's empty hook first)
void c8_server_free(ObjClass*, ObjHdr* o) {
    if (!o) return;
    render::material_nop_1e272c();
    mem::free_checked(o);
}
// @gow1 0038bb84 @gow2 00423ef0  slot 0x5c: a material's layers back to the server's pool
bool c8_server_can_free(ObjClass* c, ObjHdr* o) {
    auto* s = static_cast<C8Server*>(c);
    auto* m = reinterpret_cast<render::Material*>(o);
    for (s32 i = 0; i < s16(m->layer_count); ++i) mem::pool_free(s->pool.get(), m->layers[i].get());
    return true;
}
// @gow1 0038bda0 @gow2 00423f78  slot 0x60: the linked object is killed (and destroyed) with the material; a material with
// an animated texture leaves the server's ring
bool c8_server_can_deactivate(ObjClass* c, ObjHdr* o) {
    auto* s = static_cast<C8Server*>(c);
    auto* m = reinterpret_cast<render::Material*>(o);
    if (ObjHdr* l = m->linked) {
        if (u16(o->state) & kObjStateDestroy) l->state = u16(u16(l->state) | kObjStateKill | kObjStateDestroy);
        else if (u16(o->state) & kObjStateActive) l->state = u16(u16(l->state) | kObjStateKill);
    }
    const s16 n = m->layer_count;
    for (s32 i = 0; i < n; ++i) {
        const u32 tex = m->layers[i]->texture;
        if (!tex || u32(*ptr<be<u32>>(tex + 0x18)) == 0) continue;
        auto* head = reinterpret_cast<LevelLinkRing*>(&s->ring);
        LevelLinkRing* node = head->next.get();
        while (node != head && addr_of(node->object.get()) != addr_of(m)) node = node->next.get();
        if (node == head) return true;   // (the PS3 unlinks a null node here)
        LevelLinkRing* prev = node->prev.get();
        prev->next = node->next.get();
        LevelLinkRing* next = node->next.get();
        node->next = nullptr;
        next->prev = prev;
        node->prev = nullptr;
        mem::pool_free(mem::g_heaps.pool_12.get(), node);
        return true;
    }
    return true;
}
// @gow1 0018c944 @gow2 00281e00 @gow1 0018c864 @gow2 00281d20  a class 8 item's rings (count at +0, after count * +4 words from +0x18) emptied back to
// pool_12, then its +0xc buffer freed
void c8_item_release(u8* item) {
    const u32 count = *reinterpret_cast<const be<u32>*>(item);
    const u32 words = *reinterpret_cast<const be<u32>*>(item + 4);
    auto* ring = reinterpret_cast<ObjLink*>(item + 0x18 + count * 4 * words);
    for (u32 i = 0; i < *reinterpret_cast<const be<u32>*>(item); ++i, ++ring) {
        for (ObjLink* n = ring->next.get(); n != ring;) {
            ObjLink* next = n->next.get();
            mem::pool_free(mem::g_heaps.pool_12.get(), n);
            n = next;
        }
        ring->prev = ring;
        ring->next = ring;
    }
    if (u32 buf = *reinterpret_cast<const be<u32>*>(item + 0xc)) mem::free_checked(ptr<void>(buf));
}
// @gow1 0038c318 @gow2 0042466c  class 8's server destructor: the material pool, the map's items (released and freed), the
// map, the animated ring's nodes, then the pooled server's (tables 0x4d5a08, 0x4d4380, 0x4d1770)
void c8_server_dtor(ObjClass* c) {
    auto* s = static_cast<C8Server*>(c);
    mem::pool_destroy(s->pool.get());
    if (SkipNode* head = s->items.head.get()) {
        for (SkipNode* n = head->next[0].get(); n; n = n->next[0].get()) {
            if (void* v = n->value.get()) {
                c8_item_release(static_cast<u8*>(v));
                mem::free(v);
            }
        }
    }
    skipmap_free(&s->items);
    if (s->items.head) skipmap_free(&s->items);
    for (ObjLink* n = s->ring.next.get(); n != &s->ring;) {
        ObjLink* next = n->next.get();
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        n = next;
    }
    s->ring.next = &s->ring;
    s->ring.prev = &s->ring;
    pooled_server_release_nodes(s);
}
// @gow1 0038c198 @gow2 004244ec
void c8_server_destroy_self(ObjClass* c) {
    c8_server_dtor(c);
    mem::free_checked(c);
}

const ObjClassVt g_c8_server_vt = {   // @gow1 004d5a08 @gow2 00516710
    c8_server_dtor, c8_server_destroy_self, pooled_register, c8_server_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, c8_server_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(c8_server_load), reinterpret_cast<void (*)(ObjClass*)>(c8_server_slot_2c),
    obj_class_pause_all, obj_class_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, c8_server_alloc, obj_class_slot_50, c8_server_free, pooled_construct,
    reinterpret_cast<bool (*)(ObjClass*)>(c8_server_can_free), c8_server_can_deactivate, c8_server_can_activate, obj_class_find_existing,
};

// @gow1 0038bc0c @gow2 004240d0  (class 8's default level alloc)
ObjHdr* c8_server_make(ObjClass*, const ObjDef* def) {
    auto* s = static_cast<C8Server*>(mem::alloc(sizeof(C8Server)));
    s->items.head = nullptr;   // (so skipmap_init makes it: the PS3 clears +0x68 and +0x6c)
    s->items.update = nullptr;
    pooled_server_init(s, def, &g_c8_server_vt, sizeof(render::MaterialLayer), 0x10);
    s->_4c = 0;
    s->ring.next = &s->ring;
    s->ring.prev = &s->ring;
    skipmap_init(&s->items, 5);
    s->_58 = 1.0f;
    return &s->hdr;
}

}  // namespace gowc::engine
