// SuperMedo God of War Collection PC - decompiled GOW1: the creature actor (bar_soldier.cpp), shared with the
// creatures derived from it (bmi.cpp).
#pragma once
#include "gow1/game/actor.h"

namespace gowc::engine {
struct CollHit;
}

namespace gowc::rope {

// the creature (0x340 bytes, vtable 0x4d2098)
struct Creature : engine::PhysActor {
    engine::Vec4 _248;                  // 0x248 0 (reset); .z: the sideways lean the stand-up picks its clip by
    engine::Vec4 hit_dir;               // 0x258 where the last hit came from (slot 21)
    be<f32> hit_amount;         // 0x268
    be<s32> hit_by;             // 0x26c
    be<f32> health;             // 0x270
    be<f32> health_max;         // 0x274 30
    be<u32> _278;               // 0x278 0; the rope held (a handle, 0x92de8)
    be<f32> rope_dist;          // 0x27c the hold's distance along the rope
    be<u32> _280;               // 0x280
    be<s32> rope_anchor;        // 0x284 the hold's anchor on the rope (-1: none)
    be<f32> _288, _28c, _290, _294, _298, _29c;   // 0x288 0 (reset)
    be<f32> timer;              // 0x2a0 time in the current move
    be<f32> _2a4;               // 0x2a4 0 (reset)
    be<f32> _2a8, _2ac;         // 0x2a8 0 (init)
    be<f32> _2b0, _2b4, _2b8, _2bc;   // 0x2b0 0 (reset)
    be<u32> flags;              // 0x2c0
    be<u32> flags2;             // 0x2c4 8: the stand-up goes through 0x8fe5c
    be<u32> _2c8[12];           // 0x2c8 0 (init)
    be<u32> _2f8;               // 0x2f8 low bits cleared (& 0xffffe008) by the init
    bep<vfs::TemplateInstance> tmpl;   // 0x2fc the soldier's template entry (+8: its data)
    bep<u8> anim_ctl;           // 0x300 0x208 bytes (0xcd02c); +0x4c the clip playing, +0x58 its id
    bep<u8> stance;             // 0x304 0xe8 bytes (0xbcdb0, "ANIStand"); +0xd8 u16 the move code
    bep<u8> _308;               // 0x308 0x1c bytes (0xd7c48)
    bep<u8> _30c;               // 0x30c
    bep<u8> _310;               // 0x310
    bep<u8> aura;               // 0x314 0x78 bytes (0xbdec4) while mode bit 0 is set
    bep<u8> brain;              // 0x318 the controller handed to the init
    bep<engine::Node> spawned;          // 0x31c an object spawned on the soldier (0x40c drops it)
    be<s16> _320, _322;         // 0x320 -1
    be<f32> _324, _328;         // 0x324 0
    be<s16> joint_a, joint_b;   // 0x32c
    be<f32> aim, aim_to;        // 0x330 the look-at joint's blend, and where it eases to (cleared each frame)
    u8 mode;                    // 0x338 bit 0: aura, bit 1: the mini-game circle
    u8 _339;                    // 0x339 0xff (reset); counts the calls between two bleeds
    u8 _33a[2];
};
// GOW2's creature (0x3fc bytes, src/gow2/game/creature2.cpp) has its own layout past the physics actor; it is not
// written here yet, so the checks are GOW1's only (the struct still compiles in gow2 for files that include it).
#if GOWC_GAME == 1
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Creature, health, 0x270);
GOWC_OFFSET(Creature, timer, 0x2a0);
GOWC_OFFSET(Creature, flags, 0x2c0);
GOWC_OFFSET(Creature, tmpl, 0x2fc);
GOWC_OFFSET(Creature, brain, 0x318);
GOWC_OFFSET(Creature, mode, 0x338);
#pragma clang diagnostic pop
GOWC_SIZE(Creature, 0x33c);   // the pool hands out 0x340
#endif

extern const engine::ActorFn k_creature_vt[];   // 0x4d2098

// the grab search's result (creature_grab.cpp; 0x53aecc, filled by the report 0x91e64)
struct GrabSearch {
    be<u32> hit;                // 0x00 the shape's owner the best grab was found on
    be<u32> found;              // 0x04 the object to grab (0: none)
    engine::Vec4 center;        // 0x08 the sphere's centre
    engine::Vec4 facing;        // 0x18 the creature's forward (-row 2)
    be<f32> _28;                // 0x28 a timer: the tied move (tie bit 4) adds the step, cleared by the grab
    engine::Vec4 normal;        // 0x2c the grab's normal (its joint's row 2)
    engine::Vec4 point;         // 0x3c the grab point
    engine::Vec4 _4c;           // 0x4c
    be<s32> joint;              // 0x5c the grab joint (-1: a shape corner)
    be<u32> index;              // 0x60 the joint's index in the object's list
};
GOWC_SIZE(GrabSearch, 0x64);
extern GrabSearch g_grab_search;   // 0x53aecc
extern engine::Vec4 g_tied_point;  // 0x53af30 the point a creature holding on is put at (0x90ec0)
u32 creature_grab_search(Creature* c);                   // 0x90314
void creature_grab_take(Creature* c, u8* obj, engine::Vec4 n, engine::Vec4 p, s32 joint, s32 alt);   // 0x9048c
s32 creature_grab_report();                               // 0x91e64 the search's collision report
engine::Vec4* creature_tied_step(engine::Vec4* out, Creature* c, engine::Vec4 d);   // 0x90764
void creature_tie_move(Creature* c);                      // 0x90984
void creature_set_mode(Creature* s, u8 m);                // 0x81754 bar_soldier.cpp
void creature_try_grab(Creature* c, engine::Vec4 d);      // 0x90bc0
engine::Vec4* creature_hold_move(engine::Vec4* out, Creature* c, engine::Vec4 d, engine::Vec4 push);   // 0x90ec0
engine::Vec4* creature_rope_move_to(engine::Vec4* out, Creature* c, engine::Vec4 p);   // 0x925b4
void creature_rope_move(Creature* c);                     // 0x92a40
void creature_rope_update(Creature* c);                   // 0x92c74
void creature_rope_let_go(Creature* c, u32 fall);         // 0x92d10
u32 creature_rope_grab(Creature* c, u32 h, f32 dist);     // 0x92de8

// the rope climb's state (creature_climb.cpp; 0x53af40)
struct SkinnedRope;
struct RopeClimb {
    be<s32> step;               // 0x00 the climb's step (-1..: picks the still move, creature_rope_move)
    bep<SkinnedRope> rope;      // 0x04 the rope held (the search skips it)
    engine::Vec4 point;         // 0x08 the rope search's point
    be<u32> found;              // 0x18 the rope found (a handle)
    be<f32> dist;               // 0x1c its closest point's distance along it
    be<f32> time;               // 0x20 time on the rope (counted while state bit 31 is set; 0 at the catch)
    engine::Vec4 row0;          // 0x24 the creature's transform rows 0 / 2 at the catch
    engine::Vec4 row2;          // 0x34
    engine::Vec4 up;            // 0x44 the rope's direction at the hold (the climb's up)
    be<s32> phase;              // 0x54 the swing's quarter (0..3, 0x93e44: only goes up, 3 wraps to 0)
};
GOWC_SIZE(RopeClimb, 0x58);
extern RopeClimb g_rope_climb;   // 0x53af40
s32 rope_search_report();                                 // 0x92efc
engine::Vec4* creature_rope_leap(engine::Vec4* out, Creature* c, engine::Vec4 a, engine::Vec4 p);   // 0x93094
void creature_rope_catch(Creature* c, u32 mask);          // 0x93640
void creature_rope_set_xform(Creature* c, engine::Vec4 p);   // 0x93ae4
void creature_wall_set(Creature* c, u32 fresh, u32 side); // 0x9543c
void creature_wall_start(Creature* c);                    // 0x95770
void creature_drop_from_wall(Creature* c);                // 0x95958
engine::Vec4* creature_wall_drop_step(engine::Vec4* out, Creature* c, engine::Vec4 p);   // 0x95980
f32 creature_wall_anim(f32 spd, Creature* c);             // 0x95b7c
engine::Vec4* creature_rope_climb(engine::Vec4* out, Creature* c, engine::Vec4 d, engine::Vec4 face);   // 0x93e44

// creature_wall.cpp
void creature_fall_move(Creature* c);                     // 0x97a78
void creature_land_move(Creature* c);                     // 0x97c68
void creature_wall_fall_step(Creature* c, engine::Vec4 p);   // 0x97e58
engine::Vec4* creature_wall_catch(engine::Vec4* out, Creature* c, engine::Vec4 p, engine::Vec4 d);   // 0x95ec8
engine::Vec4* creature_wall_move(engine::Vec4* out, Creature* c, engine::Vec4 d, engine::Vec4 face,
                                 engine::Vec4 off);   // 0x972ec
s32 plunge_report();                                      // 0x97c0c
void creature_touch_down(Creature* c);                    // 0x97d4c
engine::Vec4* creature_jump_collide(engine::Vec4* out, Creature* c, engine::Vec4 p);   // 0x97fc8
u32 creature_plunge_path(f32 t1, f32 t2, Creature* c, engine::Vec4 p);   // 0x981d8
void creature_plunge(Creature* c);                        // 0x98408
u32 creature_plunge_check(Creature* c, engine::Vec4 p);   // 0x9854c
engine::Vec4* creature_jump_ground_step(engine::Vec4* out, Creature* c, engine::Vec4 p);   // 0x98674
void creature_jump_face(Creature* c, engine::Vec4 p);     // 0x98cc8
engine::Vec4* creature_jump_move(engine::Vec4* out, Creature* c, engine::Vec4 d, engine::Vec4 off);   // 0x98ed8

// bar_soldier.cpp
void creature_stand(Creature* s, u32 how);                // 0x81a9c
void creature_get_up(Creature* s);                        // 0x80bec
void creature_knock_down(Creature* s);                    // 0x80cd4
void creature_land_plain(Creature* c);                    // 0x85ae8
void creature_default_box(Creature* s);                  // 0x83c4c
s32 creature_check_ledge(Creature* c);                    // 0x85450
engine::Vec4* creature_step(engine::Vec4* out, Creature* c, engine::Vec4 p);   // 0x85e58

void creature_construct(Creature* s, engine::Obj* owner, vfs::TemplateInstance* t, u8* brain, u32 woken);   // 0x84abc / 0x84b60
u32 creature_update(Creature* c, u32 arg);               // 0x886b4 (vtable slot 2)
void creature_destruct(Creature* s);                     // 0x81440 / 0x82ac0
void creature_set_health(f32 h, Creature* s);            // 0x819e8
void creature_release_spawned(Creature* s, u32 keep);    // 0x84058
engine::Node* creature_spawn_object(Creature* c);        // 0x84c04
engine::Vec4* creature_slide_move(engine::Vec4* out, Creature* c, engine::Vec4 p);   // 0x8fbd0
void creature_begin_slide(Creature* c);                  // 0x8fe5c
void creature_dying_frame(Creature* c);                  // 0x8ffa0
void instance_set_c30_value(f32 v, void*, engine::Instance* in);   // 0x8c364
void bar_meter_show(u8* o);                              // 0x8c2b4
void bar_meter_hide(u8* o);                              // 0x8c30c
void bar_meter_next_stage(u8* o);                        // 0x8c3cc
void bar_meter_lose(u8* o, s32 n);                       // 0x8c3ec
void bar_meter_pick_prompt(u8* o, u32 pressed);          // 0x8c414
void bar_meter_set_model_mode(u8* o);                    // 0x8c558
u32 bar_meter_count(u8* o);                              // 0x8c5ac
u32 bar_meter_level(u8* o);                              // 0x8c62c
// creature_walltest.cpp
// the actor push-out state (0x53a070; body_push_test / body_push_report)
struct BodyPush {
    be<u32> flag;               // 0x00 set by body_report_mark (a bitfield0 bit 6 material was crossed)
    bep<engine::Actor> actor;   // 0x04 the actor being pushed
    bep<engine::Actor> skip;    // 0x08 the actor it is tied to (not pushed against)
    engine::Vec4 base;          // 0x0c its base (position less point.y up row 1)
    be<f32> radius;             // 0x1c size.x / 2
    be<f32> height;             // 0x20 size.y
};
GOWC_SIZE(BodyPush, 0x24);
extern BodyPush g_body_push;   // 0x53a070
void actor_note_hit(engine::Actor* a, engine::CollHit* hit);                     // 0x46c2c
s32 body_report_mark();                                                          // 0x46d14
s32 body_report_wall();                                                          // 0x46d6c
u32 body_push_test(engine::Actor* c, engine::Vec4* p);                           // 0x46dd0
u32 body_ray(engine::Actor* c, engine::Vec4* p, engine::Vec4 d);                 // 0x4798c
u32 body_wall_test(engine::Actor* c, engine::Vec4* p, u32 mask);                 // 0x47b58
u32 body_ray_pair(engine::Actor* c, engine::Vec4* p, engine::Vec4 a, engine::Vec4 b);   // 0x48060
u32 creature_body_test(engine::Actor* c, engine::Vec4* p, u32 mask, s32 woken);  // 0x482ec
u32 creature_ceiling_test(engine::Actor* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot);   // 0x48d90
u32 creature_ground_test(engine::Actor* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot);    // 0x49370
s32 body_push_report();                                                          // 0x4b008
void creature_ladder_fit(engine::Actor* c, engine::Vec4* p);                     // 0x49ac4
u32 creature_feet_test(engine::Actor* c, engine::Vec4* p, engine::Vec4 from, be<f32>* dot);   // 0x49eb4
u32 creature_water_test(engine::Actor* c, engine::Vec4* p, engine::Vec4 from, f32 h, u32 unused, u32 keep);   // 0x4a3dc
u32 creature_climb_test(engine::Actor* c, engine::Vec4* p);                      // 0x4a6a8
u32 creature_corner_test(engine::Actor* c, engine::Vec4* p, u32 side);           // 0x4a984
u32 wall_ray_pair(const engine::Vec4* pts, engine::CollHit* hits, u32* mats, u32 flags);   // 0x4ad0c
void walltest_nop();   // 0x46d64 (no callers)
u32 creature_cling_test(engine::Actor* c, engine::Vec4* p, engine::Vec4 from);   // 0x4b770
u32 creature_side_test(engine::Actor* c, engine::Vec4* p, engine::Vec4 from, u32 ledge, u32 back, u32 stop);   // 0x4cd64
engine::Vec4* creature_ride(engine::Vec4* out, engine::Actor* c, engine::Vec4 v);   // 0x4ddb4
u32 creature_land_test(engine::PhysActor* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot);   // 0x4c90c

}  // namespace gowc::rope
