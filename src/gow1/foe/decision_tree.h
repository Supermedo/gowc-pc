// SuperMedo God of War Collection PC - decompiled GOW1: the AI decision trees at work (// foe/decision_tree.cpp). A tree (game::DecisionTree, game/decision_tree.h) is a ring of nodes: a test node
// asks one of the 28 AI condition functions (game g_ai_functions 0x535150) about the AI and its foe and
// goes on to the node whose ring index the answer names; a leaf names a choice (game::DtScript): weighted
// links (+0x1c ring, the moves to queue) and weighted steps (+0x14 ring, picked by distance and room).
#pragma once
#include "gowc/types.h"

namespace gowc::foe {

struct EnemyAi;

// an AI condition function: kind 0 returns a float (its bits), 1 / 2 / 3 an integer
using AiCondition = u32(EnemyAi* a, u8* foe, u32 arg);

u8* dtree_pick(u8* tree, EnemyAi* a, u8* foe);                      // 0x13b78 the choice (a DtScript), 0: none
u8* dtree_walk(u8* tree, u8* node, EnemyAi* a, u8* foe);            // 0x13850
u8* dt_choice_link(u8* choice);                                     // 0xb7594 a weighted random link (+0x1c)
u8* dt_choice_step(f32 dist, u8* choice, u8* tree, u32 unused, u16 room_a, u16 room_b);   // 0xb7628

// the condition functions (the table's order)
u32 ai_foe_azimuth(EnemyAi* a, u8* foe, u32 arg);         // 0x14990  0
u32 ai_foe_bearing(EnemyAi* a, u8* foe, u32 arg);         // 0x14848  1
u32 ai_foe_distance(EnemyAi* a, u8* foe, u32 arg);        // 0x1407c  2
u32 ai_group_poke(EnemyAi* a, u8* foe, u32 arg);          // 0x14034  3 (and 0x13fe4, 6)
u32 ai_self_motion(EnemyAi* a, u8* foe, u32 arg);         // 0x1402c  4
u32 ai_foe_motion(EnemyAi* a, u8* foe, u32 arg);          // 0x1365c  5
u32 ai_foe_in_front(EnemyAi* a, u8* foe, u32 arg);        // 0x144f4  7
u32 ai_foe_on_side(EnemyAi* a, u8* foe, u32 arg);         // 0x14558  8
u32 ai_self_meter(EnemyAi* a, u8* foe, u32 arg);          // 0x13fdc  9
u32 ai_foe_meter(EnemyAi* a, u8* foe, u32 arg);           // 0x136e4 10
u32 ai_foe_move_kind1(EnemyAi* a, u8* foe, u32 arg);      // 0x136ec 11
u32 ai_foe_above(EnemyAi* a, u8* foe, u32 arg);           // 0x13664 12
u32 ai_foe_side(EnemyAi* a, u8* foe, u32 arg);           // 0x135b0 13
u32 ai_foe_ahead(EnemyAi* a, u8* foe, u32 arg);           // 0x13548 14
u32 ai_foe_height(EnemyAi* a, u8* foe, u32 arg);          // 0x140d4 15
u32 ai_foe_on_top(EnemyAi* a, u8* foe, u32 arg);          // 0x1469c 16
u32 ai_foe_still(EnemyAi* a, u8* foe, u32 arg);           // 0x13760 17
u32 ai_foe_attacking(EnemyAi* a, u8* foe, u32 arg);       // 0x137b8 18
u32 ai_foe_flat_distance(EnemyAi* a, u8* foe, u32 arg);   // 0x147fc 19
u32 ai_self_bearing_from_foe(EnemyAi* a, u8* foe, u32 arg);   // 0x14a6c 20
u32 ai_self_state(EnemyAi* a, u8* foe, u32 arg);          // 0x13fc8 21
u32 ai_self_room(EnemyAi* a, u8* foe, u32 arg);           // 0x13f30 22
u32 ai_foe_move_id(EnemyAi* a, u8* foe, u32 arg);         // 0x14780 23
u32 ai_group_free(EnemyAi* a, u8* foe, u32 arg);          // 0x14430 24
u32 ai_spawner_ready(EnemyAi* a, u8* foe, u32 arg);       // 0x145bc 25
u32 ai_player_word88(EnemyAi* a, u8* foe, u32 arg);       // 0x14770 26
u32 ai_player_half66(EnemyAi* a, u8* foe, u32 arg);       // 0x13810 27

}  // namespace gowc::foe
