// SuperMedo God of War Collection PC - decompiled GOW1: SCR_Fog / SCR_LayeredFog (fog.cpp), the first runs
// the script registry and the actor root table (0x4d1b48 slots 3, 4) point at.
#pragma once
namespace gowc::engine { struct C4Obj; }

namespace gowc::game {
void scr_fog_first_run(engine::C4Obj* o);           // 0x354bc0
void scr_layered_fog_first_run(engine::C4Obj* o);   // 0x354cbc
}  // namespace gowc::game
