// SuperMedo God of War Collection PC - decompiled GOW1: class sets and level sets (world_class.cpp), shared
// with the managers built on them (level_sets.cpp). See world_class.cpp.
#pragma once
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gowc/game.h"

namespace gowc::engine {

// a bank of sub-managers: their headers (ObjClass+4)
struct Bank {
    bep<bep<ObjHdr>> items;   // 0x00
    be<u32> count;            // 0x04
    be<u32> cap;              // 0x08
};

struct ClassSet {
    bep<const ObjClassVt> vt;   // 0x00
    ObjHdr hdr;                 // 0x04
    be<u32> max_active;         // 0x18 slots per bank
    be<u32> _1c;                // 0x1c
    be<s32> _20;                // 0x20
    bep<Bank> banks;            // 0x24
    bep<void> _28;              // 0x28 16 words
    be<u32> _2c, _30;           // 0x2c, 0x30 16, 16
    bep<be<u32>> free_slots;    // 0x34 slots to reuse
    be<u32> free_used;          // 0x38
    be<u32> free_count;         // 0x3c
    be<u32> bank_count;         // 0x40
    be<u32> bank;               // 0x44 the bank in use
};
GOWC_SIZE(ClassSet, 0x48);

// a class set whose sub-managers are levels (mid tables 0x4d66d0 and 0x4d5048, the same code twice)
struct LevelSet : ClassSet {
    bep<ObjClass> levels[32];   // 0x48 the levels being loaded
#if GOWC_GAME == 1
    be<s32> top;                // 0xc8
#else
    s8 top;                     // 0xc8 (GOW2: a byte, lbz + extsb)
    u8 _c9[3];
#endif
    be<u32> _cc;                // 0xcc
    be<u32> _d0;                // 0xd0
    be<u32> base_slot;          // 0xd4 the default level's slot
};
GOWC_SIZE(LevelSet, 0xd8);

struct World : LevelSet {
    bep<mem::Pool> pool;        // 0xd8
    be<u32> _dc;                // 0xdc
};
GOWC_SIZE(World, 0xe0);

// class 1, the instances
struct InstanceSet : LevelSet {
#if GOWC_GAME == 1
    be<u32> _d8;                // 0xd8
#else
    u8 _d8[0x40];               // 0xd8 (GOW2; the constructor leaves it as it is)
    s8 _118;                    // 0x118 (GOW2) -1
    u8 _119[3];
#endif
};
GOWC_SIZE(InstanceSet, GOWC_PICK(0xdc, 0x11c));

// the default level (vtable 0x4d6eb8): a plain manager
struct LevelClass : ObjClass {
    be<u32> world; // 0x30 the level set it serves (world_register)
    be<u32> _34;   // 0x34
    be<u32> _38;   // 0x38
    be<u32> _3c;   // 0x3c
};
GOWC_SIZE(LevelClass, 0x40);
ObjClass* level_class_first(LevelClass* l);   // 0x1cf33c its objects (levels), the cursor in _3c
ObjClass* level_class_next(LevelClass* l);    // 0x1cf1bc

// a ring of 12-byte nodes (mem::g_heaps.pool_12): a level's objects of other classes, told when it is
// entered (slot 0x40) or left (0x44); a ring's head is only its next/prev
struct LevelLinkRing {
    bep<LevelLinkRing> next, prev;
    bep<ObjClass> object;   // its header is at +4
};

// the definition of a level-base level (0x4c bytes: level_base_make_def, level_base_slot_38)
struct LevelObjDef {
    be<u32> id;            // 0x00 class | (type | 0x8000) << 16: negative, a class definition
    bep<void> deps;        // 0x04 ring of {next, prev, ObjDef*}: the objects it brings (or null)
    be<u32> _08;           // 0x08 the new level's _1c
    be<u32> max_active;    // 0x0c
    be<u32> _10;           // 0x10
    be<u32> unshared;      // 0x14 0: find_existing hands out the level already made from it
    bep<ObjHdr> level;     // 0x18 the level made from it
    char parent[0x18];     // 0x1c the parent level's name: '*' the current one, empty none
    char name[0x18];       // 0x34
#if GOWC_GAME == 2
    be<u32> cls;           // 0x4c (GOW2) the level's class number (12 bits; 0 from slot 0x38)
#endif
};
GOWC_SIZE(LevelObjDef, GOWC_PICK(0x4c, 0x50));

// a level-base level (an object of a level-base default level and a manager of its own objects; class 3's
// are 0x118 bytes, 0x37f8d4)
struct LevelObj : ObjClass {
    be<u32> refs;                  // 0x30 definitions using it (find_existing +1, can_free -1)
    be<u32> active_refs;           // 0x34 activations (can_activate +1, can_deactivate -1)
    bep<LevelObjDef> def;          // 0x38
    bep<LevelLinkRing> ring_next;  // 0x3c ring head: the objects it brought, and its sub-levels
    bep<LevelLinkRing> ring_prev;  // 0x40
    bep<ObjClass> parent;          // 0x44 the world's level when it was made
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(LevelObj, parent, 0x44);
#pragma clang diagnostic pop

// the world, class 27 (0x6d003c is g_006cffd0[27], not a global of its own)
inline ObjClass* world_class() { return g_006cffd0[GOWC_PICK(27, 0x16)]; }   // the world (WadServer)

ClassSet* set(ObjClass* c);
LevelSet* lset(ObjClass* c);
ObjClass* sub_of_hdr(ObjHdr* h);
// each level's objects, inside that level; level_update_all = the default level's (src/engine/engine/levels_update.cpp)
void levels_update_all(ObjClass* c, u32 has_off, u32 parent_off);
void level_update_all(ObjClass* c);
void instance_level_update_all(ObjClass* c);   // (0x70, 0x88)
void level_base_update_all(ObjClass* c);       // (0x2c, 0x44)
void c30_level_update_all(ObjClass* c);        // (0x60, 0x78)
void c4_levels_update_all(ObjClass* c);        // (0x70, 0x88) in the video's small arena
// class 3's and class 15's update_all (src/engine/engine/class_updates.cpp)
void class3_update_all(ObjClass* c);
void c0f_set_update_all(ObjClass* c);
ObjHdr* hdr_of_sub(ObjClass* c);
ObjClass* sub_at(ClassSet* s, u32 slot);
World* world(ObjClass* c);
Bank& cur_bank(ClassSet* s);
ObjClass* sub_for(ObjClass* c, ObjHdr* o);   // an object's sub-manager (slot 0x50)
ObjClass* base_level(ObjClass* c);          // a level set's default level
void set_free_tables(ClassSet* s);
void set_destroy_self(ObjClass* c);
void set_register(ObjClass* c);
void set_update_all(ObjClass*);
void world_dtor(ObjClass* c);
void world_destroy_self(ObjClass* c);
ObjClass* world_make_default(ObjClass* c);   // slot 0x58: the default level
void level_register(ObjClass*);
extern const ObjClassVt g_default_level_vt;   // the default level (GOW1 0x4d6eb8, world_class.cpp)
#if GOWC_GAME == 2
extern const ObjClassVt g_default_level_vt2;  // (GOW2 0x5174c0, src/gow2/engine/class_manager.cpp)
#endif

// the class set (0x4d1830)
void set_dtor(ObjClass* c);
void set_shutdown(ObjClass* c);
ObjHdr* set_create(ObjClass* c, const ObjDef* def);
bool set_activate(ObjClass* c, ObjHdr* o);
void set_update(ObjClass* c, ObjHdr* o);
bool set_deactivate(ObjClass* c, ObjHdr* o);
void set_destroy(ObjClass* c, ObjHdr* o);
ObjHdr* set_slot_28(ObjClass* c, void* rec, const ObjDef* def);
void set_slot_2c(ObjClass* c, void* rec, const ObjDef* def);
void* set_slot_50(ObjClass* c, ObjHdr* o);
void set_free(ObjClass*, ObjHdr*);
void class_set_construct(void* obj, const ObjDef* def);

// the level set (mid tables 0x4d66d0, 0x4d5048, 0x4d17c8)
void world_register(ObjClass* c);
void world_update_all(ObjClass* c);
ObjHdr* instance_level_find_existing(ObjClass* c, const ObjDef* def);
ObjHdr* find_loaded_level(const ObjDef* def, u32 refs_off);    // class_set.cpp
ObjHdr* level_find_existing(ObjClass*, const ObjDef* def);       // class_set.cpp (0x390954)
void world_pause_all(ObjClass* c);
void world_resume_all(ObjClass* c);
u32 world_slot_38(ObjClass* c, ObjHdr* o);
void levelset_push(ObjClass* c, ObjHdr* level);
ObjHdr* levelset_pop(ObjClass* c);
u32 world_current(ObjClass* c);
u32 world_pick(ObjClass* c, const ObjDef* def);
void level_set_construct(LevelSet* w, const ObjDef* def, const ObjClassVt* vt);
void child_slot_assign(u32 cls);

// the level base (0x4d1680) and default levels
void level_base_dtor(ObjClass* c);
void level_base_destroy_self(ObjClass* c);
void level_base_register(ObjClass*);
void level_base_update_all(ObjClass* c);
ObjHdr* level_base_find_existing(ObjClass*, const ObjDef* def);
// (size: 0x3c, or more for levels with fields of their own)
ObjClass* make_default_level(ObjClass* c, u32 id, const ObjClassVt* vt, u32 size = 0x3c);
void level_server_free(ObjClass* c, ObjHdr* o);   // pooled_server.cpp
ObjHdr* level_base_make_def(ObjClass* c, void* level, const ObjDef* def);   // 0x3503b4 (slot 0x28)
u32 level_base_slot_38(ObjClass* c);                                      // 0x35051c a class definition
bool level_base_construct_obj(ObjClass* c, ObjHdr* o, const ObjDef* def);  // 0x351a28
bool level_base_can_free(ObjClass* c, ObjHdr* o);                          // 0x3512c0 (slot 0x5c)
bool level_base_can_deactivate(ObjClass* c, ObjHdr* o);                    // 0x35166c
bool level_base_can_activate(ObjClass* c, ObjHdr* o);                      // 0x351570

// a level set's table: its own destructors, frame, default level; the rest shared
#define GOWC_LEVEL_SET_VT(dtor, destroy, update_all, make_default)                                            {dtor, destroy, world_register, update_all, set_shutdown, set_create, set_activate, set_update,             set_deactivate, set_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(set_slot_28),                 reinterpret_cast<void (*)(ObjClass*)>(set_slot_2c), world_pause_all, world_resume_all,                    reinterpret_cast<u32 (*)(ObjClass*)>(world_slot_38), obj_class_slot_3c, levelset_push,                   reinterpret_cast<u32 (*)(ObjClass*)>(levelset_pop), world_current,                                       reinterpret_cast<ObjHdr* (*)(ObjClass*, const ObjDef*)>(world_pick), set_slot_50, set_free,               reinterpret_cast<bool (*)(ObjClass*, ObjHdr*, const ObjDef*)>(make_default), nullptr, nullptr,            nullptr, nullptr}

// the render sets' base (0x4d5480): slots 0x5c/0x60 (called with the set only) are the render frame's
// begin/end, handed to the default level (render_level_frame_begin / _end)
void render_set_frame_begin(ObjClass* c);   // 0x38946c
void render_set_frame_end(ObjClass* c);     // 0x38955c
// the render server's frame calls a render set's begin/end through those slots
inline void render_set_call_frame_begin(ObjClass* c) { reinterpret_cast<void (*)(ObjClass*)>(c->vt->can_free)(c); }
inline void render_set_call_frame_end(ObjClass* c) { reinterpret_cast<void (*)(ObjClass*)>(c->vt->can_deactivate)(c); }
// a render level's frame begin/end: each live member server's slot 0x6c / 0x70 (dying ones deactivate)
void render_level_frame_begin(ObjClass* level);   // 0x18780c
void render_level_frame_end(ObjClass* level);     // 0x1878f4
void render_level_update_all(ObjClass* level);    // 0x187aa0

// the render levels' member servers (the class 33 server 0x4d56c0 and its derived tables): two slots more
struct RenderServerVt : ObjClassVt {
    void (*frame_begin)(ObjClass* self);   // 0x6c
    void (*frame_end)(ObjClass* self);     // 0x70
};
#define GOWC_RENDER_SET_VT(dtor, destroy, update_all, make_default)                                            {dtor, destroy, world_register, update_all, set_shutdown, set_create, set_activate, set_update,             set_deactivate, set_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(set_slot_28),                 reinterpret_cast<void (*)(ObjClass*)>(set_slot_2c), world_pause_all, world_resume_all,                    reinterpret_cast<u32 (*)(ObjClass*)>(world_slot_38), obj_class_slot_3c, levelset_push,                   reinterpret_cast<u32 (*)(ObjClass*)>(levelset_pop), world_current,                                       reinterpret_cast<ObjHdr* (*)(ObjClass*, const ObjDef*)>(world_pick), set_slot_50, set_free,               reinterpret_cast<bool (*)(ObjClass*, ObjHdr*, const ObjDef*)>(make_default), reinterpret_cast<bool (*)(ObjClass*)>(render_set_frame_begin),                 reinterpret_cast<bool (*)(ObjClass*, ObjHdr*)>(render_set_frame_end), nullptr, nullptr}

// the sound state's 16 (a, b) pairs: those whose bit is set in mask set (a: 0x400 = none)
void sound_pairs_set(u32 mask, u32 a, u32 b);   // 0x1ae7c0 level_sets.cpp

// the default level's collision pairs collide (level_sets.cpp)
void level_collide_pairs(ObjClass* level);   // 0x13e4e8
// the level's collision objects at a point (g_coll_query / g_coll_hit as for the shapes)
s32 level_hit_point(ObjClass* level, Vec4 p);   // 0x13f940
// the render frame's passes over the default level's always-listed shapes (CollShapeVt 0x4c..0x58)
void level_view_begin(ObjClass* level);                          // 0x13d6dc
void level_view_pass(ObjClass* level, u32 view_bits);            // 0x13d768
void level_view_no_camera(ObjClass* level, u32 view_bits);       // 0x13d804
void level_view_at(ObjClass* level, Vec4 eye, u32 view_bits);    // 0x13d8a0

// 0x6a20e8: the model pass state (class 15's update_all resets it; its sphere tree build leaves the last
// part's sphere in it)
struct ModelDrawRec;
struct ModelPass {
    be<u32> _00;              // 0x00 0 at each pass (then the scratch is moved on for each skinned part)
    bep<ModelDrawRec> rec;    // 0x04 the draw record of the model being drawn (0: none made yet)
    be<u32> stream;           // 0x08 g_006d0a24 for parts that animate (flag 2 / definition +0x78), else 0
    bep<u8> scratch;          // 0x0c the scratch area (mem::g_mem.scratch)
#if GOWC_GAME == 2
    be<f32> scale;            // 0x10 (GOW2 keeps the scale before the sphere)
    be<f32> sphere[4];        // 0x14
#else
    be<f32> sphere[4];        // 0x10 the part's sphere in the world: x, y, z, r
    be<f32> scale;            // 0x20 the part joint's scale (length of its first row)
#endif
    be<f32> depth;            // 0x24 the model's depth in view times the focal scale (0: fixed LOD)
    be<u32> _28;              // 0x28 0 at each model
};
GOWC_SIZE(ModelPass, 0x2c);
GOWC_OFFSET(ModelPass, scale, GOWC_PICK(0x20, 0x10));
extern ModelPass g_model_pass;   // 0x6a20e8

}  // namespace gowc::engine
