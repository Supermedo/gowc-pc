// SuperMedo God of War Collection PC - decompiled GOW1: the renderer's debug text queue (in the renderer
// state at R+0x30d04): strings and boxes queued during a frame in the debug coordinate space (its size at
// 0x6d09b8), drawn over the frame and cleared by debug_text_flush.
#pragma once
#include "gowc/types.h"

namespace gowc::render {

struct DebugTextEntry {
    be<s32> text;     // 0x00 offset into strings; negative: a filled box
    be<s32> x, y;     // 0x04
    be<s32> w, h;     // 0x0c (boxes)
    be<u32> color;    // 0x14 (0xff000000 at first)
};
GOWC_SIZE(DebugTextEntry, 0x18);

struct DebugTextQueue {
    be<s32> count;                  // 0x0000
    DebugTextEntry entries[256];    // 0x0004
    char strings[0x2000];           // 0x1804
    be<u32> strings_used;           // 0x3804
};
GOWC_OFFSET(DebugTextQueue, strings, 0x1804);
GOWC_SIZE(DebugTextQueue, 0x3808);

DebugTextQueue& debug_text_queue();   // R+0x30d04

void debug_text_flush();   // 0x14eeac
void debug_lines_flush();  // 0x14f158 (src/engine/render/debug_lines.cpp)

}  // namespace gowc::render
