// SuperMedo God of War Collection PC - decompiled GOW1: the combat controller's layout as code
// reads it (the "CombatFile" unit 0xca234-0xd906c; A's game/combat_ctl.cpp makes and stops it and keeps a
// private copy of the same layout as gowc::game::CombatCtl) and the move events it runs (combat_events.cpp).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine { struct C4Obj; struct Actor; struct CollHit; struct InstanceDef; struct Model; struct ObjClass; }

namespace gowc::foe {

// one event of a move (the move's +0x0a: offset of a table of 4-byte entries whose first u16 is the offset of
// the event from the entry; +0x16: how many)
struct CombatEvent {
    be<u32> hash;           // 0x00 a name hash (sound / effect / joint, by action)
    be<u16> arg_b;          // 0x04 a half-float argument
    be<u16> arg_a;          // 0x06 a half-float argument
    be<u16> start;          // 0x08 the window in the move, 0..65535
    be<u16> end;            // 0x0a
    be<s16> param;          // 0x0c a template entry / count (-1: none)
    s8 chance;              // 0x0e percent
    u8 action;              // 0x0f 0..48
    u8 condition;           // 0x10 0..6
    s8 difficulty;          // 0x11 lowest difficulty it runs at
    u8 flags;               // 0x12 1: param through the Translate template, 2: only near the target
    u8 _13;
};
GOWC_SIZE(CombatEvent, 0x14);   // at least (the records are packed by offset)

// a move choice (a "link"): the conditions under which a move (+0x06, an index of the combat file's moves) can
// be picked, from a move's follow-up table (move +0x06 offset, +0x14 count) or the combat file's eight sets
struct CombatLink {
    be<u32> flags;          // 0x00 matched against the creature's state bits (0xc9c60) and the conditions below
    be<u16> start;          // 0x04 the window in the playing move, 0..65535
    be<s16> move;           // 0x06 the move (-1: none, -2: not queued)
    be<u16> end;            // 0x08
    be<u16> start_at;       // 0x0a where the move starts, 0..65535
    be<s16> range_lo;       // 0x0c
    be<s16> range_hi;       // 0x0e
    be<s16> health_lo;      // 0x10 the creature's +0x164 (as an integer)
    be<s16> health_hi;      // 0x12
    be<s16> mode;           // 0x14 the listener's mode (slot 3), -1: any
    be<s16> b;              // 0x16
    be<s16> a;              // 0x18
    be<s16> who;            // 0x1a
    s8 kind;                // 0x1c
    u8 _1d;                 // 0x1d
    u8 _1e[2];
    s8 x;                   // 0x20
    s8 difficulty;          // 0x21 lowest difficulty
};
GOWC_SIZE(CombatLink, 0x24);   // 0x22 used (records are reached by offset)

struct CombatCtl {
    be<f32> _00[4];               // 0x00
    be<f32> _10[4];               // 0x10
    be<f32> _20, _24;             // 0x20
    be<u32> _28;                  // 0x28
    be<f32> _2c;                  // 0x2c 1 (set by a hit)
    be<f32> _30, _34;             // 0x30 set by event 14 (args a, b); a hit: 1, 0
    bep<u8> move_slot;            // 0x38
    bep<u8> combat_file;          // 0x3c the creature's CombatFileSet instance (+0x30 flags it adds)
    bep<engine::InstanceDef> held_def;   // 0x40
    bep<const CombatEvent> event; // 0x44 set by event 24 (cleared every update)
    bep<engine::Actor> creature;  // 0x48 the owner
    bep<const CombatLink> playing;   // 0x4c the link of the move playing (null: none)
    be<s32> _50;                  // 0x50 -1
    bep<u8> move;                 // 0x54 the move
    be<s32> move_id;              // 0x58 -1; the playing move's index (script event 0x417 at its end)
    bep<u8> eval;                 // 0x5c the move's class 3 evaluator (+0x0c time, +0x3c its clip, +0x1c length)
    be<u32> clip;                 // 0x60
    be<f32> _64;                  // 0x64
    be<u64> _68, _70;             // 0x68
    be<u64> fired;                // 0x78 events that ran in this move (bit i: event i)
    be<u32> target;               // 0x80 a handle: what the creature fights
    be<u32> tie;                  // 0x84 a handle: the creature this one is tied to (0xcaf1c)
    engine::ObjLink held;         // 0x88 held objects (12-byte nodes: next, prev, object; object +0x64 its event)
    engine::ObjLink _90;          // 0x90
    be<s32> stamp;                // 0x98 the frame the events last ran (0xd1758)
    u8 _9c, _9d, _9e;             // 0x9c counts: kills (0xc9fa0), hits given (0xc9f84), blocked (0xc9f68)
    s8 slot;                      // 0x9f how many of the hit records at +0xac are used (at most 32)
    be<s32> _a0, _a4, _a8;        // 0xa0 the frames of the last _9c / _9d / _9e (the conditions compare + 1)
    u8 _ac[0x1ac - 0xac];         // 0xac the move's hits so far: {handle, CombatHitEvent*} (0xc9f10)
    be<u32> flags;                // 0x1ac
    be<s32> _1b0;                 // 0x1b0 event 20's param (cleared every update)
    be<f32> _1b4;                 // 0x1b4 time while flag 0x100 holds
    be<f32> _1b8;                 // 0x1b8
    be<f32> _1bc;                 // 0x1bc 0.1 when a tie is made
    bep<u8> queue;                // 0x1c0 -> +0x1c8: a ring of {link, f32} (0xc9cf4)
    u8 queue_size;                // 0x1c4 8 (a power of two)
    u8 queue_head;                // 0x1c5 0xff: empty
    u8 queue_tail;                // 0x1c6
    u8 _1c7;
    u8 _1c8[0x208 - 0x1c8];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(CombatCtl, combat_file, 0x3c);
GOWC_OFFSET(CombatCtl, creature, 0x48);
GOWC_OFFSET(CombatCtl, eval, 0x5c);
GOWC_OFFSET(CombatCtl, fired, 0x78);
GOWC_OFFSET(CombatCtl, held, 0x88);
GOWC_OFFSET(CombatCtl, slot, 0x9f);
GOWC_OFFSET(CombatCtl, flags, 0x1ac);
GOWC_OFFSET(CombatCtl, queue, 0x1c0);
#pragma clang diagnostic pop
GOWC_SIZE(CombatCtl, 0x208);

// a hit of a move (the move's +0x08: offset of a table of 4-byte entries whose first u16 is the offset of the
// record from the entry; +0x15: how many). The three pushes are half-float x / y / z in the creature's frame
// (scaled by the combat file's +0x38..+0x40): sideways, up, along the line between the two
struct CombatHitEvent {
    be<u16> push_ground[3]; // 0x00 the victim on the ground (state 1 / 2)
    be<u16> push_air[3];    // 0x06 the victim in the air (state 0x4c)
    be<u16> push_block[3];  // 0x0c the victim blocked it
    be<u16> start;          // 0x12 the window in the move, 0..65535
    be<u16> end;            // 0x14
    be<s16> fx;             // 0x16 an MFX entry played at the contact (0: none)
    s8 kind;                // 0x18 the attacker's shape kind (the material's 0x539c4c word) it is for
    s8 damage;              // 0x19 scaled by the attacker's listener (slot 2)
    u8 flags;               // 0x1a 1 only on the target, 2 contact effects, 4 push along the line, 8 no
                            //      damage between team-flagged instances (and no hit at all player -> foe)
    s8 block_reaction;      // 0x1b the victim's link kind 0x10 reaction when it blocks
    s8 reaction;            // 0x1c link kinds 0xd / 0x15
    s8 death_reaction;      // 0x1d link kind 0xe (it died)
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(CombatHitEvent, start, 0x12);
GOWC_OFFSET(CombatHitEvent, kind, 0x18);
GOWC_OFFSET(CombatHitEvent, death_reaction, 0x1d);
#pragma clang diagnostic pop

// a stance's clip lookup result (a ring of pool nodes, the clip and how many)
struct ClipQuery {
    be<u32> _00;                // 0x00 0
    be<u32> _04;
    engine::ObjLink ring;       // 0x08 empty
    be<s32> clip;               // 0x10 -1: none
    be<u32> count;              // 0x14
    be<u16> _18;                // 0x18 0
    u8 _1a[6];
};
GOWC_SIZE(ClipQuery, 0x20);

// a controller passed as an untyped pointer by the callers
inline CombatCtl* combat_ctl(void* p) { return static_cast<CombatCtl*>(p); }

// combat_events.cpp
engine::Actor* combat_tied_creature(CombatCtl* c);              // 0xcaf1c
u32 combat_holds_event(CombatCtl* c, const CombatEvent* e);      // 0xc9a8c
void combat_events_update(CombatCtl* c);                         // 0xcfbb4
void actor_add_164(f32 v, engine::Actor* a);                     // 0x5f8f0
void actor_play_sound(engine::Actor* a, u32 hash);               // 0x60020
void player_hit_count(void* player);                             // 0x71a88

// combat_moves.cpp
u32 combat_state_bits(engine::Actor* a);                         // 0xc9c60
u32 combat_link_matches(CombatCtl* c, const CombatLink* l, u32* score, s32 kind, u32 state, s32 x, s32 a,
                        s32 b, s32 y, s32 who);                  // 0xcb0f8
const CombatLink* combat_pick_link(CombatCtl* c, s32 kind, s32 x, s32 a, s32 b, s32 y, s32 who);   // 0xcb670
void combat_queue_link(CombatCtl* c, const CombatLink* l, f32 t);   // 0xc9cf4
void combat_play_queued(CombatCtl* c);                           // 0xd16cc
u8* combat_move_find(u8* set, u32 id);                           // 0xca100 a move of one link set (0x18-byte records)
u8* combat_move_by_id(u8* combat_file, s32 id);                  // 0xca144 the move `id` of the eight sets
void combat_play_link(CombatCtl* c, const CombatLink* l);        // 0xd1158
void stance_find_clip(u8* stance, u32 hash, ClipQuery* q);        // 0xbbca8
void clip_query_free(ClipQuery* q);                              // 0x11f98
f32 combat_hit(CombatCtl* c, f32 amount, s32 a, s32 b, s32 who, engine::Vec4 push, s32 mask, s32 kind);   // 0xd1758

// combat_hit.cpp
f32 combat_hit_by(CombatCtl* c, f32 damage, s32 a, s32 b, const be<u16>* impulses, engine::Vec4 line, s32 mask,
                  s32 kind);                                     // 0xd1b50 a hit from outside a move
void combat_react_now(CombatCtl* c, s32 a, s32 b);               // 0xd1cb8
void combat_refresh(CombatCtl* c);                               // 0xd1f78

// combat_frame.cpp
void trail_obj_set_on(u8* o, u8 on);                             // 0x149760
void trail_on(u8* trail, s32 which);                             // 0xbdfc8
void trail_off(u8* trail, s32 which);                            // 0xbe19c
void combat_trails(CombatCtl* c, s32 i, u32 on);                 // 0xca53c
engine::Vec4* combat_facing(engine::Vec4* out, CombatCtl* c);    // 0xcf040
void combat_turn(CombatCtl* c);                                  // 0xd3140
void combat_face_focus(CombatCtl* c);                            // 0xd2e2c
void combat_tie_align(CombatCtl* c);                             // 0xce89c
void combat_tie_check(CombatCtl* c);                             // 0xcce44
void combat_apply_blend(CombatCtl* c);                           // 0xca4a4
void combat_frame(CombatCtl* c);                                 // 0xd3700
// PC (issue #6): the playing move's point (0..1) as the links' windows are tested against it: its time now, but
// not past the point combat_frame forecast for it last frame (see combat_moves.cpp)
f32 combat_seen_point(CombatCtl* c, f32 t);
// PC (issue #6): combat_frame's last-frame forecast for c's move / evaluator (c null: none), for the above
void combat_seen_set(const CombatCtl* c, u32 move, u32 eval, f32 point);

// combat_anim.cpp (an animation player's blend tracks)
void anim_track_blend_xy(u8* ch, u8* track, f32 x, f32 y);                                    // 0x1224c0
s32 anim_track_blend_line(u8* ch, u8* track, f32 a, f32 f, f32 g, s32 advanced);              // 0x122970
s32 anim_track_blend_4way(u8* ch, u8* track, f32 a, f32 b, f32 f, f32 g, s32 advanced, s32 on);   // 0x122668
s32 anim_track_blend_speed(u8* ch, u8* track, f32 a, f32 c, f32 f, f32 g, s32 advanced, be<s32>* picked);   // 0x121eb4
s32 anim_channel_blend(u8* ch, f32 a, f32 b, f32 c, f32 d, f32 e, f32 f, f32 g, u32 flags);   // 0x122bc0
s32 anim_player_blend(u8* player, f32 a, f32 b, f32 c, f32 d, f32 e, f32 f, f32 g, u32 flags);   // 0x117318

// combat_spawn.cpp
void combat_event_script(CombatCtl* c, u32 hash, const CombatEvent* e, s32 param);   // 0xcdb2c event 8
void combat_event_camera(CombatCtl* c, const CombatEvent* e);                        // 0xcf578 event 23

// stance_speed.cpp (the creature stance's frame)
void anim_channel_seek_clip(u8* ch, u32 idx, f32 t);             // 0x122e8c
void anim_channel_clip_rate(u8* ch, u32 idx, f32 rate);          // 0x121b44
void anim_player_seek_clip(void* player, u32 idx, f32 t);          // 0x117b7c
void anim_player_clip_rate(void* player, u32 idx, f32 rate);       // 0x117d0c
void stance_seek(void* s, f32 frac);                              // 0xbb878
void stance_rate(void* s, f32 rate);                              // 0xbb8d0
void stance_fire_event(u8* s, u8* ev, s32 idx);                  // 0xbbd5c
f32 stance_frame(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f, f32 g, f32 h, f32 t, void* stance, void* actor);   // 0xbc474

// foot_ik.cpp
void plant_joint(f32 w, engine::Model* m, s32 j, engine::Vec4 pos, engine::Vec4 normal);   // 0x12445c

// creature_fx.cpp
void* creature_find_in_set(u8* entry, engine::ObjClass* set);                   // 0xa76b4
void creature_material_sound(engine::Actor* a, u32 hash, s32 kind);            // 0xa7758
void creature_joint_fx(engine::Actor* a, s32 joint, s32 kind);                 // 0xa7a28 footstep effect + sound
void creature_joint_fx_hash(engine::Actor* a, u32 joint_hash, s32 kind);       // 0xa7e34
void creature_ride_fx(engine::Actor* a, u32 joint_hash);                      // 0xa7244
void creature_named_sound(engine::Actor* a);                                   // 0xa6e78
void creature_land_fx(u8* entry, engine::Actor* a, engine::ObjClass* set, engine::Vec4 pos, engine::Vec4 up);   // 0xa781c
void* creature_mfx_sound(u8* entry, engine::ObjClass* set, void* body);   // 0xa75b8 (body: a class 26 object)
u32* creature_mfx_effect(u32* out, u8* entry, engine::Vec4 pos, engine::Vec4 up, engine::ObjClass* set,
                         engine::Instance* parent, s32 joint);   // 0xa7e84
void stance_event_sound(u8* s, u8* ev, const char* name, s32 n);               // 0xbb494
void stance_event_script(u8* s, u8* ev);                                       // 0xbb6b8

// combat_hit.cpp (a contact between two creatures' collision shapes)
const CombatHitEvent* combat_hit_event(CombatCtl* c, u32 victim, s32 kind);   // 0xc9d78 the playing move's hit
void combat_note_hit(CombatCtl* c, u32 victim, const CombatHitEvent* e);       // 0xc9f10
void combat_count_blocked(CombatCtl* c);                                       // 0xc9f68
void combat_count_hit(CombatCtl* c);                                           // 0xc9f84
void combat_count_kill(CombatCtl* c);                                          // 0xc9fa0
f32 combat_damage_scale(CombatCtl* c);                                         // 0xc9fbc
engine::Vec4* combat_push(engine::Vec4* out, CombatCtl* c, engine::Vec4 line, const be<u16>* push);   // 0xcf2d8
void combat_push_apply(CombatCtl* c, engine::Vec4 line, const be<u16>* push);  // 0xcf464
u32 combat_deal_hit(s32 kind, engine::Instance* attacker, CombatCtl* actl, u16 attacker_joint,
                    engine::Instance* victim, engine::Actor* vactor, CombatCtl* vctl, u32 material,
                    u16 victim_joint, engine::CollHit* hit, const CombatHitEvent* e);   // 0xcde0c
void combat_react(CombatCtl* c, u32 flags, s32 a, s32 b, s32 y, const CombatHitEvent* e, engine::Vec4 line);   // 0xd1d58
s32 combat_try_block(CombatCtl* c, engine::Instance* attacker, u16 move_id, u16 x);   // 0xd2004
s32 combat_contact(engine::Instance* victim, u32 material, u16 joint, engine::Instance* attacker, s32 kind,
                   u16 attacker_joint, engine::CollHit* hit);   // 0xd20b4
s32 combat_collision_report();                                  // 0xd2d00 the controller's g_coll_query callback
// an MFX template entry's camera shake (0xa6d8c), contact effect (0xa6f2c) and blood (0xa6cf0)
void mfx_camera_shake(u8* entry);
void mfx_contact_effect(f32 rate, u8* entry, engine::Vec4 pos, engine::Vec4 up, engine::ObjClass* set,
                        engine::Instance* parent, s32 joint);
void mfx_blood(u8* entry, u32 handle, s16 joint, engine::Vec4 normal, engine::Vec4 at);

// combat_choose.cpp
engine::Actor* combat_target(CombatCtl* c);                      // 0xc9ae8 the target (or, in a tied move, the tie)
s32 combat_target_param(CombatCtl* c);                           // 0xc9b78
s32 combat_target_health(CombatCtl* c);                          // 0xc9c1c
s32 combat_target_mode(CombatCtl* c);                            // 0xcba10
u32 combat_link_allowed(CombatCtl* c, const CombatLink* l, u8* pad);   // 0xcbaa8
void combat_choose(f32 point, CombatCtl* c, u32 pad);            // 0xcc1b0

// combat_ctl_life.cpp (the controller's free / destructor and the script commands a move waits on)
void combat_ctl_free(CombatCtl* c);                              // 0xca234
void combat_file_set_free(void* inst);                           // 0xca264 (pool 0x560a10)
void combat_file_free(void* inst);                               // 0xca294 (pool 0x560a0c)
void combat_ctl_pool_destroy();                                  // 0xca918
void combat_cmd_add(CombatCtl* c, engine::C4Obj* cmd);           // 0xca324
f32 combat_move_damage(CombatCtl* c, s32 kind);                  // 0xcab14 (kind -1: any)
engine::C4Obj* combat_cmd_find_like(CombatCtl* c, engine::C4Obj* cmd, u32 flags);   // 0xcad28
void combat_cmd_remove(CombatCtl* c, engine::C4Obj* cmd);        // 0xcaea8
void combat_ctl_destruct(CombatCtl* c);                          // 0xcd1fc / 0xcd334

// combat_scripts.cpp (SCR_ commands of the unit; registered by game/game_start.cpp 0xd3c8c)
void scr_sound_release(engine::C4Obj* o);                        // 0xd3d34
void scr_no_player_bars_release(engine::C4Obj* o);               // 0xd3e34
void scr_no_shadow_release(engine::C4Obj* o);                    // 0xd3f1c
void scr_no_shadow(engine::C4Obj* o);                            // 0xd400c SCR_NoShadow
void scr_sound(engine::C4Obj* o);                                // 0xd4160 SCR_Sound
void scr_no_player_bars(engine::C4Obj* o);                       // 0xd4294 SCR_NoPlayerBars
void aim_blend(f32 left, f32 right, engine::C4Obj* o);           // 0xd43c8
void scr_right_aim(engine::C4Obj* o);                            // 0xd4720 SCR_RightAim
void scr_left_aim(engine::C4Obj* o);                             // 0xd4788 SCR_LeftAim
void scr_left_right_aim(engine::C4Obj* o);                       // 0xd47f0 SCR_LeftRightAim

}  // namespace gowc::foe

namespace gowc::engine {
void c26_obj_set_pitch(void* o, s32 v);   // 0x1aebd8 (foe/stance_speed.cpp) a class-26 sound's pitch
void c26_obj_set_switch(void* o, u32 i, s32 v);   // 0x1aebe0 (foe/creature_fx.cpp)
struct ObjClass;
ObjClass* actor_ground_set(u8* a);         // 0x47578 (foe/creature_fx.cpp) the level set an actor stands in
}
