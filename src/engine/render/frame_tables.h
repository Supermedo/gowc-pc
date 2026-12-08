// SuperMedo God of War Collection PC - decompiled GOW1 + GOW2: the frame's draw tables emptied and the frame's GS
// state packet (moved from src/gow1/render/gs_packet.cpp and draw_system.cpp: GOW2's draw system
// frame calls the same code).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {
struct ObjClass;
}

namespace gowc::render {
void frame_table_clear(u8* tables, s32 group, s32 kind, s32 slot);   // 0x1e54c8 one list emptied
void frame_tables_reset_counts(u8* tables);                          // 0x1e54fc both groups' counters zeroed
void draw_gs_state_packet();                                         // 0x19b4f8 XYOFFSET_2, FRAME_2, CLAMP_1
void draw_rings_mark_pending(engine::ObjClass* c);                   // 0x19b790 the rings' draws marked pending
}  // namespace gowc::render
