// SuperMedo God of War Collection PC - decompiled GOW1: case-insensitive name hash (unit 91).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

// h = h * 127 + upper(c) over the string (signed chars, a-z folded to A-Z); seed is the starting value
u32 name_hash(const char* name, u32 seed);   // 0x1b695c

// h = h * 127 + c, case kept
u32 name_hash_cased(const char* name, u32 seed);   // 0x1b6928
// the static texts and values the number formatters and the Flash actions hand out (0x69e658): the next
// call overwrites them
struct TextScratch {
    char number[0x20];         // 0x000 int_to_text / the Flash float text (0x173a74)
    be<f32> f;                 // 0x020 a sprite property read as a float
    be<s32> i;                 // 0x024 ... as an int
    u8 b[8];                   // 0x028 ... as a bool (its first byte)
    char path[0x100];          // 0x030 a sprite's target path, "Flash Movie"
    char fs_result[0x40];      // 0x130 the last FSCommand's result variable name
};
static_assert(sizeof(TextScratch) == 0x170);
extern TextScratch g_text_scratch;

const char* int_to_text(s32 n);                    // 0x1739e0 a static buffer

}  // namespace gowc::engine
