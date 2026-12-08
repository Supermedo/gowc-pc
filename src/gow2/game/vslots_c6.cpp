// SuperMedo God of War Collection PC - decompiled GOW2: small table slots of the code above 0x200000. Most are GOW2's copies of GOW1 one-liners whose GOW1 files the gow2 target does not build (the GOW1 name is
// given); the tables they sit in (the data words at 0x51xxxx) are listed where who.py finds them. Several addresses
// on one function: the same code.
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

using namespace gowc;

namespace gowc::rope {
struct Creature;
u32 creature_slot14(Creature*);   // src/engine/game/slot_ret0.cpp ("return 0")
}
namespace gowc::engine {
struct BehaviourVt;
extern const BehaviourVt k_behaviour_base_vt2;   // 0x5122c8 (chest2.cpp)
extern const ObjClassVt g_c26_first_server_vt2;  // 0x516e58 (c26_server2.cpp)
void c26_server_dtor(ObjClass* c);               // 0x2a9e60 (src/engine/engine/level_slots.cpp)
struct Instance;
void dyna_pool_create(u32 hash, mem::Heap* heap, u32 count, u16 grow);   // 0x2ab4f0 (dyna_pool.cpp)
}
namespace gowc::render {
void warp_state_construct(u8* s);   // 0x2c803c (effects.cpp)
}
namespace gowc::game {
u32 script_instance_remove2(engine::Instance* in);   // 0x207d0 (script_spawn2.cpp)
void pool_f77ac_b173(void* b);   // 0xf77ac the member back to its heap's pool (pools_b173.cpp)
void pool_f7ab8_b173(void* b);   // 0xf7ab8 (pools_b173.cpp)
void pool_f8dec_b173(void* b);   // 0xf8dec (pools_b173.cpp)
void pool_fb444_b173(void* b);   // 0xfb444 (pools_b173.cpp)
}
extern gowc::u8 g_00511420[8], g_00511438[8], g_00511448[8];   // the 32-bit buffers' tables: class, base, root (unit_inits.cpp)
extern gowc::u8 g_005113e8[8], g_00511400[8], g_00511410[8];   // the 16-bit buffers' (the same order)

namespace gowc::game {
void ai_actor_base_destruct2(u8* o);   // 0x826d0 (vslots_b173.cpp)
void pegasus_screen_dtor_c10(u8* s);   // 0x12c6c4 (screen_dtor_c10.cpp)
namespace {
u32 word(const void* p, u32 off) { return *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(p) + off); }
void set_word(void* p, u32 off, u32 v) { *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off) = v; }
// a self-relative pointer: the word at `p` is an offset from `p` (0: none)
u8* self_rel(u32 p) {
    const u32 off = word(ptr<u8>(p), 0);
    return off ? ptr<u8>(p + off) : nullptr;
}
}  // namespace

// ---- "return 0" (GOW1 tu_000b71f8_no_pool_a 0xb80c0 and its copies: the behaviours' pool slots, the sheet shape's no-collide, the draw system's alloc). Tables: 0x515ea8, 0x516ae8, 0x516b7c,
// 0x511e78, 0x512300, 0x512358, 0x5125a8, 0x5125c0, 0x51263c, 0x512648, 0x5126c4, 0x5126d0, 0x512860, 0x512914,
// 0x512920, 0x512a20, 0x512c74.., 0x514730, 0x5147a0, 0x515838.., 0x515c4c.., 0x516d58, 0x5179f8..,
// 0x518558, 0x5186a8, 0x518758, 0x518e00.., 0x519018, 0x5191e0; 0x39436c is called from 0x393390.
// @gow2 00205e40 @gow2 0025bc68 @gow2 0028dea8 @gow2 002916ac @gow2 002b226c @gow2 002b4fbc @gow2 002b6dec @gow2 002b6dfc
// @gow2 002b6e0c @gow2 002ba978 @gow2 0039436c @gow2 003a5ed0 @gow2 003a7384 @gow2 003a75d4 @gow2 003ad700 @gow2 003ad70c
// @gow2 003add10 @gow2 003add74 @gow2 003ae538 @gow2 003ae59c @gow2 003b1ae4 @gow2 003b2920 @gow2 003b2984 @gow2 003b4058
// @gow2 003b6860 @gow2 003b6868 @gow2 003b6870 @gow2 003f9fc0 @gow2 00401ec0
// @gow2 0041b33c @gow2 0041b34c @gow2 0041b354 @gow2 0041e17c @gow2 004238b8 @gow2 004238c0 @gow2 004238fc @gow2 00428c24
// @gow2 0042dc48 @gow2 004663e4 @gow2 00475638 @gow2 0047e0dc @gow2 0047e0e4 @gow2 0048e258 @gow2 0048e268 @gow2 0048e3dc
// @gow2 0048e3e4 @gow2 00491c2c @gow2 004ad474
// (c7, below 0x200000: GOW1 behaviours.cpp tu_000b71f8_no_pool_a twins, no references found) @gow2 001878c8 @gow2 001939f8
u32 slot_ret0_c6(void*) { return 0; }

// ---- nothing (GOW1 frame_tables_nop, morph_channel_changed, flash_nop, pass_list_nop, material_nop,
// ai_brain_slot_2, combat_file_dir_changed, wad_info_group_*_slot_08, balance_root_exit, scr_spring_run,
// slot_003834d8, c4_level_record_done). Tables: 0x51514c, 0x516d10, 0x512304, 0x51235c, 0x5123b4,
// 0x51244c, 0x51273c, 0x5127a4, 0x512924, 0x51298c, 0x512a24, 0x512c5c, 0x515778.., 0x515814..; 0x2de100 is
// called from the draw system's update (0x292b9c), 0x3a6b5c through a TOC slot (0x3a6b9c).
// @gow2 00228960 @gow2 00228964 @gow2 00269494 @gow2 00296f24 @gow2 002c5594 @gow2 002c6978 @gow2 002c85b4 @gow2 002c85b8
// @gow2 002c85bc @gow2 002c85c0 @gow2 002c85c4 @gow2 002daf10 @gow2 002de100 @gow2 003a6b5c
// @gow2 003a7380 @gow2 003a75d0 @gow2 003a8250 @gow2 003a8d30 @gow2 003aed68 @gow2 003af81c @gow2 003b2980 @gow2 003b31a8
// @gow2 003b4054 @gow2 003b4580 @gow2 003b6454 @gow2 0041b240 @gow2 0041b338
// (c7, below 0x200000: GOW1 creature_grab_nop_c 0x92ef4, lens_flare_nothing 0x70a1c, water_nop_a 0x9db00 / 0x9db04;
// who.py finds no references to them) @gow2 00135258 @gow2 0013525c @gow2 00135260 @gow2 00135264 @gow2 0012c9d0
// @gow2 0012c9d4 @gow2 0011543c @gow2 00141164 @gow2 00141168
void slot_nop_c6(void*) {}

// @gow2 003a1bf8 @gow2 003b6884 @gow2 003b688c  (GOW1 orb_vt_kind) the orbs' kind slot: 1 (tables 0x512c70, 0x512c9c)
s32 slot_ret1_c6(void*) { return 1; }

// @gow2 003af814 @gow2 003b31a0  a saved record's data size: 0x18 (tables 0x512788, 0x512970)
u32 saved_data_size_18_c6(void*) { return 0x18; }

// @gow2 0029db60 @gow2 00428c14  (GOW1 sheet_no_point / sheet_no_touch) a sheet shape's point / touch tests: none
// (the PS3 code only spills the vector's GPR pair; tables 0x516d54, 0x516d5c)
s32 sheet_no_point2(void*, u64, u64) { return 0; }

// @gow2 00264fa8  (GOW1 camera_server_name) the camera server's name
const char* camera_server_name2(void*) { return "Camera Server"; }
// @gow2 0020c0e0  a version string the library at 0x20c000 hands out ("1.2.3")
const char* lib_version_c6() { return "1.2.3"; }
// @gow2 003b6fa8  tr1::bad_weak_ptr's what() (table 0x512cf8)
const char* bad_weak_ptr_what2(const void*) { return "tr1::bad_weak_ptr"; }
// @gow2 00393368  the locale name "C" (called from 0x392410)
const char* locale_c_name2() { return "C"; }
// @gow2 0039c594  (GOW1 number_none) a variable with no number: 0
double number_none2(void*) { return 0.0; }

// ---- small setters and getters
// @gow2 002708ac  the word at +0xc70 of the object at +0xdc
void set_dc_c70_c6(u8* o, u32 v) { set_word(ptr<u8>(word(o, 0xdc)), 0xc70, v); }
// @gow2 0027d01c  clears +0xe4 (called from 0x2bbf34)
void clear_e4_c6(u8* o) { set_word(o, 0xe4, 0); }
// @gow2 002dae04  clears +0x4c (called from 0x2bbf34)
void clear_4c_c6(u8* o) { set_word(o, 0x4c, 0); }
// @gow2 002a34ac  a node's owner (+0x10) and its byte +0xb cleared (called twice from 0x2a50e4)
void node_set_owner_c6(u32 owner, u8* n) {
    set_word(n, 0x10, owner);
    n[0xb] = 0;
}
// @gow2 002a367c  +0x9c
void set_9c_c6(u8* o, u32 v) { set_word(o, 0x9c, v); }
// @gow2 002a36b0  the byte +0xb8 (called from goIO's and tandf's inits)
void set_b8_c6(u8* o, u8 v) { o[0xb8] = v; }
// @gow2 002a64f4  the signed word at +0x2c
s32 get_2c_c6(const u8* o) { return s32(word(o, 0x2c)); }
// @gow2 002a6560  a sound node handle reset to -1 (called from the sound node start 0x2a3ec4)
void handle_reset_c6(u8* h) { set_word(h, 0, 0xffffffffu); }
// @gow2 002e0ea0 @gow2 002e1080  the word at +0 set to 0x12
void set_kind_12_c6(u8* o) { set_word(o, 0, 0x12); }
// @gow2 003b6878  bit 0 of +4 (table 0x512cb8)
u32 flag_4_bit0_c6(const u8* o) { return word(o, 4) & 1; }

// ---- an actor's slots in the 0x3a1b70.. run (the sub-object at +0x38's table: each first moves `this` back by
// 0x38 to the actor)
// @gow2 003a1b78  +0x5d8
u32 actor_word_5d8_c6(const u8* a) { return word(a, 0x5d8); }
// @gow2 003a1b98  +0x5dc
u32 actor_word_5dc_c6(const u8* a) { return word(a, 0x5dc); }
// @gow2 003a1c7c  the block the self-relative offset at +0x40 points to
u8* actor_block_c6(const u8* a) { return self_rel(word(a, 0x40)); }
// @gow2 003a1bc8  that block's float +0x1c (block 0: read from address 0x1c, as the PS3 code does)
f32 actor_block_f1c_c6(const u8* a) { return f32(*reinterpret_cast<const be<f32>*>(actor_block_c6(a) + 0x1c)); }
// @gow2 003a1ca8  its float +0x24
f32 actor_block_f24_c6(const u8* a) { return f32(*reinterpret_cast<const be<f32>*>(actor_block_c6(a) + 0x24)); }
// @gow2 003a1cd8  its float +0x28
f32 actor_block_f28_c6(const u8* a) { return f32(*reinterpret_cast<const be<f32>*>(actor_block_c6(a) + 0x28)); }

// @gow2 003a1b70
u32 actor38_word_5d8_c6(const u8* s) { return actor_word_5d8_c6(s - 0x38); }
// @gow2 003a1b90
u32 actor38_word_5dc_c6(const u8* s) { return actor_word_5dc_c6(s - 0x38); }
// @gow2 003a1b80 @gow2 003a1ba0 @gow2 003a1bb0 @gow2 003a1c00  (to creature_slot14: 0)
u32 actor38_ret0_c6(u8* s) { return rope::creature_slot14(reinterpret_cast<rope::Creature*>(s - 0x38)); }
// @gow2 003a1bc0
f32 actor38_block_f1c_c6(const u8* s) { return actor_block_f1c_c6(s - 0x38); }
// @gow2 003a1bf0
s32 actor38_ret1_c6(u8* s) { return slot_ret1_c6(s - 0x38); }
// @gow2 003a1c74
u8* actor38_block_c6(const u8* s) { return actor_block_c6(s - 0x38); }
// @gow2 003a1ca0
f32 actor38_block_f24_c6(const u8* s) { return actor_block_f24_c6(s - 0x38); }
// @gow2 003a1cd0
f32 actor38_block_f28_c6(const u8* s) { return actor_block_f28_c6(s - 0x38); }

// ---- destructors
// the two viewport buffer classes' destructor families (GOW1 hero_viewport.cpp 0x34edf8..0x34f118): down the chain
// each class writes its own table: the buffer's (0x511420 / 0x5113e8), the base's, which frees the storage (+8;
// 0x511438 / 0x511400), the root's (0x511448 / 0x511410). The deleting ones free the object last.
namespace {
void buffer_chain2(u8* a, const u8* base, const u8* root) {
    set_word(a, 0, addr_of(base));
    if (const u32 data = word(a, 8)) mem::free_checked(ptr<void>(data));
    set_word(a, 0, addr_of(root));
}
}  // namespace
// @gow2 0039c628  (GOW1 array32_root_dtor)
void array32_root_dtor2(u8* a) { set_word(a, 0, addr_of(g_00511448)); }
// @gow2 0039c5f8  (GOW1 array32_root_delete)
void array32_root_delete2(u8* a) {
    array32_root_dtor2(a);
    mem::free_checked(a);
}
// @gow2 0039c7e8  (GOW1 array32_base_dtor)
void array32_base_dtor2(u8* a) { buffer_chain2(a, g_00511438, g_00511448); }
// @gow2 0039c780  (GOW1 array32_base_delete)
void array32_base_delete2(u8* a) {
    array32_base_dtor2(a);
    mem::free_checked(a);
}
// @gow2 0039c670  (GOW1 array32_dtor)
void array32_dtor2(u8* a) {
    set_word(a, 0, addr_of(g_00511420));
    buffer_chain2(a, g_00511438, g_00511448);
}
// @gow2 0039c838  (GOW1 array32_delete)
void array32_delete2(u8* a) {
    array32_dtor2(a);
    mem::free_checked(a);
}
// @gow2 0039c664  (GOW1 array16_root_dtor)
void array16_root_dtor2(u8* a) { set_word(a, 0, addr_of(g_00511410)); }
// @gow2 0039c634  (GOW1 array16_root_delete)
void array16_root_delete2(u8* a) {
    array16_root_dtor2(a);
    mem::free_checked(a);
}
// @gow2 0039c730  (GOW1 array16_base_dtor)
void array16_base_dtor2(u8* a) { buffer_chain2(a, g_00511400, g_00511410); }
// @gow2 0039c6c8  (GOW1 array16_base_delete)
void array16_base_delete2(u8* a) {
    array16_base_dtor2(a);
    mem::free_checked(a);
}
// @gow2 0039c918  (GOW1 array16_dtor)
void array16_dtor2(u8* a) {
    set_word(a, 0, addr_of(g_005113e8));
    buffer_chain2(a, g_00511400, g_00511410);
}
// @gow2 0039c8a8  (GOW1 array16_delete)
void array16_delete2(u8* a) {
    array16_dtor2(a);
    mem::free_checked(a);
}

// the behaviours' destructors: back to the behaviour base's table, then their member's destructor (tables 0x512294,
// 0x512324, 0x51258c, 0x5129ec)
// @gow2 003a75b8
void behaviour_dtor_f77ac_c6(u8* b) {
    set_word(b, 0, addr_of(&engine::k_behaviour_base_vt2));
    pool_f77ac_b173(b);
}
// @gow2 003a77c4
void behaviour_dtor_f7ab8_c6(u8* b) {
    set_word(b, 0, addr_of(&engine::k_behaviour_base_vt2));
    pool_f7ab8_b173(b);
}
// @gow2 003ad8a8
void behaviour_dtor_f8dec_c6(u8* b) {
    set_word(b, 0, addr_of(&engine::k_behaviour_base_vt2));
    pool_f8dec_b173(b);
}
// @gow2 003b40bc
void behaviour_dtor_fb444_c6(u8* b) {
    set_word(b, 0, addr_of(&engine::k_behaviour_base_vt2));
    pool_fb444_b173(b);
}

// @gow2 002a9f40 @gow2 002a9f50  the first sound server's destructor: its own table, then the c26 server's
void c26_first_server_dtor2(engine::ObjClass* c) {
    set_word(c, 0, addr_of(&engine::g_c26_first_server_vt2));
    engine::c26_server_dtor(c);
}
// @gow2 002a9f00  its deleting destructor (table 0x516e58 slot 1)
void c26_first_server_destroy2(engine::ObjClass* c) {
    c26_first_server_dtor2(c);
    mem::free_checked(c);
}

// the breakables' behaviour destructors: the member at +4 destroyed, then the behaviour base's table (tables
// 0x512700, 0x512768; the PS3 code first stores the object's own table, which the member's destructor does not read)
// @gow2 003aed6c
void breakable_dtor_12c6c4_c6(u8* b) {
    pegasus_screen_dtor_c10(b + 4);
    set_word(b, 0, addr_of(&engine::k_behaviour_base_vt2));
}
// @gow2 003af9ec
void breakable_dtor_826d0_c6(u8* b) {
    ai_actor_base_destruct2(b + 4);
    set_word(b, 0, addr_of(&engine::k_behaviour_base_vt2));
}

// ---- forwards
// @gow2 002c806c @gow2 002c8070  FSWarp's buffer state constructor (called from the warp buffers' constructors)
void warp_state_construct_c6(u8* s) { render::warp_state_construct(s); }
// @gow2 002ab64c  a dyna pool made on the heap at +0x9c of `owner`
void dyna_pool_create_on_c6(u32 hash, const u8* owner, u32 count, u16 grow) {
    engine::dyna_pool_create(hash, ptr<mem::Heap>(word(owner, 0x9c)), count, grow);
}
// @gow2 0039bc64  a script object's instance removed: the state at +0x50, its +0x14, that one's instance at +0x18
// (table 0x5112d0)
u32 script_obj_remove_instance_c6(void*, const u8* o) {
    const u32 st = word(o, 0x50);
    const u32 s2 = word(ptr<u8>(st), 0x14);
    return script_instance_remove2(ptr<engine::Instance>(word(ptr<u8>(s2), 0x18)));
}

}  // namespace gowc::game
