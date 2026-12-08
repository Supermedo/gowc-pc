// SuperMedo God of War Collection PC - decompiled GOW1: class 15 records from a level file (models,
// "MDL_..."). The payload's kind (low 12 bits of its first u16) picks what it becomes:
//   1  data kept as it is (in place or copied), byte order fixed and set up (0x1e4b04, 0x18fcdc)
//   3  an object built by 0x21fab4 on the BP heap, registered under the record's name; nothing returned
//   else  a model description (0xa8 bytes) made from the payload's header
// Kinds 3 and the description register a callback on the world's level (its ring at +0x7c) that frees
// them with the level.
#include <cstring>
#include <utility>
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/touch_slots.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_data.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow1/render/material.h"
#include "gow1/render/model_file.h"
#include "gow1/render/model_instance.h"

extern "C" {
extern gowc::u8 g_00563758[];   // the default key header (data_static_init.cpp sets it up)
// not decompiled yet
// the description's array classes
}

namespace gowc::engine {
extern const HeapArrayVt g_model_data_array_base_vt;   // 0x4d5b00 below
extern const HeapArrayVt g_model_data_array_root_vt;   // 0x4d5b10
extern const HeapArrayVt g_class8_array_base_vt;       // 0x4d22e8
extern const HeapArrayVt g_class8_array_root_vt;       // 0x4d22f8
extern const HeapArrayVt g_model_data_array_vt;        // 0x4d5ae8 below (external: model_desc_b.cpp)
extern const HeapArrayVt g_class4_array_vt;            // 0x4d5c10 below (external: model_desc_b.cpp)

void class8_array_dtor(engine::HeapArray* a);   // 359f54 below
void class8_array_delete(engine::HeapArray* a);   // 359fb8 below
void model_data_array_dtor(engine::HeapArray* a);   // 38c5a8 below
void model_data_array_delete(engine::HeapArray* a);   // 38c6b8 below
void class4_array_dtor(engine::HeapArray* a);   // 38cc10 below
void class4_array_delete(engine::HeapArray* a);   // 38cf68 below

// g_class8_array_vt, g_model_data_array_vt, g_class4_array_vt and the array families below
// moved to src/engine/engine/heap_arrays.cpp (GOW2 shares them)

namespace {

void swap_bytes(u8* p, u32 n) {
    for (u32 i = 0; i < n / 2; ++i) std::swap(p[i], p[n - 1 - i]);
}

// a ring from the link pool: the head's third word is its pool, the others' an object
struct LinkRing {
    bep<LinkRing> next, prev;
    bep<void> item;
};

// the model description (0xa8 bytes). Records loaded while it is the open level are linked in its ring;
// when the level ends they are sorted by class into the three arrays.
struct ModelDesc {
    be<u32> id;               // 0x00 0x2000f
    bep<LinkRing> ring;       // 0x04
    HeapArray class8;         // 0x08 room for payload +0x14 words
    HeapArray model_data;     // 0x20 class 15 (kind 1 model data), payload +0x18
    HeapArray class4;         // 0x38 payload +0x3c
    be<u32> _50;              // 0x50 payload +0x20; bit 8 set when a model data's header +0x20 has bit 2
    be<u32> _54;              // 0x54
    be<u64> _58;              // 0x58 payload +0x28
    be<u64> _60;              // 0x60 payload +0x30
    be<u32> _68;              // 0x68 payload +0x24
    be<f32> _6c[3];           // 0x6c payload +0x08
    be<u32> _78;              // 0x78 payload +0x40
    be<u32> _7c;              // 0x7c
    char name[0x18];          // 0x80 the record's name
    be<u32> max_groups;       // 0x98 the most groups in one model data
    be<u32> max_tracks;       // 0x9c the most tracks in one group
    bep<render::GameModelInstance> instance;   // 0xa0 of the kind 3 model named "~MD" + the name from its 4th char
    be<u32> _a4;              // 0xa4
};
GOWC_OFFSET(ModelDesc, max_groups, 0x98);
GOWC_SIZE(ModelDesc, 0xa8);

// what a level calls when it goes: fn(arg); kept in the level's ring at +0x7c as {next, prev, callback}
struct LevelCallback {
    bfn<void(void*)> fn;
    bep<void> arg;
};
struct LevelCallbackNode {
    bep<LevelCallbackNode> next, prev;
    bep<LevelCallback> cb;
};

// appends fn(arg) to the current world level's callbacks
void level_add_callback(void (*fn)(void*), void* arg) {
    ObjClass* w = g_006cffd0[27].get();
    auto* head = ptr<LevelCallbackNode>(w->vt->slot_48(w) + 0x7c);
    auto* cb = static_cast<LevelCallback*>(mem::alloc(8));
    cb->arg = arg;
    cb->fn = fn;
    auto* n = static_cast<LevelCallbackNode*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->prev = nullptr;
    n->cb = cb;
    n->next = head;
    LevelCallbackNode* last = head->prev.get();
    head->prev = n;
    n->prev = last;
    last->next = n;
}

}  // namespace

// model_obj_delete / model_instance_free moved to src/engine/engine/heap_arrays.cpp
void model_obj_delete(void* obj);
void model_instance_free(render::GameModelInstance* inst);
// @gow1 0018dad4  a model description's instance freed
void model_desc_release(ModelDesc* d) {
    model_instance_free(d->instance.get());
    d->instance = nullptr;
}

void model_obj_free(void* obj);   // 0x191308 (moved to src/engine/engine/heap_arrays.cpp)
// @gow1 0019132c
void model_desc_free(void* desc) { model_desc_release(static_cast<ModelDesc*>(desc)); }

// @gow1 001e5210  a model payload's header to native byte order
void model_payload_swap(u8* p) {
    swap_bytes(p + 0x30, 8);
    swap_bytes(p + 0x28, 8);
    for (u32 off : {0x08u, 0x0cu, 0x10u, 0x14u, 0x18u, 0x1cu, 0x24u, 0x20u, 0x38u, 0x3cu, 0x40u})
        swap_bytes(p + off, 4);
}

// @gow1 00191ce8  slot 0x28 of class 15's levels
ObjHdr* model_record_load(ObjClass*, RecordHeader* rec, u8* data) {
    const u32 kind = (u32(*reinterpret_cast<be<u32>*>(data)) >> 16) & 0xfff;
    if (kind == 3) {
        mem::heap_push(mem::g_heaps.bp.get());
        const u32 obj = render::game_model_load(data + 4, s32(u32(rec->size)));
        mem::heap_pop();
        if (frame_has(current_frame(), rec->name)) frame_set(current_frame(), rec->name, obj);
        else frame_register(current_frame(), rec->name, obj);
        level_add_callback(model_obj_free, ptr<void>(obj));
        if (u16(rec->flags) & kRecordOwnBuffer) rec->flags = u16(rec->flags) | kRecordHeld;
        return nullptr;
    }
    if (kind == 1) {
        model_data_swap(data, 1);
        u8* obj;
        if (u16(rec->flags) & kRecordOwnBuffer) {
            rec->flags = u16(rec->flags) | 0x5000;   // kRecordKeep | kRecordHeld
            obj = data;
        } else {
            const u32 size = *reinterpret_cast<be<u32>*>(data + 4);
            obj = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
            std::memcpy(obj, data, u32(*reinterpret_cast<be<u32>*>(data + 4)));
        }
        model_data_setup(obj);
        return reinterpret_cast<ObjHdr*>(obj);
    }

    model_payload_swap(data);
    auto* d = static_cast<ModelDesc*>(mem::alloc(sizeof(ModelDesc)));
    auto* ring = static_cast<LinkRing*>(mem::pool_alloc(link_pool()));
    ring->prev = ring;
    ring->next = ring;
    ring->item = link_pool();
    d->ring = ring;
    d->id = 0x2000f;
    const auto word = [data](u32 off) { return u32(*reinterpret_cast<be<u32>*>(data + off)); };
    heap_array_init(&d->class8, &g_class8_array_vt, word(0x14));
    heap_array_init(&d->model_data, &g_model_data_array_vt, word(0x18));
    heap_array_init(&d->class4, &g_class4_array_vt, word(0x3c));
    d->_58 = 0;
    d->_60 = ~u64(0);
    d->_50 = word(0x20);
    d->_58 = u64(*reinterpret_cast<be<u64>*>(data + 0x28));
    d->_60 = u64(*reinterpret_cast<be<u64>*>(data + 0x30));
    d->_68 = word(0x24);
    for (u32 i = 0; i < 3; ++i) d->_6c[i] = f32(reinterpret_cast<be<f32>*>(data + 8)[i]);
    d->instance = nullptr;
    d->_78 = word(0x40);
    std::strcpy(d->name, rec->name);
    level_add_callback(model_desc_free, d);
    return reinterpret_cast<ObjHdr*>(d);
}

namespace {

// @gow1 0018dba4
void model_desc_finish(ModelDesc* d) {
    const auto word = [](const void* p, u32 off) {
        return u32(*reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off));
    };
    LinkRing* ring = d->ring.get();
    for (LinkRing* n = ring->next.get(); n != ring; n = n->next.get()) {
        auto* o = static_cast<ObjHdr*>(n->item.get());
        switch (obj_class(o->id)) {
        case 8: heap_array_push(&d->class8, addr_of(o)); break;
        case 15:
            heap_array_push(&d->model_data, addr_of(o));
            d->_50 = u32(d->_50) | ((word(o, 0x20) >> 2) & 1) << 8;
            break;
        case 4: heap_array_push(&d->class4, addr_of(o)); break;
        }
    }
    d->_7c = 0;

    char name[0x20] = {};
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

    if (LinkRing* r = d->ring.get()) {
        set_link_pool(static_cast<mem::Pool*>(r->item.get()));
        for (LinkRing* n = r->next.get(); n != r;) {
            LinkRing* next = n->next.get();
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
    const u32 count = d->model_data.count;
    for (u32 i = 0; i < count; ++i) {
        const u8* m = ptr<u8>(word(d->model_data.data.get(), i * 4));
        if (u32(d->max_groups) < word(m, 0x08)) d->max_groups = word(m, 0x08);
        for (u32 j = 0; j < word(m, 0x08); ++j) {
            const u8* g = m + word(m, 0x50 + j * 4);
            const u32 tracks = *reinterpret_cast<const be<u16>*>(g + 2);
            if (u32(d->max_tracks) < tracks) d->max_tracks = tracks;
        }
    }
}

}  // namespace

struct C13Part;
void c13_part_base(C13Part* o, const ObjDef* def, void* class8);   // 0x1872fc (c13_record.cpp)
void c13_part_mask(C13Part* o, u32 bits);                         // 0x186f4c
void c13_part_init_class8(C13Part* o);                            // 0x1871e0

// A model object (class 15 object of a description, 0x150 bytes): the class 13 part (0xdc bytes), then
//   +0xdc the instance's draw state, +0xe0 a copy of the description's model data array, +0x10c..+0x14c
//   the description's flags/bits, per model data a 0x14-byte slot at +0x124 (its +4..+0x10 = the 16 bytes
//   before the data's word table).
// @gow1 0018e4c0 @gow1 0018f12c
// @lib gow1 0031c5ec memmove
// @lib gow1 00323bcc strcmp
void model_obj_construct(u8* o, ModelDesc* d) {
    const auto word = [](const void* p, u32 off) -> be<u32>& {
        return *reinterpret_cast<be<u32>*>(const_cast<u8*>(static_cast<const u8*>(p)) + off);
    };
    auto* part = reinterpret_cast<C13Part*>(o);
    c13_part_base(part, reinterpret_cast<const ObjDef*>(d), &d->class8);

    // the model data array, copied (it keeps the heap current at construction)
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
    word(o, 0x11c) = 0;
    word(o, 0x14c) = 0;
    word(o, 0x120) = 0;
    for (u32 i = 0; i < u32(arr->count); ++i) {
        u8* m = ptr<u8>(word(arr->data.get(), i * 4));
        if (u32(word(m, 0x20)) & 0x10) continue;
        u8* src = m + (u32(word(m, 0x18)) * 5 + u32(word(m, 8))) * 4 + 0x3c;
        u8* dst = o + 0x124 + i * 0x14;
        for (u32 k = 1; k <= 4; ++k)
            *reinterpret_cast<be<f32>*>(dst + k * 4) = f32(*reinterpret_cast<be<f32>*>(src + k * 4));
    }

    auto* in = ptr<Instance>(u32(reinterpret_cast<InstanceSet*>(g_006cffd0[1].get())->_d8));
    *reinterpret_cast<be<s16>*>(o + 0x118) = -1;
    *reinterpret_cast<be<s16>*>(o + 0x11a) = -1;
    for (u32 off : {0xf8u, 0x104u, 0xfcu, 0x100u}) *reinterpret_cast<be<f32>*>(o + off) = 1.0f;
    word(o, 0x108) = 0;
    reinterpret_cast<Node*>(o)->joint = -2;
    node_touch(reinterpret_cast<Node*>(o));
    if (d->name[4] == 'A' && std::strcmp(d->name, "MDL_Athn01E") == 0) word(o, 0x14c) = 2;
    word(o, 0x114) = u32(d->_50);
    *reinterpret_cast<be<u64>*>(o + 0xc8) = u64(d->_60);
    *reinterpret_cast<be<u64>*>(o + 0xc0) = u64(d->_58);
    *reinterpret_cast<be<f32>*>(o + 0x10c) = f32(d->_6c[0]);
    if (u32(d->_50) & 0x20) word(o, 0xd4) = u32(d->_68);
    c13_part_mask(part, word(o, 0xd8));
    c13_part_init_class8(part);
    if (u32(d->_50) & 0x100) in->flags = u32(in->flags) | 2;

    // the instance's mesh mask (+0xf8, one bit per model data): data flagged 1 start hidden
    in->_f8 = -1;
    for (u32 i = 0; i < u32(arr->count); ++i) {
        u8* m = ptr<u8>(word(arr->data.get(), i * 4));
        if (u32(word(m, 0x20)) & 1) {
            auto& bits = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0xf8 + (i >> 5) * 4);
            bits = u32(bits) & ~(1u << (i & 31));
        }
    }

    mem::heap_push(mem::g_heaps.bp.get());
    u32 extra = 0;
    s32 frames = 1;
    const u8* idef = reinterpret_cast<const u8*>(in->def.get());
    if (((u32(word(idef, 0)) >> 16) & 0xfff) == 2) {
        extra = *reinterpret_cast<const be<u16>*>(idef + 0x5e);
        frames = s32(extra) + 1;
    }
    s32 per = 1;
    if (u32(arr->count) != 0) {
        u8* m0 = ptr<u8>(word(arr->data.get(), 0));
        if (m0 && u32(word(m0, 8)) != 0) per = *reinterpret_cast<be<u16>*>(m0 + u32(word(m0, 0x50)));
    }
    HeapArray* class8 = *reinterpret_cast<bep<HeapArray>*>(o + 0xd0);
    void* st = render::model_draw_state_new(d->instance.get(), s32(extra * u32(per)), per * frames,
                                            u32(class8->count));
    *reinterpret_cast<bep<void>*>(o + 0xdc) = st;
    mem::heap_pop();
}

// @gow1 0038c9b4  slot 0x4c of class 15's levels
ObjHdr* model_obj_alloc(ObjClass*, const ObjDef* def) {
    auto* o = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x150, 0x10));
    model_obj_construct(o, reinterpret_cast<ModelDesc*>(const_cast<ObjDef*>(def)));
    return reinterpret_cast<ObjHdr*>(o);
}

// @gow1 0018efbc @gow2-open 002848b4 @gow2-open 0028496c @gow1 0018f074  a model object's destructor: its materials dropped, its private copy of model data 1 freed
// (+0x114 & 0x20000; only that one, as the PS3 does), its draw state, its parts array, then off its instance
void model_obj_destruct(u8* o) {
    model_obj_material_drop(reinterpret_cast<ModelObj*>(o));
    auto* parts = reinterpret_cast<HeapArray*>(o + 0xe0);
    if (u32(*reinterpret_cast<be<u32>*>(o + 0x114)) & 0x20000)
        mem::free(ptr<void>(u32(*reinterpret_cast<be<u32>*>(parts->data.get() + 4))));
    render::model_draw_state_free(ptr<render::ModelDrawState>(u32(*reinterpret_cast<be<u32>*>(o + 0xdc))));
    heap_array_destruct(parts);   // (tables 0x4d5ae8, 0x4d5b00, 0x4d5b10 on the way)
    obj_detach(reinterpret_cast<Obj*>(o));
}
// @gow1 0038c96c @gow2-open 00425030  slot 0x54 of class 15's levels
void model_obj_free(ObjClass*, ObjHdr* o) {
    if (!o) return;
    model_obj_destruct(reinterpret_cast<u8*>(o));
    mem::free(o);
}

// @gow1 0038ca54 @gow2-open 004250dc  slot 0x2c of class 15's levels: a description's level ends
void model_level_end(ObjClass*, void*, ObjHdr* o) { model_desc_finish(reinterpret_cast<ModelDesc*>(o)); }


// ---- instance_reset of a model object: its animation's kind-12 channels (per-mesh vertex animation) get
// private copies of the model data they animate, and kind-13 channels follow the kind-12 one before them.

// model_obj_own_data (0x18e938) moved to src/engine/engine/heap_arrays.cpp (GOW2's mesh channel uses it)
void model_obj_own_data(u8* o, u32 k);

namespace {
be<u32>& chw(u8* ch, u32 off) { return *reinterpret_cast<be<u32>*>(ch + off); }
u8* chp(u8* ch, u32 off) { return ptr<u8>(u32(chw(ch, off))); }
// the u32 at index i of the array whose address is at ch+off
be<u32>& charr(u8* ch, u32 off, u32 i) { return ptr<be<u32>>(u32(chw(ch, off)))[i]; }
mem::Pool* sized_pool(const u32* info, u32 bytes) {
    return ptr<mem::Pool>(u32(ptr<be<u32>>(u32(reinterpret_cast<const be<u32>*>(info)[5]))[bytes / u32(reinterpret_cast<const be<u32>*>(info)[0])]));
}
}  // namespace

// A kind-12 channel (vtable 0x4d4438) animates the vertex streams of the last model data of a model object.
// Per channel slot i (+0x24 of them, from +0x20): +0x6c[i] the source stream, +0x64[i] its size in
// halfwords, +0x70[i] / +0x74[i] two pooled working copies; +0x104 the smallest clip start, +0x108 the
// model object, +0x120 the last clip's +0x70, +0x128 the class-3 size table, +0x12c[i] a value from the
// clip's channel header; +0x78 a u16 array per slot (0x7c bytes apart).
// The first call sets this up (the slot's first clip with keys, in any set, decides); later calls copy the
// source streams back into both working copies.
// @gow1 0013735c
// @lib gow1 0031c028 memcpy
void class3_mesh_channel_bind(u8* ch, u8* mo) {
    if (chw(ch, 0x6c)) {
        for (u32 i = 0; i < u32(chw(ch, 0x24)); ++i) {
            const u32 n = u32(charr(ch, 0x64, i)) * 2;
            std::memcpy(ptr<u8>(u32(charr(ch, 0x70, i))), ptr<u8>(u32(charr(ch, 0x6c, i))), n);
            std::memcpy(ptr<u8>(u32(charr(ch, 0x74, i))), ptr<u8>(u32(charr(ch, 0x6c, i))), n);
        }
        return;
    }
    chw(ch, 0x108) = addr_of(mo);
    const u32 k = u32(*reinterpret_cast<be<u32>*>(mo + 0xe4)) - 1;
    model_obj_own_data(mo, k);
    const u32* info = class3_sized_info(chp(ch, 0x14));
    chw(ch, 0x128) = addr_of(info);
    const u32 n = chw(ch, 0x24);
    u8* arr = static_cast<u8*>(mem::pool_alloc(sized_pool(info, n * 16 - n * 4)));
    *reinterpret_cast<be<f32>*>(ch + 0x104) = 0.0f;
    chw(ch, 0x6c) = addr_of(arr);
    chw(ch, 0x74) = addr_of(arr + n * 8);
    chw(ch, 0x70) = addr_of(arr + n * 4);
    if (n == 0) return;

    for (u32 i = 0; i < u32(chw(ch, 0x24)); ++i) {
        bool done = false;
        u8* res = chp(ch, 0xc);
        for (u32 s = 0; s < u16(*reinterpret_cast<be<u16>*>(res + 0x12)); ++s) {
            u8* set = ptr<u8>(addr_of(res) + u32(*reinterpret_cast<be<u32>*>(res + 0x18 + s * 4)));
            for (u32 c = 0; c < u32(*reinterpret_cast<be<u32>*>(set + 0xc)); ++c) {
                u8* clip = ptr<u8>(addr_of(set) + u32(*reinterpret_cast<be<u32>*>(set + 0x30 + c * 4)));
                *reinterpret_cast<be<f32>*>(ch + 0x120) = f32(*reinterpret_cast<be<f32>*>(clip + 0x70));
                u8* e = clip + 0x60 + (u32(chw(ch, 0x20)) + i) * 0x14;
                if (u16(*reinterpret_cast<be<u16>*>(e + 6)) == 0 || done) continue;
                u8* p = clip + u32(*reinterpret_cast<be<u32>*>(e + 0xc));
                const u8* hdr = (p[2] & 2) ? p + (u32(p[3]) << 16) + u16(*reinterpret_cast<be<u16>*>(p + 0xa))
                                           : g_00563758;
                const u32 b = hdr[1];
                const auto* keys = reinterpret_cast<const be<s16>*>(p + (u32(p[3]) << 16) +
                                                                     u16(*reinterpret_cast<be<u16>*>(p + 0xa)) +
                                                                     u16(*reinterpret_cast<const be<u16>*>(hdr + 2)));
                const s32 k0 = s16(keys[0]), k1 = s16(keys[b]), k2 = s16(keys[b * 2]), k3 = s16(keys[b * 3]);
                *reinterpret_cast<be<s32>*>(ch + 0x12c + i * 4) = s16(keys[b * 4]);
                // the model data's frame block k0, its stream k1
                u8* blk = ptr<u8>(u32(ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(mo + 0xe8)))[k]));
                u8* sub = blk + u32(*reinterpret_cast<be<u32>*>(blk + 0x50 + k0 * 4));
                u8* pf = sub + u32(*reinterpret_cast<be<u32>*>(sub + 4 + k1 * 4));
                const f32 start = *reinterpret_cast<be<f32>*>(pf);
                const f32 cur = *reinterpret_cast<be<f32>*>(ch + 0x104);
                *reinterpret_cast<be<f32>*>(ch + 0x104) = start < cur ? start : cur;
                u8* q = pf + u32(*reinterpret_cast<be<u32>*>(pf + 0xc + k2 * 4));
                u8* ent = q + 0x20 + k3 * 16;
                charr(ch, 0x6c, i) = u32(*reinterpret_cast<be<u32>*>(ent + 4));
                const u32 count = u32(*reinterpret_cast<be<u32>*>(ent)) & 0x0fffffff;   // in 16-byte units
                charr(ch, 0x64, i) = count * 8;
                const u32 bytes = count * 16;
                charr(ch, 0x70, i) = addr_of(mem::pool_alloc(sized_pool(info, count * 32)));
                charr(ch, 0x74, i) = u32(charr(ch, 0x70, i)) + bytes;
                std::memcpy(ptr<u8>(u32(charr(ch, 0x70, i))), ptr<u8>(u32(charr(ch, 0x6c, i))), bytes);
                std::memcpy(ptr<u8>(u32(charr(ch, 0x74, i))), ptr<u8>(u32(charr(ch, 0x6c, i))), bytes);
                // the stream's per-frame entries point at the working copies: the first half of the frames
                // at +0x70[i], the second half at +0x74[i]
                const u32 half = u32(*reinterpret_cast<be<u32>*>(q + 0xc)) >> 1;
                const u32 a = charr(ch, 0x70, i), a2 = charr(ch, 0x74, i);
                for (u32 j = 0; j < half; ++j) {
                    for (u32 m = 0; m < q[0x18]; ++m) {
                        const u32 stride = *reinterpret_cast<be<u32>*>(q + 4);
                        *reinterpret_cast<be<u32>*>(q + 0x20 + (k3 + (j * q[0x18] + m) * stride) * 16 + 4) = a;
                        const u32 stride2 = *reinterpret_cast<be<u32>*>(q + 4);
                        *reinterpret_cast<be<u32>*>(q + 0x20 + (k3 + ((j + half) * q[0x18] + m) * stride2) * 16 + 4) =
                            a2;
                    }
                }
                done = true;
            }
        }
    }
    u8* flags = chp(ch, 0x78);
    for (u32 i = 0; i < u32(chw(ch, 0x24)); ++i, flags += 0x7c) {
        const u32 cnt = (u32(charr(ch, 0x64, i)) >> 4) + 1;
        for (u32 j = 0; j < cnt; ++j) reinterpret_cast<be<u16>*>(flags)[j] = 0;
    }
}

// @gow1 00136200  a kind-13 channel follows a kind-12 one: its value is that channel's +0x80 (type 1), and
// it opens a track at frame 0 of its animation and applies it
void class3_mesh_follow_channel(u8* ch, u8* mesh_ch) {
    chw(ch, 0x6c) = addr_of(mesh_ch);
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x60) = addr_of(mesh_ch + 0x80);
    **reinterpret_cast<bep<be<u32>>*>(ch + 0x64) = 1;
    u8* data = anim_first_frame(chp(ch, 0xc));
    auto* t = static_cast<u8*>(class3_channel_open_track(ch, data, 2));
    const u32 slot3 = ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(t)))[3];
    reinterpret_cast<void (*)(u8*)>(ptr<void>(slot3))(t);
}

// @gow1 0018e0bc  instance_reset of a class-15 model object
void model_obj_reset(Obj* obj) {
    auto* o = reinterpret_cast<u8*>(obj);
    auto* in = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(o + 0x18)));
    auto* model = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(in + 0xfc)));
    u8* anim = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(model + 0x88)));
    u8* head = anim + 0x20;
    u8* follower = nullptr;   // the last kind-13 channel
    for (u32 l = *reinterpret_cast<be<u32>*>(head); l != addr_of(head); l = *ptr<be<u32>>(l)) {
        u8* ch = l ? ptr<u8>(l - 4) : nullptr;
        const u32 kind = chw(ch, 0x2c);
        if (kind == 12) {
            class3_mesh_channel_bind(ch, o);
            if (follower) class3_mesh_follow_channel(follower, ch);
        } else if (kind == 13) {
            follower = ch;
        }
    }
}

// model_obj_level (0x18d850): moved to src/engine/engine/model_pose.cpp

// @gow1 0018da14  the object's material instance (+0x108; made from its level's pool +0x68 when there is
// none) filled for mode n
void model_obj_material_set(ModelObj* o, u32 n) {
    u8* buf = ptr<u8>(u32(o->_108));
    if (!buf) {
        mem::Pool* pool = reinterpret_cast<bep<mem::Pool>*>(model_obj_level(o) + 0x68)->get();
        buf = static_cast<u8*>(mem::pool_alloc(pool));
        *reinterpret_cast<be<u32>*>(buf + 4) = 0;
        *reinterpret_cast<be<s32>*>(buf + 0x20) = -1;
        o->_108 = addr_of(buf);
    }
    render::material_instance_fill(buf, o, n);
}

// @gow1 0018d9e8  (GOW2: model_obj_reset_color2 0x282f08, src/gow2/game/creature2.cpp) back to full colour (alpha last), and the material instance dropped
void model_obj_reset_color(ModelObj* o) {
    o->color[0] = 1.0f;
    o->color[1] = 1.0f;
    o->color[2] = 1.0f;
    o->color[3] = 1.0f;
    model_obj_material_drop(o);
}

// @gow1 0018d97c  (GOW2: model_obj_material_drop2 0x282e9c, src/gow2/game/creature2.cpp) the object's material instance released and handed back to its level's pool
void model_obj_material_drop(ModelObj* o) {
    u8* buf = ptr<u8>(u32(o->_108));
    if (!buf) return;
    render::material_instance_release(buf, o);
    mem::Pool* pool = reinterpret_cast<bep<mem::Pool>*>(model_obj_level(o) + 0x68)->get();
    mem::pool_free(pool, ptr<void>(u32(o->_108)));
    o->_108 = 0u;
}

}  // namespace gowc::engine

// the description arrays' destructor families moved to
// src/engine/engine/heap_arrays.cpp
