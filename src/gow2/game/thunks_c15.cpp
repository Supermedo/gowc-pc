// SuperMedo God of War Collection PC - decompiled GOW2: the AI actor's second-table thunks (this at +0x38). Each moves this back to the actor (-0x38) and goes on to the actor's own slot, still at its PS3 name
// (range, not decompiled yet). The callee signatures are read from their asm.
#include "gowc/types.h"
#include "gow1/engine/object.h"

using namespace gowc;

namespace gowc::game {
// (ai_actor_slots_b180.cpp)
u32 ai_actor_rec_ptr_b180(u8* a, u8* rec, u32 kind);   // 0x815d4
u32 ai_actor_try_list_b180(u8* a, u8* list, s32 n);   // 0x819a8
void ai_actor_reset_b180(u8* a, u8* arg);             // 0x81d2c
void ai_actor_delete_b180(u8* a);                     // 0x82574
s32 ai_screen_actor_frame_c18(u8* a);                 // 0x85b04 (ai_screen_actor_c18.cpp)
void ai_move_request2(f32 speed, u8* out, u8* actor, engine::Vec4 to, u32 tag, s32 exact);   // 0x81510 (ai_actor_init_b179.cpp)

// @gow2 003a1c18  the actor's move request: its request block (+0x5bc) filled toward `to` (the Vec4 passes through)
void ai_actor_move_request_c15(f32 speed, u8* a, engine::Vec4 to, u32 tag, s32 exact) {
    ai_move_request2(speed, a + 0x5bc, a, to, tag, exact);
}
// @gow2 003a1c10
void ai_actor38_move_request_c15(f32 speed, u8* s, engine::Vec4 to, u32 tag, s32 exact) {
    ai_actor_move_request_c15(speed, s - 0x38, to, tag, exact);
}
// @gow2 003a1c64
u32 ai_actor38_slot_815d4_c15(u8* s, const u8* rec, u32 kind) { return ai_actor_rec_ptr_b180(s - 0x38, const_cast<u8*>(rec), kind); }
// @gow2 003a1c6c
u32 ai_actor38_slot_819a8_c15(u8* s, u8* list, s32 n) { return ai_actor_try_list_b180(s - 0x38, list, n); }
// @gow2 003a1d00
void ai_actor38_slot_81d2c_c15(u8* s, u8* arg) { ai_actor_reset_b180(s - 0x38, arg); }
// @gow2 003a1d08
void ai_actor38_delete_c15(u8* s) { ai_actor_delete_b180(s - 0x38); }
// @gow2 003a2030
s32 ai_actor38_frame_c15(u8* s) { return ai_screen_actor_frame_c18(s - 0x38); }

}  // namespace gowc::game

// The AI actor's and the Pegasus screen object's tables (PS3 0x511bf8 / +0x38 0x511c60 and 0x512b40 / +0x38
// 0x512ba8) as native slot arrays, in the PS3 slot order. The constructors stored the PS3 addresses, so the first
// virtual call (ai_actor_init2's slots 16 and 17, on mounting the Pegasus) read unmapped memory.
namespace gowc::rope { struct Creature; u32 creature_slot14(Creature*); }   // (slot_ret0.cpp)
namespace gowc::engine { s32 listener_slot_4(void*); }                       // (listener_base.cpp)
namespace gowc::game {
f32 def_damage_scaled2(const u8* o, s32);                // 0x81958 (vslots_b173.cpp)
double number_none2(void*);                              // 0x39c594 (vslots_c6.cpp)
u32 actor_word_5d8_c6(const u8* a);                      // 0x3a1b78
u32 actor_word_5dc_c6(const u8* a);                      // 0x3a1b98
f32 actor_block_f1c_c6(const u8* a);                     // 0x3a1bc8
f32 actor_block_f28_c6(const u8* a);                     // 0x3a1cd8
f32 actor_block_f24_c6(const u8* a);                     // 0x3a1ca8
u8* actor_block_c6(const u8* a);                         // 0x3a1c7c
s32 slot_ret1_c6(void*);                                 // 0x3a1bf8
u32 actor38_word_5d8_c6(const u8* s);                    // 0x3a1b70
u32 actor38_word_5dc_c6(const u8* s);                    // 0x3a1b90
u32 actor38_ret0_c6(u8* s);                              // 0x3a1bb0 ...
f32 actor38_block_f1c_c6(const u8* s);                   // 0x3a1bc0
f32 actor38_block_f28_c6(const u8* s);                   // 0x3a1cd0
f32 actor38_block_f24_c6(const u8* s);                   // 0x3a1ca0
u8* actor38_block_c6(const u8* s);                       // 0x3a1c74
s32 actor38_ret1_c6(u8* s);                              // 0x3a1bf0
void ai_actor_base_destruct2(u8* o);                     // 0x826d0 (vslots_b173.cpp)
void ai_parts_release2(u8* o);                           // 0x81e4c (vslots_b173.cpp)
void ai_actor38_destruct_c13(u8* s);                     // 0x3a1d10 (pegasus_hfsm_c13.cpp)
void pegasus_screen_dtor_c10(u8* s);                     // 0x12c6c4 (screen_dtor_c10.cpp)
void pegasus_screen_delete_c13(u8* s);                   // 0x12c3ac
void pegasus_screen38_dtor_c13(u8* s);                   // 0x3b61e8
void pegasus_screen38_delete_c13(u8* s);                 // 0x3b61e0
void rider_release_c9(u8* o);                            // 0x120fbc (pegasus_c9.cpp)
engine::Vec4* phys_actor_up2(engine::Vec4* out, u8* a);  // 0x687bc (creature2.cpp)
void phys_actor_place2(u8* a, const engine::Mat4* m);    // 0x67dcc
void actor_stop2(u8* a);                                 // 0x636ec
s32 actor_hurt2(u8* c, f32 dmg);                         // 0x66bbc
void actor_push2(u8* a, engine::Vec4 v, u32 hard);       // 0x63d00
engine::Vec4* phys_actor_aim_point2(engine::Vec4* out, u8* a, u32 head);   // 0x6424c
u32 phys_actor_sound2(u8* a, u32 hash);                  // 0x683b4 (creature_fx2.cpp)
u32 phys_actor_ret0_7_2(u8*);                            // 0x3a0d90 (creature_update2.cpp)
void phys_actor_none_a2(u8*);                            // 0x3a0d98
void phys_actor_nop_9_2(u8*);                            // 0x3a0d9c
void phys_actor_nop_17_2(u8*);                           // 0x3a0da0
void phys_actor_nop_18_2(u8*);                           // 0x3a0da4
void phys_actor_none_b2(u8*);                            // 0x3a0da8
f32 phys_actor_zero_26_2(u8*);                           // 0x3a0dec
f32 phys_actor_one_27_2(u8*);                            // 0x3a0df4
u32 phys_actor_ret0_a2(u8*);                             // 0x3a0dfc
u32 phys_actor_ret0_b2(u8*);                             // 0x3a0e04
u32 phys_actor_ret0_c2(u8*);                             // 0x3a0e0c
u32 phys_actor_ret0_d2(u8*);                             // 0x3a0e14
u32 phys_actor_ret0_h2(u8*);                             // 0x3a0e34

namespace {
// (PC: the move request slots with the object first, as every native table passes it)
void move_request_slot(u8* a, f32 speed, engine::Vec4 to, u32 tag, s32 exact) { ai_actor_move_request_c15(speed, a, to, tag, exact); }
void move_request38_slot(u8* s, f32 speed, engine::Vec4 to, u32 tag, s32 exact) { ai_actor38_move_request_c15(speed, s, to, tag, exact); }
}  // namespace

using VFn = void (*)();
#define R(fn) reinterpret_cast<VFn>(fn)
#define AI_ACTOR_SLOTS_2_22                                                                                          \
    R(def_damage_scaled2), R(engine::listener_slot_4), R(engine::listener_slot_4), R(engine::listener_slot_4),      \
        R(number_none2), R(ai_actor_rec_ptr_b180), R(ai_actor_try_list_b180), R(ai_actor_reset_b180),               \
        R(actor_word_5d8_c6), R(rope::creature_slot14), R(actor_word_5dc_c6), R(rope::creature_slot14),             \
        R(rope::creature_slot14), R(actor_block_f1c_c6), R(actor_block_f28_c6), R(actor_block_f24_c6),             \
        R(actor_block_c6), R(move_request_slot), R(ai_screen_actor_frame_c18), R(slot_ret1_c6),                     \
        R(rope::creature_slot14)
#define AI_ACTOR38_SLOTS_2_37                                                                                        \
    R(ai_actor38_frame_c15), R(ai_actor38_slot_81d2c_c15), R(phys_actor_up2), R(phys_actor_place2), R(actor_stop2),  \
        R(phys_actor_ret0_7_2), R(phys_actor_none_a2), R(phys_actor_nop_9_2), R(actor_hurt2), R(actor_push2),         \
        R(actor38_ret0_c6), R(actor38_word_5d8_c6), R(actor38_ret0_c6), R(actor38_ret0_c6), R(actor38_word_5dc_c6), \
        R(phys_actor_nop_17_2), R(phys_actor_nop_18_2), R(phys_actor_none_b2), R(actor38_ret1_c6),                  \
        R(actor38_ret0_c6), R(move_request38_slot), R(actor38_block_f1c_c6), R(actor38_block_f28_c6),               \
        R(actor38_block_f24_c6), R(phys_actor_zero_26_2), R(phys_actor_one_27_2), R(phys_actor_ret0_a2),            \
        R(phys_actor_ret0_b2), R(phys_actor_ret0_c2), R(phys_actor_ret0_d2), R(phys_actor_aim_point2),              \
        R(actor38_block_c6), R(ai_actor38_slot_815d4_c15), R(ai_actor38_slot_819a8_c15), R(phys_actor_ret0_h2),     \
        R(phys_actor_sound2)
extern const VFn k_ai_actor_vt_c19[] = {R(ai_actor_base_destruct2), R(ai_actor_delete_b180), AI_ACTOR_SLOTS_2_22,
                                        R(ai_parts_release2)};   // 0x511bf8
extern const VFn k_ai_actor38_vt_c19[] = {R(ai_actor38_destruct_c13), R(ai_actor38_delete_c15),
                                          AI_ACTOR38_SLOTS_2_37};   // 0x511c60
extern const VFn k_peg_screen_vt_c19[] = {R(pegasus_screen_dtor_c10), R(pegasus_screen_delete_c13), AI_ACTOR_SLOTS_2_22,
                                          R(rider_release_c9)};   // 0x512b40
extern const VFn k_peg_screen38_vt_c19[] = {R(pegasus_screen38_dtor_c13), R(pegasus_screen38_delete_c13),
                                            AI_ACTOR38_SLOTS_2_37};   // 0x512ba8
static_assert(sizeof k_ai_actor_vt_c19 == 24 * sizeof(VFn) && sizeof k_peg_screen_vt_c19 == 24 * sizeof(VFn));
static_assert(sizeof k_ai_actor38_vt_c19 == 38 * sizeof(VFn) && sizeof k_peg_screen38_vt_c19 == 38 * sizeof(VFn));
#undef AI_ACTOR_SLOTS_2_22
#undef AI_ACTOR38_SLOTS_2_37
#undef R

}  // namespace gowc::game
