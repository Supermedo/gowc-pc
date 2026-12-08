// SuperMedo God of War Collection PC - decompiled GOW2: the behaviour (HFSM) types' tables and class 0x14's
// (GOW1 23's) level records, the HFSM definitions (GOW1: src/gow1/core/behavior_types.cpp,
// src/gow1/game/hfsm_record.cpp). GOW2's behaviour type table has no destructor slots: +0 create, +4 name,
// +8 data size, +0xc how many dyna descriptors its behaviours use, +0x10 the name hash of one of them. A definition
// reserves one element of each of those for the current heap.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "gow1/core/behavior_types.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/statics.h"
#include "gow1/mem/heap.h"
#include "gow2/engine/dyna_desc.h"

extern "C" {
extern gowc::u8 g_006b9ad8[0x20c];   // the behaviour setup registry: +8 count, +0xc entries (behaviour_setup.cpp)
}

namespace gowc::game {
void* player_create2(behavior::BehaviorType*);   // 0xfa6e8 (player2.cpp)
void* save_point_create2(behavior::BehaviorType*);   // 0xfb4f8 (save_point2.cpp)
void* beam_totter_create2(behavior::BehaviorType*);   // 0xf7b6c (behaviour_creators_b179.cpp)
void* pegasus_create2(behavior::BehaviorType*);   // 0xf9b48 (behaviour_creators_b179.cpp)
void* arrow_emitter_create2(behavior::BehaviorType*);   // 0xf7860 (behaviour_creators_b179.cpp)
void* hero_break_create2(behavior::BehaviorType*);   // 0xf8ea0 (behaviour_creators_b179.cpp)
void* pegasus_enemy_create2(behavior::BehaviorType*);   // 0xfa03c (pegasus_enemy_create_b180.cpp)
}

namespace gowc::engine {
void* io_csm_create2(behavior::BehaviorType*);   // 0xf9324 (chest2.cpp)
void* breakable_create2(behavior::BehaviorType*);   // 0xf8054 (breakable2.cpp)
void* io_misc_create2(behavior::BehaviorType*);   // 0xfac50 (io_misc2.cpp)
void* io_tandf_create2(behavior::BehaviorType*);   // 0xf97f0 (io_tandf2.cpp)
void* reactive_create2(behavior::BehaviorType*);   // 0xfafa8 (reactive2.cpp)
void* enemy1_create2(behavior::BehaviorType*);   // 0xf83dc (enemy1_2.cpp)
void* default_hfsm_create(behavior::BehaviorType*);   // 0x41210c (src/gow1/engine/default_hfsm_b.cpp)
}

namespace gowc::behavior {

struct BehaviorTypeVt2 {
    void* (*create)(BehaviorType* self);         // 0x00
    const char* (*name)(BehaviorType* self);     // 0x04
    u32 (*data_size)(BehaviorType* self);        // 0x08 bytes of per-instance data
    u32 (*dyna_count)(BehaviorType* self);       // 0x0c
    u32 (*dyna)(BehaviorType* self, s32 i);      // 0x10 a dyna descriptor's name hash
};

// (external: unit_inits.cpp / behaviour_setup.cpp set them on the type objects)
extern const BehaviorTypeVt2 g_default_hfsm_type_vt2;
extern const BehaviorTypeVt2 g_save_point_type_vt2;
extern const BehaviorTypeVt2 g_reactive_type_vt2;
extern const BehaviorTypeVt2 g_io_misc_type_vt2;
extern const BehaviorTypeVt2 g_player_type_vt2;
extern const BehaviorTypeVt2 g_pegasus_enemy_type_vt2;
extern const BehaviorTypeVt2 g_pegasus_type_vt2;
extern const BehaviorTypeVt2 g_io_tand_f_type_vt2;
extern const BehaviorTypeVt2 g_io_csm_type_vt2;
extern const BehaviorTypeVt2 g_hero_break_type_vt2;
extern const BehaviorTypeVt2 g_enemy1_type_vt2;
extern const BehaviorTypeVt2 g_breakable_type_vt2;
extern const BehaviorTypeVt2 g_balance_geom_type_vt2;
extern const BehaviorTypeVt2 g_arrow_emitter_type_vt2;

namespace {
const BehaviorTypeVt2* vt2(BehaviorType* t) { return reinterpret_cast<const BehaviorTypeVt2*>(t->vt.get()); }
}  // namespace

// "DefaultHFSM" (the setup registry's +4, table 00515310)
// @gow2 004120ec  (GOW1 default_hfsm_name)
const char* default_hfsm_type_name(BehaviorType*) { return "DefaultHFSM"; }
// @gow2 004120f4 @gow2 004120fc  (GOW1 default_hfsm_data_size) the data size and the dyna count
u32 default_hfsm_type_zero(BehaviorType*) { return 0; }
// @gow2 00412104  (the same code)
u32 default_hfsm_type_dyna(BehaviorType*, s32) { return 0; }
const BehaviorTypeVt2 g_default_hfsm_type_vt2 = {engine::default_hfsm_create, default_hfsm_type_name,
                                                 default_hfsm_type_zero, default_hfsm_type_zero,
                                                 default_hfsm_type_dyna};   // table 0x00515310

// "SavePoint" (type object g_0058cd08, table 00512a00)
// (0x000fb370: its code is tagged with another function)
const char* save_point_type_name(BehaviorType*) { return "SavePoint"; }
// (0x003b404c: its code is tagged with another function)
u32 save_point_type_data_size(BehaviorType*) { return 4; }
// (0x000fb378: its code is tagged with another function)
u32 save_point_type_dyna_count(BehaviorType*) { return 1; }
// @gow2 000fb380
u32 save_point_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmSavePoint"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_save_point_type_vt2 = {game::save_point_create2, save_point_type_name, save_point_type_data_size, save_point_type_dyna_count,
                                         save_point_type_dyna};   // table 0x00512a00

// "Reactive" (type object g_0058ccf0, table 00512968)
// @gow2 000fae20  the type's name (a TOC string)
const char* reactive_type_name(BehaviorType*) { return "Reactive"; }
// (0x003b31a0: its code is tagged with another function)
u32 reactive_type_data_size(BehaviorType*) { return 0x18; }
// (0x000fae28: its code is tagged with another function)
u32 reactive_type_dyna_count(BehaviorType*) { return 1; }
// @gow2 000fae30
u32 reactive_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmReactive"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_reactive_type_vt2 = {engine::reactive_create2, reactive_type_name, reactive_type_data_size, reactive_type_dyna_count,
                                         reactive_type_dyna};   // table 0x00512968

// "IO_Misc" (type object g_0058ccd8, table 005128e0)
// @gow2 000fa954  the type's name (a TOC string)
const char* io_misc_type_name(BehaviorType*) { return "IO_Misc"; }
// (0x003b2978: its code is tagged with another function)
u32 io_misc_type_data_size(BehaviorType*) { return 8; }
// (0x000fa95c: its code is tagged with another function)
u32 io_misc_type_dyna_count(BehaviorType*) { return 3; }
// @gow2 000fa964
u32 io_misc_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmIO_Misc", "tHandleSystem", "goIO"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_io_misc_type_vt2 = {engine::io_misc_create2, io_misc_type_name, io_misc_type_data_size, io_misc_type_dyna_count,
                                         io_misc_type_dyna};   // table 0x005128e0

// "Player" (type object g_0058ccc0, table 00512858)
// @gow2 000fa560  the type's name (a TOC string)
const char* player_type_name(BehaviorType*) { return "Player"; }
// (0x003b1ae4: its code is tagged with another function)
u32 player_type_data_size(BehaviorType*) { return 0; }
// (0x000fa568: its code is tagged with another function)
u32 player_type_dyna_count(BehaviorType*) { return 1; }
// @gow2 000fa570
u32 player_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmPlayer"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_player_type_vt2 = {game::player_create2, player_type_name, player_type_data_size, player_type_dyna_count,
                                         player_type_dyna};   // table 0x00512858

// "PegasusEnemy" (type object g_0058cca8, table 00512780)
// @gow2 000f9eb4  the type's name (a TOC string)
const char* pegasus_enemy_type_name(BehaviorType*) { return "PegasusEnemy"; }
// (0x003af814: its code is tagged with another function)
u32 pegasus_enemy_type_data_size(BehaviorType*) { return 0x18; }
// (0x000f9ebc: its code is tagged with another function)
u32 pegasus_enemy_type_dyna_count(BehaviorType*) { return 1; }
// @gow2 000f9ec4
u32 pegasus_enemy_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmPegasusEnemy"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_pegasus_enemy_type_vt2 = {game::pegasus_enemy_create2, pegasus_enemy_type_name, pegasus_enemy_type_data_size, pegasus_enemy_type_dyna_count,
                                         pegasus_enemy_type_dyna};   // table 0x00512780

// "Pegasus" (type object g_0058cc90, table 00512718)
// @gow2 000f99c0  the type's name (a TOC string)
const char* pegasus_type_name(BehaviorType*) { return "Pegasus"; }
// (0x003aed60: its code is tagged with another function)
u32 pegasus_type_data_size(BehaviorType*) { return 0x1c; }
// (0x000f99c8: its code is tagged with another function)
u32 pegasus_type_dyna_count(BehaviorType*) { return 1; }
// @gow2 000f99d0
u32 pegasus_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmPegasus"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_pegasus_type_vt2 = {game::pegasus_create2, pegasus_type_name, pegasus_type_data_size, pegasus_type_dyna_count,
                                         pegasus_type_dyna};   // table 0x00512718

// "IO_TandF" (type object g_0058cc78, table 00512690)
// @gow2 000f94f4  the type's name (a TOC string)
const char* io_tand_f_type_name(BehaviorType*) { return "IO_TandF"; }
// (0x003ae590: its code is tagged with another function)
u32 io_tand_f_type_data_size(BehaviorType*) { return 8; }
// (0x000f94fc: its code is tagged with another function)
u32 io_tand_f_type_dyna_count(BehaviorType*) { return 3; }
// @gow2 000f9504
u32 io_tand_f_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmIO_TandF", "tHandleSystem", "goIO_TandF"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_io_tand_f_type_vt2 = {engine::io_tandf_create2, io_tand_f_type_name, io_tand_f_type_data_size, io_tand_f_type_dyna_count,
                                         io_tand_f_type_dyna};   // table 0x00512690

// "IO_CSM" (type object g_0058cc60, table 00512608)
// @gow2 000f9028  the type's name (a TOC string)
const char* io_csm_type_name(BehaviorType*) { return "IO_CSM"; }
// (0x003add68: its code is tagged with another function)
u32 io_csm_type_data_size(BehaviorType*) { return 8; }
// (0x000f9030: its code is tagged with another function)
u32 io_csm_type_dyna_count(BehaviorType*) { return 3; }
// @gow2 000f9038
u32 io_csm_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmIO_CSM", "tHandleSystem", "goIO_CSM"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_io_csm_type_vt2 = {engine::io_csm_create2, io_csm_type_name, io_csm_type_data_size, io_csm_type_dyna_count,
                                         io_csm_type_dyna};   // table 0x00512608

// "HeroBreak" (type object g_0058cc48, table 005125a0)
// @gow2 000f8d0c  the type's name (a TOC string)
const char* hero_break_type_name(BehaviorType*) { return "HeroBreak"; }
// (0x003ad700: its code is tagged with another function)
u32 hero_break_type_data_size(BehaviorType*) { return 0; }
// (0x000f8d14: its code is tagged with another function)
u32 hero_break_type_dyna_count(BehaviorType*) { return 1; }
// @gow2 000f8d28
u32 hero_break_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmHeroBreak"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_hero_break_type_vt2 = {game::hero_break_create2, hero_break_type_name, hero_break_type_data_size, hero_break_type_dyna_count,
                                         hero_break_type_dyna};   // table 0x005125a0

// "Enemy1" (type object g_0058cc30, table 00512428)
// @gow2 000f8254  the type's name (a TOC string)
const char* enemy1_type_name(BehaviorType*) { return "Enemy1"; }
// (0x003a8d28: its code is tagged with another function)
u32 enemy1_type_data_size(BehaviorType*) { return 0x1c; }
// (0x000f825c: its code is tagged with another function)
u32 enemy1_type_dyna_count(BehaviorType*) { return 1; }
// @gow2 000f8264
u32 enemy1_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmEnemy1"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_enemy1_type_vt2 = {engine::enemy1_create2, enemy1_type_name, enemy1_type_data_size, enemy1_type_dyna_count,
                                         enemy1_type_dyna};   // table 0x00512428

// "Breakable" (type object g_0058cc18, table 00512390)
// (0x000f7ec0: its code is tagged with another function)
const char* breakable_type_name(BehaviorType*) { return "Breakable"; }
// (0x003a8248: its code is tagged with another function)
u32 breakable_type_data_size(BehaviorType*) { return 4; }
// (0x000f7ec8: its code is tagged with another function)
u32 breakable_type_dyna_count(BehaviorType*) { return 1; }
// @gow2 000f7edc
u32 breakable_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmBreakable"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_breakable_type_vt2 = {engine::breakable_create2, breakable_type_name, breakable_type_data_size, breakable_type_dyna_count,
                                         breakable_type_dyna};   // table 0x00512390

// "BalanceGeom" (type object g_0058cc00, table 00512338)
// (0x000f79e4: its code is tagged with another function)
const char* balance_geom_type_name(BehaviorType*) { return "BalanceGeom"; }
// (0x003a75c8: its code is tagged with another function)
u32 balance_geom_type_data_size(BehaviorType*) { return 0xc; }
// (0x000f79ec: its code is tagged with another function)
u32 balance_geom_type_dyna_count(BehaviorType*) { return 1; }
// @gow2 000f79f4
u32 balance_geom_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmBalanceGeom"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_balance_geom_type_vt2 = {game::beam_totter_create2, balance_geom_type_name, balance_geom_type_data_size, balance_geom_type_dyna_count,
                                         balance_geom_type_dyna};   // table 0x00512338

// "ArrowEmitter" (type object g_0058cbe8, table 005122a8)
// @gow2 000f76cc  the type's name (a TOC string)
const char* arrow_emitter_type_name(BehaviorType*) { return "ArrowEmitter"; }
// (0x003a7378: its code is tagged with another function)
u32 arrow_emitter_type_data_size(BehaviorType*) { return 4; }
// (0x000f76d4: its code is tagged with another function)
u32 arrow_emitter_type_dyna_count(BehaviorType*) { return 1; }
// @gow2 000f76e8
u32 arrow_emitter_type_dyna(BehaviorType*, s32 i) {
    const char* names[] = {"hfsmArrowEmitter"};
    return engine::name_hash(names[i], 0);
}
const BehaviorTypeVt2 g_arrow_emitter_type_vt2 = {game::arrow_emitter_create2, arrow_emitter_type_name, arrow_emitter_type_data_size, arrow_emitter_type_dyna_count,
                                         arrow_emitter_type_dyna};   // table 0x005122a8

// @gow2 0025bb28  (GOW1 create 0x165d18's place; GOW2's types make their object with slot 0) a behaviour object of
// registry type `index`
void* create2(int index) {
    BehaviorType* t = g_registry.types[index];
    return vt2(t)->create(t);
}

// @gow2 0025bad4  (GOW1 name 0x165c70's place: slot 1) the name of registry type `index`
const char* name2(int index) {
    BehaviorType* t = g_registry.types[index];
    return vt2(t)->name(t);
}

// @gow2 0025bb7c  GOW1 find 0x165e00: the registry index of a behaviour type by name (15 characters), -1 if none
// @lib gow2 00372d28 strncmp
int find2(const char* type_name) {
    for (int i = 0; i < u8(g_registry.count); ++i) {
        BehaviorType* t = g_registry.types[i];
        if (std::strncmp(type_name, vt2(t)->name(t), 15) == 0) return i;
    }
    return -1;
}

}  // namespace gowc::behavior

namespace gowc::engine {

using behavior::BehaviorType;

// @gow2 0022e174  GOW1 hfsm_apply_setup 0x13bc8c: the setup registered under the name runs on the data
void hfsm_apply_setup2(const char* name, void* data) {
    const u32 h = name_hash(name, 0);
    const s32 n = s32(u32(*reinterpret_cast<be<u32>*>(g_006b9ad8 + 8)));
    if (n < 1) return;
    auto* e = reinterpret_cast<game::BehaviourSetupEntry*>(g_006b9ad8 + 0xc);
    for (s32 i = 0; i < n; ++i) {
        if (u32(e[i].name_hash) == h) {
            e[i].setup.get()(addr_of(data));
            return;
        }
    }
}

// @gow2 0022de08 @gow2 0022d6e8  GOW1 hfsm_def_construct 0x13af1c: the type by name ("DefaultHFSM" when unknown); a known type
// reserves its dyna descriptors on the current heap; the data copied from +0x20 and set up by name
void hfsm_def_construct2(HfsmDef* o, u8* p) {
    o->id = *reinterpret_cast<be<u32>*>(p);
    const s8 type = s8(behavior::find2(reinterpret_cast<char*>(p + 4)));
    o->type = type;
    u32 size;
    if (type == -1) {
        const int d = behavior::find2("DefaultHFSM");
        o->type = s8(d);
        BehaviorType* t = behavior::g_registry.types[d];
        size = behavior::vt2(t)->data_size(t);   // (GOW2 calls the shared create 0x25ba80: its slot +8 is the size)
    } else {
        BehaviorType* t = behavior::g_registry.types[type];
        const u32 n = behavior::vt2(t)->dyna_count(t);
        size = behavior::vt2(t)->data_size(t);
        for (u32 i = 0; i < n; ++i) dyna_reserve(behavior::vt2(t)->dyna(t, s32(i)), addr_of(mem::heap_current()), 1);
    }
    o->kind = 1;
    if (size == 0) {
        o->data = nullptr;
    } else {
        u8* data = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 8));
        o->data = data;
        std::memcpy(data, p + 0x20, size);
        hfsm_apply_setup2(reinterpret_cast<char*>(p + 4), o->data.get());
    }
    o->flags = *reinterpret_cast<be<u16>*>(p + 0x1c);
    o->owned = 0;
    if (std::getenv("GOWC_HFSMLOG")) {   // (PC test aid) each HFSM record: its name, id, type, data words
        const u8* d = o->data.get();
        std::fprintf(stderr, "hfsmdef %.16s id %u -> type %d %s flags %x data", reinterpret_cast<const char*>(p + 4), u32(o->id), s32(o->type),
                     behavior::name2(o->type), u32(u16(o->flags)));
        for (u32 i = 0; d && i < 16 && i + 4 <= size; i += 4) std::fprintf(stderr, " %08x", u32(*reinterpret_cast<const be<u32>*>(d + i)));
        std::fprintf(stderr, "\n");
    }
}

// @gow2 0022e5a0  slot 0x28 of class 0x14's levels (GOW1 hfsm_record_load 0x13be40)
ObjHdr* hfsm_record_load2(ObjClass*, void*, void* payload) {
    auto* p = static_cast<u8*>(payload);
    std::swap(p[0x1c], p[0x1d]);   // hfsm_swap_flags 0x22cd4c (src/gow1/game/hfsm_record.cpp, not built for gow2)
    auto* o = static_cast<HfsmDef*>(mem::alloc(sizeof(HfsmDef)));
    hfsm_def_construct2(o, p);
    return reinterpret_cast<ObjHdr*>(o);
}

}  // namespace gowc::engine

// ---- the behaviour setups (registered by name from the units' static initializers, src/gow2/game/unit_inits.cpp):
// each puts its type's data (the definition's copy of payload +0x20) in the PS3's byte order

namespace gowc::game {

namespace {
void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
}  // namespace

// @gow2 003b4024 @gow2 003a7350  SavePoint, ArrowEmitter (GOW1 0x15d4bc's shape)
void word_setup2(u32 arg) { swap32(ptr<u8>(arg)); }
// @gow2 003a8220  Breakable (GOW1 breakable_setup 0x3626e4, the same code)
void breakable_setup2(u32 arg) { swap32(ptr<u8>(arg)); }

// @gow2 003b2928 @gow2 003ae540 @gow2 003add18  IO_Misc, IO_TandF, IO_CSM
void io_setup2(u32 arg) {
    u8* p = ptr<u8>(arg);
    swap32(p);
    swap32(p + 4);
}

// @gow2 003b3a18 @gow2 003b0114 @gow2 003af310 @gow2 003aa2fc  Reactive, PegasusEnemy, Pegasus, Enemy1
void actor_setup2(u32 arg) {
    u8* p = ptr<u8>(arg);
    swap32(p);
    swap16(p + 4);
    swap16(p + 6);
    swap32(p + 8);
    swap16(p + 0xc);
    swap16(p + 0xe);
    swap32(p + 0x10);
    swap16(p + 0x14);
}

// @gow2 003a773c  BalanceGeom: three floats
void balance_geom_setup2(u32 arg) {
    u8* p = ptr<u8>(arg);
    swap32(p);
    swap32(p + 4);
    swap32(p + 8);
}

}  // namespace gowc::game
