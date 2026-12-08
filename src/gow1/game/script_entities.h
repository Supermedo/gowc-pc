// SuperMedo God of War Collection PC - decompiled GOW1: the script entity system's state (0x535340-0x539600).
// The PS3 code reaches all of it through one anchor (0x535340); it is kept as two blocks: the variable tables
// (ScriptVariables, 0x535340) and the entity lists/pools (ScriptEntityLists, 0x53949c).
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"
#include "gow1/game/statics.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {
struct C4Obj;
struct InstanceLevel;
struct Hfsm;
}

namespace gowc::game {

struct ScriptVarTableVt {
    void (*slot_00)();   // 0x00
    void (*slot_04)();   // 0x04
    void (*slot_08)();   // 0x08
    void (*slot_0c)();   // 0x0c
};
struct EntityListOwnerVt {
    void (*slot_00)();   // 0x00
};

// countdown flags (ScriptVariables::countdown_flags)
enum : u8 {
    kCountdownOn = 0x01,
    kCountdownPaused = 0x02,   // the time does not run
    kCountdownShown = 0x04,    // shown in the HUD (Timer_Value / Timer_Seconds)
};

// a GlobalData variable (0x1c bytes)
struct GlobalVar {
    be<u32> value;      // 0x00 (a string: the offset of its text in global_strings)
    be<u32> initial;    // 0x04 the default written while global_defaults is set
    char name[0x10];    // 0x08 ("" free)
    u8 type;            // 0x18 ScriptType
    u8 has_initial;     // 0x19
    u8 _1a[2];
};
GOWC_SIZE(GlobalVar, 0x1c);
// a LevelData variable
struct LevelVar {
    be<u32> value;      // 0x00
    be<u32> name_type;  // 0x04 its name (a pointer) << 2 | its type
};
GOWC_SIZE(LevelVar, 8);

// One block holds the timer list and the four variable tables ("Too many GlobalData variables!" ...).
struct ScriptVariables {
    ListHead timers;                                 // +0x0000 (0x535340) ScriptTimer, sorted by time
    be<f32> countdown[4];                            // +0x0008 seconds left (cleared by 0x15a60)
    be<f32> countdown_total[4];                      // +0x0018
    u8 countdown_flags[4];                           // +0x0028 kCountdown*
    u8 movie_waiting;                                // +0x002c 1: the movie plays, wait for its end (0x292b0)
    u8 movie_kind;                                   // +0x002d index into the start flags table 0x474570
    char movie_name[10];                             // +0x002e (0x53536e) the movie to play ("" none)
    be<u16> movies_seen_count;                       // +0x0038 (0x18b1c)
    u8 _unk_003a[2];
    be<u32> movies_seen[1];                          // +0x003c name hashes of the movies played (count unknown)
    u8 _unk_0040[0x18c];
    be<s32> handler_count;                           // +0x01cc (0x53550c) the frame handlers registered
    bfn<struct LevelScriptObj*()> handlers[16];      // +0x01d0 (0x535510) the level script object factories by
                                                     //   record type (game_systems.cpp handler_add)
    be<s32> param_index;                             // +0x0210 (0x535550) the parameter an init reads next
    bep<const ScriptVarTableVt> global_data_vt;      // +0x0214 (0x535554) GlobalData table
    be<s16> global_index[0x400];                     // +0x0218 (0x535558) GlobalData: a record's variable ->
                                                     //   its entry (-1 not named yet); records from words[4]
    GlobalVar globals[0x80];                         // +0x0a18 (0x535d58) the GlobalData variables by name
    char global_strings[0x10][0x10];                 // +0x1818 the string variables' text (value: offset)
    be<s32> global_next;                             // +0x1918 (0x536c58) the next record's first index
    be<s32> global_count;                            // +0x191c (0x536c5c) the entries named
    be<u32> global_defaults;                         // +0x1920 (0x536c60) 1: writes set the defaults (once)
    bep<struct ScriptObj> eval_obj;                  // +0x1924 (0x536c64) the object whose code is being run
    bep<const ScriptVarTableVt> level_data_vt;       // +0x1928 (0x536c68) LevelData table
    LevelVar levels[0x500];                          // +0x192c (0x536c6c) the LevelData variables (records from
                                                     //   words[6])
    be<s32> level_next;                              // +0x412c (0x53946c) the next record's first index (< 0x500)
    bep<const ScriptVarTableVt> entity_vt;           // +0x4130 (0x539470) Entity variables
    be<f32> fade_rgb[3];                             // +0x4134 the screen fade's colour
    be<s32> fade_frame;                              // +0x4140
    be<s32> fade_frames;                             // +0x4144 0: alpha 1 at once
    be<u32> fade_mode;                               // +0x4148 0 off, 1 in (alpha up), 2 out once, else out
    bep<const ScriptVarTableVt> internal3_vt;        // +0x414c (0x53948c) Internal3 variables
    be<u32> _4150;                                   // +0x4150
    be<f32> _4154;                                   // +0x4154 (0x539494, 0x187d8)
    be<u32> script_call_request;                     // +0x4158 (0x539498) 1: run the queued script call
                                                     //   (0x1895c sets it, 0x290fc)
};
GOWC_OFFSET(ScriptVariables, countdown_flags, 0x28);
GOWC_OFFSET(ScriptVariables, movie_name, 0x2e);
GOWC_OFFSET(ScriptVariables, movies_seen_count, 0x38);
GOWC_OFFSET(ScriptVariables, handlers, 0x1d0);
GOWC_OFFSET(ScriptVariables, param_index, 0x210);
GOWC_OFFSET(ScriptVariables, global_data_vt, 0x214);
GOWC_OFFSET(ScriptVariables, global_index, 0x218);
GOWC_OFFSET(ScriptVariables, globals, 0xa18);
GOWC_OFFSET(ScriptVariables, global_next, 0x1918);
GOWC_OFFSET(ScriptVariables, eval_obj, 0x1924);
GOWC_OFFSET(ScriptVariables, levels, 0x192c);
GOWC_OFFSET(ScriptVariables, level_next, 0x412c);
GOWC_OFFSET(ScriptVariables, level_data_vt, 0x1928);
GOWC_OFFSET(ScriptVariables, entity_vt, 0x4130);
GOWC_OFFSET(ScriptVariables, fade_mode, 0x4148);
GOWC_OFFSET(ScriptVariables, internal3_vt, 0x414c);
GOWC_SIZE(ScriptVariables, 0x415c);
extern ScriptVariables g_script_variables;   // 0x535340

struct ScriptEntityLists {
    // requests for the frame start (0x292b0); 0x1896c clears all but the movie's
    be<u32> req_reset;                              // +0x00 (0x53949c) reset the script entities
    be<u32> req_new_game;                           // +0x04 (0x5394a0) game flow back to the start (0xa5318)
    be<u32> req_flow_e;                             // +0x08 (0x5394a4) game flow state 0xe (0xa2e04)
    be<u32> movie_request;                          // +0x0c (0x5394a8) play the movie named in ScriptVariables
    be<u32> movie_stage;                            // +0x10 (0x5394ac) the movie's stage: 0 start, 1 wait for
                                                    //   it to run, 2 wait for its end
    be<u32> req_checkpoint;                         // +0x14 (0x5394b0) save a checkpoint when the player stands
    be<s32> req_checkpoint_at;                      // +0x18 (0x5394b4) save the checkpoint with this id
    be<s32> req_flow_f;                             // +0x1c (0x5394b8) game flow state 0xf with this (0xa4824)
    be<u32> movie_flags;                            // +0x20 (0x5394bc) the movie's start flags
    bep<mem::Pool> pools[14];                       // +0x24 the script entity pools (0x2ac04); [2] entities,
                                                    //       [12] timers, [13] list_5394f8 nodes
    ListHead list_5394f8;                           // +0x5c objects waiting for a level to go
    bep<mem::Pool> pool_64;                         // +0x64 call nodes
    ListHead calls;                                 // +0x68 (0x539504) script calls queued for this frame
    be<u32> now;                                    // +0x70 (0x53950c) the frame stamp (0x6d09ac)
    be<f32> time;                                   // +0x74 (0x539510) script time
    be<f32> restart_time;                           // +0x78 (0x539514)
    ListHead list_539518;                           // +0x7c
    ListHead list_539520;                           // +0x84
    ListHead list_539528;                           // +0x8c
    ListHead list_539530;                           // +0x94
    ListHead gone_levels;                           // +0x9c (0x539538) ValueNode: levels that went away
    ListHead gone_defs;                             // +0xa4 (0x539540) ValueNode: defs of entities removed
    bep<const EntityListOwnerVt> owner_vt;          // +0xac (0x539548)
    ListHead owner_list;                            // +0xb0 (0x53954c)
    bep<void> player;                               // +0xb8 (0x539554) the player instance
    be<u32> player_flag8_until;                     // +0xbc (0x539558) its flag 8 is cleared after this stamp
    be<u32> skip_follow;                            // +0xc0 (0x53955c) 1: the followed entity jumped
    bep<mem::Pool> pool_c4;                         // +0xc4
    bep<mem::Pool> pool_c8;                         // +0xc8 ValueNode pool
    be<u32> spawning;                               // +0xcc (0x539568) 1 while a new entity's triggers are
                                                    //   reported (the listeners are told later)
    be<u32> handler_strings;                        // +0xd0 (0x53956c) the strings after the last handler's name
                                                    //   (its message 0 reads them)
    be<s32> left_at;                                // +0xd4 (0x539570) trigger_left: the slot it looks at next
    be<u32> _d8;                                    // +0xd8 (0x539574) cleared by the visited-level reset
    be<u32> _dc;                                    // +0xdc (0x539578)
    be<u32> _e0;                                    // +0xe0 (0x53957c)
    be<u16> listeners_left;                         // +0xe4 (0x539580) trigger_listeners: handlers still to look at
    u8 _unk_e6[2];
    bep<struct VisitedRecord> listeners_record;     // +0xe8 (0x539584) trigger_listeners: their record
    bep<struct ScriptEntity> followed;              // +0xec (0x539588) swept against the world each frame
    bep<struct ScriptEntity> current;               // +0xf0 (0x53958c) the entity being run
    be<u32> movie_end_stamp;                        // +0xf4 (0x539590) `now` when the last movie ended
    be<u32> _f8;                                    // +0xf8 (0x539594)
    be<u32> _fc;                                    // +0xfc (0x539598) 1: triggers run at once
    be<u32> _100;                                   // +0x100 (0x53959c) 1: triggers wait at least 0.25 s
    u8 _unk_104[0x4c];
    be<u32> restart;                                // +0x150 (0x5395ec) 1: the script time restarts
    be<f32> followed_pos[4];                        // +0x154 (0x5395f0) the followed entity's last position
};
GOWC_OFFSET(ScriptEntityLists, movie_flags, 0x20);
GOWC_OFFSET(ScriptEntityLists, list_5394f8, 0x5c);
GOWC_OFFSET(ScriptEntityLists, calls, 0x68);
GOWC_OFFSET(ScriptEntityLists, list_539518, 0x7c);
GOWC_OFFSET(ScriptEntityLists, owner_vt, 0xac);
GOWC_OFFSET(ScriptEntityLists, pools, 0x24);
GOWC_OFFSET(ScriptEntityLists, pool_c4, 0xc4);
GOWC_OFFSET(ScriptEntityLists, _d8, 0xd8);
GOWC_OFFSET(ScriptEntityLists, _e0, 0xe0);
GOWC_OFFSET(ScriptEntityLists, followed, 0xec);
GOWC_OFFSET(ScriptEntityLists, _f8, 0xf8);
GOWC_OFFSET(ScriptEntityLists, restart, 0x150);
GOWC_SIZE(ScriptEntityLists, 0x164);
extern ScriptEntityLists g_script_entity_lists;   // 0x53949c

// a node of gone_levels / gone_defs (pool_c8)
struct ValueNode {
    ListHead link;        // 0x00
    bep<void> value;      // 0x08
};
GOWC_SIZE(ValueNode, 0x0c);

// entity flags (ScriptEntity::flags)
enum : u32 {
    kEntityStarting = 0x01,   // becomes kEntityStarted on its first frame
    kEntityStarted = 0x02,    // cleared after that frame
    kEntityEnding = 0x04,     // ends this frame (0x1f614), then kEntityDead
    kEntityDead = 0x08,       // removed on the next frame
    kEntityNoteDef = 0x10,    // its def goes on gone_defs when it is removed
    kEntityFrozen = 0x20,     // no trigger checks
};

struct ScriptObj;
struct ScriptObjVt {
    void (*slot_00)(ScriptObj*);                          // 0x00
    void (*release)(ScriptObj*);                          // 0x04
    u32 (*kind)(ScriptObj*);                              // 0x08 its kind in a level's saved state (a byte)
    void (*slot_0c)();                                    // 0x0c
    void (*message)(ScriptObj*, void* from, s32 what);    // 0x10
    void (*run)(ScriptObj*, struct ScriptEntity* e);      // 0x14
    void (*slot_18)();                                    // 0x18
    void (*save)(ScriptObj*);                             // 0x1c its state into the save stream (0xb669c)
    void (*load)(ScriptObj*);                             // 0x20 ... back from it (0xb6448)
};
struct ScriptObj {
    bep<const ScriptObjVt> vt;   // 0x00
};

// A script entity (0xa8 bytes, pools[2]): an instance the scripts know, a point on one of its joints and
// its trigger state (constructors 0x15648 / 0x156e8).
struct ScriptEntity {
    ListHead link;                 // 0x00 in its group's list
    be<f32> offset[4];             // 0x08 the point in the joint's space (w 1)
    bep<engine::Instance> instance;   // 0x18 (its ObjHdr state bit 4, active: the triggers are checked)
    bep<ScriptObj> obj;            // 0x1c released with the entity
    be<u16> joint;                 // 0x20 the instance's joint the point follows
    be<u16> id;                    // 0x22 the id script listeners wait for (the player: 1)
    bep<void> level;               // 0x24 the level it came from (0: made by the game); nonzero keeps the
                                   //      script callback on the instance when the group goes
    be<u32> flags;                 // 0x28 kEntity*
    be<s32> timer_refs;            // 0x2c timers that name this entity
    be<u32> _30[12];               // 0x30
    be<u16> _60[12];               // 0x60 0xffff
    be<u32> _78[12];               // 0x78
};
GOWC_OFFSET(ScriptEntity, joint, 0x20);
GOWC_OFFSET(ScriptEntity, flags, 0x28);
GOWC_OFFSET(ScriptEntity, _60, 0x60);
GOWC_OFFSET(ScriptEntity, _78, 0x78);
GOWC_SIZE(ScriptEntity, 0xa8);

// A timed call (pools[12]): obj->run(entity) once the script time reaches `time`.
struct ScriptTimer {
    ListHead link;                 // 0x00 in g_script_variables.timers
    bep<ScriptObj> obj;            // 0x08
    bep<ScriptEntity> entity;      // 0x0c
    be<f32> time;                  // 0x10
};
GOWC_SIZE(ScriptTimer, 0x14);

// a group of script entities: the entities of one instance level (pools[1], 0x1c bytes; 0x15a2c)
struct ScriptGroupOwner {
    u8 _unk_00[8];
    be<u16> flags;                 // 0x08 (its ObjHdr state) 4: active
};
struct ScriptGroup {
    ListHead link;                 // 0x00
    bep<ScriptGroupOwner> owner;   // 0x08 the instance level (an engine::InstanceLevel)
    be<u32> key;                   // 0x0c the level's _98 (its definition's +0x4c)
    be<u32> active;                // 0x10 the level was active when the group was made (state & 4);
                                   //      level message 0x79 sets it, 0x7a clears it
    ListHead entities;             // 0x14 ScriptEntity
};
GOWC_SIZE(ScriptGroup, 0x1c);

// a node of list_5394f8 (pools[13])
struct PendingObj {
    ListHead link;                 // 0x00
    bep<ScriptObj> obj;            // 0x08 (its +0x58 names its level)
    be<s32> priority;              // 0x0c the list is sorted by it (0x19ca0)
};
GOWC_SIZE(PendingObj, 0x10);

// A piece of a level's saved state (base vtable 0x4d12f0): kept in a visited level's record lists 1..7
// (linked at +4); its data (data_offset / data_size) goes to the save stream as is.
struct SavedObj;
struct SavedObjVt {
    void (*dtor)(SavedObj*);              // 0x00
    void (*destroy)(SavedObj*);           // 0x04 dtor + back to its pool
    u32 (*kind)(SavedObj*);               // 0x08
    u32 (*data_offset)(SavedObj*);        // 0x0c
    u32 (*data_size)(SavedObj*);          // 0x10
    void* (*level_find)(SavedObj*, void* world);   // 0x14 the level its instance comes back in (0: none)
    engine::Instance* (*respawn)(SavedObj*, void* level, be<u16>* joint, be<u16>* id);   // 0x18 its instance
                                          //      made again in that level (0: none), its entity's joint / id
    void (*save)(SavedObj*);              // 0x1c the data into the save stream
    void (*load)(SavedObj*);              // 0x20 the data back from it
    void (*slot_24)();                    // 0x24 (null)
    void (*slot_28)();                    // 0x28 (null)
    void (*slot_2c)();                    // 0x2c (null)
};
struct SavedObj {
    bep<const SavedObjVt> vt;    // 0x00
    ListHead link;               // 0x04
};
GOWC_SIZE(SavedObj, 0x0c);
extern const SavedObjVt g_saved_obj_vt;        // 0x4d12f0 (behaviours.cpp)
void* saved_obj_slot_14(SavedObj*, void*);                                 // 0x34d884 (behaviours.cpp)
engine::Instance* saved_obj_slot_18(SavedObj*, void*, be<u16>*, be<u16>*);   // 0x34d88c
extern const SavedObjVt g_saved_timer_vt;      // 0x4d2bb0
extern const SavedObjVt g_saved_instance_vt;   // 0x4d2c10

// an enemy a level's script handler spawned, made again when the level comes back (kind 3, pools[11],
// vtable 0x4d2c70; 0x24a70); its data (+0xc, 0x25 bytes) is saved
struct SavedSpawn : SavedObj {
    be<u16> handler_id;          // 0x0c the spawning handler (its level record's index)
    be<u16> entity_id;           // 0x0e the script entity id its instance gets (0: none)
    be<f32> pos[3];              // 0x10 the place packed (0x2455c): position,
    s8 quat[4];                  // 0x1c rotation (x y z w, x 127),
    be<u16> scale;               // 0x20 scale (x 64000 / 100)
    be<s16> ai1;                 // 0x22 the spawn's parameters (the "Enemy1" behaviour's data): its AI1 entry,
    be<s16> site;                // 0x24 its waypoint site ("CLI_WYP_Site<n>", -1: none)
    be<s16> _26;                 // 0x26
    be<s16> _28;                 // 0x28
    be<s16> _2a;                 // 0x2a
    be<s16> patrol;              // 0x2c "patrol<n>" (-1: none)
    be<s16> _2e;                 // 0x2e -1
    u8 _30;                      // 0x30 1
    u8 _31;
    u8 _32[2];
};
GOWC_SIZE(SavedSpawn, 0x34);
extern const SavedObjVt g_saved_spawn_vt;      // 0x4d2c70 (script_spawn.cpp)
extern const SavedObjVt g_saved_level_obj_vt;  // 0x4d2c40 (script_spawn.cpp, a level object record, kind 7)
extern const SavedObjVt g_saved_delay_vt;      // 0x4d2be0 (script_triggers.cpp)
void* saved_spawn_alloc(u32);                  // 0x1a74c (pools[11])
void* saved_level_obj_alloc(u32);              // 0x1a71c (pools[10])
void saved_spawn_construct(SavedSpawn* s, u16 handler_id, const engine::Mat4* place, const be<u16>* params,
                           u16 entity_id);    // 0x24a70
engine::Instance* saved_spawn_respawn(SavedObj* s, void* spawner, be<u16>* joint, be<u16>* id);   // 0x22848
// the saved object of a level entity whose level goes away (a spawn record, a level object record or none)
SavedObj* script_entity_saved_obj(void* handler, ScriptEntity* e);   // 0x24b84 script_spawn.cpp

// a timer of a level's script handler, kept while the level is away (kind 0x13, pools[7]; ctor 0x15614)
struct SavedTimer : SavedObj {
    be<f32> time;                // 0x0c its script time
    be<u16> handler_id;          // 0x10 the handler's +0x46
    be<u16> entity_id;           // 0x12 the entity's id (0xffff: none)
    be<u16> node_id;             // 0x14 the entity's instance's node id (0xffff: none)
    u8 _16[2];
};
GOWC_SIZE(SavedTimer, 0x18);

// an instance's state kept while its level is away (kind 0xb, pools[9]; ctor 0x15574)
struct SavedInstance : SavedObj {
    be<u16> node_id;             // 0x0c its definition's node id
    be<u16> stopped;             // 0x0e bits 0..6: a child of the classes 0x1c 0xf 0x1e 0x27 0x1a 0x17 4 not
                                 //      active; 0x100..0x800: its class 17 object's state 0..3
    be<u32> joints;              // 0x10 its model's joint flags (bit clear: joint flag 0), -1 all
    u8 scale;                    // 0x14 its class 0x1c / 0xf / 0x27 child's +0xbc * 255
    u8 anim_paused;              // 0x15 its animation player's state bit 0x4 (active: kept on, else switched off)
    be<s16> clip;                // 0x16 the clip the player runs (-1 none)
    be<f32> anim_time;           // 0x18
    be<f32> anim_rate;           // 0x1c
    be<u32> anim_flags;          // 0x20
    be<u32> sounds;              // 0x24 its sounds' modes, base 5
};
GOWC_SIZE(SavedInstance, 0x28);

// A parameter of a level script object: the offset of its expression in the object's code block, or -1
// when the value is a constant (then `value` holds it; else `value` is what the expression gave last).
struct ScriptParam {
    be<s32> code;     // 0x00
    be<u32> value;    // 0x04 (as its ScriptType)
};
GOWC_SIZE(ScriptParam, 8);

// A level script object (script_handlers.cpp; base vtable 0x4d1010, ctor 0x15e78): one of a level's script
// records made by the factory of its type (ScriptVariables::handlers), placed on an instance. Each type
// has its own parameters after the base ones (from +0xa8).
struct LevelScriptObj;
struct LevelScriptObjVt {
    u32 (*enabled)(LevelScriptObj*);                          // 0x00 its first parameter (0x26f38)
    void (*dtor)(LevelScriptObj*);                            // 0x04
    void (*destroy)(LevelScriptObj*);                         // 0x08 dtor + free
    void (*init)(LevelScriptObj*, const be<u16>* params, u32 count);   // 0x0c its parameters from the
                                                              //   record's (index, code offset) pairs
    void (*message)(LevelScriptObj*, void* from, s32 what);   // 0x10 0: made, 6: dropped, 7: its level
                                                              //   goes, 8: saved state back (from: it)
    void (*run)(LevelScriptObj*, struct ScriptEntity* e);     // 0x14
    void (*act)(LevelScriptObj*, engine::Instance* in, struct ScriptEntity* e);   // 0x18
    void (*slot_1c)();                                        // 0x1c (null)
    void (*slot_20)();                                        // 0x20 (null)
    void (*slot_24)();                                        // 0x24 (null)
};
// Per game: GOW2 adds the record's type at +0x48 (so the halfwords after it move by 2 and the words by 4) and has
// no words +0x60..+0x68; its base is 0xa0 bytes (ctor 0x152f0).
struct LevelScriptObj {
    bep<const LevelScriptObjVt> vt;   // 0x00
    be<f32> xform[16];           // 0x04 its place (the record's matrix)
    be<u16> joint;               // 0x44
    be<u16> id;                  // 0x46 its index in its level record's handlers
#if GOWC_GAME == 2
    be<u16> rec_type;            // 0x48 GOW2: the record's type (+0x46)
#endif
    be<u16> rec_4a;              // 0x48 / 0x4a (the record's +0x4a; 0xffff) the variables' first index, the name an
                                 //   entity listens to
    be<u16> rec_4c;              // 0x4a / 0x4c (the record's +0x4c) how it picks the entities it runs on (1..5);
                                 //   the variables' count
    be<s16> record;              // 0x4c / 0x4e its level's record (visited records [record]; -1 none)
    be<u16> link_count;          // 0x4e / 0x50 the halfwords at `links`
    bep<be<u16>> links;          // 0x50 / 0x54
    bep<const char> name;        // 0x54 / 0x58 (in the record, after the code)
    bep<engine::Instance> instance;   // 0x58 / 0x5c the instance it lives on
    be<u32> code;                // 0x5c / 0x60 its code block (script_code_set)
#if GOWC_GAME == 1
    be<u32> _60;                 // 0x60
    be<u32> _64;                 // 0x64
    be<u32> _68;                 // 0x68
#endif
    be<f32> fired_at;            // 0x6c / 0x64 when it last fired (-FLT_MAX)
    ScriptParam enabled;         // 0x70 / 0x68 bool (default true)
    ScriptParam base[6];         // 0x78 / 0x70 float 0, float 0, bool 1, any 0, string 0, int 0
};
GOWC_OFFSET(LevelScriptObj, joint, 0x44);
GOWC_OFFSET(LevelScriptObj, id, 0x46);
GOWC_OFFSET(LevelScriptObj, rec_4a, GOWC_PICK(0x48, 0x4a));
GOWC_OFFSET(LevelScriptObj, rec_4c, GOWC_PICK(0x4a, 0x4c));
GOWC_OFFSET(LevelScriptObj, record, GOWC_PICK(0x4c, 0x4e));
GOWC_OFFSET(LevelScriptObj, link_count, GOWC_PICK(0x4e, 0x50));
GOWC_OFFSET(LevelScriptObj, links, GOWC_PICK(0x50, 0x54));
GOWC_OFFSET(LevelScriptObj, name, GOWC_PICK(0x54, 0x58));
GOWC_OFFSET(LevelScriptObj, instance, GOWC_PICK(0x58, 0x5c));
GOWC_OFFSET(LevelScriptObj, code, GOWC_PICK(0x5c, 0x60));
GOWC_OFFSET(LevelScriptObj, fired_at, GOWC_PICK(0x6c, 0x64));
GOWC_OFFSET(LevelScriptObj, enabled, GOWC_PICK(0x70, 0x68));
GOWC_OFFSET(LevelScriptObj, base, GOWC_PICK(0x78, 0x70));
GOWC_SIZE(LevelScriptObj, GOWC_PICK(0xa8, 0xa0));

// A visited level's record (two of them, 0x561d54): its script groups (list 0) and saved state (lists 1..7),
// its entry in the visited table, the script handlers made for it.
struct VisitedRecord {
    be<u32> words[8];            // 0x00 (+0x08..+0x1f go to the save stream)
    ListHead lists[8];           // 0x20 [0] script groups, [1] SavedInstance, [3] SavedTimer, [4] broken Breakables, [5] push objects,
                                 //      [6] chests, [7] TAndF actors
    be<u16> entry;               // 0x60 its level's entry in the table (0xffff none, 0x78 the table full)
    be<u16> handler_count;       // 0x62
    bep<bep<LevelScriptObj>> handlers;   // 0x64 handler_count objects (heap)
    bep<engine::ObjClass> level; // 0x68 the level entered
};
GOWC_SIZE(VisitedRecord, 0x6c);
extern VisitedRecord g_visited_records[2];   // 0x561d54

// a list node unlinked (its links zeroed), as the PS3 code does it everywhere here
inline void unlink(ListHead* n) {
    ListHead* prev = n->prev.get();
    prev->next = n->next.get();
    ListHead* next = n->next.get();
    n->next = nullptr;
    next->prev = prev;
    n->prev = nullptr;
}

void script_entities_frame();                            // 0x2645c
void script_fade_update();                               // 0x186ec
void script_set_4154(f32 v);                             // 0x187d8
void script_entity_release(ScriptEntity* e);             // 0x15814
void script_entity_free(ScriptEntity* e);                // 0x19000
void script_group_free(ScriptGroup* g);                  // 0x18fd0
void script_entity_end(ScriptEntity* e, u32 ending);     // 0x158b8 (1: ends this frame, 0: removed next)
void script_group_activate(ScriptGroup* g);              // 0x199ec
void script_group_deactivate(ScriptGroup* g);            // 0x254e8
void script_group_level_message(engine::InstanceLevel* l, void* msg, u32 group);   // 0x25550 (level callback)
void script_group_reclaim(engine::InstanceLevel* level); // 0x1adb0
void script_groups_destroy(ListHead* head);              // 0x1b100 the groups and their entities freed
void script_lists_clear();                               // 0x1cf38
void script_player_drop();                               // 0x209a4
engine::Vec4* script_entity_pos(engine::Vec4* out, const ScriptEntity* e);   // 0x1a9a8
u32 script_listener_id(ScriptObj* o);                    // 0x1d3b8 the entity id it waits for (0: any)
void script_entity_spawn_triggers(ScriptEntity* e);      // 0x1d424
void script_event_post(u32 event, u32 arg, u32 a, u32 b, engine::Instance* in);   // 0x1fab0 queued for the scripts
void script_event_queue(u32 event, u32 arg, u32 a, u32 b);   // 0x19df8 the same with no target
void script_call_run(ListHead* call);                    // 0x20a5c
// script_level.cpp (SCR_Entities)
void scr_entities_run(engine::C4Obj* o);                 // 0x27d1c
void scr_entities_release(engine::C4Obj* o);             // 0x21108
VisitedRecord* visited_record_of(engine::ObjClass* level);   // 0xdbec0 behaviours.cpp
u32 saved_broken_take(engine::Instance* in);   // 0xdc190 behaviours.cpp 1: it was saved broken (entry dropped)
void saved_broken_add(engine::Instance* in);   // 0xdc90c behaviours.cpp
void script_timer_add(f32 time, void* obj, ScriptEntity* e);   // 0x19a6c
ScriptEntity* script_entity_find(u16 id, u16 node_id);   // 0x18a10
// script_spawn.cpp
ScriptEntity* script_entity_alloc();                     // 0x19ed0
ScriptGroup* script_group_alloc();                       // 0x19ea0
void script_entity_construct(ScriptEntity* e, engine::Instance* in, const engine::Vec4& offset, u16 joint, u16 id,
                             void* level);               // 0x15648 (src/engine/game/script_entity_shared.cpp)
void script_group_construct(ScriptGroup* g, engine::ObjClass* level);   // 0x15a2c (script_entity_shared.cpp)
ScriptEntity* script_entity_of(void* instance);          // 0x202a0 (null: none)
void script_entity_end_notify(ScriptEntity* e);          // 0x1f614 its listeners told (message 6)
u32 script_instance_died(engine::Instance* in);          // 0x203b8
u32 hfsm_used_up(engine::Hfsm* h);                       // 0x207b4 a class 23 child of a script instance is done
void script_instance_callback(engine::Instance* in, u32 event, u32 arg);   // 0x201e8
u32 script_instance_end(engine::Instance* in);              // 0x208d4 (1: it had the script callback)
u32 script_instance_remove(engine::Instance* in);           // 0x20438 (1: removed and deactivated here)
struct LevelScriptObj;
LevelScriptObj* script_instance_handler(engine::Instance* in);   // 0x20f9c the handler that made it (0: none)
void script_entity_add(ScriptEntity* e);                 // 0x20c2c into its level's group
void hero_spawn();                                       // 0x220d8
// the script entity groups of a world level (behaviours.cpp): its visited record's list, else owner_list
ListHead* level_script_groups(engine::ObjClass* world_level);  // 0xdbf2c
ListHead* script_group_list(s32 i);                      // 0xdb704 the i-th list in use (null past the end)
// script_frame.cpp
void script_entity_forget_level(ScriptEntity* e, engine::ObjClass* level);   // 0x20dbc
void script_groups_forget_level(engine::ObjClass* level);                    // 0x20ea8
void script_level_release(engine::ObjClass* level);                          // 0x21338
void level_handlers_save(VisitedRecord* r);                                  // 0x1b69c
void instance_state_save(VisitedRecord* r, engine::Instance* in);            // 0x1a19c
void script_handler_forget(LevelScriptObj* o);                               // 0x1c994
// game_start.cpp: the save stream (0xb6060 unit)
void stream_slot_begin(be<s32>* slot);                   // 0xb6168 writing into a store slot (-1: a new one)
void stream_slot_end(be<s32>* slot);                     // 0xb60f0
void stream_write(const void* src, u32 n);               // 0xb669c
void stream_read(void* dst, u32 n);                      // 0xb6448
void stream_write_begin();                               // 0xb6088
s32 stream_flush();                                      // 0xb62e0
u32 stream_slot_size(const be<s32>* id);                 // 0xb60b8
void stream_set_current(be<s32>* id);                    // 0xb6124 reading from a slot
void stream_slot_end_read(be<s32>* id);                  // 0xb6130
SavedTimer* saved_timer_alloc(u32);                      // 0x19fc0 script_frame.cpp
SavedInstance* saved_instance_alloc(u32);                // 0x1a16c script_frame.cpp
void stream_write_slot(const be<s32>* id);               // 0xb680c
s32 checkpoint_save();                                   // 0xb6c64 the game saved into the save data buffer
s32 checkpoint_load(const char* name, s32 step);         // 0xb7148 the checkpoint read back (step 0, then 1)
void checkpoint_restart();                               // 0xb6aec level command 15 (the checkpoint) queued
extern be<s32> g_checkpoint_load_step;                   // 0x50e814 the step being read (-1: none)
void records_load();                                     // 0xdd28c behaviours.cpp
void level_pair_restore(const char (*names)[10], const u8* on);   // 0xdbba8 behaviours.cpp
extern char g_level_pair_names[2][10];                   // 0x561e2c behaviours.cpp
extern u8 g_level_pair_on[2];                            // 0x561e40
extern u8 g_save_data_buffer[0x14000];                   // 0x54c840 (effects_misc.cpp)
// the save's parts
void player_state_snapshot(u8* dst);                     // 0x79e54 player.cpp (0x90 bytes)
void hero_cam_snapshot(u8* dst);                         // 0x51f94 hero_camera.cpp (0xc0 bytes)
void music_snapshot(u8* dst);                            // 0xb85f8 behaviours.cpp (0xec bytes)
void player_state_restore(const u8* src);                // 0x79310 player.cpp (0x90 bytes)
void save_snapshot_restore();                            // 0xb683c game_start.cpp
void level_slots_snapshot(char (*names)[10], u8* flags); // 0x36890 level_queue.cpp
void records_save();                                     // 0xdce5c behaviours.cpp the visited levels
void level_handlers_keep_instances(VisitedRecord* r);    // 0x1b018 script_frame.cpp
void script_vars_save();                                 // 0x1cf0c script_frame.cpp
s32 game_var0();                                         // 0x3999c player.cpp
// behaviours.cpp
void object_list_destroy(ListHead* head);                // 0xdb79c
void level_records_release(engine::ObjClass* level);     // 0xdd034 a going level's record saved and emptied

}  // namespace gowc::game
