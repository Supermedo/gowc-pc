// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the class-set part of the managers' constructors
// (split from src/gow1/engine/world_class.cpp; inlined in each constructor in both games, the same code), the class
// set's slots (0x4d1830, GOW2 0x51b...) and the world's closed slots (GOW1 0x4d65f0, GOW2 0x5170c0).
#include <cstdio>
#include <cstdlib>

#include "gow1/engine/level_set.h"
#include "gow1/engine/world_level.h"
#include "sdk/libc.h"


namespace gowc::engine {

ClassSet* set(ObjClass* c) { return reinterpret_cast<ClassSet*>(c); }
World* world(ObjClass* c) { return reinterpret_cast<World*>(c); }
LevelSet* lset(ObjClass* c) { return reinterpret_cast<LevelSet*>(c); }
ObjClass* sub_of_hdr(ObjHdr* h) { return h ? reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(h) - 4) : nullptr; }
ObjHdr* hdr_of_sub(ObjClass* c) { return c ? &c->hdr : nullptr; }
Bank& cur_bank(ClassSet* s) { return s->banks.get()[u32(s->bank)]; }
ObjClass* sub_at(ClassSet* s, u32 slot) { return sub_of_hdr(cur_bank(s).items.get()[slot]); }

// ---- the class set (0x4d1830)

void set_free_tables(ClassSet* s) {
    if (s->free_slots) mem::free_checked(s->free_slots.get());
    if (s->_28) mem::free_checked(s->_28.get());
}
// @gow1 003518b8 @gow2 0039e998 @gow1 00392ea4 @gow2 0041db18 @gow1 00393014 @gow2 0042a8e8 @gow1 00352360 @gow2 0039f534 @gow1 00389944 @gow2 004220e4  (copies of the sets 0x4d6440 / 0x4d66d0
// / 0x4d17c8 / 0x4d5480: their own tables stored first)
// @gow2 002965f0 @gow2 00296e28 @gow2 002be5b4 @gow2 002be62c @gow2 002d0da0 @gow2 002d104c @gow2 0039f5a4 @gow2 00411300 @gow2 00412348 @gow2 0041272c @gow2 0041da18 @gow2 00421df8 @gow2 00422898 @gow2 00424828 @gow2 004252f8 @gow2 00425644 @gow2 0042a7e8 @gow2 00435f74  (more GOW2 copies, own tables stored first)
void set_dtor(ObjClass* c) {
    set_free_tables(set(c));
    c->vt = &g_obj_class_root_vt;
}
// @gow1 00351838 @gow2 0039e918 @gow1 00392e1c @gow2 0041da90 @gow1 00392f8c @gow2 0042a860 @gow1 003522d8 @gow2 0039f4ac @gow1 003898c0 @gow2 00422060
// @gow2 00296ea0 @gow2 002be6a4 @gow2 002d10c4 @gow2 0039f304 @gow2 00411108 @gow2 00412538 @gow2 00412608 @gow2 0041cbe0 @gow2 00421f1c @gow2 004225f0 @gow2 0042439c @gow2 00425578 @gow2 00425704 @gow2 0042ab88 @gow2 00435e44  (more GOW2 copies, own tables stored first)
void set_destroy_self(ObjClass* c) {
    set_dtor(c);
    mem::free_checked(c);
}
// @gow1 0034fcfc @gow2 0039cd4c @gow1 0039ea88 @gow2 0042e478
void set_register(ObjClass* c) { g_006cffd0[obj_type(c->hdr.id)] = c; }
// @gow1 0034fcf8 @gow2 0039cd48
void set_update_all(ObjClass*) {}
// @gow1 00350498 @gow2 0039d598  frees the banks' tables
void set_shutdown(ObjClass* c) {
    ClassSet* s = set(c);
    for (u32 i = 0; i < u32(s->bank_count); ++i)
        if (void* p = s->banks.get()[i].items.get()) mem::free_checked(p);
}
// @gow1 00350d80 @gow2 0039e0cc  made by the sub-manager the set picks for the definition
ObjHdr* set_create(ObjClass* c, const ObjDef* def) {
    using Pick = u32 (*)(ObjClass*, const ObjDef*);
    ObjClass* sub = sub_at(set(c), reinterpret_cast<Pick>(c->vt->alloc)(c, def));
    return sub->vt->create(sub, def);
}
ObjClass* sub_for(ObjClass* c, ObjHdr* o) { return static_cast<ObjClass*>(c->vt->slot_50(c, o)); }
// @gow1 0034fd10 @gow2 0039cd60
bool set_activate(ObjClass* c, ObjHdr* o) {
    ObjClass* sub = sub_for(c, o);
    return sub->vt->activate(sub, o);
}
// @gow1 0034fd8c @gow2 0039cddc
void set_update(ObjClass* c, ObjHdr* o) {
    ObjClass* sub = sub_for(c, o);
    sub->vt->update(sub, o);
}
// @gow1 0034fe04 @gow2 0039ce54
bool set_deactivate(ObjClass* c, ObjHdr* o) {
    ObjClass* sub = sub_for(c, o);
    return sub->vt->deactivate(sub, o);
}
// @gow1 0034fe80 @gow2 0039ced0
void set_destroy(ObjClass* c, ObjHdr* o) {
    ObjClass* sub = sub_for(c, o);
    sub->vt->destroy(sub, o);
}
using Slot28 = ObjHdr* (*)(ObjClass*, void*, const ObjDef*);
// @gow1 00350ca0 @gow2 0039dfec
ObjHdr* set_slot_28(ObjClass* c, void* rec, const ObjDef* def) {
    using Pick = u32 (*)(ObjClass*, const ObjDef*);
    ObjClass* sub = sub_at(set(c), reinterpret_cast<Pick>(c->vt->alloc)(c, def));
    return reinterpret_cast<Slot28>(sub->vt->slot_28)(sub, rec, def);
}
// @gow1 00350bc4 @gow2 0039df10
void set_slot_2c(ObjClass* c, void* rec, const ObjDef* def) {
    using Pick = u32 (*)(ObjClass*, const ObjDef*);
    using Slot2c = void (*)(ObjClass*, void*, const ObjDef*);
    ObjClass* sub = sub_at(set(c), reinterpret_cast<Pick>(c->vt->alloc)(c, def));
    reinterpret_cast<Slot2c>(sub->vt->slot_2c)(sub, rec, def);
}
// @gow1 0034fcac @gow2 0039ccfc  an object's sub-manager
void* set_slot_50(ObjClass* c, ObjHdr* o) { return sub_at(set(c), o->slot); }
// @gow1 0034fef8 @gow2 0039cf48
void set_free(ObjClass*, ObjHdr*) {}

// ---- the world (0x4d65f0, over 0x4d66d0)

// @gow1 00393084 @gow2 0042a958
void world_dtor(ObjClass* c) {
    mem::pool_destroy(world(c)->pool.get());
    set_dtor(c);
}
// @gow1 00393118 @gow2 0042a9ec
void world_destroy_self(ObjClass* c) {
    world_dtor(c);
    mem::free_checked(c);
}

// @gow1 00392ad4 @gow2 0042a568  @gow1 00386738 @gow2 0041bf48 @gow2 0041ef80  registers, then makes the default level and gives it a slot
void world_register(ObjClass* c) {
    LevelSet* w = lset(c);
    g_006cffd0[obj_type(c->hdr.id)] = c;
    using MakeDefault = ObjClass* (*)(ObjClass*);
    ObjClass* lvl = reinterpret_cast<MakeDefault>(c->vt->construct)(c);
    u32 slot;
    if (u32(w->free_count) == u32(w->free_used)) {
        Bank& b = cur_bank(w);
        slot = b.count;
        b.items.get()[slot] = hdr_of_sub(lvl);
        b.count = slot + 1;
    } else {
        slot = w->free_slots.get()[u32(w->free_used)];
        w->free_used = u32(w->free_used) + 1;
        cur_bank(w).items.get()[slot] = hdr_of_sub(lvl);
    }
    w->base_slot = slot;
    reinterpret_cast<LevelClass*>(sub_at(w, slot))->world = addr_of(c);
    sub_at(w, slot)->hdr.slot = u16(slot);
    ObjClass* s = sub_at(w, slot);
    s->vt->register_class(s);
}

ObjClass* base_level(ObjClass* c) { return sub_at(lset(c), lset(c)->base_slot); }
// @gow1 00390f80 @gow1 0039e1f4 @gow1 0039124c @gow2 0042da28 @gow2 00429270 @gow1 003857f4 @gow2 0041bec0 @gow2 0041dda4 @gow1 00350158 @gow2 0039d17c  @gow1 0015ea78 @gow2 00254308
// (identical copies: @gow1 001994c8  @gow1 003521dc @gow2 0039f388  @gow1 003895cc @gow2 00421d6c  @gow1 00389ebc @gow2 00422674)
void world_update_all(ObjClass* c) {
    ObjClass* l = base_level(c);
    l->vt->update_all(l);
}
// @gow1 00390ef8 @gow1 0039f518 @gow2 0042ed78 @gow1 003911c4 @gow2 004291e8 @gow1 00351008 @gow2 0039e358  @gow1 00386334 @gow2 0041be38 @gow2 0041e8e8
void world_pause_all(ObjClass* c) {
    ObjClass* l = base_level(c);
    l->vt->pause_all(l);
}
// @gow1 00390e70 @gow1 0039f490 @gow2 0042ecf0 @gow1 0039113c @gow2 00429160 @gow1 00350f80 @gow2 0039e2d0  @gow1 003862ac @gow2 0041bdb0 @gow2 0041e860
void world_resume_all(ObjClass* c) {
    ObjClass* l = base_level(c);
    l->vt->resume_all(l);
}
// @gow1 0039188c @gow2 00429468  slot 0x58: the default level, a manager of the world's class with its own limits
ObjClass* world_make_default(ObjClass* c) {
    World* w = world(c);
    const u32 type = obj_type(c->hdr.id);
    auto* l = static_cast<LevelClass*>(mem::alloc(sizeof(LevelClass)));
    l->hdr.state = kObjStateNew;
    l->hdr.id = (type << 16) | type | 0x40000000;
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
#if GOWC_GAME == 1
    l->vt = &g_default_level_vt;
#else
    l->vt = &g_default_level_vt2;   // (src/gow2/engine/class_manager.cpp)
#endif
    return l;
}

// @gow1 00390d3c @gow2 00429028 @gow1 0039f35c @gow1 00391008 @gow1 00350e4c @gow2 0039e198 @gow2 0041bc78 @gow2 0042ebb8  @gow1 00386178 @gow2 0041e728
u32 world_slot_38(ObjClass* c, ObjHdr* o) {
    LevelSet* w = lset(c);
    using Slot38 = u32 (*)(ObjClass*, u32);
    ObjClass* l = o ? base_level(c) : sub_at(w, u32(w->levels[s32(w->top)]->_20));
    return reinterpret_cast<Slot38>(l->vt->slot_38)(l, 0);
}

// @gow1 003907fc @gow2 00428d7c @gow1 0039ef58 @gow1 00390d10 @gow1 00350b98 @gow2 0039dee0 @gow2 0041bc48 @gow2 0042eb88  @gow1 00385910 @gow2 0041dec0  the level being loaded, 0 if none
u32 world_current(ObjClass* c) {
    LevelSet* w = lset(c);
    return s32(w->top) >= 0 ? addr_of(w->levels[s32(w->top)].get()) : 0;
}
// @gow1 00390c04 @gow2 00428fe8 @gow1 0039ec18 @gow1 00390cd4 @gow1 00350b5c @gow2 0039d9c8 @gow2 0041bbc4 @gow2 0042e48c  @gow1 003860f8 @gow2 0041e6e8  the slot of a definition's level: the current one, or the default for class defs
u32 world_pick(ObjClass* c, const ObjDef* def) {
    LevelSet* w = lset(c);
    if (s32(*reinterpret_cast<const be<u32>*>(def)) < 0) return w->base_slot;
    return u32(w->levels[s32(w->top)]->_20);
}

// ---- the level base (0x4d1680) and the default level

// @gow1 0037fc94 @gow2 00411378  @gow1 003522c4 @gow2 0039f450  @gow1 003973f0 @gow2 0042be48 (the default level's: tables 0x4d6eb8, 0x4d6658 on the way)
// @gow2 00277684 @gow2 002781cc @gow2 0039f2e4 @gow2 00412518 @gow2 0041cca0 @gow2 00422878 @gow2 00422af8 @gow2 004248a0 @gow2 00425558 @gow2 00425788 @gow2 00426664 @gow2 00428cd0 @gow2 0042c8f0 @gow2 0043004c @gow2 00435e24 @gow2 004360a4  (more GOW2 copies, own tables stored first)
void level_base_dtor(ObjClass* c) { c->vt = &g_obj_class_root_vt; }
// @gow1 0037fbd4 @gow2 0041118c  @gow1 00352288 @gow2 0039f414  @gow1 003974ac @gow2 0042be00
// @gow2 00278184 @gow2 0039f464 @gow2 004125bc @gow2 0041cffc @gow2 00422910 @gow2 00422ab0 @gow2 004247e0 @gow2 004255fc @gow2 004256bc @gow2 00426730 @gow2 00428c88 @gow2 0042c910 @gow2 0042fff0 @gow2 00435d1c @gow2 004360c4  (more GOW2 copies, own tables stored first)
void level_base_destroy_self(ObjClass* c) {
    level_base_dtor(c);
    mem::free_checked(c);
}
// @gow1 00390998 @gow2 0042da24 @gow2 0042db4c @gow2 0042db50 @gow2 0042dc58 @gow2 0042dc64 @gow2 00428e94
void level_register(ObjClass*) {}

// the class-set part of a constructor (inlined in each): one bank of max_active slots
void class_set_construct(void* obj, const ObjDef* def) {
    auto* s = static_cast<ClassSet*>(obj);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    const u32 id = d[0];
    s->hdr.id = (id & 0x0fff0000) | (id & 0xffff) | 0x40000000;
    s->hdr.state = kObjStateNew;
    s->hdr.prev = nullptr;
    s->hdr.next = nullptr;
    s->hdr.guard = 0xdeadbeef;
    s->max_active = u32(d[3]);
    s->_1c = u32(d[2]);
    s->_20 = -1;
    s->_28 = mem::alloc(0x40);
    s->_2c = 0x10;
    s->_30 = 0x10;
    const u32 n = d[2];
    s->free_slots = static_cast<be<u32>*>(mem::alloc(n * 4));
    s->free_used = n;
    s->free_count = n;
    s->bank_count = 1;
    s->banks = static_cast<Bank*>(mem::alloc(sizeof(Bank)));
    s->bank = 0;
    for (u32 i = 0; i < u32(s->bank_count); ++i) {
        Bank& b = s->banks.get()[i];
        const u32 m = s->max_active;
        b.items = static_cast<bep<ObjHdr>*>(mem::alloc(m * 4));
        b.cap = m;
        b.count = 0;
        for (u32 j = 0; j < m; ++j) b.items.get()[j] = nullptr;
        for (u32 j = 0; j < u32(s->max_active); ++j) b.items.get()[j] = nullptr;
    }
}

// ---- the find_existing slots of the levels (split from src/gow1/engine/world_class.cpp)

// a definition naming a loaded level gets it (one more reference, at refs_off)
ObjHdr* find_loaded_level(const ObjDef* def, u32 refs_off) {
    auto* d = reinterpret_cast<const u8*>(def);
    const u32 lvl = *reinterpret_cast<const be<u32>*>(d + 0x18);
    if (lvl && *reinterpret_cast<const be<u32>*>(d + 0x14) == 0u) {
        auto& refs = *ptr<be<u32>>(lvl + refs_off);
        refs = u32(refs) + 1;
        return ptr<ObjHdr>(lvl);
    }
    return nullptr;
}
// @gow1 00390954 @gow2 00428e50
ObjHdr* level_find_existing(ObjClass*, const ObjDef* def) { return find_loaded_level(def, 0x28); }

// @gow1 00386134 @gow2 0041e6a4
// (identical copies: @gow1 00383b74 @gow2 0041bc04)
ObjHdr* instance_level_find_existing(ObjClass*, const ObjDef* def) { return find_loaded_level(def, 0x70); }
// @gow1 0035097c @gow2 0039d984
ObjHdr* level_base_find_existing(ObjClass*, const ObjDef* def) { return find_loaded_level(def, 0x2c); }

// the mid table's own push and pop: just the stack
// @gow1 00390774  @gow1 003502c8 @gow2 0039d3b0 @gow2 0041b364 @gow2 0041dbdc @gow2 00428cf0 @gow2 0042dc80 @gow1 0039e44c @gow1 00390828 @gow1 00385630
void levelset_push(ObjClass* c, ObjHdr* level) {
    LevelSet* w = lset(c);
    w->top = s32(w->top) + 1;
    w->levels[s32(w->top)] = sub_of_hdr(level);
}

// levelset_push: src/engine/engine/class_set.cpp
// @gow1 003907a8  @gow1 003502fc @gow2 0039d3e8 @gow2 0041b39c @gow2 0041dc14 @gow2 00428d28 @gow2 0042dcb8 @gow1 0039e480 @gow1 0039085c @gow1 00385664
ObjHdr* levelset_pop(ObjClass* c) {
    LevelSet* w = lset(c);
    const s32 t = w->top;
    w->top = t - 1;
    return t < 0 ? nullptr : hdr_of_sub(w->levels[t].get());
}

// @gow1 001cf108 @gow2 002bb28c  a world level of a default level by its definition's name (case ignored; null: none)
WorldLevel* level_class_find(LevelClass* l, const char* name) {
    for (ObjLink* k = l->active.get(); k; k = k->next.get()) {
        auto* wl = reinterpret_cast<WorldLevel*>(sub_of_hdr(obj_from_active_link(k)));
        if (sdk::stricmp(name, wl->def->name) == 0) return wl;
    }
    return nullptr;
}

// @gow1 0015d4bc @gow2 002520d4  an instance level definition's word +0x30 is little-endian in the file
void instance_level_def_swap(ObjDef* def) {
    auto& w = *reinterpret_cast<u32*>(reinterpret_cast<u8*>(def) + 0x30);
    const u32 v = w;
    w = (v >> 24) | ((v >> 8) & 0xff00) | ((v & 0xff00) << 8) | (v << 24);
}

// (moved from src/gow1/engine/world_class.cpp)
// @gow1 001cf33c @gow2 002bb21c  a default level's first object (its levels: link - 0xc), the cursor kept in _3c
ObjClass* level_class_first(LevelClass* l) {
    const u32 link = addr_of(l->active.get());
    l->_3c = link;
    if (link == 0 || link == 8) return nullptr;
    return ptr<ObjClass>(link - 0xc);
}

// @gow1 001cf1bc @gow2 002bb248  the next one (null at the end)
ObjClass* level_class_next(LevelClass* l) {
    if (!u32(l->_3c)) return nullptr;
    const u32 link = u32(*ptr<be<u32>>(u32(l->_3c)));
    l->_3c = link;
    if (link == 0 || link == 8) return nullptr;
    return ptr<ObjClass>(link - 0xc);
}

}  // namespace gowc::engine
