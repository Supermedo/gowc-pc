// SuperMedo God of War Collection PC - decompiled GOW1: SCR_Weather, a box of weather particles (rain, snow,
// plankton, dust, embers, ground fog) that either stays in its area or follows the camera.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"

namespace gowc::fx {

// the script type's first run (registered as "SCR_Weather" in game_init.cpp)
void scr_weather_first_run(engine::C4Obj* o);   // 0x35a4ac
void scr_weather_release(engine::C4Obj* o);     // 0x35a458
void scr_weather_run(engine::C4Obj* o);         // 0x35a4a0

}  // namespace gowc::fx
