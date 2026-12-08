// SuperMedo God of War Collection PC - part 1's meshes read back from their PS2-era VIF packets (both games; split
// from src/gow1/engine/model_draw.cpp, GOW2 has the same code at 0x2d1318..0x2d1be0).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {
// a mesh entry's packets read for its targets `sel` (count of them) at frame `entry`; the vertices (7 floats
// each) are appended at *out
void vif_entry_vertices(u8* e, u32 entry, const u32* sel, u32 count, u32* out);   // 0x1d8d0c (GOW2 0x2d1be0)
}
