// SuperMedo God of War Collection PC - decompiled GOW1: a software copy of the PS2 GS's local memory, used
// to rearrange texture pixels between storage formats. Pixels are written into the scratch memory as one
// format (PSMCT32 / 16, PSMT8 / 4 page, block and column layouts) and read back as another. The scratch
// memory (g_006d3148) exists only during a conversion.
#pragma once
#include "gowc/types.h"

namespace gowc::render {

struct GsLocalMemory {
    bep<u8> mem;      // 0x00
    be<u32> words;    // 0x04 its size in 32-bit words
};
GOWC_SIZE(GsLocalMemory, 8);

// a w x h rectangle at (x, y) of the buffer at block bp, bw pages (64 pixels) wide; pixels packed in src/dst
void gs_write_32(s32 bp, s32 bw, s32 x, s32 y, s32 w, s32 h, const void* src);   // 0x1ee944
void gs_read_32(s32 bp, s32 bw, s32 x, s32 y, s32 w, s32 h, void* dst);          // 0x1eead4
void gs_write_16(s32 bp, s32 bw, s32 x, s32 y, s32 w, s32 h, const void* src);   // 0x1eec64
void gs_read_16(s32 bp, s32 bw, s32 x, s32 y, s32 w, s32 h, void* dst);          // 0x1eee08
void gs_write_8(s32 bp, s32 bw, s32 x, s32 y, s32 w, s32 h, const void* src);    // 0x1eefac
void gs_read_8(s32 bp, s32 bw, s32 x, s32 y, s32 w, s32 h, void* dst);           // 0x1ef16c
// 4-bit pixels, two to a byte (the low nibble first)
void gs_write_4(s32 bp, s32 bw, s32 x, s32 y, s32 w, s32 h, const void* src);    // 0x1ef32c
void gs_read_4(s32 bp, s32 bw, s32 x, s32 y, s32 w, s32 h, void* dst);           // 0x1ef578

// whole-texture conversions through a scratch memory
// a PSMT4 w x h texture as PSMCT32: (w/4, h/2) when w < h, else (w/2, h/4), returned in out_w / out_h
void gs_reswizzle_4_to_32(s32 w, s32 h, const void* src, void* dst, s32* out_w, s32* out_h);   // 0x1ef8a0
void gs_reswizzle_8_to_32(s32 w, s32 h, const void* src, void* dst);         // 0x1ef9f4 (w/2, h/2)
void gs_reswizzle_4_to_32_wide(s32 w, s32 h, const void* src, void* dst);    // 0x1efafc (w/2, h/4)
void gs_reswizzle_32_to_8(s32 w, s32 h, const void* src, void* dst);         // 0x1efc0c (from w/2 x h/2)
void gs_reswizzle_4_to_16(s32 w, s32 h, const void* src, void* dst);         // 0x1efd14 (w/2, h/2)

}  // namespace gowc::render
