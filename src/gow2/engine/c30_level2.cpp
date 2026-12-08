// SuperMedo God of War Collection PC - decompiled GOW2: class 25's (GOW1 30's) level objects (GOW1
// src/gow1/engine/world_class.cpp c30_level_alloc 0x1d7a7c / c30_level_construct_obj 0x39fc8c). GOW2's object is
// 0x80 bytes: besides the 12-byte node pool (+0x5c) it takes a pool of 0x94-byte objects (+0x7c) from the world's
// class 0x19 ring. Its table is GOW1's g_c30_obj_vt at 0x5179a8.
#include <utility>

#include "engine/engine/c30_level.h"

extern "C" {
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
}

namespace gowc::engine {

// the class 25 level object's shared slots (src/engine/engine/c30_level.cpp)
void c30_obj_shutdown(ObjClass* c);                      // 0x42e6f8
void c30_obj_dtor(ObjClass* c);                          // 0x2d0f98
void c30_obj_destroy_self(ObjClass* c);                  // 0x2d0e18
void c30_obj_update_all(ObjClass* c);                    // 0x2cfcbc
bool c30_obj_deactivate(ObjClass* c, ObjHdr* o);         // 0x42e2d0
ObjHdr* c30_obj_alloc(ObjClass*, const ObjDef* def);     // 0x2d03ec
void c30_obj_free(ObjClass*, ObjHdr* o);                 // 0x2cfb2c
bool c30_obj_can_deactivate(ObjClass*, ObjHdr* o);       // 0x2cfc20
bool c30_obj_can_activate(ObjClass*, ObjHdr* o);         // 0x2cfb84
void c30_bind_type_list(be<u32>* lists, u32 type);       // 0x2cfaa8

bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef*);   // render/texture_server.cpp
bool obj_class_construct(ObjClass*, ObjHdr*, const ObjDef*);    // obj_class.cpp
ObjHdr* obj_class_find_existing(ObjClass*, const ObjDef*);
void level_register(ObjClass*);                                 // class_set.cpp
void server_destroy(ObjClass* c, ObjHdr* o);                     // server.cpp
PoolRing* world_pools2(u8* l, u32 cls);                         // instance_level2.cpp
mem::Pool* world_pool_create2(u8* l, u32 cls, u32 size, u32 count, u16 grow, u32 align);
void level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def, u32 ring_off, u32 def_off, u32 parent_off);

void* c30_factory(u32 type);   // src/engine/engine/gow2_bridge.cpp (GOW2 0x82324c)

namespace {
void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
}  // namespace

// @gow2 002d1148  slot 0x28 (GOW1 c30_record_load 0x1d7f1c): the payload's header to the PS3's byte order, then
// the factory for its type makes the object. GOW2 swaps the id word twice (it ends as it was).
ObjHdr* c30_record_load2(ObjClass*, void*, void* payload) {
    auto* p = static_cast<u8*>(payload);
    swap32(p);
    swap32(p);
    swap32(p + 0xc);
    swap32(p + 4);
    swap16(p + 8);
    swap16(p + 0xa);
    for (u32 i = 0; i < 16; ++i) swap32(p + 0x10 + i * 4);
    swap32(p + 0x50);
    const u32 id = *reinterpret_cast<be<u32>*>(p);
    void* fact = c30_factory(obj_type(id));
    return vcall<ObjHdr*>(fact, 0, p);
}

namespace {
// the 14 type lists (+0x24: a box per type, +4 its first link; an object's link is 8 bytes into its header)
template <class F>
void c30_lists_walk2(ObjClass* c, F f) {
    auto* lists = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x24);
    for (u32 t = 0; t < 14; ++t) {
        u8* box = ptr<u8>(u32(lists[t]));
        if (!box) continue;
        for (ObjLink* l = reinterpret_cast<bep<ObjLink>*>(box + 4)->get(); l;) {
            ObjHdr* h = obj_from_active_link(l);
            l = l->next.get();
            f(h);
        }
    }
}
}  // namespace

// @gow2 0042eaa0  slot 0x30 (GOW1 c30_level_pause_all 0x39f068, world_class_b.cpp, not built for gow2): every
// object paused if it is new (state bit 5 copied into bit 4). Checked against the asm.
void c30_level_pause_all2(ObjClass* c) {
    c30_lists_walk2(c, [](ObjHdr* h) {
        const u16 s = h->state;
        h->state = u16(s | ((s >> 1) & kObjStatePaused));
    });
}

// @gow2 0042e614  slot 0x34 (GOW1 c30_level_resume_all 0x39ef84): every object unpaused. Checked against the asm.
void c30_level_resume_all2(ObjClass* c) {
    c30_lists_walk2(c, [](ObjHdr* h) { h->state = u16(u16(h->state) & ~kObjStatePaused); });
}

namespace {
// a ring from the link pool: the head's third word is its pool, the others' an object
struct RecordRing {
    bep<RecordRing> next, prev;   // 0x00
    bep<void> item;               // 0x08
};
}  // namespace

// @gow2 002d0458  slot 0x2c (GOW1 c30_record_done 0x1d729c): each class 4 definition on the record's link ring
// (o + 4; GOW2 tests the id's low half) gets `o` in the first word of its data (+0x44); then the ring is freed
void c30_record_done2(ObjClass*, void*, ObjHdr* o) {
    auto& ring_word = *reinterpret_cast<bep<RecordRing>*>(reinterpret_cast<u8*>(o) + 4);
    RecordRing* ring = ring_word.get();
    if (!ring) return;
    for (RecordRing* n = ring->next.get(); n != ring; n = n->next.get()) {
        auto* item = static_cast<u8*>(n->item.get());
        if (u16(*reinterpret_cast<be<u16>*>(item + 2)) != 4) continue;
        *ptr<bep<ObjHdr>>(u32(*reinterpret_cast<be<u32>*>(item + 0x44))) = o;
    }
    ring = ring_word.get();
    if (ring) {
        set_link_pool(static_cast<mem::Pool*>(ring->item.get()));
        for (RecordRing* n = ring->next.get(); n != ring;) {
            RecordRing* next = n->next.get();
            link_free(n);
            n = next;
        }
        ring->prev = ring;
        ring->next = ring;
        mem::pool_free(link_pool(), ring);
    }
    ring_word = nullptr;
}

// @gow2 0042e510  GOW1 c30_obj_activate 0x39eae0 without the max_active check: appended onto its type's list
bool c30_obj_activate2(ObjClass* c, ObjHdr* o) {
    auto* l = reinterpret_cast<C30Level*>(c);
    if (!c->vt->can_activate(c, o)) return false;
    l->_60 = u32(l->_60) + 1;
    const u32 type = obj_type(u32(o->id));
    if (u32(l->_24[type]) == 0) c30_bind_type_list(l->_24, type);
    auto* box = ptr<u8>(u32(l->_24[type]));
    ObjLink* link = obj_link(o);
    auto* tail = (*reinterpret_cast<bep<ObjLink>*>(box + 8)).get();
    if (!tail) *reinterpret_cast<bep<ObjLink>*>(box + 4) = link;
    else tail->next = link;
    link->prev = tail;
    *reinterpret_cast<bep<ObjLink>*>(box + 8) = link;
    o->state = u16(u16(o->state) | kObjStateActive);
    return true;
}

const ObjClassVt g_c30_obj_vt2 = {   // (GOW2 0x5179a8, GOW1 g_c30_obj_vt 0x4d7298)
    c30_obj_dtor, c30_obj_destroy_self, level_register, c30_obj_update_all, c30_obj_shutdown, obj_class_create, c30_obj_activate2, obj_class_update,
    c30_obj_deactivate, server_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(c30_record_load2), reinterpret_cast<void (*)(ObjClass*)>(c30_record_done2), c30_level_pause_all2, c30_level_resume_all2, obj_class_slot_38, obj_class_slot_3c,
    obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c30_obj_alloc,
    reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_50),   // 0x42dc48: "return 0"
    c30_obj_free, pooled_construct, reinterpret_cast<bool (*)(ObjClass*)>(obj_class_construct), c30_obj_can_deactivate,
    c30_obj_can_activate, obj_class_find_existing,
};

// @gow2 002d0a8c @gow2 002d0608  GOW1 0x1d7898 / 0x1d744c: the level object; the world's class 0x19 pools (12-byte nodes,
// 0x94-byte objects), made on the world level when it has none
void c30_level_construct2(C30Level* l, const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    l->hdr.id = (u32(def->id) & 0x0fffffff) | 0x40000000;
    l->hdr.state = kObjStateNew;
    l->hdr.prev = nullptr;
    l->hdr.next = nullptr;
    l->hdr.guard = 0xdeadbeef;
    l->max_active = u32(d[3]);
    l->_1c = u32(d[2]);
    l->_20 = -1;
    l->nodes = nullptr;
    for (auto& w : l->_24) w = 0;
    l->_60 = 0;
    l->hdr.guard = u32(d[4]);
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring_next);
    l->ring_prev = head;
    l->ring_next = head;
    const u32 h = u32(l->hdr.id) | 0x80000000u;
    l->hdr.id = (h & 0xf000ffff) | (u32(*reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(def) + 2)) << 16);
    l->active_refs = 0;
    l->refs = 1;
    l->hdr.slot = 0xffff;
    l->vt = &g_c30_obj_vt2;
    auto& objects = *reinterpret_cast<bep<mem::Pool>*>(reinterpret_cast<u8*>(l) + 0x7c);
    ObjClass* wc = world_class();
    auto* w = ptr<u8>(wc->vt->slot_48(wc));
    const u32 outer = u32(*reinterpret_cast<be<u32>*>(w + 0x1c0));
    PoolRing* ring = outer ? world_pools2(ptr<u8>(outer), 0x19) : ptr<PoolRing>(u32(*reinterpret_cast<be<u32>*>(w + 0x110)));
    if (ring) {
        PoolRing* n = ring->next;
        l->nodes = n->pool;
        objects = n->next->pool;
    } else {
        l->nodes = world_pool_create2(w, 0x19, 0xc, 0, 0x10, 8);
        objects = world_pool_create2(w, 0x19, 0x94, 0, 0x10, 0x10);
    }
}

// @gow2 002d0ca8  class 25's levels' slot 0x4c (GOW1 c30_level_alloc 0x1d7a7c)
ObjHdr* c30_level_alloc2(ObjClass*, const ObjDef* def) {
    auto* l = static_cast<C30Level*>(mem::alloc(0x80));
    c30_level_construct2(l, def);
    return l ? &l->hdr : nullptr;
}

// @gow2 0042f7cc  class 25's levels' slot 0x58 (GOW1 c30_level_construct_obj 0x39fc8c)
bool c30_level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    level_construct_obj2(c, o, def, 0x70, 0x6c, 0x78);
    return true;
}

}  // namespace gowc::engine
