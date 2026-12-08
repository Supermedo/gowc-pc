// SuperMedo God of War Collection PC - decompiled GOW2: the world's levels (GOW1: src/gow1/engine/world_class.cpp,
// world_level.h). A GOW2 level definition is 0x68 bytes (a word more before the level heap), and a level is 0x1ec
// bytes: sixteen "current level" words, two 34-entry pool tables, and a list of its sound banks at +0x1e4.
#include <cstring>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/system_class.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/dyna_desc.h"
#include "gow2/engine/level_file.h"

extern "C" {
extern gowc::u8 g_007eec70[0x94];    // +0x8c a list of {next, prev, level} records (instance_level2.cpp g_child_slot)
extern gowc::be<gowc::u32> g_007eed04;   // ... their pool
extern gowc::be<gowc::u32> g_007f43b0;   // the Fog effect (draw_system.cpp)
extern gowc::be<gowc::u32> g_007eed00;   // the records' list tail (0x7eec70 + 0x90)
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
}

namespace gowc::engine {
void light_bind_target2(void* light);   // 0x27d098 (lights_server.cpp)

// a GOW2 world level (0x1ec)
struct WorldLevel2 : System {
    be<u32> _2c;                 // 0x2c 1
    be<u32> _30;                 // 0x30
    bep<u8> def;                 // 0x34
    SelfRing ring;               // 0x38
    bep<ObjClass> parent;        // 0x40
    be<u32> _44;                 // 0x44
    bep<u8> registry;            // 0x48 GOW2: the module set (module_records2.cpp), not a registry frame
    bep<u8> sounds;              // 0x4c
    be<u32> current[16];         // 0x50 levels current when it was made (level_note_current2)
    be<u32> _90, _94;            // 0x90 the definition's +0x50 / +0x54
    bep<u8> memory;              // 0x98
    bep<mem::Heap> heap;         // 0x9c
    be<u32> nodes;               // 0xa0 node pool: the world's new one, else the current level's
    SelfRing ring2;              // 0xa4
    be<u32> pools[34];           // 0xac
    be<u32> pools2[34];          // 0x134
    be<u32> _1bc;                // 0x1bc a ring of the class-3 sub-type-1 objects loaded (head made on the first)
    be<u32> outer;               // 0x1c0 the level stack's +0x44 word
    SkipMap instances;           // 0x1c4
    be<u32> _1d8, _1dc, _1e0;    // 0x1d8
    SelfRing banks;              // 0x1e4 its sound banks (sound_banks.cpp)
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(WorldLevel2, current, 0x50);
GOWC_OFFSET(WorldLevel2, nodes, 0xa0);
GOWC_OFFSET(WorldLevel2, outer, 0x1c0);
GOWC_OFFSET(WorldLevel2, instances, 0x1c4);
GOWC_OFFSET(WorldLevel2, banks, 0x1e4);
#pragma clang diagnostic pop
GOWC_SIZE(WorldLevel2, 0x1ec);

void module_set_free2(bep<DList>* set);   // 0x23322c (module_records2.cpp)
}  // namespace gowc::engine
namespace gowc::render {
void material_bind_linked2(u8* m);   // 0x2dc930 (render/material.cpp)
}  // namespace gowc::render
namespace gowc::engine {

namespace {

// a ring of 12-byte pool_12 nodes emptied (the nodes back to the pool, the head self-linked)
void self_ring_release2(SelfRing* head) {
    for (SelfRing* n = head->next.get(); n != head;) {
        SelfRing* next = n->next.get();
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        n = next;
    }
    head->next = head;
    head->prev = head;
}

// a pool ring's nodes back to pool_12 and its head freed
void pool_ring_free2(u32 at) {
    auto* head = ptr<SelfRing>(at);
    if (!head) return;
    self_ring_release2(head);
    mem::free_checked(head);
}

}  // namespace

// @gow2 00252c38  the level's record (if it has one: key) taken out of the list at 0x7eec70 + 0x8c (new in GOW2)
void level_record_forget2(ObjClass* l, u32 key) {
    if (!key) return;
    auto* head = reinterpret_cast<SelfRing*>(g_007eec70 + 0x8c);
    for (SelfRing* n = head->next.get(); n != head; n = n->next.get()) {
        if (u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(n) + 8)) != addr_of(l)) continue;
        n->prev->next = n->next;
        n->next->prev = n->prev;
        n->next = nullptr;
        n->prev = nullptr;
        mem::pool_free(ptr<mem::Pool>(u32(g_007eed04)), n);
        return;
    }
}

// @gow2 002c29fc  the fog's per-level state cleared
void fog_level_reset2(u8* fog) {
    fog[0x13c] = 0;
    *reinterpret_cast<be<u32>*>(fog + 0x158) = 0u;
    *reinterpret_cast<be<u32>*>(fog + 0x154) = 0u;
}

// @gow2 002bd064 @gow2 002bc7a8  GOW1 world_level_dtor 0x1d0508: as GOW1's, plus its record (_1dc) forgotten, the
// module set (+0x48) in place of the registry frame, its sound banks (+0x1e4) destroyed, one more pool ring (+0x1bc)
// and the fog reset; no +0x44 block. Then the base's destructor (inlined: ring, table 0x511630)
void world_level_dtor2(ObjClass* c) {
    auto* l = reinterpret_cast<WorldLevel2*>(c);
    u8* self = reinterpret_cast<u8*>(l);
    level_record_forget2(c, l->_1dc);
    level_forget(self, reinterpret_cast<const char*>(l->def.get()) + 0x34);
    level_forget(self, reinterpret_cast<const char*>(l->def.get()) + 0x34);
    self_ring_release2(&l->ring);
    ObjClass* mgr = class_by_type(obj_class(u32(l->hdr.id)));
    mgr->vt->slot_40(mgr, &l->hdr);
    SelfRing* r2 = &l->ring2;
    for (SelfRing* n = r2->next.get(); n != r2; n = n->next.get()) {
        const u32 rec = *reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(n) + 8);
        const u32 fn = *ptr<be<u32>>(rec);       // (a PS3 function descriptor: here the function)
        const u32 arg = *ptr<be<u32>>(rec + 4);
        reinterpret_cast<void (*)(u32)>(uintptr_t(fn))(arg);
    }
    self_ring_release2(r2);
    if (u8* set = l->registry.get()) {
        module_set_free2(reinterpret_cast<bep<DList>*>(set));
        mem::free_checked(set);
    }
    ObjClass* w = world_class();
    w->vt->slot_44(w);
    if (u8* snd = l->sounds.get()) {
        auto* root = reinterpret_cast<bep<RbNode>*>(snd + 4);
        if (RbNode* n = root->get()) rb_free_subtree(root, n);
        mem::free_checked(snd);
    }
    // its sound banks: each destroys itself (linked through their +8)
    SelfRing* banks = &l->banks;
    for (SelfRing* n = banks->next.get(); n != banks;) {
        SelfRing* next = n->next.get();
        auto* b = reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(n) - 8);
        b->vt->destroy_self(b);
        n = next;
    }
    banks->next = banks;
    banks->prev = banks;
    for (auto& pr : l->pools) pool_ring_free2(pr);
    pool_ring_free2(l->_1bc);
    if (const u32 fog = g_007f43b0) fog_level_reset2(ptr<u8>(fog));
    instance_cache_destroy(&l->instances);
    if (l->instances.head) skipmap_free(&l->instances);
    self_ring_release2(r2);
    self_ring_release2(&l->ring);   // (the base's destructor, table 0x5175b0)
    c->vt = &g_obj_class_root_vt;   // GOW2 0x511630
}

// @gow2 002bcc00  (the destructor inlined, then the level freed)
void world_level_destroy_self2(ObjClass* c) {
    world_level_dtor2(c);
    mem::free_checked(c);
}

namespace {

// @gow2 0042bb44
void world_level_register2(ObjClass*) {}
// @gow2 0042bb34
bool world_level_construct_slot2(ObjClass* c, ObjHdr* o, const ObjDef*) {
    o->slot = u16(u32(s32(static_cast<System*>(static_cast<void*>(c))->_20)));
    return true;
}

}  // namespace

// GOW2 0x517538 (GOW1 g_world_level_vt 0x4d6f30)
const ObjClassVt g_world_level_vt2 = {
    world_level_dtor2, world_level_destroy_self2, world_level_register2, system_update_all, system_shutdown, system_create,
    system_activate, obj_class_update, system_deactivate, system_destroy, system_slot_28, system_slot_2c,
    system_pause_all, system_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, system_alloc, system_slot_50, system_free, world_level_construct_slot2, system_can_free,
    system_can_deactivate, system_can_activate, system_find_existing};

// @gow2 002bba94 @gow2 002bb72c  GOW1 world_level_construct 0x1cf8bc over a 0x68-byte definition (world_level_make_def2)
void world_level_construct2(WorldLevel2* l, const be<u32>* d) {
    l->hdr.id = (u32(d[0]) & 0x0fffffff) | 0x40000000;
    l->hdr.state = kObjStateNew;
    l->hdr.next = nullptr;
    l->hdr.prev = nullptr;
    l->hdr.guard = 0xdeadbeef;
    l->max_active = u32(d[3]);
    l->_1c = u32(d[2]);
    l->_20 = -1;
    l->active_count = 0;
    l->hdr.guard = u32(d[4]);
    l->ring.next = &l->ring;
    l->ring.prev = &l->ring;
    const u32 h = u32(l->hdr.id) | 0x80000000u;
    l->hdr.id = (h & 0xf000ffff) | (u32(*reinterpret_cast<const be<u16>*>(reinterpret_cast<const u8*>(d) + 2)) << 16);
    l->hdr.slot = 0xffff;
    l->_2c = 1;
    l->vt = &g_world_level_vt2;
    l->_30 = 0;
    l->ring2.next = &l->ring2;
    l->ring2.prev = &l->ring2;
    l->instances.update = nullptr;
    l->instances.head = nullptr;
    instance_cache_init(&l->instances);
    l->banks.next = &l->banks;
    l->banks.prev = &l->banks;
    for (auto& w : l->current) w = 0;
    l->_90 = u32(d[0x14]);
    l->_94 = u32(d[0x15]);
    l->heap = ptr<mem::Heap>(d[0x19]);
    l->memory = ptr<u8>(d[0x18]);
    l->sounds = ptr<u8>(d[0x17]);
    l->registry = ptr<u8>(d[0x16]);
    World* w = reinterpret_cast<World*>(world_class());
    u32 nodes = w->_dc;
    if (!nodes) {
        ObjClass* wc = world_class();
        if (u32 cur = wc->vt->slot_48(wc)) nodes = *ptr<be<u32>>(cur + 0xa0);
    }
    l->nodes = nodes;
    reinterpret_cast<World*>(world_class())->_dc = 0;
    for (s32 i = 0; i < 34; ++i) {
        l->pools2[i] = 0;
        l->pools[i] = 0;
    }
    l->_1e0 = 0;
    l->_1bc = 0;
    l->_44 = 0;
    l->_1d8 = 0;
    l->_1dc = 0;
    l->outer = u32(level_stack2().outer);
    // (0x253394 with a null second argument returns at once)
}

// @gow2 002bbcf4  slot 0x4c: made on the level's own heap (the definition's +0x64)
ObjHdr* world_level_alloc2(ObjClass*, const ObjDef* def) {
    mem::heap_push(ptr<mem::Heap>(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(def) + 0x64)));
    auto* l = static_cast<WorldLevel2*>(mem::alloc(sizeof(WorldLevel2)));
    world_level_construct2(l, reinterpret_cast<const be<u32>*>(def));
    mem::heap_pop();
    return l ? &l->hdr : nullptr;
}

// @gow2 0042bb48  slot 0x28: a level's definition (0x68 bytes): the level-base definition, a cleared word, two more
// words and the level heap being loaded; named after the record in the current level's frame (or the top frame)
ObjHdr* world_level_make_def2(ObjClass*, void* rec, const ObjDef* def) {
    const char* name = static_cast<const char*>(rec) + 8;
    LevelStack2& st = level_stack2();
    LevelHeap* lh = st.heaps[st.top];
    auto* d = reinterpret_cast<const be<u32>*>(def);
    auto* o = static_cast<be<u32>*>(mem::alloc(0x68));
    const u32 id = d[0];
    o[2] = u32(d[2]);
    o[3] = u32(d[3]);
    o[4] = u32(d[4]);
    o[0] = ((((id >> 16) & 0xfff) | 0x8000) << 16) | (id & 0xffff);
    o[1] = 0u;
    o[6] = 0u;
    o[5] = u32(d[5]);
    std::strcpy(reinterpret_cast<char*>(o + 7), reinterpret_cast<const char*>(d + 6));
    std::strcpy(reinterpret_cast<char*>(o + 0xd), name);
    o[0x13] = 0u;
    o[0x14] = u32(d[0xc]);
    o[0x15] = u32(d[0xd]);
    std::memcpy(o + 0x16, lh, sizeof(LevelHeap));   // +0x58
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


namespace {
// a new node at the front of a level's ring (GOW1 world_class.cpp level_ring_add); head: the level + ring_off
void ring_add2(u8* l, u32 ring_off, ObjClass* object) {
    auto* head = reinterpret_cast<LevelLinkRing*>(l + ring_off);
    auto* n = static_cast<LevelLinkRing*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->object = object;
    n->next = nullptr;
    LevelLinkRing* first = head->next;
    n->prev = head;
    head->next = n;
    n->next = first;
    first->prev = n;
}
}  // namespace

void level_note_current2(u8* level, u32 cur);   // 0x2ba9f8 (level_file.cpp)

// GOW1 world_class.cpp level_construct_obj (inlined in each GOW2 slot 0x58) over a level whose ring, definition and
// parent words are at ring_off / def_off / parent_off: a slot in the level set's bank, hung under its parent
// level, the objects its definition lists made inside it
void level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def, u32 ring_off, u32 def_off, u32 parent_off) {
    auto* d = reinterpret_cast<LevelObjDef*>(const_cast<ObjDef*>(def));
    ObjClass* lo = sub_of_hdr(o);   // (the PS3 calls through a null level)
    auto* l = reinterpret_cast<u8*>(lo);
    lo->vt->register_class(lo);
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
    reinterpret_cast<System*>(lo)->_20 = s32(slot);
    ObjClass* wc = world_class();
    *reinterpret_cast<be<u32>*>(l + parent_off) = wc->vt->slot_48(wc);
    o->slot = u16(c->hdr.slot);
    if (u32(d->unshared) == 0) d->level = o;
    *reinterpret_cast<be<u32>*>(l + def_off) = addr_of(d);
    if (d->parent[0] != 0 && ws->vt->slot_48(ws)) {
        u8* parent;
        if (d->parent[0] == '*') {
            LevelSet* ls = reinterpret_cast<LevelSet*>(w);
            parent = reinterpret_cast<u8*>(ls->levels[s32(ls->top)].get());
        } else {
            auto* pd = static_cast<LevelObjDef*>(find_named(d->parent));
            parent = pd && pd->level ? reinterpret_cast<u8*>(sub_of_hdr(pd->level.get())) : nullptr;
        }
        // (an unknown name: the PS3 links into the ring offset of address 0)
        if (parent) ring_add2(parent, ring_off, lo);
    }
    auto* deps = static_cast<LevelLinkRing*>(d->deps.get());
    if (deps) {
        ws->vt->slot_40(ws, o);
        for (LevelLinkRing* n = deps->next; n != deps; n = n->next) {
            auto* od = reinterpret_cast<const ObjDef*>(n->object.get());   // a {next, prev, ObjDef*} ring
            ObjClass* m = class_by_type(obj_class(od->id));
            ObjHdr* h = m->vt->create(m, od);
            if (s32(u32(od->id)) >= 0) {
                ObjClass* hm = obj_class_of(h);
                hm->vt->activate(hm, h);
            } else {
                // a level of another class: one of this level's, entered now
                ring_add2(l, ring_off, h ? sub_of_hdr(h) : nullptr);
                if (obj_class(h->id) != obj_type(c->hdr.id)) {
                    ObjClass* hm = obj_class_of(h);
                    hm->vt->slot_40(hm, h);
                }
            }
        }
        ws->vt->slot_44(ws);
    }
}

// @gow2 00429b50  slot 0x58 (GOW1 world_level_base_construct_obj 0x3922fc): level_construct_obj2 over a world level
// (ring +0x38, definition +0x34, parent +0x40) without noting the world's current level (checked against the asm)
bool world_level_base_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    level_construct_obj2(c, o, def, 0x38, 0x34, 0x40);
    return true;
}

// @gow2 0042c1d8  slot 0x58 (GOW1 world_level_construct_obj 0x397858): level_construct_obj2, then the world's
// current level noted in its sixteen words
bool world_level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def) {
    level_construct_obj2(c, o, def, 0x38, 0x34, 0x40);
    ObjClass* ws = ptr<ObjClass>(static_cast<LevelClass*>(c)->world);
    if (u32 cur = ws->vt->slot_48(ws)) level_note_current2(reinterpret_cast<u8*>(sub_of_hdr(o)), cur);
    return true;
}

// @gow2 0042a408  world slot 0x40 (GOW1 world_push 0x391e68): a level is entered: its heap and sound context, the
// world's level stack (a byte index in GOW2), its objects' other classes told (slot 0x40); no registry frame
void world_push2(ObjClass* c, ObjHdr* level) {
    auto* w = reinterpret_cast<World*>(c);
    ObjClass* lc = level ? sub_of_hdr(level) : nullptr;   // (null: the PS3 reads the words at 0x9c / 0x4c)
    auto* l = reinterpret_cast<WorldLevel2*>(lc);
    mem::heap_push(l->heap);
    sound_context_push(addr_of(l->sounds.get()));
    w->top = s8(w->top + 1);
    w->levels[s32(w->top)] = lc;
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring);
    const u32 type = obj_type(lc->hdr.id);
    for (LevelLinkRing* r = head->next; r != head; r = r->next) {
        ObjClass* o = r->object;
        const u32 id = o->hdr.id;
        if (obj_type(id) != type) {
            ObjClass* m = class_by_type(obj_class(id));
            m->vt->slot_40(m, &o->hdr);
        }
    }
}

// @gow2 004295b8  world slot 0x44 (GOW1 world_pop 0x391594): the level on top left: its objects' other classes
// told (slot 0x44), its sound context and heap left; the level's header
ObjHdr* world_pop2(ObjClass* c) {
    auto* w = reinterpret_cast<World*>(c);
    const s32 t = w->top;
    w->top = s8(t - 1);
    ObjClass* lc = t < 0 ? nullptr : w->levels[t].get();   // (the PS3 reads through null when empty)
    auto* head = reinterpret_cast<LevelLinkRing*>(reinterpret_cast<u8*>(lc) + 0x38);
    const u32 type = obj_type(lc->hdr.id);
    for (LevelLinkRing* r = head->next; r != head; r = r->next) {
        const u32 sub = obj_type(r->object->hdr.id);
        if (sub != type) {
            ObjClass* m = class_by_type(sub);
            m->vt->slot_44(m);
        }
    }
    sound_context_pop();
    mem::heap_pop();
    return hdr_of_sub(lc);
}

// @gow2 002bb3ac  slot 0x54 (GOW1 world_level_free 0x1cf200): the level destroys itself, then the dyna pools on its
// heap (new in GOW2), the heap and the memory the heap was in go
void world_level_free2(ObjClass*, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<WorldLevel2*>(sub_of_hdr(o)) : nullptr;   // (null: the PS3 reads 0x98 / 0x9c)
    u8* memory = l->memory.get();
    mem::Heap* heap = l->heap.get();
    if (o) {
        ObjClass* lc = sub_of_hdr(o);
        lc->vt->destroy_self(lc);
    }
    dyna_pools_drop(addr_of(heap));
    mem::heap_destroy(heap);
    mem::free(memory);
}

// @gow2 00253394  a record for the level and its key (once): the OR of the key's 64-bit masks (+0x20, every 0x40
// until a zero one), the highest bit of it and how many masks, at the end of the list at 0x7eec70 + 0x8c (its
// 0x128-byte pool made on first use)
void level_record_add2(ObjClass* l, u32 key) {
    if (!key) return;
    auto* head = reinterpret_cast<SelfRing*>(g_007eec70 + 0x8c);
    for (SelfRing* n = head->next.get(); n != head; n = n->next.get())
        if (u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(n) + 8)) == addr_of(l)) return;
    if (!u32(g_007eed04))
        g_007eed04 = addr_of(mem::pool_create(mem::heap_current(), 0x128, 2, 0, 8));
    auto* r = static_cast<u8*>(mem::pool_alloc(ptr<mem::Pool>(u32(g_007eed04))));
    auto* link = reinterpret_cast<SelfRing*>(r);
    link->next = nullptr;
    link->prev = nullptr;
    *reinterpret_cast<be<u32>*>(r + 8) = addr_of(l);
    *reinterpret_cast<be<u32>*>(r + 0x10) = 0u;
    *reinterpret_cast<be<u32>*>(r + 0xc) = key;
    u64 mask = 0;
    s32 count = 0;
    for (u32 at = key + 0x20; const u64 m = u64(*ptr<be<u64>>(at)); at += 0x40, ++count) mask |= m;
    *reinterpret_cast<be<s32>*>(r + 0x14) = mask ? 63 - __builtin_clzll(mask) : -1;
    *reinterpret_cast<be<s32>*>(r + 0x18) = count;
    *reinterpret_cast<be<u64>*>(r + 0x20) = 0;
    for (u32 i = 0; i < 0x40; ++i) reinterpret_cast<be<u32>*>(r + 0x28)[i] = 0u;
    SelfRing* tail = ptr<SelfRing>(u32(g_007eed00));
    g_007eed00 = addr_of(link);
    link->next = head;
    link->prev = tail;
    tail->next = link;
}

// @gow2 002539f0  the level's record (new in GOW2): the objects its key names made once the level is entered. After
// the key's masks (and the zero one) come entries of 0x1c bytes {slot, name}, up to a zero slot; each name is found
// in the level and made, kept at the record's +0x28 + 4 * slot. Nothing when the record is missing or the first
// entry's slot is already filled.
void level_record_objects_make2(ObjClass* l) {
    auto* head = reinterpret_cast<SelfRing*>(g_007eec70 + 0x8c);
    u8* r = nullptr;
    for (SelfRing* n = head->next.get(); n != head; n = n->next.get()) {
        if (u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(n) + 8)) == addr_of(l)) {
            r = reinterpret_cast<u8*>(n);
            break;
        }
    }
    if (!r) return;
    auto slot = [&](u32 i) -> be<u32>& { return *reinterpret_cast<be<u32>*>(r + 0x28 + 4 * i); };
    u32 e = u32(*reinterpret_cast<be<u32>*>(r + 0xc)) + (u32(*reinterpret_cast<be<u32>*>(r + 0x18)) << 6) + 0x40;
    for (u32 i = *ptr<be<u32>>(e); i != 0; i = *ptr<be<u32>>(e)) {
        if (u32(slot(i)) != 0) return;
        auto* def = ptr<ObjDef>(level_find(reinterpret_cast<u8*>(l), ptr<const char>(e + 4)));
        ObjClass* c = obj_class_by_index(u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(def) + 2)));
        ObjHdr* h = c->vt->create(c, def);
        slot(i) = h ? addr_of(h) - 4 : 0u;
        e += 0x1c;
    }
}

// @gow2 002526b8  the level's record (if it has a key) marked entered (+0x10)
void level_record_enter2(ObjClass* l, u32 key) {
    if (!key) return;
    auto* head = reinterpret_cast<SelfRing*>(g_007eec70 + 0x8c);
    for (SelfRing* n = head->next.get(); n != head; n = n->next.get()) {
        u8* r = reinterpret_cast<u8*>(n);
        if (u32(*reinterpret_cast<be<u32>*>(r + 8)) != addr_of(l)) continue;
        *reinterpret_cast<be<u32>*>(r + 0x10) = 1u;
        return;
    }
}

// @gow2 0022f634  GOW1 level_push_entered 0x13d1a4: the word appended to the default level's list (count at
// 0x1058, entries from 0x83c)
void level_push_entered2(u8* level, u32 value) {
    if (!value) return;
    auto& n = *reinterpret_cast<be<u32>*>(level + 0x1058);
    const u32 i = n;
    n = i + 1;
    *reinterpret_cast<be<u32>*>(level + 0x83c + 4 * i) = value;
}

// @gow2 0022f664  GOW1 level_pop_entered 0x13d1d4 (shape: the count is at 0x1058): an entered level's word taken
// off the default level's list (the later ones move down); the count drops by one even when the word is not there
// (then the entry after the last is cleared)
void level_pop_entered2(u8* level, u32 value) {
    if (!value) return;
    auto word = [&](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(level + off); };
    const s32 n = s32(u32(word(0x1058)));
    s32 at = 0;   // the entry cleared
    if (n > 0) {
        s32 i = 0;
        while (i < n && u32(word(0x83c + 4 * u32(i))) != value) ++i;
        if (i < n) {
            for (s32 k = i + 1; k < n; ++k) word(0x83c + 4 * u32(k - 1)) = u32(word(0x83c + 4 * u32(k)));
            at = n - 1;
        } else {
            at = n;
        }
    }
    word(0x1058) = u32(n - 1);
    word(0x83c + 4 * u32(at)) = 0u;
}

// @gow2 00252994  the level's record (if it has a key) marked left (+0x10 cleared; level_record_enter2's pair)
void level_record_leave2(ObjClass* l, u32 key) {
    if (!key) return;
    auto* head = reinterpret_cast<SelfRing*>(g_007eec70 + 0x8c);
    for (SelfRing* n = head->next.get(); n != head; n = n->next.get()) {
        u8* r = reinterpret_cast<u8*>(n);
        if (u32(*reinterpret_cast<be<u32>*>(r + 8)) != addr_of(l)) continue;
        *reinterpret_cast<be<u32>*>(r + 0x10) = 0u;
        return;
    }
}

namespace {
void activate_hdr2(ObjHdr* h) {
    if (!h) return;
    ObjClass* m = obj_class_of(h);
    m->vt->activate(m, h);
}
}  // namespace

// @gow2 002bc2e0  GOW1 world_level_enter 0x1cfd08: its manager's slot 0x40, the object its definition left (_1e0)
// made, hung on its ring and activated, its lights and materials bound (their linked objects activated), its
// record (_1dc) added, the world's slot 0x44. (GOW2 makes the instance cache in the constructor.)
void world_level_enter2(WorldLevel2* l) {
    ObjClass* m = obj_class_of(&l->hdr);
    m->vt->slot_40(m, &l->hdr);
    if (const u32 d = l->_1e0) {
        auto* def = ptr<ObjDef>(d);
        ObjClass* cm = class_by_type(obj_class(u32(def->id)));
        ObjHdr* h = cm->vt->create(cm, def);
        ObjClass* obj = h ? sub_of_hdr(h) : nullptr;
        auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring);
        auto* n = static_cast<LevelLinkRing*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
        n->next = nullptr;
        n->object = obj;
        LevelLinkRing* first = head->next;
        n->prev = head;
        head->next = n;
        n->next = first;
        first->prev = n;
        activate_hdr2(h);
        ObjClass* sm = obj_class_of(&obj->hdr);
        sm->vt->slot_40(sm, &obj->hdr);
        l->_1e0 = 0;
    }
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring);
    for (LevelLinkRing* n = head->next; n != head; n = n->next) {
        ObjClass* child = n->object.get();
        const u16 cls = u16(obj_class(u32(child->hdr.id)));
        if (cls == 6) {
            for (ObjLink* link = child->active.get(); link; link = link->next.get()) {
                u8* o = reinterpret_cast<u8*>(obj_from_active_link(link));
                light_bind_target2(o);
                auto* inner = ptr<ObjHdr>(u32(*reinterpret_cast<be<u32>*>(o + 0xe4)));
                if (inner && (u16(inner->state) & kObjStateActive) == 0) activate_hdr2(inner);
            }
        } else if (cls == 8) {
            for (ObjLink* link = child->active.get(); link; link = link->next.get()) {
                u8* mat = reinterpret_cast<u8*>(obj_from_active_link(link));
                render::material_bind_linked2(mat);
                auto* inner = ptr<ObjHdr>(u32(*reinterpret_cast<be<u32>*>(mat + 0x4c)));
                if (inner && (mat[0x41] & 1) && (u16(inner->state) & kObjStateActive) == 0) activate_hdr2(inner);
            }
        }
    }
    level_record_add2(reinterpret_cast<ObjClass*>(l), l->_1dc);
    ObjClass* w = world_class();
    w->vt->slot_44(w);
}

// @gow2 002bc654  slot 0x64 (GOW1 world_level_can_activate 0x1d0074): one more user; the first activates its
// ring's objects and enters it, its word (_1d8) to the default level's entered list, its record marked
bool world_level_can_activate2(ObjClass*, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<WorldLevel2*>(sub_of_hdr(o)) : nullptr;
    l->_30 = u32(l->_30) + 1;
    if (u16(o->state) & kObjStateActive) return false;
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring);
    for (LevelLinkRing* n = head->next; n != head;) {
        ObjClass* child = n->object.get();
        n = n->next;
        activate_hdr2(child ? &child->hdr : nullptr);
    }
    world_level_enter2(l);
    level_push_entered2(ptr<u8>(u32(g_006b9ce8)), l->_1d8);
    level_record_enter2(reinterpret_cast<ObjClass*>(l), l->_1dc);
    return true;
}

// @gow2 002bbd68  slot 0x60 (GOW1 world_level_can_deactivate 0x1cfb4c, near): a world level is let go only by its
// last user (_30): its objects still active are deactivated, its word (_1d8) leaves the default level's entered list
// and its record (_1dc) is marked left; while others use it: false (a level marked for destruction: _2c one less)
bool world_level_can_deactivate2(ObjClass*, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<WorldLevel2*>(sub_of_hdr(o)) : nullptr;
    l->_30 = u32(l->_30) - 1;
    if (u32(l->_30) != 0) {
        if (u16(o->state) & kObjStateDestroy) l->_2c = u32(l->_2c) - 1;
        return false;
    }
    auto* head = reinterpret_cast<LevelLinkRing*>(&l->ring);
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
    level_pop_entered2(ptr<u8>(u32(g_006b9ce8)), l->_1d8);
    level_record_leave2(reinterpret_cast<ObjClass*>(l), l->_1dc);
    return true;
}

// @gow2 0042bf04  slot 0x5c (GOW1 world_level_can_free 0x397584): the instance cache always freed; the last
// definition gone (_2c), the common free (level_free_common, inlined)
bool world_level_can_free2(ObjClass* c, ObjHdr* o) {
    auto* l = o ? reinterpret_cast<WorldLevel2*>(sub_of_hdr(o)) : nullptr;
    instance_cache_destroy(&l->instances);
    l->_2c = u32(l->_2c) - 1;
    if (u32(l->_2c) != 0) return false;
    level_free_common(c, o, reinterpret_cast<LevelLinkRing*>(&l->ring), s32(l->_20),
                      reinterpret_cast<LevelObjDef*>(l->def.get()));
    return true;
}

// ---- the level records' frame: +0x20 a 64-bit mask of the record's slots wanted this frame,
// +0x28 the slots' objects (0x40)

namespace {
u8* level_record_first() { return reinterpret_cast<u8*>(reinterpret_cast<SelfRing*>(g_007eec70 + 0x8c)->next.get()); }
bool level_record_end(u8* r) { return r == g_007eec70 + 0x8c; }
u8* level_record_next(u8* r) { return reinterpret_cast<u8*>(reinterpret_cast<SelfRing*>(r)->next.get()); }
be<u64>& level_record_mask(u8* r) { return *reinterpret_cast<be<u64>*>(r + 0x20); }
ObjClass* class_of_hdr(ObjHdr* h) { return obj_class_by_index(u16(u32(h->id) & 0xffff)); }
}  // namespace

// @gow2 00252718  the frame's start: the records' pool made on first use, every record's mask cleared
void level_records_begin2() {
    if (!u32(g_007eed04))
        g_007eed04 = addr_of(mem::pool_create(mem::heap_current(), 0x128, 2, 0, 8));
    for (u8* r = level_record_first(); !level_record_end(r); r = level_record_next(r)) level_record_mask(r) = 0;
}

// @gow2 002527b0  slot `bit` wanted in every record of `level`
void level_records_want2(s32 bit, u32 level) {
    const u64 b = u64(1) << (u32(bit) & 63);
    for (u8* r = level_record_first(); !level_record_end(r); r = level_record_next(r))
        if (u32(*reinterpret_cast<be<u32>*>(r + 8)) == level) level_record_mask(r) = u64(level_record_mask(r)) | b;
}

// @gow2 0025280c  the slots of every record whose boxes hold the point: the record's key lists
// (+0x18) boxes of 0x40 bytes {lo[4], hi[4], u64 slots}; p clamped into the box (min with hi, then max with lo,
// component by component) and left unchanged ORs the box's slots into the record's mask
void level_records_want_at2(Vec4 p) {
    const f32 x = p.x, y = p.y, z = p.z, w = p.w;
    for (u8* r = level_record_first(); !level_record_end(r); r = level_record_next(r)) {
        if (u32(*reinterpret_cast<be<u32>*>(r + 0x18)) == 0) continue;
        const u32 key = *reinterpret_cast<be<u32>*>(r + 0xc);
        u32 i = 0;
        do {
            const auto* b = ptr<be<f32>>(key + i * 0x40);
            const f32 hx = b[4], hy = b[5], hz = b[6], hw = b[7];
            const f32 cx0 = x > hx ? hx : x;
            const f32 cy0 = y > hy ? hy : y;
            const f32 cz0 = hz < z ? hz : z;
            const f32 cw0 = hw < w ? hw : w;
            const f32 cx = cx0 < f32(b[0]) ? f32(b[0]) : cx0;
            const f32 cy = cy0 < f32(b[1]) ? f32(b[1]) : cy0;
            const f32 cz = cz0 < f32(b[2]) ? f32(b[2]) : cz0;
            const f32 cw = cw0 < f32(b[3]) ? f32(b[3]) : cw0;
            if (cx == x && cy == y && cz == z && cw == w)
                level_record_mask(r) = u64(level_record_mask(r)) | u64(*ptr<be<u64>>(key + i * 0x40 + 0x20));
            ++i;
        } while (u32(*reinterpret_cast<be<u32>*>(r + 0x18)) > i);
    }
}

// @gow2 00253b98  each entered record's slots up to its highest bit: a wanted slot's object made when missing (the
// slot's name from the key's name list for the count's mask set: entries of 0x1c bytes {slot, name}, found in the
// record's level, created inside it) and activated; an unwanted one deactivated
void level_records_update2() {
    for (u8* r = level_record_first(); !level_record_end(r); r = level_record_next(r)) {
        if (u32(*reinterpret_cast<be<u32>*>(r + 0x10)) == 0) continue;
        auto* slots = reinterpret_cast<be<u32>*>(r + 0x28);
        for (u32 i = 0; u32(*reinterpret_cast<be<u32>*>(r + 0x14)) >= i; ++i) {
            u32 obj = slots[i];
            if (!((u64(level_record_mask(r)) >> i) & 1)) {
                if (obj == 0) continue;
                ObjHdr* h = ptr<ObjHdr>(obj + 4);
                if (!(u16(h->state) & 4)) continue;
                ObjClass* c = class_of_hdr(h);
                c->vt->deactivate(c, h);
                continue;
            }
            if (obj == 0) {
                const u32 key = *reinterpret_cast<be<u32>*>(r + 0xc);
                u32 e = key + u32(*reinterpret_cast<be<u32>*>(r + 0x18)) * 0x40 + 0x40;
                u32 slot = *ptr<be<u32>>(e);
                if (slot == 0) continue;
                while (i != slot) {
                    e += 0x1c;
                    slot = *ptr<be<u32>>(e);
                    if (slot == 0) break;
                }
                if (slot == 0) continue;
                u8* level = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(r + 8)));
                const u32 def = level_find(level, ptr<const char>(e + 4));
                ObjHdr* lh = ptr<ObjHdr>(addr_of(level) + 4);
                ObjClass* lc = class_of_hdr(lh);
                lc->vt->slot_40(lc, lh);
                ObjClass* dc = obj_class_by_index(u16(*ptr<be<u16>>(def + 2)));
                ObjHdr* made = dc->vt->create(dc, ptr<ObjDef>(def));
                obj = made ? addr_of(made) - 4 : 0u;
                slots[i] = obj;
                ObjClass* w = obj_class_by_index(0x16);
                w->vt->slot_44(w);
                if (obj == 0) continue;
            }
            ObjHdr* h = ptr<ObjHdr>(obj + 4);
            if (u16(h->state) & 4) continue;
            ObjClass* c = class_of_hdr(h);
            c->vt->activate(c, h);
        }
    }
}

// @gow2 002bab20  (new in GOW2) a loaded class-3 object of sub-type 1 appended to the world level's ring at +0x1bc:
// the head (8 bytes: next, prev) made on the first, the 12-byte node {next, prev, object} from the node pool
void world_level_obj_add2(ObjClass* level, ObjHdr* o) {
    auto* l = reinterpret_cast<WorldLevel2*>(level);
    auto* head = ptr<SelfRing>(u32(l->_1bc));
    if (!head) {
        head = static_cast<SelfRing*>(mem::alloc(8));
        head->prev = head;
        head->next = head;
        l->_1bc = addr_of(head);
    }
    auto* n = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    auto* node = reinterpret_cast<SelfRing*>(n);
    *reinterpret_cast<be<u32>*>(n + 8) = addr_of(o);
    node->prev = nullptr;
    SelfRing* last = head->prev.get();
    node->next = head;
    head->prev = node;
    node->prev = last;
    last->next = node;
}

// ---------------------------------------------------------------------------------------------------------
// a level kept loaded (level_queue2.cpp's kLvl2ActivateStep with arg 4)

struct InstanceLevel;
void instance_level_detach_all2(InstanceLevel* l);   // 0x255bf0 (instance_level2.cpp)
void c13_global_parts_release2();                    // 0x28eacc (c13_frame2.cpp)

// @gow2 002bb98c  (GOW1 world_level_pools_destroy 0x1cf7b8) every class's pool ring taken down (its pools destroyed,
// its nodes given back, the head freed), the slot and its second-table twin (+0x134) cleared
void world_level_pools_destroy2(ObjClass* c) {
    auto* l = reinterpret_cast<WorldLevel2*>(c);
    for (s32 i = 0; i < 34; ++i) {
        l->pools2[i] = 0u;
        auto* head = ptr<SelfRing>(u32(l->pools[i]));
        if (!head) continue;
        for (SelfRing* n = head->next.get(); n != head;) {
            SelfRing* next = n->next.get();
            mem::pool_destroy(ptr<mem::Pool>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(n) + 8))));
            n = next;
        }
        head = ptr<SelfRing>(u32(l->pools[i]));
        if (head) {   // (a pool's destruction may have cleared it)
            for (SelfRing* n = head->next.get(); n != head;) {
                SelfRing* next = n->next.get();
                mem::pool_free(mem::g_heaps.pool_12.get(), n);
                n = next;
            }
            head->next = head;
            head->prev = head;
            mem::free_checked(head);
        }
        l->pools[i] = 0u;
    }
}

// @gow2 002bbf34  (GOW1 world_level_empty 0x1d01c0) a world level emptied in place, to be kept loaded: its manager's
// slot 0x40 told, marked (state bit 2), its instance cache dropped and made again, its record (_1dc) forgotten; every
// instance level of its ring has its attached instances detached; then over the ring: the light levels (class 6) and
// material levels (class 8) clear a word of each of their objects (+0xe4 / +0x4c: 0x27d01c / 0x2dae04), and each
// instance level (class 1) is noted (+0x1e0: its definition), taken out of the ring, deactivated when active and
// destroyed. Then the world's slot 0x44, the +0x1d8 object's +0x44 slot 0x38, the fog reset, the global particle
// systems' parts let go, +0x44 cleared, the pools taken down and the state's bit 2 cleared
void world_level_empty2(ObjClass* c) {
    auto* l = reinterpret_cast<WorldLevel2*>(c);
    ObjClass* mgr = class_by_type(obj_class(u32(l->hdr.id)));
    mgr->vt->slot_40(mgr, &l->hdr);
    l->hdr.state = u16(u16(l->hdr.state) | 2);
    instance_cache_destroy(&l->instances);
    instance_cache_init(&l->instances);
    level_record_forget2(c, l->_1dc);
    SelfRing* head = &l->ring;
    for (SelfRing* n = head->next.get(); n != head;) {
        auto* o = ptr<ObjClass>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(n) + 8)));
        if (obj_class(u32(o->hdr.id)) == 1) instance_level_detach_all2(reinterpret_cast<InstanceLevel*>(o));
        n = n->next.get();
    }
    for (SelfRing* n = head->next.get(); n != head;) {
        auto* o = ptr<ObjClass>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(n) + 8)));
        SelfRing* next = n->next.get();
        const u32 cls = obj_class(u32(o->hdr.id));
        if (cls == 6) {
            for (ObjLink* k = o->active.get(); k; k = k->next.get())
                *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(obj_from_active_link(k)) + 0xe4) = 0u;   // 0x27d01c
        } else if (cls == 8) {
            for (ObjLink* k = o->active.get(); k; k = k->next.get())
                *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(obj_from_active_link(k)) + 0x4c) = 0u;   // 0x2dae04
        } else if (cls == 1) {
            l->_1e0 = u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(o) + 0x7c));   // its definition
            SelfRing* found = nullptr;
            for (SelfRing* m = head->next.get(); m != head; m = m->next.get()) {
                if (u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(m) + 8)) == addr_of(o)) {
                    found = m;
                    break;
                }
            }
            if (found) {   // (none: the PS3 unlinks address 0)
                SelfRing* prev = found->prev.get();
                SelfRing* after = found->next.get();
                prev->next = after;
                found->next = nullptr;
                after->prev = prev;
                found->prev = nullptr;
                mem::pool_free(mem::g_heaps.pool_12.get(), found);
            }
            ObjHdr* h = &o->hdr;
            ObjClass* m = obj_class_of(h);
            if (u16(h->state) & kObjStateActive) m->vt->deactivate(m, h);
            m->vt->destroy(m, h);
        }
        n = next;
    }
    ObjClass* w = world_class();
    w->vt->slot_44(w);
    if (const u32 x = l->_1d8) {
        if (const u32 y = *ptr<be<u32>>(x + 0x44)) vcall<void>(ptr<void>(y), 14);
    }
    if (const u32 fog = g_007f43b0) fog_level_reset2(ptr<u8>(fog));
    c13_global_parts_release2();
    l->_44 = 0u;
    world_level_pools_destroy2(c);
    l->hdr.state = u16(u16(l->hdr.state) & ~2u);
}

}  // namespace gowc::engine
