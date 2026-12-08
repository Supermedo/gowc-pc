// SuperMedo God of War Collection PC - decompiled GOW2: class 3's levels (the animation players' pooled server;
// GOW1 src/gow1/engine/world_class.cpp Class3Level / class3_level_alloc 0x37f8d4 / g_class3_obj_vt 0x4d4228).
// GOW2's level object is 0x130 bytes: the three per-size pool arrays hold 17 pools each (GOW1 15), so the
// objects' pool and the limits move 0x18 on (+0x114 .. +0x12c), and the limits are 0x44 sized pools of 0x2200.
#include "gow2/engine/class3_level2.h"
#include <cstring>

#include "gow1/engine/level_file.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

extern "C" {
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
// not decompiled yet (GOW2): the class 3 level object's slots (vtable 0x514f30)
// anim_player_update2 0x20e67c: class3_track2.cpp
}

namespace gowc::engine {
void anim_player_update2(Obj* anim);   // 0x20e67c (class3_track2.cpp)

void anim_record_group_swap2(u8* record, s32 to_native);   // anim_swap2.cpp
void anim_record_swap2(u8* record, s32 to_native);

namespace {
// GOW1's patch table, kept as it is in GOW2: animations whose words at these offsets are cleared before swapping
struct AnimRecordPatch2 {
    const char* level;
    const char* anim;
    u32 offsets[5];
};
const AnimRecordPatch2 g_anim_record_patches2[3] = {   // @gow2 00510764
    {"bog40", "ANM_brdoor01", {0xa10, 0xa50, 0xa90, 0xad0, 0}},
    {"bog40", "ANM_brdoor02", {0xf10, 0xf50, 0xf90, 0xfd0, 0}},
    {"R_Cerbus10", "ANM_cscerbusfailx2", {0x11c, 0, 0, 0, 0}},
};
u32 anim_record_kind2(const u8* data) { return (u32(*reinterpret_cast<const be<u32>*>(data)) >> 16) & 0xfff; }
}  // namespace

// @gow2 0022846c  slot 0x28 (GOW1 class3_level_load 0x135da4, the same steps over GOW2's swappers): an animation
// record from a level file, swapped to native order; the payload kept in place when its buffer is its own, else a
// copy on the current heap
ObjHdr* class3_level_load2(ObjClass*, RecordHeader* rec, u8* data) {
    if (anim_record_kind2(data) == 0) {
        for (const AnimRecordPatch2& p : g_anim_record_patches2) {
            if (sdk::stricmp(rec->name, p.anim) != 0) continue;
            for (const u32* off = p.offsets; *off; ++off) {
                reinterpret_cast<be<u16>*>(data + *off)[1] = 0xffff;
                reinterpret_cast<be<u16>*>(data + *off)[0] = 0xffff;
            }
        }
    }
    if (anim_record_kind2(data) == 0) anim_record_swap2(data, 1);
    else anim_record_group_swap2(data, 1);
    if (u16(rec->flags) & kRecordOwnBuffer) {
        rec->flags = u16(rec->flags) | 0x5000;
        return reinterpret_cast<ObjHdr*>(data);
    }
    const u32 size = anim_record_kind2(data) != 0 ? u32(rec->size) : u32(*reinterpret_cast<be<u32>*>(data + 0xc));
    void* copy = mem::heap_alloc(mem::heap_current(), size, 0x40);
    std::memcpy(copy, data, size);
    return static_cast<ObjHdr*>(copy);
}

void pooled_register(ObjClass*);                             // render/texture_server.cpp
bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef*);
bool obj_class_can_deactivate(ObjClass*, ObjHdr*);           // obj_class.cpp
ObjHdr* obj_class_find_existing(ObjClass*, const ObjDef*);
bool obj_class_construct(ObjClass*, ObjHdr*, const ObjDef*);
void obj_class_slot_28(ObjClass*, ObjHdr*);

// Class3Level2: class3_level2.h

// @gow2 002288a8 @gow2 0022871c  slot 0 (GOW1 class3_obj_dtor 0x135fb4: its block at +0x114, here the sized pools' array +0x12c)
void class3_obj_dtor2(ObjClass* c) {
    auto* l = static_cast<Class3Level2*>(static_cast<PooledServer*>(c));
    if (l->sized) mem::free_checked(l->sized.get());
    pooled_server_release_nodes(l);
}

// @gow2 002287d4  slot 4 (GOW1 class3_obj_destroy_self 0x136124)
void class3_obj_destroy_self2(ObjClass* c) {
    class3_obj_dtor2(c);
    mem::free_checked(c);
}

// @gow2 00227be0  GOW1 class3_level_update_all 0x13524c: every active player not paused; one being killed is
// deactivated, one held is skipped (GOW2 keeps the held bit in the u16 at +0x28, GOW1 in the word at +0x34)
void class3_level_update_all2(ObjClass* c) {
    for (ObjLink* l = c->active.get(); l;) {
        ObjHdr* h = obj_from_active_link(l);
        l = l->next;
        const u16 st = h->state;
        if (st & kObjStatePaused) continue;
        if (st & (kObjStateKill | kObjStateDestroy)) {
            c->vt->deactivate(c, h);
            continue;
        }
        if (u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(h) + 0x28)) & 2) continue;
        anim_player_update2(reinterpret_cast<Obj*>(h));
    }
}

// a group record's chain (GOW1 anim_group_link / anim_group_unlink, world_class.cpp): GOW2's group record has its
// index at +0xc (the node the offsets name), its flags at +0x14 and the chain's next at +0x3c (node + 0x30); the owner
// (+4) points at a table whose +8 is the animation record, with the chains' heads at +0x18 + 4 * index
namespace {
u32 group_record(u32 g) {
    const u32 owner = *ptr<be<u32>>(g + 4);
    const u32 table = *ptr<be<u32>>(owner);
    return *ptr<be<u32>>(table + 8);
}
be<u32>& group_word(u32 a) { return *ptr<be<u32>>(a); }
}  // namespace

// @gow2 00227cb0  (a level cleanup; GOW1 anim_group_unlink 0x13531c) the group off its record's chain. When it is
// not the head its predecessor is found and skips it; when it is, the head slot onward is walked for its offset
// (the head itself) and that link takes the group's next (nothing when the head is 0)
void anim_group_unlink2(u32 g) {
    const u32 node = g + 0xc;
    const u32 slot0 = u32(group_word(node)) * 4 + 0x10;
    const u32 record = group_record(g);
    u32 p = record + u32(group_word(record + slot0 + 8));
    if (node != p) {
        u32 q;
        do {
            q = p;
            p = record + u32(group_word(q + 0x30));
        } while (node != p);
        group_word(q + 0x30) = u32(group_word(node + 0x30));
        return;
    }
    u32 at = record + slot0 + 8;
    const u32 off = node - record;
    for (u32 v = group_word(at); v != 0; v = group_word(at)) {
        if (v == off) {
            group_word(at) = u32(group_word(node + 0x30));
            return;
        }
        at = record + v + 0x30;
    }
}

// @gow2 00227e04  slot 0x2c (the level's end record; GOW1 class3_level_end 0x135a8c without the name hashing): a
// group record of a sub-type is linked into its animation record once (when it does not already head its chain);
// it comes off the chain with the world's current level (a cleanup {function, group} on its ring +0xa4)
void class3_level_end2(ObjClass*, void*, ObjHdr* top) {
    const u32 g = addr_of(top);
    if (((u32(group_word(g)) >> 16) & 0xfff) == 0 || u32(group_word(g + 4)) == 0) return;
    const u32 node = g + 0xc;
    const u32 record = group_record(g);
    const u32 slot = record + u32(group_word(node)) * 4 + 0x18;
    const u32 off = node - record;
    const u32 head = group_word(slot);
    if (off != head) {
        group_word(node + 0x30) = head;
        group_word(slot) = off;
        group_word(node + 8) = u32(group_word(node + 8)) | 0x100000u;
    }
    ObjClass* wc = world_class();
    auto* ring = ptr<SelfRing>(u32(wc->vt->slot_48(wc)) + 0xa4);
    auto* cleanup = static_cast<be<u32>*>(mem::alloc(8));
    cleanup[1] = g;
    // (the PS3 stores the function's descriptor; the world level's destructor calls the native function)
    cleanup[0] = u32(reinterpret_cast<uintptr_t>(&anim_group_unlink2));
    auto* n = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    auto* node_r = reinterpret_cast<SelfRing*>(n);
    *reinterpret_cast<be<u32>*>(n + 8) = addr_of(cleanup);
    node_r->prev = nullptr;
    SelfRing* tail = ring->prev.get();
    node_r->next = ring;
    ring->prev = node_r;
    node_r->prev = tail;
    tail->next = node_r;
}

void anim_player_release2(Obj* anim);   // 0x20f8f8 (class3_track2.cpp)

// @gow2 00410e08  (GOW1 class3_obj_free 0x37f5d0) slot 0x54: an animation player released and given back to the
// level's pool (+0x114)
void class3_obj_free2(ObjClass* c, ObjHdr* o) {
    anim_player_release2(static_cast<Obj*>(o));
    mem::pool_free(reinterpret_cast<Class3Level2*>(c)->objects.get(), o);
}

// GOW2 0x514f30 (GOW1 g_class3_obj_vt 0x4d4228)
const ObjClassVt g_class3_obj_vt2 = {
    class3_obj_dtor2, class3_obj_destroy_self2, pooled_register, class3_level_update_all2, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(class3_level_load2), reinterpret_cast<void (*)(ObjClass*)>(class3_level_end2),
    obj_class_pause_all, obj_class_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, class3_obj_alloc2,
    reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),   // 0x39d39c
    class3_obj_free2, pooled_construct,
    reinterpret_cast<bool (*)(ObjClass*)>(obj_class_construct),           // 0x39d174: "return 1"
    obj_class_can_deactivate, reinterpret_cast<bool (*)(ObjClass*, ObjHdr*)>(obj_class_construct),   // 0x39d21c
    obj_class_find_existing,
};

// @gow2 00410cb0  class 3's levels' slot 0x4c (GOW1 class3_level_alloc 0x37f8d4): a class 3 level
ObjHdr* class3_level_alloc2(ObjClass*, const ObjDef* def) {
    auto* l = static_cast<Class3Level2*>(mem::alloc(sizeof(Class3Level2)));
    pooled_server_init(l, def, &g_class3_obj_vt2, 0);
    l->stride = 0x80;
    l->n_sized = 0x44;
    l->grow = 4;
    l->sized = nullptr;
    l->align = 0x10;
    l->_120 = 0x2200;
    return &l->hdr;
}

}  // namespace gowc::engine
