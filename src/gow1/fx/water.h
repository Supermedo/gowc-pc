// SuperMedo God of War Collection PC - decompiled GOW1: SCR_Water, a rippling water surface script type
// (a height grid simulated with the wave equation, drawn as one or two class 28 batches that reflect the
// camera through each vertex's normal).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"

namespace gowc::fx {

struct Water;

// the script type's first run (registered as "SCR_Water" in game_init.cpp)
void scr_water_first_run(engine::C4Obj* o);   // 0x35a238
void scr_water_release(engine::C4Obj* o);     // 0x35a1dc
void scr_water_run(engine::C4Obj* o);         // 0x359fac

}  // namespace gowc::fx
