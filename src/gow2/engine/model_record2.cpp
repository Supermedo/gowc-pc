// SuperMedo God of War Collection PC - decompiled GOW2: class 15 records from a level file (models, "MDL_...";
// GOW1: src/gow1/engine/model_record.cpp model_record_load 0x191ce8, model_data.cpp). The payload's kind (low 12
// bits of its first u16) picks what it becomes, as in GOW1:
//   1  model data kept as it is (in place or copied), byte order fixed and set up
//   3  an object built by render::game_model_load on the BP heap, registered under the record's name
//   else  a model description (0xb8 bytes in GOW2, 0xa8 in GOW1) made from the payload's header
// GOW2's model data has a 0x18-byte header with u16 counts (GOW1: 0x50 bytes, u32 counts):
//   +0x04 u32 size, +0x08 u16 groups, +0x0a u16 entries, +0x0c/+0x0e/+0x10 u16, +0x12 u16 words, +0x14 u16;
//   +0x18 the group offsets, then the 0x14-byte entries, then the words.
// A track has a u16 channel count at +4 and u16 flags at +6 (GOW1: u32 +4 / +8), its channel offsets at +8.
// The keyed channel types are 0x18 and 0x0e (GOW1 0x1d and 0x0e).
#include <cstring>
#include <initializer_list>
#include <utility>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model_data.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/model_file.h"
#include "gow1/render/video.h"
#include "sdk/libc.h"

namespace gowc::engine {

extern const HeapArrayVt g_model_data_array_vt;     // 0x5167f0 (src/engine/engine/heap_arrays.cpp)
extern const HeapArrayVt g_model_data_array_vt_b;   // 0x516828
void model_obj_free(void* obj);                     // 0x287580 (heap_arrays.cpp)
void model_instance_free(render::GameModelInstance* inst);

namespace {

u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
u16 half(const u8* p, u32 off) { return *reinterpret_cast<const be<u16>*>(p + off); }
void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap64(u8* p) {
    for (u32 i = 0; i < 4; ++i) std::swap(p[i], p[7 - i]);
}
void swap32s(u8* p, u32 count) {
    for (u32 i = 0; i < count; ++i) swap32(p + i * 4);
}

// the model description (0xb8 bytes). Records loaded while it is the open level are linked in its ring.
struct LinkRing2 {
    bep<LinkRing2> next, prev;
    bep<void> item;
};
struct ModelDesc2 {
    be<u32> id;               // 0x00 0x2000f
    bep<LinkRing2> ring;      // 0x04
    be<u32> _08[4];           // 0x08 payload +0x38..+0x44
    HeapArray class8;         // 0x18 room for payload +0x14 words
    HeapArray model_data;     // 0x30 payload +0x18
    HeapArray model_data_b;   // 0x48 payload +0x50 (GOW1 class 4 array)
    be<u32> _60;              // 0x60 payload +0x20
    be<u32> _64;              // 0x64
    be<u64> _68;              // 0x68 payload +0x28
    be<u64> _70;              // 0x70 payload +0x30
    be<u32> _78;              // 0x78 payload +0x24
    be<f32> _7c[3];           // 0x7c payload +0x08
    be<u32> _88;              // 0x88 payload +0x54
    be<u32> _8c;              // 0x8c
    be<u32> _90;              // 0x90 payload +0x48
    char name[0x18];          // 0x94 the record's name
    be<u32> max_groups;       // 0xac the most groups in one model data
    be<u32> max_tracks;       // 0xb0 the most tracks in one group
    bep<render::GameModelInstance> instance;   // 0xb4 of the kind 3 model named "~MD" + the name from its 4th char
};
GOWC_OFFSET(ModelDesc2, class8, 0x18);
GOWC_OFFSET(ModelDesc2, name, 0x94);
GOWC_OFFSET(ModelDesc2, max_groups, 0xac);
GOWC_SIZE(ModelDesc2, 0xb8);

// what a level calls when it goes: fn(arg); kept in the world level's ring at +0xa4 (GOW1 +0x7c)
struct LevelCallback2 {
    bfn<void(void*)> fn;
    bep<void> arg;
};
struct LevelCallbackNode2 {
    bep<LevelCallbackNode2> next, prev;
    bep<LevelCallback2> cb;
};

// appends fn(arg) to the current world level's callbacks (inlined in model_record_load2)
void level_add_callback2(void (*fn)(void*), void* arg) {
    ObjClass* w = world_class();
    auto* head = ptr<LevelCallbackNode2>(w->vt->slot_48(w) + 0xa4);
    auto* cb = static_cast<LevelCallback2*>(mem::alloc(8));
    cb->arg = arg;
    cb->fn = fn;
    auto* n = static_cast<LevelCallbackNode2*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->prev = nullptr;
    n->cb = cb;
    n->next = head;
    LevelCallbackNode2* last = head->prev.get();
    head->prev = n;
    n->prev = last;
    last->next = n;
}

}  // namespace

// @gow2 002ddd84  GOW1 model_payload_swap 0x1e5210: a description payload's header to native byte order
void model_payload_swap2(u8* p) {
    swap64(p + 0x30);
    swap64(p + 0x28);
    for (u32 off : {0x08u, 0x0cu, 0x10u, 0x14u, 0x18u, 0x1cu, 0x24u, 0x20u, 0x38u, 0x3cu, 0x40u, 0x44u, 0x48u, 0x4cu,
                    0x50u, 0x54u})
        swap32(p + off);
}

// @gow2 002dd7f8  GOW1 model_data_swap 0x1e4b04: to_native 1 from the file's byte order (each count swapped
// before it is used), 0 back
void model_data_swap2(u8* d, s32 to_native) {
    swap32(d + 0x04);
    swap16(d + 0x0c);
    swap16(d + 0x0e);
    swap16(d + 0x10);
    swap16(d + 0x14);
    u8* offsets = d + 0x18;
    if (to_native) {
        swap16(d + 0x08);
        swap32s(offsets, half(d, 0x08));
        swap16(d + 0x0a);
        u8* entries = offsets + half(d, 0x08) * 4;
        for (s32 i = 0; i < s32(half(d, 0x0a)); ++i) model_data_entry_swap(entries + i * 0x14);
        swap16(d + 0x12);
        swap32s(entries + half(d, 0x0a) * 0x14, half(d, 0x12));
        return;
    }
    u8* entries = offsets + half(d, 0x08) * 4;
    swap32s(entries + half(d, 0x0a) * 0x14, half(d, 0x12));
    swap16(d + 0x12);
    for (s32 i = 0; i < s32(half(d, 0x0a)); ++i) model_data_entry_swap(entries + i * 0x14);
    swap16(d + 0x0a);
    swap32s(offsets, half(d, 0x08));
    swap16(d + 0x08);
}

// @gow2 002dd4a0  GOW1 model_track_swap 0x1e479c: u32, u16 channel count n, u16 flags, n channel offsets, n more
// words, and with flag bit 0 n 16-byte records
void model_track_swap2(u8* t, s32 to_native) {
    const auto swap_records = [t]() {
        u8* records = t + 8 + half(t, 4) * 8;
        for (s32 i = 0; i < s32(half(t, 4)); ++i) swap32s(records + i * 0x10, 4);
    };
    swap32(t);
    if (to_native) {
        swap16(t + 6);
        swap16(t + 4);
        swap32s(t + 8, half(t, 4));
        if (half(t, 6) & 1) swap_records();
        return;
    }
    if (half(t, 6) & 1) swap_records();
    swap16(t + 6);
    swap32s(t + 8, half(t, 4));
    swap16(t + 4);
}

// @gow2 002989cc  a channel key (16 bytes, four words)
void model_key_swap2(u8* k) { swap32s(k, 4); }

// @gow2 00298a78  a keyed channel's rest (GOW1 inlined it in model_data_setup): u32 +0x10, u32 +0x14, u16 +0x1c,
// u16 +0x1e, then its keys
void model_channel_keys_swap2(u8* c) {
    swap32(c + 0x10);
    swap32(c + 0x14);
    swap16(c + 0x1c);
    swap16(c + 0x1e);
    const u32 n = u32(c[0x18]) * word(c, 0x0c) * word(c, 0x04);
    for (u32 i = 0; i < n; ++i) model_key_swap2(c + 0x20 + i * 0x10);
}

// @gow2 00286024  GOW1 model_data_setup 0x18fcdc: the groups, tracks and channels of swapped data to the PS3's
// byte order, the key offsets made pointers
void model_data_setup2(u8* d) {
    const u32 groups = half(d, 0x08);
    for (u32 i = 0; i < groups; ++i) {
        u8* g = d + word(d, 0x18 + i * 4);
        model_group_swap(g, 1);
        const u32 tracks = half(g, 2);
        for (u32 j = 0; j < tracks; ++j) {
            u8* t = g + word(g, 4 + j * 4);
            model_track_swap2(t, 1);
            const u32 channels = half(t, 4);
            for (u32 k = 0; k < channels; ++k) {
                u8* c = t + word(t, 8 + k * 4);
                swap32(c + 0x04);
                swap16(c + 0x08);
                swap16(c + 0x0a);
                swap32(c + 0x0c);
                swap32(c);
                const u32 type = word(c, 0) & 0xffff;
                if (type != 0x18 && type != 0x0e) continue;
                model_channel_keys_swap2(c);
                u8* keys = c + 0x20;
                const u32 per_set = word(c, 0x04);
                const u32 sets = u32(c[0x18]) * word(c, 0x0c);
                for (u32 s = 0; s < sets; ++s) {
                    for (u32 m = 0; m < per_set; ++m) {
                        auto* p = reinterpret_cast<be<u32>*>(keys + m * 0x10 + 4);
                        *p = u32(*p) + addr_of(c);
                    }
                    keys += per_set * 0x10;
                }
            }
        }
    }
}

// @gow2 00285584 @gow2 00284a24  the model description's constructor (GOW1 inlined it in model_record_load)
void model_desc_construct2(ModelDesc2* d, const u8* p) {
    auto* ring = static_cast<LinkRing2*>(mem::pool_alloc(link_pool()));
    ring->prev = ring;
    ring->next = ring;
    ring->item = link_pool();
    d->id = 0x2000f;
    d->ring = ring;
    heap_array_init(&d->class8, &g_class8_array_vt, word(p, 0x14));
    heap_array_init(&d->model_data, &g_model_data_array_vt, word(p, 0x18));
    heap_array_init(&d->model_data_b, &g_model_data_array_vt_b, word(p, 0x50));
    d->_68 = 0;
    d->_70 = ~u64(0);
    d->_60 = word(p, 0x20);
    d->_68 = u64(*reinterpret_cast<const be<u64>*>(p + 0x28));
    d->_70 = u64(*reinterpret_cast<const be<u64>*>(p + 0x30));
    d->_78 = word(p, 0x24);
    for (u32 i = 0; i < 3; ++i) d->_7c[i] = f32(reinterpret_cast<const be<f32>*>(p + 8)[i]);
    d->_88 = word(p, 0x54);
    d->_08[2] = word(p, 0x40);
    d->_08[3] = word(p, 0x44);
    d->_08[1] = word(p, 0x3c);
    d->_08[0] = word(p, 0x38);
    d->_90 = word(p, 0x48);
    d->instance = nullptr;
}

// @gow2 0028300c  GOW1 model_desc_release 0x18dad4: a description's instance freed
void model_desc_release2(ModelDesc2* d) {
    model_instance_free(d->instance.get());
    d->instance = nullptr;
}
// @gow2 002875a4  GOW1 model_desc_free 0x19132c (a level callback)
void model_desc_free2(void* desc) { model_desc_release2(static_cast<ModelDesc2*>(desc)); }

// @gow2 00287f60  slot 0x28 of class 15's levels (GOW1 model_record_load 0x191ce8)
ObjHdr* model_record_load2(ObjClass*, RecordHeader* rec, u8* data) {
    const u32 kind = (u32(*reinterpret_cast<be<u32>*>(data)) >> 16) & 0xfff;
    if (kind == 3) {
        mem::heap_push(mem::g_heaps.bp.get());
        const u32 obj = render::game_model_load(data + 4, s32(u32(rec->size)));
        mem::heap_pop();
        if (frame_has(current_frame(), rec->name)) frame_set(current_frame(), rec->name, obj);
        else frame_register(current_frame(), rec->name, obj);
        level_add_callback2(model_obj_free, ptr<void>(obj));
        if (u16(rec->flags) & kRecordOwnBuffer) rec->flags = u16(rec->flags) | kRecordHeld;
        return nullptr;
    }
    if (kind == 1) {
        model_data_swap2(data, 1);
        u8* obj;
        if (u16(rec->flags) & kRecordOwnBuffer) {
            rec->flags = u16(rec->flags) | 0x5000;   // kRecordKeep | kRecordHeld
            obj = data;
        } else {
            const u32 size = word(data, 4);
            obj = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
            std::memcpy(obj, data, word(data, 4));
        }
        model_data_setup2(obj);
        return reinterpret_cast<ObjHdr*>(obj);
    }

    model_payload_swap2(data);
    auto* d = static_cast<ModelDesc2*>(mem::alloc(sizeof(ModelDesc2)));
    model_desc_construct2(d, data);
    std::strcpy(d->name, rec->name);
    level_add_callback2(model_desc_free2, d);
    return reinterpret_cast<ObjHdr*>(d);
}

// @gow2 002831b8  GOW1 model_desc_finish 0x18dba4: when its level ends, the records linked in the description's
// ring sorted by class into its three arrays, its "~MD" model's instance made, the most groups / tracks noted
void model_desc_finish2(ModelDesc2* d) {
    LinkRing2* ring = d->ring.get();
    for (LinkRing2* n = ring->next.get(); n != ring; n = n->next.get()) {
        auto* o = static_cast<ObjHdr*>(n->item.get());
        switch (s16(half(reinterpret_cast<const u8*>(o), 2))) {
        case 8: heap_array_push(&d->class8, addr_of(o)); break;
        case 15:
            heap_array_push(&d->model_data, addr_of(o));
            d->_60 = u32(d->_60) | u32((half(reinterpret_cast<const u8*>(o), 0x0c) >> 2) & 1) << 8;
            break;
        case 4: heap_array_push(&d->model_data_b, addr_of(o)); break;
        }
    }
    d->_8c = 0;

    char name[0x28] = {};
    std::strcpy(name, d->name);
    name[0] = '~';
    name[1] = 'M';
    name[2] = 'D';
    if (frame_has(current_frame(), name)) {
        auto* model = ptr<render::GameModel>(frame_get(current_frame(), name));
        mem::heap_push(mem::g_heaps.bp.get());
        d->instance = render::game_model_instance_new(model);
        mem::heap_pop();
    }

    if (LinkRing2* r = d->ring.get()) {
        set_link_pool(static_cast<mem::Pool*>(r->item.get()));
        for (LinkRing2* n = r->next.get(); n != r;) {
            LinkRing2* next = n->next.get();
            link_free(n);
            n = next;
        }
        r->prev = r;
        r->next = r;
        mem::pool_free(link_pool(), r);
    }
    d->ring = nullptr;

    d->max_tracks = 0;
    d->max_groups = 0;
    for (u32 i = 0; i < u32(d->model_data.count); ++i) {
        const u8* m = ptr<u8>(word(d->model_data.data.get(), i * 4));
        if (u32(d->max_groups) < half(m, 0x08)) d->max_groups = half(m, 0x08);
        for (u32 j = 0; j < half(m, 0x08); ++j) {
            const u32 tracks = half(m + word(m, 0x18 + j * 4), 2);
            if (u32(d->max_tracks) < tracks) d->max_tracks = tracks;
        }
    }
}

}  // namespace gowc::engine
namespace gowc::render {
struct ModelDrawState;
ModelDrawState* model_draw_state_new2(GameModelInstance* inst, s32 first, s32 end, u32 slots);   // 0x182254 (render/model_instance2.cpp)
void model_draw_state_free(ModelDrawState* st);   // 0x1813dc (shared, GOW1 0x21f9e4)
}  // namespace gowc::render
namespace gowc::engine {
struct C13Part;
void c13_part_base(C13Part* o, const ObjDef* def, void* class8);   // shared (c13_record.cpp)
void c13_part_mask(C13Part* o, u32 bits);                         // GOW2 0x27c298 (c13_record.cpp)
extern const HeapArrayVt g_model_data_array_base_vt;   // 0x516808 (heap_arrays.cpp)
extern const HeapArrayVt g_model_data_array_root_vt;   // 0x516818
}  // namespace gowc::engine
namespace gowc::engine {
void c13_part_set_layer_mode2(u8* o, s32 mode);   // 0x27c3e4 (trail2.cpp): the class 8 objects' layers get a draw mode

// GOW1 c13_part_init_class8 0x1871e0: a class 8 object is "global" by its byte +0x42 (GOW1 word +0x5c), its layer
// count is the s8 at +0x40 and the layers are at +0x54 (GOW1 s16 +0x40, +0x64)
// @gow2 0027c6d4
void c13_part_init_class8_2(u8* o) {
    auto& bits_c0 = *reinterpret_cast<be<u64>*>(o + 0xc0);
    auto& bits_c8 = *reinterpret_cast<be<u64>*>(o + 0xc8);
    if (u32(u64(bits_c0)) & 0x1800) return;
    auto* arr = ptr<HeapArray>(word(o, 0xd0));
    const s32 n = s32(u32(arr->count));
    if (n == 0) return;
    const auto ones = [](u8* p) {
        auto* v = reinterpret_cast<be<f32>*>(p);
        v[3] = 1.0f;
        v[0] = 1.0f;
        v[1] = 1.0f;
        v[2] = 1.0f;
    };
    s32 i = 0;
    do {
        arr = ptr<HeapArray>(word(o, 0xd0));
        u8* e = ptr<u8>(word(arr->data.get(), u32(i) * 4));
        if (e[0x42] != 0) {
            bits_c0 = u64(bits_c0) | 0x1000;
            bits_c8 = u64(bits_c8) & ~u64(0x1000);
        } else {
            ones(e + 0x10);
            for (s32 j = 0; j < s8(e[0x40]); ++j) {
                u8* layer = ptr<u8>(word(e, 0x54 + u32(j) * 4));
                ones(layer + 0x14);
                ones(ptr<u8>(word(layer, 0x10)));
            }
        }
        ++i;
    } while (n != i);
}

// GOW1 model_obj_construct 0x18e4c0 for GOW2's 0x158-byte model object: the per-data slots start at +0x128 (GOW1
// +0x124) and take the 16 bytes at data + (u16 +0xa * 5 + u16 +8) * 4 + 8; the scale words +0xf8..+0x104 start at 0.
// The MDL_Athn01E test is gone; instead some models are named: the flyers (MDL_icarus..., pegasus, grifin..) set
// +0x120, an elevator / crank in its level sets +0x124, bog20's temple push blocks change their layers' draw mode,
// pega45's snow models (table 0x5107b8) mark their class 8 objects (+0x48), and MDL_HUD sets +0x150.
// @gow2 00283ac0 @gow2 00284d5c
// @lib gow2 00372984 strcmp
// @lib gow2 00373190 stricmp
// @lib gow2 00372d28 strncmp
// @lib gow2 0036d884 strlen
// @lib gow2 0036b3a4 memmove
void model_obj_construct2(u8* o, ModelDesc2* d) {
    auto* part = reinterpret_cast<C13Part*>(o);
    c13_part_base(part, reinterpret_cast<const ObjDef*>(d), &d->class8);

    auto* arr = reinterpret_cast<HeapArray*>(o + 0xe0);
    mem::Heap* h = mem::heap_current();
    arr->count = 0;
    arr->vt = &g_model_data_array_root_vt;
    arr->heap = h;
    arr->vt = &g_model_data_array_base_vt;
    arr->data = nullptr;
    const u32 n = d->model_data.count;
    arr->count = n;
    mem::Heap* cur = mem::heap_current();
    if (cur) mem::heap_set_current(arr->heap ? arr->heap.get() : mem::g_root_heap.get());
    void* data = n ? mem::alloc(n << 2) : nullptr;
    if (cur) mem::heap_set_current(cur);
    arr->data = static_cast<u8*>(data);
    std::memmove(data, d->model_data.data.get(), u32(arr->count) << 2);
    arr->vt = &g_model_data_array_vt;
    arr->grow_by = u32(d->model_data.grow_by);
    arr->capacity = u32(d->model_data.capacity);
    const auto w = [o](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(o + off); };
    w(0x11c) = 0;
    w(0x150) = 0;
    w(0x120) = 0;
    w(0x124) = 0;
    for (u32 i = 0; i < u32(arr->count); ++i) {
        u8* m = ptr<u8>(word(arr->data.get(), i * 4));
        if (half(m, 0xc) & 0x10) continue;
        const u8* src = m + (u32(half(m, 0xa)) * 5 + half(m, 8)) * 4;
        const u32 dst = 0x128 + i * 0x14;
        for (u32 k = 1; k <= 4; ++k) w(dst + k * 4) = word(src, 4 + k * 4);
    }

    // the instance being built: the top of the instance set's construction stack
    u8* set = reinterpret_cast<u8*>(class_by_type(1));
    u8* in = ptr<u8>(word(set, 0xd8 + u32(s32(s8(set[0x118]))) * 4));
    *reinterpret_cast<be<s16>*>(o + 0x118) = -1;
    *reinterpret_cast<be<s16>*>(o + 0x11a) = -1;
    for (u32 off : {0xf8u, 0x104u, 0xfcu, 0x100u}) *reinterpret_cast<be<f32>*>(o + off) = 0.0f;
    w(0x108) = 0;
    reinterpret_cast<Node*>(o)->joint = -2;
    node_touch(reinterpret_cast<Node*>(o));

    const char* name = d->name;
    for (const char* fly : {"MDL_icarusWings", "MDL_pegasus", "MDL_icarus", "MDL_aoicarus", "MDL_grifin00",
                            "MDL_grifin01", "MDL_grifin02", "MDL_grifin10"}) {
        if (std::strcmp(name, fly) == 0) {
            w(0x120) = 1;
            break;
        }
    }
    const char* level = "[Unknown]";
    if (in) {
        ObjClass* c = class_by_type(1);
        auto* r = static_cast<u8*>(c->vt->slot_50(c, reinterpret_cast<ObjHdr*>(in)));
        if (word(r, 0x88)) level = reinterpret_cast<const char*>(ptr<u8>(word(ptr<u8>(word(r, 0x88)), 0x34)) + 0x34);
    }
    const auto is_level = [level](const char* l) { return sdk::stricmp(level, l) == 0; };
    if (is_level("WAD_bog75") && std::strcmp(name, "MDL_elevatorS1") == 0) {
        w(0x124) = 1;
    } else if (is_level("WAD_bog20")) {
        if (std::strcmp(name, "MDL_templePushMeUno") == 0 || std::strcmp(name, "MDL_templePushMeDos") == 0)
            c13_part_set_layer_mode2(o, 3);
    } else if (is_level("WAD_pal55")) {
        if (std::strcmp(name, "MDL_loadElevator") == 0) w(0x124) = 1;
    } else if (is_level("WAD_pal95")) {
        if (std::strcmp(name, "MDL_CrankSpinRoom") == 0) w(0x124) = 1;
    } else if (is_level("WAD_pega45") && std::strlen(name) > 4) {
        static const char* const k_snow[13] = {"MDL_SNW1", "MDL_SNW2", "MDL_SNW3",      "MDL_SNW3A", "MDL_SNW4",
                                               "MDL_SNW5", "MDL_SNW6", "MDL_SNW6A",     "MDL_SNW7",  "MDL_SNW7BPlay",
                                               "MDL_SNW8", "MDL_SNW9", "MDL_SNW10"};   // 0x5107b8
        for (const char* sn : k_snow) {
            if (std::strcmp(name + 4, sn + 4) != 0) continue;
            auto* c8 = ptr<HeapArray>(word(o, 0xd0));
            for (u32 i = 0; i < u32(c8->count); ++i)
                *reinterpret_cast<be<u32>*>(ptr<u8>(word(c8->data.get(), i * 4)) + 0x48) = 1;
            break;
        }
    }
    if (name[4] == 'H' && std::strncmp(name, "MDL_HUD", 7) == 0) w(0x150) = 1;

    w(0x114) = u32(d->_60);
    *reinterpret_cast<be<u64>*>(o + 0xc8) = u64(d->_70);
    *reinterpret_cast<be<u64>*>(o + 0xc0) = u64(d->_68);
    *reinterpret_cast<be<f32>*>(o + 0x10c) = f32(d->_7c[0]);
    if (u32(d->_60) & 0x20) w(0xd4) = u32(d->_78);
    c13_part_mask(part, w(0xd8));
    c13_part_init_class8_2(o);
    auto& iflags = *reinterpret_cast<be<u16>*>(in + 0xf0);   // (the game has no null test here)
    if (u32(d->_60) & 0x100) iflags = u16(iflags | 2);

    // the instance's mesh mask (+0xf8, one bit per model data): data flagged 1 start hidden
    *reinterpret_cast<be<s32>*>(in + 0xf8) = -1;
    for (u32 i = 0; i < u32(arr->count); ++i) {
        u8* m = ptr<u8>(word(arr->data.get(), i * 4));
        if (half(m, 0xc) & 1) {
            auto& bits = *reinterpret_cast<be<u32>*>(in + 0xf8 + (i >> 5) * 4);
            bits = u32(bits) & ~(1u << (i & 31));
        }
    }

    mem::heap_push(mem::g_heaps.bp.get());
    u32 extra = 0;
    s32 frames = 1;
    const u8* idef = ptr<u8>(word(in, 0x1c));
    const u32 type = (word(idef, 0) >> 16) & 0xfff;
    if (type == 2 || type == 3) {
        extra = half(idef, 0x66);
        frames = s32(extra) + 1;
    }
    u32 per = 1;
    if (u32(arr->count) != 0) {
        u8* m0 = ptr<u8>(word(arr->data.get(), 0));
        if (m0 && half(m0, 8) != 0) per = half(m0, word(m0, 0x18));
    }
    void* st = render::model_draw_state_new2(d->instance.get(), s32(extra * per), s32(per) * frames,
                                             u32(ptr<HeapArray>(word(o, 0xd0))->count));
    w(0xdc) = addr_of(st);
    mem::heap_pop();
}

// @gow2 00425078  the alloc slot of class 15 (GOW1 model_obj_alloc 0x38c9b4): 0x158 bytes
ObjHdr* model_obj_alloc2(ObjClass*, const ObjDef* def) {
    auto* o = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x158, 0x10));
    model_obj_construct2(o, reinterpret_cast<ModelDesc2*>(const_cast<ObjDef*>(def)));
    return reinterpret_cast<ObjHdr*>(o);
}


}  // namespace gowc::engine
namespace gowc::game { void model_obj_material_drop2(u8* mo); }   // 0x282e9c (src/gow2/game/creature2.cpp)
namespace gowc::engine {

// @gow2 002848b4 @gow2 0028496c  a model object's destructor (GOW1 model_obj_destruct 0x18efbc, the same code over
// GOW2's material drop): its material instance dropped, its private copy of model data 1 freed (+0x114 & 0x20000),
// its draw state, its parts array (+0xe0; vtables 0x5167f0, 0x516808, 0x516818 written on the way), then off its instance
void model_obj_destruct2(u8* o) {
    game::model_obj_material_drop2(o);
    auto* parts = reinterpret_cast<HeapArray*>(o + 0xe0);
    if (word(o, 0x114) & 0x20000) mem::free(ptr<void>(word(parts->data.get(), 4)));
    render::model_draw_state_free(ptr<render::ModelDrawState>(word(o, 0xdc)));
    heap_array_destruct(parts);
    obj_detach(reinterpret_cast<Obj*>(o));
}

// @gow2 00425030  the free slot of class 15 (GOW1 model_obj_free 0x38c96c)
void model_obj_free2(ObjClass*, ObjHdr* o) {
    if (!o) return;
    model_obj_destruct2(reinterpret_cast<u8*>(o));
    mem::free(o);
}

// @gow2 004250dc  slot 0x2c of class 15's levels (GOW1 model_level_end 0x38ca54)
void model_level_end2(ObjClass*, void*, ObjHdr* o) { model_desc_finish2(reinterpret_cast<ModelDesc2*>(o)); }

namespace {
be<u32>& uv_w32(u32 base, u32 off) { return *ptr<be<u32>>(base + off); }
u16 uv_h16(u32 base, u32 off) { return *ptr<be<u16>>(base + off); }
u8 uv_b8(u32 base, u32 off) { return *ptr<u8>(base + off); }
}  // namespace

// @gow2 002842e8  GOW1 model_desc_uv_record_build 0x18e9f0 (model_record_b.cpp, no caller there either) over GOW2's
// layouts: the description's runs at +0x88, its model data count / materials / items at +0x34 / +0x20 / +0x38; the
// model data's u16 mesh count at +8 and mesh offsets at +0x18; a chunk table's u16 chunk count at +4 and chunk offsets
// at +8 (then the strip bytes); a material's s8 part count at +0x40 and parts at +0x54; a part's flags at +0x3c.
// The animated-UV record: stamped with the frame, one 32-aligned table block (sources +0x10, copy A +8 zeroed, copy B
// +0xc, pair counts +0x14), and for every UV-animated part (flags & 0xe) of every chunk the run [rec +0x18 + 8j,
// rec +0x1c + 8j) of its strip row's entries from 1 (2 for the last model data when skip_last), every `step` (+0x19):
// the source, two copies (64-aligned, one block), and the chunk's entries of both halves pointed at copy A / B.
void model_desc_uv_record_build2(u8* rec_p, u32 skip_last, u8* desc_p) {
    const u32 rec = addr_of(rec_p), desc = addr_of(desc_p);
    uv_w32(rec, 0) = u32(render::g_video.frame);
    const u32 runs = uv_w32(desc, 0x88);
    const u32 t = addr_of(mem::heap_alloc(mem::heap_current(), (runs * 16) & ~0xfu, 0x20));
    uv_w32(rec, 0x10) = t;
    uv_w32(rec, 0xc) = t + runs * 8;
    uv_w32(rec, 8) = t + runs * 4;
    uv_w32(rec, 0x14) = runs * 16 - runs * 4 + t;
    const u32 n_runs = uv_w32(desc, 0x88);
    uv_w32(rec, 4) = n_runs;
    for (u32 i = 0; i < n_runs; ++i) uv_w32(uv_w32(rec, 8), i * 4) = 0u;

    const u32 n_data = uv_w32(desc, 0x34);
    const u32 mats = uv_w32(desc, 0x20);
    u32 items = uv_w32(desc, 0x38);
    if (n_data == 0) return;
    u32 idx = 0;
    for (u32 di = 0; di != n_data; ++di, items += 4) {
        const u32 data = uv_w32(items, 0);
        const u32 n_mesh = uv_h16(data, 8);
        if (n_mesh == 0) continue;
        for (u32 mi = 0; mi != n_mesh; ++mi) {
            const u32 mesh = data + uv_w32(data, 0x18 + mi * 4);
            const u32 n_tab = uv_h16(mesh, 2);
            if (n_tab == 0) continue;
            for (u32 ti = 0; ti != n_tab; ++ti) {
                const u32 tab = mesh + uv_w32(mesh, 4 + ti * 4);
                const u32 n_chunk = uv_h16(tab, 4);
                if (n_chunk == 0) continue;
                const u32 last = (s32(di ^ (n_data - 1)) == 0) ? 1u : 0u;   // the abs / sign-bit test
                for (u32 ci = 0; ci != n_chunk; ++ci) {
                    const u32 chunk = tab + uv_w32(tab, 8 + ci * 4);
                    const u32 mat = uv_w32(mats, u32(uv_h16(chunk, 8)) * 4);
                    const s32 parts = s8(uv_b8(mat, 0x40));
                    if (parts == 0) continue;
                    for (s32 j = 0; j != parts; ++j) {
                        const u32 part = uv_w32(mat, 0x54 + u32(j) * 4);
                        if ((uv_w32(part, 0x3c) & 0xe) == 0) continue;
                        u32 s = 1;
                        const u32 n_ent = uv_w32(chunk, 4);
                        if (skip_last) s = last + 1;
                        const u32 step = uv_b8(chunk, 0x19);
                        const u32 strip = uv_b8(tab, 8 + u32(uv_h16(tab, 4)) * 4 + ci * 4 + u32(j));
                        uv_w32(rec, 0x18 + u32(j) * 8) = idx;
                        for (; s < n_ent; s += step, ++idx) {
                            const u32 at = idx * 4;
                            auto entry = [&](u32 k) { return chunk + u32(s32((k << 4) + 0x20)); };
                            const u32 e = strip * uv_w32(chunk, 4) + s;
                            uv_w32(uv_w32(rec, 0x10), at) = uv_w32(entry(e), 4);
                            uv_w32(uv_w32(rec, 0x14), at) = u32(uv_b8(uv_w32(uv_w32(rec, 0x10), at), 5)) + 1;
                            const u32 qw = uv_w32(entry(s + strip * uv_w32(chunk, 4)), 0);
                            const u32 bytes = qw * 16;
                            uv_w32(uv_w32(rec, 8), at) = addr_of(mem::heap_alloc(mem::heap_current(), qw * 32, 0x40));
                            uv_w32(uv_w32(rec, 0xc), at) = uv_w32(uv_w32(rec, 8), at) + bytes;
                            std::memcpy(ptr<void>(u32(uv_w32(uv_w32(rec, 8), at))), ptr<void>(u32(uv_w32(uv_w32(rec, 0x10), at))), bytes);
                            std::memcpy(ptr<void>(u32(uv_w32(uv_w32(rec, 0xc), at))), ptr<void>(u32(uv_w32(uv_w32(rec, 0x10), at))), bytes);
                            const u32 n = uv_w32(chunk, 4);
                            const u32 half = uv_w32(chunk, 0xc) >> 1;
                            const u32 a = uv_w32(uv_w32(rec, 8), at), b = uv_w32(uv_w32(rec, 0xc), at);
                            const u32 base = s + strip * n;
                            for (u32 q = 0; q != half; ++q) {
                                for (u32 p = 0; p < uv_b8(chunk, 0x18); ++p) {
                                    uv_w32(entry(base + (p + uv_b8(chunk, 0x18) * q) * uv_w32(chunk, 4)), 4) = a;
                                    uv_w32(entry(base + (p + (q + half) * uv_b8(chunk, 0x18)) * uv_w32(chunk, 4)), 4) = b;
                                }
                            }
                        }
                        uv_w32(rec, 0x1c + u32(j) * 8) = idx;
                    }
                }
            }
        }
    }
}

}  // namespace gowc::engine
