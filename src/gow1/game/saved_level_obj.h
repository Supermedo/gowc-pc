// SuperMedo God of War Collection PC - decompiled GOW1: the level object record (a SavedObj of kind 7) and the
// behaviour list a spawn takes (script_spawn.cpp); the record's respawn (slot 0x18) is in saved_level_obj_b.cpp.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/game/script_entities.h"

namespace gowc::game {

// one HFSM behaviour a spawn gives its instance: a behaviour type name and the data its def copies
struct SpawnBehaviour {
    bep<const char> name;   // 0x00
    bep<const void> data;   // 0x04
};
GOWC_SIZE(SpawnBehaviour, 8);

// ---- an instance of a level's script handler kept while its level is away (kind 7, pools[10], vtable
// 0x4d2c40): its definition's name, its place, its animation and the state its behaviours keep
struct SavedLevelObj : SavedObj {
    be<u32> name_hash;           // 0x0c its definition's name hashed
    be<u16> handler_id;          // 0x10 the handler it came from (its level record's index)
    be<u16> entity_id;           // 0x12 its script entity's id
    be<f32> pos[3];              // 0x14 the place packed (place_pack): position,
    s8 quat[4];                  // 0x20 rotation,
    be<u16> scale;               // 0x24 scale
    be<s16> clip;                // 0x26 the clip its animation player runs (-1: none)
    be<f32> anim_time;           // 0x28
    be<f32> anim_rate;           // 0x2c
    be<u32> anim_flags;          // 0x30 the player's flags (-1: the handler's +0xd8 parameter is 42)
    be<s16> push_pull;           // 0x34 its "PushPull" behaviour's first word (-1: none)
    be<s16> breakable;           // 0x36 its "Breakable" behaviour's first word
    be<s16> io_csm;              // 0x38 its "IO_CSM" behaviour's first word
    be<s16> state;               // 0x3a the PushPull / IO_CSM second word or the SavePoint word; 0x8000:
                                 //      the IO_CSM's chest is open
    u8 script_anim;              // 0x3c 1: the scripts started its animation
    u8 save_point;               // 0x3d 1: it is "goSavePoint"
    u8 _3e[2];
};
GOWC_SIZE(SavedLevelObj, 0x40);

// script_spawn.cpp
engine::Instance* script_spawn(void* spawner, const engine::Mat4* xform, u32 hash, s32 no_level, u32 id,
                               s32 make_entity, s32 behaviour_count, const SpawnBehaviour* behaviours);   // 0x21920
engine::Mat4* place_unpack(f32 x, f32 y, f32 z, engine::Mat4* out, u16 scale, s8 bx, s8 by, s8 bz, s8 bw);   // 0x153b0
void saved_level_obj_construct(SavedLevelObj* s, u16 handler_id, const engine::Mat4* place, const char* name,
                               s16 clip, s16 unused1, s16 unused2, u32 anim_flags, f32 anim_time, f32 anim_rate,
                               u8 script_anim, u16 entity_id, s16 push_pull, s16 breakable, s16 io_csm,
                               s16 state);   // 0x24738
const char* go_name(const char* name);   // 0x192b0 "go" put before a name unless it starts so
// saved_level_obj_b.cpp
engine::Instance* saved_level_obj_respawn(SavedObj* o, void* level, be<u16>* joint, be<u16>* id);   // 0x22290

}  // namespace gowc::game
