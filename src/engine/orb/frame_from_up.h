// SuperMedo God of War Collection PC - shared by GOW1 and GOW2: the frame an effect is placed with when it is
// given a position and an up direction (inlined in GOW1 effect_construct_def_up / named_up 0xb4368 / 0xb4218 and
// GOW2 0xc9174). See frame_from_up.cpp.
#pragma once
#include "gow1/engine/object.h"

namespace gowc::orb {

// an orthonormal frame with `up` as row 1 (unnormalized) at `pos`: row 0 is up x (0, 0, 1) (up x (0, 1, 0)
// when that is short), row 2 is row 0 x up
engine::Mat4 frame_from_up(engine::Vec4 pos, engine::Vec4 up);

}  // namespace gowc::orb
