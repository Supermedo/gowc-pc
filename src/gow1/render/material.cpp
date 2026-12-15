// SuperMedo God of War Collection PC - decompiled GOW1: materials (see material.h).
#include "gowc/arena.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/engine/material_pages.h"
#include "gow1/render/material.h"
#include "gow1/render/video.h"

#include <algorithm>
#include <cstring>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/engine/record_types.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

extern "C" {
// not decompiled yet: a texture object built as a copy of another (texture server)
extern gowc::be<gowc::u32> g_006a20c8;   // the GS state template (level_sets.cpp)
extern gowc::be<gowc::u32> g_006a20cc;   // ... without a texture
}

namespace gowc::engine {
struct C13Part;
void c13_part_init_class8(C13Part* o);   // 0x1871e0 (engine/c13_record.cpp)
}

namespace gowc::render {

// the level data byte swaps (swap_words4 .. material_def_swap): src/engine/render/material_swap.cpp

// @gow1 001e2068  a layer's GPU parameters (single-precision products, in the PS3's order)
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
    if (f & kLayer04) p->flags |= 0x80;
    if (f & kLayer2000) {
        if (f & kLayer02) {
            const u32 v = (u32(p->flags) | 0x10003) & ~0x80u;
            p->flags = v;
            p->flags = v | 0x82;
        } else {
            p->flags |= 0x10001;
            if (f & kLayerNamedTexture) p->flags |= 1;
        }
    } else if (f & kLayer02) {
        p->flags |= 0x82;
    } else if (f & kLayerNamedTexture) {
        p->flags |= 1;
    }
    if (f & kLayer4000) p->flags = 4;
}

// @gow1 001e3138  @gow1 001e24e8
void material_layer_construct(MaterialLayer* l, const Material* m, const MaterialLayerDef* d) {
    l->flags = d->flags;
    l->flags2 = d->flags2;
    std::memset(l->_68, 0, sizeof(l->_68));
    l->_4c = 0;
    l->_28 = 0;
    l->_48 = 0;
    l->_50 = 0;
    l->_30 = 1.0f;
    l->_2c = 1.0f;
    l->_88[0] = -1;
    l->_88[3] = -1;
    l->_88[2] = -1;
    l->_88[1] = -1;
    l->_54 = d->_3c;
    auto* params = static_cast<LayerParams*>(mem::heap_alloc(mem::heap_current(), sizeof(LayerParams), 0x10));
    l->params = params;
    params->flags = 0;

    u32 gs;
    if (u64(l->flags) & kLayerNamedTexture) {
        l->texture = engine::frame_get(engine::current_frame(), d->texture);
        gs = g_006a20c8;
    } else {
        gs = g_006a20cc;
        l->texture = 0;
    }
    for (int i = 0; i < 4; ++i) l->color[i] = d->color[i];
    l->alpha = d->alpha;

    const f32 tint[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    layer_params_make(m, l->params, l, l->flags, l->flags2, tint);

    // a zero 5-bit field (bits 32..36) becomes 4; flags2's is cleared
    constexpr u64 kField = 0x1full << 32;
    if ((u64(l->flags) & kField) == 0) {
        l->flags2 = u64(l->flags2) & ~kField;
        l->flags = (u64(l->flags) & ~kField) | (4ull << 32);
    }
    l->params_flags = l->params->flags;
    l->flags2_copy = l->flags2;

    const auto* t = ptr<be<u32>>(gs);
    l->_98[0] = 0;
    l->gs[0] = t[1];
    l->_98[3] = 0;
    l->_98[2] = 0;
    l->_98[1] = 0;
    l->gs[1] = t[3];
    l->gs[2] = t[4];
    l->_a8[0] = -1;
    l->gs[3] = t[5];
    l->_a8[1] = -1;
}

// @gow1 001e3780  @gow1 001e337c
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
    m->special = 0;
    m->layer_count = s16(u32(d->layer_count));
    m->_5c = 0;
    for (s32 i = 0; i < s16(m->layer_count); ++i) {
        auto* l = static_cast<MaterialLayer*>(mem::pool_alloc(layer_pool));
        material_layer_construct(l, m, &d->layers[i]);
        m->layers[i] = l;
    }

    const u16 count = u16(s16(m->layer_count));
    if (count != 0) {
        // (a negative count makes no layers but still reads layer 0 here, as on the PS3)
        const u16 base = *layer_base;
        m->flags = base;
        const MaterialLayer* l0 = m->layers[0];
        if (f32(m->alpha) != 1.0f || f32(l0->alpha) != 1.0f) m->flags = base | kMaterialBlended;
        if (const u32 tex = l0->texture) {
            if (u64(*ptr<be<u64>>(tex + 0x20)) & 0x40000) m->flags |= kMaterialBlended;
        }
        const u32 kind = u32(u64(l0->flags)) & 0xff000000;
        if (kind == 0x48000000 || kind == 0x42000000) m->flags |= kMaterialBlended;
        // two materials patched by name in one level each
        if (std::strcmp(name, "MAT_M02literay") == 0) {
            if (sdk::stricmp(engine::g_types.level_name, "athn01b") == 0) m->flags |= kMaterialBlended;
        } else if (std::strcmp(name, "MAT_M01stnLightWall01") == 0) {
            if (sdk::stricmp(engine::g_types.level_name, "pand03h") == 0) m->special = 1;
        }
    }
    *layer_base = u16(*layer_base) + count;
    m->_3e = 1;
    m->ref4[1] = nullptr;
    m->linked = nullptr;
    m->ref3 = nullptr;
    m->ref4_count = 0;
    m->_4c = 0;
    m->ref4[0] = nullptr;
    m->_50 = 0;

    // the objects the record referred to: the last of type 3, the first two of type 4; then the list goes
    MaterialRefLink* head = d->refs;
    if (head) {
        for (MaterialRefLink* n = head->next; n != head; n = n->next) {
            auto* o = static_cast<engine::ObjHdr*>(n->object.get());
            const u16 kind = *reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(o) + 2);
            if (kind == 3) {
                m->ref3 = o;
            } else if (kind == 4 && m->ref4_count < 2) {
                m->ref4[m->ref4_count] = o;
                ++m->ref4_count;
            }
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
}

namespace {
// The data of the first non-empty segment of an animation resource (frame 0); null for compressed ones.
u8* anim_first_frame(u8* res) {
    if (!res) return nullptr;
    u32 n = *reinterpret_cast<be<u16>*>(res + 0x12);
    const be<u32>* offsets = reinterpret_cast<be<u32>*>(res + 0x18);
    u32 frame = 0;
    for (u32 i = 0; i < n; i++) {
        u8* seg = res + u32(offsets[i]);
        u32 frames = *reinterpret_cast<be<u32>*>(seg + 0xc);
        if (frames > frame) {
            if (u32(*reinterpret_cast<be<u32>*>(seg + 8)) & 0x20000) return nullptr;
            return seg + u32(reinterpret_cast<be<u32>*>(seg + 0x30)[frame]);
        }
        frame -= frames;
    }
    return nullptr;
}

void channel_open(u8* ch) {
    u8* res = *reinterpret_cast<bep<u8>*>(ch + 0xc);
    u8* data = anim_first_frame(res);
    void* track = engine::class3_channel_open_track(ch, data, 2);
    engine::vcall<void>(track, 3);
}

void channel_bind(u8* ch, u32 dest, u32 type) {
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x60) = dest;
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x64) = type;
    channel_open(ch);
}

engine::ObjClass* class_of_hdr(const engine::ObjHdr* o) {
    const u16 cls = *reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(o) + 2);
    return g_006cffd0[cls];
}

// clone of the texture's animation target (0x58-byte pool object of class 12)
u8* clone_layer_target(u8* src) {
    if (!src || !*reinterpret_cast<be<u32>*>(src + 0x3c)) return src;
    engine::ObjClass* c12 = g_006cffd0[12];
    void* level = c12->vt->slot_50(c12, reinterpret_cast<engine::ObjHdr*>(src));
    auto pool = *reinterpret_cast<bep<mem::Pool>*>(static_cast<u8*>(level) + 0x48);
    auto* dst = static_cast<u8*>(mem::pool_alloc(pool.get()));
    std::memcpy(dst, src, 0x58);
    *reinterpret_cast<be<u32>*>(dst) = (u32(*reinterpret_cast<be<u32>*>(src)) & 0x0fffffff) | 0x40000000;
    *reinterpret_cast<be<u16>*>(dst + 4) = u16(*reinterpret_cast<be<u16>*>(src + 4)) & 0x30;
    *reinterpret_cast<be<u32>*>(dst + 8) = 0;
    *reinterpret_cast<be<u32>*>(dst + 0xc) = 0;
    *reinterpret_cast<be<u16>*>(dst + 0x22) = 0;   // the frame (+0x20, the first frame, is kept)
    *reinterpret_cast<be<u16>*>(dst + 0x24) = 0;
    dst[0x30] = 0;
    *reinterpret_cast<be<u32>*>(dst + 0x3c) = 0;
    *reinterpret_cast<be<u16>*>(dst + 0x40) = 0;
    *reinterpret_cast<be<u16>*>(dst + 0x42) = 0;
    *reinterpret_cast<be<u32>*>(dst + 0x44) = 0;
    *reinterpret_cast<be<u32>*>(dst + 0x48) = 0;
    *reinterpret_cast<be<u32>*>(dst + 0x4c) = 0;
    *reinterpret_cast<be<u32>*>(dst + 0x50) = 0;
    *reinterpret_cast<bep<u8>*>(dst + 0x54) = src;
    auto* owner = static_cast<engine::ObjClass*>(level);   // activated by the level the source is in
    owner->vt->activate(owner, reinterpret_cast<engine::ObjHdr*>(dst));
    return dst;
}
}  // namespace

// @gow1 001e3b84  @gow1 001e43f4
void material_bind_linked(Material* m) {
    if (engine::ObjHdr* ref = m->ref3; ref && !m->linked) {
        engine::ObjClass* c = class_of_hdr(ref);
        engine::ObjHdr* linked = c->vt->create(c, reinterpret_cast<const engine::ObjDef*>(ref));
        m->linked = linked;
        *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(linked) + 0x34) =
            u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(linked) + 0x34)) | 2;
        u32 head = addr_of(linked) + 0x20;
        u32 link = *ptr<be<u32>>(head);
        while (link && link != head) {
            u8* ch = ptr<u8>(link - 4);
            if (engine::vcall<u32>(ch, 7) == 9) {
                s16 kind = s16(*reinterpret_cast<be<u32>*>(ch + 0x28));
                auto* layer = m->layers[kind].get();
                u8* tex = ptr<u8>(u32(layer->texture));
                u8* src = tex ? *reinterpret_cast<bep<u8>*>(tex + 0x10) : nullptr;
                u8* dst = clone_layer_target(src);
                if (tex && dst != src) *reinterpret_cast<bep<u8>*>(tex + 0x10) = dst;
                channel_bind(ch, addr_of(dst) + 0x22, 1);
                if (dst) *reinterpret_cast<be<u32>*>(dst + 0x3c) = addr_of(linked);
            } else {
                u32 kind = *reinterpret_cast<be<u32>*>(ch + 0x28);
                if (kind == 0) {
                    channel_bind(ch, addr_of(m) + 0x10, 9);
                    m->_5c = 1;
                } else if ((kind & 0x80) == 0) {
                    channel_bind(ch, addr_of(m->layers[s16(kind) - 1].get()) + 0x14, 8);
                    m->_5c = 1;   // PS3 0x1e3e84: a layer colour channel marks the colour driven too (issue #61)
                } else {
                    channel_bind(ch, addr_of(m->layers[s16(kind & 0x7f)].get()) + 0x48, 3);
                }
            }
            link = *ptr<be<u32>>(link);
        }
    }
    const u32 n = m->ref4_count;
    auto* slots = reinterpret_cast<bep<engine::ObjHdr>*>(&m->_4c);
    for (u32 i = 0; i < n; ++i) {
        if (slots[i]) continue;
        engine::ObjHdr* def = m->ref4[i];
        engine::ObjClass* c = class_of_hdr(def);
        engine::ObjHdr* o = c->vt->create(c, reinterpret_cast<const engine::ObjDef*>(def));
        slots[i] = o;
        engine::ObjClass* ac = class_of_hdr(o);
        ac->vt->activate(ac, o);
        *reinterpret_cast<bep<Material>*>(reinterpret_cast<u8*>(o) + 0x60) = m;
    }
}

// dlist_find (0x1e17a8): moved to src/engine/render/dlist_find.cpp

namespace {
void dlist_push_front(engine::DList* head, void* value) {
    auto* n = static_cast<engine::DList*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->value = value;
    n->prev = head;
    n->next = head->next;
    head->next->prev = n;
    head->next = n;
}

void dlist_free(engine::DList* head) {
    engine::DList* n = head->next;
    while (n != head) {
        engine::DList* next = n->next;
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        n = next;
    }
}

// GPU record at a named layer object +0x14: +0x14/+0x1a size, +0x38 pixels
u8* layer_gpu(MaterialLayer* l) {
    if (!l || !u32(l->texture)) return nullptr;
    return *ptr<bep<u8>>(u32(l->texture) + 0x14);
}

u32 gpu_copy_bytes(u8* gpu) {
    const u32 w = *reinterpret_cast<be<u16>*>(gpu + 0x14);
    const u32 h = *reinterpret_cast<be<u16>*>(gpu + 0x1a);
    return w * h * 4 + 0x10;
}

void gpu_duplicate(u8* gpu, u8* dst) {
    const u32 n = gpu_copy_bytes(gpu);
    u8* src = *reinterpret_cast<bep<u8>*>(gpu + 0x38);
    std::memcpy(dst, src, n);            // @lib gow1 0031c028 memcpy
    std::memcpy(dst + n, src, n);
    *reinterpret_cast<bep<u8>*>(gpu + 0x38) = dst;
    // the texture no longer owns its pixels (flag 0x04, GsTexture kGsTexOwnsData): rlwinm 29,1,31 + rotlwi 3
    // clears the top bit of the byte rotated right by 3, which is bit 2. (Before s53 the port cleared bit 3,
    // so the texture dtor freed this pointer into the material cache and broke the heap at the level unload.)
    gpu[0x30] = u8(gpu[0x30] & ~0x04);
    *reinterpret_cast<be<u16>*>(gpu + 0x1c) = 2;
}

struct MatCache {
    be<s32> slots;         // 0x00
    be<s32> stride;        // 0x04
    be<s32> _08;
    bep<be<s32>> ids;      // 0x0c
    be<s32> next;          // 0x10
    be<s32> end;           // 0x14
};

struct ListHead {
    bep<void> next;
    bep<void> prev;
};
}  // namespace

// moved to src/engine/render/texture_clone.cpp (shared with GOW2): texture_clone 0x1e729c

// @gow1 001e22b8  @gow1 001e2954  a layer copied for a cloned material: its texture remapped through the clone map when
// the map asks for it, its run-time state (+0x48.., +0x68.., +0x98..) reset
void material_layer_copy(MaterialLayer* d, const MaterialLayer* s, CloneMap* map) {
    d->flags = 0;
    d->flags2 = ~0ull;
    std::memset(d->_68, 0, sizeof(d->_68));
    d->color[0] = f32(s->color[0]);
    d->color[1] = f32(s->color[1]);
    d->color[2] = f32(s->color[2]);
    const u32 texture = s->texture;
    d->flags = u64(s->flags);
    d->flags2 = u64(s->flags2);
    d->params = s->params.get();
    d->color[3] = f32(s->color[3]);
    d->alpha = f32(s->alpha);
    d->_28 = 0u;
    d->params_flags = u32(s->params_flags);
    *reinterpret_cast<be<u32>*>(&d->_30) = 0u;
    *reinterpret_cast<be<u32>*>(&d->_2c) = 0u;
    if (texture == 0 || (u32(map->flags) & 0xe) == 0) {
        d->texture = texture;
    } else {
        bool done = false;
        const u32 n = map->texture_count;
        for (u32 i = 0; i < n; ++i) {
            if (u32(map->textures[i].from) != texture) continue;
            if (const u32 to = map->textures[i].to) {
                d->texture = to;
                done = true;
            }
            break;
        }
        if (!done) {
            engine::ObjClass* c7 = g_006cffd0[7];
            void* server = c7->vt->slot_50(c7, ptr<engine::ObjHdr>(texture));
            const u32 to = texture_clone(server, u32(s->texture), map);
            d->texture = to;
            const u32 k = map->texture_count;
            map->textures[k].from = u32(s->texture);
            map->textures[k].to = to;
            map->texture_count = k + 1;
        }
    }
    d->_a8[0] = -1;
    d->flags2_copy = u64(s->flags2_copy);
    d->_54 = u32(s->_54);
    for (u32 i = 0; i < 4; ++i) d->gs[i] = u32(s->gs[i]);
    d->_98[0] = 0u;
    d->_4c = 0u;
    d->_48 = 0u;
    d->_98[3] = 0u;
    d->_98[2] = 0u;
    d->_98[1] = 0u;
    d->_a8[1] = -1;
}

// @gow1 001e2cc0  @gow1 001e2efc  a material copied for a clone: id kept (class bits 0x40000000), state bits
// 0x30, references and run-time fields cleared; layers cloned from the server's pool when the map's flag 1
// is set, else shared
void material_clone(Material* d, const Material* s, u8* server, CloneMap* map) {
    const u32 id = s->id;
    *reinterpret_cast<be<u16>*>(d->_06) = u16(*reinterpret_cast<const be<u16>*>(s->_06));
    d->state = u16(u16(s->state) & 0x30);
    d->id = (id & 0x0fff0000u) | (id & 0xffffu) | 0x40000000u;
    d->_08 = 0u;
    d->_0c = 0u;
    for (u32 i = 0; i < 4; ++i) {
        d->color[i] = f32(s->color[i]);
        *reinterpret_cast<be<u32>*>(&d->_20[i]) = u32(*reinterpret_cast<const be<u32>*>(&s->_20[i]));
    }
    const s16 layers = s->layer_count;
    d->alpha2 = f32(s->alpha);
    d->_38 = f32(s->_38);
    d->flags = u16(s->flags);
    d->_3e = u16(s->_3e);
    d->alpha = f32(s->alpha);
    d->layer_count = layers;
    d->ref4[1] = nullptr;
    d->_5c = 0u;
    d->special = 0u;
    d->linked = nullptr;
    d->ref3 = nullptr;
    d->ref4_count = 0;
    d->_4c = 0u;
    d->ref4[0] = nullptr;
    d->_50 = 0u;
    if (u32(map->flags) & 1) {
        for (s32 i = 0; i < layers; ++i) {
            auto* l = static_cast<MaterialLayer*>(mem::pool_alloc(*reinterpret_cast<bep<mem::Pool>*>(server + 0x48)));
            material_layer_copy(l, s->layers[i].get(), map);
            d->layers[i] = l;
        }
    } else {
        for (s32 i = 0; i < layers; ++i) d->layers[i] = s->layers[i].get();
    }
    d->_43 = s->_43;
}

// @gow1 001e1800  the instance's slot handed back to its cache (the slot id pushed back on the free list),
// the object pointed at its material table again
void material_instance_release(void* buf, void* obj) {
    auto* b = static_cast<u8*>(buf);
    auto* o = static_cast<u8*>(obj);
    const s32 idx = *reinterpret_cast<be<s32>*>(b + 0x20);
    if (idx < 0) return;
    engine::ObjClass* mat = g_006cffd0[8];
    engine::ObjHdr* first = *reinterpret_cast<bep<engine::ObjHdr>*>((*reinterpret_cast<bep<u8>*>(b + 0x10)).get());
    auto* server = static_cast<u8*>(mat->vt->slot_50(mat, first));
    be<u32> key = u32(*reinterpret_cast<be<u32>*>(o + 0x1c));
    auto* cache = static_cast<MatCache*>(engine::skipmap_find(reinterpret_cast<engine::SkipMap*>(server + 0x5c), &key));
    const s32 cur = s32(cache->next) - 1;
    cache->next = cur;
    cache->ids.get()[cur] = idx;
    *reinterpret_cast<be<u32>*>(b + 0xc) = 0u;
    *reinterpret_cast<be<u32>*>(b + 0x10) = 0u;
    const u32 table = *reinterpret_cast<be<u32>*>(b);
    *reinterpret_cast<be<u32>*>(b + 4) = 0u;
    *reinterpret_cast<be<u32>*>(o + 0xd0) = table;
    engine::c13_part_init_class8(static_cast<engine::C13Part*>(obj));
    *reinterpret_cast<be<s32>*>(b + 0x20) = -1;
}

// @gow1 001e18fc
void material_instance_fill(void* buf, void* obj, u32 n) {
    auto* b = static_cast<u8*>(buf);
    auto* o = static_cast<u8*>(obj);
    if (*reinterpret_cast<be<s32>*>(b + 0x20) != -1) return;

    u8* table = (*reinterpret_cast<bep<u8>*>(o + 0xd0)).get();
    const engine::ObjDef* def = *reinterpret_cast<bep<engine::ObjDef>*>(o + 0x1c);
    engine::ObjClass* mat = g_006cffd0[8];
    // table is the object's class 8 HeapArray (+4 count, +8 data): the materials are its data words
    // (fix 2026-11-15: this read +8 itself as the first material)
    auto* mats = table ? reinterpret_cast<bep<Material>*>((*reinterpret_cast<bep<u8>*>(table + 8)).get()) : nullptr;
    Material* first = mats ? mats[0].get() : nullptr;
    auto* server = static_cast<u8*>(mat->vt->slot_50(mat, reinterpret_cast<engine::ObjHdr*>(first)));
    auto* map = reinterpret_cast<engine::SkipMap*>(server + 0x5c);
    *reinterpret_cast<bep<u8>*>(b) = table;

    be<u32> key = addr_of(def);
    auto* cache = static_cast<MatCache*>(engine::skipmap_find(map, &key));
    bool hit = true;
    const s32 count = table ? s32(*reinterpret_cast<be<s32>*>(table + 4)) : 0;
    if (!cache) {
        mem::heap_push(*reinterpret_cast<bep<mem::Heap>*>(*reinterpret_cast<bep<u8>*>(server + 0x44) + 0x74));
        ListHead tmp;
        tmp.next = &tmp;
        tmp.prev = &tmp;
        u32 copies = 0;
        u32 pixels = 0;
        for (s32 i = 0; i < count; ++i) {
            Material* m = mats[i];
            const s16 layers = m ? s16(m->layer_count) : 0;
            for (s32 li = 0; li < layers; ++li) {
                u8* gpu = layer_gpu(m->layers[li].get());
                if (!gpu || dlist_find(&tmp, gpu)) continue;
                copies += 1;
                pixels += u32(*reinterpret_cast<be<u16>*>(gpu + 0x14)) * u32(*reinterpret_cast<be<u16>*>(gpu + 0x1a));
                dlist_push_front(reinterpret_cast<engine::DList*>(&tmp), gpu);
            }
        }
        const u32 extra = n * (pixels * 8 + (copies << 5));
        cache = static_cast<MatCache*>(engine::mat_table_cache_new(map, def, reinterpret_cast<engine::HeapArray*>(table), n, 0xb, (n * 8 + 0x10 + extra) & ~7u));
        const s32 slots = s32(cache->slots);
        const s32 stride = s32(cache->stride);
        auto* lists = reinterpret_cast<u8*>(cache) + u32(slots) * 4u * u32(stride) + 0x18;
        u32 at = (addr_of(lists) + u32(slots) * 8 + 0xf) & ~0xfu;
        u32 used = 0;
        for (s32 s = 0; s < slots; ++s) {
            auto* head = reinterpret_cast<ListHead*>(lists + u32(s) * 8);
            head->next = head;
            head->prev = head;
            for (s32 i = 0; i < count; ++i) {
                Material* m = mats[i];
                const s16 layers = m ? s16(m->layer_count) : 0;
                for (s32 li = 0; li < layers; ++li) {
                    u8* gpu = layer_gpu(m->layers[li].get());
                    if (!gpu || dlist_find(head, gpu)) continue;
                    u8* dst = ptr<u8>(at + used);
                    gpu_duplicate(gpu, dst);
                    used += gpu_copy_bytes(gpu) * 2;
                    dlist_push_front(reinterpret_cast<engine::DList*>(head), gpu);
                }
            }
        }
        mem::heap_pop();
        dlist_free(reinterpret_cast<engine::DList*>(&tmp));
        hit = false;
    }
    if (!cache) return;
    const s32 cur = s32(cache->next);
    if (s32(cache->end) == cur) return;
    const s32 idx = s32(cache->ids.get()[cur]);
    cache->next = cur + 1;
    if (idx < 0) return;
    const s32 stride = s32(cache->stride);
    *reinterpret_cast<be<s32>*>(b + 0x20) = idx;
    *reinterpret_cast<be<s32>*>(b + 0xc) = stride;
    *reinterpret_cast<bep<u8>*>(b + 0x10) = reinterpret_cast<u8*>(cache) + u32(stride) * 4u * u32(idx) + 0x18;
    *reinterpret_cast<bep<u8>*>(o + 0xd0) = b + 8;
    engine::c13_part_init_class8(static_cast<engine::C13Part*>(obj));
    auto* list = reinterpret_cast<engine::DList*>(reinterpret_cast<u8*>(cache) + 0x18 +
                                                 u32(s32(cache->slots)) * 4u * u32(stride) + u32(idx) * 8);
    *reinterpret_cast<bep<engine::DList>*>(b + 4) = list;
    if (hit) {
        for (engine::DList* node = list->next; node != list; node = node->next) {
            auto* gpu = static_cast<u8*>(node->value.get());
            u8* dst = *reinterpret_cast<bep<u8>*>(gpu + 0x38);
            // guard 2026-11-17 (open): the PS3 reads the copy's source (+0x54) unchecked; the first
            // Aegean soldier's layers reach here uncloned (+0x54 null), so those are left as they are
            if (!u32(*reinterpret_cast<be<u32>*>(gpu + 0x54))) {
                static bool said = false;
                if (!said) gowc::log("material_instance_fill: layer gpu %08x without a source (+0x54), not copied\n", addr_of(gpu));
                said = true;
                continue;
            }
            u8* src = *reinterpret_cast<bep<u8>*>(*reinterpret_cast<bep<u8>*>(gpu + 0x54) + 0x38);
            const u32 bytes = gpu_copy_bytes(gpu);
            std::memcpy(dst, src, bytes);
            std::memcpy(dst + bytes, src, bytes);
        }
    }
}

// @gow1 001e2b84  layer buffer pair k (_98[2k], _98[2k+1]): two copies of the GS state template's words
// (gs[0] qwords from +0x18; the bare template unless the layer has flag 0x80), from the object's level heap
void material_alloc_layer_buffers(engine::ObjHdr* o, u32 k, MaterialLayer* l) {
    const u32 tmpl = (u64(l->flags) & 0x80) ? u32(g_006a20c8) : u32(g_006a20cc);
    engine::ObjClass* c8 = g_006cffd0[8];
    auto* level = static_cast<u8*>(c8->vt->slot_50(c8, o));
    const u32 owner = *reinterpret_cast<be<u32>*>(level + 0x44);
    mem::Heap* heap = owner ? (*ptr<bep<mem::Heap>>(owner + 0x74)).get() : mem::g_root_heap.get();
    const u32 n = l->gs[0];
    auto* buf = static_cast<u8*>(mem::heap_alloc(heap, n << 5, 0x10));
    l->_98[k * 2] = addr_of(buf);
    l->_98[k * 2 + 1] = addr_of(buf + n * 0x10);
    std::memcpy(ptr<void>(u32(l->_98[k * 2])), ptr<void>(tmpl + 0x18), n << 4);
    std::memcpy(ptr<void>(u32(l->_98[k * 2 + 1])), ptr<void>(tmpl + 0x18), n << 4);
}

// @gow1 001e21dc @gow2-twin 002daf10  (empty)
void material_nop_1e21dc() {}
// @gow1 001e272c @gow2-twin 002db744  (empty; called from 0x38ba0c)
void material_nop_1e272c() {}

namespace {
// the GS register shadow of the packet arena in use (the marks stack's top: arena + 0x18): last values,
// pending values and dirty bits per register
struct GsShadow {
    be<s64> last[99];     // 0x000
    be<u64> regs[99];     // 0x318
    be<u64> dirty[2];     // 0x630
};
static_assert(sizeof(GsShadow) == 0x640);
extern "C" gowc::u8 g_0069e1b4[0x14];   // the marks stack (vif_packet.h)
GsShadow* gs_shadow() {
    const s32 n = *reinterpret_cast<be<s32>*>(g_0069e1b4 + 0x10);
    return ptr<GsShadow>(u32(reinterpret_cast<be<u32>*>(g_0069e1b4)[n]));
}
void gs_set(GsShadow* g, u32 reg, u64 v) {
    g->dirty[reg >> 6] = u64(g->dirty[reg >> 6]) | (1ull << (reg & 0x3f));
    g->regs[reg] = v;
}
}  // namespace

extern "C" {
}

// @gow1 001e2730  a layer's GS state for context ctx (0/1): TEXA with alpha a, ZBUF (no depth write when
// flag 0x80000, forced when a is not 0x80 or flags 0x60000), ALPHA from the flags' byte 3 with FIX a, TEST
// (alpha test when flag 0x80) and RGBAQ (r, g, b, a, Q = 1)
void material_gs_state(u32 ctx, u32 r, u32 g, u32 b, u32 a, u64 flags) {
    GsShadow* gs = gs_shadow();
    gs->regs[0x3b] = u64(a) | 0x8000 | (u64(a) << 32);   // TEXA
    gs->dirty[0] = u64(gs->dirty[0]) | (1ull << 0x3b);
    if (a != 0x80 || (flags & 0x60000)) flags |= 0x80000;
    gs_set(gs, 0x4e + ctx, u64(u32(g_video.offsets[1])) | (u64(u32(g_video.color_fmt)) << 24) | (((flags >> 19) & 1) << 32));   // ZBUF
    gs_set(gs, 0x42 + ctx, (u64(a) << 32) | ((flags >> 24) & 0xff));   // ALPHA
    gs_set(gs, 0x47 + ctx, (flags & 0x80) ? 0x5360bull : 0x50000ull);   // TEST
    gs->dirty[0] = u64(gs->dirty[0]) | 2;
    gs->regs[1] = (u64(a) << 24) | u64(u32(r)) | (u64(u32(g)) << 8) | (u64(u32(b)) << 16) |
                  0x3f80000000000000ull;   // RGBAQ
}

// @gow1 001e21e0  each layer's two buffers (_98[0] and _98[2]) freed, then linked / _4c / _50 cleared
void material_free_layer_buffers(Material* m) {
    for (s32 i = 0; i < s32(m->layer_count); ++i) {
        MaterialLayer* l = m->layers[i].get();
        for (u32 k = 0; k < 2; ++k) {
            be<u32>& b = l->_98[k * 2];
            if (u32 p = b) mem::free(ptr<void>(p));
            b = 0;
        }
    }
    m->_50 = 0;
    m->linked = nullptr;
    m->_4c = 0;
}

}  // namespace gowc::render
