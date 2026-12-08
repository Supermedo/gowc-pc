// SuperMedo God of War Collection PC - decompiled GOW1: SCR_ThingOnASpring, a chain of child joints that
// trails behind its joint like a spring (the Medusa gaze beam runs it).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"

namespace gowc::fx {

struct Spring;

void spring_frame_beam(Spring* s);              // 0x9a9e0 one frame + the beam length (medusa_gaze.cpp)
void sold_instance_delete(void* p);             // 0x99b84

// the script type's first run (registered as "SCR_ThingOnASpring" in game_init.cpp)
void scr_spring_first_run(engine::C4Obj* o);    // 0x359bfc
void scr_spring_release(engine::C4Obj* o);      // 0x359ba0
void scr_spring_run(engine::C4Obj* o);          // 0x359b9c

}  // namespace gowc::fx
