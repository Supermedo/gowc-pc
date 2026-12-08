// SuperMedo God of War Collection PC - decompiled GOW1: the PS2 GS memory layout. The remaster still lays
// its buffers out the PS2 way: a texture of w x h in a pixel format (PSM) covers GS pages (8 KB each, 32
// blocks of 256 bytes); for every page it covers, a table word holds the mask of the blocks it uses. The
// tables mark buffers in the page-usage maps (0x69e828) and find free space for new ones.
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"

namespace gowc::render {

// a (w, h, format) table, deduplicated (0x6a004c, stride 0x1c, up to 64)
struct GsBlockTable {
    be<s32> w, h;           // 0x00
    be<s32> kind;           // 0x08 0: PSMT4  1: PSMT8  2: PSMCT16  3: PSMCT32
    be<u32> psm;            // 0x0c
    be<s32> size;           // 0x10 bytes
    bep<be<u32>> table;     // 0x14 freed again once all tables are built
    be<s32> count;          // 0x18 table words
};
GOWC_SIZE(GsBlockTable, 0x1c);

// the GS memory state, one block (GOW1 0x69e828, GOW2 0x7f0e98): the page-usage maps and their search cursors
// (gs_vram.cpp), the texture ring (gs_vram_ring.cpp), the block tables (gs_layout.cpp) and the VRAM slot pools
// (texture_vram.cpp). GOW2 has two maps (colour, alpha) instead of three (colour, low and high nibble), four
// cursors instead of six, keeps the table index before the per-table texture counts and adds a second buffer
// placed at layout time. Code that walks the maps reads words past a map's end (vram_word)
struct GsVram {
    be<u32> maps[GOWC_PICK(3, 2)][0x200];   // 0x0000 one bit per block of each page
    be<u32> cursors[GOWC_PICK(6, 4)];       // 0x1800 / 0x1000 the search start pages
    be<u32> ring_newest;                    // 0x1818 / 0x1010 the texture ring: the newest texture
    be<u32> ring_oldest;                    // 0x181c / 0x1014 the oldest
    be<u32> ring_start;                     // 0x1820 / 0x1018 the ring's first page
    GsBlockTable tables[64];                // 0x1824 / 0x101c deduplicated (w, h, kind) tables
    be<u32> slot_pool;                      // 0x1f24 / 0x171c the 12-byte VRAM slot pool
    be<s32> table_count;                    // 0x1f28 / 0x1720
    be<u32> table_pools[0x40];              // 0x1f2c / 0x1724 per table: its VRAM slot pool, if any
#if GOWC_GAME == 1
    be<u32> table_users[0x40];              // 0x202c per table: the textures using it
    be<u32> pool_pool;                      // 0x212c the 0x94-byte slot pools come from here
    be<s32> table_index[10][10][4];         // 0x2130 [log2 w][log2 h][kind]: the table, or -1
#else
    be<s32> table_index[10][10][4];         // 0x1824
    be<u32> table_users[0x40];              // 0x1e64
#endif
    be<u32> heap;                           // 0x2770 / 0x1f64 the heap the pools came from
#if GOWC_GAME == 2
    be<u32> pool_pool;                      // 0x1f68
    be<s32> page_80;                        // 0x1f6c a 128 x 128 buffer (gs_layout_init)
#endif
    be<s32> page_40;                        // 0x2774 / 0x1f70 a 64-pixel-wide buffer (gs_layout_init)
#if GOWC_GAME == 2
    be<s32> no_slot_pools;                  // 0x1f74 nonzero: the relayout makes no slot pools (texture_vram2.cpp)
#endif
    u8 kind_of_bpp[0x24];                   // 0x2778 / 0x1f78 the table kind of a bpp (4, 8, 16, 24, 32)
};
GOWC_OFFSET(GsVram, cursors, GOWC_PICK(0x1800, 0x1000));
GOWC_OFFSET(GsVram, ring_newest, GOWC_PICK(0x1818, 0x1010));
GOWC_OFFSET(GsVram, tables, GOWC_PICK(0x1824, 0x101c));
GOWC_OFFSET(GsVram, slot_pool, GOWC_PICK(0x1f24, 0x171c));
GOWC_OFFSET(GsVram, table_pools, GOWC_PICK(0x1f2c, 0x1724));
GOWC_OFFSET(GsVram, table_users, GOWC_PICK(0x202c, 0x1e64));
GOWC_OFFSET(GsVram, pool_pool, GOWC_PICK(0x212c, 0x1f68));
GOWC_OFFSET(GsVram, table_index, GOWC_PICK(0x2130, 0x1824));
GOWC_OFFSET(GsVram, heap, GOWC_PICK(0x2770, 0x1f64));
GOWC_OFFSET(GsVram, page_40, GOWC_PICK(0x2774, 0x1f70));
GOWC_OFFSET(GsVram, kind_of_bpp, GOWC_PICK(0x2778, 0x1f78));
GOWC_SIZE(GsVram, GOWC_PICK(0x279c, 0x1f9c));
extern GsVram g_gs_vram;
// word i of the block from its start (the maps, then what follows them)
inline be<u32>& vram_word(u32 i) { return reinterpret_cast<be<u32>*>(&g_gs_vram)[i]; }

// the block masks of a w x h texture of format psm, one word per page row by row; *count = the words.
// use_scratch: build it in the memory manager's scratch block, else allocate 0x400 bytes on the current heap
be<u32>* gs_block_table(s16 w, s16 h, u32 psm, be<s32>* count, s32 unused, s32 use_scratch);   // 0x1849cc
s32 vram_claim(u32 base, s16 w, s16 h, u16 psm);           // 0x185f80 marks a buffer at block base; returns base
s32 vram_place(s16 w, s16 h, u16 psm, be<s32>* end);       // 0x1859d0 finds room and marks it: base or -1
void gs_block_tables_init();                               // 0x18514c
void gs_layout_init();                                     // 0x18676c

// the allocator (gs_vram.cpp): mark a table into the page maps at block base / find the first block where it
// fits (-1: none). Per format: 32-bit all maps, 24-bit RGB, PSMT8H both nibbles, PSMT4HL/HH one (half 1/2)
void vram_mark(u32 base, const be<u32>* t, s32 n);                    // 0x1833d0
void vram_mark_rgb(u32 base, const be<u32>* t, s32 n);                // 0x1834e4
void vram_mark_alpha(u32 base, const be<u32>* t, s32 n);              // 0x1835b0
void vram_mark_nibble(u32 base, const be<u32>* t, s32 n, s32 half);   // 0x18368c
s32 vram_find(const be<u32>* t, s32 n);                               // 0x183768
s32 vram_find_rgb(const be<u32>* t, s32 n);                           // 0x183ab8
s32 vram_find_alpha(const be<u32>* t, s32 n);                         // 0x183c50
s32 vram_find_nibble(const be<u32>* t, s32 n, s32 half);              // 0x183ea4
// gives a buffer at block base back: its blocks cleared in the format's maps, the matching cursors reset
void vram_release(s32 base, s16 w, s16 h, u16 psm);                   // 0x185558

void vram_pools_copy();   // 0x184884 / GOW2 0x279f00 each VRAM pool's map 0x60 becomes its map 0x20

}  // namespace gowc::render
