// SuperMedo God of War Collection PC - decompiled GOW1: the enemy AI. The "Patrol" unit
// (0x39c0c-0x46c2c; its statics are game/hero_viewport.cpp) is the brain of every level enemy, and the
// "Enemy1" HFSM behaviour (0x363318-0x3669c8, create 0xdf5c0, enter 0xdf7f4) is the state machine that runs it.
//
// An Enemy1 HFSM owns one EnemyAi. On entering, the EnemyAi makes the enemy's creature from the AI1 tweak
// entry the behaviour data names (a plain creature, a BMI or the player's soldier form), places it on its
// "Site%d" patrol path and becomes the creature's listener (creature +0x19c) and brain (its combat
// controller's +0x38 points at EnemyAi::brain_vt).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"

namespace gowc::rope { struct Creature; }
namespace gowc::behavior { struct BehaviorType; }
namespace gowc::vfs { struct TemplateInstance; }
namespace gowc::foe { struct CombatCtl; }

namespace gowc::foe {

// an "AI1" tweak entry (0xb8 bytes; the template is made by game_templates.cpp's ai1_template_init 0x10a10,
// field names from its variable names)
struct Ai1Tweaks {
    u8 _hdr[0x14];                  // 0x00 vfs::TemplateInstance
    bep<vfs::TemplateInstance> soldier;   // 0x14 the "SoldierTemplate" entry (its +8 data: +0x80 the creature kind)
    bep<u8> dtree;                  // 0x18 the "DecisionTreeTemplate" entry's tree (its +0x14), or 0
    be<u16> inside_square_time;     // 0x1c ms
    be<u16> force_action_time;      // 0x1e ms
    be<u16> pass_force_act_time;    // 0x20 ms
    be<s16> block_mod;              // 0x22 "Block Modifier Tweaks" entry (-1: none)
    be<s32> soldier_ref;            // 0x24
    be<s32> hit_points;             // 0x28
    be<s32> max_hit_points;         // 0x2c
    be<f32> damage_mult;            // 0x30
    be<u32> abilities;              // 0x34 Climb 1, Balance 2, Fly 8, Swim 0x10, ...
    be<s32> dtree_ref;              // 0x38
    be<u32> auto_smash_time;        // 0x3c
    be<s16> ai_mode;                // 0x40 0..5
    u8 _42[2];
    be<f32> alert_radius;           // 0x44
    be<f32> visual_radius;          // 0x48
    be<f32> visual_degree;          // 0x4c
    be<f32> flight_height;          // 0x50
    be<f32> cull_radius;            // 0x54
    be<f32> scale_range;            // 0x58
    be<f32> scale_center;           // 0x5c
    be<f32> wander_speed;           // 0x60
    be<f32> chase_speed;            // 0x64
    be<f32> projectile_block;       // 0x68 percent
    be<f32> block;                  // 0x6c percent
    be<f32> prox_radius;            // 0x70
    be<f32> safe_zone_radius;       // 0x74
    be<f32> family_distract_time;   // 0x78
    be<u32> stamp;                  // 0x7c
    be<u32> flags;                  // 0x80 GoodGuy 1, Ignore AI Block 2, SwitchView 4, Don't Reaquire 8,
                                    //      Show Health Meter 0x40, Get Stuck 0x80, Has Second Radius 0x100,
                                    //      Ignore Hits 0x200, Has Grid 0x400, Omnipotent 0x800, Initial
                                    //      Underwater 0x10, No Turn Damp Cancel 0x1000
    be<u16> pause_time;             // 0x84
    be<u16> anticipate_jump_time;   // 0x86
    be<s16> first_contact_move;     // 0x88
    be<s16> search_move;            // 0x8a
    be<s16> timed_retaliate_move;   // 0x8c
    be<s16> world_idle_move;        // 0x8e
    be<u16> fight_radius;           // 0x90
    be<u16> second_fight_radius;    // 0x92
    u8 toward_mult;                 // 0x94
    u8 away_mult;                   // 0x95
    u8 frames_till_lost;            // 0x96
    s8 health_meter_idx;            // 0x97
    be<s16> id;                     // 0x98
    be<s16> level;                  // 0x9a
    be<s16> circle_threshold[6];    // 0x9c
    be<f32> circle_scale;           // 0xa8
    be<f32> circle_offset[3];       // 0xac
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Ai1Tweaks, ai_mode, 0x40);
GOWC_OFFSET(Ai1Tweaks, flags, 0x80);
GOWC_OFFSET(Ai1Tweaks, health_meter_idx, 0x97);
#pragma clang diagnostic pop
GOWC_SIZE(Ai1Tweaks, 0xb8);

// AI modes (Ai1Tweaks::ai_mode)
constexpr s16 kAiModeHunt = 0, kAiModeIdle = 1, kAiModeStatic = 2, kAiMode3 = 3, kAiMode4 = 4, kAiModeNone = 5;

// a patrol path ("Site%d"): its centre, its radius and the path object (0x18 bytes, mem::alloc)
struct PatrolSite {
    be<f32> center[3];      // 0x00
    be<f32> radius;         // 0x0c the largest distance of a point from the centre plus the point's width
    bep<u8> path;           // 0x10 the path object (find_named "Site%d"); +0x20 its header (+0x2e points)
    be<s32> width_field;    // 0x14 the offset of the per-point width in a point record (-1: none)
};
GOWC_SIZE(PatrolSite, 0x18);

// the AI (0x88 bytes): a behaviour listener (the base vtable 0x4d13f0, then 0x4d13b0) with a second base at
// +8, the creature brain (vtable 0x4d13dc)
struct EnemyAi {
    bep<const void> vt;             // 0x00 0x4d13b0
    bep<rope::Creature> creature;   // 0x04 the creature it drives (0 until entered)
    bep<const void> brain_vt;       // 0x08 0x4d13dc: what the creature's combat controller (+0x38) sees
    be<f32> _0c, _10, _14, _18;     // 0x0c 0 (scaled by 0.55 each time the target is not lost, 0x39c0c)
    be<u32> _1c;                    // 0x1c the "Patrol%d" path object (0x4090c), 0: none
    bep<Ai1Tweaks> tweaks;          // 0x20 the AI1 entry
    bep<u8> dtree;                  // 0x24 the decision tree in use (tweaks +0x18, or message 0x3fe's)
    bep<u8> dt_choice;              // 0x28 its last pick (0x13b78), 0: none
    bep<PatrolSite> site;           // 0x2c the patrol path
    be<u32> target;                 // 0x30 a handle: what it fights (0: none)
    be<u32> team;                   // 0x34 1 or 2: the instance team bits of its foes
    bep<u8> _38;                    // 0x38 a decision picked by 0xb7628
    be<s32> _3c;                    // 0x3c -1; the move a hit plays / a time in ms
    be<s32> _40;                    // 0x40 2
    be<u32> flags;                  // 0x44 bit 2: "Show Health Meter"
    be<f32> _48;                    // 0x48 1e30: the last distance to the target (0x39c0c)
    be<f32> _4c;                    // 0x4c 1
    be<f32> goal[3];                // 0x50 where it heads
    be<f32> _5c;                    // 0x5c a countdown (Family Distract Time)
    be<f32> projectile_block;       // 0x60 the tweak's, percent
    be<f32> block;                  // 0x64 the tweak's, percent
    be<u16> _68;                    // 0x68 a path point
    be<u16> _6a;                    // 0x6a the path point it heads for
    be<u16> _6c;                    // 0x6c the path point nearest the start (0xffff: no path)
    be<u16> mode;                   // 0x6e bits: 2 wander, 4 (initial), 8, 0x10 fight, 0x200, 0x400 hit
    be<u16> _70;                    // 0x70 a path point (0x3bb54)
    be<u16> _72;                    // 0x72 ms inside the fight square
    be<u16> _74;                    // 0x74
    be<u16> _76;                    // 0x76 ms since the last action
    be<s16> _78;                    // 0x78 the behaviour data's +8 (the patrol kind: 0..5)
    be<s16> patrol_num;             // 0x7a the "Patrol%d" number
    be<s16> site_num;               // 0x7c the "Site%d" number
    u8 _7e;                         // 0x7e rng_below(10) / (20)
    u8 _7f;                         // 0x7f 0
    u8 _80;                         // 0x80 0
    u8 _81;                         // 0x81 1
    u8 _82;                         // 0x82 0; 1 while the owner's +0xf8 is held at 0
    u8 _83;                         // 0x83 0
    u8 grid_cell;                   // 0x84 0xff: none
    u8 slot;                        // 0x85 its g_hero_statics slot (0xff: none)
    u8 _86;                         // 0x86
    u8 _87;
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(EnemyAi, tweaks, 0x20);
GOWC_OFFSET(EnemyAi, goal, 0x50);
GOWC_OFFSET(EnemyAi, mode, 0x6e);
GOWC_OFFSET(EnemyAi, site_num, 0x7c);
GOWC_OFFSET(EnemyAi, grid_cell, 0x84);
#pragma clang diagnostic pop
GOWC_SIZE(EnemyAi, 0x88);

// ---- enemy_ai.cpp
void enemy_ai_construct(EnemyAi* a);                       // 0x3bbc4 / 0x3bdd8
void enemy_ai_destruct(EnemyAi* a);                        // 0x3fe60 (slot 0)
void enemy_ai_init(EnemyAi* a, engine::Obj* owner, s32 site, s32 ai1_ref, s16 stance_a0);   // 0x3ef60
void enemy_ai_set_team(EnemyAi* a);                        // 0x3edfc
void enemy_ai_set_target(EnemyAi* a, u32 handle);          // 0x3e7c8
void enemy_ai_set_site(EnemyAi* a, s32 site);              // 0x3d950
void enemy_ai_reroll(EnemyAi* a);                          // 0x3ae14
void enemy_ai_wander(EnemyAi* a);                          // 0x3ae50
void enemy_ai_set_group(EnemyAi* a, u8* group);            // 0x3ada8
void enemy_ai_hit_move(EnemyAi* a, s32 move, s32 stop);    // 0x3b0e4
void enemy_ai_take_damage(EnemyAi* a, s32 amount);         // 0x3b198
void enemy_ai_family_timer(EnemyAi* a);                    // 0x3b2cc
void enemy_ai_head_to(EnemyAi* a, engine::Vec4 p);         // 0x3bb54
void enemy_ai_resume(EnemyAi* a);                          // 0x3b5b8
void enemy_ai_release(EnemyAi* a, u32 keep);               // 0x3ab28
void enemy_ai_stand(EnemyAi* a);                           // 0x3b5e0
u8* enemy_ai_group(EnemyAi* a);                            // 0x39dc8
void enemy_ai_gone(EnemyAi* a);                            // 0x3b4c0
void enemy_ai_stop_move(EnemyAi* a);                       // 0x3a854
s32 enemy_ai_can_fight(EnemyAi* a, u8* foe);               // 0x3a200
void enemy_ai_snap_home(EnemyAi* a);                       // 0x3c6f0 message 0x40e
void enemy_ai_destroy(EnemyAi* a);                         // 0x3fb6c (slot 1)
void enemy_ai_health_meter_off(EnemyAi* a);                // (inlined in 0x3fe60 and the Enemy1 root)
void enemy_ai_think(EnemyAi* a);                           // 0x4503c a tick
void enemy_ai_patrol_off(EnemyAi* a, u32 resume);          // 0x40d90
void enemy_ai_patrol_from(EnemyAi* a, s16 num);            // 0x4090c
void enemy_ai_first_contact(EnemyAi* a);                   // 0x3f400
u16 site_nearest(f32 width, PatrolSite* s, engine::Vec4 p);   // 0x45c98 the path point nearest p
void enemy_ai_post_411(EnemyAi* a);                        // 0x3a9b8
void enemy_ai_go_point(EnemyAi* a, u16 point, u16 next);   // 0x40b88
void enemy_ai_distract_tick(EnemyAi* a);                   // 0x3aa0c
void enemy_ai_steer(EnemyAi* a, engine::Vec4 move, engine::Vec4 look, engine::Vec4 face);   // 0x4049c

// ---- enemy_steer.cpp (steering and the path walk)
s32 enemy_ai_stuck(EnemyAi* a, engine::Vec4 pos, engine::Vec4 goal);              // 0x39c0c
void enemy_ai_jump_after(f32 after, EnemyAi* a);                                   // 0x39ef4
s32 enemy_ai_hit_wait_done(EnemyAi* a);                                            // 0x3a0d8
s32 enemy_ai_can_reach(EnemyAi* a, u8* foe);                                       // 0x3a2fc
s32 enemy_ai_report_soft();                                                        // 0x3a3dc
engine::Vec4* enemy_ai_goal_point(engine::Vec4* out, EnemyAi* a);                  // 0x3a7c4
s32 enemy_ai_path_slot(EnemyAi* a, u16 from, u16 to);                              // 0x3ac98
void enemy_ai_toward(EnemyAi* a, engine::Vec4 t, f32* dist, engine::Vec4* raw, engine::Vec4* dir,
                     engine::Vec4* pos);                                           // 0x40140
s32 enemy_ai_steer_to(EnemyAi* a, engine::Vec4 p, engine::Vec4* move, engine::Vec4* look, s32 brake);   // 0x425b8
s32 enemy_ai_path_step(EnemyAi* a, engine::Vec4* move, engine::Vec4* look, u16 target);                 // 0x43a70
void enemy_ai_walk_path(EnemyAi* a);                                               // 0x434cc mode 0x40
void enemy_ai_patrol_step(EnemyAi* a);                                             // 0x42fc8 mode 0x20
void enemy_ai_steer_surface(EnemyAi* a, engine::Vec4* move, engine::Vec4* look, engine::Vec4 goal,
                            engine::Vec4 pos);                                     // 0x4377c

// ---- enemy_attack.cpp (the fight steering)
void enemy_ai_fight_square(f32 dist, EnemyAi* a, u8* foe);                         // 0x3c898
s32 enemy_ai_target_far(EnemyAi* a);                                               // 0x3d7c8
void enemy_ai_grid_place(EnemyAi* a);                                              // 0x3ce3c
s32 enemy_ai_can_act(EnemyAi* a);                                                  // 0x3aea0
s32 enemy_ai_act(EnemyAi* a);                                                      // 0x3dd2c
void enemy_ai_grid_clock(f32 radius, f32 len, EnemyAi* a, u8* grid, engine::Vec4 pos);   // 0x3e220
s32 enemy_ai_toward_site(EnemyAi* a, engine::Vec4* move, engine::Vec4* look, engine::Vec4 p);   // 0x44418
void enemy_ai_grid_step(f32 radius, EnemyAi* a, u8* grid, engine::Vec4* move, engine::Vec4* look,
                        engine::Vec4 pos);                                         // 0x444ac
void enemy_ai_fight_step(EnemyAi* a, u8* foe);                                     // 0x4498c mode 0x10
s32 enemy_ai_block(EnemyAi* a, u32 who, s16 move, s16 ctx);                        // 0x3bf1c (slot 7)
s32 enemy_ai_away_tick(EnemyAi* a);                                                // 0x3b808 state 0x10c

// ---- enemy_sight.cpp (the look around)
s32 enemy_ai_report_seen();                                                        // 0x3bd08
void enemy_ai_look(EnemyAi* a, u8* foe, u16 mode);                                 // 0x40e7c
void enemy_ai_look_grid(EnemyAi* a, u8* foe, u16 mode);                            // 0x41758
void enemy_ai_debug_mark(f32 height, engine::Vec4 p);                              // 0x3ccdc

// ---- enemy_path.cpp (the path search)
void enemy_path_find(f32 width, PatrolSite* s, u16 from, u16 to, be<u16>* out);   // 0x466f8
void patrol_site_destruct(PatrolSite* s);                                          // 0x45b94 (nothing)
u16 enemy_path_next(f32 width, PatrolSite* s, u16 from, u16 to);                  // 0x46830

// ---- the Enemy1 behaviour (enemy1.cpp)
void* enemy1_create(behavior::BehaviorType* t);            // 0xdf5c0

}  // namespace gowc::foe
