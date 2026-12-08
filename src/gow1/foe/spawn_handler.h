// SuperMedo God of War Collection PC - decompiled GOW1: spawning an enemy through a level's spawn script
// handler (foe/spawn_handler.cpp). The handler is a game::LevelScriptObj with its spawn parameters
// (game::ScriptParam, from +0xa8): 0 the spawn limit, 4 the AI1 entry, 5 the waypoint site, 6 / 7 / 8 more
// Enemy1 data, 9 a "patrol<n>" string; +0xf8 counts the spawns made.
#pragma once
#include "gowc/types.h"

namespace gowc::engine {
struct Mat4;
struct Instance;
struct ObjClass;
}
namespace gowc::game {
struct LevelScriptObj;
}

namespace gowc::foe {

// the handler named `name` among the script handlers of `level` (null: none)
game::LevelScriptObj* spawn_handler_find(const char* name, engine::ObjClass* level);   // 0x1ab00
// the spawn's 8 parameter halfwords (AI1 entry, site, ..., patrol, -1, flag byte 1); only [0] when it is <= 0
void spawn_handler_params(game::LevelScriptObj* h, be<u16>* params);   // 0x1dfe8
// the enemy spawned at `at` with `params` (null: the handler's own, while under its limit), through a spawn
// record; its instance (null when none was made)
engine::Instance* spawn_handler_spawn(game::LevelScriptObj* h, be<u16>* params, const engine::Mat4* at);   // 0x255fc

// the handler may spawn again (under its limit, its soldier model available)
s32 spawn_handler_ready(game::LevelScriptObj* h);   // 0x21500
s32 instance_available_named(const char* name);     // 0x15aa74
// the handler's count (parameter 1) reached by its +0xfc number (0 when it has none)
s32 spawn_handler_count_reached(game::LevelScriptObj* h);   // 0x1e25c

}  // namespace gowc::foe
