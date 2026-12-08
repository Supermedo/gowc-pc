// SuperMedo God of War Collection PC - GOW2: the physical actor / creature table slots in creature_update2.cpp
#pragma once
#include "gowc/types.h"

namespace gowc::game {
u32 phys_actor_ret0_7_2(u8* a);       // 0x3a0d90
void phys_actor_nop_9_2(u8* a);        // 0x3a0d9c
void phys_actor_nop_17_2(u8* a);       // 0x3a0da0
void phys_actor_nop_18_2(u8* a);       // 0x3a0da4
u32 phys_actor_ret0_20_2(u8* a);      // 0x3a0dac
f32 phys_actor_zero_26_2(u8* a);      // 0x3a0dec
f32 phys_actor_one_27_2(u8* a);       // 0x3a0df4
void phys_actor_none_a2(u8* a);        // 0x3a0d98
void phys_actor_none_b2(u8* a);        // 0x3a0da8
s32 phys_actor_can_act2(u8* a);        // 0x3a0db4
u32 phys_actor_ret0_a2(u8* a);         // 0x3a0dfc
u32 phys_actor_ret0_b2(u8* a);         // 0x3a0e04
u32 phys_actor_ret0_c2(u8* a);         // 0x3a0e0c
u32 phys_actor_ret0_d2(u8* a);         // 0x3a0e14
u32 phys_actor_ret0_e2(u8* a);         // 0x3a0e1c
u32 phys_actor_ret0_f2(u8* a);         // 0x3a0e24
u32 phys_actor_ret0_g2(u8* a);         // 0x3a0e2c
u32 phys_actor_ret0_h2(u8* a);         // 0x3a0e34
f32 creature_308_over2(u8* c, f32 v); // 0x3a2328
f32 creature_radius2(u8* c);      // 0x3a2530
f32 creature_tmpl_28_2(u8* c);    // 0x3a253c
u32 creature_tmpl_rel2(u8* c);    // 0x3a250c
void creature_sleep2(u8* c);      // 0x9a558
void creature_wake2(u8* c);       // 0x9a51c
}  // namespace gowc::game
