// SuperMedo God of War Collection PC - shared by GOW1 and GOW2: the look-at joint turn of a creature
// (GOW1 creature_aim_joint 0x87d5c, GOW2 0x6ce10). See aim_joint.cpp.
#pragma once
#include "gow1/engine/model.h"

namespace gowc::engine {

// the game's "turn `to` toward / `from` within `max` radians" (GOW1 rope::vec_turn_within 0x80df0, GOW2
// vec_turn_within2 0x6cb24: the two games compute it differently)
using AimTurnFn = Vec4* (*)(f32 max, Vec4* out, Vec4 from, Vec4 to);

// joint `jb` of model `m` turned towards the point (vtable slot `point_slot`) of `target`: tilted back by `tilt`
// radians about x, at most `max_turn` radians, slerped by `blend` from its current orientation
void aim_joint_turn(Model* m, s32 jb, void* target, u32 point_slot, f32 tilt, f32 max_turn, f32 blend,
                    AimTurnFn turn);

}  // namespace gowc::engine
