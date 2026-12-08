// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a transform's rows rebuilt around
// its forward row (code both games have inline in their wall catch / wall moves; src/engine/game/frame_rows.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

// m = the transform's first three rows (row 0 at m[0], row 2 at m[8]). Row 2 is kept: right = (0, 1, 0) x row 2
// normalized, row 1 = row 2 x right normalized, row 0 = row 1 x row 2 normalized (rows 0 / 1 w 0).
void frame_from_forward(be<f32>* m);

// Row 2 = (x, 0, z) normalized (w 0; unchanged when 0 long), then frame_from_forward.
void frame_face_flat(be<f32>* m, f32 x, f32 z);

}  // namespace gowc::engine
