// SuperMedo God of War Collection PC - decompiled GOW2: the static initializers of the game-side units (code below
// 0x150000) that are not GOW1 code: their __static_initialization_and_destruction_0(initialize, priority) and the
// .ctors / .dtors wrappers. Most units only register things at start-up: a "dyna" data descriptor for their
// per-instance data (src/gow2/engine/dyna_desc.h), a behaviour setup (HFSM types), or a script type; the rest give
// a few globals their first values. The globals get proper types when their units are decompiled; function
// pointers the units register stay fn_ placeholders until then.
//
// The second half of this file is written from the code by work/b67_gen.py (the regular units: descriptors,
// behaviour setups and script types, checked against the disassembly); the first half by hand.
#include "engine/game/watched_xform.h"
#include "gowc/types.h"
#include "engine/mem/heap.h"
#include "gow1/assets/asset_handle.h"
#include "gow1/core/behavior_types.h"
#include "gow1/core/trig.h"
#include "gow1/engine/rb_tree.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/script_registry.h"
#include "gow1/game/statics.h"
#include "gow2/engine/dyna_desc.h"

extern "C" {
// hand-written units
extern gowc::u8 g_0058de30[0x380];   // P? two record arrays (+0x30: 6 x 0x84, +0x328: 6 x 0x2c)
extern gowc::u8 g_0058dde0[4];
extern gowc::u8 g_0058dd34[0xa4];    // SC_Shield: a list (+0), its "SC_Shield" descriptor (+8), the search (+0x1c..)
extern gowc::u8 g_0058dd20[0x14];
extern gowc::u8 g_0058dc30[0xec];    // a table of floats (spline matrices) and tan(pi/8)
extern gowc::u8 g_0058dbb8[0x1e];    // a table of bytes
extern gowc::u8 g_0058dad8[0x54];    // 5 records of 0x10 at +4
extern gowc::u8 g_0058da88[0x50];
extern gowc::u8 g_00512b10[4];
extern gowc::u8 g_0058da4c[8];
extern gowc::u8 g_0058d7f4[0x244];   // 8 records of 0x48 at +0x24; a float at +0x240
extern gowc::u8 g_0056bc90[0x30];    // a constants block (+0x28 the float copied above)
extern gowc::u8 g_0058d7e0[0x14];    // two lists (+0, +0xc)
extern gowc::u8 g_0058d5e8[0x180];   // 4 records of 0x60
extern gowc::u8 g_0058cfc8[0x5f0];   // 20 records of 0x4c at +0x38
extern gowc::u8 g_0058c6d0[0x4e4];   // 2 records of 0x7c at +0x3ec, ten lists each
// (g_0058bb3c is game::g_combat_files, src/engine/game/watched_xform.cpp)
//    // tValidityDisk: descriptor (+0x14), an array of 0x79 pairs (+0x28)
extern gowc::u8 g_005786c4[0x144];   // 5 objects of 0x34 (+0x20), then pairs of words (+0x124 ..)
extern gowc::u8 g_00578808[4];       // the end of those pairs
extern gowc::u8 g_00577ea8[0x2c];    // the save manager
extern gowc::u8 g_0056c390[0x120];   // the save files (0x18 each)
extern gowc::u8 g_00543718[0x18];    // the save status (+0x14 the icon's size)
extern gowc::u8 g_00581920[4];       // the save data buffer
extern gowc::u8 g_00577c34[0x78];    // a buffer of 0x70, then its descriptor (+0x70)
extern gowc::u8 g_00577bb8[0x34];    // four asset handles (+4, 12 bytes each)
extern gowc::u8 g_006b8a08[0x20];    // the empty asset entry (the pointer at 0x56c650 holds it from the start)
extern gowc::u8 g_00577abc[8];
extern gowc::u8 g_0057796c[0x90];
extern gowc::u8 g_005774f0[0xc];
extern gowc::u8 g_cam_curve2[0x148];   // the follow mode's curve search state (follow_cam2.cpp)
extern gowc::u8 g_00576b08[0x160];   // three buffers (+0x10c, +0x130, +0x148) and a block (+0x124)
extern gowc::u8 g_00511420[8], g_00511438[8], g_00511448[8];   // the buffers' vtables: class, its base, the root
extern gowc::u8 g_005113e8[8], g_00511400[8], g_00511410[8];
extern gowc::u8 g_00576868[0x28c];   // the hero statics (32 slots of 0x14, a list at +0x280, the count +0x288)
extern gowc::u8 g_0057524c[0x5c];    // SCR_Entities: list heads and two vtable words
extern gowc::u8 g_005706cc[];
extern gowc::u8 g_005708f0[4], g_0057217c[4], g_005751c0[4], g_00575184[4];
extern gowc::u8 g_00511020[4], g_00511008[4], g_00510ff0[4], g_00510fd8[4], g_005112d0[4];
extern gowc::u8 g_00570330[0x250];   // the AI function table (35 x 0x10) and its four named values (+0x230)
}

namespace gowc::behavior {
// the behaviour types' tables (src/gow2/game/hfsm_types2.cpp)
struct BehaviorTypeVt2;
extern const BehaviorTypeVt2 g_save_point_type_vt2;   // 0x00512a00
extern const BehaviorTypeVt2 g_reactive_type_vt2;   // 0x00512968
extern const BehaviorTypeVt2 g_io_misc_type_vt2;   // 0x005128e0
extern const BehaviorTypeVt2 g_player_type_vt2;   // 0x00512858
extern const BehaviorTypeVt2 g_pegasus_enemy_type_vt2;   // 0x00512780
extern const BehaviorTypeVt2 g_pegasus_type_vt2;   // 0x00512718
extern const BehaviorTypeVt2 g_io_tand_f_type_vt2;   // 0x00512690
extern const BehaviorTypeVt2 g_io_csm_type_vt2;   // 0x00512608
extern const BehaviorTypeVt2 g_hero_break_type_vt2;   // 0x005125a0
extern const BehaviorTypeVt2 g_enemy1_type_vt2;   // 0x00512428
extern const BehaviorTypeVt2 g_breakable_type_vt2;   // 0x00512390
extern const BehaviorTypeVt2 g_balance_geom_type_vt2;   // 0x00512338
extern const BehaviorTypeVt2 g_arrow_emitter_type_vt2;   // 0x005122a8
}  // namespace gowc::behavior

namespace gowc::game {

void script_entities_setup();   // 0x39b59c (src/engine/game/script_entity_shared.cpp)

using gow2::addr;
using gow2::empty_list;
using gow2::real;
using gow2::word;

namespace {
u8& byte(u8* base, u32 off) { return base[off]; }
be<u16>& half(u8* base, u32 off) { return *reinterpret_cast<be<u16>*>(base + off); }
BehaviourSetupFn* setup_fn(void (*f)()) { return reinterpret_cast<BehaviourSetupFn*>(f); }
void (*script_factory(void (*f)()))() { return f; }
}  // namespace

// @gow2 003b5a40  SCR_GrapplePoint's factory: with flag 0x10, its words 0x00..0x2c and 0x48..0x4c byte-swapped.
// Checked against the asm.
void scr_grapple_point_setup2(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0, 12);
    engine::script_data_swap(data, 0x48, 2);
}

// @gow2 003b6458  SCR_RopeSkinned's factory: with flag 0x10, its words 0x18..0x34 byte-swapped. Checked against the asm.
void scr_rope_skinned_setup2(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0x18, 8);
}

// @gow2 003b61f0  SCR_Pendulum's factory: with flag 0x10, its words 0x00..0x18 byte-swapped. Checked against the asm.
void scr_pendulum_setup2(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0, 7);
}

// @gow2 003b4200  SCR_AirCurrent's factory: with flag 0x10, its words 0x00..0x14 byte-swapped. Checked against the asm.
void scr_air_current_setup2(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0, 6);
}

}  // namespace gowc::game

namespace gowc::gow2 {
void pool12_list_free(u8* head) {
    const u32 self = addr(head);
    for (u32 n = word(head, 0); n != self;) {
        const u32 next = *ptr<be<u32>>(n);
        mem::pool_free(mem::g_heaps.pool_12.get(), ptr<void>(n));
        n = next;
    }
}
}  // namespace gowc::gow2

namespace gowc::game {

using engine::dyna_desc_free;
using engine::dyna_desc_init;

// ---------------------------------------------------------------------------------------------------------
// by hand

// two record arrays: the first word of each cleared
// @gow2 00142b38
static void records_00142b38(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    for (u32 i = 0; i < 6; ++i) word(g_0058de30, 0x30 + i * 0x84) = 0;
    for (u32 i = 0; i < 6; ++i) word(g_0058de30, 0x328 + i * 0x2c) = 0;
}
// @gow2 00142b94
void records_static_init_00142b94() { records_00142b38(1, 0xffff); }

// @gow2 0013fdfc
static void word_0013fdfc(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) word(g_0058dde0, 0) = 0;
}
// @gow2 0013fe24
void word_static_init_0013fe24() { word_0013fdfc(1, 0xffff); }

// SC_Shield: an empty list and the "SC_Shield" descriptor
// @gow2 00136bc4
static void shield_init_and_destruction(int initialize, int priority) {
    u8* o = g_0058dd34;
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(o + 8, engine::name_hash("SC_Shield", 0), 0x12ac, 0x10);
        empty_list(o);
    } else if (initialize == 0 && priority == 0xffff) {
        gow2::pool12_list_free(o);
        empty_list(o);
        dyna_desc_free(o + 8);
    }
}
// @gow2 00136ce4
void shield_static_init() { shield_init_and_destruction(1, 0xffff); }
// @gow2 00136cd4
void shield_static_term() { shield_init_and_destruction(0, 0xffff); }

// @gow2 0012fe34
static void words_0012fe34(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    for (u32 off = 0; off <= 0x10; off += 4) word(g_0058dd20, off) = 0;
}
// @gow2 0012fe6c
void words_static_init_0012fe6c() { words_0012fe34(1, 0xffff); }

// a table of floats (cubic spline basis matrices, it seems) and tan(pi/8)
// @gow2 00121f28
static void spline_table_00121f28(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    static const struct { u16 off; f32 v; } k[] = {
        {0x00, 0}, {0x08, 2}, {0x0c, -2}, {0x10, 1}, {0x14, 1}, {0x18, -3}, {0x1c, 3}, {0x20, -2}, {0x24, -1},
        {0x28, 0}, {0x2c, 0}, {0x30, 1}, {0x34, 0}, {0x38, 1}, {0x3c, 0}, {0x40, 0}, {0x44, 0}, {0x48, 0},
        {0x4c, 0}, {0x50, 0}, {0x54, 0}, {0x58, 6}, {0x5c, -6}, {0x60, 3}, {0x64, 3}, {0x68, -6}, {0x6c, 6},
        {0x70, -4}, {0x74, -2}, {0x78, 0}, {0x7c, 0}, {0x80, 1}, {0x84, 0}, {0x88, 0}, {0x8c, 0}, {0x90, 0},
        {0x94, 0}, {0x98, 0}, {0x9c, 0}, {0xa0, 0}, {0xa4, 0}, {0xa8, 12}, {0xac, -12}, {0xb0, 6}, {0xb4, 6},
        {0xb8, -6}, {0xbc, 6}, {0xc0, -4}, {0xc4, -2}, {0xc8, 0}, {0xcc, 0}, {0xd0, 0}, {0xd4, 0}, {0xd8, 0},
        {0xdc, 1}, {0xe0, 0}, {0xe4, 0},
    };
    for (const auto& e : k) real(g_0058dc30, e.off) = e.v;   // (the zeros are word stores of 0)
    const f32 a = 0.392699093f;   // pi/8, TOC 0x53c9b0
    const f32 c = math::sin_cos(a, 1);
    real(g_0058dc30, 0xe8) = math::sin_cos(a, 0) / c;
}
// @gow2 001220d8
void spline_table_static_init() { spline_table_00121f28(1, 0xffff); }

// a table of 30 bytes (indices, 0xff = none)
// @gow2 0011cd50
static void byte_table_0011cd50(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    static const u8 k[0x1e] = {4, 1, 0xff, 0xff, 0xff, 2, 1, 0xff, 0xff, 0xff, 2, 3, 0xff, 0xff, 0xff, 4,
                               3, 0xff, 0xff, 0xff, 4, 1, 2, 0xff, 0xff, 2, 1, 4, 0xff, 0xff};
    for (u32 i = 0; i < 0x1e; ++i) g_0058dbb8[i] = k[i];
}
// @gow2 0011cdf8
void byte_table_static_init() { byte_table_0011cd50(1, 0xffff); }

// five records of 0x10: words 0, 1 and 3 cleared
// @gow2 00115ec0
static void records_00115ec0(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    for (u32 i = 0; i < 5; ++i) {
        u8* r = g_0058dad8 + 4 + i * 0x10;
        word(r, 0xc) = 0;
        word(r, 0) = 0;
        word(r, 4) = 0;
    }
}
// @gow2 00115f08
void records_static_init_00115f08() { records_00115ec0(1, 0xffff); }

void link_drop_c7(u8* a, u8* b);                       // 0x114394 (vslots_c7.cpp)
u32 script_obj_remove_instance_c6(void*, const u8* o);  // 0x39bc64 (vslots_c6.cpp)
namespace {
using ListenerFn = void (*)();
// Native copies of two PS3 vtables that clip evaluators call (class3_eval_update2 tells its listener, +0x44, through
// slot 0 when the clip ends). The stubs g_00512b10 / g_005112d0 hold PS3 addresses and cannot be called (b183).
// the bound object's (0x58da88; GOW2 0x512b10): slot 0 0x114394
const ListenerFn k_bound_object_vt2[] = {reinterpret_cast<ListenerFn>(link_drop_c7)};
// the scripts' anim starter's (SCR_Entities +0x58, 0x5752a4; GOW2 0x5112d0): slot 0 0x39bc64
const ListenerFn k_entity_list_owner_vt2[] = {reinterpret_cast<ListenerFn>(script_obj_remove_instance_c6)};
}  // namespace

// an object at 0x58da88: its vtable, a flag byte (+0x4d) and a word (+0x14) cleared
// @gow2 001144c0
static void object_001144c0(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    byte(g_0058da88, 0x4d) = 0;
    word(g_0058da88, 0) = addr_of(k_bound_object_vt2);   // (the PS3 table 0x512b10, native: b183)
    word(g_0058da88, 0x14) = 0;
}
// @gow2 001144f4
void object_static_init_001144f4() { object_001144c0(1, 0xffff); }

// a list of 12-byte pool nodes
// @gow2 001124e8
static void list_001124e8(int initialize, int priority) {
    if (initialize == 1) {
        if (priority == 0xffff) empty_list(g_0058da4c);
    } else if (initialize == 0 && priority == 0xffff) {
        gow2::pool12_list_free(g_0058da4c);
        empty_list(g_0058da4c);
    }
}
// @gow2 001125d8
void list_static_init_001125d8() { list_001124e8(1, 0xffff); }
// @gow2 001125c8
void list_static_term_001125c8() { list_001124e8(0, 0xffff); }

// eight records of 0x48 (first word cleared); +0x240 a float from the constants block (+0x28)
// @gow2 00110754
static void records_00110754(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    for (u32 i = 0; i < 8; ++i) word(g_0058d7f4, 0x24 + i * 0x48) = 0;
    real(g_0058d7f4, 0x240) = f32(real(g_0056bc90, 0x28));
}
// @gow2 0011079c
void records_static_init_0011079c() { records_00110754(1, 0xffff); }

// SCR_GrapplePoint: two lists of pool nodes (+0xc, +0) and the script type
// @gow2 0010f970
static void grapple_point_init_and_destruction(int initialize, int priority) {
    u8* a = g_0058d7e0 + 0xc;
    u8* b = g_0058d7e0;
    if (initialize == 1) {
        if (priority != 0xffff) return;
        empty_list(a);
        empty_list(b);
        engine::register_script_type("SCR_GrapplePoint", script_factory(reinterpret_cast<void (*)()>(scr_grapple_point_setup2)));
    } else if (initialize == 0 && priority == 0xffff) {
        gow2::pool12_list_free(a);
        empty_list(a);
        gow2::pool12_list_free(b);
        empty_list(b);
    }
}
// @gow2 0010fa98
void grapple_point_static_init() { grapple_point_init_and_destruction(1, 0xffff); }
// @gow2 0010fa88
void grapple_point_static_term() { grapple_point_init_and_destruction(0, 0xffff); }

// four records of 0x60: five 0xc-byte entries (+0x14) get their first word cleared, and words +0 / +0x50
// @gow2 0010a3ec
static void records_0010a3ec(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    for (u32 r = 0; r < 0x180; r += 0x60) {
        for (u32 i = 0; i < 5; ++i) word(g_0058d5e8, r + 0x14 + i * 0xc) = 0;
        word(g_0058d5e8, r) = 0;
        word(g_0058d5e8, r + 0x50) = 0;
    }
}
// @gow2 0010a448
void records_static_init_0010a448() { records_0010a3ec(1, 0xffff); }

// twenty records of 0x4c: the first word cleared
// @gow2 00108100
static void records_00108100(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    for (u32 i = 0; i < 0x14; ++i) word(g_0058cfc8, 0x38 + i * 0x4c) = 0;
}
// @gow2 0010813c
void records_static_init_0010813c() { records_00108100(1, 0xffff); }

// two records of 0x7c, each with ten empty lists (+0x20 .. +0x68)
// @gow2 000f416c
static void lists_000f416c(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    for (u32 r = 0x3ec; r != 0x4e4; r += 0x7c)
        for (u32 l = 0x20; l <= 0x68; l += 8) empty_list(g_0058c6d0 + r + l);
}
// @gow2 000f42c4
void lists_static_init_000f42c4() { lists_000f416c(1, 0xffff); }

// tValidityDisk: an array of 0x79 pairs on the heap (+0x28, count and capacity +0x2c / +0x30) and the
// descriptor (+0x14)
// @gow2 000f17b4
static void validity_disk_init_and_destruction(int initialize, int priority) {
    u8* o = reinterpret_cast<u8*>(&game::g_combat_files);
    if (initialize == 1) {
        if (priority != 0xffff) return;
        word(o, 0x28) = addr(mem::alloc(0x3c8));
        word(o, 0x2c) = 0x79;
        word(o, 0x30) = 0x79;
        dyna_desc_init(o + 0x14, engine::name_hash("tValidityDisk", 0), 0x78, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(o + 0x14);
        mem::free_checked(ptr<void>(word(o, 0x28)));
    }
}
// @gow2 000f18a4
void validity_disk_static_init() { validity_disk_init_and_destruction(1, 0xffff); }
// @gow2 000f1894
void validity_disk_static_term() { validity_disk_init_and_destruction(0, 0xffff); }

// an object of 0x34: no data, -1.0 at +0x24
// @gow2 002b4a24 @gow2 002b49f0
void object34_construct(u8* o) {
    word(o, 0x2c) = 0;
    word(o, 0x1c) = 0;
    word(o, 0) = 0;
    word(o, 0x30) = 0;
    word(o, 0x10) = 0;
    word(o, 0x14) = 0;
    word(o, 0x18) = 0;
    word(o, 0x28) = 0;
    real(o, 0x24) = -1.0f;   // TOC 0x53fcfc
}
// a pair of words cleared
// @gow2 00056770 @gow2 0005675c
void word_pair_clear(u8* p) {
    word(p, 4) = 0;
    word(p, 0) = 0;
}
// five objects of 0x34 (+0x20), then pairs of words up to 0x578808
// @gow2 000c9d38
static void objects_000c9d38(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    for (u32 off = 0x20; off != 0x124; off += 0x34) object34_construct(g_005786c4 + off);
    for (u8* p = g_005786c4 + 0x124; p < g_005786c4 + 0x144; p += 8) word_pair_clear(p);
}
// @gow2 000c9dd0
void objects_static_init_000c9dd0() { objects_000c9d38(1, 0xffff); }

// the save manager and the save files' buffers (GOW1: game/effects_misc.cpp save_files_static_init; GOW2 has
// twelve files of 0x18 bytes, ten of them on one buffer)
// @gow2 000bb918
static void save_files_init_and_destruction(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    u8* m = g_00577ea8;
    u8* f = g_0056c390;
    const u32 buffer = addr(g_00581920);
    byte(m, 0x28) = 0;
    word(f, 0x110) = u32(word(g_00543718, 0x14));   // the icon's size
    word(f, 0xdc) = buffer;
    word(m, 8) = 0;
    word(m, 0) = addr(f);
    word(m, 0xc) = 1;
    word(m, 4) = 0xc;
    word(m, 0x14) = 0xffffffff;
    for (u32 i = 0; i < 9; ++i) word(f, 4 + i * 0x18) = buffer;
    word(m, 0x1c) = 0;
    word(m, 0x20) = 0;
    word(m, 0x18) = 0;
    word(m, 0x10) = 0;
    // PC: the file table (0x56c390, a generated placeholder) holds the PS3 addresses of the names (0x4c2430 ..), of
    // MASTER.BIN's buffer (0x578268 = the manager + 0x3c0) and of ICON0.PNG's data (0x543730 = the status + 0x18);
    // they are pointed at the host copies here (the stance-table kind of fault)
    static const char k_names[12][12] = {"DATA00.BIN", "DATA01.BIN", "DATA02.BIN", "DATA03.BIN", "DATA04.BIN",
                                         "DATA05.BIN", "DATA06.BIN", "DATA07.BIN", "DATA08.BIN", "DATA09.BIN",
                                         "MASTER.BIN", "ICON0.PNG"};
    for (u32 i = 0; i < 12; ++i) word(f, i * 0x18) = addr(k_names[i]);
    word(f, 10 * 0x18 + 4) = addr(m) + 0x3c0;
    word(f, 11 * 0x18 + 4) = addr(g_00543718) + 0x18;
    word(m, 0x24) = 0;
}
// @gow2 000bb9b0
void save_files_static_init() { save_files_init_and_destruction(1, 0xffff); }

// a buffer object at 0x577c34 + 0x70: its data the 0x70 bytes before it, size 4, 0xff, not owned
// @gow2 000b45c0
static void buffer_000b45c0(int initialize, int priority) {
    u8* o = g_00577c34 + 0x70;
    if (initialize == 1) {
        if (priority != 0xffff) return;
        word(o, 0) = addr(g_00577c34);
        byte(o, 6) = 0;
        byte(o, 4) = 4;
        byte(o, 5) = 0xff;
        byte(o, 7) = 0;
    } else if (initialize == 0 && priority == 0xffff) {
        if (byte(o, 7) && word(o, 0)) mem::free_checked(ptr<void>(word(o, 0)));
    }
}
// @gow2 000b4680
void buffer_static_init_000b4680() { buffer_000b45c0(1, 0xffff); }
// @gow2 000b4670
void buffer_static_term_000b4670() { buffer_000b45c0(0, 0xffff); }

// four asset handles on the empty entry (each takes a reference)
static assets::AssetHandle* handle(u32 i) { return reinterpret_cast<assets::AssetHandle*>(g_00577bb8 + 4 + i * 0xc); }
// @gow2 000b3508
static void handles_000b3508(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        for (u32 i = 0; i < 4; ++i)
            assets::handle_init(handle(i), &assets::g_handle_base_vt, reinterpret_cast<assets::AssetEntry*>(g_006b8a08));
    } else if (initialize == 0 && priority == 0xffff) {
        for (s32 i = 3; i >= 0; --i) assets::handle_destruct(handle(u32(i)));   // (slot 0 of the base vtable)
    }
}
// @gow2 000b3690
void handles_static_init_000b3690() { handles_000b3508(1, 0xffff); }
// @gow2 000b3680  (the static term; GOW1's twin 0xd904c calls its own 0xd8fa4)
void handles_static_term_000b3680() { handles_000b3508(0, 0xffff); }

// a list of 12-byte pool nodes
// @gow2 00098f18
static void list_00098f18(int initialize, int priority) {
    if (initialize == 1) {
        if (priority == 0xffff) empty_list(g_00577abc);
    } else if (initialize == 0 && priority == 0xffff) {
        gow2::pool12_list_free(g_00577abc);
        empty_list(g_00577abc);
    }
}
// @gow2 00099008
void list_static_init_00099008() { list_00098f18(1, 0xffff); }
// @gow2 00098ff8
void list_static_term_00098ff8() { list_00098f18(0, 0xffff); }

// twelve (word, float) pairs: the word 0 (+0x88), the half +0x70 and the float +0x40 cleared; then eight more
// floats (+0) and halves (+0x20, +0x30)
// @gow2 00089f34 @gow2 00089eb8
void block_0057796c_construct(u8* o) {
    const f32 zero = 0.0f;   // TOC 0x53a758
    for (u32 i = 0; i < 0xc; ++i) {
        word(o, 0x88 + i * 4) = 0;
        half(o, 0x70 + i * 2) = 0;
        real(o, 0x40 + i * 4) = zero;
    }
    for (u32 i = 0; i < 8; ++i) {
        real(o, i * 4) = zero;
        half(o, 0x20 + i * 2) = 0;
        half(o, 0x30 + i * 2) = 0;
    }
}
// @gow2 0008cbdc
static void block_0008cbdc(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) block_0057796c_construct(g_0057796c);
}
// @gow2 0008cc00
void block_static_init_0008cc00() { block_0008cbdc(1, 0xffff); }

// an empty vector (first, last, end)
// @gow2 00060a3c @gow2 00060a28
void vector3_clear(u8* v) {
    word(v, 4) = 0;
    word(v, 0) = 0;
    word(v, 8) = 0;
}
// @gow2 00060a50
static void vector_00060a50(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) vector3_clear(g_005774f0);
}
// @gow2 00060a70
void vector_static_init_00060a70() { vector_00060a50(1, 0xffff); }

// five words cleared
// @gow2 0005af8c @gow2 0005afe0
void words5_clear(u8* p) {
    word(p, 0) = 0;
    word(p, 0x10) = 0;
    word(p, 0xc) = 0;
    word(p, 8) = 0;
    word(p, 4) = 0;
}
// @gow2 0005afb0
static void words_0005afb0(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) words5_clear(g_cam_curve2);
}
// @gow2 0005afd0
void words_static_init_0005afd0() { words_0005afb0(1, 0xffff); }

// a heap buffer object: vtable, begin 0 (+4), data (+8, from the object's heap: the heap current at its
// construction, or the root heap), heap (+0xc), capacity (+0x10), count 0 (+0x14)
static void heap_buffer_construct(u8* o, const u8* vt, u32 capacity, u32 bytes) {
    word(o, 0xc) = addr(mem::heap_current());
    word(o, 0) = addr(vt);
    word(o, 0x10) = capacity;
    word(o, 4) = 0;
    word(o, 8) = 0;
    mem::Heap* prev = mem::heap_current();
    void* data;
    if (!prev) {
        data = mem::alloc(bytes);
    } else {
        mem::Heap* h = ptr<mem::Heap>(word(o, 0xc));
        if (!h) h = mem::g_root_heap.get();
        mem::heap_set_current(h);
        data = mem::alloc(bytes);
        mem::heap_set_current(prev);
    }
    word(o, 8) = addr(data);
    word(o, 0x14) = 0;
}
// three heap buffers (+0x148: 0x100 of 2 bytes; +0x130, +0x10c: 0x100 of 4 bytes) and a block of 0x400 pairs
// (+0x124)
// @gow2 00053914
static void buffers_00053914(int initialize, int priority) {
    u8* b = g_00576b08;
    if (initialize == 1) {
        if (priority != 0xffff) return;
        heap_buffer_construct(b + 0x148, g_005113e8, 0x100, 0x200);
        heap_buffer_construct(b + 0x130, g_00511420, 0x100, 0x400);
        heap_buffer_construct(b + 0x10c, g_00511420, 0x100, 0x400);
        word(b, 0x124) = addr(mem::alloc(0x2000));
        word(b, 0x128) = 0x400;
        word(b, 0x12c) = 0x400;
    } else if (initialize == 0 && priority == 0xffff) {
        mem::free_checked(ptr<void>(word(b, 0x124)));
        for (u32 off : {0x10cu, 0x130u}) {
            if (u32 d = word(b, off + 8)) {
                word(b, off) = addr(g_00511438);
                mem::free_checked(ptr<void>(d));
            }
            word(b, off) = addr(g_00511448);
        }
        word(b, 0x148) = addr(g_00511400);
        if (u32 d = word(b, 0x150)) mem::free_checked(ptr<void>(d));
        word(b, 0x148) = addr(g_00511410);
    }
}
// the path search's statics (0x576c10; src/engine/foe/enemy_path.cpp): the node pool word, then the buffers above
u8* path_search_statics2() { return g_00576b08 + 0x108; }
// @gow2 00053c58
void buffers_static_init_00053c58() { buffers_00053914(1, 0xffff); }
// @gow2 00053c48
void buffers_static_term_00053c48() { buffers_00053914(0, 0xffff); }

// the hero statics: every slot free (0x44ce4, the same code as GOW1's hero_reset_slots in game/hero_viewport.cpp;
// GOW2 keeps the count at +0x288 and the list at +0x280), the list empty
static u16 hero_reset_slots2() {
    for (u32 i = 0; i < 0x20; ++i) half(g_00576868, i * 0x14) = 0xffff;
    return 0;
}
// @gow2 00046c68
static void hero_init_and_destruction(int initialize, int priority) {
    u8* list = g_00576868 + 0x280;
    if (initialize == 1) {
        if (priority != 0xffff) return;
        half(g_00576868, 0x288) = hero_reset_slots2();
        empty_list(list);
    } else if (initialize == 0 && priority == 0xffff) {
        gow2::pool12_list_free(list);
        empty_list(list);
    }
}
// @gow2 00046d44
void hero_static_init() { hero_init_and_destruction(1, 0xffff); }
// @gow2 00046d34
void hero_static_term() { hero_init_and_destruction(0, 0xffff); }

}  // namespace gowc::game
namespace gowc::engine { struct ScriptVarTableVt; }
namespace gowc::game {
extern const engine::ScriptVarTableVt g_global_data_vt2, g_level_data_vt2, g_entity_vars_vt2, g_internal3_vars_vt2;   // script_vars.cpp

// SCR_Entities: its lists, four objects' vtables, and the script type
// @gow2 0001ad04
static void entities_init_and_destruction(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    u8* e = g_0057524c;
    for (u32 off : {0x14u, 0x38u, 0x40u, 0x0u, 0x48u, 0xcu, 0x50u}) empty_list(e + off);
    empty_list(g_005706cc);
    // the tables' vtables (GOW2 0x511020 / 0x511008 / 0x510ff0 / 0x510fd8; native ones, script_vars.cpp)
    word(g_005708f0, 0) = addr_of(&g_global_data_vt2);
    word(g_0057217c, 0) = addr_of(&g_level_data_vt2);
    word(g_005751c0, 0) = addr_of(&g_entity_vars_vt2);
    word(g_00575184, 0) = addr_of(&g_internal3_vars_vt2);
    empty_list(e + 0x28);
    empty_list(e + 0x30);
    word(e, 0x58) = addr_of(k_entity_list_owner_vt2);   // (the PS3 table 0x5112d0, native: b183)
    engine::register_script_type("SCR_Entities", script_factory(game::script_entities_setup));
}
// @gow2 0001ae58
void entities_static_init() { entities_init_and_destruction(1, 0xffff); }

}  // namespace gowc::game

// ---------------------------------------------------------------------------------------------------------
// written by work/b67_gen.py

extern "C" {
extern gowc::u8 g_005753e4[];
extern gowc::u8 g_00577504[];
extern gowc::u8 g_00577538[];
extern gowc::u8 g_0057755c[];
extern gowc::u8 g_0057757c[];
extern gowc::u8 g_00577590[];
extern gowc::u8 g_005775a4[];
extern gowc::u8 g_00577ac8[];
extern gowc::u8 g_00577adc[];
extern gowc::u8 g_00577af0[];
extern gowc::u8 g_00578680[];
extern gowc::u8 g_00578698[];
extern gowc::u8 g_005786b0[];
extern gowc::u8 g_0058b98c[];
extern gowc::u8 g_0058b9a0[];
extern gowc::u8 g_0058b9b4[];
extern gowc::u8 g_0058b9d0[];
extern gowc::u8 g_0058ba64[];
extern gowc::u8 g_0058ba78[];
extern gowc::u8 g_0058ba90[];
extern gowc::u8 g_0058baa4[];
extern gowc::u8 g_0058bab8[];
extern gowc::u8 g_0058bad0[];
extern gowc::u8 g_0058bae4[];
extern gowc::u8 g_0058baf8[];
extern gowc::u8 g_0058cbe8[];
extern gowc::u8 g_0058cc00[];
extern gowc::u8 g_0058cc18[];
extern gowc::u8 g_0058cc30[];
extern gowc::u8 g_0058cc48[];
extern gowc::u8 g_0058cc60[];
extern gowc::u8 g_0058cc78[];
extern gowc::u8 g_0058cc90[];
extern gowc::u8 g_0058cca8[];
extern gowc::u8 g_0058ccc0[];
extern gowc::u8 g_0058ccd8[];
extern gowc::u8 g_0058ccf0[];
extern gowc::u8 g_0058cd08[];
extern gowc::u8 g_0058cd7c[];
extern gowc::u8 g_0058cd9c[];
extern gowc::u8 g_0058cfb4[0x14];   // 5 words (hash, size, align, pools, reservations): the port's stub had 4, so the
                                    // reservations tree shared its word with the earth magic's trigger count (0x58cfc8)
extern gowc::u8 g_0058db84[];
extern gowc::u8 g_0058dc08[];
extern gowc::u8 g_0058dde4[];
extern gowc::u8 g_006ba030[];
}

namespace gowc::game {

void behaviour_setup_register(const char* name, BehaviourSetupFn* setup);   // 0x22e23c (behaviour_setup.cpp)
// the behaviour setups (src/gow2/game/hfsm_types2.cpp)
void actor_setup2(u32 arg);
void balance_geom_setup2(u32 arg);
void breakable_setup2(u32 arg);
void io_setup2(u32 arg);
void word_setup2(u32 arg);
using engine::dyna_desc_free;
using engine::dyna_desc_init;
using gow2::addr;
using gow2::word;

// @gow2 0023819c
static void fx_bone_data_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_006ba030, engine::name_hash("fxBoneData", 0), 0xa4, 0x4);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_006ba030);
    }
}
// @gow2 0023826c
void fx_bone_data_static_init() { fx_bone_data_init_and_destruction(1, 0xffff); }
// @gow2 0023825c
void fx_bone_data_static_term() { fx_bone_data_init_and_destruction(0, 0xffff); }

// @gow2 00141084
static void virtual_wind_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058dde4, engine::name_hash("SC_VirtualWind", 0), 0x24, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058dde4);
    }
}
// @gow2 00141154
void virtual_wind_static_init() { virtual_wind_init_and_destruction(1, 0xffff); }
// @gow2 00141144
void virtual_wind_static_term() { virtual_wind_init_and_destruction(0, 0xffff); }

// @gow2 0013149c
static void rope_skinned_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        engine::register_script_type("SCR_RopeSkinned", script_factory(reinterpret_cast<void (*)()>(scr_rope_skinned_setup2)));
    }
}
// @gow2 001314f0
void rope_skinned_static_init() { rope_skinned_init_and_destruction(1, 0xffff); }

// @gow2 0012c9d8
static void pendulum_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        engine::register_script_type("SCR_Pendulum", script_factory(reinterpret_cast<void (*)()>(scr_pendulum_setup2)));
    }
}
// @gow2 0012ca2c
void pendulum_static_init() { pendulum_init_and_destruction(1, 0xffff); }

// @gow2 0011e29c
static void modulate_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058dc08, engine::name_hash("SC_Modulate", 0), 0x4, 0x4);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058dc08);
    }
}
// @gow2 0011e36c
void modulate_static_init() { modulate_init_and_destruction(1, 0xffff); }
// @gow2 0011e35c
void modulate_static_term() { modulate_init_and_destruction(0, 0xffff); }

// @gow2 00118f88
static void medusa_eye_attack_data_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058db84, engine::name_hash("MedusaEyeAttackData", 0), 0x20, 0x4);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058db84);
    }
}
// @gow2 0011905c
void medusa_eye_attack_data_static_init() { medusa_eye_attack_data_init_and_destruction(1, 0xffff); }
// @gow2 0011904c
void medusa_eye_attack_data_static_term() { medusa_eye_attack_data_init_and_destruction(0, 0xffff); }

// @gow2 00104810
static void concussion_instance_data_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058cfb4, engine::name_hash("ConcussionInstanceData", 0), 0xc8, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cfb4);
    }
}
// @gow2 001048e0
void concussion_instance_data_static_init() { concussion_instance_data_init_and_destruction(1, 0xffff); }
// @gow2 001048d0
void concussion_instance_data_static_term() { concussion_instance_data_init_and_destruction(0, 0xffff); }

// @gow2 00101924
static void grow_char_instance_data_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058cd9c, engine::name_hash("GrowCharInstanceData", 0), 0x10, 0x4);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cd9c);
    }
}
// @gow2 001019f4
void grow_char_instance_data_static_init() { grow_char_instance_data_init_and_destruction(1, 0xffff); }
// @gow2 001019e4
void grow_char_instance_data_static_term() { grow_char_instance_data_init_and_destruction(0, 0xffff); }

// @gow2 000fe1a0
static void spart_array_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058cd7c, engine::name_hash("SPartArray", 0), 0xc04, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cd7c);
    }
}
// @gow2 000fe270
void spart_array_static_init() { spart_array_init_and_destruction(1, 0xffff); }
// @gow2 000fe260
void spart_array_static_term() { spart_array_init_and_destruction(0, 0xffff); }

// @gow2 000fb810
static void air_current_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        engine::register_script_type("SCR_AirCurrent", script_factory(reinterpret_cast<void (*)()>(scr_air_current_setup2)));
    }
}
// @gow2 000fb864
void air_current_static_init() { air_current_init_and_destruction(1, 0xffff); }

// @gow2 000fb6ac
static void save_point_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("SavePoint", &word_setup2);
        dyna_desc_init(g_0058cd08 + 0x4, engine::name_hash("hfsmSavePoint", 0), 0x1c, 0x10);
        word(g_0058cd08, 0) = addr(&behavior::g_save_point_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cd08 + 0x4);
    }
}
// @gow2 000fb798
void save_point_static_init() { save_point_init_and_destruction(1, 0xffff); }
// @gow2 000fb788
void save_point_static_term() { save_point_init_and_destruction(0, 0xffff); }

// @gow2 000fb268
static void reactive_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("Reactive", &actor_setup2);
        dyna_desc_init(g_0058ccf0 + 0x4, engine::name_hash("hfsmReactive", 0), 0x38, 0x10);
        word(g_0058ccf0, 0) = addr(&behavior::g_reactive_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058ccf0 + 0x4);
    }
}
// @gow2 000fb354
void reactive_static_init() { reactive_init_and_destruction(1, 0xffff); }
// @gow2 000fb344
void reactive_static_term() { reactive_init_and_destruction(0, 0xffff); }

// @gow2 000fad18
static void io_misc_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("IO_Misc", &io_setup2);
        dyna_desc_init(g_0058ccd8 + 0x4, engine::name_hash("hfsmIO_Misc", 0), 0x28, 0x10);
        word(g_0058ccd8, 0) = addr(&behavior::g_io_misc_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058ccd8 + 0x4);
    }
}
// @gow2 000fae04
void io_misc_static_init() { io_misc_init_and_destruction(1, 0xffff); }
// @gow2 000fadf4
void io_misc_static_term() { io_misc_init_and_destruction(0, 0xffff); }

// @gow2 000fa85c
static void player_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058ccc0 + 0x4, engine::name_hash("hfsmPlayer", 0), 0x1d0, 0x10);
        word(g_0058ccc0, 0) = addr(&behavior::g_player_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058ccc0 + 0x4);
    }
}
// @gow2 000fa938
void player_static_init() { player_init_and_destruction(1, 0xffff); }
// @gow2 000fa928
void player_static_term() { player_init_and_destruction(0, 0xffff); }

// @gow2 000fa1cc
static void pegasus_enemy_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("PegasusEnemy", &actor_setup2);
        dyna_desc_init(g_0058cca8 + 0x4, engine::name_hash("hfsmPegasusEnemy", 0), 0x658, 0x10);
        word(g_0058cca8, 0) = addr(&behavior::g_pegasus_enemy_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cca8 + 0x4);
    }
}
// @gow2 000fa2b8
void pegasus_enemy_static_init() { pegasus_enemy_init_and_destruction(1, 0xffff); }
// @gow2 000fa2a8
void pegasus_enemy_static_term() { pegasus_enemy_init_and_destruction(0, 0xffff); }

// @gow2 000f9bfc
static void pegasus_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("Pegasus", &actor_setup2);
        dyna_desc_init(g_0058cc90 + 0x4, engine::name_hash("hfsmPegasus", 0), 0x6e8, 0x10);
        word(g_0058cc90, 0) = addr(&behavior::g_pegasus_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cc90 + 0x4);
    }
}
// @gow2 000f9ce8
void pegasus_static_init() { pegasus_init_and_destruction(1, 0xffff); }
// @gow2 000f9cd8
void pegasus_static_term() { pegasus_init_and_destruction(0, 0xffff); }

// @gow2 000f98b8
static void io_tand_f_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("IO_TandF", &io_setup2);
        dyna_desc_init(g_0058cc78 + 0x4, engine::name_hash("hfsmIO_TandF", 0), 0x28, 0x10);
        word(g_0058cc78, 0) = addr(&behavior::g_io_tand_f_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cc78 + 0x4);
    }
}
// @gow2 000f99a4
void io_tand_f_static_init() { io_tand_f_init_and_destruction(1, 0xffff); }
// @gow2 000f9994
void io_tand_f_static_term() { io_tand_f_init_and_destruction(0, 0xffff); }

// @gow2 000f93ec
static void io_csm_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("IO_CSM", &io_setup2);
        dyna_desc_init(g_0058cc60 + 0x4, engine::name_hash("hfsmIO_CSM", 0), 0x28, 0x10);
        word(g_0058cc60, 0) = addr(&behavior::g_io_csm_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cc60 + 0x4);
    }
}
// @gow2 000f94d8
void io_csm_static_init() { io_csm_init_and_destruction(1, 0xffff); }
// @gow2 000f94c8
void io_csm_static_term() { io_csm_init_and_destruction(0, 0xffff); }

// @gow2 000f8f30
static void hero_break_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058cc48 + 0x4, engine::name_hash("hfsmHeroBreak", 0), 0x1c, 0x10);
        word(g_0058cc48, 0) = addr(&behavior::g_hero_break_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cc48 + 0x4);
    }
}
// @gow2 000f900c
void hero_break_static_init() { hero_break_init_and_destruction(1, 0xffff); }
// @gow2 000f8ffc
void hero_break_static_term() { hero_break_init_and_destruction(0, 0xffff); }

// @gow2 000f8678
static void enemy1_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("Enemy1", &actor_setup2);
        dyna_desc_init(g_0058cc30 + 0x4, engine::name_hash("hfsmEnemy1", 0), 0x15c, 0x10);
        word(g_0058cc30, 0) = addr(&behavior::g_enemy1_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cc30 + 0x4);
    }
}
// @gow2 000f8764
void enemy1_static_init() { enemy1_init_and_destruction(1, 0xffff); }
// @gow2 000f8754
void enemy1_static_term() { enemy1_init_and_destruction(0, 0xffff); }

// @gow2 000f814c
static void breakable_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("Breakable", &breakable_setup2);
        dyna_desc_init(g_0058cc18 + 0x4, engine::name_hash("hfsmBreakable", 0), 0x64, 0x10);
        word(g_0058cc18, 0) = addr(&behavior::g_breakable_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cc18 + 0x4);
    }
}
// @gow2 000f8238
void breakable_static_init() { breakable_init_and_destruction(1, 0xffff); }
// @gow2 000f8228
void breakable_static_term() { breakable_init_and_destruction(0, 0xffff); }

// @gow2 000f7db8
static void balance_geom_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("BalanceGeom", &balance_geom_setup2);
        dyna_desc_init(g_0058cc00 + 0x4, engine::name_hash("hfsmBalanceGeom", 0), 0x20, 0x10);
        word(g_0058cc00, 0) = addr(&behavior::g_balance_geom_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cc00 + 0x4);
    }
}
// @gow2 000f7ea4
void balance_geom_static_init() { balance_geom_init_and_destruction(1, 0xffff); }
// @gow2 000f7e94
void balance_geom_static_term() { balance_geom_init_and_destruction(0, 0xffff); }

// @gow2 000f78dc
static void arrow_emitter_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        game::behaviour_setup_register("ArrowEmitter", &word_setup2);
        dyna_desc_init(g_0058cbe8 + 0x4, engine::name_hash("hfsmArrowEmitter", 0), 0x14, 0x10);
        word(g_0058cbe8, 0) = addr(&behavior::g_arrow_emitter_type_vt2);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058cbe8 + 0x4);
    }
}
// @gow2 000f79c8
void arrow_emitter_static_init() { arrow_emitter_init_and_destruction(1, 0xffff); }
// @gow2 000f79b8
void arrow_emitter_static_term() { arrow_emitter_init_and_destruction(0, 0xffff); }

// @gow2 000e50ac
static void t_move_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058bad0, engine::name_hash("tMove", 0), 0x300, 0x10);
        dyna_desc_init(g_0058baf8, engine::name_hash("tMoveSystem", 0), 0xdc, 0x10);
        dyna_desc_init(g_0058bae4, engine::name_hash("tScriptInfo", 0), 0xc, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058bae4);
        dyna_desc_free(g_0058baf8);
        dyna_desc_free(g_0058bad0);
    }
}
// @gow2 000e5234
void t_move_static_init() { t_move_init_and_destruction(1, 0xffff); }
// @gow2 000e5224
void t_move_static_term() { t_move_init_and_destruction(0, 0xffff); }

// @gow2 000e2a00
static void t_handle_system_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058bab8, engine::name_hash("tHandleSystem", 0), 0x3c, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058bab8);
    }
}
// @gow2 000e2ad0
void t_handle_system_static_init() { t_handle_system_init_and_destruction(1, 0xffff); }
// @gow2 000e2ac0
void t_handle_system_static_term() { t_handle_system_init_and_destruction(0, 0xffff); }

// @gow2 000e1db8
static void t_flying_system_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058baa4, engine::name_hash("tFlyingSystem", 0), 0x44, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058baa4);
    }
}
// @gow2 000e1e88
void t_flying_system_static_init() { t_flying_system_init_and_destruction(1, 0xffff); }
// @gow2 000e1e78
void t_flying_system_static_term() { t_flying_system_init_and_destruction(0, 0xffff); }

// @gow2 000e1bd8
static void t_fight_system_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058ba90, engine::name_hash("tFightSystem", 0), 0x1c, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058ba90);
    }
}
// @gow2 000e1ca8
void t_fight_system_static_init() { t_fight_system_init_and_destruction(1, 0xffff); }
// @gow2 000e1c98
void t_fight_system_static_term() { t_fight_system_init_and_destruction(0, 0xffff); }

// @gow2 000ded58
static void t_player_effect_system_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058ba78, engine::name_hash("tPlayerEffectSystem", 0), 0x2c, 0x10);
        dyna_desc_init(g_0058ba64, engine::name_hash("tStandardEffectSystem", 0), 0x28, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058ba64);
        dyna_desc_free(g_0058ba78);
    }
}
// @gow2 000dee80
void t_player_effect_system_static_init() { t_player_effect_system_init_and_destruction(1, 0xffff); }
// @gow2 000dee70
void t_player_effect_system_static_term() { t_player_effect_system_init_and_destruction(0, 0xffff); }

// @gow2 000d5240
static void t_chained_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058b9d0, engine::name_hash("tChained", 0), 0x154, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058b9d0);
    }
}
// @gow2 000d5314
void t_chained_static_init() { t_chained_init_and_destruction(1, 0xffff); }
// @gow2 000d5304
void t_chained_static_term() { t_chained_init_and_destruction(0, 0xffff); }

// @gow2 000d1850
static void t_sys_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058b9b4, engine::name_hash("tSys", 0), 0x18, 0x10);
        dyna_desc_init(g_0058b9a0, engine::name_hash("tHand", 0), 0x44, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058b9a0);
        dyna_desc_free(g_0058b9b4);
    }
}
// @gow2 000d1978
void t_sys_static_init() { t_sys_init_and_destruction(1, 0xffff); }
// @gow2 000d1968
void t_sys_static_term() { t_sys_init_and_destruction(0, 0xffff); }

// @gow2 000cf41c
static void t_anim_system_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0058b98c, engine::name_hash("tAnimSystem", 0), 0x104, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0058b98c);
    }
}
// @gow2 000cf4ec
void t_anim_system_static_init() { t_anim_system_init_and_destruction(1, 0xffff); }
// @gow2 000cf4dc
void t_anim_system_static_term() { t_anim_system_init_and_destruction(0, 0xffff); }

// @gow2 000c6f14
static void odb_effect_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_005786b0, engine::name_hash("odbEffect", 0), 0x1c, 0x4);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_005786b0);
    }
}
// @gow2 000c6fe4
void odb_effect_static_init() { odb_effect_init_and_destruction(1, 0xffff); }
// @gow2 000c6fd4
void odb_effect_static_term() { odb_effect_init_and_destruction(0, 0xffff); }

// @gow2 000c4068
static void odb_orb_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_00578698, engine::name_hash("odbOrb", 0), 0x88, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_00578698);
    }
}
// @gow2 000c4138
void odb_orb_static_init() { odb_orb_init_and_destruction(1, 0xffff); }
// @gow2 000c4128
void odb_orb_static_term() { odb_orb_init_and_destruction(0, 0xffff); }

// @gow2 000bcfcc
static void odb_arrow_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_00578680, engine::name_hash("odbArrow", 0), 0x60, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_00578680);
    }
}
// @gow2 000bd09c
void odb_arrow_static_init() { odb_arrow_init_and_destruction(1, 0xffff); }
// @gow2 000bd08c
void odb_arrow_static_term() { odb_arrow_init_and_destruction(0, 0xffff); }

// @gow2 0009c804
static void t_iosystem_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_00577ac8, engine::name_hash("tIOSystem", 0), 0x38, 0x10);
        dyna_desc_init(g_00577af0, engine::name_hash("tGrappleSystem", 0), 0x68, 0x10);
        dyna_desc_init(g_00577adc, engine::name_hash("goSoldier", 0), 0x3fc, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_00577adc);
        dyna_desc_free(g_00577af0);
        dyna_desc_free(g_00577ac8);
    }
}
// @gow2 0009c98c
void t_iosystem_static_init() { t_iosystem_init_and_destruction(1, 0xffff); }
// @gow2 0009c97c
void t_iosystem_static_term() { t_iosystem_init_and_destruction(0, 0xffff); }

// @gow2 00081430
static void go_passive_ai_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_005775a4, engine::name_hash("goPassiveAI", 0), 0x30, 0x4);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_005775a4);
    }
}
// @gow2 00081500
void go_passive_ai_static_init() { go_passive_ai_init_and_destruction(1, 0xffff); }
// @gow2 000814f0
void go_passive_ai_static_term() { go_passive_ai_init_and_destruction(0, 0xffff); }

// @gow2 0007c064
static void go_passive_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_00577590, engine::name_hash("goPassive", 0), 0x2f0, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_00577590);
    }
}
// @gow2 0007c134
void go_passive_static_init() { go_passive_init_and_destruction(1, 0xffff); }
// @gow2 0007c124
void go_passive_static_term() { go_passive_init_and_destruction(0, 0xffff); }

// @gow2 00079660
static void go_io_tand_f_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0057757c, engine::name_hash("goIO_TandF", 0), 0x21c, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0057757c);
    }
}
// @gow2 00079734
void go_io_tand_f_static_init() { go_io_tand_f_init_and_destruction(1, 0xffff); }
// @gow2 00079724
void go_io_tand_f_static_term() { go_io_tand_f_init_and_destruction(0, 0xffff); }

// @gow2 00078ce4
static void go_io_csm_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_0057755c, engine::name_hash("goIO_CSM", 0), 0x214, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_0057755c);
    }
}
// @gow2 00078db8
void go_io_csm_static_init() { go_io_csm_init_and_destruction(1, 0xffff); }
// @gow2 00078da8
void go_io_csm_static_term() { go_io_csm_init_and_destruction(0, 0xffff); }

// @gow2 00073cec
static void go_io_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_00577538, engine::name_hash("goIO", 0), 0x2c8, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_00577538);
    }
}
// @gow2 00073dc0
void go_io_static_init() { go_io_init_and_destruction(1, 0xffff); }
// @gow2 00073db0
void go_io_static_term() { go_io_init_and_destruction(0, 0xffff); }

// @gow2 00071a88
static void go_grid_ai_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_00577504, engine::name_hash("goGridAI", 0), 0x7c, 0x4);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_00577504);
    }
}
// @gow2 00071b58
void go_grid_ai_static_init() { go_grid_ai_init_and_destruction(1, 0xffff); }
// @gow2 00071b48
void go_grid_ai_static_term() { go_grid_ai_init_and_destruction(0, 0xffff); }

// @gow2 0002f2d4
static void fight_init_and_destruction(int initialize, int priority) {
    if (initialize == 1) {
        if (priority != 0xffff) return;
        dyna_desc_init(g_005753e4, engine::name_hash("Fight", 0), 0x1ac, 0x10);
    } else if (initialize == 0 && priority == 0xffff) {
        dyna_desc_free(g_005753e4);
    }
}
// @gow2 0002f3a8
void fight_static_init() { fight_init_and_destruction(1, 0xffff); }
// @gow2 0002f398
void fight_static_term() { fight_init_and_destruction(0, 0xffff); }

}  // namespace gowc::game

// ---------------------------------------------------------------------------------------------------------
// GOW2 copies of three script-type units whose GOW1 code (game/effects_misc.cpp weather_static_init,
// lens_flare_static_init, far_clip_static_init) is the same but lives in a file gow2 does not compile yet
// (their setups below)

namespace gowc::game {

// @gow2 003b6d34  SCR_Weather's setup: with flag 0x10, its words 0x00..0x18 byte-swapped. Checked against the asm.
void scr_weather_setup2(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0, 7);
}

// @gow2 003b6044  SCR_LensFlare's setup: with flag 0x10, its words 0x00..0x04 byte-swapped. Checked against the asm.
void scr_lens_flare_setup2(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0, 2);
}

// @gow2 003b5098  SCR_FarClip's setup: with flag 0x10, its word 0x00 byte-swapped. Checked against the asm.
void scr_far_clip_setup2(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0, 1);
}

// the three units' bodies (GOW1 0x9db0c / 0x70a20 / 0x63708): only on the start call (1, 0xffff); the wrappers
// (GOW1 0x9db60 / 0x70a74 / 0x6375c) are the .ctors entries (src/gow2/boot/static_init.cpp). Checked against the asm.
// @gow2 00141170
void weather_unit2(s32 initialize, s32 priority) {
    if (initialize != 1 || priority != 0xffff) return;
    engine::register_script_type("SCR_Weather", script_factory(reinterpret_cast<void (*)()>(scr_weather_setup2)));
}
// @gow2 00115440
void lens_flare_unit2(s32 initialize, s32 priority) {
    if (initialize != 1 || priority != 0xffff) return;
    engine::register_script_type("SCR_LensFlare", script_factory(reinterpret_cast<void (*)()>(scr_lens_flare_setup2)));
}
// @gow2 0010bf18
void far_clip_unit2(s32 initialize, s32 priority) {
    if (initialize != 1 || priority != 0xffff) return;
    engine::register_script_type("SCR_FarClip", script_factory(reinterpret_cast<void (*)()>(scr_far_clip_setup2)));
}
void weather_static_init2() { weather_unit2(1, 0xffff); }         // 0x1411c4
void lens_flare_static_init2() { lens_flare_unit2(1, 0xffff); }   // 0x115494
void far_clip_static_init2() { far_clip_unit2(1, 0xffff); }       // 0x10bf6c

}  // namespace gowc::game

// ---------------------------------------------------------------------------------------------------------
// the AI function table (GOW1: game/ai_scripts.cpp ai_functions_static_init, 28 entries and three pools at
// 0x535150): GOW2 has 35 entries of {name, function, named values or null, kind} at 0x570330 and its four
// named values right after (0x570560); no pools. The functions are in ai_decide2.cpp (asked by index).


namespace gowc::game {

static const char kNoName[] = "";   // (0x4c00b8)
const void* ai_condition2(u32 i);   // the condition at a table index (ai_decide2.cpp)

// @gow2 00013138
static void ai_functions_init_and_destruction(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    struct Init {
        bool with_values;
        u16 kind;
    };
    static const Init kInit[35] = {
        {false, 0},   // 0
        {false, 0},   // 1
        {false, 0},   // 2
        {false, 1},   // 3
        {true, 2},   // 4
        {true, 2},   // 5
        {false, 1},   // 6
        {false, 1},   // 7
        {false, 1},   // 8
        {false, 0},   // 9
        {false, 0},   // 10
        {false, 1},   // 11
        {false, 1},   // 12
        {false, 0},   // 13
        {false, 0},   // 14
        {false, 0},   // 15
        {false, 1},   // 16
        {false, 1},   // 17
        {false, 1},   // 18
        {false, 0},   // 19
        {false, 0},   // 20
        {false, 1},   // 21
        {false, 1},   // 22
        {false, 1},   // 23
        {false, 1},   // 24
        {false, 1},   // 25
        {false, 3},   // 26
        {false, 3},   // 27
        {false, 1},   // 28
        {false, 1},   // 29
        {false, 1},   // 30
        {false, 1},   // 31
        {false, 1},   // 32
        {false, 1},   // 33
        {false, 1},   // 34
    };
    u8* t = g_00570330;
    u8* values = t + 0x230;
    for (u32 i = 0; i < 4; ++i) {
        word(values, i * 8) = addr(kNoName);
        half(values, i * 8 + 4) = u16(i);
    }
    for (u32 i = 0; i < 35; ++i) {
        u8* e = t + i * 0x10;
        word(e, 0) = addr(kNoName);
        word(e, 4) = addr(ai_condition2(i));
        word(e, 8) = kInit[i].with_values ? addr(values) : 0;
        half(e, 0xc) = kInit[i].kind;
    }
}
// @gow2 00013474
void ai_functions_static_init2() { ai_functions_init_and_destruction(1, 0xffff); }

// ---- game_init2: the hfsm behaviour types (their tables made by the static inits above) registered

namespace {
void hfsm_register(gowc::u8* t) { behavior::register_type(reinterpret_cast<behavior::BehaviorType*>(t)); }
}  // namespace

// @gow2 000fa5b4
void player_type_register() { hfsm_register(g_0058ccc0); }
// @gow2 000f82a8
void enemy1_type_register() { hfsm_register(g_0058cc30); }
// @gow2 000f8d6c
void hero_break_type_register() { hfsm_register(g_0058cc48); }
// @gow2 000f7a38
void balance_geom_type_register() { hfsm_register(g_0058cc00); }
// @gow2 000f772c
void arrow_emitter_type_register() { hfsm_register(g_0058cbe8); }
// @gow2 000fb3c4
void save_point_type_register() { hfsm_register(g_0058cd08); }
// @gow2 000f9a14
void pegasus_type_register() { hfsm_register(g_0058cc90); }
// @gow2 000fae74
void reactive_type_register() { hfsm_register(g_0058ccf0); }
// @gow2 000f9f08
void pegasus_enemy_type_register() { hfsm_register(g_0058cca8); }
// @gow2 000f7f20
void breakable_type_register_b() { hfsm_register(g_0058cc18); }
// @gow2 00054348
void breakable_type_register() { breakable_type_register_b(); }
// @gow2 000fa9b8
void io_misc_type_register_b() { hfsm_register(g_0058ccd8); }
// @gow2 000fac2c
void io_misc_type_register() { io_misc_type_register_b(); }
// @gow2 000f9558
void io_tandf_type_register_b() { hfsm_register(g_0058cc78); }
// @gow2 000f97cc
void io_tandf_type_register() { io_tandf_type_register_b(); }
// @gow2 000f908c
void io_csm_type_register_b() { hfsm_register(g_0058cc60); }
// @gow2 000f9300
void io_csm_type_register() { io_csm_type_register_b(); }

}  // namespace gowc::game
