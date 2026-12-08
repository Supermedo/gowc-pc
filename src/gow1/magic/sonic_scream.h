// SuperMedo God of War Collection PC - decompiled GOW1: the Spawn / FollowPlayer / SonicScream unit's tweak pools
// (sonic_scream.cpp).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine { struct C4Obj; }

namespace gowc::magic {

void scream_tweak_48_init(u8* t);   // 0xf8588
engine::Vec4 scream_axis(const u8* tweak, const engine::Mat4* m);   // 0xf841c
void scream_free_48(void* p);       // 0xf861c
void scream_free_44(void* p);       // 0xf864c
void scream_free_50(void* p);       // 0xf867c
void* scream_alloc_48();            // 0xf86ac
void* scream_alloc_44();            // 0xf8728
void* scream_alloc_50();            // 0xf87a4
void follow_shock_run(engine::C4Obj* o);    // 0xf8820 the FollowPlayer follower's run
void scr_spawn(engine::C4Obj* o);           // 0xf8bb8 SCR_Spawn
s32 scream_report();                        // 0xf9084 SCR_SonicScream's collision report
void scr_follow_player(engine::C4Obj* o);   // 0xf94c0 SCR_FollowPlayer
void scr_sonic_scream(engine::C4Obj* o);    // 0xf9940 SCR_SonicScream

}  // namespace gowc::magic
