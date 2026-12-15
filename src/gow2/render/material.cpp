// SuperMedo God of War Collection PC - decompiled GOW2: a material and its layers made from a material record
// (GOW1 render/material.cpp material_construct 0x1e3780 / material_layer_construct 0x1e3138 / layer_params_make
// 0x1e2068). GOW2's layers are 0x50 bytes (no GS state words), its materials keep no type-4 refs, its layer
// parameters know only the 0x02 / 0x04 / 0x80 flags, and the materials patched by name are other levels' ones.
#include <cstring>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow1/render/material.h"
#include "gow1/render/video.h"
#include "gow1/engine/material_pages.h"
#include "gow1/engine/instance.h"
#include "gowc/arena.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_008226f0[0x300];   // the record table (src/gow2/engine/record_types.cpp): +0x1d8 the level name
}

extern "C" gowc::u8 g_007f0794[0x14];   // the marks stack (GOW1 0x69e1b4)

namespace gowc::engine {
void c13_part_init_class8_2(u8* o);   // 0x27c6d4 (src/gow2/engine/model_record2.cpp)
}

namespace gowc::render {

namespace {
const char* level_name2() { return reinterpret_cast<const char*>(g_008226f0 + 0x1d8); }

// the layers drawn without bit 40 of flags and with it in flags2
void layers_bit40_to_flags2(Material* m) {
    for (s32 i = 0; i < s32(m->layer_count); ++i) {
        MaterialLayer* l = m->layers[i];
        l->flags2 = u64(l->flags2) | 0x10000000000ull;
        l->flags = u64(l->flags) & ~0x10000000000ull;
    }
}
}  // namespace

// @gow2 002dae10  GOW1 0x1e2068 without the 0x2000 / 0x4000 cases
void layer_params_make(const Material* m, LayerParams* p, const MaterialLayer* l, u64 flags, u64,
                       const f32 tint[4]) {
    p->color[1] = f32(m->color[1]) * f32(l->color[1]) * tint[1];
    p->color[2] = f32(m->color[2]) * f32(l->color[2]) * tint[2];
    p->color[3] = f32(m->color[3]) * f32(l->color[3]) * tint[3];
    p->color[0] = f32(m->color[0]) * f32(l->color[0]) * tint[0];
    p->_10[0] = m->_20[0];
    p->_10[3] = m->_20[3];
    p->_10[1] = m->_20[1];
    p->_10[2] = m->_20[2];
    p->_20 = m->_38;
    p->alpha = tint[3] * f32(m->alpha) * f32(l->alpha);
    const u32 f = u32(flags);
    if (f & kLayer04) p->flags = u32(p->flags) | 0x80;
    if (f & kLayer02) {
        p->flags = u32(p->flags) | 0x82;
        return;
    }
    if (f & kLayerNamedTexture) p->flags = u32(p->flags) | 1;
}

// @gow2 002dbba0 @gow2 002db13c
void material_layer_construct(MaterialLayer* l, const Material* m, const MaterialLayerDef* d) {
    l->flags = d->flags;
    l->flags2 = d->flags2;
    l->_38 = 0;
    l->_28 = 0;
    l->_34 = 0;
    l->_30 = 1.0f;
    l->_2c = 1.0f;
    l->_54 = d->_3c;
    auto* params = static_cast<LayerParams*>(mem::heap_alloc(mem::heap_current(), sizeof(LayerParams), 0x10));
    l->params = params;
    params->flags = 0;
    if (u64(l->flags) & kLayerNamedTexture)
        l->texture = engine::frame_get(engine::current_frame(), d->texture);
    else
        l->texture = 0;
    for (int i = 0; i < 4; ++i) l->color[i] = d->color[i];
    l->alpha = d->alpha;
    const f32 tint[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    layer_params_make(m, l->params, l, l->flags, l->flags2, tint);
    // a zero 5-bit field (bits 32..36) becomes 4; flags2's is cleared
    constexpr u64 kField = 0x1full << 32;
    if ((u64(l->flags) & kField) == 0) {
        l->flags = (u64(l->flags) & ~kField) | (4ull << 32);
        l->flags2 = u64(l->flags2) & ~kField;
    }
    l->params_flags = l->params->flags;
}

// @gow2 002dc344 @gow2 002dbd58
void material_construct(Material* m, MaterialDef* d, const char* name, be<u16>* layer_base,
                        mem::Pool* layer_pool) {
    m->state = 0x20;
    m->id = (u32(d->id) & 0x0fffffff) | 0x40000000;
    m->_08 = 0;
    m->_0c = 0;
    for (int i = 0; i < 4; ++i) m->color[i] = d->color[i];
    for (int i = 0; i < 4; ++i) m->_20[i] = d->_18[i];
    m->alpha2 = d->alpha;
    m->alpha = d->alpha;
    m->_38 = d->_2c;
    m->_48 = 0;
    m->layer_count = s8(u32(d->layer_count));
    m->color_animated = 0;
    m->special = 0;
    for (s32 i = 0; i < s32(m->layer_count); ++i) {
        auto* l = static_cast<MaterialLayer*>(mem::pool_alloc(layer_pool));
        material_layer_construct(l, m, &d->layers[i]);
        m->layers[i] = l;
    }
    const u16 base = *layer_base;
    m->flags = base;
    if (s32(m->layer_count) > 0) {   // (the PS3 reads layer 0 even when there is none)
        const MaterialLayer* l0 = m->layers[0];
        if (f32(m->alpha) != 1.0f || f32(l0->alpha) != 1.0f) m->flags = u16(base | kMaterialBlended);
        if (const u32 tex = l0->texture) {
            if (u64(*ptr<be<u64>>(tex + 0x20)) & 0x40000) m->flags = u16(u16(m->flags) | kMaterialBlended);
        }
        const u32 kind = u32(u64(l0->flags)) & 0xff000000;
        if (kind == 0x48000000 || kind == 0x42000000) m->flags = u16(u16(m->flags) | kMaterialBlended);
    } else if (f32(m->alpha) != 1.0f) {
        m->flags = u16(base | kMaterialBlended);
    }
    *layer_base = u16(u16(*layer_base) + s32(m->layer_count));
    m->_3e = 1;
    m->ref3 = nullptr;
    m->linked = nullptr;

    // the objects the record referred to: the last of type 3; then the list goes
    MaterialRefLink* head = d->refs;
    if (head) {
        for (MaterialRefLink* n = head->next; n != head; n = n->next) {
            auto* o = static_cast<engine::ObjHdr*>(n->object.get());
            if (u16(*reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(o) + 2)) == 3) m->ref3 = o;
        }
        engine::set_link_pool(static_cast<mem::Pool*>(head->object.get()));
        for (MaterialRefLink* n = head->next; n != head;) {
            MaterialRefLink* next = n->next;
            engine::link_free(n);
            n = next;
        }
        head->prev = head;
        head->next = head;
        mem::pool_free(engine::link_pool(), head);
    }
    d->refs = nullptr;
    m->_43 = u8(u32(d->_30));

    // materials patched by name in one level each
    const char* lv = level_name2();
    if (sdk::stricmp(lv, "pega30") == 0) {
        if (std::strcmp(name, "MAT_MatPeg42") == 0 || std::strcmp(name, "MAT__tempFX2_lambert359") == 0)
            layers_bit40_to_flags2(m);
    } else if (sdk::stricmp(lv, "spir30") == 0) {
        if (std::strcmp(name, "MAT_M01IceMntClimbWall") == 0) m->special = 1;
    } else if (sdk::stricmp(lv, "bog30") == 0) {
        if (std::strcmp(name, "MAT_lambert481") == 0) m->special = 1;
    } else if (sdk::stricmp(lv, "zeus10") == 0) {
        static const char* const k_zeus10[] = {"MAT_phong5", "MAT_phong50", "MAT_object_phong6",
                                               "MAT_phong3", "MAT_phong31", "MAT_object_phong3"};
        for (const char* n : k_zeus10)
            if (std::strcmp(name, n) == 0) {
                m->special = 1;
                break;
            }
    } else if (sdk::stricmp(lv, "pega70") == 0) {
        if (std::strcmp(name, "MAT_MatVis13") == 0) layers_bit40_to_flags2(m);
    }
}

namespace {
// The data of an animation resource's frame 0: the first segment holding frames (+0xc), at its +0x34 table
// (GOW1 +0x30); null for a compressed segment (+8 bit 0x20000). (GOW2 does not check `res` for null.)
u8* anim_first_frame2(u8* res) {
    const u32 n = *reinterpret_cast<be<u16>*>(res + 0x12);
    const be<u32>* offsets = reinterpret_cast<be<u32>*>(res + 0x18);
    u32 frame = 0;
    for (u32 i = 0; i < n; ++i) {
        u8* seg = res + u32(offsets[i]);
        const u32 frames = *reinterpret_cast<be<u32>*>(seg + 0xc);
        if (frames > frame) {
            if (u32(*reinterpret_cast<be<u32>*>(seg + 8)) & 0x20000) return nullptr;
            return seg + u32(reinterpret_cast<be<u32>*>(seg + 0x34)[frame]);
        }
        frame -= frames;
    }
    return nullptr;
}

// a linked channel writes `type` values to `dest`; its track opened on the animation's first frame
void channel_bind2(u8* ch, u32 dest, u32 type) {
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x60) = dest;
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x64) = type;
    u8* data = anim_first_frame2(*reinterpret_cast<bep<u8>*>(ch + 0xc));
    void* track = engine::class3_channel_open_track(ch, data, 2);
    engine::vcall<void>(track, 3);
}

// A clone of a texture's animation target (a 0x58-byte class 12 object) made in the level the source lives in.
// Unlike GOW1 (memcpy) the fields are copied one by one; bytes 0x2d, 0x32 and 0x33 keep what the pool held.
u8* clone_anim_target2(u8* src) {
    engine::ObjClass* c12 = engine::class_by_type(12);
    auto* level = static_cast<engine::ObjClass*>(c12->vt->slot_50(c12, reinterpret_cast<engine::ObjHdr*>(src)));
    auto* dst = static_cast<u8*>(
        mem::pool_alloc(reinterpret_cast<bep<mem::Pool>*>(reinterpret_cast<u8*>(level) + 0x48)->get()));
    auto w32 = [&](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(dst + off); };
    auto w16 = [&](u32 off) -> be<u16>& { return *reinterpret_cast<be<u16>*>(dst + off); };
    auto r32 = [&](u32 off) -> u32 { return *reinterpret_cast<be<u32>*>(src + off); };
    auto r16 = [&](u32 off) -> u16 { return *reinterpret_cast<be<u16>*>(src + off); };
    w16(4) = u16(r16(4) & 0x30);
    w16(6) = r16(6);
    w32(0) = (r32(0) & 0x0fffffff) | 0x40000000;
    w32(0xc) = 0;
    w32(8) = 0;
    for (u32 off = 0x10; off <= 0x20; off += 2) w16(off) = r16(off);
    w16(0x26) = r16(0x26);
    dst[0x28] = src[0x28];
    w16(0x24) = 0;
    w16(0x22) = 0;   // the frame (+0x20, the first frame, is kept)
    dst[0x29] = src[0x29];
    dst[0x2a] = src[0x2a];
    dst[0x2b] = src[0x2b];
    dst[0x2c] = src[0x2c];
    w16(0x2e) = r16(0x2e);
    dst[0x31] = src[0x31];
    w32(0x34) = r32(0x34);
    w32(0x38) = r32(0x38);
    *reinterpret_cast<bep<u8>*>(dst + 0x54) = src;
    dst[0x30] = 0;
    w32(0x3c) = 0;
    w16(0x42) = 0;
    w16(0x40) = 0;
    w32(0x44) = 0;
    w32(0x4c) = 0;
    w32(0x48) = 0;
    w32(0x50) = 0;
    level->vt->activate(level, reinterpret_cast<engine::ObjHdr*>(dst));
    return dst;
}
}  // namespace

// @gow2 002dc930 @gow2 002dd0f8  GOW1 material_bind_linked 0x1e3b84's place (0x2dd0f8: a branch to it): a material with
// a linked definition (+0x50) not yet made (+0x4c) makes it and binds its channels: kind 9 channels to the frame of
// their layer's (cloned) texture animation, the others to the colour (0), a layer's colour (1..) or a layer's +0x34
// (0x80 | layer). GOW2 has no type-4 refs. (A null link in the ring is not checked: the PS3 reads address 0.)
void material_bind_linked2(u8* mp) {
    auto* m = reinterpret_cast<Material*>(mp);
    engine::ObjHdr* ref = m->ref3;
    if (!ref || m->linked) return;
    engine::ObjClass* c = engine::class_by_type(*reinterpret_cast<const be<u16>*>(reinterpret_cast<u8*>(ref) + 2));
    engine::ObjHdr* linked = c->vt->create(c, reinterpret_cast<const engine::ObjDef*>(ref));
    m->linked = linked;
    auto* lflags = reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(linked) + 0x28);
    *lflags = u16(u16(*lflags) | 2);
    for (u32 link = *ptr<be<u32>>(addr_of(m->linked.get()) + 0x20); link != addr_of(m->linked.get()) + 0x20;) {
        u8* ch = ptr<u8>(link - 4);
        if (engine::vcall<u32>(ch, 7) == 9) {
            const s16 kind = s16(u32(*reinterpret_cast<be<u32>*>(ch + 0x28)));
            u8* src = *ptr<bep<u8>>(u32(m->layers[kind]->texture) + 0x10);
            u8* dst = src;
            if (u32(*reinterpret_cast<be<u32>*>(src + 0x3c))) {
                dst = clone_anim_target2(src);
                *ptr<bep<u8>>(u32(m->layers[kind]->texture) + 0x10) = dst;
            }
            channel_bind2(ch, addr_of(dst) + 0x22, 1);
            *reinterpret_cast<bep<engine::ObjHdr>*>(dst + 0x3c) = m->linked.get();
        } else {
            const u32 kind = *reinterpret_cast<be<u32>*>(ch + 0x28);
            if (kind == 0) {
                channel_bind2(ch, addr_of(m) + 0x10, 9);
                m->color_animated = 1;
            } else if ((kind & 0x80) == 0) {
                channel_bind2(ch, addr_of(m->layers[s16(kind - 1)].get()) + 0x14, 8);
                m->color_animated = 1;   // PS3 0x2dcb94: a layer colour channel marks the colour driven too (issue #61)
            } else {
                channel_bind2(ch, addr_of(m->layers[s16(kind & 0xff7f)].get()) + 0x34, 3);
            }
        }
        link = *ptr<be<u32>>(link);
    }
}

// ---- the per-object material instance (GOW1 material_instance_fill 0x1e18fc)

namespace {
u32 rw(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
void ww(u8* p, u32 off, u32 v) { *reinterpret_cast<be<u32>*>(p + off) = v; }
u8* rp(const u8* p, u32 off) { return ptr<u8>(rw(p, off)); }
// a GOW2 layer's texture (its +0x44 slot's +0x14), or null; materials keep s8 layer counts at +0x40 and their layers
// from +0x54
u8* layer_tex2(const u8* m, s32 li) {
    const u8* l = rp(m, 0x54 + 4 * u32(li));
    const u8* slot = rp(l, 0x44);
    return slot ? rp(slot, 0x14) : nullptr;
}
s32 layer_count2(const u8* m) { return s32(s8(m[0x40])); }
// a texture's pixel bytes (w * h * 4) and its 0x10-byte header
u32 tex_bytes2(const u8* t) {
    return u32(*reinterpret_cast<const be<u16>*>(t + 0x14)) * u32(*reinterpret_cast<const be<u16>*>(t + 0x1a)) * 4 + 0x10;
}
// a node {next, prev, value} from the 12-byte pool pushed at the front of the ring `head`
void ring_push_front2(u8* head, u8* value) {
    u8* n = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    ww(n, 8, addr_of(value));
    ww(n, 0, 0);
    ww(n, 4, addr_of(head));
    const u32 old = rw(head, 0);
    ww(head, 0, addr_of(n));
    ww(n, 0, old);
    ww(ptr<u8>(old), 4, addr_of(n));
}
}  // namespace

// ---- material clones (GOW1 material_layer_copy 0x1e22b8 / material_clone 0x1e2cc0, 0x50-byte layers)

// @gow2 002daf14 @gow2 002db2f4  (GOW1 material_layer_copy 0x1e22b8) a layer copied for a cloned material: flags, parameters, colour
// and alpha copied, the run-time words cleared; its texture remapped through the clone map when the map asks for it
// (flags 0xe): a texture the map already holds (with a copy) takes that copy, any other is cloned into its level's
// texture server and noted in the map
void material_layer_copy2(MaterialLayer* d, const MaterialLayer* s, CloneMap* map) {
    d->flags2 = ~0ull;
    d->flags = 0;
    d->color[0] = f32(s->color[0]);
    d->color[1] = f32(s->color[1]);
    d->flags = u64(s->flags);
    d->color[2] = f32(s->color[2]);
    d->flags2 = u64(s->flags2);
    d->params = s->params.get();
    d->color[3] = f32(s->color[3]);
    d->alpha = f32(s->alpha);
    d->_28 = 0u;
    d->params_flags = u32(s->params_flags);
    *reinterpret_cast<be<u32>*>(&d->_30) = 0u;
    *reinterpret_cast<be<u32>*>(&d->_2c) = 0u;
    const u32 texture = s->texture;
    if (texture == 0 || (u32(map->flags) & 0xe) == 0) {
        d->texture = texture;
    } else {
        u32 to = 0;
        const u32 n = map->texture_count;
        for (u32 i = 0; i < n; ++i) {
            if (u32(map->textures[i].from) != texture) continue;
            to = map->textures[i].to;
            break;
        }
        if (to) {
            d->texture = to;
        } else {
            engine::ObjClass* c7 = engine::obj_class_by_index(7);
            void* server = c7->vt->slot_50(c7, ptr<engine::ObjHdr>(texture));
            to = texture_clone(server, u32(s->texture), map);
            d->texture = to;
            const u32 k = map->texture_count;
            map->textures[k].from = u32(s->texture);
            map->textures[k].to = to;
            map->texture_count = k + 1;
        }
    }
    d->_54 = u32(s->_54);
    d->_34 = 0u;
    d->_38 = 0u;
}

// @gow2 002db748 @gow2 002db974  (GOW1 material_clone 0x1e2cc0) a material copied for a clone: id kept (class bits 0x40000000),
// state bits 0x30, the run-time words cleared; its layers cloned from the server's pool (+0x48) when the map's flag 1
// is set, else shared
void material_clone2(Material* d, const Material* s, u8* server, CloneMap* map) {
    const u32 id = s->id;
    *reinterpret_cast<be<u16>*>(d->_06) = u16(*reinterpret_cast<const be<u16>*>(s->_06));
    d->state = u16(u16(s->state) & 0x30);
    d->id = (id & 0x0fff0000u) | (id & 0xffffu) | 0x40000000u;
    d->_08 = 0u;
    d->_0c = 0u;
    for (u32 i = 0; i < 4; ++i) {
        *reinterpret_cast<be<u32>*>(&d->_20[i]) = u32(*reinterpret_cast<const be<u32>*>(&s->_20[i]));
        d->color[i] = f32(s->color[i]);
    }
    const s8 layers = s->layer_count;
    d->alpha2 = f32(s->alpha);
    d->_38 = f32(s->_38);
    d->flags = u16(s->flags);
    d->_3e = u16(s->_3e);
    d->alpha = f32(s->alpha);
    d->layer_count = layers;
    d->ref3 = nullptr;
    d->color_animated = 0;
    d->special = 0u;
    d->_48 = 0u;
    d->linked = nullptr;
    // (the PS3 counts the layers with a do-while / ctr loop on the sign-extended byte: a negative count does not
    // occur in the data)
    if (u32(map->flags) & 1) {
        for (s32 i = 0; i < layers; ++i) {
            auto* l = static_cast<MaterialLayer*>(mem::pool_alloc(*reinterpret_cast<bep<mem::Pool>*>(server + 0x48)));
            material_layer_copy2(l, s->layers[i].get(), map);
            d->layers[i] = l;
        }
    } else {
        for (s32 i = 0; i < layers; ++i) d->layers[i] = s->layers[i].get();
    }
    d->_43 = s->_43;
}

// ---- class 8 material table caches (GOW1 engine/material_pages.cpp mat_table_cache_new / _init): per object
// definition, n private copies of a model's material table. The head (0x18 bytes): +0 copies, +4 materials per copy,
// +8 the class 8 server, +0xc the free copy indices (a stack), +0x10 next, +0x14 end; the material pointers follow.

// @gow2 00282338 @gow2 0028098c  (GOW1 mat_table_cache_init 0x18cea8) n copies of every material of the table, cloned
// (material_clone2) and activated on the server; every copy index starts free. The material pages are marked dirty.
void mat_table_cache_init2(u8* buf, engine::HeapArray* table, u32 n, CloneMap* map, engine::ObjClass* server) {
    auto* ids = static_cast<be<s32>*>(mem::alloc(n * 4));
    ww(buf, 0xc, addr_of(ids));
    ww(buf, 8 + 0xc, n);
    ww(buf, 4 + 0xc, n);
    const u32 count = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(table) + 4));
    ww(buf, 0, n);
    ww(buf, 8, addr_of(server));
    ww(buf, 4, count);
    auto* slots = reinterpret_cast<bep<Material>*>(buf + 0x18);
    const auto* mats = ptr<const bep<Material>>(rw(reinterpret_cast<const u8*>(table), 8));
    for (u32 i = 0; i < n; ++i) {
        const s32 at = s32(rw(buf, 0x10)) - 1;
        ww(buf, 0x10, u32(at));
        ptr<be<s32>>(rw(buf, 0xc))[at] = s32(i);
        for (u32 j = 0; j < count; ++j) {
            Material* m = mats[j].get();
            const u32 layers = u32(s32(m->layer_count));
            auto* d = static_cast<Material*>(mem::alloc((layers * 4 + 0x54) & ~3u));
            material_clone2(d, m, reinterpret_cast<u8*>(server), map);
            server->vt->activate(server, reinterpret_cast<engine::ObjHdr*>(d));
            slots[i * count + j] = d;
        }
    }
    engine::g_material_pages.dirty = 1u;
}

// @gow2 002828b4  (GOW1 mat_table_cache_new 0x18d3dc: the same code over mat_table_cache_init2) a new cache of n
// copies of the table (kind: the clone flags) on the current heap, entered in the map under the definition; `extra`
// bytes are left after its material pointers
void* mat_table_cache_new2(engine::SkipMap* map, const engine::ObjDef* def, engine::HeapArray* table, u32 n, u32 kind,
                           u32 extra) {
    engine::ObjClass* c = engine::obj_class_by_index(8);
    auto* first = ptr<engine::ObjHdr>(rw(rp(reinterpret_cast<const u8*>(table), 8), 0));
    auto* server = static_cast<engine::ObjClass*>(c->vt->slot_50(c, first));
    // the clone map on the stack: the PS3 frame gives it 0x414 bytes (sp+0x74..0x488), room for 0x41 texture pairs
    alignas(8) u8 clone_room[0x414];
    auto& clone = *reinterpret_cast<CloneMap*>(clone_room);
    clone.flags = kind;
    clone._04 = 0u;
    clone.texture_count = 0u;
    const u32 size = extra + rw(reinterpret_cast<const u8*>(table), 4) * 0x70 + 0x18;
    u8* buf = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 8));
    mat_table_cache_init2(buf, table, n, &clone, server);
    const be<u32> key = addr_of(def);
    engine::skipmap_insert(map, &key, buf);
    return buf;
}

// @gow2 002da658  (GOW1 material_instance_release 0x1e1800 over c13_part_init_class8_2) the instance's slot handed
// back to its cache (the slot id pushed back on the free list), the object pointed at its material table again
void material_instance_release2(u8* b, u8* o) {
    const s32 idx = s32(rw(b, 0x20));
    if (idx < 0) return;
    engine::ObjClass* mat = engine::obj_class_by_index(8);
    auto* first = ptr<engine::ObjHdr>(rw(rp(b, 0x10), 0));
    auto* server = static_cast<u8*>(mat->vt->slot_50(mat, first));
    be<u32> key = rw(o, 0x1c);
    u8* cache = static_cast<u8*>(engine::skipmap_find(reinterpret_cast<engine::SkipMap*>(server + 0x5c), &key));
    const s32 cur = s32(rw(cache, 0x10)) - 1;
    ww(cache, 0x10, u32(cur));
    ptr<be<s32>>(rw(cache, 0xc))[cur] = idx;
    ww(b, 0xc, 0u);
    ww(b, 0x10, 0u);
    const u32 table = rw(b, 0);
    ww(b, 4, 0u);
    ww(o, 0xd0, table);
    engine::c13_part_init_class8_2(o);
    ww(b, 0x20, 0xffffffffu);
}

// @gow2 002da754  (GOW1 material_instance_fill 0x1e18fc) the object's material instance (+0x108 buffer `b`): a free
// copy of its definition's material table cache (made on the first use: n copies, each with its own textures' pixels,
// twice, after the material pointers; the textures noted in a ring per copy) taken; the object's material table
// (+0xd0) pointed at the copy. With `no_copy` the pixels are not copied (neither when made nor when taken again).
void material_instance_fill2(u8* b, u8* o, u32 n, u32 no_copy) {
    if (s32(rw(b, 0x20)) != -1) return;
    u8* table = rp(o, 0xd0);
    const u32 def = rw(o, 0x1c);
    engine::ObjClass* mat = engine::obj_class_by_index(8);
    u8* data = rp(table, 8);
    auto* server = static_cast<u8*>(mat->vt->slot_50(mat, ptr<engine::ObjHdr>(rw(data, 0))));
    auto* map = reinterpret_cast<engine::SkipMap*>(server + 0x5c);
    ww(b, 0, addr_of(table));
    be<u32> key = def;
    u8* cache = static_cast<u8*>(engine::skipmap_find(map, &key));
    bool hit = true;
    if (!cache) {
        mem::heap_push(ptr<mem::Heap>(rw(rp(server, 0x44), 0x9c)));
        alignas(8) be<u32> tmp[2];
        u8* th = reinterpret_cast<u8*>(tmp);
        tmp[0] = addr_of(th);
        tmp[1] = addr_of(th);
        const s32 count = s32(rw(table, 4));
        u32 pixels = 0, copies = 0;
        for (s32 i = 0; i < count; ++i) {
            const u8* m = rp(data, 4 * u32(i));
            for (s32 li = 0; li < layer_count2(m); ++li) {
                u8* t = layer_tex2(m, li);
                if (!t || dlist_find(th, t)) continue;
                copies += 1;
                pixels += u32(*reinterpret_cast<const be<u16>*>(t + 0x14)) * u32(*reinterpret_cast<const be<u16>*>(t + 0x1a));
                ring_push_front2(th, t);
            }
        }
        const u32 extra = n * ((pixels << 3) + (copies << 5));
        cache = static_cast<u8*>(mat_table_cache_new2(map, ptr<engine::ObjDef>(def),
                                                           reinterpret_cast<engine::HeapArray*>(table), n, 0xb,
                                                           (n * 8 + 0x10 + extra) & ~7u));
        const u32 slots = rw(cache, 0);
        const u32 stride = rw(cache, 4);
        u8* lists = cache + 0x18 + slots * 4 * stride;
        const u32 at = (addr_of(lists) + slots * 8 + 0xf) & ~0xfu;
        u32 used = 0;
        for (u32 sl = 0; sl < slots; ++sl) {
            u8* head = lists + sl * 8;
            ww(head, 0, addr_of(head));
            ww(head, 4, addr_of(head));
            for (s32 i = 0; i < count; ++i) {
                const u8* m = rp(cache, 0x18 + sl * u32(count) * 4 + 4 * u32(i));
                for (s32 li = 0; li < layer_count2(m); ++li) {
                    u8* t = layer_tex2(m, li);
                    if (!t || dlist_find(head, t)) continue;
                    const u32 bytes = tex_bytes2(t);
                    u8* dst = ptr<u8>(at + used);
                    if (no_copy == 0) {
                        std::memcpy(dst, rp(t, 0x38), bytes);
                        std::memcpy(dst + bytes, rp(t, 0x38), bytes);
                    }
                    t[0x30] = u8(t[0x30] & ~4u);
                    used += bytes * 2;
                    ww(t, 0x38, addr_of(dst));
                    *reinterpret_cast<be<u16>*>(t + 0x1c) = 2;
                    ring_push_front2(head, t);
                }
            }
        }
        mem::heap_pop();
        for (u32 nd = tmp[0]; nd != addr_of(th);) {
            const u32 next = rw(ptr<u8>(nd), 0);
            mem::pool_free(mem::g_heaps.pool_12.get(), ptr<void>(nd));
            nd = next;
        }
        tmp[1] = addr_of(th);
        tmp[0] = addr_of(th);
        hit = false;
    }
    const s32 cur = s32(rw(cache, 0x10));
    if (s32(rw(cache, 0x14)) == cur) return;
    const s32 idx = s32(rw(rp(cache, 0xc), 4 * u32(cur)));
    ww(cache, 0x10, u32(cur + 1));
    if (idx < 0) return;
    const u32 stride = rw(cache, 4);
    ww(b, 0x20, u32(idx));
    ww(b, 0xc, stride);
    ww(b, 0x10, addr_of(cache + 0x18 + stride * u32(idx) * 4));
    ww(o, 0xd0, addr_of(b + 8));
    engine::c13_part_init_class8_2(o);
    u8* list = cache + 0x18 + rw(cache, 0) * 4 * rw(cache, 4) + u32(idx) * 8;
    ww(b, 4, addr_of(list));
    if (!hit || no_copy != 0) return;
    for (u8* nd = rp(list, 0); nd != list; nd = rp(nd, 0)) {
        u8* t = rp(nd, 8);
        const u32 bytes = tex_bytes2(t);
        u8* src = rp(rp(t, 0x54), 0x38);
        u8* dst = rp(t, 0x38);
        std::memcpy(dst, src, bytes);
        std::memcpy(dst + bytes, src, bytes);
    }
}

// @gow2 002db744  (GOW1 0x1e272c, empty; called from the material server's free 0x423d58)
void material_nop_1e272c() {}

namespace {
// the GS register shadow of the packet arena in use (GOW1 material.cpp's; GOW2's marks stack 0x7f0794 keeps its
// top as a signed byte at +0x10, GOW1 a word)
struct GsShadow2 {
    be<s64> last[99];     // 0x000
    be<u64> regs[99];     // 0x318
    be<u64> dirty[2];     // 0x630
};
static_assert(sizeof(GsShadow2) == 0x640);
GsShadow2* gs_shadow2() {
    const s32 n = s8(g_007f0794[0x10]);
    return ptr<GsShadow2>(u32(reinterpret_cast<be<u32>*>(g_007f0794)[n]));
}
void gs_set2(GsShadow2* g, u32 reg, u64 v) {
    g->dirty[reg >> 6] = u64(g->dirty[reg >> 6]) | (1ull << (reg & 0x3f));
    g->regs[reg] = v;
}
}  // namespace

// @gow2 002db51c  (GOW1 material_gs_state 0x1e2730: the same code but the marks stack's byte index; checked against
// the asm) a layer's GS state for context ctx (0/1): TEXA with alpha a, ZBUF (no depth write when flag 0x80000,
// forced when a is not 0x80 or flags 0x60000), ALPHA from the flags' byte 3 with FIX a, TEST (alpha test when flag
// 0x80) and RGBAQ (r, g, b, a, Q = 1)
void material_gs_state2(u32 ctx, u32 r, u32 g, u32 b, u32 a, u64 flags) {
    GsShadow2* gs = gs_shadow2();
    gs->regs[0x3b] = u64(a) | 0x8000 | (u64(a) << 32);   // TEXA
    gs->dirty[0] = u64(gs->dirty[0]) | (1ull << 0x3b);
    if (a != 0x80 || (flags & 0x60000)) flags |= 0x80000;
    gs_set2(gs, 0x4e + ctx, u64(u32(g_video.offsets[1])) | (u64(u32(g_video.color_fmt)) << 24) | (((flags >> 19) & 1) << 32));   // ZBUF
    gs_set2(gs, 0x42 + ctx, (u64(a) << 32) | ((flags >> 24) & 0xff));   // ALPHA
    gs_set2(gs, 0x47 + ctx, (flags & 0x80) ? 0x5360bull : 0x50000ull);   // TEST
    gs->dirty[0] = u64(gs->dirty[0]) | 2;
    gs->regs[1] = (u64(a) << 24) | u64(u32(r)) | (u64(u32(g)) << 8) | (u64(u32(b)) << 16) |
                  0x3f80000000000000ull;   // RGBAQ
}

}  // namespace gowc::render
