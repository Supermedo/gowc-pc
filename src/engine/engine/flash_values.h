// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the Flash action interpreter's value
// stack pushes and value conversions (flash_values.cpp). Moved from src/gow1/engine/flash_actions.cpp. Both games keep the FlashStack layout (GOW1 player +0xc8, GOW2 +0x48); the value types: 0 text,
// 1 float, 2 (no data, "0" as text), 5 bool, 7 int, 9 a word.
#pragma once

#include "gow1/engine/flash_player.h"

namespace gowc::engine {

void push_bool(FlashStack& st, u32 v);                       // GOW1 0x173dc0, GOW2 0x269070
void push_float(FlashStack& st, f32 v);                      // GOW1 0x173e1c, GOW2 0x2690cc
void push_text(FlashStack& st, const char* src, s32 len);    // GOW1 0x173ed4, GOW2 0x2691e0
void push_value(FlashStack& st, u32 type, const void* v);    // GOW1 0x17462c, GOW2 0x269a80
const char* float_to_text(f32 f);                            // GOW1 0x173a74, GOW2 0x268c9c (the static buffer)
s32 utf8_char(const u8* s, s32* at, s32 len);              // GOW1 0x1773a4, GOW2 0x26c414
// value_alloc / flash_value_free / value_text / value_int: flash_player.h

}  // namespace gowc::engine
