// SuperMedo God of War Collection PC - decompiled GOW1: class sets and the world (class 27). A class set
// (vtable 0x4d1830) is a manager that hands each object to one of its sub-managers, kept in banks of
// slots; ObjHdr::slot names the sub-manager. The world's sub-managers are the levels: it keeps a stack
// of the levels being loaded (the current one gets the new objects) and makes the default level first.
#include <cstdio>
#include <cstdlib>
#include <bit>
#include <cmath>
#include <cstring>
#include <utility>
#include "sdk/cxxrt.h"
#include "sdk/libc.h"
#include "gow1//engine/frame_registry.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"
#include "gow1/engine/level_file.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/engine/rb_tree.h"
#include "gow1/engine/system_class.h"
#include "gow1/engine/world_level.h"
#include "engine/engine/c30_level.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/model.h"
#include "gow1/game/hfsm.h"
#include "gow1/engine/anim_swap.h"
#include "gow1/engine/name_hash.h"
#include "sdk/libc.h"
#include "gow1/render/view.h"
#include "gow1/render/material.h"
#include "gow1/core/behavior_types.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/vfs.h"
namespace gowc::foe { u32 channel_play_index(u8* ch, u32 index, s32 a, s32 b); }   // 0x121d88 stance_speed.cpp

namespace gowc::engine { void node_level_pause_all(ObjClass* c); }   // world_class_b.cpp
namespace gowc::engine { void node_level_resume_all(ObjClass* c); }   // world_class_b.cpp
namespace gowc::engine { void c30_level_pause_all(ObjClass* c); }
namespace gowc::engine { void c30_record_done(ObjClass* c, void* rec, ObjHdr* o); }   // 0x1d729c c30_record_b.cpp
namespace gowc::engine { void c30_level_resume_all(ObjClass* c); }
namespace gowc::engine { void engine_empty_slot(); void* default_hfsm_create(behavior::BehaviorType*); }   // engine_slots_b.cpp 0x37f318, default_hfsm_b.cpp 0x380a14
extern "C" {
extern gowc::bep<gowc::mem::Pool> g_006d0978;   // the registry headers' pool (level_file.cpp)                    // the root manager table (destructors only)
// not decompiled yet
// the default level's own slots (vtable 0x4d6eb8)
extern gowc::bep<gowc::engine::ObjClass> g_00563984;
// the instances' default level (vtable 0x4d4d78)
// an instance level's own slots (vtable 0x4d4df0, over 0x4d4e68)
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step
// class 3's default level (vtable 0x4d4308, over the level base 0x4d1680; level_base.cpp)
// class 30's levels (vtable 0x4d7298)
// class 3's levels (vtable 0x4d4228, over the pooled manager 0x4d4380)
// class 23, the HFSMs: the default level (0x4d4518) and the "DefaultHFSM" behaviour type (0x4d4670)
// an HFSM level (vtable 0x4d4590, over the pooled manager 0x4d4380)
extern gowc::bep<gowc::behavior::BehaviorType> g_0056397c;
extern gowc::be<gowc::u32> g_006a2508;
extern gowc::be<gowc::u32> g_00698644;   // the next free child-list slot
extern gowc::u8 g_006d16c8[];            // class 30 factory table (14 objects)
}
namespace {
// a class slot that makes nothing (the PS3 shares one "return 0" body)
void* obj_class_alloc_none(gowc::engine::ObjClass*, gowc::engine::ObjHdr*) { return nullptr; }
}


namespace gowc::engine {
void light_bind_target(ObjHdr* o);   // pooled_server.cpp 0x187d98


// the class set and the world's closed slots (set, lset, sub_at, set_* .. world_resume_all): src/engine/engine/class_set.cpp

// world_slot_38: src/engine/engine/class_set.cpp

// the level's own objects of other classes are told when it is entered (slot 0x40) or left (0x44)

// @gow1 00391e68  a level starts loading: its heap, its registry frame, its objects' classes
void world_push(ObjClass* c, ObjHdr* level) {
    World* w = world(c);
    auto* l = reinterpret_cast<u8*>(level);   // the PS3 reads past a null level here; it never gets one
    ObjClass* lc = sub_of_hdr(level);
    mem::heap_push(ptr<bep<mem::Heap>>(addr_of(l) + 0x70)->get());
    sound_context_push(*reinterpret_cast<be<u32>*>(l + 0x48));
    auto& top = g_level_stacks.frame_top;
    top = s32(top) + 1;
    const u32 frame = *reinterpret_cast<be<u32>*>(l + 0x44);
    g_level_stacks.frames[s32(top)] = frame;
    vfs::g_vfs.owner = ptr<vfs::ListNode>(frame);   // new VFS objects register on the level's frame
    w->top = s32(w->top) + 1;
    w->levels[s32(w->top)] = lc;
    auto* head = reinterpret_cast<LevelLinkRing*>(reinterpret_cast<u8*>(lc) + 0x38);
    const u32 type = obj_type(lc->hdr.id);
    for (LevelLinkRing* r = head->next; r != head; r = r->next) {
        ObjClass* o = r->object;
        const u32 id = o->hdr.id;
        if (obj_type(id) != type) {
            ObjClass* m = g_006cffd0[obj_class(id)];
            m->vt->slot_40(m, &o->hdr);
        }
    }
}

// @gow1 00391594  the level done: its classes told, its frame and heap left; the level's header
ObjHdr* world_pop(ObjClass* c) {
    World* w = world(c);
    const s32 t = w->top;
    w->top = t - 1;
    ObjClass* lc = t < 0 ? nullptr : w->levels[t].get();   // (the PS3 reads through null when empty)
    auto* head = reinterpret_cast<LevelLinkRing*>(reinterpret_cast<u8*>(lc) + 0x38);
    const u32 type = obj_type(lc->hdr.id);
    for (LevelLinkRing* r = head->next; r != head; r = r->next) {
        const u32 sub = obj_type(r->object->hdr.id);
        if (sub != type) {
            ObjClass* m = g_006cffd0[sub];
            m->vt->slot_44(m);
        }
    }
    g_level_stacks.frame_top = s32(g_level_stacks.frame_top) - 1;
    ObjClass* wc = world_class();
    if (wc->vt->slot_48(wc)) {
        ObjClass* cur = w->levels[s32(w->top)];
        vfs::g_vfs.owner = ptr<vfs::ListNode>(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(cur) + 0x48));
    }
    sound_context_pop();
    mem::heap_pop();
    return hdr_of_sub(lc);
}

// world_current, world_pick: src/engine/engine/class_set.cpp

// ---- the default level (0x4d6eb8): its objects are the levels, each a manager of its own objects

// level_register: src/engine/engine/class_set.cpp

// levels_update_all and level_update_all (0x392018 / GOW2 0x42a124) moved to src/engine/engine/levels_update.cpp
//

// @gow1 001cea6c @gow2-twin 002baae0
u32 level_slot_38(ObjClass*) { return 0; }

// find_loaded_level, level_find_existing: src/engine/engine/class_set.cpp

// a level of the world (0x1a4 bytes, vtable 0x4d6f30): a system manager for the level's own objects, with
// the level heap its definition carries

// @gow1 001cf8bc @gow1 001cf59c  def: a world level definition (world_level_make_def, 0x64 bytes)
void world_level_construct(WorldLevel* l, const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    const u32 id = d[0];
    l->hdr.state = kObjStateNew;
    l->hdr.id = (id & 0x0fff0000) | (id & 0xffff) | 0x40000000;
    l->hdr.prev = nullptr;
    l->hdr.next = nullptr;
    l->hdr.guard = 0xdeadbeef;
    l->vt = &g_obj_class_root_vt;
    l->max_active = u32(d[3]);
    l->_1c = u32(d[2]);
    l->vt = &g_system_vt;
    l->_20 = -1;
    l->active_count = 0;
    l->hdr.guard = u32(d[4]);
    l->vt = &g_world_level_base_vt;
    l->ring.next = &l->ring;
    l->ring.prev = &l->ring;
    // its type is the definition's class: id = class << 16 | class (flag 0x40000000 kept)
    const u32 h = l->hdr.id;
    l->hdr.id = (h & 0xf000ffff) | (u32(*reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(def) + 2)) << 16);
    l->hdr.slot = 0xffff;
    l->_2c = 1;
    l->_30 = 0;
    l->vt = &g_world_level_vt;
    l->ring2.next = &l->ring2;
    l->ring2.prev = &l->ring2;
    l->instances.update = nullptr;
    l->instances.head = nullptr;
    instance_cache_init(&l->instances);
    for (auto& w : l->_50) w = 0;
    l->_68 = u32(d[0x13]);
    l->_6c = u32(d[0x14]);
    l->heap = ptr<mem::Heap>(d[0x18]);
    l->memory = ptr<u8>(d[0x17]);
    l->sounds = ptr<u8>(d[0x16]);
    l->registry = ptr<u8>(d[0x15]);
    ObjClass* wc = world_class();
    u32 nodes = world(wc)->_dc;
    if (!nodes) {
        if (u32 cur = wc->vt->slot_48(wc)) nodes = *ptr<be<u32>>(cur + 0x78);
    }
    l->nodes = nodes;
    world(world_class())->_dc = 0;
    for (auto& v : l->pools) v = nullptr;
    l->_1a0 = 0;
    l->_44 = 0;
    l->_19c = 0;
    l->outer = ptr<WorldLevel>(g_level_stacks.outer);
}

// @gow1 001cfad8  slot 0x4c: made on the level's own heap
ObjHdr* world_level_alloc(ObjClass*, const ObjDef* def) {
    mem::heap_push(ptr<mem::Heap>(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(def) + 0x60)));
    auto* l = static_cast<WorldLevel*>(mem::alloc(sizeof(WorldLevel)));
    world_level_construct(l, def);
    mem::heap_pop();
    return l ? &l->hdr : nullptr;
}

// @gow1 003971e8  a level's definition (0x64 bytes): the level-base definition, two more words, and the
// level heap being loaded; it is named after the record in the current level's frame (or the top frame)
ObjHdr* world_level_make_def(ObjClass*, void* rec, const ObjDef* def) {
    const char* name = static_cast<const char*>(rec) + 8;
    LevelHeap* lh = g_level_stacks.heaps[s32(g_level_stacks.heap_top)];
    auto* d = reinterpret_cast<const be<u32>*>(def);
    auto* o = static_cast<be<u32>*>(mem::alloc(100));
    const u32 id = d[0];
    o[2] = u32(d[2]);
    o[3] = u32(d[3]);
    o[4] = u32(d[4]);
    o[1] = 0u;
    o[0] = ((((id >> 16) & 0xfff) | 0x8000) << 16) | (id & 0xffff);
    o[5] = u32(d[5]);
    o[6] = 0u;
    std::strcpy(reinterpret_cast<char*>(o + 7), reinterpret_cast<const char*>(d + 6));
    std::strcpy(reinterpret_cast<char*>(o + 0xd), name);
    o[0x13] = u32(d[0xc]);
    o[0x14] = u32(d[0xd]);
    std::memcpy(o + 0x15, lh, sizeof(LevelHeap));   // +0x54
    ObjClass* wc = world_class();
    void* frame;
    if (!wc->vt->slot_48(wc)) {
        frame = top_frame();
    } else {
        frame = ptr<void>(*ptr<be<u32>>(wc->vt->slot_48(wc) + 0x4c));
        if (frame_has(frame, name)) {
            frame_set(frame, name, addr_of(o));
            return reinterpret_cast<ObjHdr*>(o);
        }
    }
    frame_register(frame, name, addr_of(o));
    return reinterpret_cast<ObjHdr*>(o);
}

// ---- a level's slot 0x58 (construct), level_base_construct_obj's pattern for levels whose ring, def and
// parent sit elsewhere: world levels (ring +0x38) and instance levels (ring +0x80)

static LevelLinkRing* ring_head(WorldLevel* l) { return reinterpret_cast<LevelLinkRing*>(&l->ring); }

// a new node at the front of a level's ring (as level_base's ring_add)
template <class L>
void level_ring_add(L* l, ObjClass* object) {
    LevelLinkRing* head = ring_head(l);
    auto* n = static_cast<LevelLinkRing*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->object = object;
    n->next = nullptr;
    LevelLinkRing* first = head->next;
    n->prev = head;
    head->next = n;
    n->next = first;
    first->prev = n;
}

// takes a slot in the level set's bank, hangs under its parent level and makes the objects its definition
// lists (inside it)
template <class L>
void level_construct_obj(ObjClass* c, ObjHdr* o, LevelObjDef* d) {
    auto* l = reinterpret_cast<L*>(sub_of_hdr(o));   // (the PS3 calls through a null level; never gets one)
    l->vt->register_class(reinterpret_cast<ObjClass*>(l));
    auto* lc = static_cast<LevelClass*>(c);
    ClassSet* w = ptr<ClassSet>(lc->world);
    ObjClass* ws = ptr<ObjClass>(lc->world);
    u32 slot;
    if (u32(w->free_count) == u32(w->free_used)) {
        Bank& b = w->banks.get()[u32(w->bank)];
        slot = b.count;
        b.items.get()[slot] = o;
        b.count = slot + 1;
    } else {
        slot = w->free_slots.get()[u32(w->free_used)];
        w->free_used = u32(w->free_used) + 1;
        w->banks.get()[u32(w->bank)].items.get()[slot] = o;
    }
    l->_20 = s32(slot);
    ObjClass* wc = world_class();
    l->parent = ptr<ObjClass>(wc->vt->slot_48(wc));
    l->hdr.slot = u16(c->hdr.slot);
    if (u32(d->unshared) == 0) d->level = o;
    l->def = d;
    if (d->parent[0] != 0 && ws->vt->slot_48(ws)) {
        L* parent;
        if (d->parent[0] == '*') {
            LevelSet* ls = reinterpret_cast<LevelSet*>(w);
            parent = reinterpret_cast<L*>(ls->levels[s32(ls->top)].get());
        } else {
            auto* pd = static_cast<LevelObjDef*>(find_named(d->parent));
            parent = pd && pd->level ? reinterpret_cast<L*>(sub_of_hdr(pd->level.get())) : nullptr;
        }
        // (an unknown name: the PS3 links into the ring offset of address 0; it never gets one)
        if (parent) level_ring_add(parent, reinterpret_cast<ObjClass*>(l));
    }
    auto* deps = static_cast<LevelLinkRing*>(d->deps.get());
    if (deps) {
        ws->vt->slot_40(ws, o);
        for (LevelLinkRing* n = deps->next; n != deps; n = n->next) {
            auto* od = reinterpret_cast<const ObjDef*>(n->object.get());   // a {next, prev, ObjDef*} ring
            ObjClass* m = g_006cffd0[obj_class(od->id)];
            ObjHdr* h = m->vt->create(m, od);
            if (s32(u32(od->id)) >= 0) {
                ObjClass* hm = obj_class_of(h);
                hm->vt->activate(hm, h);
            } else {
                // a level of another class: one of this level's, entered now
                level_ring_add(l, sub_of_hdr(h));
                if (obj_class(h->id) != obj_type(c->hdr.id)) {
                    ObjClass* hm = obj_class_of(h);
                    hm->vt->slot_40(hm, h);
                }
            }
        }
        ws->vt->slot_44(ws);
    }
}

// @gow1 001cea40  the six "current level" words cleared (up to the first empty one)
void world_level_notes_clear(WorldLevel* l) {
    for (auto& w : l->_50) {
        if (u32(w) == 0) return;
        w = 0;
    }
}

// @gow1 001ce98c  the first free of the level's six "current level" words takes cur (all six taken: dropped)
void world_level_note_current(WorldLevel* l, u32 cur) {
    for (auto& w : l->_50) {
        if (u32(w) == 0) {
            w = cur;
            return;
        }
    }
}

// @gow1 00397858  slot 0x58: and notes the set's current level
bool world_level_construct_obj(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    level_construct_obj<WorldLevel>(c, o, reinterpret_cast<LevelObjDef*>(const_cast<ObjDef*>(def)));
    ObjClass* ws = ptr<ObjClass>(static_cast<LevelClass*>(c)->world);
    if (u32 cur = ws->vt->slot_48(ws)) world_level_note_current(reinterpret_cast<WorldLevel*>(sub_of_hdr(o)), cur);
    return true;
}

static void activate_hdr(ObjHdr* h) {
    if (!h) return;
    ObjClass* m = obj_class_of(h);
    m->vt->activate(m, h);
}

// @gow1 001cfd08
void world_level_enter(WorldLevel* l) {
    ObjClass* m = obj_class_of(&l->hdr);
    m->vt->slot_40(m, &l->hdr);
    instance_cache_init(&l->instances);
    if (u32(l->_1a0)) {
        auto* def = ptr<ObjDef>(u32(l->_1a0));
        ObjClass* cm = g_006cffd0[obj_class(u32(def->id))];
        ObjHdr* h = cm->vt->create(cm, def);
        ObjClass* obj = sub_of_hdr(h);
        level_ring_add(l, obj);
        activate_hdr(h);
        ObjClass* sm = obj_class_of(&obj->hdr);
        sm->vt->slot_40(sm, &obj->hdr);
        l->_1a0 = 0;
    }
    LevelLinkRing* head = ring_head(l);
    for (LevelLinkRing* n = head->next; n != head; n = n->next) {
        ObjClass* child = n->object.get();
        if (!child) continue;
        const u16 cls = u16(obj_class(u32(child->hdr.id)));
        if (cls == 6) {
            for (ObjLink* link = child->active.get(); link; link = link->next.get()) {
                ObjHdr* o = obj_from_active_link(link);
                light_bind_target(o);
                ObjHdr* inner = *reinterpret_cast<bep<ObjHdr>*>(reinterpret_cast<u8*>(link) + 0xe0);
                if (inner && (u16(inner->state) & kObjStateActive) == 0) activate_hdr(inner);
            }
        } else if (cls == 8) {
            for (ObjLink* link = child->active.get(); link; link = link->next.get()) {
                auto* mat = reinterpret_cast<render::Material*>(obj_from_active_link(link));
                render::material_bind_linked(mat);
                ObjHdr* inner = mat->linked.get();
                if (inner && (mat->_43 & 1) && (u16(inner->state) & kObjStateActive) == 0) activate_hdr(inner);
            }
        }
    }
    world_class()->vt->slot_44(world_class());
}

// @gow1 001d0074
bool world_level_can_activate(ObjClass*, ObjHdr* o) {
    WorldLevel* l = o ? reinterpret_cast<WorldLevel*>(sub_of_hdr(o)) : nullptr;
    l->_30 = u32(l->_30) + 1;
    if (u16(o->state) & kObjStateActive) return false;
    LevelLinkRing* head = ring_head(l);
    for (LevelLinkRing* n = head->next; n != head; n = n->next) {
        if (ObjClass* child = n->object.get()) activate_hdr(&child->hdr);
    }
    world_level_enter(l);
    if (u32(l->_19c)) level_push_entered(g_00563984.get(), u32(l->_19c));
    return true;
}

// level_free_common moved to src/engine/engine/level_free.cpp (GOW2 inlines it too)

// @gow1 001cf200  slot 0x54: the level destroys itself, then its heap and the memory the heap was in go
void world_level_free(ObjClass*, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<WorldLevel*>(sub_of_hdr(o)) : nullptr;
    u8* memory = l->memory.get();
    mem::Heap* heap = l->heap.get();
    if (o) {
        ObjClass* lc = sub_of_hdr(o);
        lc->vt->destroy_self(lc);
    }
    mem::heap_destroy(heap);
    mem::free(memory);
}

namespace {
// a ring of 12-byte pool_12 nodes emptied (the nodes back to the pool, the head self-linked)
void self_ring_release(SelfRing* head) {
    for (SelfRing* n = head->next.get(); n != head;) {
        SelfRing* next = n->next.get();
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        n = next;
    }
    head->next = head;
    head->prev = head;
}
}  // namespace

// @gow1 003974f4 @gow2-twin 0042bd70  the world level base's destructor (table 0x4d6fa8): its ring's nodes, then 0x4d1770
void world_level_base_dtor(ObjClass* c) {
    auto* l = static_cast<WorldLevel*>(static_cast<System*>(reinterpret_cast<System*>(c)));
    self_ring_release(&l->ring);
    c->vt = &g_obj_class_root_vt;
}
// @gow1 00397410 @gow2-twin 0042be68
void world_level_base_destroy_self(ObjClass* c) {
    world_level_base_dtor(c);
    mem::free_checked(c);
}

// @gow1 001d0508 @gow1 001d086c  a world level's destructor (table 0x4d6f30): its name taken out of the level lookup (twice),
// its ring emptied, its manager's slot 0x40 told, the ring2 callbacks run ({fn, arg} records) and the ring
// emptied, its registry frame released and freed, the world's slot 0x44, its sound context's tree and block
// freed, the +0x44 block, every class's pool ring, the instance cache and map, then the base's
void world_level_dtor(ObjClass* c) {
    auto* l = reinterpret_cast<WorldLevel*>(c);
    u8* self = reinterpret_cast<u8*>(l);
    level_forget(self, reinterpret_cast<const char*>(l->def.get()) + 0x34);
    level_forget(self, reinterpret_cast<const char*>(l->def.get()) + 0x34);
    self_ring_release(&l->ring);
    ObjClass* mgr = g_006cffd0[obj_class(u32(l->hdr.id))].get();
    mgr->vt->slot_40(mgr, &l->hdr);
    SelfRing* r2 = &l->ring2;
    for (SelfRing* n = r2->next.get(); n != r2; n = n->next.get()) {
        const u32 rec = *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(n) + 8);
        const u32 fn = *ptr<be<u32>>(rec);       // (a PS3 function descriptor: here the function)
        const u32 arg = *ptr<be<u32>>(rec + 4);
        reinterpret_cast<void (*)(u32)>(uintptr_t(fn))(arg);
    }
    self_ring_release(r2);
    if (u8* reg = l->registry.get()) {
        vfs::frame_release(reinterpret_cast<vfs::ListNode*>(reg));
        mem::pool_free(g_006d0978.get(), reg);
    }
    ObjClass* w = world_class();
    w->vt->slot_44(w);
    if (u8* snd = l->sounds.get()) {
        auto* root = reinterpret_cast<bep<RbNode>*>(snd + 4);
        if (RbNode* n = root->get()) rb_free_subtree(root, n);
        mem::free_checked(snd);
    }
    mem::free_checked(ptr<void>(u32(l->_44)));
    for (auto& pr : l->pools) {
        PoolRing* head = pr.get();
        if (!head) continue;
        for (PoolRing* n = head->next.get(); n != head;) {
            PoolRing* next = n->next.get();
            mem::pool_free(mem::g_heaps.pool_12.get(), n);
            n = next;
        }
        head->prev = head;
        head->next = head;
        mem::free_checked(head);
    }
    instance_cache_destroy(&l->instances);
    if (l->instances.head) skipmap_free(&l->instances);
    self_ring_release(r2);
    l->vt = &g_world_level_base_vt;
    world_level_base_dtor(c);
}
// @gow1 001d0bd0
void world_level_destroy_self(ObjClass* c) {
    world_level_dtor(c);
    mem::free_checked(c);
}

// @gow1 001cf7b8  every class's pool ring taken down: each ring's pools destroyed, its nodes given back, the
// head freed and the slot cleared
void world_level_pools_destroy(WorldLevel* l) {
    for (auto& pr : l->pools) {
        PoolRing* head = pr.get();
        if (!head) continue;
        if (head->next.get() != head) {
            for (PoolRing* n = head->next.get(); n != head;) {
                PoolRing* next = n->next.get();
                mem::pool_destroy(n->pool.get());
                n = next;
            }
            head = pr.get();
            if (!head) {   // (a pool's destruction cleared it)
                pr = nullptr;
                continue;
            }
            for (PoolRing* n = head->next.get(); n != head;) {
                PoolRing* next = n->next.get();
                mem::pool_free(mem::g_heaps.pool_12.get(), n);
                n = next;
            }
        }
        head->prev = head;
        head->next = head;
        mem::free_checked(head);
        pr = nullptr;
    }
}

void instance_level_detach_all(ObjClass* level);   // 0x15fdac below
void light_target_forget(ObjHdr* light);          // 0x187d1c pooled_server.cpp
}  // namespace gowc::engine
namespace gowc::render { struct Material; void material_free_layer_buffers(Material* m); }   // 0x1e21e0
namespace gowc::engine {

// @gow1 001d01c0  a world level emptied in place, to be kept loaded (level_slot_keep): its manager's slot
// 0x40 told, marked (state bit 2), its instance cache dropped; every instance level's attached instances
// detached; then over its ring: the light levels (class 6) forget their targets, the material levels
// (class 8) free their layer buffers, and each instance level (class 1) is noted (+0x1a0: its definition),
// taken out of the ring and destroyed. Then the world's slot 0x44, the +0x19c object's +0x48 slot 0x38, the
// +0x44 block freed, the pools taken down, and the state's low two bits cleared
void world_level_empty(WorldLevel* l) {
    ObjClass* mgr = g_006cffd0[obj_class(u32(l->hdr.id))].get();
    mgr->vt->slot_40(mgr, &l->hdr);
    l->hdr.state = u16(u16(l->hdr.state) | 2);
    instance_cache_destroy(&l->instances);
    SelfRing* head = &l->ring;
    for (SelfRing* n = head->next.get(); n != head; n = n->next.get()) {
        auto* o = ptr<ObjClass>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(n) + 8)));
        if (obj_class(u32(o->hdr.id)) == 1) instance_level_detach_all(o);
    }
    for (SelfRing* n = head->next.get(); n != head;) {
        auto* o = ptr<ObjClass>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(n) + 8)));
        SelfRing* next = n->next.get();
        const u32 cls = obj_class(u32(o->hdr.id));
        if (cls == 6) {
            for (ObjLink* k = o->active.get(); k;) {
                light_target_forget(obj_from_active_link(k));
                k = k->next.get();
            }
        } else if (cls == 8) {
            for (ObjLink* k = o->active.get(); k;) {
                render::material_free_layer_buffers(reinterpret_cast<render::Material*>(obj_from_active_link(k)));
                k = k->next.get();
            }
        } else if (cls == 1) {
            l->_1a0 = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(o) + 0x7c));   // its definition
            // its ring node (the first that holds it), unlinked and given back
            SelfRing* found = nullptr;
            for (SelfRing* m = head->next.get(); m != head; m = m->next.get()) {
                if (u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(m) + 8)) == addr_of(o)) {
                    found = m;
                    break;
                }
            }
            // (none found: the PS3 unlinks address 0)
            SelfRing* prev = found->prev.get();
            prev->next = found->next.get();
            SelfRing* after = found->next.get();
            found->next = nullptr;
            after->prev = prev;
            found->prev = nullptr;
            mem::pool_free(mem::g_heaps.pool_12.get(), found);
            ObjClass* m = obj_class_of(&o->hdr);
            m->vt->destroy(m, &o->hdr);
        }
        n = next;
    }
    ObjClass* w = world_class();
    w->vt->slot_44(w);
    if (u32 x = u32(l->_19c)) {
        if (u32 y = u32(*ptr<be<u32>>(x + 0x48))) vcall<void>(ptr<void>(y), 14);
    }
    mem::free_checked(ptr<void>(u32(l->_44)));
    l->_44 = 0;
    world_level_pools_destroy(l);
    l->hdr.state = u16(u16(l->hdr.state) & ~3u);
}

// @gow1 00397584  slot 0x5c: the instance cache always freed; the last definition gone (_2c), the common
// free (level_free_common)
bool world_level_can_free(ObjClass* c, ObjHdr* o) {
    WorldLevel* l = o ? reinterpret_cast<WorldLevel*>(sub_of_hdr(o)) : nullptr;
    instance_cache_destroy(&l->instances);
    l->_2c = u32(l->_2c) - 1;
    if (u32(l->_2c) != 0) return false;
    level_free_common(c, o, ring_head(l), s32(l->_20), l->def.get());
    return true;
}

// @gow1 001cfb4c  slot 0x60: a world level is let go only by its last user: then its objects still active
// are deactivated and it leaves the default level's entered list (while others use it: false, and a level
// marked for destruction counts one user less in _2c)
bool world_level_can_deactivate(ObjClass*, ObjHdr* o) {
    WorldLevel* l = o ? reinterpret_cast<WorldLevel*>(sub_of_hdr(o)) : nullptr;
    l->_30 = u32(l->_30) - 1;
    if (u32(l->_30) != 0) {
        if (u16(o->state) & kObjStateDestroy) l->_2c = u32(l->_2c) - 1;
        return false;
    }
    LevelLinkRing* head = ring_head(l);
    for (LevelLinkRing* n = head->next; n != head;) {
        LevelLinkRing* next = n->next;
        ObjClass* child = n->object.get();
        ObjHdr* h = child ? &child->hdr : nullptr;
        if (h && (u16(h->state) & kObjStateActive)) {   // (the PS3 reads a null one at 4)
            ObjClass* m = obj_class_of(h);
            m->vt->deactivate(m, h);
        }
        n = next;
    }
    level_pop_entered(g_00563984.get(), u32(l->_19c));
    return true;
}

// @gow1 00391424 @gow2-twin 004292f8  slot 0x60 of the world level base (0x4d6658; no table refers to it any more): the last user
// (_30) deactivates the ring's active objects (the entered list is left alone, unlike 0x1cfb4c's); while
// others use it: false (a level marked for destruction: _2c one less)
bool world_level_base_can_deactivate(ObjClass*, ObjHdr* o) {
    WorldLevel* l = o ? reinterpret_cast<WorldLevel*>(sub_of_hdr(o)) : nullptr;
    l->_30 = u32(l->_30) - 1;
    if (u32(l->_30) != 0) {
        if (u16(o->state) & kObjStateDestroy) l->_2c = u32(l->_2c) - 1;
        return false;
    }
    LevelLinkRing* head = ring_head(l);
    for (LevelLinkRing* n = head->next; n != head;) {
        LevelLinkRing* next = n->next;
        ObjClass* child = n->object.get();
        ObjHdr* h = child ? &child->hdr : nullptr;
        if (h && (u16(h->state) & kObjStateActive)) {   // (the PS3 reads a null one at 4)
            ObjClass* m = obj_class_of(h);
            m->vt->deactivate(m, h);
        }
        n = next;
    }
    return true;
}

const ObjClassVt g_default_level_vt = {   // @gow1 004d6eb8 @gow2-twin 005174c0
    level_base_dtor, level_base_destroy_self, level_register, level_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(world_level_make_def),
    obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_slot_38, obj_class_slot_3c,
    obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, world_level_alloc, obj_class_slot_50, world_level_free,
    world_level_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(world_level_can_free), world_level_can_deactivate, world_level_can_activate, level_find_existing,
};

// world_make_default: src/engine/engine/class_set.cpp

// ---- class 1, the instances (0x4d4d10 over 0x4d5048): levels whose objects ring at +0x80

// instance_set_dtor .. instance_level_register (tell_level_classes, instance_set_push / pop):
// src/engine/engine/instance_sets.cpp
void tell_level_classes(ObjClass* lvl, bool enter);
void instance_set_dtor(ObjClass* c);
void instance_set_destroy_self(ObjClass* c);
void instance_set_push(ObjClass* c, ObjHdr* level);
ObjHdr* instance_set_pop(ObjClass* c);
void instance_level_dtor(ObjClass* c);
void instance_level_destroy_self(ObjClass* c);
void instance_level_register(ObjClass*);

// moved to src/engine/engine/levels_update.cpp: instance_level_update_all (0x386bf0 / 0x384300)
// instance_level_find_existing: src/engine/engine/class_set.cpp

// instance_level_def_swap: src/engine/engine/class_set.cpp
void instance_level_def_swap(ObjDef* def);

// @gow1 0015da94  an instance level's definition (0x50 bytes): the level-base definition and the word +0x30
ObjHdr* instance_level_make_def(ObjClass*, void* rec, ObjDef* def) {
    instance_level_def_swap(def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    auto* o = static_cast<be<u32>*>(mem::alloc(0x50));
    const u32 id = d[0];
    o[2] = u32(d[2]);
    o[3] = u32(d[3]);
    o[4] = u32(d[4]);
    o[1] = 0u;
    o[0] = ((((id >> 16) & 0xfff) | 0x8000) << 16) | (id & 0xffff);
    o[5] = u32(d[5]);
    o[6] = 0u;
    std::strcpy(reinterpret_cast<char*>(o + 7), reinterpret_cast<const char*>(d + 6));
    std::strcpy(reinterpret_cast<char*>(o + 0xd), static_cast<const char*>(rec) + 8);
    o[0x13] = u32(d[0xc]);
    return reinterpret_cast<ObjHdr*>(o);
}

// @gow1 0037f774  from l, the outermost level's pool ring for a class (the PS3 passes a level's outer)
PoolRing* world_pools(WorldLevel* l, u32 cls) {
    while (l->outer) l = l->outer;
    return l->pools[cls];
}

// @gow1 001ceb58  a pool made on the outermost level's heap (each outer level's heap current in turn),
// added at the end of the class's ring there
mem::Pool* world_pool_create(WorldLevel* l, u32 cls, u32 size, u32 count, u16 grow, u32 align) {
    if (WorldLevel* outer = l->outer) {
        mem::heap_push(outer->heap);
        mem::Pool* p = world_pool_create(outer, cls, size, count, grow, align);
        mem::heap_pop();
        return p;
    }
    if (!l->pools[cls]) {
        auto* head = static_cast<PoolRing*>(mem::alloc(8));
        head->next = head;
        head->prev = head;
        l->pools[cls] = head;
    }
    mem::Pool* p = mem::pool_create(mem::heap_current(), size, count, grow, align);
    PoolRing* head = l->pools[cls];
    auto* n = static_cast<PoolRing*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->pool = p;
    PoolRing* last = head->prev;
    n->next = head;
    head->prev = n;
    n->prev = last;
    last->next = n;
    return p;
}

// (inlined in the managers that share a pool through the world: 0x13c710, 0x15e66c, the camera server)
mem::Pool* world_shared_pool(u32 cls, u32 size, u32 count, u16 grow, u32 align) {
    ObjClass* wc = world_class();
    auto* w = ptr<WorldLevel>(wc->vt->slot_48(wc));
    PoolRing* ring = w->outer ? world_pools(w->outer, cls) : w->pools[cls].get();
    return ring ? ring->next->pool.get() : world_pool_create(w, cls, size, count, grow, align);
}

// heap_buffer_base_dtor .. heap_buffer_destroy_self, g_heap_buffer_vt, g_heap_buffer_base_vt:
// src/engine/engine/heap_buffer.cpp

// @gow1 0015f924  the instance level object's update_all: the instances of its tree (depth first, the same
// explicit stack as c4_update_all) that are being killed or destroyed (state bits 0/1, not bit 4) are
// collected and then deactivated through slot 0x20
void instance_level_obj_update_all(ObjClass* c) {
    struct Frame {
        bep<LevelNodeRing> head, pos;
    };
    Frame stack[16];
    s32 top = -1;
    const bool skip_children = false;   // (a local the PS3 code clears and never sets)
    Instance* dying[64];
    s32 count = 0;
    LevelNodeRing* root = static_cast<LevelNode*>(reinterpret_cast<NodeLevel*>(c)->root.get())->children.get();
    if (root && root->next.get() != root) {
        top = 0;
        stack[0].head = root;
        stack[0].pos = root->next.get();
    }
    while (top >= 0) {
        Instance* in = stack[top].pos->node.get();
        LevelNodeRing* kids = static_cast<LevelNodeRing*>(in->scene_list.get());
        if (!skip_children && kids && kids->next.get() != kids) {
            ++top;
            stack[top].head = kids;
            stack[top].pos = kids->next.get();
        } else {
            stack[top].pos = stack[top].pos->next.get();
            while (stack[top].pos.get() == stack[top].head.get()) {
                if (--top < 0) break;
                stack[top].pos = stack[top].pos->next.get();
            }
        }
        const u16 st = in->state;
        if (!(st & 0x10) && (st & 3)) dying[count++] = in;
    }
    for (s32 i = 0; i < count; ++i) c->vt->deactivate(c, dying[i]);
}

static LevelLinkRing* ring_head(NodeLevel* l) { return reinterpret_cast<LevelLinkRing*>(&l->ring_next); }

// node_level_dtor (0x387758) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
void node_level_dtor(ObjClass* c);
// node_level_destroy_self (0x3879e8) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
void node_level_destroy_self(ObjClass* c);

void instance_level_obj_register(ObjClass* c);
u32 instance_level_obj_root_def(ObjClass* c);
ObjHdr* instance_obj_alloc(ObjClass* c, const ObjDef* def);
bool instance_obj_construct(ObjClass* c, ObjHdr* o, const ObjDef* def);
bool instance_obj_activate(ObjClass* c, ObjHdr* o);
bool instance_obj_deactivate(ObjClass* c, ObjHdr* o);
void instance_obj_destroy(ObjClass* c, ObjHdr* o);
void instance_obj_free(ObjClass* c, ObjHdr* o);
bool instance_obj_can_free(ObjClass* c, ObjHdr* o);
bool instance_obj_can_deactivate(ObjClass* c, ObjHdr* o);
bool instance_obj_can_activate(ObjClass* c, ObjHdr* o);
// instance_level_obj_shutdown (0x388b6c) moved to src/engine/engine/instance_level.cpp (GOW2 0x421164)
void instance_level_obj_shutdown(ObjClass* c);

const ObjClassVt g_instance_level_obj_vt = {   // @gow1 004d4df0 @gow2-twin 00515b88
    node_level_dtor, node_level_destroy_self, instance_level_obj_register, instance_level_obj_update_all, instance_level_obj_shutdown, obj_class_create, instance_obj_activate, obj_class_update,
    instance_obj_deactivate, instance_obj_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(instance_record_load), obj_class_slot_2c, reinterpret_cast<void (*)(gowc::engine::ObjClass*)>(gowc::engine::node_level_pause_all), reinterpret_cast<void (*)(gowc::engine::ObjClass*)>(gowc::engine::node_level_resume_all), instance_level_obj_root_def, obj_class_slot_3c,
    obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, instance_obj_alloc, obj_class_slot_50, instance_obj_free, instance_obj_construct,
    reinterpret_cast<bool (*)(ObjClass*)>(instance_obj_can_free), instance_obj_can_deactivate, instance_obj_can_activate, obj_class_find_existing,
};

// (inlined in 0x15e66c and 0x383734; the bases' tables 0x4d4f58, 0x4d4ee0 are set on the way)
void node_level_init(NodeLevel* l, const ObjDef* def, const ObjClassVt* vt) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    l->hdr.id = (u32(def->id) & 0x0fffffff) | 0x40000000;
    l->hdr.state = kObjStateNew;
    l->hdr.prev = nullptr;
    l->hdr.next = nullptr;
    l->max_active = u32(d[3]);
    l->_1c = u32(d[2]);
    l->_20 = -1;
    l->node_top = -1;
    l->root = nullptr;
    l->_70 = 0;
    l->hdr.guard = u32(d[4]);
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring_next);
    l->ring_next = head;
    l->ring_prev = head;
    l->hdr.id = (u32(l->hdr.id) & 0xf000ffff) | (obj_class(def->id) << 16);   // type = its own class
    l->_78 = 0;
    l->_74 = 1;
    l->vt = vt;
    l->hdr.slot = 0xffff;
}

// @gow1 0015e66c @gow1 0015de04
void instance_level_construct(InstanceLevel* l, const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    node_level_init(l, def, &g_instance_level_obj_vt);
    ObjClass* wc = world_class();
    auto* w = ptr<WorldLevel>(wc->vt->slot_48(wc));
    PoolRing* ring = w->outer ? world_pools(w->outer, 1) : w->pools[1].get();
    if (!ring) {
        l->pools[0] = world_pool_create(w, 1, 0x108, 0, 0x20, 0x10);
        l->pools[1] = world_pool_create(w, 1, 0xa0, 0, 0x20, 0x10);
        l->pools[2] = world_pool_create(w, 1, 8, 0, 0x20, 4);
    } else {
        PoolRing* n = ring->next;
        l->pools[0] = n->pool;
        l->pools[1] = n->next->pool;
        l->pools[2] = n->next->next->pool;
    }
    l->_98 = u32(d[0x13]);
    l->_a0 = 0;
    l->_9c = 0;
}

// @gow1 00383e30  slot 0x58 (class 4's default level)
bool node_level_construct_obj(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    level_construct_obj<NodeLevel>(c, o, reinterpret_cast<LevelObjDef*>(const_cast<ObjDef*>(def)));
    return true;
}

// ---- class 30's levels (0x7c bytes): their own ring at +0x70, a shared pool of 12-byte nodes

// struct C30Level: src/engine/engine/c30_level.h
static LevelLinkRing* ring_head(C30Level* l) { return reinterpret_cast<LevelLinkRing*>(&l->ring_next); }

// c30_level_can_activate, c30_level_can_free, c30_level_can_deactivate: src/engine/engine/c30_level.cpp

// @gow1 0039e1f0  slot 8: nothing
void c30_level_register(ObjClass*) {}

// class 30 record (slot 28): byte-swap the payload header, then the factory for obj_type(id)
namespace {
void c30_swap16(u8* p) { std::swap(p[0], p[1]); }
void c30_swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
}

// @gow1 001d7f1c
ObjHdr* c30_record_load(ObjClass*, void*, void* payload) {
    auto* p = static_cast<u8*>(payload);
    c30_swap32(p + 4);
    c30_swap16(p + 8);
    c30_swap16(p + 0xa);
    c30_swap32(p + 0xc);
    for (u32 i = 0; i < 16; ++i) c30_swap32(p + 0x10 + i * 4);
    c30_swap32(p + 0x50);
    u32 id = *reinterpret_cast<be<u32>*>(p);
    void* fact = reinterpret_cast<bep<void>*>(g_006d16c8 + obj_type(id) * 4 + 4)->get();
    return vcall<ObjHdr*>(fact, 0, p);
}

// c30_obj_alloc (0x1d7230) moved to src/engine/engine/c30_level.cpp (GOW2 shares it)
ObjHdr* c30_obj_alloc(ObjClass*, const ObjDef* def);

// c30_obj_can_activate (0x1d69c8) moved to src/engine/engine/c30_level.cpp (GOW2 shares it)
bool c30_obj_can_activate(ObjClass*, ObjHdr* o);

// c30_bind_type_list (0x1d68ec) moved to src/engine/engine/c30_level.cpp (GOW2 shares it)
void c30_bind_type_list(be<u32>* lists, u32 type);

// @gow1 0039eae0  slot 0x18: append onto the per-type list at +0x24
bool c30_obj_activate(ObjClass* c, ObjHdr* o) {
    auto* l = reinterpret_cast<C30Level*>(c);
    if (u32(l->_60) >= u32(l->max_active)) return false;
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

// c30_obj_update_all (0x1d6b00) moved to src/engine/engine/c30_level.cpp (GOW2 shares it)
void c30_obj_update_all(ObjClass* c);

// c30_obj_can_deactivate (0x1d6a64) moved to src/engine/engine/c30_level.cpp (GOW2 shares it)
bool c30_obj_can_deactivate(ObjClass*, ObjHdr* o);

// c30_obj_free (0x1d6970) moved to src/engine/engine/c30_level.cpp (GOW2 shares it)
void c30_obj_free(ObjClass*, ObjHdr* o);

// @gow1 0039e284  slot 0x24: freed when it may be
void c30_obj_destroy(ObjClass* c, ObjHdr* o) {
    if (reinterpret_cast<bool (*)(ObjClass*, ObjHdr*)>(c->vt->can_free)(c, o)) c->vt->free(c, o);
}

// c30_obj_deactivate (0x39e8e0) moved to src/engine/engine/c30_level.cpp (GOW2 shares it)
bool c30_obj_deactivate(ObjClass* c, ObjHdr* o);

// c30_type_lists_free (0x1d73b4) moved to src/engine/engine/c30_level.cpp (GOW2 shares it)
void c30_type_lists_free(C30Level* l);

// c30_obj_dtor (0x1d7d6c) moved to src/engine/engine/c30_level.cpp (GOW2 shares it)
void c30_obj_dtor(ObjClass* c);
// c30_obj_destroy_self (0x1d7bec) moved to src/engine/engine/c30_level.cpp (GOW2 shares it)
void c30_obj_destroy_self(ObjClass* c);

// c30_obj_shutdown (0x39f150) moved to src/engine/engine/c30_level.cpp (GOW2 0x42e6f8)
void c30_obj_shutdown(ObjClass* c);

const ObjClassVt g_c30_obj_vt = {   // @gow1 004d7298 @gow2-twin 005179a8 (over 0x4d76c8 and 0x4d7740)
    c30_obj_dtor, c30_obj_destroy_self, c30_level_register, c30_obj_update_all, c30_obj_shutdown, obj_class_create,
    c30_obj_activate, obj_class_update, c30_obj_deactivate, c30_obj_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(c30_record_load),
    reinterpret_cast<void (*)(ObjClass*)>(c30_record_done),
    reinterpret_cast<void (*)(gowc::engine::ObjClass*)>(gowc::engine::c30_level_pause_all), reinterpret_cast<void (*)(gowc::engine::ObjClass*)>(gowc::engine::c30_level_resume_all), obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, c30_obj_alloc, obj_class_alloc_none, c30_obj_free, c4_obj_construct, obj_class_can_free,
    c30_obj_can_deactivate, c30_obj_can_activate, obj_class_find_existing,
};

// @gow1 001d7a7c  slot 0x4c  (@gow1 001d7898 @gow1 001d744c the constructor)
ObjHdr* c30_level_alloc(ObjClass*, const ObjDef* def) {
    auto* l = static_cast<C30Level*>(mem::alloc(sizeof(C30Level)));
    auto* d = reinterpret_cast<const be<u32>*>(def);
    l->hdr.id = (u32(def->id) & 0x0fffffff) | 0x40000000;
    l->hdr.state = kObjStateNew;
    l->hdr.prev = nullptr;
    l->hdr.next = nullptr;
    l->max_active = u32(d[3]);
    l->_1c = u32(d[2]);
    l->_20 = -1;
    l->nodes = nullptr;
    for (auto& w : l->_24) w = 0;
    l->_60 = 0;
    l->hdr.guard = u32(d[4]);
    auto* head = ring_head(l);
    l->ring_prev = head;
    l->ring_next = head;
    l->hdr.id = (u32(l->hdr.id) & 0xf000ffff) | (obj_class(def->id) << 16);   // type = its own class
    l->active_refs = 0;
    l->refs = 1;
    l->hdr.slot = 0xffff;
    l->vt = &g_c30_obj_vt;
    l->nodes = world_shared_pool(30, 0xc, 0, 0x10, 8);
    return &l->hdr;
}

// @gow1 0039fc8c  slot 0x58
bool c30_level_construct_obj(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    level_construct_obj<C30Level>(c, o, reinterpret_cast<LevelObjDef*>(const_cast<ObjDef*>(def)));
    return true;
}

// c30_level_find_existing: src/engine/engine/c30_level.cpp

void NodeWalk::advance() {
    if (enter(ptr<LevelNodeRing>(addr_of(node()->scene_list.get())))) return;
    // the next sibling, backing up as rings end
    stack[top].cursor = stack[top].cursor->next;
    while (stack[top].cursor == stack[top].head) {
        if (--top < 0) return;
        stack[top].cursor = stack[top].cursor->next;
    }
}

static LevelNodeRing* level_tree(InstanceLevel* l) { return ptr<LevelNode>(addr_of(l->root.get()))->children; }
static const InstanceDef* idef(Instance* in) { return reinterpret_cast<const InstanceDef*>(in->def.get()); }

// @gow1 00160004
Instance* instance_level_find_node(InstanceLevel* l, ObjClass* parent, u16 node_id) {
    if (l->parent.get() != parent) return nullptr;
    for (NodeWalk w(level_tree(l)); !w.done(); w.advance())
        if (u16(idef(w.node())->node_id) == node_id) return w.node();
    return nullptr;
}

// @gow1 0015d7ac @gow2-twin 00252be0  the instance level of a default level made in this world level with this key (its
// definition's +0x4c; null: none)
InstanceLevel* instance_level_find(LevelClass* l, ObjClass* world, u32 key) {
    for (u32 link = addr_of(l->active.get()); link != 0; link = u32(*ptr<be<u32>>(link))) {
        auto* il = link == 8 ? nullptr : ptr<InstanceLevel>(link - 0xc);
        if (il->parent.get() == world && u32(il->_98) == key) return il;
    }
    return nullptr;
}

// level_class_first (0x1cf33c) and level_class_next (0x1cf1bc) moved to src/engine/engine/class_set.cpp
// level_class_find: src/engine/engine/class_set.cpp

// @gow1-inline (0x1f3a8)  the instances instance_set_nth counts over: class 1's default level's instance
// levels' _70, added up
u32 instance_set_count(ObjClass* set_class) {
    LevelSet* ls = lset(set_class);
    ObjClass* base = sub_at(ls, ls->base_slot);
    u32 n = 0;
    for (ObjLink* k = base->active.get(); k; k = k->next.get())
        n += u32(reinterpret_cast<InstanceLevel*>(sub_of_hdr(obj_from_active_link(k)))->_70);
    return n;
}

// @gow1 0015fb50  the i-th instance of class 1's default level's instance levels (each counts _70), in the
// pre-order of its tree (null: past the end, or the level's tree is empty)
Instance* instance_set_nth(ObjClass* set_class, u32 i) {
    LevelSet* ls = lset(set_class);
    ObjClass* base = sub_at(ls, ls->base_slot);
    InstanceLevel* l = nullptr;
    for (ObjLink* k = base->active.get();; k = k->next.get()) {
        if (!k) return nullptr;
        l = reinterpret_cast<InstanceLevel*>(sub_of_hdr(obj_from_active_link(k)));
        if (i < u32(l->_70)) break;
        i -= u32(l->_70);
    }
    u32 n = 0;
    for (NodeWalk w(level_tree(l)); !w.done(); w.advance(), ++n)
        if (n == i) return w.node();
    return nullptr;
}

// @gow1 00160238
void instance_level_place(InstanceLevel* l) {
    Instance* outside[32];   // placed under the default context's level: told again at the end
    s32 outside_count = 0;
    for (NodeWalk w(level_tree(l)); !w.done();) {
        Instance* n = w.node();
        w.advance();
        if (n->owner) continue;
        const s16 to = idef(n)->attach_to;
        if (to < 0) continue;
        // its parent: another instance of this level with that id, else one of the default context's level
        Instance* target = nullptr;
        for (NodeWalk f(level_tree(l)); !f.done(); f.advance()) {
            Instance* m = f.node();
            if (m != n && u16(idef(m)->node_id) == u16(to)) {
                target = m;
                break;
            }
        }
        if (!target) {
            auto* d = ptr<LevelObjDef>(frame_find(current_frame(), "CXT_Default"));
            if (d && d->level) {
                auto* cxt = reinterpret_cast<InstanceLevel*>(sub_of_hdr(d->level.get()));
                target = instance_level_find_node(cxt, l->parent, u16(to));
                outside[outside_count++] = n;
            }
            // (none: the PS3 attaches to null and crashes)
        }
        const u16 joint = idef(n)->attach_joint;
        instance_attach(target, n, s16(joint));
        // the target's class 3 object is updated with its +0x3c cleared (then put back, as k * x / k)
        if (void* link = target->children[child_slot(3)].get()) {
            if (Obj* o = obj_from_link(link)) {
                auto& v = *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(o) + 0x3c);
                const f32 k = g_0052b750;
                const f32 keep = (k * f32(v)) / k;
                v = 0.0f;
                anim_player_update(o);
                v = keep;
            }
        }
        // its local matrix, so far in the level's space, becomes relative to the joint
        Model* model = target->model;
        if (u64(model->stamp) != u64(g_xform_stamp)) model_update(model, g_xform_stamp);
        const Mat4 at = model->world_joints.get()[joint];
        const Mat4 local = n->local;
        Mat4 to_joint, rel;
        render::mat4_inverse_affine(&to_joint, &at);
        render::mat4_mul(&rel, &local, &to_joint);
        n->local = rel;
        node_touch(n);
    }
    // then every instance of the level, and those placed outside it, hears it is placed
    for (NodeWalk w(level_tree(l)); !w.done();) {
        Instance* n = w.node();
        w.advance();
        InstanceEvent ev{};
        ev.type = kEventPlaced;
        instance_notify(n, addr_of(&ev));
    }
    for (s32 i = 0; i < outside_count; ++i) {
        InstanceEvent ev{};
        ev.type = kEventPlaced;
        instance_notify(outside[i], addr_of(&ev));
    }
}

// @gow1 0015fdac  an instance level's attached instances (attach_to set and an owner) detached from their
// owners (collected first, in the tree's pre-order), then the same for each instance level in its ring
void instance_level_detach_all(ObjClass* level) {
    auto* l = reinterpret_cast<InstanceLevel*>(level);
    Instance* attached[32];
    s32 count = 0;
    for (NodeWalk w(level_tree(l)); !w.done();) {
        Instance* n = w.node();
        w.advance();
        if (s16(idef(n)->attach_to) >= 0 && n->owner) attached[count++] = n;
    }
    for (s32 i = 0; i < count; ++i) instance_detach(attached[i]->owner.get(), attached[i]);
    auto* head = ptr<LevelLinkRing>(addr_of(l) + 0x80);
    for (LevelLinkRing* n = head->next.get(); n != head;) {
        ObjClass* o = n->object.get();
        LevelLinkRing* next = n->next.get();
        if (obj_class(u32(o->hdr.id)) == 1) instance_level_detach_all(o);
        n = next;
    }
}

// @gow1 00160d48  slot 0x58: then places its instances
bool instance_level_construct_obj(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    node_level_construct_obj(c, o, def);
    instance_level_place(reinterpret_cast<InstanceLevel*>(sub_of_hdr(o)));
    return true;
}

// a group's child-def ring: {next, prev, ObjDef*} at def+4; groups chain through def+8
struct ChildDefRing {
    bep<ChildDefRing> next, prev;
    bep<const ObjDef> def;
};

static InstanceSet* instance_set() { return reinterpret_cast<InstanceSet*>(g_006cffd0[kClassInstance].get()); }

static void instance_obj_create_child(Instance* in, const ObjDef* def) {
    const u32 cls = obj_class(u32(def->id));
    ObjClass* m = g_006cffd0[cls];
    instance_add_child(in, static_cast<Obj*>(m->vt->create(m, def)));
}

// @gow1 0015d6d0  (GOW2 0x252654: src/gow2/engine/instance2.cpp)  slot 0x4c: a 0x108-byte Instance from pools[0]
ObjHdr* instance_obj_alloc(ObjClass* c, const ObjDef* def) {
    auto* l = reinterpret_cast<InstanceLevel*>(c);
    auto* in = static_cast<Instance*>(mem::pool_alloc(l->pools[0].get()));
    instance_construct(in, def, c);
    return in;
}

// @gow1 0015e2c4  slot 0x58: non-script children, reset, then class 4 and 23
bool instance_obj_construct(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    auto* in = static_cast<Instance*>(o);
    o->slot = u16(s32(c->_20));
    instance_set()->_d8 = addr_of(o);
    if (!def) {
        instance_reset(in, 1);
    } else {
        for (const ObjDef* group = def; group;) {
            ChildDefRing* head =
                (*reinterpret_cast<const bep<ChildDefRing>*>(reinterpret_cast<const u8*>(group) + 4)).get();
            if (head) {
                for (ChildDefRing* n = head->next; n != head; n = n->next) {
                    const ObjDef* cd = n->def;
                    const u32 cls = obj_class(u32(cd->id));
                    if (cls != kClassScript && cls != kClassList23) instance_obj_create_child(in, cd);
                }
            }
            group = (*reinterpret_cast<const bep<const ObjDef>*>(reinterpret_cast<const u8*>(group) + 8)).get();
        }
        instance_reset(in, 1);
        for (const ObjDef* group = def; group;) {
            ChildDefRing* head =
                (*reinterpret_cast<const bep<ChildDefRing>*>(reinterpret_cast<const u8*>(group) + 4)).get();
            if (head) {
                for (ChildDefRing* n = head->next; n != head; n = n->next) {
                    const ObjDef* cd = n->def;
                    const u32 cls = obj_class(u32(cd->id));
                    if (cls != kClassScript && cls != kClassList23) continue;
                    instance_set()->_d8 = addr_of(o);
                    instance_obj_create_child(in, cd);
                }
            }
            group = (*reinterpret_cast<const bep<const ObjDef>*>(reinterpret_cast<const u8*>(group) + 8)).get();
        }
    }
    instance_set()->_d8 = 0;
    return false;
}

namespace {
// the view classes among a level's objects (ring at +0x80): their word +0x48 is the views they are seen by
bool is_view_class(u32 cls) { return cls == 0xf || cls == 0x13 || cls == 0x1c || cls == 0x27; }
LevelLinkRing* level_objects(ObjClass* lvl) {
    return reinterpret_cast<LevelLinkRing*>(reinterpret_cast<u8*>(lvl) + 0x80);
}
be<u32>& view_word(ObjClass* o) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(o) + 0x48); }
}  // namespace

// @gow1 0015dbfc  the views seeing a level: the mask of its first view-class object (0 without one)
u32 level_view_mask(ObjClass* lvl) {
    LevelLinkRing* head = level_objects(lvl);
    for (LevelLinkRing* n = head->next; n != head; n = n->next) {
        ObjClass* o = n->object.get();
        if (is_view_class(u16(obj_class(u32(o->hdr.id))))) return u32(view_word(o));
    }
    return 0;
}

// @gow1 0015dc90  every view-class object of a level: mask = (mask & keep) | bits
void level_view_mask_set(ObjClass* lvl, u32 bits, u32 keep) {
    LevelLinkRing* head = level_objects(lvl);
    for (LevelLinkRing* n = head->next; n != head; n = n->next) {
        ObjClass* o = n->object.get();
        if (is_view_class(u16(obj_class(u32(o->hdr.id))))) view_word(o) = (u32(view_word(o)) & keep) | bits;
    }
}

// @gow1 0015dcfc @gow2-open 00252db4
bool instance_obj_can_activate(ObjClass*, ObjHdr* o) {
    auto* in = static_cast<Instance*>(o);
    instance_activate_children(in);
    if (auto* head = static_cast<LevelNodeRing*>(in->scene_list.get())) {
        for (LevelNodeRing* n = head->next; n != head; n = n->next) {
            Instance* child = n->node;
            instance_activate_children(child);
            InstanceEvent ev{};
            ev.type = kEventActivate;
            instance_notify(child, addr_of(&ev));
        }
    }
    InstanceEvent ev{};
    ev.type = kEventActivate;
    instance_notify(in, addr_of(&ev));
    return true;
}

// @gow1 00385fc0  insert a 12-byte node onto the current LevelNode's child ring
bool instance_obj_activate(ObjClass* c, ObjHdr* o) {
    auto* l = reinterpret_cast<InstanceLevel*>(c);
    if (u32(l->_70) >= u32(l->max_active)) return false;
    if (!c->vt->can_activate(c, o)) return false;
    l->_70 = u32(l->_70) + 1;
    auto* node = static_cast<LevelNode*>(l->nodes[s32(l->node_top)].get());
    auto* ring = node->children.get();
    auto* n = static_cast<LevelNodeRing*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->node = static_cast<Instance*>(o);
    LevelNodeRing* old = ring->prev;
    n->next = ring;
    ring->prev = n;
    n->prev = old;
    old->next = n;
    o->state = u16(u16(o->state) | kObjStateActive);
    *reinterpret_cast<bep<LevelNode>*>(reinterpret_cast<u8*>(o) + 0xb0) = node;
    return true;
}

// instance_obj_deactivate (0x3863bc) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
bool instance_obj_deactivate(ObjClass* c, ObjHdr* o);

namespace {
// the small message an instance's callback and children get (0x14 bytes, built on the stack)
struct InstanceMsg {
    be<u16> type;
    u8 _02[2];
    be<u32> a, b, c, d;
};
GOWC_SIZE(InstanceMsg, 0x14);
InstanceMsg instance_msg(u16 type) {
    InstanceMsg m;
    m.type = type;
    m.d = 0;
    m.a = 0;
    m.b = 0;
    m.c = 0;
    return m;
}
}  // namespace

// instance_obj_destroy (0x385884) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
void instance_obj_destroy(ObjClass* c, ObjHdr* o);

// @gow1 0015db84 @gow2-open 00252a6c  slot 0x54: destructed, its model and itself back to the level's pools
void instance_obj_free(ObjClass* c, ObjHdr* o) {
    auto* l = reinterpret_cast<InstanceLevel*>(c);
    auto* in = static_cast<Instance*>(o);
    instance_destruct(in);
    if (in->model) mem::pool_free(l->pools[1].get(), in->model.get());
    mem::pool_free(l->pools[0].get(), in);
}

// @gow1 0015d734  slot 0x5c: message 0x7b (going), its children destroyed, class 21 forgets it
bool instance_obj_can_free(ObjClass*, ObjHdr* o) {
    auto* in = static_cast<Instance*>(o);
    InstanceMsg m = instance_msg(0x7b);
    instance_notify(in, addr_of(&m));
    instance_destroy_all_children(in);
    message_forget(g_006cffd0[21].get(), in);
    return true;
}

// @gow1 0015ecd0 @gow2-twin 00254560  slot 0x60: message 0x7a (leaving), its children deactivated; one being destroyed takes
// the child instances still in their managers' banks with it
bool instance_obj_can_deactivate(ObjClass* c, ObjHdr* o) {
    auto* in = static_cast<Instance*>(o);
    InstanceMsg m = instance_msg(0x7a);
    instance_notify(in, addr_of(&m));
    instance_deactivate_children(in);
    if (!(u16(in->state) & kObjStateDestroy)) return true;
    auto* ring = static_cast<LevelNodeRing*>(in->scene_list.get());
    if (!ring) return true;
    for (LevelNodeRing* n = ring->next.get(); n != ring;) {
        Instance* ch = n->node.get();
        n = n->next.get();
        if (cur_bank(set(g_006cffd0[obj_class(ch->id)].get())).items.get()[u16(ch->slot)]) {
            ch->state = u16(u16(ch->state) | kObjStateKill | kObjStateDestroy);
            c->vt->deactivate(c, ch);
        }
    }
    return true;
}

// @gow1 0015e89c  slot 0x38: a definition for its root node (class 1, an empty buffer on the current heap)
u32 instance_level_obj_root_def(ObjClass*) {
    auto* d = static_cast<LevelRootDef*>(mem::alloc(sizeof(LevelRootDef)));
    d->id = 1;
    d->deps = nullptr;
    d->_08 = 0;
    d->buffer.heap = mem::heap_current();
    d->buffer.size = 0;
    d->buffer.vt = &g_heap_buffer_vt;
    d->buffer.data = nullptr;
    return addr_of(d);
}

// @gow1 00385c24  slot 8: the root node, made on the current heap and pushed on the node stack
void instance_level_obj_register(ObjClass* c) {
    auto* l = reinterpret_cast<InstanceLevel*>(c);
    l->root_def = ptr<const ObjDef>(l->vt->slot_38(c));   // (the PS3 passes a second argument, 0)
    auto* n = static_cast<LevelNode*>(mem::heap_alloc(mem::heap_current(), sizeof(LevelNode), 0x10));
    world_node_init_identity(n, l->root_def);
    n->children = nullptr;
    n->_b0 = 0;
    l->root = n;
    auto* head = static_cast<LevelNodeRing*>(mem::alloc(8));
    head->next = head;
    head->prev = head;
    n->children = head;
    l->node_top = s32(l->node_top) + 1;
    l->nodes[s32(l->node_top)] = l->root.get();
}

// @gow1 00386a70 @gow2-open 0041ef20  slot 0x4c
ObjHdr* instance_level_alloc(ObjClass*, const ObjDef* def) {
    auto* l = static_cast<InstanceLevel*>(mem::alloc(sizeof(InstanceLevel)));
    instance_level_construct(l, def);
    return l ? &l->hdr : nullptr;
}

// instance_level_set_callback, LevelEvent, instance_level_enter, instance_level_can_activate / _can_deactivate /
// _can_free moved to src/engine/engine/instance_level.cpp (GOW2 shares them)
bool instance_level_can_activate(ObjClass*, ObjHdr* o);
bool instance_level_can_deactivate(ObjClass*, ObjHdr* o);
bool instance_level_can_free(ObjClass* c, ObjHdr* o);

const ObjClassVt g_instance_level_vt = {   // @gow1 004d4d78 @gow2-twin 00515b10
    instance_level_dtor, instance_level_destroy_self, instance_level_register, instance_level_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(instance_level_make_def),
    obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c,
    obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, instance_level_alloc, obj_class_slot_50, level_server_free,
    instance_level_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(instance_level_can_free), instance_level_can_deactivate, instance_level_can_activate, instance_level_find_existing,
};

// @gow1 00385d14 @gow2-twin 0041e2d4  slot 0x58: the instances' default level (0x3c bytes)
ObjClass* instance_set_make_default(ObjClass* c) {
    LevelSet* w = lset(c);
    auto* l = static_cast<LevelClass*>(mem::alloc(0x3c));
    l->hdr.state = kObjStateNew;
    l->hdr.id = 0x40010001;
    l->hdr.prev = nullptr;
    l->hdr.next = nullptr;
    l->hdr.guard = 0xdeadbeef;
    l->max_active = u32(c->max_active);
    l->_1c = u32(c->_1c);
    l->_20 = -1;
    l->active_tail = nullptr;
    l->active = nullptr;
    l->active_count = 0;
    l->hdr.guard = 0;
    l->_34 = u32(w->_d0);
    l->_38 = u32(w->_cc);
    l->hdr.state = u16(l->hdr.state) & ~kObjStateNew;
    l->vt = &g_instance_level_vt;   // (0x4d4fd0 between)
    return l;
}

// ---- class 3 (0x4d42a0 over 0x4d17c8)

// levelset_pop: src/engine/engine/class_set.cpp

// @gow1 0037fc1c @gow2-twin 00411300
void class3_set_dtor(ObjClass* c) { set_dtor(c); }
// @gow1 0037fa24 @gow2-twin 00411108
void class3_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
// moved to src/engine/engine/class_updates.cpp: class3_update_all (0x135c54)

// @gow1 00135388  (the render server's frame, when the classes run) the listed players not yet run this
// frame (their +0x40 holds the frame stamp of their last run)
void class3_late_update(ObjClass* c) {
    auto* s = reinterpret_cast<Class3Set*>(c);
    const u32 stamp = render::g_video.frame;
    g_006a2508 = 1;
    const u32 n = s->late_count;
    for (u32 i = 0; i != n; ++i) {
        Obj* a = s->late[i].get();
        auto& last = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(a) + 0x40);
        if (u32(last) == stamp) continue;
        anim_player_update(a);
        last = stamp;
    }
}

// a class 3 level (0x118 bytes): a pooled manager whose objects come from a pool it makes when first
// needed (+0xfc, sized +0x114), with its limits
struct Class3Level : PooledServer {
    u8 _4c[0xb0];                 // 0x4c
    bep<mem::Pool> objects;       // 0xfc 0x44-byte animation objects
    be<u32> stride;               // 0x100 0x80
    be<u32> n_sized;              // 0x104 0x28
    be<u32> _108;                 // 0x108 0x1400
    be<u32> grow;                 // 0x10c 4
    be<u32> align;                // 0x110 0x10
    bep<bep<mem::Pool>> sized;    // 0x114 0 until the pools are made
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Class3Level, objects, 0xfc);
GOWC_OFFSET(Class3Level, sized, 0x114);
#pragma clang diagnostic pop
GOWC_SIZE(Class3Level, 0x118);

static bep<mem::Pool>& class3_pool_at(Class3Level* l, u32 off) {
    return *reinterpret_cast<bep<mem::Pool>*>(reinterpret_cast<u8*>(l) + off);
}

// @gow1 0013542c
void class3_ensure_pools(Class3Level* l) {
    if (l->sized) return;
    WorldLevel* w = *reinterpret_cast<bep<WorldLevel>*>(reinterpret_cast<u8*>(l) + 0x44);
    PoolRing* ring = w->outer ? world_pools(w->outer, 3) : w->pools[3].get();
    for (u32 i = 0; i < 15; ++i) {
        class3_pool_at(l, 0x48 + i * 4) = nullptr;
        class3_pool_at(l, 0x84 + i * 4) = nullptr;
        class3_pool_at(l, 0xc0 + i * 4) = nullptr;
    }
    auto take = [&](PoolRing*& n) -> mem::Pool* {
        mem::Pool* p = n->pool.get();
        n = n->next.get();
        return p;
    };
    auto make = [&](u32 size, u32 count, u16 grow, u32 align) {
        return world_pool_create(w, 3, size, count, grow, align);
    };
    if (!ring) {
        l->objects = make(0x44, 0x10, 0x10, 8);
        class3_pool_at(l, 0x48) = make(0x234, 0, 8, 8);
        class3_pool_at(l, 0x84) = make(0x1f8, 0, 8, 8);
        class3_pool_at(l, 0xc0) = make(0x34, 0, 8, 4);
        mem::Pool* a = make(0x6c, 0, 8, 4);
        class3_pool_at(l, 0x5c) = a;
        class3_pool_at(l, 0x60) = a;
        mem::Pool* b = make(0x70, 0, 8, 4);
        class3_pool_at(l, 0x98) = b;
        class3_pool_at(l, 0x9c) = b;
        mem::Pool* c = make(0x38, 0, 8, 4);
        class3_pool_at(l, 0xd4) = c;
        class3_pool_at(l, 0xd8) = c;
        class3_pool_at(l, 0x54) = make(0x6c, 0, 8, 4);
        class3_pool_at(l, 0x90) = make(0x70, 0, 8, 4);
        class3_pool_at(l, 0xcc) = make(0x38, 0, 8, 4);
        class3_pool_at(l, 0x78) = make(0xb2c, 0, 8, 4);
        class3_pool_at(l, 0xb4) = make(0x7c, 0, 8, 4);
        class3_pool_at(l, 0xf0) = make(0x44, 0, 8, 4);
        class3_pool_at(l, 0x68) = make(0x6c, 0, 8, 4);
        class3_pool_at(l, 0xa4) = make(0x70, 0, 8, 4);
        class3_pool_at(l, 0xe0) = make(0x38, 0, 8, 4);
        class3_pool_at(l, 0x70) = make(0x6c, 0, 8, 4);
        class3_pool_at(l, 0xac) = make(0x70, 0, 8, 4);
        class3_pool_at(l, 0xe8) = make(0x38, 0, 8, 4);
        class3_pool_at(l, 0x74) = make(0x6c, 0, 8, 4);
        class3_pool_at(l, 0xb0) = make(0x70, 0, 8, 4);
        class3_pool_at(l, 0xec) = make(0x38, 0, 8, 4);
        class3_pool_at(l, 0x7c) = make(0x70, 0, 8, 4);
        class3_pool_at(l, 0xe4) = class3_pool_at(l, 0xd8);
        class3_pool_at(l, 0xb8) = class3_pool_at(l, 0x90);
        class3_pool_at(l, 0xf4) = class3_pool_at(l, 0xcc);
        class3_pool_at(l, 0x6c) = class3_pool_at(l, 0x60);
        class3_pool_at(l, 0xa8) = class3_pool_at(l, 0x9c);
        const u32 n = u32(l->n_sized);
        auto* slots = static_cast<bep<mem::Pool>*>(mem::alloc(n * 4));
        l->sized = slots;
        u32 size = u32(l->stride);
        for (u32 i = 0; i < n; ++i) {
            slots[i] = make(size, 0, u16(u32(l->grow)), u32(l->align));
            size += u32(l->stride);
        }
    } else {
        PoolRing* n = ring->next.get();
        l->objects = take(n);
        class3_pool_at(l, 0x48) = take(n);
        class3_pool_at(l, 0x84) = take(n);
        class3_pool_at(l, 0xc0) = take(n);
        mem::Pool* a = take(n);
        class3_pool_at(l, 0x5c) = a;
        class3_pool_at(l, 0x60) = a;
        mem::Pool* b = take(n);
        class3_pool_at(l, 0x98) = b;
        class3_pool_at(l, 0x9c) = b;
        mem::Pool* c = take(n);
        class3_pool_at(l, 0xd4) = c;
        class3_pool_at(l, 0xd8) = c;
        class3_pool_at(l, 0x54) = take(n);
        class3_pool_at(l, 0x90) = take(n);
        class3_pool_at(l, 0xcc) = take(n);
        class3_pool_at(l, 0x78) = take(n);
        class3_pool_at(l, 0xb4) = take(n);
        class3_pool_at(l, 0xf0) = take(n);
        class3_pool_at(l, 0x68) = take(n);
        class3_pool_at(l, 0xa4) = take(n);
        class3_pool_at(l, 0xe0) = take(n);
        class3_pool_at(l, 0x70) = take(n);
        class3_pool_at(l, 0xac) = take(n);
        class3_pool_at(l, 0xe8) = take(n);
        class3_pool_at(l, 0x74) = take(n);
        class3_pool_at(l, 0xb0) = take(n);
        class3_pool_at(l, 0xec) = take(n);
        class3_pool_at(l, 0x7c) = take(n);
        class3_pool_at(l, 0xe4) = class3_pool_at(l, 0xd8);
        class3_pool_at(l, 0xb8) = class3_pool_at(l, 0x90);
        class3_pool_at(l, 0xf4) = class3_pool_at(l, 0xcc);
        class3_pool_at(l, 0x6c) = class3_pool_at(l, 0x60);
        class3_pool_at(l, 0xa8) = class3_pool_at(l, 0x9c);
        const u32 ns = u32(l->n_sized);
        auto* slots = static_cast<bep<mem::Pool>*>(mem::alloc(ns * 4));
        l->sized = slots;
        for (u32 i = 0; i < ns; ++i) slots[i] = take(n);
    }
}

static Class3Level* class3_level_of(void* obj) {
    ObjClass* s = g_006cffd0[3];
    return reinterpret_cast<Class3Level*>(s->vt->slot_50(s, reinterpret_cast<ObjHdr*>(obj)));
}

// @gow1 00116ec8
u8* class3_alloc_type(void* obj, s32 type) {
    Class3Level* l = class3_level_of(obj);
    class3_ensure_pools(l);
    return static_cast<u8*>(mem::pool_alloc(class3_pool_at(l, 0x48 + u32(type) * 4).get()));
}

// @gow1 001181e8  a channel of size class `type` back to the pool of obj's class 3 level
void class3_free_type(void* obj, s32 type, void* ch) {
    Class3Level* l = class3_level_of(obj);
    if (!l->sized) class3_ensure_pools(l);
    mem::pool_free(class3_pool_at(l, 0x48 + u32(type) * 4).get(), ch);
}

// @gow1 00118290 @gow2-open 0020f810  every channel of the player's ring (+0x20) unlinked, destructed (slot 0) and freed (its
// size class at +0x2c)
void anim_player_free_channels(Obj* anim) {
    auto* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head;) {
        u8* ch = n ? n - 4 : nullptr;
        n = (*reinterpret_cast<bep<u8>*>(n)).get();
        const s32 type = s32(*reinterpret_cast<be<s32>*>(ch + 0x2c));
        // the link (+4: next, +8: prev) taken out, zeroed
        auto& next = *reinterpret_cast<bep<u8>*>(ch + 4);
        auto& prev = *reinterpret_cast<bep<u8>*>(ch + 8);
        u8* p = prev.get();
        *reinterpret_cast<bep<u8>*>(p) = next.get();
        u8* nx = next.get();
        next = nullptr;
        *reinterpret_cast<bep<u8>*>(nx + 4) = p;
        prev = nullptr;
        vcall<void>(ch, 0);
        class3_free_type(anim, type, ch);
    }
}

// @gow1 00118378 @gow1 001183b0 @gow2-open 0020f8f8 @gow2-open 0020f930  the animation player's channels freed, it is detached from its owner
void anim_player_release(Obj* anim) {
    anim_player_free_channels(anim);
    obj_detach(anim);
}

// @gow1 0037f5d0  slot 0x5c of a class 3 level: an animation player freed (back to the level's pool)
void class3_obj_free(ObjClass* c, ObjHdr* o) {
    anim_player_release(static_cast<Obj*>(o));
    mem::pool_free(reinterpret_cast<Class3Level*>(c)->objects.get(), o);
}

// @gow1 00116e50
u32* class3_sized_info(void* obj) {
    Class3Level* l = class3_level_of(obj);
    class3_ensure_pools(l);
    return reinterpret_cast<u32*>(reinterpret_cast<u8*>(l) + 0x100);
}

using C3ChFn = void (*)();
// c3ch_kind_0 (0x37da3c) moved to src/engine/engine/class3_track.cpp
u32 c3ch_kind_0(void*);
// c3ch_kind_3 (0x373a80) moved to src/engine/engine/class3_track.cpp
u32 c3ch_kind_3(void*);
// c3ch_kind_5 (0x373a90) moved to src/engine/engine/class3_track.cpp
u32 c3ch_kind_5(void*);
// c3ch_kind_6 (0x373b54) moved to src/engine/engine/class3_track.cpp
u32 c3ch_kind_6(void*);
// c3ch_kind_8 (0x373a88) moved to src/engine/engine/class3_track.cpp
u32 c3ch_kind_8(void*);
// c3ch_kind_9 (0x373a98) moved to src/engine/engine/class3_track.cpp
u32 c3ch_kind_9(void*);
// c3ch_kind_10 (0x373aa0) moved to src/engine/engine/class3_track.cpp
u32 c3ch_kind_10(void*);
// c3ch_kind_11 (0x373ab0) moved to src/engine/engine/class3_track.cpp
u32 c3ch_kind_11(void*);
// c3ch_kind_12 (0x37fcb4) moved to src/engine/engine/class3_track.cpp
u32 c3ch_kind_12(void*);
// c3ch_kind_13 (0x37fcc4) moved to src/engine/engine/class3_track.cpp
u32 c3ch_kind_13(void*);
#define C3K(f) reinterpret_cast<C3ChFn>(f)
// c3ch_ret0 (0x373a74) moved to src/engine/engine/class3_track.cpp
u32 c3ch_ret0(void*);
// an evaluator's entry count (+0x68; slot 4 of the keyed evaluators)
// c3ev_entries (0x373b6c) moved to src/engine/engine/class3_track.cpp
u32 c3ev_entries(void* e);
// c3ch_ret1 (0x37da34) moved to src/engine/engine/class3_track.cpp
u32 c3ch_ret1(void*);
// c3ch_nop (0x373a7c) moved to src/engine/engine/class3_track.cpp
void c3ch_nop(void*);
u8* class3_channel_play(u8* ch, u8* set, u8* data, s32 a, s32 b, u32 c);
void class3_channel_update(u8* ch);
struct PoseClipSet;
u32 class3_pose_track_update(u8* t, PoseClipSet* set);
void class3_pose_channel_update(u8* ch);
void class3_pose_channel_changed(u8* ch);
u32 class3_track_update(u8* t);
u32 class3_eval_needs_sample(u8* e, f32 w);
void class3_eval_mark_data(u8* e);
void class3_channel_reset(u8* ch, u32 keep_busy, u32 unused);
void class3_channel_reset_kind0(u8* ch, u32 a, u32 b);
void class3_channel_apply(u8* ch);
void class3_track_destruct(u8* t);
void class3_eval_destruct(u8* e);
void* class3_track_make_9(void* ch, u32 flags);
void* class3_pose_track_make(void* ch, u32 flags);
void* class3_track_make_3(void* ch, u32 flags);
void* class3_track_make_4(void* ch, u32 flags);
void* class3_track_make_5(void* ch, u32 flags);
void* class3_track_make_8(void* ch, u32 flags);
void* class3_track_make_11(void* ch, u32 flags);
void class3_channel_destruct(u8* ch);
void class3_pose_channel_destruct(u8* ch);
void class3_channel12_destruct(u8* ch);
void morph_channel_apply(u8* ch);
void morph_channel_changed(u8* ch);
void* morph_track_make(void* ch, u32 flags);
void morph_channel_update(u8* ch);
void morph_channel_tell_done(u8* ch, f32 a, f32 b);
u32 class3_eval_lists(u8* e);
void class3_channel_3af8_destruct(u8* ch);
void class3_channel_3a50_destruct(u8* ch);
void class3_channel_3cc8_destruct(u8* ch);
void class3_channel_3c20_destruct(u8* ch);
void class3_channel_3be0_destruct(u8* ch);
void class3_channel_3b38_destruct(u8* ch);
void class3_channel_3db0_destruct(u8* ch);
void class3_channel_3d08_destruct(u8* ch);
void class3_channel_3e98_destruct(u8* ch);
void class3_channel_3df0_destruct(u8* ch);
void class3_channel_3ed8_destruct(u8* ch);
void class3_channel_3fc0_destruct(u8* ch);
void class3_channel_3f18_destruct(u8* ch);
void class3_channel_4000_destruct(u8* ch);
void class3_channel_43f8_destruct(u8* ch);
extern const C3ChFn class3_channel_base_vt[];
const C3ChFn class3_channel_base_vt[] = {C3K(class3_channel_destruct), C3K(class3_channel_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), gowc::sdk::pure_virtual_called, C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), gowc::sdk::pure_virtual_called, C3K(c3ch_ret0), C3K(c3ch_ret1), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d4120 @gow2-twin 00514e28 (GOW2 0x514e28: src/gow2/engine/class3_level2.cpp)
static const C3ChFn k_c3ch_4180[] = {C3K(class3_pose_channel_destruct), C3K(class3_pose_channel_destruct), C3K(class3_pose_channel_changed), C3K(class3_pose_channel_apply), C3K(class3_pose_track_make), C3K(class3_pose_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_0), C3K(c3ch_ret0), C3K(c3ch_ret1), C3K(class3_channel_reset_kind0), C3K(class3_channel_play), C3K(class3_pose_channel_hold)};  // @gow1 004d4180 @gow2-twin 00514e88
static const C3ChFn k_c3ch_3af8[] = {C3K(class3_channel_3af8_destruct), C3K(class3_channel_3af8_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_3), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_6), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3af8
static const C3ChFn k_c3ch_3a50[] = {C3K(class3_channel_3a50_destruct), C3K(class3_channel_3a50_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_3), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_3), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3a50
static const C3ChFn k_c3ch_3cc8[] = {C3K(class3_channel_3cc8_destruct), C3K(class3_channel_3cc8_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_4), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_6), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3cc8
static const C3ChFn k_c3ch_3c20[] = {C3K(class3_channel_3c20_destruct), C3K(class3_channel_3c20_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_4), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_6), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3c20
static const C3ChFn k_c3ch_3be0[] = {C3K(class3_channel_3be0_destruct), C3K(class3_channel_3be0_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_5), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_6), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3be0
static const C3ChFn k_c3ch_3b38[] = {C3K(class3_channel_3b38_destruct), C3K(class3_channel_3b38_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_5), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_5), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3b38 @gow2-twin 005148b8
static const C3ChFn k_c3ch_3db0[] = {C3K(class3_channel_3db0_destruct), C3K(class3_channel_3db0_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_8), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_6), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3db0
static const C3ChFn k_c3ch_3d08[] = {C3K(class3_channel_3d08_destruct), C3K(class3_channel_3d08_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_8), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_8), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3d08 @gow2-twin 005149a0
static const C3ChFn k_c3ch_3e98[] = {C3K(class3_channel_3e98_destruct), C3K(class3_channel_3e98_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_9), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_6), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3e98
static const C3ChFn k_c3ch_3df0[] = {C3K(class3_channel_3df0_destruct), C3K(class3_channel_3df0_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_9), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_9), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3df0 @gow2-twin 00514a88
static const C3ChFn k_c3ch_3ed8[] = {C3K(class3_channel_3ed8_destruct), C3K(class3_channel_3ed8_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_3), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_10), C3K(c3ch_ret0), C3K(c3ch_ret1), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3ed8
void class3_follow_channel_update(u8* ch);       // class3_follow_b.cpp
void* class3_track_make_s16(void* chv, u32 flags);  // class3_follow_b.cpp
static const C3ChFn k_c3ch_3fc0[] = {C3K(class3_channel_3fc0_destruct), C3K(class3_channel_3fc0_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_11), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_6), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3fc0
static const C3ChFn k_c3ch_3f18[] = {C3K(class3_channel_3f18_destruct), C3K(class3_channel_3f18_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_11), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_11), C3K(c3ch_ret0), C3K(c3ch_ret1), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d3f18
static const C3ChFn k_c3ch_4000[] = {C3K(class3_channel_4000_destruct), C3K(class3_channel_4000_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_s16), C3K(class3_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_6), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d4000
static const C3ChFn k_c3ch_4438[] = {C3K(class3_channel12_destruct), C3K(class3_channel12_destruct), C3K(morph_channel_apply), C3K(morph_channel_changed), C3K(morph_track_make), C3K(morph_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_12), C3K(c3ch_ret1), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop), C3K(morph_channel_tell_done)};  // @gow1 004d4438 @gow2-twin 00515140
static const C3ChFn k_c3ch_43f8[] = {C3K(class3_channel_43f8_destruct), C3K(class3_channel_43f8_destruct), C3K(c3ch_nop), C3K(class3_channel_apply), C3K(class3_track_make_3), C3K(class3_follow_channel_update), C3K(::gowc::foe::channel_play_index), C3K(c3ch_kind_13), C3K(c3ch_ret0), C3K(c3ch_ret0), C3K(class3_channel_reset), C3K(class3_channel_play), C3K(c3ch_nop)};  // @gow1 004d43f8 @gow2-twin 00515100

// class3_channel_init (0x120d10) moved to src/engine/engine/class3_track.cpp
void class3_channel_init(u8* ch, u8* def, u8* anim, u32 off, u8 a, u8 b);

static void class3_link_channel(u8* anim, u8* ch) {
    auto* head = reinterpret_cast<ObjLink*>(anim + 0x20);
    auto* link = reinterpret_cast<ObjLink*>(ch + 4);
    ObjLink* tail = *reinterpret_cast<bep<ObjLink>*>(anim + 0x24);
    *reinterpret_cast<bep<ObjLink>*>(anim + 0x24) = link;
    link->next = head;
    link->prev = tail;
    tail->next = link;
}

static void class3_set_vt(u8* ch, const C3ChFn* vt) {
    *reinterpret_cast<bep<const C3ChFn>*>(ch) = vt;
}

static void class3_channel_sized(u8* ch, const C3ChFn* vt, u32 kind) {
    auto* w = reinterpret_cast<be<u32>*>(ch);
    Class3Level* l = class3_level_of(*reinterpret_cast<bep<u8>*>(ch + 0x14));
    class3_ensure_pools(l);
    const u32 idx = (u32(w[9]) * 8) / u32(l->stride);
    u8* buf = static_cast<u8*>(mem::pool_alloc(l->sized.get()[idx].get()));
    class3_set_vt(ch, vt);
    w[0x19] = addr_of(buf) + u32(w[9]) * 4;
    w[0xb] = kind;
    *reinterpret_cast<bep<u8>*>(ch + 0x60) = buf;
}

// @gow1 001183e8
void class3_bind_channels(u8* anim) {
    u8* def = *reinterpret_cast<bep<u8>*>(anim + 0x1c);
    const u16 n = *reinterpret_cast<be<u16>*>(def + 0x10);
    if (!n) return;
    const u16 extra = *reinterpret_cast<be<u16>*>(def + 0x12);
    u32 off = 0;
    for (u32 i = 0; i < n; ++i) {
        u8* desc = def + 0x18 + (i + extra) * 4;
        const u16 type = *reinterpret_cast<be<u16>*>(desc);
        const u8 b = desc[2];
        const u8 a = desc[3];
        u8* ch = nullptr;
        switch (type) {
        case 0:
            ch = class3_alloc_type(anim, 0);
            class3_channel_init(ch, def, anim, off, a, b);
            class3_set_vt(ch, k_c3ch_4180);
            reinterpret_cast<be<u32>*>(ch)[0x1f] = 0;
            reinterpret_cast<be<u32>*>(ch)[0x18] = 0;
            reinterpret_cast<be<u32>*>(ch)[0xb] = 0;
            reinterpret_cast<be<u32>*>(ch)[0x1e] = 0;
            class3_link_channel(anim, ch);
            off += a;
            continue;
        case 3:
            ch = class3_alloc_type(anim, 3);
            class3_channel_init(ch, def, anim, off, a, b);
            class3_set_vt(ch, k_c3ch_3af8);
            reinterpret_cast<be<u32>*>(ch)[0xb] = 6;
            reinterpret_cast<be<u32>*>(ch)[0x1a] = 0;
            class3_channel_sized(ch, k_c3ch_3a50, 3);
            break;
        case 4:
            ch = class3_alloc_type(anim, 6);
            class3_channel_init(ch, def, anim, off, a, b);
            class3_set_vt(ch, k_c3ch_3cc8);
            reinterpret_cast<be<u32>*>(ch)[0xb] = 6;
            reinterpret_cast<be<u32>*>(ch)[0x1a] = 0;
            class3_channel_sized(ch, k_c3ch_3c20, 6);
            break;
        case 5:
            ch = class3_alloc_type(anim, 6);
            class3_channel_init(ch, def, anim, off, a, b);
            class3_set_vt(ch, k_c3ch_3be0);
            reinterpret_cast<be<u32>*>(ch)[0xb] = 6;
            reinterpret_cast<be<u32>*>(ch)[0x1a] = 0;
            class3_channel_sized(ch, k_c3ch_3b38, 6);
            break;
        case 8:
            ch = class3_alloc_type(anim, 8);
            class3_channel_init(ch, def, anim, off, a, b);
            class3_set_vt(ch, k_c3ch_3db0);
            reinterpret_cast<be<u32>*>(ch)[0xb] = 6;
            reinterpret_cast<be<u32>*>(ch)[0x1a] = 0;
            class3_channel_sized(ch, k_c3ch_3d08, 8);
            break;
        case 9:
            ch = class3_alloc_type(anim, 6);
            class3_channel_init(ch, def, anim, off, a, b);
            class3_set_vt(ch, k_c3ch_3e98);
            reinterpret_cast<be<u32>*>(ch)[0xb] = 6;
            reinterpret_cast<be<u32>*>(ch)[0x1a] = 0;
            class3_channel_sized(ch, k_c3ch_3df0, 6);
            break;
        case 10:
            ch = class3_alloc_type(anim, 10);
            class3_channel_init(ch, def, anim, off, a, b);
            class3_set_vt(ch, k_c3ch_3af8);
            reinterpret_cast<be<u32>*>(ch)[0xb] = 6;
            reinterpret_cast<be<u32>*>(ch)[0x1a] = 0;
            class3_channel_sized(ch, k_c3ch_3ed8, 10);
            break;
        case 11:
            ch = class3_alloc_type(anim, 11);
            class3_channel_init(ch, def, anim, off, a, b);
            class3_set_vt(ch, k_c3ch_3fc0);
            reinterpret_cast<be<u32>*>(ch)[0xb] = 6;
            reinterpret_cast<be<u32>*>(ch)[0x1a] = 0;
            class3_channel_sized(ch, k_c3ch_3f18, 11);
            break;
        case 12: {
            ch = class3_alloc_type(anim, 12);
            class3_channel_init(ch, def, anim, off, a, b);
            class3_set_vt(ch, k_c3ch_4000);
            auto* w = reinterpret_cast<be<u32>*>(ch);
            w[0xb] = 6;
            w[0x1a] = 0;
            class3_channel_sized(ch, k_c3ch_4438, 0xc);
            w[0x1a] = 2;
            w[0x40] = 0;
            for (u32 z = 0; z < 0x20; ++z) w[0x20 + z] = 0;
            w[0x1b] = 0;
            w[0x1d] = 0;
            w[0x1f] = u32(w[9]) * 0x40 + (u32(w[9]) & 0x7fffffff) * u32(-2);
            w[0x1c] = 0;
            Class3Level* lvl = class3_level_of(anim);
            class3_ensure_pools(lvl);
            const u32 idx = ((u32(w[0x1f]) & 0x7fffffff) * 2) / u32(lvl->stride);
            w[0x1e] = addr_of(mem::pool_alloc(lvl->sized.get()[idx].get()));
            w[0x49] = 0;
            w[0x43] = 0;
            w[0x45] = 0;
            w[0x44] = 0;
            w[0x47] = 0;
            w[0x46] = 0;
            class3_link_channel(anim, ch);
            off += a;
            continue;
        }
        case 13:
            ch = class3_alloc_type(anim, 13);
            class3_channel_init(ch, def, anim, off, a, b);
            class3_set_vt(ch, k_c3ch_3af8);
            reinterpret_cast<be<u32>*>(ch)[0xb] = 6;
            reinterpret_cast<be<u32>*>(ch)[0x1a] = 0;
            class3_channel_sized(ch, k_c3ch_3a50, 3);
            class3_set_vt(ch, k_c3ch_43f8);
            reinterpret_cast<be<u32>*>(ch)[0xb] = 0xd;
            reinterpret_cast<be<u32>*>(ch)[0x1b] = 0;
            break;
        default:
            off += a;
            continue;
        }
        class3_link_channel(anim, ch);
        off += a;
    }
}

// class3_tail_insert / class3_insert_before moved to src/engine/engine/class3_track.cpp

// @gow1 0012180c
u8* class3_alloc_kind(u8* ch, u32 kind) {
    Class3Level* l = class3_level_of(*reinterpret_cast<bep<u8>*>(ch + 0x14));
    class3_ensure_pools(l);
    return static_cast<u8*>(mem::pool_alloc(class3_pool_at(l, 0xc0 + kind * 4).get()));
}

static const C3ChFn k_c3tr_4210[] = {C3K(class3_track_destruct), C3K(class3_track_destruct), gowc::sdk::pure_virtual_called, C3K(class3_track_update)};  // @gow1 004d4210 @gow2-twin 00514f18
void* class3_track_make_eval(void* track, u8* data, u32 mode);
void* class3_track_make_eval_3(void* track, u8* data, u32 mode);
void* class3_track_make_eval_4(void* track, u8* data, u32 mode);
void* class3_track_make_eval_5(void* track, u8* data, u32 mode);
void* class3_track_make_eval_8(void* track, u8* data, u32 mode);
void* class3_track_make_eval_11(void* track, u8* data, u32 mode);
static const C3ChFn k_c3tr_3e30[] = {C3K(class3_track_destruct), C3K(class3_track_destruct), C3K(class3_track_make_eval), C3K(class3_track_update)};  // @gow1 004d3e30
static const C3ChFn k_c3tr_3a90[] = {C3K(class3_track_destruct), C3K(class3_track_destruct), C3K(class3_track_make_eval_3), C3K(class3_track_update)};  // @gow1 004d3a90
static const C3ChFn k_c3tr_3c60[] = {C3K(class3_track_destruct), C3K(class3_track_destruct), C3K(class3_track_make_eval_4), C3K(class3_track_update)};  // @gow1 004d3c60
static const C3ChFn k_c3tr_3b78[] = {C3K(class3_track_destruct), C3K(class3_track_destruct), C3K(class3_track_make_eval_5), C3K(class3_track_update)};  // @gow1 004d3b78
static const C3ChFn k_c3tr_3d48[] = {C3K(class3_track_destruct), C3K(class3_track_destruct), C3K(class3_track_make_eval_8), C3K(class3_track_update)};  // @gow1 004d3d48
static const C3ChFn k_c3tr_3f58[] = {C3K(class3_track_destruct), C3K(class3_track_destruct), C3K(class3_track_make_eval_11), C3K(class3_track_update)};  // @gow1 004d3f58
void class3_eval_open(u8* e);
void step16_eval_advance(u8* e, f32 t0, f32 t1);   // 0x377df8 anim_b.cpp (B)
void s32_eval_advance(u8* e, f32 t0, f32 t1);      // 0x3776c0 anim_b.cpp (B)
static const C3ChFn k_c3ev_41e8[] = {C3K(class3_eval_destruct), C3K(class3_eval_destruct), engine::engine_empty_slot, C3K(class3_eval_open), gowc::sdk::pure_virtual_called, gowc::sdk::pure_virtual_called, C3K(class3_eval_needs_sample), C3K(class3_eval_mark_data)};  // @gow1 004d41e8 @gow2-twin 00514ef0
static const C3ChFn k_c3ev_3e48[] = {C3K(class3_eval_destruct), C3K(class3_eval_destruct), C3K(step16_eval_advance), C3K(class3_eval_open), C3K(c3ev_entries), C3K(c3ch_ret0), C3K(class3_eval_needs_sample), C3K(class3_eval_mark_data)};  // @gow1 004d3e48
static const C3ChFn k_c3ev_3aa8[] = {C3K(class3_eval_destruct), C3K(class3_eval_destruct), C3K(float_eval_advance), C3K(class3_eval_open), C3K(c3ev_entries), C3K(c3ch_ret0), C3K(class3_eval_needs_sample), C3K(class3_eval_mark_data)};  // @gow1 004d3aa8
static const C3ChFn k_c3ev_3c78[] = {C3K(class3_eval_destruct), C3K(class3_eval_destruct), C3K(s32_eval_advance), C3K(class3_eval_open), C3K(class3_eval_lists), C3K(c3ch_ret0), C3K(class3_eval_needs_sample), C3K(class3_eval_mark_data)};  // @gow1 004d3c78 @gow2-twin 005149f8
static const C3ChFn k_c3ev_3b90[] = {C3K(class3_eval_destruct), C3K(class3_eval_destruct), C3K(flag_eval_advance), C3K(class3_eval_open), C3K(c3ev_entries), C3K(c3ch_ret0), C3K(class3_eval_needs_sample), C3K(class3_eval_mark_data)};  // @gow1 004d3b90
static const C3ChFn k_c3ev_3d60[] = {C3K(class3_eval_destruct), C3K(class3_eval_destruct), C3K(fixed_eval_advance), C3K(class3_eval_open), C3K(c3ev_entries), C3K(c3ch_ret0), C3K(class3_eval_needs_sample), C3K(class3_eval_mark_data)};  // @gow1 004d3d60
static const C3ChFn k_c3ev_3f70[] = {C3K(class3_eval_destruct), C3K(class3_eval_destruct), C3K(step_eval_advance), C3K(class3_eval_open), C3K(c3ev_entries), C3K(c3ch_ret0), C3K(class3_eval_needs_sample), C3K(class3_eval_mark_data)};  // @gow1 004d3f70

static u8* class3_track_make(u8* ch, u32 flags, const C3ChFn* vt) {
    u8* t = class3_alloc_kind(ch, u32(*reinterpret_cast<be<u32>*>(ch + 0x2c)));
    class3_set_vt(t, k_c3tr_4210);
    *reinterpret_cast<be<u32>*>(t + 4) = 0;
    *reinterpret_cast<be<u32>*>(t + 8) = 0;
    auto* ring = reinterpret_cast<be<u32>*>(t + 0xc);
    *ring = addr_of(ring);
    *reinterpret_cast<bep<void>*>(t + 0x10) = ring;
    *reinterpret_cast<be<u32>*>(t + 0x18) = 0;
    *reinterpret_cast<be<u32>*>(t + 0x1c) = 0;
    *reinterpret_cast<be<u32>*>(t + 0x14) = flags;
    class3_set_vt(t, vt);
    *reinterpret_cast<bep<u8>*>(t + 0x24) = ch;
    // s73 fix: every maker (also 0x374038, make_9) copies the channel's values (lwz 0x60/0x64/0x20/0x24);
    // make_9 used to store their addresses, so its evaluators read +0x64/+0x68 as pointers (crash in
    // keyed_eval_advance at athn02b/03a/03c/07 start)
    *reinterpret_cast<be<u32>*>(t + 0x28) = u32(*reinterpret_cast<be<u32>*>(ch + 0x60));
    *reinterpret_cast<be<u32>*>(t + 0x2c) = u32(*reinterpret_cast<be<u32>*>(ch + 0x64));
    *reinterpret_cast<be<u32>*>(t + 0x30) = u32(*reinterpret_cast<be<u32>*>(ch + 0x20));
    *reinterpret_cast<be<u32>*>(t + 0x34) = u32(*reinterpret_cast<be<u32>*>(ch + 0x24));
    return t;
}

// The pose channel's track (vtable 0x4d4160): +0x28 the channel's joints / 4.
void* class3_pose_track_make_eval(u8* track, u8* data, u32 mode);
static const C3ChFn k_c3tr_4160[] = {C3K(class3_track_destruct), C3K(class3_track_destruct),
                                     C3K(class3_pose_track_make_eval), C3K(class3_track_update),
                                     C3K(class3_pose_track_update)};  // @gow1 004d4160 @gow2-twin 00514e68

// @gow1 0037dbd4 (GOW2 0x40f254: src/gow2/engine/class3_track2.cpp)  pose channel slot 4
void* class3_pose_track_make(void* chv, u32 flags) {
    auto* ch = static_cast<u8*>(chv);
    u8* t = class3_alloc_kind(ch, 0);
    // @gow1-inline 00125ca0 @gow1-inline 00126718 (the constructor)
    class3_set_vt(t, k_c3tr_4210);
    *reinterpret_cast<be<u32>*>(t + 4) = 0;
    *reinterpret_cast<be<u32>*>(t + 8) = 0;
    auto* ring = reinterpret_cast<be<u32>*>(t + 0xc);
    *reinterpret_cast<bep<void>*>(t + 0x10) = ring;
    *ring = addr_of(ring);
    *reinterpret_cast<be<u32>*>(t + 0x1c) = 0;
    *reinterpret_cast<be<u32>*>(t + 0x14) = flags;
    *reinterpret_cast<be<u32>*>(t + 0x18) = 0;
    *reinterpret_cast<bep<u8>*>(t + 0x24) = ch;
    class3_set_vt(t, k_c3tr_4160);
    *reinterpret_cast<be<u32>*>(t + 0x28) = u32(*reinterpret_cast<be<u32>*>(ch + 0x204));
    return t;
}

// @gow1 00374038
void* class3_track_make_9(void* ch, u32 flags) {
    return class3_track_make(static_cast<u8*>(ch), flags, k_c3tr_3e30);
}

// @gow1 003740fc
void* class3_track_make_3(void* ch, u32 flags) {
    return class3_track_make(static_cast<u8*>(ch), flags, k_c3tr_3a90);
}

// @gow1 00373dec
void* class3_track_make_4(void* ch, u32 flags) {
    return class3_track_make(static_cast<u8*>(ch), flags, k_c3tr_3c60);
}

// @gow1 00373f74
void* class3_track_make_5(void* ch, u32 flags) {
    return class3_track_make(static_cast<u8*>(ch), flags, k_c3tr_3b78);
}

// @gow1 00373d28
void* class3_track_make_8(void* ch, u32 flags) {
    return class3_track_make(static_cast<u8*>(ch), flags, k_c3tr_3d48);
}

// @gow1 00373c64
void* class3_track_make_11(void* ch, u32 flags) {
    return class3_track_make(static_cast<u8*>(ch), flags, k_c3tr_3f58);
}

// class3_channel_add_track (0x11f5a0) moved to src/engine/engine/class3_track.cpp

// @gow1 00134a1c
u8* class3_track_alloc_eval(u8* track) {
    u8* ch = *reinterpret_cast<bep<u8>*>(track + 0x24);
    Class3Level* l = class3_level_of(*reinterpret_cast<bep<u8>*>(ch + 0x14));
    const u32 kind = vcall<u32>(ch, 7);
    class3_ensure_pools(l);
    return static_cast<u8*>(mem::pool_alloc(class3_pool_at(l, 0x84 + kind * 4).get()));
}

// @gow1 00133c60
void class3_eval_after_init(u8* e, u8* data) {
    u8* ch = *reinterpret_cast<bep<u8>*>(e + 0x50);
    if (vcall<u32>(ch, 7) != 0) return;
    (void)data;
}

// @gow1 00133eac @gow1 00133f68
void class3_eval_init(u8* e, u8* data, u8* owner) {
    class3_set_vt(e, k_c3ev_41e8);
    *reinterpret_cast<be<u32>*>(e + 4) = 0;
    *reinterpret_cast<be<u32>*>(e + 8) = 0;
    auto* ring = reinterpret_cast<be<u32>*>(e + 0x48);
    *ring = addr_of(ring);
    *reinterpret_cast<bep<void>*>(e + 0x4c) = ring;
    *reinterpret_cast<be<u32>*>(e + 0x44) = 0;
    *reinterpret_cast<bep<u8>*>(e + 0x50) = owner;
    *reinterpret_cast<be<u32>*>(e + 0x58) = 0;
    *reinterpret_cast<be<u32>*>(e + 0x54) = 0;
    *reinterpret_cast<be<f32>*>(e + 0x10) = f32(*reinterpret_cast<be<f32>*>(data + 0xc));
    *reinterpret_cast<be<u32>*>(e + 0x40) = 0xffff;
    *reinterpret_cast<be<u32>*>(e + 0xc) = 0;
    *reinterpret_cast<be<u32>*>(e + 0x30) = u32(*reinterpret_cast<be<u32>*>(data));
    *reinterpret_cast<be<f32>*>(e + 0x2c) = 1.0f;
    *reinterpret_cast<be<f32>*>(e + 0x1c) = 1.0f;
    *reinterpret_cast<be<f32>*>(e + 0x20) = 1.0f;
    *reinterpret_cast<be<f32>*>(e + 0x28) = 1.0f;
    *reinterpret_cast<be<u32>*>(e + 0x38) = 0;
    *reinterpret_cast<be<u32>*>(e + 0x24) = 0;
    *reinterpret_cast<bep<u8>*>(e + 0x3c) = data;
    class3_eval_after_init(e, data);
    *reinterpret_cast<be<f32>*>(e + 0x14) = -f32(*reinterpret_cast<be<f32>*>(data + 0x70));
}

// @gow1 00133a14
f32 class3_eval_dt(u8* e) {
    u8* ch = *reinterpret_cast<bep<u8>*>(e + 0x50);
    u8* anim = *reinterpret_cast<bep<u8>*>(ch + 0x14);
    return f32(*reinterpret_cast<be<f32>*>(anim + 0x3c)) * f32(g_0052b750) * f32(*reinterpret_cast<be<f32>*>(e + 0x10));
}

// @gow1 00134024
void class3_eval_open(u8* e) {
    u8* data = *reinterpret_cast<bep<u8>*>(e + 0x3c);
    const f32 z = 0.0f;
    const f32 base = data ? f32(*reinterpret_cast<be<f32>*>(data + 0x1c)) : z;
    const f32 dt = class3_eval_dt(e);
    if (u32(*reinterpret_cast<be<u32>*>(e + 0x58)) == addr_of(data)) {
        f32 t = f32(*reinterpret_cast<be<f32>*>(e + 0x54));
        const f32 s = base + dt;
        if (!(t < s)) t = s;
        *reinterpret_cast<be<f32>*>(e + 0xc) = t;
    } else {
        f32 t = base + dt;
        if (t > z) t = z;
        *reinterpret_cast<be<f32>*>(e + 0xc) = t;
    }
    *reinterpret_cast<be<f32>*>(e + 0x14) = -f32(*reinterpret_cast<be<f32>*>(data + 0x70));
    const u32 keep = u32(*reinterpret_cast<be<u32>*>(e + 0x30)) & 0x90;
    *reinterpret_cast<be<u32>*>(e + 0x30) = u32(*reinterpret_cast<be<u32>*>(data)) | keep;
}

void* class3_track_make_eval_owned(void* track, u8* data, u32 base);   // eval_owned_b.cpp (B)
// mode bit 1 without bit 2: the evaluator that owns its targets (`base`: the base vtable's PS3 address)
static void* class3_track_make_eval_vt(u8* track, u8* data, u32 mode, const C3ChFn* vt, u32 base) {
    u8* e = nullptr;
    if (mode == 0 || (mode & 2)) {
        e = class3_track_alloc_eval(track);
        class3_eval_init(e, data, *reinterpret_cast<bep<u8>*>(track + 0x24));
        class3_set_vt(e, vt);
        *reinterpret_cast<be<u32>*>(e + 0x5c) = 0;
        *reinterpret_cast<be<u32>*>(e + 0x60) = 0;
        *reinterpret_cast<be<u32>*>(e + 0x64) = u32(*reinterpret_cast<be<u32>*>(track + 0x30));
        *reinterpret_cast<be<u32>*>(e + 0x68) = u32(*reinterpret_cast<be<u32>*>(track + 0x34));
        *reinterpret_cast<be<u32>*>(e + 0x6c) = 0;
        *reinterpret_cast<be<u32>*>(e + 0x5c) = u32(*reinterpret_cast<be<u32>*>(track + 0x28));
        *reinterpret_cast<be<u32>*>(e + 0x60) = u32(*reinterpret_cast<be<u32>*>(track + 0x2c));
    } else if (mode & 1) {
        e = static_cast<u8*>(class3_track_make_eval_owned(track, data, base));
    }
    return e;
}

// @gow1 00379048 @gow2-open 0040a22c @gow2-open 00409a6c
void* class3_track_make_eval(void* track, u8* data, u32 mode) {
    return class3_track_make_eval_vt(static_cast<u8*>(track), data, mode, k_c3ev_3e48, 0x4d3e48);
}

// @gow1 00378e58
void* class3_track_make_eval_3(void* track, u8* data, u32 mode) {
    return class3_track_make_eval_vt(static_cast<u8*>(track), data, mode, k_c3ev_3aa8, 0x4d3aa8);
}

// @gow1 00379428
void* class3_track_make_eval_4(void* track, u8* data, u32 mode) {
    return class3_track_make_eval_vt(static_cast<u8*>(track), data, mode, k_c3ev_3c78, 0x4d3c78);
}

// @gow1 00379238
void* class3_track_make_eval_5(void* track, u8* data, u32 mode) {
    return class3_track_make_eval_vt(static_cast<u8*>(track), data, mode, k_c3ev_3b90, 0x4d3b90);
}

// @gow1 00379618
void* class3_track_make_eval_8(void* track, u8* data, u32 mode) {
    return class3_track_make_eval_vt(static_cast<u8*>(track), data, mode, k_c3ev_3d60, 0x4d3d60);
}

// @gow1 00378c68 @gow2-open 0040968c @gow2-open 0040987c @gow2-open 00409c5c @gow2-open 00409e4c @gow2-open 0040a03c
void* class3_track_make_eval_11(void* track, u8* data, u32 mode) {
    return class3_track_make_eval_vt(static_cast<u8*>(track), data, mode, k_c3ev_3f70, 0x4d3f70);
}

// ---- the pose channel's evaluator (vtable 0x4d41c0, kind-0 eval pool 0x1f8 bytes) ----
// A pose evaluator keeps up to three per-joint 16-byte buffers carved out of one block from the class 3
// level's size-classed pools, chosen by the channel's animation flags 0x1000 / 0x2000 / 0x4000. Opening it
// seeds them from the channel's bind pose (+0x208 / +0x20c / +0x210, one 16-byte entry per joint).
struct PoseEval {
    u8 _base[0x50];               // 0x00 the common evaluator (class3_eval_init)
    bep<u8> channel;              // 0x50 the pose channel
    u8 _54[8];                    // 0x54
    bep<be<u32>> rot;             // 0x5c per joint, from channel +0x208 in 18.14 fixed point (flag 0x1000)
    bep<be<u32>> pos;             // 0x60 per joint, copy of channel +0x20c (flag 0x2000)
    bep<be<u32>> scale;           // 0x64 per joint, copy of channel +0x210 (flag 0x4000)
    be<u32> joints;               // 0x68
    bep<JointDef> joint_defs;     // 0x6c the model's joints
    be<u16> masks[3][0x40];       // 0x70 three per-joint-group words, cleared on open
    be<u32> mask_count;           // 0x1f0 the track's +0x28 (joints / 4)
    be<u32> fresh;                // 0x1f4 1 unless the frame data has flags 0x108
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(PoseEval, channel, 0x50);
GOWC_OFFSET(PoseEval, rot, 0x5c);
GOWC_OFFSET(PoseEval, joints, 0x68);
GOWC_OFFSET(PoseEval, masks, 0x70);
GOWC_OFFSET(PoseEval, mask_count, 0x1f0);
#pragma clang diagnostic pop
GOWC_SIZE(PoseEval, 0x1f8);

void mat3_mul_in_place(be<f32>* a, const be<f32>* b);   // 0x1cc170 anim_compose.cpp

// @gow1 0012df3c  joint j's local matrix from the pose evaluator's buffers: the rotation (a quaternion,
// normalised, when the joint's flags have 0x8000, else three angles; both 18.14 fixed point in units of
// 2 pi / 16384), then the joint's bind rotation (flag 8: the channel's +0x70 table, entry +0xa), the scale
// (flag 1: rows 0..2 by x, y, z) and the position as row 3
void class3_pose_joint_matrix(Mat4* out, void* eval, s32 j) {
    auto* e = static_cast<PoseEval*>(eval);
    const JointDef& jd = e->joint_defs.get()[j];
    const be<u32>* r = e->rot.get() + 4 * j;
    constexpr f32 kUnit = 0.000383495f;   // 0x39c90fd8
    auto angle = [&](int i) { return f32(s32(u32(r[i])) >> 14) * kUnit; };
    be<f32>* m = out->m;
    if (u32(jd.flags) & 0x8000) {
        f32 x = angle(0), y = angle(1), z = angle(2), w = angle(3);
        const f32 len = std::sqrt(std::fma(w, w, std::fma(z, z, std::fma(x, x, y * y))));
        if (len != 0.0f) {
            y = y / len;
            z = z / len;
            w = w / len;
            x = x / len;
        }
        const f32 z2 = z + z, y2 = y + y, x2 = x + x;
        const f32 zz = z2 * z, yy = y2 * y, xx = x2 * x;
        m[3] = 0.0f;
        m[7] = 0.0f;
        m[11] = 0.0f;
        m[0] = 1.0f - (zz + yy);
        m[1] = z2 * w + x2 * y;
        m[2] = z2 * x - y2 * w;
        m[4] = y2 * x - z2 * w;
        m[5] = 1.0f - (zz + xx);
        m[6] = z2 * y + x2 * w;
        m[8] = z2 * x + y2 * w;
        m[9] = z2 * y - x2 * w;
        m[10] = 1.0f - (yy + xx);
    } else {
        mat_rotation(angle(0), angle(1), angle(2), out);
    }
    if (u32(jd.flags) & 8) {
        u8* tab = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(e->channel.get() + 0x70)));
        const u32 at = u32(*reinterpret_cast<be<u32>*>(tab + 4)) +
                       u32(s32(*reinterpret_cast<const be<s16>*>(reinterpret_cast<const u8*>(&jd) + 0xa))) * 64;
        mat3_mul_in_place(m, reinterpret_cast<const be<f32>*>(tab + at));
    }
    if (u32(jd.flags) & 1) {
        const be<f32>* s = reinterpret_cast<const be<f32>*>(e->scale.get() + 4 * j);
        for (int row = 0; row < 3; ++row)
            for (int c = 0; c < 4; ++c) m[row * 4 + c] = f32(m[row * 4 + c]) * f32(s[row]);
    }
    const be<u32>* p = e->pos.get() + 4 * j;
    for (int c = 0; c < 4; ++c) reinterpret_cast<be<u32>*>(m)[12 + c] = u32(p[c]);
}

static void pose_zero(be<u32>* buf, u32 joints) {
    for (u32 i = 0; i < joints * 4; ++i) buf[i] = 0;
}

// one 16-byte joint entry of a pose buffer
static void pose_copy4(be<u32>* dst, const be<u32>* src, u32 shift) {
    for (int k = 0; k < 4; ++k) dst[k] = u32(src[k]) << shift;
}

// @gow1 0012d7bc (GOW2 0x21fe94: src/gow2/engine/class3_track2.cpp)  slot 3: open; seeds the buffers from the bind pose (or zeroes them for an additive clip)
void class3_pose_eval_open(PoseEval* e) {
    const u32 n = u32(e->joints);
    u8* raw = reinterpret_cast<u8*>(e);
    class3_eval_open(raw);
    const u32 flags = u32(*reinterpret_cast<be<u32>*>(raw + 0x30));
    be<u32>* rot = e->rot.get();
    be<u32>* pos = e->pos.get();
    be<u32>* scale = e->scale.get();
    if ((flags & 8) && !(flags & 0x100)) {
        // additive: every buffer starts at zero
        if (pos) pose_zero(pos, n);
        if (rot) pose_zero(rot, n);
        if (scale) pose_zero(scale, n);
    } else {
        u8* ch = e->channel.get();
        const be<u32>* bind_scale = (*reinterpret_cast<bep<be<u32>>*>(ch + 0x210)).get();
        const be<u32>* bind_pos = (*reinterpret_cast<bep<be<u32>>*>(ch + 0x20c)).get();
        const be<u32>* bind_rot = (*reinterpret_cast<bep<be<u32>>*>(ch + 0x208)).get();
        if (pos) for (u32 i = 0; i < n; ++i) pose_copy4(pos + i * 4, bind_pos + i * 4, 0);
        if (rot) for (u32 i = 0; i < n; ++i) pose_copy4(rot + i * 4, bind_rot + i * 4, 14);
        if (scale) for (u32 i = 0; i < n; ++i) pose_copy4(scale + i * 4, bind_scale + i * 4, 0);
    }
    // 0x170 is cleared first, then 0xf0 and 0x70 (all the same index)
    for (u32 i = 0; i < u32(e->mask_count); ++i) {
        e->masks[2][i] = 0;
        e->masks[1][i] = 0;
        e->masks[0][i] = 0;
    }
    e->fresh = (flags & 0x108) ? 0 : 1;
}

// @gow1 0012f060 @gow1 0012f1a0 @gow1 0012f2e0  the pose evaluator's destructors (both slots do the same): its joint block
// back to the channel level's sized pool, then the base destructor (binds released, the ring freed)
static void class3_pose_eval_destruct(PoseEval* e) {
    u8* raw = reinterpret_cast<u8*>(e);
    u8* ch = e->channel.get();
    const u32 buffers = u32(*reinterpret_cast<be<u32>*>(ch + 0x220));
    u8* block = reinterpret_cast<u8*>(e->rot.get());
    if (!block) block = reinterpret_cast<u8*>(e->pos.get());
    if (!block) block = reinterpret_cast<u8*>(e->scale.get());
    if (block) {
        Class3Level* l = class3_level_of(*reinterpret_cast<bep<u8>*>(ch + 0x14));
        const u32 bytes = (buffers << 4) * u32(e->joints);
        mem::pool_free(l->sized.get()[bytes / u32(l->stride)].get(), block);
    }
    class3_eval_destruct(raw);
}

static const C3ChFn k_c3ev_41c0[] = {C3K(class3_pose_eval_destruct), C3K(class3_pose_eval_destruct), C3K(pose_eval_advance), C3K(class3_pose_eval_open),
                                     C3K(c3ch_kind_3), C3K(c3ch_ret0), C3K(class3_eval_needs_sample), C3K(class3_eval_mark_data)};  // @gow1 004d41c0

// @gow1 0012e410 @gow1 0012e2dc  the constructor: carves the joint buffers out of `block` and opens the evaluator
static void class3_pose_eval_construct(PoseEval* e, u8* data, Model* model, u8* ch, u8* block, u32 mask_count) {
    u8* raw = reinterpret_cast<u8*>(e);
    class3_eval_init(raw, data, ch);
    class3_set_vt(raw, k_c3ev_41c0);
    const u32 joints = u16(model->num_joints);
    e->mask_count = mask_count;
    e->joints = joints;
    e->joint_defs = model->joints.get();
    u8* anim = *reinterpret_cast<bep<u8>*>(e->channel.get() + 0xc);   // the channel's animation
    const u32 have = u32(*reinterpret_cast<be<u32>*>(anim + 8));       // which joint tracks it carries
    u8* at = block;
    auto take = [&](u32 bit) -> u8* {
        if (!(have & bit)) return nullptr;
        u8* p = at;
        at += joints * 16;
        return p;
    };
    e->rot = reinterpret_cast<be<u32>*>(take(0x1000));
    e->pos = reinterpret_cast<be<u32>*>(take(0x2000));
    e->scale = reinterpret_cast<be<u32>*>(take(0x4000));
    class3_pose_eval_open(e);
}

// @gow1 0012637c  pose track slot 2: a pose evaluator for frame data `data` (`mode` unused)
void* class3_pose_track_make_eval(u8* track, u8* data, u32) {
    u8* ch = *reinterpret_cast<bep<u8>*>(track + 0x24);
    const u32 buffers = u32(*reinterpret_cast<be<u32>*>(ch + 0x220));
    Model* model = *reinterpret_cast<bep<Model>*>(ch + 0x80);
    Class3Level* l = class3_level_of(*reinterpret_cast<bep<u8>*>(ch + 0x14));
    const u32 joints = u32(*reinterpret_cast<be<u32>*>(ch + 0x64));
    class3_ensure_pools(l);
    const u32 bytes = joints * (buffers << 4);
    u8* block = static_cast<u8*>(mem::pool_alloc(l->sized.get()[bytes / u32(l->stride)].get()));
    auto* e = reinterpret_cast<PoseEval*>(class3_track_alloc_eval(track));
    class3_pose_eval_construct(e, data, model, ch, block, u32(*reinterpret_cast<be<u32>*>(track + 0x28)));
    return e;
}

// class3_track_bind_frame (0x134b88) moved to src/engine/engine/class3_track.cpp

// class3_channel_open_track (0x11fa94) moved to src/engine/engine/class3_track.cpp

// Tracks hang off a channel's ring at +0x18 and evaluators off a track's ring at +0xc; both keep their
// link at +4, so the object is 4 bytes behind the link (0 stays 0).
static u8* class3_obj_of(u32 link) { return link ? reinterpret_cast<u8*>(uintptr_t(link - 4)) : nullptr; }
static u32 class3_link_of(u8* o) { return o ? addr_of(o) + 4 : 0; }
static u8* class3_first(u8* head) { return class3_obj_of(u32(*reinterpret_cast<be<u32>*>(head))); }
static u8* class3_next(u8* o) { return class3_obj_of(u32(*reinterpret_cast<be<u32>*>(o + 4))); }

static void class3_unlink(u8* o) {
    auto* link = reinterpret_cast<ObjLink*>(o + 4);
    ObjLink* prev = link->prev.get();
    prev->next = link->next;
    ObjLink* next = link->next.get();
    link->next = nullptr;
    next->prev = prev;
    link->prev = nullptr;
}

// A track's or evaluator's pool: kind-indexed by the channel's +0x2c.
// @gow1 0011f778
void class3_channel_free_track(u8* ch, u8* track) {
    Class3Level* l = class3_level_of(*reinterpret_cast<bep<u8>*>(ch + 0x14));
    const u32 kind = u32(*reinterpret_cast<be<u32>*>(ch + 0x2c));
    class3_ensure_pools(l);
    mem::pool_free(class3_pool_at(l, 0xc0 + kind * 4).get(), track);
}

// @gow1 0011f820  (GOW2 0x210840: class3_track2.cpp)
void class3_channel_remove_track(u8* ch, u8* track) {
    auto* n = reinterpret_cast<be<u32>*>(ch + 0x10);
    *n = u32(*n) - 1;
    class3_unlink(track);
    vcall<void>(track, 0);
    class3_channel_free_track(ch, track);
}

// @gow1 00134cfc
void class3_track_free_eval(u8* track, u8* e) {
    u8* ch = *reinterpret_cast<bep<u8>*>(track + 0x24);
    Class3Level* l = class3_level_of(*reinterpret_cast<bep<u8>*>(ch + 0x14));
    const u32 kind = u32(*reinterpret_cast<be<u32>*>(ch + 0x2c));
    class3_ensure_pools(l);
    mem::pool_free(class3_pool_at(l, 0x84 + kind * 4).get(), e);
}

// @gow1 00134db0  (GOW2 0x22771c: class3_track2.cpp)
void class3_track_remove_eval(u8* track, u8* e) {
    class3_unlink(e);
    vcall<void>(e, 0);
    class3_track_free_eval(track, e);
    auto* n = reinterpret_cast<be<u32>*>(track + 0x18);
    *n = u32(*n) - 1;
}

// 1 when no evaluator of the track is still running (eval +0x30 bit 3); track flag 8 = busy, 0x20 = done.
// @gow1 00134ae8
s32 class3_track_idle(u8* track) {
    const u32 flags = u32(*reinterpret_cast<be<u32>*>(track + 0x14));
    if (flags & 8) return 0;
    if (flags & 0x20) return 1;
    u8* head = track + 0xc;
    for (u8* e = class3_first(head); class3_link_of(e) != addr_of(head); e = class3_next(e)) {
        if (u32(*reinterpret_cast<be<u32>*>(e + 0x30)) & 8) return 0;
    }
    return 1;
}

// The evaluator flag word (+0x30) of every evaluator of every track of a channel.
// class3_channel_clear_eval_flags (0x1207ec) moved to src/engine/engine/class3_track.cpp (GOW2's channels use it)
void class3_channel_clear_eval_flags(u8* ch, u32 mask);

// class3_channel_set_eval_flags (0x1208ac) moved to src/engine/engine/class3_track.cpp (GOW2's channels use it)
void class3_channel_set_eval_flags(u8* ch, u32 mask);

// The longest clip (frame data +0x1c) any evaluator of the channel plays; 0 without one.
// @gow1 0012146c
f32 class3_channel_length(u8* ch) {
    f32 longest = 0.0f;
    u8* head = ch + 0x18;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        u8* eh = t + 0xc;
        for (u8* e = class3_first(eh); class3_link_of(e) != addr_of(eh); e = class3_next(e)) {
            f32 len = 0.0f;
            if (u8* data = *reinterpret_cast<bep<u8>*>(e + 0x3c)) len = *reinterpret_cast<be<f32>*>(data + 0x1c);
            if (longest < len) longest = len;
        }
    }
    return longest;
}

// The latest time (+0xc) of any of the channel's evaluators (0 with none).
// @gow1 00120668
f32 class3_channel_time(u8* ch) {
    f32 latest = 0.0f;
    u8* head = ch + 0x18;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        u8* eh = t + 0xc;
        for (u8* e = class3_first(eh); class3_link_of(e) != addr_of(eh); e = class3_next(e)) {
            const f32 at = *reinterpret_cast<be<f32>*>(e + 0xc);
            if (!(latest >= at)) latest = at;
        }
    }
    return latest;
}

// Moves every evaluator's time (+0xc) to `time`, at most its clip length + its step. Tracks that are done
// (0x20) are skipped unless flagged 0x40000.
// @gow1 001231b4
void class3_channel_seek(u8* ch, f32 time) {
    u8* head = ch + 0x18;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        const u32 flags = u32(*reinterpret_cast<be<u32>*>(t + 0x14));
        if ((flags & 0x20) && !(flags & 0x40000)) continue;
        u8* eh = t + 0xc;
        for (u8* e = class3_first(eh); class3_link_of(e) != addr_of(eh); e = class3_next(e)) {
            f32 len = 0.0f;
            if (u8* data = *reinterpret_cast<bep<u8>*>(e + 0x3c)) len = *reinterpret_cast<be<f32>*>(data + 0x1c);
            const f32 end = len + class3_eval_dt(e);
            *reinterpret_cast<be<f32>*>(e + 0xc) = (time < end) ? time : end;
        }
    }
}

// Removes the evaluators that are not running.
// @gow1 00134e64
void class3_track_drop_evals(u8* track) {
    u8* head = track + 0xc;
    u8* e = class3_first(head);
    while (class3_link_of(e) != addr_of(head)) {
        u8* next = class3_next(e);
        if (!(u32(*reinterpret_cast<be<u32>*>(e + 0x30)) & 8)) class3_track_remove_eval(track, e);
        e = next;
    }
}

// Channel slot 10: drops every track (keep_busy 0), or only the idle ones and the idle evaluators of the
// others (tracks flagged 0x108 keep theirs).
// @gow1 00120148  (GOW2 0x211144: src/gow2/engine/class3_track2.cpp)
void class3_channel_reset(u8* ch, u32 keep_busy, u32) {
    u8* head = ch + 0x18;
    u8* t = class3_first(head);
    while (class3_link_of(t) != addr_of(head)) {
        u8* cur = t;
        t = class3_next(cur);
        if (!keep_busy || class3_track_idle(cur)) {
            class3_channel_remove_track(ch, cur);
        } else if (!(u32(*reinterpret_cast<be<u32>*>(cur + 0x14)) & 0x108)) {
            class3_track_drop_evals(cur);
        }
    }
}

// Channel slot 3 (apply): slot 3 of each evaluator of each track.
// class3_channel_apply (0x120278) moved to src/engine/engine/class3_track.cpp (GOW2 shares it)
void class3_channel_apply(u8* ch);

// Slot 10 of the kind-0 channel (0x4d4180): the base reset; a full reset (b == 0) also destroys the
// channel's own track at +0x74 (when +0x78 is set).
// @gow1 001264a4  (GOW2 0x217fdc: class3_track2.cpp)
void class3_channel_reset_kind0(u8* ch, u32 a, u32 b) {
    class3_channel_reset(ch, a, b);
    if (b != 0) return;
    auto& own = *reinterpret_cast<be<u32>*>(ch + 0x78);
    if (u32(own) == 0) return;
    own = 0;
    u8* track = *reinterpret_cast<bep<u8>*>(ch + 0x74);
    reinterpret_cast<void (*)(u8*)>((*reinterpret_cast<bep<const C3ChFn>*>(track)).get()[0])(track);
    class3_channel_free_track(ch, *reinterpret_cast<bep<u8>*>(ch + 0x74));
    *reinterpret_cast<be<u32>*>(ch + 0x74) = 0;
}

// The channel base destructor body (vtable 0x4d4120): drop every track.
// @gow1 00120260 @gow2-open 0021125c @gow2-open 00211dd4 @gow2-open 00211dec @gow1 00120de4 @gow1 00120dcc (also vtable 0x4d4120 slots 0 and 1)
void class3_channel_destruct(u8* ch) {
    class3_set_vt(ch, class3_channel_base_vt);
    class3_channel_reset(ch, 0, 0);
}

// The pose channel's destructor (vtable 0x4d4180 slots 0 and 1): its track (if it has one) destroyed and
// freed, then the base.
// @gow1 0012684c @gow2-open 00218388 @gow1 00126548 @gow2-open 00218080 @gow1 001268d8 @gow2-open 00218414
void class3_pose_channel_destruct(u8* ch) {
    class3_set_vt(ch, k_c3ch_4180);
    if (*reinterpret_cast<be<u32>*>(ch + 0x78)) {
        u8* track = *reinterpret_cast<bep<u8>*>(ch + 0x74);
        reinterpret_cast<void (*)(u8*)>((*reinterpret_cast<bep<const C3ChFn>*>(track)).get()[0])(track);
        class3_channel_free_track(ch, *reinterpret_cast<bep<u8>*>(ch + 0x74));
    }
    class3_channel_destruct(ch);
}

namespace {
// the pool of a level's sized blocks for `bytes` (info: what class3_sized_info gave, the level's +0x100)
mem::Pool* class3_sized_pool(u32* info, u32 bytes) {
    auto* l = reinterpret_cast<Class3Level*>(reinterpret_cast<u8*>(info) - 0x100);
    return l->sized.get()[bytes / u32(l->stride)].get();
}
// the sized channels' common part (the 0x4d3af8 / 0x4d3cc8 / ... base classes): the tracks dropped, the
// channel's block (+0x60, 8 bytes per joint) back to its sized pool, then the channel base
void class3_sized_channel_destruct(u8* ch, const C3ChFn* vt) {
    class3_set_vt(ch, vt);
    class3_channel_reset(ch, 0, 1);
    u32* info = class3_sized_info(*reinterpret_cast<bep<u8>*>(ch + 0x14));
    const u32 joints = *reinterpret_cast<be<u32>*>(ch + 0x24);
    mem::pool_free(class3_sized_pool(info, (joints & 0x1fffffff) * 8), *reinterpret_cast<bep<u8>*>(ch + 0x60));
    class3_channel_destruct(ch);
}
}  // namespace

// Sized channel destructors (slots 0 and 1 of each vtable are the same code; a derived class stores its own
// vtable, then its base's, then runs the base's body).
// @gow1 0037ae04 @gow2-open 0040cbd4 @gow2-open 0040cc70 @gow1 0037ad68
void class3_channel_3af8_destruct(u8* ch) { class3_sized_channel_destruct(ch, k_c3ch_3af8); }
// @gow1 0037c140 @gow2-open 0040cb34 @gow2-open 0040d56c @gow2-open 0040d744 @gow1 003757f0 @gow2-open 00407678
void class3_channel_3a50_destruct(u8* ch) {
    class3_set_vt(ch, k_c3ch_3a50);
    class3_channel_3af8_destruct(ch);
}
// @gow1 0037aa54 @gow1 0037a9b8
void class3_channel_3cc8_destruct(u8* ch) { class3_sized_channel_destruct(ch, k_c3ch_3cc8); }
// @gow1 0037aaf0 @gow1 0037c53c
void class3_channel_3c20_destruct(u8* ch) {
    class3_set_vt(ch, k_c3ch_3c20);
    class3_channel_3cc8_destruct(ch);
}
// @gow1 0037b5a0 @gow2-open 0040d2fc @gow2-open 0040d398 @gow2-open 0040d434 @gow2-open 0040d4d0 @gow2-open 0040d60c @gow2-open 0040d6a8 @gow2-open 0040d9bc @gow2-open 0040da58 @gow2-open 0040db94 @gow2-open 0040dc30 @gow2-open 0040d7e4 @gow2-open 0040d880 @gow1 0037b504
void class3_channel_3be0_destruct(u8* ch) { class3_sized_channel_destruct(ch, k_c3ch_3be0); }
// @gow1 0037c1e0 @gow2-open 0040d91c @gow2-open 0040e758 @gow1 0037b63c
void class3_channel_3b38_destruct(u8* ch) {
    class3_set_vt(ch, k_c3ch_3b38);
    class3_channel_3be0_destruct(ch);
}
// @gow1 0037ac2c @gow1 0037ab90
void class3_channel_3db0_destruct(u8* ch) { class3_sized_channel_destruct(ch, k_c3ch_3db0); }
// @gow1 0037acc8 @gow1 0037c320 @gow2-open 0040e6b8 @gow2-open 0040daf4
void class3_channel_3d08_destruct(u8* ch) {
    class3_set_vt(ch, k_c3ch_3d08);
    class3_channel_3db0_destruct(ch);
}
// @gow1 0037b3c8 @gow1 0037b32c
void class3_channel_3e98_destruct(u8* ch) { class3_sized_channel_destruct(ch, k_c3ch_3e98); }
// @gow1 0037b464 @gow1 0037c5dc @gow2-open 0040dccc @gow2-open 0040e3fc
void class3_channel_3df0_destruct(u8* ch) {
    class3_set_vt(ch, k_c3ch_3df0);
    class3_channel_3e98_destruct(ch);
}
// @gow1 0037c898 @gow2-open 0040e35c @gow2-open 0040e49c @gow2-open 0040e7f8 @gow2-open 0040ea14 @gow1 0037c67c
void class3_channel_3ed8_destruct(u8* ch) {
    class3_set_vt(ch, k_c3ch_3ed8);
    class3_channel_3af8_destruct(ch);
}
// @gow1 0037b1f0 @gow1 0037b154
void class3_channel_3fc0_destruct(u8* ch) { class3_sized_channel_destruct(ch, k_c3ch_3fc0); }
// @gow1 0037c280 @gow1 0037b28c
void class3_channel_3f18_destruct(u8* ch) {
    class3_set_vt(ch, k_c3ch_3f18);
    class3_channel_3fc0_destruct(ch);
}
// @gow1 0037b0b8 @gow1 0037b01c
void class3_channel_4000_destruct(u8* ch) { class3_sized_channel_destruct(ch, k_c3ch_4000); }
// @gow1 003803d8 @gow2-open 00411a20 @gow2-open 00411fe8 @gow1 00380188  (type 13: 0x4d43f8 over 0x4d3a50 over 0x4d3af8)
void class3_channel_43f8_destruct(u8* ch) {
    class3_set_vt(ch, k_c3ch_43f8);
    class3_channel_3a50_destruct(ch);
}

// The type 12 channel's destructor (vtable 0x4d4438 slots 0 and 1): the tracks dropped; each joint's block
// (+0x70[i], its size in words at +0x64[i]), the joint table (+0x6c, 12 bytes per joint) and the +0x78
// block (+0x7c halfwords) back to the sized pools of the info kept at +0x128; then the 0x4d4000 base.
// @gow1 00380478 @gow2-open 00411ac0 @gow1 003807e4 @gow2-open 00411e2c
void class3_channel12_destruct(u8* ch) {
    auto* w = reinterpret_cast<be<u32>*>(ch);
    class3_set_vt(ch, k_c3ch_4438);
    class3_channel_reset(ch, 0, 1);
    u32* info = ptr<u32>(u32(w[0x4a]));
    const u32 sizes = w[0x19];
    u32 n = w[9];
    for (u32 i = 0; i < n; n = w[9]) {
        const u32 size = *ptr<be<u32>>(sizes + i * 4);
        const u32 block = *ptr<be<u32>>(u32(w[0x1c]) + i * 4);
        ++i;
        mem::pool_free(class3_sized_pool(info, size * 4), ptr<u8>(block));
    }
    mem::pool_free(class3_sized_pool(info, n * 16 - n * 4), ptr<u8>(u32(w[0x1b])));
    mem::pool_free(class3_sized_pool(info, u32(w[0x1f]) * 2), ptr<u8>(u32(w[0x1e])));
    class3_channel_4000_destruct(ch);
}

// Track destructor (GOW2: class3_track_destruct2, src/gow2/engine/class3_track2.cpp) (every track vtable's slot 0; the derived copies first store their own vtable, then
// the base 0x4d4210): removes all evaluators.
// @gow1 0037dc34 @gow1 0037dcdc (the pose track's two slots)
// @gow1 0037f4d0 @gow1 0037f434 @gow1 00376af0 @gow1 003769a0 @gow1 00376d90 @gow1 00376c40 @gow1 00376ee0 @gow1 00376850 @gow1 0037ff08 @gow2-open 0041153c @gow2-open 004115f0 @gow1 0037fe54 @gow1 00376700
// @gow1 003767a8 @gow1 003768f8 @gow1 00376a48 @gow1 00376b98 @gow1 00376ce8 @gow1 00376e38 @gow1 00373bbc (slot 1 copies)
void class3_track_destruct(u8* t) {
    class3_set_vt(t, k_c3tr_4210);
    u8* head = t + 0xc;
    u8* e = class3_first(head);
    while (class3_link_of(e) != addr_of(head)) {
        u8* next = class3_next(e);
        class3_track_remove_eval(t, e);
        e = next;
    }
}

// Releases the objects an evaluator bound (ring at +0x48 of 12-byte nodes {next, prev, ObjHdr*}):
// deactivate first when the object is active (state bit 2), then destroy, through its class manager.
// class3_eval_release_binds (0x133b1c) moved to src/engine/engine/class3_track.cpp (GOW2's evaluators use it)
void class3_eval_release_binds(u8* e);

// Evaluator destructor (GOW2: class3_eval_destruct2, src/gow2/engine/class3_track2.cpp) (every evaluator vtable's slot 0; derived copies store their vtable, then the
// base 0x4d41e8).
// @gow1 0037f3a8 @gow1 0037f31c @gow1 0037a3a0 @gow1 0037a268 @gow1 0037a130 @gow1 0037a4d8 @gow1 0037a610 @gow1 0037a91c
// @gow1 0037a1cc @gow1 0037a304 @gow1 0037a43c @gow1 0037a574 @gow1 0037a7e4 @gow1 0037a880 (slot 1 copies)
void class3_eval_destruct(u8* e) {
    class3_set_vt(e, k_c3ev_41e8);
    class3_eval_release_binds(e);
    auto* head = reinterpret_cast<ObjLink*>(e + 0x48);
    for (ObjLink* n = head->next.get(); n != head;) {
        ObjLink* next = n->next.get();
        mem::pool_free(mem::g_heaps.pool_12, n);
        n = next;
    }
    head->prev = head;
    head->next = head;
}

u8* class3_channel_toggle_in(u8* ch, u8* data, s32 keep, u32 unused);   // 0x11ff60 anim_channel_b.cpp

// Number of evaluators over all tracks of a channel.
// class3_channel_eval_count (0x11f6cc) moved to src/engine/engine/class3_track.cpp (shared with GOW2's channel play)
u32 class3_channel_eval_count(u8* ch);

// Removes the finished tracks (flag 0x20) unless flagged 0x108.
// @gow1 0011f8c8 (GOW2 0x2108e8: src/gow2/engine/class3_track2.cpp)
void class3_channel_drop_done(u8* ch) {
    u8* head = ch + 0x18;
    u8* t = class3_first(head);
    while (class3_link_of(t) != addr_of(head)) {
        const u32 flags = *reinterpret_cast<be<u32>*>(t + 0x14);
        if ((flags & 0x20) && !(flags & 0x108)) {
            u8* next = class3_next(t);
            class3_channel_remove_track(ch, t);
            t = next;
        } else {
            t = class3_next(t);
        }
    }
}

// class3_track_add_eval (0x134800) moved to src/engine/engine/class3_track.cpp (shared with GOW2's channel play)
u8* class3_track_add_eval(u8* t, u8* clip, u32 mode, s32 key);

// @gow1 00135060  the track's evaluators as a blend line: `at` (0..1) picks a point between neighbours (of the
// count - 1 gaps); the two around it get weights (+0x1c) 1 - f and f, the others 0. Each of the two starts at
// `start` of its clip's length (+0x1c of its +0x3c, 0 without one), held under the length plus a frame.
void class3_track_blend_at(u8* t, f32 start, f32 at) {
    u8* evals[100];   // the PS3's stack buffer, unchecked
    const u32 n = *reinterpret_cast<be<u32>*>(t + 0x18);
    u8* e = class3_first(t + 0xc);
    for (u32 i = 0; i < n; ++i) {
        evals[i] = e;
        *reinterpret_cast<be<u32>*>(e + 0x1c) = 0;
        e = class3_next(e);
    }
    const f32 pos = f32(u32(n - 1)) * at;
    const s64 idx = s64(pos);
    const f32 w = 1.0f - (pos - f32(s32(idx)));
    auto place = [start](u8* ev, bool first) {
        u8* clip = *reinterpret_cast<bep<u8>*>(ev + 0x3c);
        const f32 len = clip ? f32(*reinterpret_cast<be<f32>*>(clip + 0x1c)) : 0.0f;
        f32 t0 = start * len;
        const f32 cap = len + class3_eval_dt(ev);
        if (first) t0 = cap > t0 ? t0 : cap;
        else t0 = t0 >= cap ? cap : t0;
        *reinterpret_cast<be<f32>*>(ev + 0xc) = t0;
    };
    u8* a = evals[s32(idx)];
    *reinterpret_cast<be<f32>*>(a + 0x1c) = w;
    place(a, true);
    if (u32(n - 1) <= u32(idx)) return;
    u8* b = evals[s32(idx) + 1];
    *reinterpret_cast<be<f32>*>(b + 0x1c) = 1.0f - w;
    place(b, false);
}

// A new track playing every clip of a set together (set flags & 0xc0e68 become the track's), each clip
// keyed by its +0x10; the track remembers the set (+0x20). The float argument is not used.
// @gow1 0011f9a0
u8* class3_channel_play_set(u8* ch, u8* set, f32) {
    u8* t = static_cast<u8*>(class3_channel_add_track(ch, u32(*reinterpret_cast<be<u32>*>(set + 8)) & 0xc0e68));
    const u32 n = *reinterpret_cast<be<u32>*>(set + 0xc);
    for (u32 i = 0; i < n; ++i) {
        u8* clip = ptr<u8>(addr_of(set) + u32(*reinterpret_cast<be<u32>*>(set + 0x30 + i * 4)));
        class3_track_add_eval(t, clip, 0, s32(*reinterpret_cast<be<s32>*>(clip + 0x10)));
    }
    *reinterpret_cast<bep<u8>*>(t + 0x20) = set;
    class3_track_blend_at(t, 0.0f, 0.5f);
    return t;
}

// The first evaluator of a track, or 0.
static u8* class3_track_first_eval(u8* t) { return class3_first(t + 0xc); }

// Channel slot 5: every track updates (slot 3, its "changed" bits) and a dead one (flag 0x10) is removed;
// anything changed (or the channel's owner +0x2c bits) runs the channel's slot 2.
// @gow1 0012046c
void class3_channel_update(u8* ch) {
    u32 changed = *reinterpret_cast<be<u32>*>(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(ch + 0x14))) + 0x2c);
    *reinterpret_cast<be<u32>*>(ch + 0x5c) = 0;
    u8* head = ch + 0x18;
    u8* t = class3_first(head);
    while (class3_link_of(t) != addr_of(head)) {
        if (u32(*reinterpret_cast<be<u32>*>(t + 0x14)) & 0x10) {
            u8* next = class3_next(t);
            class3_channel_remove_track(ch, t);
            t = next;
        } else {
            changed |= vcall<u32>(t, 3);
            t = class3_next(t);
        }
    }
    if (changed) vcall<void>(ch, 2);
}

// An evaluator's fields used below: +0xc the time, +0x10 the direction (+1 / -1), +0x14 the time last
// sampled, +0x1c / +0x20 / +0x28 the weight factors (+0x20 the blend weight, +0x24 its rate), +0x2c the
// weight last sampled, +0x30 the flags (1 loop, 2 hold at the end, 0x10 dead, 0x80 fading out, 0x10000
// end when the channel stops), +0x34 the flags last sampled, +0x38 the fade-out time, +0x3c the clip,
// +0x40 the clip last opened, +0x44 a listener told at either end, +0x48 the anims following the time,
// +0x50 the channel. A clip's +0x1c is its length, +0x70 its sampling step.
static f32 c3get(u8* o, u32 off) { return f32(*reinterpret_cast<be<f32>*>(o + off)); }
static void c3set(u8* o, u32 off, f32 v) { *reinterpret_cast<be<f32>*>(o + off) = v; }
static u32 c3flags(u8* o, u32 off) { return *reinterpret_cast<be<u32>*>(o + off); }
static void c3setflags(u8* o, u32 off, u32 v) { *reinterpret_cast<be<u32>*>(o + off) = v; }

// Eval slot 6: does the weight `w` need a new sample (a live evaluator whose flags, time or weight changed)?
// @gow1 00373a00
u32 class3_eval_needs_sample(u8* e, f32 w) {
    const u32 flags = c3flags(e, 0x30);
    if (s32(flags) < 0 || w == 0.0f) return 0;
    if (c3flags(e, 0x34) != flags) return 1;
    if (c3get(e, 0xc) != c3get(e, 0x14)) return 1;
    return w == c3get(e, 0x2c) ? 0 : 1;
}

// Eval slot 7: the clip is now the opened one
// class3_eval_mark_data (0x373a68) moved to src/engine/engine/class3_track.cpp (GOW2's channels use it)
void class3_eval_mark_data(u8* e);

// The blend weight (+0x20) moves at its rate (+0x24) and stops at 0 or 1.
// @gow1 00133a38
static void class3_eval_blend_step(u8* e) {
    const f32 rate = c3get(e, 0x24);
    if (rate == 0.0f) return;
    u8* anim = *reinterpret_cast<bep<u8>*>(*reinterpret_cast<bep<u8>*>(e + 0x50) + 0x14);
    const f32 w = std::fmaf(rate, c3get(anim, 0x3c) * f32(g_0052b750), c3get(e, 0x20));
    c3set(e, 0x20, w);
    if (w < 0.0f) {
        c3set(e, 0x24, 0.0f);
        c3set(e, 0x20, 0.0f);
    } else if (w > 1.0f) {
        c3set(e, 0x20, 1.0f);
        c3set(e, 0x24, 0.0f);
    }
}

// The evaluator's frame: a new clip is opened (slot 3); the time moves on by the step (clamped to one
// step past the clip), wrapping (loop), holding (2) or bouncing at either end, the listener told; the
// blend weight steps (unless `no_blend`) and a fade-out runs down. When a sample is needed (slot 6) the
// clip is played (slot 2) from the last sampled time to the new one in at most one sampling step at a
// time, and the following anims seek to the new time. Returns whether anything changed.
// @gow1 00134108
static u32 class3_eval_update(u8* e, u32 no_blend) {
    u8* data = *reinterpret_cast<bep<u8>*>(e + 0x3c);
    if (addr_of(data) != c3flags(e, 0x40)) {
        vcall<void>(e, 3);
        data = *reinterpret_cast<bep<u8>*>(e + 0x3c);
        c3setflags(e, 0x40, addr_of(data));
    }
    u8* ch = *reinterpret_cast<bep<u8>*>(e + 0x50);
    auto channel_live = [&] { return vcall<u32>(ch, 9) != 0; };
    auto tell = [&] {
        u8* l = *reinterpret_cast<bep<u8>*>(e + 0x44);
        if (l) {
            vcall<void>(l, 0, e);
            data = *reinterpret_cast<bep<u8>*>(e + 0x3c);
        }
    };
    {
        const f32 dt = class3_eval_dt(e);
        const f32 len = data ? c3get(data, 0x1c) : 0.0f;
        f32 t = dt + c3get(e, 0xc);
        const f32 lim = len + dt;
        if (!(t < lim)) t = lim;
        c3set(e, 0xc, t);
        if (t - c3get(data, 0x1c) > 0.0f) {   // past the end
            tell();
            const u32 flags = c3flags(e, 0x30);
            if (flags & 1) {
                const f32 l = c3get(data, 0x1c);
                f32 nt = c3get(e, 0xc) - l;
                const f32 lm = l + class3_eval_dt(e);
                if (!(nt < lm)) nt = lm;
                c3set(e, 0xc, nt);
                if (!channel_live() && (c3flags(e, 0x30) & 0x10000)) c3setflags(e, 0x30, c3flags(e, 0x30) | 0x10);
                c3set(e, 0x14, 0.0f);
            } else if (flags & 2) {
                const f32 l = c3get(data, 0x1c);
                const f32 lm = l + class3_eval_dt(e);
                c3set(e, 0xc, l < lm ? l : lm);
                if (!channel_live()) c3setflags(e, 0x30, c3flags(e, 0x30) | 0x10);
            } else {
                const f32 l = c3get(data, 0x1c);
                f32 nt = l - (c3get(e, 0xc) - l);
                const f32 lm = l + class3_eval_dt(e);
                if (!(nt < lm)) nt = lm;
                c3set(e, 0xc, nt);
                c3set(e, 0x10, -c3get(e, 0x10));
                c3set(e, 0x14, c3get(data, 0x1c) + class3_eval_dt(e));
            }
        } else if (t < 0.0f) {   // before the start
            tell();
            const u32 flags = c3flags(e, 0x30);
            if (flags & 1) {
                const f32 l = c3get(data, 0x1c);
                f32 nt = l + c3get(e, 0xc);
                const f32 lm = l + class3_eval_dt(e);
                if (!(nt < lm)) nt = lm;
                c3set(e, 0xc, nt);
            } else if (flags & 2) {
                const f32 l = data ? c3get(data, 0x1c) : 0.0f;
                f32 v = l + class3_eval_dt(e);
                if (v > 0.0f) v = 0.0f;
                c3set(e, 0xc, v);
            } else {
                const f32 l = data ? c3get(data, 0x1c) : 0.0f;
                f32 nt = -c3get(e, 0xc);
                const f32 lm = l + class3_eval_dt(e);
                if (!(nt < lm)) nt = lm;
                c3set(e, 0xc, nt);
                c3set(e, 0x10, -c3get(e, 0x10));
                c3set(e, 0x14, -class3_eval_dt(e));
            }
        }
    }
    if (!no_blend) class3_eval_blend_step(e);
    {
        const u32 flags = c3flags(e, 0x30);
        if (flags & 0x80) {
            u8* anim = *reinterpret_cast<bep<u8>*>(ch + 0x14);
            const f32 f = c3get(e, 0x38) - c3get(anim, 0x3c) * f32(g_0052b750);
            c3set(e, 0x38, f);
            if (f <= 0.0f) c3setflags(e, 0x30, (flags & ~0x80u) | 0x10);
        }
    }
    const f32 w = c3get(e, 0x1c) * c3get(e, 0x20) * c3get(e, 0x28);
    if (!vcall<u32>(e, 6, w)) return w != c3get(e, 0x2c) ? 1 : 0;

    f32 from = c3get(e, 0x14);
    const f32 cur = c3get(e, 0xc);
    const f32 step = c3get(*reinterpret_cast<bep<u8>*>(e + 0x3c), 0x70);
    const s32 k = s32((from + 1.0f / 4096.0f) / step);
    f32 dir;
    if (from < cur) {
        dir = step;
        const f32 edge = step * f32(k + 1);
        if (cur > edge) {
            vcall<void>(e, 2, from, edge);
            from = edge;
        }
    } else {
        dir = -step;
        const f32 edge = step * f32(k - 1);
        if (!(cur >= edge)) {
            vcall<void>(e, 2, from, edge);
            from = edge;
        }
    }
    while (step < std::fabs(cur - from)) {
        const f32 to = from + dir;
        vcall<void>(e, 2, from, to);
        from = to;
    }
    vcall<void>(e, 2, from, cur);
    c3set(e, 0xc, cur);
    c3set(e, 0x2c, w);
    c3setflags(e, 0x34, c3flags(e, 0x30));
    c3set(e, 0x14, cur);
    u8* head = e + 0x48;
    for (u8* n = ptr<u8>(c3flags(e, 0x48)); n != head; n = ptr<u8>(c3flags(n, 0))) {
        Obj* a = *reinterpret_cast<bep<Obj>*>(*reinterpret_cast<bep<u8>*>(n + 8) + 0x5c);
        anim_player_seek(a, c3get(e, 0xc));
        anim_player_update(a);
    }
    return 1;
}

// Track slot 3: a fading track runs its fade down (then is dead), each live evaluator updates and a dead
// one is removed. Returns whether anything changed.
// @gow1 00134f10
u32 class3_track_update(u8* t) {
    const u32 flags = c3flags(t, 0x14);
    if (flags & 0x80) {
        u8* anim = *reinterpret_cast<bep<u8>*>(*reinterpret_cast<bep<u8>*>(t + 0x24) + 0x14);
        const f32 f = c3get(t, 0x1c) - c3get(anim, 0x3c) * f32(g_0052b750);
        c3set(t, 0x1c, f);
        if (f <= 0.0f) c3setflags(t, 0x14, (flags & ~0x80u) | 0x10);
    }
    u32 changed = 0;
    u8* head = t + 0xc;
    u8* e = class3_first(head);
    while (class3_link_of(e) != addr_of(head)) {
        if (c3flags(e, 0x30) & 0x10) {
            u8* next = class3_next(e);
            class3_track_remove_eval(t, e);
            e = next;
        } else {
            changed |= class3_eval_update(e, 0);
            e = class3_next(e);
        }
    }
    return changed;
}

// The weights of a channel's plain (not additive) evaluators are normalised: each blend weight steps, and
// their +0x28 becomes 1 / the sum of +0x1c * +0x20 (0 when the sum is not positive).
// @gow1 00121544
static void class3_channel_normalize(u8* ch) {
    u8* head = ch + 0x18;
    f32 sum = 0.0f;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        u8* eh = t + 0xc;
        for (u8* e = class3_first(eh); class3_link_of(e) != addr_of(eh); e = class3_next(e)) {
            class3_eval_blend_step(e);
            if (!(c3flags(e, 0x30) & 0x108)) sum = std::fmaf(c3get(e, 0x1c), c3get(e, 0x20), sum);
        }
    }
    f32 inv = 0.0f;
    if (sum > 0.0f) inv = 1.0f / sum;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        u8* eh = t + 0xc;
        for (u8* e = class3_first(eh); class3_link_of(e) != addr_of(eh); e = class3_next(e))
            if (!(c3flags(e, 0x30) & 0x108)) c3set(e, 0x28, inv);
    }
}

// ---- the vertex morph channel (type 12, vtable 0x4d4438) ----
// A morph channel moves some of a model's little-endian 16-bit vertex values. It has +0x24 lists (one per
// vertex block); list i has +0x64[i] values, its rest values (+0x6c[i]), its output (+0x70[i], what the
// mesh draws), a copy source used while idle (+0x74[i]) and 0x3e mask halfwords in the +0x78 block (one bit
// per value; from group +0x12c[i] on the values are 4-halfword normals, below it scalars, all scalars
// when +0x12c[i] is negative). A function at +0x110 replaces the output pass; +0x124 counts idle frames.
// A track (0x44) keeps the channel's tables; its evaluators (vtable 0x4d4490) hold an 18.14 delta per value
// (+0x5c[i]) and the masks they wrote (+0x74), which the track ORs into its own (+0x40).
void morph_eval_advance(u8* e, f32 t0, f32 t1);   // 0x1379a0 anim_pose.cpp

static be<u32>* c3words(u8* o) { return reinterpret_cast<be<u32>*>(o); }
static u32 c3at(u32 table, u32 i) { return *ptr<be<u32>>(table + i * 4); }
static u32 morph_groups(u32 values) { return (values >> 4) + 1; }   // mask halfwords of a list

// Eval slot 0 / 1: the masks, the per-list deltas and their table back to the sized pools, then the base.
// @gow1 00380228 @gow2-open 00411870 @gow1 00380634 @gow2-open 00411c7c
void morph_eval_destruct(u8* e) {
    const auto* w = c3words(e);
    u32* info = class3_sized_info(*reinterpret_cast<bep<u8>*>(*reinterpret_cast<bep<u8>*>(e + 0x50) + 0x14));
    mem::pool_free(class3_sized_pool(info, (u32(w[0x1e]) & 0x7fffffff) * 2), ptr<u8>(u32(w[0x1d])));
    const u32 n = w[0x1a];
    for (u32 i = 0; i != n; ++i)
        mem::pool_free(class3_sized_pool(info, (c3at(w[0x18], i) & 0x3fffffff) * 4), ptr<u8>(c3at(w[0x17], i)));
    mem::pool_free(class3_sized_pool(info, (n & 0x3fffffff) * 4), ptr<u8>(u32(w[0x17])));
    class3_eval_destruct(e);
}

// Eval slot 3: opened like any evaluator, the masks and deltas cleared, then sampled from the last time
// to the current one.
// @gow1 00136464 @gow2-open 00228bd0
void morph_eval_open(u8* e) {
    class3_eval_open(e);
    const auto* w = c3words(e);
    be<u16>* masks = ptr<be<u16>>(u32(w[0x1d]));
    for (u32 i = 0; i < u32(w[0x1a]); ++i, masks += 0x3e) {
        const u32 values = c3at(w[0x18], i);
        for (u32 g = 0; g < morph_groups(values); ++g) masks[g] = 0;
        std::memset(ptr<u8>(c3at(w[0x17], i)), 0, (values & 0x3fffffff) * 4);
    }
    vcall<void>(e, 2, c3get(e, 0x14), c3get(e, 0xc));
}

// Eval slot 4: the number of lists (also the 0x4d3c78 evaluators')
// @gow1 00373ad4 @gow1 00373b5c
u32 class3_eval_lists(u8* e) { return c3flags(e, 0x68); }

// Eval slot 6: a live evaluator at a non-zero weight needs a sample when its flags or its time changed.
// @gow1 0037fdfc @gow2-twin 004113e4
u32 morph_eval_needs_sample(u8* e, f32 w) {
    if (s32(c3flags(e, 0x30)) < 0 || w == 0.0f) return 0;
    if (c3flags(e, 0x34) != c3flags(e, 0x30)) return 1;
    return c3get(e, 0xc) != c3get(e, 0x14) ? 1 : 0;
}

// Eval slot 7: the clip is now the opened one; the masks are cleared.
// @gow1 00136b50 @gow2-twin 002292dc
void morph_eval_mark_data(u8* e) {
    c3setflags(e, 0x40, c3flags(e, 0x3c));
    const auto* w = c3words(e);
    be<u16>* masks = ptr<be<u16>>(u32(w[0x1d]));
    for (u32 i = 0; i < u32(w[0x1a]); ++i, masks += 0x3e)
        for (u32 g = 0; g < morph_groups(c3at(w[0x18], i)); ++g) masks[g] = 0;
}

static const C3ChFn k_c3ev_4490[] = {C3K(morph_eval_destruct), C3K(morph_eval_destruct), C3K(morph_eval_advance),
                                     C3K(morph_eval_open), C3K(class3_eval_lists), C3K(c3ch_ret0),
                                     C3K(morph_eval_needs_sample), C3K(morph_eval_mark_data)};  // @gow1 004d4490 @gow2-twin 00515198

// Track slot 2: a morph evaluator for `data`: one delta buffer per list (+0x5c, sized by the track's value
// counts +0x60), the clip's first morph list (+0x64), the list count (+0x68), the first item (+0x6c, 1), the
// rest tables (+0x70) and a mask block (+0x74, +0x78 halfwords).
// @gow1 0037ffbc @gow2-open 004116a4
void* morph_track_make_eval(u8* track, u8* data, u32) {
    u8* e = class3_track_alloc_eval(track);
    u8* ch = *reinterpret_cast<bep<u8>*>(track + 0x24);
    const u32 lists = c3flags(track, 0x34);
    const u32 mask_halves = c3flags(track, 0x3c);
    const u32 header = c3flags(track, 0x30);
    class3_eval_init(e, data, ch);
    auto* w = c3words(e);
    class3_set_vt(e, k_c3ev_3c78);
    w[0x1b] = 0;
    w[0x17] = 0;
    w[0x18] = 0;
    w[0x19] = header;
    w[0x1a] = lists;
    class3_set_vt(e, k_c3ev_4490);
    w[0x1e] = mask_halves;
    u32* info = class3_sized_info(*reinterpret_cast<bep<u8>*>(ch + 0x14));
    w[0x1d] = addr_of(mem::pool_alloc(class3_sized_pool(info, (mask_halves & 0x7fffffff) * 2)));
    w[0x1b] = 1;
    const u32 sizes = c3flags(track, 0x2c);
    w[0x18] = sizes;
    info = class3_sized_info(*reinterpret_cast<bep<u8>*>(*reinterpret_cast<bep<u8>*>(e + 0x50) + 0x14));
    const u32 n = w[0x1a];
    w[0x17] = addr_of(mem::pool_alloc(class3_sized_pool(info, (n & 0x3fffffff) * 4)));
    for (u32 i = 0; i != n; ++i)
        *ptr<be<u32>>(u32(w[0x17]) + i * 4) =
            addr_of(mem::pool_alloc(class3_sized_pool(info, (c3at(sizes, i) & 0x3fffffff) * 4)));
    w[0x1c] = c3flags(track, 0x38);
    return e;
}

// Track slot 3: like class3_track_update (the evaluators update without blending), and the masks of every
// evaluator that changed are ORed into the track's.
// @gow1 00136954
u32 morph_track_update(u8* t) {
    const u32 flags = c3flags(t, 0x14);
    if (flags & 0x80) {
        u8* anim = *reinterpret_cast<bep<u8>*>(*reinterpret_cast<bep<u8>*>(t + 0x24) + 0x14);
        const f32 f = c3get(t, 0x1c) - c3get(anim, 0x3c) * f32(g_0052b750);
        c3set(t, 0x1c, f);
        if (f <= 0.0f) c3setflags(t, 0x14, (flags & ~0x80u) | 0x10);
    }
    u32 changed = 0;
    u8* head = t + 0xc;
    u8* e = class3_first(head);
    while (class3_link_of(e) != addr_of(head)) {
        u8* next = class3_next(e);
        if (c3flags(e, 0x30) & 0x10) {
            class3_track_remove_eval(t, e);
        } else {
            const u32 r = class3_eval_update(e, 1);
            if (r) {
                be<u16>* dst = ptr<be<u16>>(c3flags(t, 0x40));
                const be<u16>* src = ptr<be<u16>>(c3flags(e, 0x74));
                for (u32 i = 0; i < c3flags(t, 0x34); ++i, dst += 0x3e, src += 0x3e)
                    for (u32 g = 0; g < morph_groups(c3at(c3flags(t, 0x2c), i)); ++g)
                        dst[g] = u16(u16(dst[g]) | u16(src[g]));
            }
            changed |= r;
        }
        e = next;
    }
    return changed;
}

static const C3ChFn k_c3tr_4478[] = {C3K(class3_track_destruct), C3K(class3_track_destruct),
                                     C3K(morph_track_make_eval), C3K(morph_track_update)};  // @gow1 004d4478 @gow2-twin 00515180

// Channel slot 4: a new morph track (kind 12) with the channel's tables.
// @gow1 0037fd00
void* morph_track_make(void* chv, u32 flags) {
    auto* ch = static_cast<u8*>(chv);
    const u32 header = c3flags(ch, 0x20);
    u8* t = class3_alloc_kind(ch, 0xc);
    *reinterpret_cast<be<u32>*>(t + 8) = 0;
    *reinterpret_cast<be<u32>*>(t + 4) = 0;
    auto* ring = reinterpret_cast<be<u32>*>(t + 0xc);
    *reinterpret_cast<bep<void>*>(t + 0x10) = ring;
    *ring = addr_of(ring);
    *reinterpret_cast<be<u32>*>(t + 0x18) = 0;
    c3setflags(t, 0x14, flags);
    *reinterpret_cast<bep<u8>*>(t + 0x24) = ch;
    *reinterpret_cast<be<u32>*>(t + 0x1c) = 0;
    c3setflags(t, 0x28, c3flags(ch, 0x70));
    c3setflags(t, 0x2c, c3flags(ch, 0x64));
    c3setflags(t, 0x30, header);
    c3setflags(t, 0x34, c3flags(ch, 0x24));
    class3_set_vt(t, k_c3tr_4478);
    c3setflags(t, 0x40, c3flags(ch, 0x78));
    c3setflags(t, 0x38, c3flags(ch, 0x6c));
    c3setflags(t, 0x3c, c3flags(ch, 0x7c));
    return t;
}

// Channel slot 5: the weights normalised, the channel's masks cleared, every live track updated (a dead one
// removed); anything changed (or the anim's +0x2c bits) runs the output pass (slot 2). On the first two
// idle frames after that the outputs are refreshed from the idle copies (+0x74).
// @gow1 001365a0
void morph_channel_update(u8* ch) {
    class3_channel_normalize(ch);
    auto* w = c3words(ch);
    be<u16>* masks = ptr<be<u16>>(u32(w[0x1e]));
    for (u32 i = 0; i < u32(w[9]); ++i, masks += 0x3e)
        for (u32 g = 0; g < morph_groups(c3at(w[0x19], i)); ++g) masks[g] = 0;
    u32 changed = c3flags(ptr<u8>(u32(w[5])), 0x2c);
    w[0x17] = 0;
    u8* head = ch + 0x18;
    u8* t = class3_first(head);
    while (class3_link_of(t) != addr_of(head)) {
        if (!(c3flags(t, 0x14) & 0x10)) {
            changed |= vcall<u32>(t, 3);
            t = class3_next(t);
        } else {
            u8* next = class3_next(t);
            class3_channel_remove_track(ch, t);
            t = next;
        }
    }
    if (changed) {
        vcall<void>(ch, 2);
        w[0x49] = 0;
        return;
    }
    if (u32(w[0x49]) >= 2) return;
    w[0x49] = u32(w[0x49]) + 1;
    for (u32 i = 0; i < u32(w[9]); ++i)
        std::memcpy(ptr<u8>(c3at(w[0x1c], i)), ptr<u8>(c3at(w[0x1d], i)), (c3at(w[0x19], i) & 0x7fffffff) * 2);
}

// morph_channel_apply 0x136bcc (and its morph_bit / morph_step helpers) moved to src/engine/engine/class3_track.cpp
// (GOW2 0x229358 is the same code)

// Channel slot 3: nothing
// @gow1 001361f8 @gow2-twin 00228960 @gow2-twin 00228964
void morph_channel_changed(u8*) {}

// Every finished track (flag 0x20) of a channel is told (a, b).
// @gow1 00120a38 @gow2-open 00211b84
void class3_channel_tell_done(u8* ch, f32 a, f32 b) {
    u8* head = ch + 0x18;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t))
        if (c3flags(t, 0x14) & 0x20) class3_track_blend_at(t, a, b);
}

// Channel slot 13: class3_channel_tell_done unless held (+0x100).
// @gow1 0037fccc @gow2-open 004113b0
void morph_channel_tell_done(u8* ch, f32 a, f32 b) {
    if (c3flags(ch, 0x100) == 0) class3_channel_tell_done(ch, a, b);
}

// What a pose channel's frame learns from its tracks: a 16-bit hash (and byte sum) of the clip ids
// played, and the first 100 ids.
struct PoseClipSet {
    u16 hash;          // 0x00 starts 0xd971
    u16 mul;           // 0x02 0xce6d
    u16 add;           // 0x04 0x58bf
    u16 _06;
    u32 sum;           // 0x08 the hashed bytes added up
    u32 ids[100];      // 0x0c
    u32 count;         // 0x19c
};

static void pose_clip_hash_byte(PoseClipSet* s, u8 b) {
    const u32 x = ((u32(s->hash) >> 8) ^ b) & 0xff;
    s->sum += x;
    s->hash = u16((x + s->hash) * s->mul + s->add);
}

// Pose track slot 4: like slot 3 (0x134f10), but each live evaluator first adds its clip's id (+0x40) to
// the set, updates without stepping its blend (the channel did that), and when it changed ORs its three
// joint masks (+0x70 / +0xf0 / +0x170) into the channel's (+0x84 / +0x104 / +0x184, +0x28 halfwords).
// +0x2c becomes the number that changed.
// @gow1 00126964
u32 class3_pose_track_update(u8* t, PoseClipSet* set) {
    const u32 flags = c3flags(t, 0x14);
    if (flags & 0x80) {
        u8* anim = *reinterpret_cast<bep<u8>*>(*reinterpret_cast<bep<u8>*>(t + 0x24) + 0x14);
        const f32 f = c3get(t, 0x1c) - c3get(anim, 0x3c) * f32(g_0052b750);
        c3set(t, 0x1c, f);
        if (f <= 0.0f) c3setflags(t, 0x14, (c3flags(t, 0x14) & ~0x80u) | 0x10);
    }
    u32 changed = 0, n_changed = 0;
    u8* head = t + 0xc;
    u8* e = class3_first(head);
    while (class3_link_of(e) != addr_of(head)) {
        if (c3flags(e, 0x30) & 0x10) {
            u8* next = class3_next(e);
            class3_track_remove_eval(t, e);
            e = next;
            continue;
        }
        const u32 id = c3flags(*reinterpret_cast<bep<u8>*>(e + 0x3c), 0x40);
        pose_clip_hash_byte(set, u8(id >> 8));
        pose_clip_hash_byte(set, u8(id));
        if (set->count <= 99) set->ids[set->count++] = id & 0xffff;
        const u32 r = class3_eval_update(e, 1);
        if (r) {
            ++n_changed;
            u8* ch = *reinterpret_cast<bep<u8>*>(t + 0x24);
            const u32 n = c3flags(t, 0x28);
            for (u32 i = 0; i < n; ++i) {
                for (u32 m = 0; m < 3; ++m) {
                    auto* dst = reinterpret_cast<be<u16>*>(ch + 0x84 + m * 0x80 + i * 2);
                    *dst = u16(u16(*dst) | u16(*reinterpret_cast<be<u16>*>(e + 0x70 + m * 0x80 + i * 2)));
                }
            }
        }
        changed |= r;
        e = class3_next(e);
    }
    c3setflags(t, 0x2c, n_changed);
    return changed;
}

// Pose channel slot 5: the weights are normalised, the joint masks cleared (the root chain of the
// skeleton kept when the anim's +0x34 bit 0 is set), every track updates (slot 4) and a dead one goes;
// +0x7c is the only evaluator when exactly one plays. Anything changed: slot 2. When the clip set changed
// (its byte sum against +0x230), the model's bounding spheres flagged 0x20 (+0x224's +0xe4 / +0xe8,
// written to +0x228[i]) become the first clip's sphere merged with the others'.
// @gow1 00126e40
void class3_pose_channel_update(u8* ch) {
    class3_channel_normalize(ch);
    u32 changed = c3flags(ptr<u8>(c3flags(ch, 0x14)), 0x2c);
    c3setflags(ch, 0x5c, 0);
    const u32 nmask = c3flags(ch, 0x204);
    for (u32 i = 0; i < nmask; ++i)
        for (u32 m = 0; m < 3; ++m) *reinterpret_cast<be<u16>*>(ch + 0x84 + m * 0x80 + i * 2) = 0;
    if (c3flags(ptr<u8>(c3flags(ch, 0x14)), 0x34) & 1) {
        u8* joints = ptr<u8>(c3flags(ptr<u8>(c3flags(ch, 0x80)), 0x58));
        for (s32 j = s16(*reinterpret_cast<be<s16>*>(joints + 4)); j != -1;
             j = s16(*reinterpret_cast<be<s16>*>(joints + j * 16 + 6))) {
            const u16 bits = u16(0xf << ((j & 3) * 4));
            for (u32 m = 0; m < 2; ++m) {
                auto* dst = reinterpret_cast<be<u16>*>(ch + 0x84 + m * 0x80 + (j >> 2) * 2);
                *dst = u16(u16(*dst) | bits);
            }
        }
    }
    c3setflags(ch, 0x218, 0);
    PoseClipSet set{};
    set.hash = 0xd971;
    set.mul = 0xce6d;
    set.add = 0x58bf;
    u32 evals = 0;
    u8* only = nullptr;
    u8* head = ch + 0x18;
    u8* t = class3_first(head);
    while (class3_link_of(t) != addr_of(head)) {
        if (c3flags(t, 0x14) & 0x10) {
            u8* next = class3_next(t);
            class3_channel_remove_track(ch, t);
            t = next;
            continue;
        }
        const u32 r = vcall<u32>(t, 4, &set);
        if (r && c3flags(t, 0x18)) {
            if (evals == 0) only = class3_track_first_eval(t);
            evals += c3flags(t, 0x18);
        }
        changed |= r;
        t = class3_next(t);
    }
    c3setflags(ch, 0x7c, evals == 1 ? addr_of(only) : 0);
    if (changed && evals) vcall<void>(ch, 2);

    u8* model = ptr<u8>(c3flags(ch, 0x224));
    if (set.sum != c3flags(ch, 0x230) && model) {
        const u32 n = c3flags(model, 0xe4);
        for (u32 i = 0; i < n; ++i) {
            u8* o = ptr<u8>(c3flags(ptr<u8>(c3flags(model, 0xe8)), i * 4));
            if (!(c3flags(o, 0x20) & 0x20)) continue;
            u8* out = ptr<u8>(c3flags(ch, 0x228 + i * 4));
            const u32 frames = c3flags(o, 8);
            if (set.count == 0) {
                const u8* src = o + 0x3c + (frames + 5) * 4;
                for (u32 k = 4; k <= 0x10; k += 4) *reinterpret_cast<be<u32>*>(out + k) = *reinterpret_cast<const be<u32>*>(src + k);
                continue;
            }
            // a sphere: radius at +4, centre at +8 / +0xc / +0x10
            auto sphere = [&](u32 id) { return o + 0x50 + ((id + 1) * 5 + frames) * 4 - 0x14; };
            const u8* s0 = sphere(set.ids[0]);
            for (u32 k = 4; k <= 0x10; k += 4) *reinterpret_cast<be<u32>*>(out + k) = *reinterpret_cast<const be<u32>*>(s0 + k);
            for (u32 j = 1; j < set.count; ++j) {
                u8* s = sphere(set.ids[j]);
                const f32 r1 = c3get(out, 4), x1 = c3get(out, 8), y1 = c3get(out, 0xc), z1 = c3get(out, 0x10);
                const f32 r2 = c3get(s, 4), x2 = c3get(s, 8), y2 = c3get(s, 0xc), z2 = c3get(s, 0x10);
                const f32 dr = r2 - r1, dx = x2 - x1, dy = y2 - y1, dz = z2 - z1;
                const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
                if (dr * dr >= d2) {   // one holds the other
                    if (dr >= 0.0f) {
                        c3set(out, 4, r2);
                        c3set(out, 8, x2);
                        c3set(out, 0xc, y2);
                        c3set(out, 0x10, z2);
                    }
                    continue;
                }
                const f32 d = std::sqrt(d2);
                const f32 far = r1 + d;
                if (d > 1e-6f) {
                    const f32 k = (dr + d) * 0.5f / d;
                    c3set(out, 0x10, std::fmaf(dz, k, z1));
                    c3set(out, 8, std::fmaf(dx, k, x1));
                    c3set(out, 0xc, std::fmaf(dy, k, y1));
                }
                c3set(out, 4, (r2 + far) * 0.5f);
            }
        }
    }
    c3setflags(ch, 0x230, set.sum);
}

// class3_pose_fill_bind 0x125cec, the composer tables 0x52cf58.. and class3_pose_channel_changed 0x126764
// moved to src/engine/engine/anim_compose.cpp (GOW2 0x217820 / 0x56c8bc / 0x2182a0)

// Fading: an evaluator (+0x38 its fade-out time, flag 0x80 at +0x30) and a track (+0x1c, flag 0x80 at
// +0x14) start fading out over a time, or stop fading (flags 0x90 cleared).
// class3_eval_fade_out (0x133a98) moved to src/engine/engine/class3_track.cpp (shared with GOW2's channel play)
void class3_eval_fade_out(u8* e, f32 time);
// class3_eval_fade_stop (0x133af0) moved to src/engine/engine/class3_track.cpp (shared with GOW2's channel play)
void class3_eval_fade_stop(u8* e);
// class3_track_fade_out (0x1347d0) moved to src/engine/engine/class3_track.cpp (shared with GOW2's channel play)
void class3_track_fade_out(u8* t, f32 time);
// class3_track_fade_stop (0x1347e4) moved to src/engine/engine/class3_track.cpp (shared with GOW2's channel play)
void class3_track_fade_stop(u8* t);
// class3_track_set_rate (0x134914) moved to src/engine/engine/class3_track.cpp (shared with GOW2's channel play)
void class3_track_set_rate(u8* t, f32 rate);

// Cross-fade to clip `data` over its blend time (data+4): a live track already playing `set` is kept;
// otherwise every other evaluator / set track fades out (rate -1/time) while the one playing `data` (or
// `set`), unless `keep` (b), fades back in; nothing playing it: a new track (set 0) or the set's track
// starts at rate 1/time. Returns the evaluator playing it (or the new track's binding), or 0.
// @gow1 0011fb6c
static u8* class3_channel_crossfade(u8* ch, u8* data, u8* set, s32 keep, u32) {
    const f32 time = f32(*reinterpret_cast<be<f32>*>(data + 4));
    const f32 out = -1.0f / time;   // the fade-out rate (negative)
    u8* head = ch + 0x18;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        const u32 flags = *reinterpret_cast<be<u32>*>(t + 0x14);
        if ((flags & 0x20) && ptr<u8>(u32(*reinterpret_cast<be<u32>*>(t + 0x20))) == set && !(flags & 0x90))
            return class3_track_first_eval(t);
    }
    bool found = false;
    u8* result = nullptr;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        const u32 flags = *reinterpret_cast<be<u32>*>(t + 0x14);
        if (flags & 0x20) {   // a set's track
            if (ptr<u8>(u32(*reinterpret_cast<be<u32>*>(t + 0x20))) == set && !(found || keep)) {
                result = class3_track_first_eval(t);
                class3_track_fade_stop(t);
                found = true;
                class3_track_set_rate(t, -out);
            } else {
                u8* e0 = class3_track_first_eval(t);
                class3_track_fade_out(t, time * f32(*reinterpret_cast<be<f32>*>(e0 + 0x20)));
                class3_track_set_rate(t, out);
            }
            continue;
        }
        u8* eh = t + 0xc;
        for (u8* e = class3_first(eh); class3_link_of(e) != addr_of(eh); e = class3_next(e)) {
            if (u32(*reinterpret_cast<be<u32>*>(e + 0x30)) & 0x108) continue;
            if (ptr<u8>(u32(*reinterpret_cast<be<u32>*>(e + 0x3c))) == data && !(found || keep)) {
                result = e;
                class3_eval_fade_stop(e);
                found = true;
                *reinterpret_cast<be<f32>*>(e + 0x24) = -out;
            } else {
                class3_eval_fade_out(e, time * f32(*reinterpret_cast<be<f32>*>(e + 0x20)));
                *reinterpret_cast<be<f32>*>(e + 0x24) = out;
            }
        }
    }
    if (found) return result;
    if (!set) {
        u8* n = static_cast<u8*>(class3_channel_open_track(ch, data, 0));
        *reinterpret_cast<be<f32>*>(n + 0x10) = 1.0f;
        *reinterpret_cast<be<u32>*>(n + 0x20) = 0;
        *reinterpret_cast<be<f32>*>(n + 0x1c) = 1.0f;
        *reinterpret_cast<be<f32>*>(n + 0x24) = -out;
        return n;
    }
    u8* t = class3_channel_play_set(ch, set, out);
    u8* eh = t + 0xc;
    for (u8* e = class3_first(eh); class3_link_of(e) != addr_of(eh); e = class3_next(e)) {
        *reinterpret_cast<be<u32>*>(e + 0x20) = 0;
        *reinterpret_cast<be<f32>*>(e + 0x24) = -out;
    }
    return class3_track_first_eval(t);
}

// Channel slot 11: start clip `data` (of `set` when the set plays as a whole, else 0). Returns the
// evaluator that plays it, or 0. A clip without keys for this channel's slots (u16 counts at
// data+0x66, 0x14 apart, from the channel's first slot +0x20 for +0x24 slots) only resets the channel,
// unless the clip is additive (flags 0x108).
// @gow1 00120e88
u8* class3_channel_play(u8* ch, u8* set, u8* data, s32 a, s32 b, u32 c) {
    const u32 dflags = *reinterpret_cast<be<u32>*>(data);
    if (!set || !a) {
        const u32 first = *reinterpret_cast<be<u32>*>(ch + 0x20);
        const u32 n = *reinterpret_cast<be<u32>*>(ch + 0x24);
        bool keyed = false;
        for (u32 k = 0; k < n; ++k) {
            if (*reinterpret_cast<be<u16>*>(data + 0x66 + (first + k) * 0x14) != 0) {
                keyed = true;
                break;
            }
        }
        if (!keyed) {
            if (!(dflags & 0x108)) vcall<void>(ch, 10, 1u, 1u);
            return nullptr;
        }
    } else if (u32(*reinterpret_cast<be<u32>*>(set + 8)) & 0x108) {
        // an additive set: toggles - a second start of the same set removes its track
        if (!vcall<u32>(ch, 8)) return nullptr;
        u8* head = ch + 0x18;
        for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
            if (u32(*reinterpret_cast<be<u32>*>(t + 0x20)) == addr_of(set)) {
                class3_channel_remove_track(ch, t);
                return nullptr;
            }
        }
        return class3_track_first_eval(class3_channel_play_set(ch, set, 0.0f));
    }

    if ((dflags & 0x108) && class3_channel_eval_count(ch) && (!set || !a))
        return class3_channel_toggle_in(ch, data, b, c);
    if (a && f32(*reinterpret_cast<be<f32>*>(data + 4)) != 0.0f && vcall<u32>(ch, 9) &&
        class3_channel_eval_count(ch))
        return class3_channel_crossfade(ch, data, set, b, c);
    if (set && a) {
        vcall<void>(ch, 10, 1u, 1u);
        return class3_track_first_eval(class3_channel_play_set(ch, set, 0.0f));
    }

    // restart: the first free evaluator of a looping track (0x40) takes the clip, the others go
    class3_channel_drop_done(ch);
    u8* found = nullptr;
    u8* head = ch + 0x18;
    for (u8* t = class3_first(head); class3_link_of(t) != addr_of(head); t = class3_next(t)) {
        if (!(u32(*reinterpret_cast<be<u32>*>(t + 0x14)) & 0x40) || u32(*reinterpret_cast<be<u32>*>(t + 0x18)) == 0)
            continue;
        u8* eh = t + 0xc;
        u8* e = class3_first(eh);
        while (class3_link_of(e) != addr_of(eh)) {
            u8* next = class3_next(e);
            if (!(u32(*reinterpret_cast<be<u32>*>(e + 0x30)) & 0x108)) {
                if (!found) {
                    *reinterpret_cast<be<f32>*>(e + 0x10) = f32(*reinterpret_cast<be<f32>*>(data + 0xc));
                    *reinterpret_cast<be<u32>*>(e + 0xc) = 0;
                    *reinterpret_cast<be<u32>*>(e + 0x40) = 0xffff;
                    found = e;
                    *reinterpret_cast<be<f32>*>(e + 0x1c) = 1.0f;
                    *reinterpret_cast<be<u32>*>(e + 0x30) = dflags;
                    *reinterpret_cast<be<f32>*>(e + 0x20) = 1.0f;
                    *reinterpret_cast<be<f32>*>(e + 0x28) = 1.0f;
                    *reinterpret_cast<be<f32>*>(e + 0x2c) = 1.0f;
                    *reinterpret_cast<be<u32>*>(e + 0x24) = 0;
                    *reinterpret_cast<be<u32>*>(e + 0x38) = 0;
                    *reinterpret_cast<bep<u8>*>(e + 0x3c) = data;
                    class3_eval_after_init(e, data);
                    u8* d = *reinterpret_cast<bep<u8>*>(e + 0x3c);
                    *reinterpret_cast<be<f32>*>(e + 0x14) = -f32(*reinterpret_cast<be<f32>*>(d + 0x70));
                } else {
                    class3_track_remove_eval(t, e);
                }
            }
            e = next;
        }
    }
    if (found) return found;
    return static_cast<u8*>(class3_channel_open_track(ch, data, c));
}

// @gow1 00118cec @gow1 00118f0c
void class3_obj_init(u8* o, const ObjDef* def, u16 slot) {
    auto* d = const_cast<u8*>(reinterpret_cast<const u8*>(def));
    *reinterpret_cast<be<u32>*>(o) = (u32(*reinterpret_cast<const be<u32>*>(d)) & 0x0fffffff) | 0x40000000;
    *reinterpret_cast<be<u16>*>(o + 4) = 0x20;
    *reinterpret_cast<be<u16>*>(o + 6) = slot;
    *reinterpret_cast<be<u32>*>(o + 8) = 0;
    *reinterpret_cast<be<u32>*>(o + 0xc) = 0;
    *reinterpret_cast<be<u32>*>(o + 0x10) = 0xdeadbeef;
    *reinterpret_cast<be<u32>*>(o + 0x18) = 0;
    *reinterpret_cast<bep<const ObjDef>*>(o + 0x1c) = def;
    auto* head = reinterpret_cast<be<u32>*>(o + 0x20);
    *head = addr_of(head);
    *reinterpret_cast<bep<void>*>(o + 0x24) = head;
    class3_bind_channels(o);
    *reinterpret_cast<be<f32>*>(o + 0x3c) = 1.0f;
    *reinterpret_cast<be<u32>*>(o + 0x2c) = 1;
    *reinterpret_cast<be<u32>*>(o + 0x34) = 0;
    *reinterpret_cast<be<u32>*>(o + 0x28) = 1;
    *reinterpret_cast<be<u32>*>(o + 0x30) = 0;
    *reinterpret_cast<be<u32>*>(o + 0x38) = 0;
    u32 flags = u32(*reinterpret_cast<be<u32>*>(d + 8));
    if (flags & 0x200000) return;
    const u16 n = *reinterpret_cast<be<u16>*>(d + 0x12);
    if (n) {
        for (u32 i = 0; i < n; ++i) {
            auto* off = reinterpret_cast<be<s32>*>(d + 0x18 + i * 4);
            u8* g = d + s32(*off);
            const u32 gf = u32(*reinterpret_cast<be<u32>*>(g + 8));
            if ((gf & 0x20000) || (gf & 0x100000)) continue;
            *reinterpret_cast<be<u32>*>(g + 0x14) = name_hash(reinterpret_cast<char*>(g + 0x14), 0);
            const u32 m = u32(*reinterpret_cast<be<u32>*>(g + 0xc));
            if (!m) continue;
            for (u32 j = 0; j < m; ++j) {
                auto* ioff = reinterpret_cast<be<s32>*>(g + 0x30 + j * 4);
                u8* item = g + s32(*ioff);
                char* name = reinterpret_cast<char*>(item + 0x24);
                const u32 hc = name_hash_cased(name, 0);
                const u32 hu = name_hash(name, 0);
                *reinterpret_cast<be<u32>*>(item + 0x24) = hc;
                *reinterpret_cast<be<u32>*>(item + 0x28) = hu;
            }
        }
    }
    *reinterpret_cast<be<u32>*>(d + 8) = flags | 0x200000;
}

// @gow1 0037f868
ObjHdr* class3_obj_alloc(ObjClass* c, const ObjDef* def) {
    auto* l = static_cast<Class3Level*>(c);
    class3_ensure_pools(l);
    auto* o = static_cast<u8*>(mem::pool_alloc(l->objects.get()));
    class3_obj_init(o, def, u16(s32(c->_20)));
    return reinterpret_cast<ObjHdr*>(o);
}

// animation records whose file data has words to clear before use (0-ended offsets into the payload);
// the level name is not checked
struct AnimRecordPatch {
    const char* level;
    const char* anim;
    u32 offsets[5];
};
const AnimRecordPatch g_anim_record_patches[3] = {   // @gow1 004d0508 @gow2-twin 00510764 (GOW2's copy: src/gow2/engine/class3_level2.cpp)
    {"bog40", "ANM_brdoor01", {0xa10, 0xa50, 0xa90, 0xad0, 0}},
    {"bog40", "ANM_brdoor02", {0xf10, 0xf50, 0xf90, 0xfd0, 0}},
    {"R_Cerbus10", "ANM_cscerbusfailx2", {0x11c, 0, 0, 0, 0}},
};

// the payload's kind: the low 12 bits of its first u16 (0: a whole animation record in file byte order)
u32 anim_record_kind(const u8* data) { return (u32(*reinterpret_cast<const be<u32>*>(data)) >> 16) & 0xfff; }

// @gow1 00135da4  slot 0x28 (GOW2: class3_level_load2, src/gow2/engine/class3_level2.cpp): an animation record from a level file; the result is the animation data
ObjHdr* class3_level_load(ObjClass*, RecordHeader* rec, u8* data) {
    if (anim_record_kind(data) == 0) {
        for (const AnimRecordPatch& p : g_anim_record_patches) {
            if (sdk::stricmp(rec->name, p.anim) != 0) continue;
            for (const u32* off = p.offsets; *off; ++off) {
                reinterpret_cast<be<u16>*>(data + *off)[1] = 0xffff;
                reinterpret_cast<be<u16>*>(data + *off)[0] = 0xffff;
            }
        }
    }
    // read again: a patch may have cleared it
    if (anim_record_kind(data) == 0) anim_record_swap(data, 1);
    else anim_record_group_swap(data, 1);

    if (u16(rec->flags) & kRecordOwnBuffer) {
        rec->flags = u16(rec->flags) | 0x5000;   // kRecordKeep | kRecordHeld: the data stays where it is
        return reinterpret_cast<ObjHdr*>(data);
    }
    // otherwise a copy on the current heap: the whole payload, or a record's own size (+0x0c)
    const u32 size = anim_record_kind(data) != 0 ? u32(rec->size) : u32(*reinterpret_cast<be<u32>*>(data + 0xc));
    void* copy = mem::heap_alloc(mem::heap_current(), size, 0x40);
    std::memcpy(copy, data, size);
    return static_cast<ObjHdr*>(copy);
}

// an animation group record (kind != 0) joins the animation record it belongs to: the group (+8) goes on
// the front of that record's chain for its index (the chain's links are offsets from the record's start,
// the head at record+0x18+4*index, each group's next at its +0x2c)
struct AnimGroupRec {
    be<u32> kind;          // 0x00
    bep<bep<u8>> owner;    // 0x04 the owner, whose first word points at a table holding the record at +8
    be<u32> index;         // 0x08 the group: its index
    be<u32> _0c;
    be<u32> flags;         // 0x10 bit 20: linked
    be<u32> anim_count;    // 0x14
    u8 _18[4];
    be<u32> name;          // 0x1c the name, overwritten by its hash
    u8 _20[0x14];
    be<u32> next;          // 0x34 the chain's next (an offset from the record)
    be<u32> anims[1];      // 0x38 offsets from the group of its animations (name at +0x24)
};
GOWC_OFFSET(AnimGroupRec, next, 0x34);
GOWC_OFFSET(AnimGroupRec, anims, 0x38);

u8* anim_group_owner_record(AnimGroupRec* g) {
    u8* owner_table = g->owner.get()->get();
    return ptr<u8>(u32(*reinterpret_cast<be<u32>*>(owner_table + 8)));
}
be<u32>& anim_group_head(u8* record, u32 index) { return *reinterpret_cast<be<u32>*>(record + 0x18 + index * 4); }

// @gow1 0013531c  (a level cleanup) the group off its record's chain
void anim_group_unlink(AnimGroupRec* g) {
    u8* record = anim_group_owner_record(g);
    u8* node = reinterpret_cast<u8*>(g) + 8;
    be<u32>& head = anim_group_head(record, u32(g->index));
    const auto at_off = [record](u32 off) { return ptr<u8>(addr_of(record) + off); };   // 32-bit wrap
    if (at_off(u32(head)) == node) {
        if (u32(head) != u32(g->next)) head = u32(g->next);
        return;
    }
    auto next_of = [](u8* n) -> be<u32>& { return *reinterpret_cast<be<u32>*>(n + 0x2c); };
    u8* p = at_off(u32(head));
    while (at_off(u32(next_of(p))) != node) p = at_off(u32(next_of(p)));
    next_of(p) = u32(g->next);
}

struct AnimLevelCleanup {
    bfn<void(AnimGroupRec*)> fn;
    bep<AnimGroupRec> arg;
};
struct AnimCleanupNode {
    bep<SelfRing> next, prev;
    bep<AnimLevelCleanup> cleanup;
};


// @gow1-inline (0x135a8c, 0x35790)  a group record joins an animation record's chain for its index (once:
// not when it already heads it), its name and its animations' names hashed in place
void anim_group_link(u8* record, u8* group) {
    auto* g = reinterpret_cast<AnimGroupRec*>(group);
    u8* node = group + 8;
    be<u32>& head = anim_group_head(record, u32(g->index));
    const u32 off = addr_of(node) - addr_of(record);
    if (off != u32(head)) {
        g->next = u32(head);
        head = off;
        g->flags = u32(g->flags) | 0x100000;
        g->name = name_hash(reinterpret_cast<const char*>(&g->name), 0);
        for (u32 i = 0; i < u32(g->anim_count); ++i) {
            u8* a = node + u32(g->anims[i]);
            const char* name = reinterpret_cast<const char*>(a + 0x24);
            const u32 cased = name_hash_cased(name, 0);
            const u32 h = name_hash(name, 0);
            *reinterpret_cast<be<u32>*>(a + 0x24) = cased;
            *reinterpret_cast<be<u32>*>(a + 0x28) = h;
        }
    }
}

// @gow1 00135a8c  slot 0x2c (the level's end record, for what the level started): a group record is
// linked into its animation record (once: not when it already heads its chain), its name and its
// animations' names hashed in place; it comes off the chain with the level (a cleanup on the world's
// current level, ring +0x7c)
void class3_level_end(ObjClass*, void*, ObjHdr* top) {
    auto* g = reinterpret_cast<AnimGroupRec*>(top);
    if (((u32(g->kind) >> 16) & 0xfff) == 0 || !g->owner) return;
    anim_group_link(anim_group_owner_record(g), reinterpret_cast<u8*>(g));
    ObjClass* wc = world_class();
    auto* ring = reinterpret_cast<SelfRing*>(ptr<u8>(wc->vt->slot_48(wc)) + 0x7c);
    auto* cleanup = static_cast<AnimLevelCleanup*>(mem::alloc(sizeof(AnimLevelCleanup)));
    cleanup->arg = g;
    cleanup->fn = anim_group_unlink;
    auto* n = static_cast<AnimCleanupNode*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->cleanup = cleanup;
    n->prev = nullptr;
    SelfRing* tail = ring->prev;
    n->next = ring;
    ring->prev = reinterpret_cast<SelfRing*>(n);
    n->prev = tail;
    tail->next = reinterpret_cast<SelfRing*>(n);
}

// @gow1 0013524c  class 3's update_all: every active player not paused; one being killed is deactivated,
// one held (+0x34 bit 1) is skipped
void class3_level_update_all(ObjClass* c) {
    for (ObjLink* l = c->active.get(); l;) {
        ObjHdr* h = obj_from_active_link(l);
        l = l->next;
        const u16 st = h->state;
        if (st & kObjStatePaused) continue;
        if (st & (kObjStateKill | kObjStateDestroy)) {
            c->vt->deactivate(c, h);
            continue;
        }
        if (u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(h) + 0x34)) & 2) continue;
        anim_player_update(static_cast<Obj*>(h));
    }
}

// @gow1 00135fb4 @gow1 0013606c  the class 3 level's destructor: its block at +0x114 freed, then the pooled server's
void class3_obj_dtor(ObjClass* c) {
    auto& block = *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(c) + 0x114);
    if (block) mem::free_checked(block.get());
    pooled_server_release_nodes(static_cast<PooledServer*>(c));
}
// @gow1 00136124
void class3_obj_destroy_self(ObjClass* c) {
    class3_obj_dtor(c);
    mem::free_checked(c);
}

const ObjClassVt g_class3_obj_vt = {   // @gow1 004d4228
    class3_obj_dtor, class3_obj_destroy_self, pooled_register, class3_level_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(class3_level_load),
    reinterpret_cast<void (*)(ObjClass*)>(class3_level_end), obj_class_pause_all, obj_class_resume_all, obj_class_slot_38,
    obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, class3_obj_alloc, obj_class_slot_50,
    class3_obj_free, pooled_construct, obj_class_can_free, obj_class_can_deactivate, obj_class_can_activate,
    obj_class_find_existing,
};

// @gow1 0037f8d4  slot 0x4c: a class 3 level
ObjHdr* class3_level_alloc(ObjClass*, const ObjDef* def) {
    auto* l = static_cast<Class3Level*>(mem::alloc(sizeof(Class3Level)));
    pooled_server_init(l, def, &g_class3_obj_vt, 0);
    l->stride = 0x80;
    l->n_sized = 0x28;
    l->grow = 4;
    l->sized = nullptr;
    l->align = 0x10;
    l->_108 = 0x1400;
    return &l->hdr;
}

// the level base (0x4d1680) as class 3's default level uses it
// level_base_dtor, level_base_destroy_self: src/engine/engine/class_set.cpp
// @gow1 0035086c
void level_base_register(ObjClass*) {}
// moved to src/engine/engine/levels_update.cpp: level_base_update_all (0x351ef8)
// level_base_find_existing: src/engine/engine/class_set.cpp

const ObjClassVt g_class3_level_vt = {   // @gow1 004d4308 @gow2-twin 00515010
    level_base_dtor, level_base_destroy_self, level_base_register, level_base_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def),
    obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c,
    obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, class3_level_alloc, obj_class_slot_50, level_server_free,
    level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), level_base_can_deactivate, level_base_can_activate, level_base_find_existing,
};

// a level set's default level (0x3c bytes; the three makers differ only in id and table)
// @gow1 003503b4 @gow1 003927cc @gow1 00385ee8  a level's object definition: the record's class with flag 0x8000, the record's
// name (+0x18) and the level's name (+8)
// (identical copies: @gow1 003838a0  @gow1 0038a62c  @gow1 0039e4dc)
ObjHdr* level_base_make_def(ObjClass*, void* level, const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    auto* o = static_cast<be<u32>*>(mem::alloc(0x4c));
    const u32 id = d[0];
    o[2] = u32(d[2]);
    o[3] = u32(d[3]);
    o[4] = u32(d[4]);
    o[1] = 0u;
    o[0] = ((((id >> 16) & 0xfff) | 0x8000) << 16) | (id & 0xffff);
    o[5] = u32(d[5]);
    o[6] = 0u;
    std::strcpy(reinterpret_cast<char*>(o + 7), reinterpret_cast<const char*>(d + 6));
    std::strcpy(reinterpret_cast<char*>(o + 0xd), static_cast<const char*>(level) + 8);
    return reinterpret_cast<ObjHdr*>(o);
}

ObjClass* make_default_level(ObjClass* c, u32 id, const ObjClassVt* vt, u32 size) {
    LevelSet* w = lset(c);
    auto* l = static_cast<LevelClass*>(mem::alloc(size));
    l->hdr.state = kObjStateNew;
    l->hdr.id = id;
    l->hdr.prev = nullptr;
    l->hdr.next = nullptr;
    l->hdr.guard = 0xdeadbeef;
    l->max_active = u32(c->max_active);
    l->_1c = u32(c->_1c);
    l->_20 = -1;
    l->active_tail = nullptr;
    l->active = nullptr;
    l->active_count = 0;
    l->hdr.guard = 0;
    l->_34 = u32(w->_d0);
    l->_38 = u32(w->_cc);
    l->hdr.state = u16(l->hdr.state) & ~kObjStateNew;
    l->vt = vt;
    return l;
}
// @gow1 0037f620 @gow2-twin 00410fb8
ObjClass* class3_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_class3_level_vt);
}


const ObjClassVt g_class3_set_vt = {   // @gow1 004d42a0 @gow2-twin 00514fa8
    class3_set_dtor, class3_set_destroy_self, world_register, class3_update_all, set_shutdown, set_create,
    set_activate, set_update, set_deactivate, set_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(set_slot_28),
    reinterpret_cast<void (*)(ObjClass*)>(set_slot_2c), world_pause_all, world_resume_all,
    reinterpret_cast<u32 (*)(ObjClass*)>(world_slot_38), obj_class_slot_3c, levelset_push,
    reinterpret_cast<u32 (*)(ObjClass*)>(levelset_pop), world_current,
    reinterpret_cast<ObjHdr* (*)(ObjClass*, const ObjDef*)>(world_pick), set_slot_50, set_free,
    reinterpret_cast<bool (*)(ObjClass*, ObjHdr*, const ObjDef*)>(class3_make_default),
    nullptr, nullptr, nullptr, nullptr,
};

// ---- class 23, the HFSMs (0x4d4608 over 0x4d17c8)

// @gow1 00380f68 @gow2-twin 00412518  @gow1 00380df0 @gow2-twin 004125bc (with the free)
void hfsm_level_dtor(ObjClass* c) { level_base_dtor(c); }
void hfsm_level_destroy_self(ObjClass* c) { level_base_destroy_self(c); }

ObjHdr* hfsm_record_load(ObjClass*, void*, void*);   // 0x13be40 game/hfsm_record.cpp
// hfsm_class_dtor (0x380d50) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
void hfsm_class_dtor(ObjClass* c);
// hfsm_class_destroy_self (0x380e38) moved to src/engine/engine/level_slots.cpp (GOW2 shares it)
void hfsm_class_destroy_self(ObjClass* c);
const ObjClassVt g_hfsm_obj_vt = {   // @gow1 004d4590 @gow2-twin 00515298
    hfsm_class_dtor, hfsm_class_destroy_self, pooled_register, hfsm_class_update_all, obj_class_shutdown, obj_class_create, obj_class_activate,
    obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(hfsm_record_load), obj_class_slot_2c, obj_class_pause_all,
    obj_class_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48,
    hfsm_class_alloc, obj_class_slot_50, hfsm_class_free, pooled_construct,
    reinterpret_cast<bool (*)(ObjClass*)>(hfsm_class_can_free), hfsm_class_can_deactivate, obj_class_can_activate,
    obj_class_find_existing,
};

// @gow1 00380c6c @gow2-open 004122e8  slot 0x4c: an HFSM level, its 0x38-byte objects from the world's shared class 23 pool
// (@gow1 0013c710 @gow1 0013c110 the constructor, two identical C1/C2 copies)
ObjHdr* hfsm_level_alloc(ObjClass*, const ObjDef* def) {
    auto* l = static_cast<PooledServer*>(mem::alloc(sizeof(PooledServer)));
    pooled_server_init(l, def, &g_hfsm_obj_vt, 0);
    l->pool = world_shared_pool(23, 0x38, 0, 0x20, 4);
    return &l->hdr;
}

// hfsm_class_release_active (0x13bf98) and hfsm_level_can_deactivate (0x13cb78) moved to
// src/engine/engine/level_release.cpp
void hfsm_class_release_active(ObjClass* l);
bool hfsm_level_can_deactivate(ObjClass* c, ObjHdr* o);

// @gow1 0013cd50  the HFSM levels' update_all: each level's objects, writing their packets into the video's
// small arena (pushed around the walk, the cursor left on a 16-byte boundary)
void hfsm_levels_update_all(ObjClass* c) {
    render::vif::push_arena(render::g_video.small_arena.get());   // 0x6d0a08
    levels_update_all(c, 0x2c, 0x44);
    render::vif::align16();
    render::vif::pop_arena();
}

const ObjClassVt g_hfsm_level_vt = {   // @gow1 004d4518 @gow2-twin 00515220
    hfsm_level_dtor, hfsm_level_destroy_self, level_base_register, hfsm_levels_update_all, obj_class_shutdown,
    obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38,
    obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, hfsm_level_alloc,
    obj_class_slot_50, level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), hfsm_level_can_deactivate, level_base_can_activate,
    level_base_find_existing,
};

// @gow1 00380a94 @gow2-twin 0041215c
ObjClass* hfsm_make_default(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level(c, (type << 16) | type | 0x40000000, &g_hfsm_level_vt);
}
// @gow1 00380ef0 @gow2-twin 00412348
void hfsm_set_dtor(ObjClass* c) { set_dtor(c); }
// @gow1 00380ccc @gow2-twin 00412538
void hfsm_set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}

// the "DefaultHFSM" behaviour type
// @gow1 00380a64
void default_hfsm_dtor(behavior::BehaviorType* t) { behavior::destruct(t); }
// @gow1 00380bf0
void default_hfsm_destroy(behavior::BehaviorType* t) {
    behavior::destruct(t);
    mem::pool_free(behavior::g_registry.factory_pool.get(), t);
}
// @gow1 00380a04 @gow2-twin 004120ec
const char* default_hfsm_name(behavior::BehaviorType*) { return "DefaultHFSM"; }
// @gow1 00380a0c @gow2-twin 004120f4 @gow2-twin 004120fc @gow2-twin 00412104
u32 default_hfsm_data_size(behavior::BehaviorType*) { return 0; }
const behavior::BehaviorTypeVt k_default_hfsm_vt = {default_hfsm_dtor, default_hfsm_destroy, engine::default_hfsm_create,
                                                    default_hfsm_name, default_hfsm_data_size};   // @gow1 004d4670


const ObjClassVt g_hfsm_set_vt = {   // @gow1 004d4608 @gow2-twin 00515348
    hfsm_set_dtor, hfsm_set_destroy_self, world_register, world_update_all, set_shutdown, set_create,
    set_activate, set_update, set_deactivate, set_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(set_slot_28),
    reinterpret_cast<void (*)(ObjClass*)>(set_slot_2c), world_pause_all, world_resume_all,
    reinterpret_cast<u32 (*)(ObjClass*)>(world_slot_38), obj_class_slot_3c, levelset_push,
    reinterpret_cast<u32 (*)(ObjClass*)>(levelset_pop), world_current,
    reinterpret_cast<ObjHdr* (*)(ObjClass*, const ObjDef*)>(world_pick), set_slot_50, set_free,
    reinterpret_cast<bool (*)(ObjClass*, ObjHdr*, const ObjDef*)>(hfsm_make_default),
    nullptr, nullptr, nullptr, nullptr,
};


const ObjClassVt g_instance_set_vt = {   // @gow1 004d4d10 @gow2-twin 00515aa8
    instance_set_dtor, instance_set_destroy_self, world_register, world_update_all, set_shutdown, set_create,
    set_activate, set_update, set_deactivate, set_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(set_slot_28),
    reinterpret_cast<void (*)(ObjClass*)>(set_slot_2c), world_pause_all, world_resume_all,
    reinterpret_cast<u32 (*)(ObjClass*)>(world_slot_38), obj_class_slot_3c, instance_set_push,
    reinterpret_cast<u32 (*)(ObjClass*)>(instance_set_pop), world_current,
    reinterpret_cast<ObjHdr* (*)(ObjClass*, const ObjDef*)>(world_pick), set_slot_50, set_free,
    reinterpret_cast<bool (*)(ObjClass*, ObjHdr*, const ObjDef*)>(instance_set_make_default),
    nullptr, nullptr, nullptr, nullptr,
};

// @gow1 0015d558 @gow2-twin 00252170  gives a class the next child-list slot of Instance
void child_slot_assign(u32 cls) {
    g_00698648[cls] = u32(g_00698644);
    g_00698644 = u32(g_00698644) + 1;
}


const ObjClassVt g_world_vt = {   // @gow1 004d65f0 @gow2-twin 005170c0
    world_dtor, world_destroy_self, world_register, world_update_all, set_shutdown, set_create,
    set_activate, set_update, set_deactivate, set_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(set_slot_28),
    reinterpret_cast<void (*)(ObjClass*)>(set_slot_2c), world_pause_all, world_resume_all,
    reinterpret_cast<u32 (*)(ObjClass*)>(world_slot_38), obj_class_slot_3c, world_push,
    reinterpret_cast<u32 (*)(ObjClass*)>(world_pop), world_current,
    reinterpret_cast<ObjHdr* (*)(ObjClass*, const ObjDef*)>(world_pick), set_slot_50, set_free,
    reinterpret_cast<bool (*)(ObjClass*, ObjHdr*, const ObjDef*)>(world_make_default),
    nullptr, nullptr, nullptr, nullptr,
};

// class_set_construct (the class-set part of a constructor): src/engine/engine/class_set.cpp

// @gow1 001bd04c  (class 27 in 0x1bbf84) the world
ObjHdr* world_alloc(const ObjDef* def) {
    auto* w = static_cast<World*>(mem::alloc(sizeof(World)));
    class_set_construct(w, def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    w->vt = &g_world_vt;   // (0x4d66d0, then 0x4d65f0)
    w->top = -1;
    w->_d0 = u32(d[6]);
    w->base_slot = 0;
    w->_cc = u32(d[5]);
    w->hdr.guard = u32(d[4]);
    w->pool = mem::pool_create(mem::heap_current(), 0x10, 4, 0, 8);
    w->_dc = 0;
    return &w->hdr;
}

// @gow1 0015e034 @gow1 0015d804  (class 1 in 0x1bbf84) the instances' manager; the child-list slots start over
void instance_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<InstanceSet*>(obj);
    class_set_construct(w, def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    w->top = -1;
    w->_d0 = u32(d[6]);
    w->_cc = u32(d[5]);
    w->base_slot = 0;
    w->hdr.guard = u32(d[4]);
    w->vt = &g_instance_set_vt;   // (0x4d5048, then 0x4d4d10)
    for (int i = 0; i < 0x40; ++i) g_00698648[i] = 0xffffffffu;
    child_slot_assign(1);
    w->_d8 = 0;
}

// a level set's part of its constructor (inlined)
void level_set_construct(LevelSet* w, const ObjDef* def, const ObjClassVt* vt) {
    class_set_construct(w, def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    w->vt = vt;
    w->top = -1;
    w->_d0 = u32(d[6]);
    w->base_slot = 0;
    w->_cc = u32(d[5]);
    w->hdr.guard = u32(d[4]);
}

// @gow1 001bc150  (class 3 in 0x1bbf84)
ObjHdr* class3_set_alloc(const ObjDef* def) {
    auto* w = static_cast<Class3Set*>(mem::alloc(sizeof(Class3Set)));
    level_set_construct(w, def, &g_class3_set_vt);   // (0x4d17c8, then 0x4d42a0)
    child_slot_assign(3);
    return &w->hdr;
}

// @gow1 0013c8c4 @gow1 0013c45c  (class 23 in 0x1bbf84; two identical C1/C2 copies) the HFSMs' manager, and the default HFSM behaviour type
void hfsm_set_construct(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    level_set_construct(w, def, &g_hfsm_set_vt);   // (0x4d17c8, then 0x4d4608)
    child_slot_assign(0x17);
    if (!behavior::g_registry.factory_pool) behavior::create_factory_pool();
    auto* t = static_cast<behavior::BehaviorType*>(mem::pool_alloc(behavior::g_registry.factory_pool.get()));
    behavior::construct(t);
    t->vt = &k_default_hfsm_vt;
    g_0056397c = t;
}

}  // namespace gowc::engine#include "gow1/render/vif_packet.h"

