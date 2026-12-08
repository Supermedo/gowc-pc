// SuperMedo God of War Collection PC - decompiled GOW1: the PS2-style packet writer. The remaster still
// builds the PS2 game's VIF/GIF packets (DMA tags, VIF UNPACK codes, GIF tags with A+D register writes)
// into frame arenas, one word at a time through a global write cursor; the renderer reads them back.
#pragma once
#include "gowc/types.h"
#include "gow1/mem/frame_arena.h"

extern "C" {
extern gowc::bep<gowc::be<gowc::u32>> g_0069e1d0;   // the write cursor
extern gowc::bep<gowc::be<gowc::u32>> g_0069e1d4;   // the open DMA tag
extern gowc::bep<gowc::u8> g_0069e1d8;              // the start of the arena in use
extern gowc::be<gowc::u32> g_0069e1dc;              // the arena stack's top (counts down from 0x100)
extern gowc::bep<gowc::be<gowc::u32>> g_0069e1e0;   // the open GIF tag
extern gowc::be<gowc::u32> g_0069e1e4;              // its bytes per loop
extern gowc::bep<gowc::be<gowc::u32>> g_0069e1e8;   // the open VIF UNPACK code
extern gowc::be<gowc::u32> g_0069e1ec;              // its write length (words per cycle)
extern gowc::be<gowc::u32> g_0069e1f0;              // its element count
extern gowc::u8 g_0069e1f4[0x400];                  // the arena stack (256 arenas)
extern gowc::u8 g_0069e1b4[0x14];                   // the marks stack: entries, count at +0x10
}

namespace gowc::render::vif {

void use_arena(mem::Arena* a);                       // 0x170768
void push_arena(mem::Arena* a);                      // inlined: saves the cursor of the one below
void pop_arena();                                    // inlined
void align16();                                      // inlined: zero words up to a 16-byte boundary
void begin_unpack(u32 a, u32 code, u32 b);           // 0x170a2c
u32 end_gif();                                       // 0x170b64 closes the GIF tag: its loop count
void end_unpack();                                   // 0x170a70 closes the UNPACK: its element count
void begin_dma(u32 tag);                             // 0x170628 a DMA tag (qwc filled by end_dma)
u32 end_dma();                                       // 0x170ab0 its qword count; returns the bytes written
void begin_direct();                                 // 0x170a08 a VIF DIRECT code (size by end_direct)
void end_direct();                                   // 0x1709e0
u32 end_packet();                                    // 0x170b94 a DMA END tag; returns the bytes written
void frame_arena_swap();                             // 0x1ddb98
void frame_arena_callbacks();                        // 0x1dde0c
void kick_first_ready();                             // 0x1dd9d4
void packet_marker(s32 a, s32 b);                    // 0x170690 (empty)

inline void put32(u32 v) {   // the PS3 code's "*++cursor = v" pattern, after the first word
    g_0069e1d0 = g_0069e1d0.get() + 1;
    *g_0069e1d0.get() = v;
}

// (native helpers for code built outside the GOW1 domain, e.g. src/gow2, which may not name the GOW1 placeholders;
// vif_writer.cpp) the cursor, the start of the arena in use, a word at the cursor and the cursor past it, and a GIF
// tag of four given words opened at the cursor (end_gif fills its loop count from loop_bytes)
be<u32>* cursor();
u8* arena_start();
mem::Arena* top_arena();           // the arena on top of the writer's stack
mem::Arena* frame_arena_third();   // the third frame arena (the black screen / MPEG copy kicks write it)
void put_word(u32 v);
void open_gif(u32 w0, u32 w1, u32 w2, u32 w3, u32 loop_bytes);

}  // namespace gowc::render::vif

namespace gowc::render {
void gs_frame_state_packet();   // 0x1dd068
void gs_frame_end_packet();     // 0x1dd410
void gs_black_screen_kick();    // 0x1dd860
void gs_mpeg_end_copy_kick();   // 0x1de1cc
void gs_black_screen_packets(); // 0x173444
void gs_mpeg_end_copy_packets(); // 0x172fb0
void gs_finish_packet();        // 0x1dd348
void gs_frame_copy_blend(u32 alpha);   // 0x171f58 the frame onto the other buffer at FIX alpha
void gs_frame_copy_filtered();         // 0x172334 the same through a half-pixel vertical filter
void gs_frame_zoom_copy(s32 plain);    // 0x172b58 the other buffer zoomed back onto the frame (no caller)
}  // namespace gowc::render
