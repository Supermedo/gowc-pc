// SuperMedo God of War Collection PC - the PS2 game's fixed GS post-process packets' writers that GOW1 and GOW2 share
// (moved from src/gow1/game/game_view_b.cpp): the packet helpers, the context-2 state block and the
// sprite strips. game_view_b.cpp (GOW1) and src/gow2/game/view_packets2.cpp build the fixed packets with them.
#pragma once
#include "gow1/mem/frame_arena.h"
#include "gow1/render/video.h"

namespace gowc::game {
namespace gsp {
be<u32>* cursor();
void set_cursor(be<u32>* p);
void put4(u32 a, u32 b, u32 c, u32 d);
void gif_tag(u32 nloop, u32 prim_word, u32 regs);
s32 strips_of(s32 span);
s32 frame_w16();
s32 frame_h16();
u64 zbuf_masked();
constexpr u32 kSpriteBlend = 0x41ab4000u;   // NREG 4, PRE, PRIM sprite: TME ABE FST CTXT 2
constexpr u32 kUvXyzUvXyz = 0x5353u;
void dma_call(mem::Arena* a);
mem::Arena* packet_arena_make(u32 size, u32 hi);
}  // namespace gsp

void gs_context2_state(u64 alpha, u64 test, u64 frame, u64 zbuf, u64 rgba);   // 0x145fb4 / 0x238684
void strips_shrink(s32 src_w, s32 src_h, s32 dst_w, s32 dst_h, u32 u0, u32 v0);   // 0x146110 / 0x2387e0
void strips_grow(s32 src_w, s32 src_h, s32 dst_w, s32 dst_h, u32 u0, u32 v0);     // 0x146200 / 0x2388d0
void strips_square(u32 size, u32 base);                                         // 0x1462fc / 0x2389cc
void strips_flat(s32 x0, s32 y0, s32 x1, s32 y1, u32 z);                        // 0x1463f4 / 0x238ac4
void frame_flat(u32 z);                                                         // 0x1464bc / 0x238b8c
void strips_textured(s32 x0, s32 y0, s32 x1, s32 y1, u32 z);                    // 0x1464e8 / 0x238bb8
void frame_textured(u32 z);                                                     // 0x146630 / 0x238d00
void frame_half_copy(u32 src, u64 dst);                                         // 0x14665c / 0x238d2c
}  // namespace gowc::game
