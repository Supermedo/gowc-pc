// SuperMedo God of War Collection PC - shared by GOW1 and GOW2: a creature's foot planted on the ground (foot_ik.cpp).
#pragma once
#include "gow1/engine/model.h"

namespace gowc::foe {

// joint j's leg (j, j+1, j+2) planted at `pos` on ground of normal `normal`, by `w` (0..1)
void plant_joint(f32 w, engine::Model* m, s32 j, engine::Vec4 pos, engine::Vec4 normal);   // GOW1 0x12445c, GOW2 0x2160f4

}  // namespace gowc::foe
