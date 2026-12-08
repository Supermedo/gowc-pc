// SuperMedo God of War Collection PC - decompiled GOW1: the "Player" behaviour (Kratos). The hero instance's
// HFSM makes a Player (0x200 bytes, vtable 0x4d3228): a listener that owns the hero creature, the pad brain
// that drives it, and five states.
#pragma once
#include "gow1/core/behavior_types.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/orb/effect_handle.h"

namespace gowc::engine {
struct Actor;
}
namespace gowc::rope {
struct Creature;
}

namespace gowc::game {

// the fight grid (0x78 bytes, vtable 0x4d2ae0; registered in 0x560a48 while it lives; hero_grid.cpp): 11 x 11
// cells of 32 units placed around a creature each think
struct WatchedXform {
    bep<const void> vt;           // 0x00
    engine::Mat4 m;               // 0x04 identity; rows 0 / 2 the grid's plane, row 1 up, row 3 its corner
    be<u32> _44;                  // 0x44 0
    be<u32> flags;                // 0x48 0 | 0x10000000
    be<u32> _4c, _50;             // 0x4c 0
    be<u32> cells[4];             // 0x54 bit i: cell i (row * 11 + column) has no path point (blocked)
    be<u32> hidden[4];            // 0x64 bit i: cell i is behind a blocked cell as seen from the centre
    be<u32> stamp;                // 0x74 the site cache's change frame it was built at (0: on a joint;
                                  //      not set by the constructor)
};
GOWC_SIZE(WatchedXform, 0x78);
// (its functions 0xd8e8c / 0xd921c / 0xda998 / 0xdac14 are foe/)
void watched_xform_construct(WatchedXform* w);   // 0xd97b8
s32 grid_column_of(const WatchedXform* w, engine::Vec4 p);          // 0xda0a4 actor_grid.cpp
s32 grid_row_of(const WatchedXform* w, engine::Vec4 p);             // 0xda15c actor_grid.cpp
void actor_grid_mark(engine::Actor* a, WatchedXform* w);            // 0x60a8c actor_grid.cpp
void actor_minigame_tick(engine::Actor* a);                         // 0x60248 actor_grid.cpp
u8* ai_brain_alloc(u32 size);                     // 0xd4eb0 an AI brain (0x30 bytes, pool)
void ai_brain_construct(u8* brain);              // 0xd497c
void watched_xform_register(WatchedXform* w);    // 0xd8dd4
void watched_xform_unregister(WatchedXform* w);  // 0xd8df4

// the water effects that follow the hero: "gobubpart" bubbles at six joints (0x2c bytes) and "goRipples"
// at the pelvis (0x1c bytes); +4 is the effect instance's first class 19 object
struct HeroBubbles {
    bep<engine::Instance> fx;     // 0x00 the "gobubpart" instance
    bep<engine::Obj> emitter;     // 0x04 its class 19 object (+0x180 callback 0xd5c04, +0x184 this)
    be<s32> joints[6];            // 0x08 lMetatarsal, rMetatarsal, pelvis, lwrist, rwrist, neck
    be<f32> _20;                  // 0x20 0
    bep<rope::Creature> creature; // 0x24
    be<u32> _28;                  // 0x28 0
};
GOWC_SIZE(HeroBubbles, 0x2c);
struct HeroRipples {
    bep<engine::Instance> fx;     // 0x00 the "goRipples" instance
    bep<engine::Obj> emitter;     // 0x04 its class 19 object
    bep<rope::Creature> creature; // 0x08
    be<s32> pelvis;               // 0x0c the "Pelvis" joint
    be<u32> _10;                  // 0x10 0
    u8 _14[8];
};
GOWC_SIZE(HeroRipples, 0x1c);

// the pad brain the hero creature runs on (0x38 bytes; base vtable 0x4d2aa8, then 0x4d2a88)
struct PlayerBrain {
    bep<const void> vt;           // 0x00
    be<u32> _04;                  // 0x04
    be<u32> _08[4];               // 0x08 0
    be<u32> _18;                  // 0x18 0 (slot 4)
    be<u32> _1c;                  // 0x1c 0
    bep<struct HeroBubbles> bubbles;   // 0x20 (slot 2)
    bep<struct HeroRipples> ripples;   // 0x24 (slot 2)
    be<f32> _28, _2c;             // 0x28 the creature's template +0x24c / +0x250 (slot 4)
    bep<engine::Obj> node;        // 0x30 an empty class 26 node (slot 2)
    be<u32> _34;                  // 0x34
};
GOWC_SIZE(PlayerBrain, 0x38);

// the Player's listener (vtable 0x4d1f38 over the listener base 0x4d13f0): Kratos himself
struct PlayerCtl {
    bep<const void> vt;           // 0x000
    bep<rope::Creature> creature; // 0x004 the hero creature (0x33c, rope/creature.h)
    bep<void> joints;             // 0x008 a 0x108-byte joint matrix set on the pads (rope_joint_set_construct)
    be<u32> _0c;                  // 0x00c 0
    u8 _10[0x60];                 // 0x010
    be<u16> head_joint;           // 0x070 the model's "head" joint
    be<u16> _72;                  // 0x072 the creature template's +0x270
    bep<engine::Obj> body;        // 0x074 a class 26 node (flags 0x400)
    be<u32> _78, _7c;             // 0x078 0
    bep<engine::Instance> target; // 0x080 the "goTargetLK" instance (deactivated)
    be<u32> target_off;           // 0x084 1
    be<u32> _88;                  // 0x088 the root state's message 0x41e argument
    u8 _8c[0x0c];                 // 0x08c
    WatchedXform xform;           // 0x098 the hero's fight grid; the creature's slot-15 object points at it (+8)
    orb::BoneWeights bones;       // 0x110 the model's bone lengths
    u8 _1b0[0x14];                // 0x1b0
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(PlayerCtl, head_joint, 0x70);
GOWC_OFFSET(PlayerCtl, xform, 0x98);
GOWC_OFFSET(PlayerCtl, bones, 0x110);
#pragma clang diagnostic pop
GOWC_SIZE(PlayerCtl, 0x1c4);

// the state at Player +0x1cc (the one the enter and the 0x3f7 message reset)
struct PlayerMoveState : engine::HfsmState {
    be<u32> _04;                  // 0x04 0
    be<s32> _08;                  // 0x08 -1
    be<s32> _0c;                  // 0x0c -1 (its exit puts the creature's speeds back when set)
    bep<engine::HfsmState> parent;   // 0x10
};
GOWC_SIZE(PlayerMoveState, 0x14);

struct PlayerIdleState : engine::HfsmState {   // Player +0x1e0, the first state
    be<u32> _04;                  // 0x04 0
    bep<engine::HfsmState> parent;   // 0x08 the move state
};
struct PlayerState1ec : engine::HfsmState {
    be<u32> _04;
    bep<engine::HfsmState> parent;   // 0x08 the root
};

struct Player : engine::Behaviour {
    PlayerCtl ctl;                   // 0x004
    engine::HfsmState root;          // 0x1c8
    PlayerMoveState move;            // 0x1cc
    PlayerIdleState idle;            // 0x1e0
    PlayerState1ec s1ec;             // 0x1ec
    engine::HfsmChildState s1f8;     // 0x1f8
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Player, root, 0x1c8);
GOWC_OFFSET(Player, idle, 0x1e0);
GOWC_OFFSET(Player, s1f8, 0x1f8);
#pragma clang diagnostic pop
GOWC_SIZE(Player, 0x200);

void player_bind(PlayerCtl* p, engine::Obj* owner);   // 0x7b2c8
void player_ctl_construct(PlayerCtl* p);              // 0x751b0
void* player_create(behavior::BehaviorType* t);       // 0xe03d0 the behaviour type's create slot
u32 player_item_level(PlayerCtl* p, u32 item);        // 0x716b0 a magic's (3..7) level, else 0
void player_items_frame(PlayerCtl* p);              // 0x7a958 the item levels follow the game's levels
bool player_magic_level_up(PlayerCtl* p);          // 0x7174c
void player_item_add(PlayerCtl* p, u32 stat, s32 count, s32 b);   // 0x7346c
bool player_all_upgraded(PlayerCtl* p);              // 0x71790 (trophy 0x1e)
s32 game_var0();                                      // 0x3999c the first global game var
// a byte of the PS3's player block at 0x53a710 + off (0x53a710..0x53ae10): the stats tweaks, the player's
// state (+0x394) and the globals after it, each its own global here (fatal for an offset with none)
u8* player_block_at(u32 off);
void player_control_tween(u8* js, f32 blend, const engine::Mat4* turn);   // 0x7b76c (js: PlayerCtl::joints)

// player_frame.cpp: the hero's frame pieces
void player_frame(PlayerCtl* p, u32 arg);            // 0x7a3a4 (player.cpp)
void player_levels_refresh(PlayerCtl* p);            // 0x765b0
void player_stick_shake(PlayerCtl* p);               // 0x7222c
void player_hint(PlayerCtl* p, u32 n);               // 0x72670
void player_hint_10(PlayerCtl* p);                   // 0x72764
void player_magic_pick(PlayerCtl* p, u32 m);         // 0x728c8
void player_magic_select(PlayerCtl* p);              // 0x7299c
void player_hit_counter(PlayerCtl* p);                // 0x72c20
void player_berserk_blade(PlayerCtl* p);              // 0x784d0 player_frame.cpp
void player_hud(PlayerCtl* p);                       // 0x76928 player_frame.cpp the HUD fed
void player_rage_frame(PlayerCtl* p);                // 0x77f08 player_frame.cpp
void player_context_prompt(PlayerCtl* p);            // 0x72370 player_frame.cpp
void player_rage_set(PlayerCtl* p, u32 on);          // 0x77c6c
void player_rage_add(PlayerCtl* p, f32 v);           // 0x72168 the rage meter moved
s32 player_bar_changed(PlayerCtl* p);                // 0x72148 player_frame.cpp
void player_set_orbs(PlayerCtl* p, s32 n);            // 0x727a4
void player_give_orbs(PlayerCtl* p, s32 n, s32 msg);  // 0x72874
void player_targets(PlayerCtl* p);                   // 0x797cc player_targets.cpp
void player_commands(PlayerCtl* p);                   // 0x73a8c
void player_low_health(PlayerCtl* p);                 // 0x72a74
void player_grid_place(PlayerCtl* p);                // 0x7a094

void controls_lock_set(s32 which, s32 on);   // 0x39a5c (player.cpp)
void cam_controls_hold(s32 frames);          // 0x519d0 (hero_camera.cpp)

}  // namespace gowc::game
