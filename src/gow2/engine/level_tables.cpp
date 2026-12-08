// SuperMedo God of War Collection PC - decompiled GOW2: the level sets' tables and default levels (GOW1
// src/gow1/engine/world_class.cpp). GOW2's tables name GOW1's C++ for the slots that pair and fn_ placeholders
// for GOW2's own (levels have another layout: update_all, make_def, slot_38, alloc and construct differ).
// world_class.cpp is not built for gow2 yet (is changing it); the default-level makers below are the
// GOW1 code with this game's tables and go back into it when it is split.
// child_slot_assign and the slot reset are in src/engine/engine/gow2_bridge.cpp.
#include "gow1/engine/material_pages.h"
#include <cstring>

#include "gow2/engine/level_tables.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/world_level.h"
#include "gow1/core/behavior_types.h"
#include "gow1/engine/sphere_table.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gs_layout.h"
#include "gow1/render/vif_packet.h"
#include "gow1/render/video.h"

extern "C" {
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
// not decompiled yet (GOW2): the instance levels' own slots
// class 3's levels
// alloc: class3_level_alloc2 (class3_level2.cpp)
// class 20's (the HFSMs') levels
// alloc: hfsm_level_alloc2 (hfsm_level2.cpp)
extern gowc::u8 g_006b9ad8[0x20c];                    // the behaviour setup registry: +4 the default HFSM type
// class 4's levels (GOW2 0x515770)

// alloc: c4_level_alloc2 (c4_level2.cpp)
// construct: node_level_construct_obj2 (c4_level2.cpp)
// class 18's (GOW1 20's) levels (GOW2 0x517690)
// alloc: c20_server_make (src/engine/engine/c20_server.cpp)
// class 25's (GOW1 30's) levels (GOW2 0x517930)

// construct: c30_level_construct_obj2 (c30_level2.cpp)
// class 12's (the textures') levels (GOW2 0x5162e0) and set (0x516358)
// can_deactivate: texture_level_can_deactivate2, set slot 0x3c: c12_set_textures_relayout2 (src/gow2/render/texture_vram2.cpp)
// class 6's (the lights') levels (GOW2 0x5164b8)
}

namespace gowc::render {
engine::ObjHdr* texture_server_make(engine::ObjClass*, const engine::ObjDef* def);   // texture_server.cpp
bool texture_level_can_deactivate2(engine::ObjClass*, engine::ObjHdr* o);   // 0x279e44 texture_vram2.cpp
void c12_set_textures_relayout2(engine::ObjClass* c);                     // 0x422434 texture_vram2.cpp
}

namespace gowc::engine {

ObjHdr* c8_server_make(ObjClass*, const ObjDef* def);
ObjHdr* lights_server_make2(ObjClass*, const ObjDef* def);   // lights_server.cpp   // engine/material_server.cpp
ObjHdr* class3_level_alloc2(ObjClass*, const ObjDef* def);   // class3_level2.cpp
ObjHdr* c4_level_alloc2(ObjClass*, const ObjDef* def);   // c4_level2.cpp
bool node_level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def);   // c4_level2.cpp
ObjHdr* hfsm_level_alloc2(ObjClass*, const ObjDef* def);   // hfsm_level2.cpp
void instance_level_dtor(ObjClass* c);
void instance_level_destroy_self(ObjClass* c);
bool instance_level_can_free(ObjClass* c, ObjHdr* o);
bool instance_level_can_deactivate(ObjClass*, ObjHdr* o);
bool instance_level_can_activate(ObjClass*, ObjHdr* o);
void obj_class_slot_28(ObjClass*, ObjHdr*);
void instance_set_dtor(ObjClass* c);
void instance_set_destroy_self(ObjClass* c);
void instance_set_push(ObjClass* c, ObjHdr* level);
ObjHdr* instance_set_pop(ObjClass* c);

// @gow2 0039d4a0 @gow2 0042a024 @gow2 0041e418 @gow2 0041b8c8 @gow2 0042dd14  GOW1 level_base_make_def 0x3503b4 (0x41b8c8, 0x42dd14: copies): 0x50 bytes, the level's class number (12 bits) at +0x4c
ObjHdr* level_base_make_def2(ObjClass*, void* level, const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    const u16 cls = *reinterpret_cast<const be<u16>*>(static_cast<const u8*>(level) + 2);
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
    std::strcpy(reinterpret_cast<char*>(o + 0xd), static_cast<const char*>(level) + 8);
    o[0x13] = u32(cls & 0xfff);
    return reinterpret_cast<ObjHdr*>(o);
}

// @gow2 00422bec  the same without the class number (+0x4c stays 0): the lights' levels
ObjHdr* level_base_make_def0_2(ObjClass* c, void* level, const ObjDef* def) {
    auto* o = reinterpret_cast<be<u32>*>(level_base_make_def2(c, level, def));
    o[0x13] = 0u;
    return reinterpret_cast<ObjHdr*>(o);
}

ObjHdr* instance_level_alloc2(ObjClass*, const ObjDef* def);   // 0x41ef20 (instance_level2.cpp)
bool instance_level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def);   // 0x256728
void instance_level_def_swap(ObjDef* def);   // 0x2520d4 (src/engine/engine/class_set.cpp)

// @gow2 00252ae4  GOW1 instance_level_make_def 0x15da94 with a 0x54-byte definition: +0x4c cleared, the word +0x30
// at +0x50
ObjHdr* instance_level_make_def2(ObjClass*, void* rec, ObjDef* def) {
    instance_level_def_swap(def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    auto* o = static_cast<be<u32>*>(mem::alloc(0x54));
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
    o[0x13] = 0u;
    o[0x14] = u32(d[0xc]);
    return reinterpret_cast<ObjHdr*>(o);
}

// class 1's levels (GOW2 0x515b10)
const ObjClassVt g_instance_level_vt2 = {
    instance_level_dtor, instance_level_destroy_self, obj_class_slot_2c, instance_level_update_all, obj_class_shutdown,
    obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(instance_level_make_def2),
    obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c,
    obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, instance_level_alloc2,
    reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28), level_server_free, instance_level_construct_obj2,
    reinterpret_cast<bool (*)(ObjClass*)>(instance_level_can_free), instance_level_can_deactivate,
    instance_level_can_activate, instance_level_find_existing,
};

// a level set's default level (0x3c bytes; world_class.cpp make_default_level)
ObjClass* make_default_level2(ObjClass* c, u32 id, const ObjClassVt* vt) {
    auto* w = reinterpret_cast<LevelSet*>(c);
    auto* l = static_cast<LevelClass*>(mem::alloc(0x3c));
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

// the level base's constructor (level_sets.cpp level_base_construct; inlined in each level's): d is a level
// definition (id, _04, _08, max_active, _10, _14, _18)
void level_base_construct2(LevelClass* l, const be<u32>* d) {
    l->hdr.state = kObjStateNew;
    l->hdr.id = (u32(d[0]) & 0x0fffffff) | 0x40000000;
    l->hdr.prev = nullptr;
    l->hdr.next = nullptr;
    l->hdr.guard = 0xdeadbeef;
    l->max_active = u32(d[3]);   // (0x511630, then 0x5115b8)
    l->_1c = u32(d[2]);
    l->_20 = -1;
    l->active_tail = nullptr;
    l->active = nullptr;
    l->active_count = 0;
    l->hdr.guard = u32(d[4]);   // (0x511540)
    l->_34 = u32(d[6]);
    l->_38 = u32(d[5]);
    l->hdr.state = u16(l->hdr.state) & ~kObjStateNew;
}

// GOW2's tables of levels on the level base: GOW1's with the base's update/make_def/slot_38/construct replaced by
// GOW2's (0x39d4a0, 0x39d61c, 0x39ee10)
#define GOWC_LEVEL_VT2(dtor, destroy, update_all, alloc, can_deactivate, can_activate, find)                           {dtor, destroy, obj_class_slot_2c, update_all, obj_class_shutdown, obj_class_create, obj_class_activate,           obj_class_update, obj_class_deactivate, obj_class_destroy, GOWC_LEVEL_MAKE_DEF2, obj_class_slot_2c,                        obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40,                     obj_class_slot_44, obj_class_slot_48, alloc, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),      level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free), can_deactivate,       can_activate, find}

// @gow2 0041e2d4  (GOW1 world_class.cpp's instance_set_make_default) slot 0x58: the instances' default level
ObjClass* instance_set_make_default2(ObjClass* c) { return make_default_level2(c, 0x40010001, &g_instance_level_vt2); }

// class 3's levels (GOW2 0x515010; GOW1 g_class3_level_vt 0x4d4308)
ObjHdr* level_base_find_existing(ObjClass*, const ObjDef* def);
bool level_base_can_free(ObjClass* c, ObjHdr* o);
bool level_base_can_deactivate(ObjClass* c, ObjHdr* o);
bool level_base_can_activate(ObjClass* c, ObjHdr* o);
const ObjClassVt g_class3_level_vt2 = {
    level_base_dtor, level_base_destroy_self, obj_class_slot_2c, level_base_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, GOWC_LEVEL_MAKE_DEF2, obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, class3_level_alloc2, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free),
    level_base_can_deactivate, level_base_can_activate, level_base_find_existing,
};

// @gow2 00410fb8  (GOW1 world_class.cpp's class3_make_default) slot 0x58: class 3's default level
ObjClass* class3_make_default2(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level2(c, (type << 16) | type | 0x40000000, &g_class3_level_vt2);
}

// class 3, the animation players' set (GOW2 0x514fa8; GOW1 g_class3_set_vt 0x4d42a0)
// (the GOW2 vtables' slots 0 / 1 are copies of set_dtor / set_destroy_self (class_set.cpp; the
// hfsm levels' 0x412518 / 0x4125bc: level_base_dtor / level_base_destroy_self), read from the vtables in the
// ELF: they were link stubs under GOW1 names)
void class3_update_all(ObjClass* c);
extern const ObjClassVt g_class3_set_vt2;
const ObjClassVt g_class3_set_vt2 = GOWC_LEVEL_SET_VT(set_dtor, set_destroy_self, class3_update_all, class3_make_default2);

// class 1, the instances' set (GOW2 0x515aa8; GOW1 0x4d4d10). push/pop/current/pick/slot_38 are GOW1's C++
// (only the byte-sized top differs: manual pairs)
const ObjClassVt g_instance_set_vt2 = {
    instance_set_dtor, instance_set_destroy_self, world_register, world_update_all, set_shutdown, set_create,
    set_activate, set_update, set_deactivate, set_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(set_slot_28),
    reinterpret_cast<void (*)(ObjClass*)>(set_slot_2c), world_pause_all, world_resume_all,
    reinterpret_cast<u32 (*)(ObjClass*)>(world_slot_38), obj_class_slot_3c, instance_set_push,
    reinterpret_cast<u32 (*)(ObjClass*)>(instance_set_pop), world_current,
    reinterpret_cast<ObjHdr* (*)(ObjClass*, const ObjDef*)>(world_pick), set_slot_50, set_free,
    reinterpret_cast<bool (*)(ObjClass*, ObjHdr*, const ObjDef*)>(instance_set_make_default2), nullptr, nullptr,
    nullptr, nullptr,
};

// class 20, the HFSMs (GOW1 class 23). Levels: GOW2 0x515220 (GOW1 g_hfsm_level_vt 0x4d4518)
bool hfsm_level_can_deactivate(ObjClass* c, ObjHdr* o);
// @gow2 0022f004  GOW1 c4_levels_update_all 0x15d0bc: each level's objects inside its parent, writing their
// packets into the video's small arena; GOW2's levels keep "has objects" at +0x2c and the parent at +0x44
// (GOW1 +0x70 / +0x88), and the arena push / pop are inlined with GOW2's byte count
void hfsm_levels_update_all2(ObjClass* c) {
    render::vif::push_arena(render::g_video.small_arena.get());
    levels_update_all(c, 0x2c, 0x44);
    render::vif::align16();
    render::vif::pop_arena();
}
const ObjClassVt g_hfsm_level_vt2 = {
    level_base_dtor, level_base_destroy_self, obj_class_slot_2c, hfsm_levels_update_all2, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, GOWC_LEVEL_MAKE_DEF2, obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, hfsm_level_alloc2, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free),
    hfsm_level_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// @gow2 0041215c  (GOW1 world_class.cpp's hfsm_make_default) slot 0x58: the HFSMs' default level
ObjClass* hfsm_make_default2(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level2(c, (type << 16) | type | 0x40000000, &g_hfsm_level_vt2);
}
// the set: GOW2 0x515348 (GOW1 g_hfsm_set_vt 0x4d4608)
const ObjClassVt g_hfsm_set_vt2 = GOWC_LEVEL_SET_VT(set_dtor, set_destroy_self, world_update_all, hfsm_make_default2);

// @gow2 0022e2b4 @gow2 0022ea38  (class 20 in 0x2b0dcc) the HFSMs' set: GOW1 world_class.cpp hfsm_set_construct 0x13c8c4. GOW2's
// default HFSM type is a static object in the behaviour setup registry (+4, its vtable set by a static
// initializer: src/gow2/game/behaviour_setup.cpp); the set only registers it
void hfsm_set_construct2(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    class_set_construct(w, def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    w->vt = &g_hfsm_set_vt2;   // (0x511688, then 0x515348)
    w->top = -1;
    w->_d0 = u32(d[6]);
    w->_cc = u32(d[5]);
    w->base_slot = 0;
    w->hdr.guard = u32(d[4]);
    child_slot_assign(0x14);
    behavior::register_type(reinterpret_cast<behavior::BehaviorType*>(g_006b9ad8 + 4));
}

void default_collision_level_set(ObjClass* l);   // src/engine/engine/gow2_bridge.cpp
ObjClass* levels_make_default2(ObjClass* c);      // coll_level.cpp
// class 16 (GOW1 17), the collision levels: GOW2 0x5153b0 (GOW1 g_levels_set_vt 0x4d46a8)
const ObjClassVt g_levels_set_vt2 = GOWC_LEVEL_SET_VT(set_dtor, set_destroy_self, world_update_all, levels_make_default2);

// @gow2 0022f960 @gow2 00230f2c  (class 16 in 0x2b0dcc) GOW1 level_sets.cpp levels_set_construct 0x13daa4 (child slot 0x10)
void levels_set_construct2(void* obj, const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(obj);
    class_set_construct(w, def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    w->vt = &g_levels_set_vt2;   // (0x511688, then 0x5153b0)
    w->top = -1;
    w->_d0 = u32(d[6]);
    w->_cc = u32(d[5]);
    w->base_slot = 0;
    w->hdr.guard = u32(d[4]);
    child_slot_assign(0x10);
    default_collision_level_set(nullptr);   // (0x6b9ce8)
}

// a level set's constructor part (world_class.cpp level_set_construct, inlined in each; the mid table 0x511688
// is stored first)
void level_set_construct2(LevelSet* w, const ObjDef* def, const ObjClassVt* vt) {
    class_set_construct(w, def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    w->vt = vt;
    w->top = -1;
    w->_d0 = u32(d[6]);
    w->_cc = u32(d[5]);
    w->base_slot = 0;
    w->hdr.guard = u32(d[4]);
}

void engine_empty_slot();
void obj_class_deactivate_pending(ObjClass* c);
bool c4_level_can_free(ObjClass* c, ObjHdr* o);
bool c4_level_can_deactivate2(ObjClass*, ObjHdr* o);   // 0x251c08 (c4_level2.cpp)
bool c4_level_can_activate2(ObjClass*, ObjHdr* o);   // 0x251fa8 (c4_level2.cpp)
ObjHdr* c20_server_make(ObjClass*, const ObjDef* def);                      // engine/c20_server.cpp
ObjHdr* c30_level_alloc2(ObjClass*, const ObjDef* def);                     // c30_level2.cpp
bool c30_level_construct_obj2(ObjClass* c, ObjHdr* o, const ObjDef* def);
void c30_set_update_all(ObjClass* c);   // 0x2d0d08 (src/engine/engine/class_updates.cpp)

// ---- class 4 (GOW1 4): set 0x515708, levels 0x515770
const ObjClassVt g_c4_level_vt2 = {
    level_base_dtor, level_base_destroy_self, reinterpret_cast<void (*)(ObjClass*)>(engine_empty_slot), c4_levels_update_all,
    obj_class_shutdown, obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate,
    obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def2), obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38,
    obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c4_level_alloc2,
    reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28), level_server_free, node_level_construct_obj2,
    reinterpret_cast<bool (*)(ObjClass*)>(c4_level_can_free), c4_level_can_deactivate2, c4_level_can_activate2,
    instance_level_find_existing,
};
// @gow2 0024fdb4  (GOW1 level_sets.cpp's c4_make_default)
ObjClass* c4_make_default2(ObjClass* c) { return make_default_level2(c, 0x40040004, &g_c4_level_vt2); }
// (GOW2's class 4 set uses the instances' set destructors, the same code as set_dtor / c4_set_destroy_self)
const ObjClassVt g_c4_set_vt2 = GOWC_LEVEL_SET_VT(instance_set_dtor, instance_set_destroy_self, world_update_all, c4_make_default2);
// @gow2 00250ae4 @gow2 0025011c  (class 4 in 0x2b0dcc) GOW1 level_sets.cpp c4_set_alloc (inlined in 0x1bbf84)
void c4_set_construct2(void* obj, const ObjDef* def) {
    level_set_construct2(static_cast<LevelSet*>(obj), def, &g_c4_set_vt2);
    child_slot_assign(4);
}

// ---- class 18 (GOW1 20): set 0x517628, levels 0x517690
const ObjClassVt g_c20_level_vt2 = {
    level_base_dtor, level_base_destroy_self, obj_class_slot_2c, obj_class_deactivate_pending, obj_class_shutdown,
    obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, GOWC_LEVEL_MAKE_DEF2,
    obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, c20_server_make, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free),
    level_base_can_deactivate, level_base_can_activate, level_base_find_existing,
};
// @gow2 002be01c  (GOW1 level_sets.cpp's c20_make_default)
ObjClass* c20_make_default2(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level2(c, (type << 16) | type | 0x40000000, &g_c20_level_vt2);
}
const ObjClassVt g_c20_set_vt2 = GOWC_LEVEL_SET_VT(set_dtor, set_destroy_self, world_update_all, c20_make_default2);
// @gow2 002be34c @gow2 002bdc18  (class 18 in 0x2b0dcc) GOW1 level_sets.cpp c20_set_construct 0x1d179c (child slot 0x12)
void c20_set_construct2(void* obj, const ObjDef* def) {
    level_set_construct2(static_cast<LevelSet*>(obj), def, &g_c20_set_vt2);
    child_slot_assign(0x12);
}

// ---- class 25 (GOW1 30): set 0x5178c8, levels 0x517930
const ObjClassVt g_c30_level_vt2 = {
    level_base_dtor, level_base_destroy_self, obj_class_slot_2c, c30_level_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def2), obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, c30_level_alloc2, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    level_server_free, c30_level_construct_obj2, reinterpret_cast<bool (*)(ObjClass*)>(c30_level_can_free),
    c30_level_can_deactivate, c30_level_can_activate, c30_level_find_existing,
};
// @gow2 002d029c  (GOW1 level_sets.cpp's c30_make_default)
ObjClass* c30_make_default2(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level2(c, (type << 16) | type | 0x40000000, &g_c30_level_vt2);
}
const ObjClassVt g_c30_set_vt2 = GOWC_LEVEL_SET_VT(set_dtor, set_destroy_self, c30_set_update_all, c30_make_default2);
// @gow2 002d0824 @gow2 002d0034  (class 25 in 0x2b0dcc) GOW1 level_sets.cpp c30_set_construct 0x1d6e78 (child slot 0x19)
void c30_set_construct2(void* obj, const ObjDef* def) {
    level_set_construct2(static_cast<LevelSet*>(obj), def, &g_c30_set_vt2);
    child_slot_assign(0x19);
}

// ---- class 7 (GOW1 7): set 0x517058, levels 0x5180c0; no child slot
ObjHdr* c4_server_make(ObjClass*, const ObjDef* def);
ObjHdr* camera_server_make2(ObjClass*, const ObjDef* def);   // camera_server2.cpp
const ObjClassVt g_c7_level_vt2 = GOWC_LEVEL_VT2(level_base_dtor, level_base_destroy_self, obj_class_deactivate_pending,
                                                 c4_server_make, level_base_can_deactivate, level_base_can_activate,
                                                 level_base_find_existing);
// @gow2 00428e98  (GOW1 level_sets.cpp's c7_make_default)
ObjClass* c7_make_default2(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level2(c, (type << 16) | type | 0x40000000, &g_c7_level_vt2);
}
// (slot 0: GOW2's copy of the set destructor is tagged on c4_set_destroy_self's line; the same set_dtor code)
const ObjClassVt g_c7_set_vt2 = GOWC_LEVEL_SET_VT(set_dtor, set_destroy_self, world_update_all, c7_make_default2);

// ---- class 9 (GOW1 9): set 0x511460, levels 0x5114c8
const ObjClassVt g_c9_level_vt2 = GOWC_LEVEL_VT2(level_base_dtor, level_base_destroy_self, obj_class_deactivate_pending,
                                                 camera_server_make2, level_base_can_deactivate, level_base_can_activate,
                                                 level_base_find_existing);
// @gow2 0039d6b0  (GOW1 level_sets.cpp's c9_make_default)
ObjClass* c9_make_default2(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level2(c, (type << 16) | type | 0x40000000, &g_c9_level_vt2);
}
const ObjClassVt g_c9_set_vt2 = GOWC_LEVEL_SET_VT(set_dtor, set_destroy_self, world_update_all, c9_make_default2);

// ---- class 6, the lights (GOW1 6): set 0x516ff0, levels 0x5164b8; no child slot
void lights_level_dtor(ObjClass* c);
void lights_level_destroy_self(ObjClass* c);
bool lights_level_can_deactivate(ObjClass* c, ObjHdr* o);
bool lights_level_can_activate(ObjClass* c, ObjHdr* o);
void lights_set_destroy_self(ObjClass* c);
void lights_default_level_set(ObjClass* l);   // src/engine/engine/gow2_bridge.cpp
const ObjClassVt g_lights_level_vt2 = {
    lights_level_dtor, lights_level_destroy_self, obj_class_slot_2c, obj_class_deactivate_pending, obj_class_shutdown,
    obj_class_create, obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def0_2),
    obj_class_slot_2c, obj_class_pause_all, obj_class_resume_all, level_base_slot_38, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, lights_server_make2, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    level_server_free, level_base_construct_obj, reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free),
    lights_level_can_deactivate, lights_level_can_activate, level_base_find_existing,
};
// @gow2 0027dfc8 @gow2 0027de94  GOW1 level_sets.cpp lights_level_construct 0x188cd4 with this game's table (GOW2 passes a
// fourth argument 0 to sphere_table_init, which takes three)
void lights_level_construct2(LevelClass* l, const be<u32>* d) {
    level_base_construct2(l, d);
    l->vt = &g_lights_level_vt2;
    auto* t = static_cast<SphereTable*>(mem::alloc(0xc));
    sphere_table_init(t, "Lights", 200);
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(l) + 0x3c) = addr_of(t);
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(l) + 0x40) = 1;   // dirty
}
// @gow2 00428dac  GOW1 lights_make_default 0x3908b0: the default level, kept in 0x7f2e38
ObjClass* lights_make_default2(ObjClass* c) {
    auto* w = reinterpret_cast<LevelSet*>(c);
    const u32 type = obj_type(c->hdr.id);
    const be<u32> d[7] = {(type << 16) | type, 0u, u32(c->_1c), u32(c->max_active), 0u, u32(w->_cc), u32(w->_d0)};
    auto* l = static_cast<LevelClass*>(mem::alloc(0x78));
    lights_level_construct2(l, d);
    lights_default_level_set(l);
    return l;
}
const ObjClassVt g_lights_set_vt2 = GOWC_LEVEL_SET_VT(set_dtor, lights_set_destroy_self, world_update_all, lights_make_default2);

// the set constructors inlined in class_manager_alloc2 (0x2b0dcc): cases 6, 7 and 9
ObjHdr* lights_set_alloc2(const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(mem::alloc(sizeof(LevelSet)));
    level_set_construct2(w, def, &g_lights_set_vt2);
    return &w->hdr;
}
ObjHdr* c7_set_alloc2(const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(mem::alloc(sizeof(LevelSet)));
    level_set_construct2(w, def, &g_c7_set_vt2);
    return &w->hdr;
}
ObjHdr* c9_set_alloc2(const ObjDef* def) {
    auto* w = static_cast<LevelSet*>(mem::alloc(sizeof(LevelSet)));
    level_set_construct2(w, def, &g_c9_set_vt2);
    child_slot_assign(9);
    return &w->hdr;
}

// ---- class 8 (GOW1 8): set 0x516788, levels 0x516698
void c8_level_update_all(ObjClass* c);   // GOW2 0x281950 (material_pages.cpp)
void c8_set_update_all(ObjClass* set);   // GOW2 0x424420 (src/engine/engine/material_pages.cpp)
void gs_copies_init2();                  // src/gow2/render/gs_state.cpp
const ObjClassVt g_c8_level_vt2 = GOWC_LEVEL_VT2(level_base_dtor, level_base_destroy_self, c8_level_update_all,
                                                 c8_server_make, level_base_can_deactivate, level_base_can_activate,
                                                 level_base_find_existing);
// @gow2 00423da0  (GOW1 level_sets.cpp's c8_make_default)
ObjClass* c8_make_default2(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level2(c, (type << 16) | type | 0x40000000, &g_c8_level_vt2);
}
// GOWC_LEVEL_SET_VT with GOW2's slot 0x3c
// @gow2 00423d54  class 8 set slot 0x3c: a jump to the page layout (0x280ea4, GOW1 material_pages_layout 0x18b9a0), run
// once a level's records are in (GOW1 lays the pages out from update_all when dirty)
void c8_set_layout2(ObjClass* set) { material_pages_layout(set); }

const ObjClassVt g_c8_set_vt2 = {set_dtor, set_destroy_self, world_register, c8_set_update_all, set_shutdown,
    set_create, set_activate, set_update, set_deactivate, set_destroy,
    reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(set_slot_28), reinterpret_cast<void (*)(ObjClass*)>(set_slot_2c),
    world_pause_all, world_resume_all, reinterpret_cast<u32 (*)(ObjClass*)>(world_slot_38), c8_set_layout2,
    levelset_push, reinterpret_cast<u32 (*)(ObjClass*)>(levelset_pop), world_current,
    reinterpret_cast<ObjHdr* (*)(ObjClass*, const ObjDef*)>(world_pick), set_slot_50, set_free,
    reinterpret_cast<bool (*)(ObjClass*, ObjHdr*, const ObjDef*)>(c8_make_default2), nullptr, nullptr, nullptr, nullptr};
// @gow2 002829d4 @gow2 00282518  (class 8 in 0x2b0dcc) GOW1 level_sets.cpp c8_set_construct 0x18d4fc: the GS state templates,
// 0x110 + 0x110 full and 0x20 + 0x20 bare copies (GOW1: 0x80 of each), then the first flip (0x2802ec)
void c8_set_construct2(void* obj, const ObjDef* def) {
    level_set_construct2(static_cast<LevelSet*>(obj), def, &g_c8_set_vt2);
    gs_copies_init2();
}

void child_slots_reset();   // src/engine/engine/gow2_bridge.cpp

// @gow2 002530f4 @gow2 00252328  (case 1) the instances' set: GOW1 world_class.cpp instance_set_construct 0x15e034 with GOW2's
// 0x11c-byte InstanceSet (a byte at +0x118 set to -1 around the slot reset, nothing stored at +0xd8) and
// 0x22 child-list slots instead of 0x40
void instance_set_construct2(void* obj, const ObjDef* def) {
    auto* w = static_cast<InstanceSet*>(obj);
    class_set_construct(w, def);
    auto* d = reinterpret_cast<const be<u32>*>(def);
    w->top = -1;   // (the mid table 0x515de0 is stored first)
    w->_d0 = u32(d[6]);
    w->base_slot = 0;
    w->_cc = u32(d[5]);
    w->hdr.guard = u32(d[4]);
    w->vt = &g_instance_set_vt2;
    w->_118 = -1;
    child_slots_reset();   // (0x22 slots in GOW2, 0x40 in GOW1)
    child_slot_assign(1);
    w->_118 = -1;
}

// ---- class 12, the textures (GOW1 12): set 0x516358, levels 0x5162e0; no child slot
const ObjClassVt g_c12_level_vt2 = GOWC_LEVEL_VT2(level_base_dtor, level_base_destroy_self, obj_class_deactivate_pending,
                                                  render::texture_server_make, render::texture_level_can_deactivate2, level_base_can_activate,
                                                  level_base_find_existing);
// @gow2 004224a0  (GOW1 level_sets.cpp's c12_make_default)
ObjClass* c12_make_default2(ObjClass* c) {
    const u32 type = obj_type(c->hdr.id);
    return make_default_level2(c, (type << 16) | type | 0x40000000, &g_c12_level_vt2);
}
static ObjClassVt c12_set_vt2_make() {
    ObjClassVt v = GOWC_LEVEL_SET_VT(set_dtor, set_destroy_self, world_update_all, c12_make_default2);
    v.slot_3c = render::c12_set_textures_relayout2;
    return v;
}
const ObjClassVt g_c12_set_vt2 = c12_set_vt2_make();

// @gow2 0027bc48 @gow2 0027bf70  (class 12 in 0x2b0dcc) GOW1 level_sets.cpp c12_set_construct 0x186888 over GOW2's GS memory
// layout (gs_layout.h GsVram): the table kinds by bpp, the layout, the two slot pools, the block tables
void c12_set_construct2(void* obj, const ObjDef* def) {
    level_set_construct2(static_cast<LevelSet*>(obj), def, &g_c12_set_vt2);
    render::g_gs_vram.kind_of_bpp[4] = 0;
    render::g_gs_vram.kind_of_bpp[8] = 1;
    render::g_gs_vram.kind_of_bpp[16] = 2;
    render::g_gs_vram.kind_of_bpp[32] = 3;
    render::g_gs_vram.kind_of_bpp[24] = 3;
    render::gs_layout_init();
    render::g_gs_vram.slot_pool = addr_of(mem::pool_create(mem::heap_current(), 0xc, 100, 0x14, 8));
    render::g_gs_vram.pool_pool = addr_of(mem::pool_create(mem::heap_current(), 0x94, 0x28, 10, 8));
    for (int i = 0; i < 0x40; ++i) {
        render::g_gs_vram.table_pools[i] = 0u;
        render::g_gs_vram.table_users[i] = 0u;
    }
    render::g_gs_vram.heap = addr_of(mem::heap_current());
    render::gs_block_tables_init();
    render::g_gs_vram.ring_start = 0;
    render::g_gs_vram.ring_oldest = 0;
    render::g_gs_vram.ring_newest = 0;
}

}  // namespace gowc::engine
