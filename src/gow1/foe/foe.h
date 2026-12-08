// SuperMedo God of War Collection PC - decompiled GOW1: later-game enemy / boss scripts and meters:
// SCR_ArcherShoot (archer_shoot.cpp, 0xe087c-0xe12bc), RegenHealthBar / Teleport, BalanceMeter, GrowTimer and
// the units after them up to 0xeac38.
#pragma once
#include "gowc/types.h"

namespace gowc::engine { struct C4Obj; struct Instance; struct ObjClass; struct Mat4; struct Vec4; }
namespace gowc::game { struct Game; }

namespace gowc::foe {

// shared helpers of the script commands (archer_shoot.cpp)
u8* handle_obj(u32 h);                       // the object of a handle (null: stale)
u8* cmd_obj(engine::C4Obj* o);               // the command's object (its handle at +0x60)
u8* cmd_data(engine::C4Obj* o);              // the command's data (+0x64)
f32 cmd_half(engine::C4Obj* o, u32 off);     // a half-float argument of the data

void scr_archer_shoot(engine::C4Obj* o);     // 0xe0ac8 SCR_ArcherShoot
void archer_shoot_run(engine::C4Obj* o);     // 0xe0bf4

// regen_bar.cpp (0xe12bc-0xe262c)
void enemy_meter_set(game::Game* g, s32 i, u32 v);   // a HUD enemy meter raised / pulsed, its state v
void regen_bar_free(void* p);                // 0xe12bc
void* regen_bar_alloc();                     // 0xe12ec
void scr_teleport(engine::C4Obj* o);         // 0xe16c0 SCR_Teleport
void scr_regen_health_bar(engine::C4Obj* o); // 0xe18b8 SCR_RegenHealthBar

// balance_meter.cpp (0xe2634-0xe2e24)
void balance_meter_defaults(u8* t);          // 0xe2634
void balance_meter_free(void* p);            // 0xe2a50
void* balance_meter_alloc();                 // 0xe2a80
void scr_balance_meter_right(engine::C4Obj* o);   // 0xe2bb4 SCR_BalanceMeterRight
void scr_balance_meter(engine::C4Obj* o);    // 0xe2c04 SCR_BalanceMeter

// grow_timer.cpp (0xe302c-0xe41a0; 0xe3158 / 0xe39dc / 0xe3d1c are A's)
void grow_state_free(void* p);               // 0xe30f8
void grow_char_free(void* p);                // 0xe3128
void grow_pool_destroy();                    // 0xe31d4
void grow_pool_create();                     // 0xe3210
void* grow_state_alloc();                    // 0xe3280
void grow_tell_gone(engine::C4Obj* o);       // 0xe32f0
void scr_grow_timer(engine::C4Obj* o);       // 0xe33f4 SCR_GrowTimer

// concussion.cpp (0xe49e0-0xe6814): concussion bursts
void concussion_state_free(void* p);         // 0xe4ac4
void concussion_tmpl_free(void* p);          // 0xe4af4
void concussion_pool_destroy();              // 0xe4ba0
void concussion_pool_create();               // 0xe4bdc
void* concussion_state_alloc();              // 0xe4c4c
// 0xe4f00 a burst of the Concussion template `tmpl` at `at`, owned by the handle `target`, its effect made in
// `level` (and `inner`, may be null); the effect's instance (null: none)
engine::Instance* concussion_burst(f32 damage, u32 target, engine::ObjClass* inner, engine::ObjClass* level,
                                   const void* tmpl, const engine::Mat4* at);
void scr_concussion_burst(engine::C4Obj* o); // 0xe54c4 SCR_ConcussionBurst
void concussion_blocked(void* creature, const void* tmpl, engine::Vec4 dir);   // 0xe49e0
f32 concussion_hit(void* creature, const void* state, const void* tmpl, engine::Vec4 dir);   // 0xe5eec

// timed_press.cpp (0xe6e88-0xe8094): TimedPress / RepeatPress button events
u32 stick_zone(const u8* pad);               // 0xe6e88
void timed_press_fail(engine::C4Obj* o);     // 0xe6ef0
void press_sound(const void* tmpl, const char* name, void* actor);   // 0xe7120
void timed_press_tmpl_free(void* p);         // 0xe726c
void repeat_press_tmpl_free(void* p);        // 0xe729c
void scr_reset_hud(engine::C4Obj* o);        // 0xe74c0 SCR_ResetHUD
void scr_timed_press(engine::C4Obj* o);      // 0xe7a54 SCR_TimedPress
void scr_repeat_press(engine::C4Obj* o);     // 0xe8094 SCR_RepeatPress

// sub_track.cpp (0xe8960-0xe9d9c): SubTrack, a burrowed creature tracking its target
void sub_track_tmpl_free(void* p);           // 0xe8bdc
void scr_sub_track(engine::C4Obj* o);        // 0xe8c88 SCR_SubTrack

}  // namespace gowc::foe
