// SuperMedo God of War Collection PC - decompiled GOW1 and GOW2: the PS2 GS memory layout (see gs_layout.h).
#include "gow1/render/gs_layout.h"

#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_006a2508;
}

namespace gowc::render {

GsVram g_gs_vram;   // @gow1 0069e828 @gow2 007f0e98

namespace {

GsBlockTable* tables() { return g_gs_vram.tables; }
be<s32>& table_slot(s32 log2w, s32 log2h, s32 kind) { return g_gs_vram.table_index[log2w][log2h][kind]; }

// the page shapes: 8 x 4 blocks (32-bit, 8-bit) or 4 x 8 blocks (16-bit, 4-bit)
struct PageShape {
    s32 shift;        // log2 page width
    s32 page_h;
    s32 col_px;       // block width
    s32 row_px;       // block height
    bool eight_cols;
};
constexpr PageShape kCT32 = {6, 32, 8, 8, true};      // PSMCT32/24, Z32/24, T8H, T4HL/HH
constexpr PageShape kT8 = {7, 64, 16, 16, true};      // PSMT8
constexpr PageShape kCT16 = {6, 64, 16, 8, false};    // PSMCT16/16S, Z16/16S
constexpr PageShape kT4 = {7, 128, 32, 16, false};    // PSMT4

// the mask of the first m columns' top blocks, m a run of low bits
u32 spread_cols(u32 m, bool eight) {
    if (eight) return (m & 3) | ((m << 2) & 0x30) | ((m << 12) & 0x30000) | ((m << 14) & 0x300000);
    return (m & 1) | ((m << 1) & 4) | ((m << 6) & 0x100) | ((m << 7) & 0x400);
}

// one word per page, row by row; the count: last row's start + its pages (rows * stride)
s32 fill(be<u32>* t, s32 w, s32 h, const PageShape& s, s32 stride) {
    static constexpr u32 kRowShift8[4] = {0, 2, 8, 10};
    static constexpr u32 kRowShift4[8] = {0, 1, 4, 5, 16, 17, 20, 21};
    const s32 page_w = 1 << s.shift;
    const u32* row_shift = s.eight_cols ? kRowShift8 : kRowShift4;
    const s32 rows = s.eight_cols ? 4 : 8;
    const u32 full = s.eight_cols ? 0x330033u : 0x505u;
    s32 count = 0, start = 0;
    for (s32 y = 0; h - y > 0; y += s.page_h, start += stride, t += stride) {
        count = start;
        if (w <= 0) continue;
        be<u32>* p = t;
        for (s32 x = 0; x < w; x += page_w) {
            const s32 rw = w - x;
            u32 cols = full;
            if (rw < page_w) {
                // the last page: whole blocks only, a sliver narrower than a block takes the first
                const u32 m = 0xffu >> (8 - rw / s.col_px);
                cols = m ? spread_cols(m, s.eight_cols) : 1;
            }
            const s32 rh = h - y;
            u32 v = cols;
            for (s32 i = 1; i < rows && rh > i * s.row_px; ++i) v |= cols << row_shift[i];
            *p++ = v;
            ++count;
        }
    }
    return count;
}

}  // namespace

// @gow1 001849cc @gow2 0027a048
be<u32>* gs_block_table(s16 w, s16 h, u32 psm, be<s32>* count, s32 /*unused*/, s32 use_scratch) {
    be<u32>* t;
    if (use_scratch == 0) {
        t = static_cast<be<u32>*>(mem::heap_alloc(mem::heap_current(), 0x400, 8));
    } else {
        g_006a2508 = 4u;
        t = static_cast<be<u32>*>(mem::g_mem.scratch.get());
    }
    // zeroes (pages of 64 x 32) + 1 words, at most 0x100, whatever the format
    const s32 pw = (s32(w) + 0x3f) >> 6;
    s32 n = pw * ((s32(h) + 0x1f) >> 5) + 1;
    if (n > 0x100) n = 0x100;
    for (s32 i = 0; i < n; ++i) t[i] = 0u;

    s32 c = 0;
    switch (psm) {
    case 0x00: case 0x01: case 0x1b: case 0x24: case 0x2c: case 0x30: case 0x31:
        c = fill(t, w, h, kCT32, pw);
        break;
    case 0x02: case 0x0a: case 0x32: case 0x3a:
        c = fill(t, w, h, kCT16, pw);
        break;
    case 0x13:
        c = fill(t, w, h, kT8, (s32(w) + 0x7f) >> 7);
        break;
    case 0x14:
        c = fill(t, w, h, kT4, (s32(w) + 0x7f) >> 7);
        break;
    default:
        break;
    }
    *count = c;
    return t;
}

// @gow1 00185f80 @gow2 0027abf4  (GOW2 has no PSMT4HL/HH buffers)
s32 vram_claim(u32 base, s16 w, s16 h, u16 psm) {
    be<s32> n;
    be<u32>* t = gs_block_table(w, h, psm, &n, 0, 1);
    switch (psm) {
    case 0x00: case 0x02: case 0x0a: case 0x13: case 0x14: case 0x30: case 0x32: case 0x3a:
        vram_mark(base, t, n);
        break;
    case 0x01: case 0x31: vram_mark_rgb(base, t, n); break;
    case 0x1b: vram_mark_alpha(base, t, n); break;
#if GOWC_GAME == 1
    case 0x24: vram_mark_nibble(base, t, n, 1); break;
    case 0x2c: vram_mark_nibble(base, t, n, 2); break;
#endif
    default: break;
    }
    return s32(base);
}

// @gow1 001859d0 @gow2 0027af54
s32 vram_place(s16 w, s16 h, u16 psm, be<s32>* end) {
    be<s32> n;
    be<u32>* t = gs_block_table(w, h, psm, &n, 1, 1);
    s32 base = 0;
    switch (psm) {
    case 0x00: case 0x02: case 0x0a: case 0x13: case 0x14: case 0x30: case 0x32: case 0x3a:
        base = vram_find(t, n);
        break;
    case 0x01: case 0x31: base = vram_find_rgb(t, n); break;
    case 0x1b: base = vram_find_alpha(t, n); break;
#if GOWC_GAME == 1
    case 0x24: base = vram_find_nibble(t, n, 1); break;
    case 0x2c: base = vram_find_nibble(t, n, 2); break;
#endif
    default: break;
    }
    if (base != -1) {
        switch (psm) {
        case 0x00: case 0x02: case 0x0a: case 0x13: case 0x14: case 0x30: case 0x32: case 0x3a:
            vram_mark(u32(base), t, n);
            break;
        case 0x01: case 0x31: vram_mark_rgb(u32(base), t, n); break;
        case 0x1b: vram_mark_alpha(u32(base), t, n); break;
#if GOWC_GAME == 1
        case 0x24: vram_mark_nibble(u32(base), t, n, 1); break;
        case 0x2c: vram_mark_nibble(u32(base), t, n, 2); break;
#endif
        default: break;
        }
    }
    if (end) *end = base + (s32(n) << 5);   // also when nothing was found (-1 + size)
    return base;
}

// one table per (power-of-two w, h up to 512, 4/8/16/32-bit); textures of the same block layout share one
// @gow1 0018514c @gow2 0027a7e8
void gs_block_tables_init() {
    g_gs_vram.table_count = 0;
    for (s32 a = 0; a < 10; ++a)
        for (s32 b = 0; b < 10; ++b)
            for (s32 k = 0; k < 4; ++k) table_slot(a, b, k) = -1;

    for (s32 i = 0, h = 1; i < 10; ++i, h <<= 1) {
        for (s32 j = 0, w = 1; j < 10; ++j, w <<= 1) {
            for (s32 k = 0; k < 4; ++k) {
                be<s32>& slot = table_slot(j, i, k);
                if (s32(slot) != -1) continue;
                const s32 n = g_gs_vram.table_count;
                GsBlockTable& e = tables()[n];
                e.w = w;
                e.h = h;
                e.kind = k;
                switch (k) {
                case 0: e.psm = 0x14u; e.size = (w * h) / 2; break;
                case 1: e.psm = 0x13u; e.size = w * h; break;
                case 2: e.psm = 2u; e.size = w * (h * 2); break;
                case 3: e.psm = 0u; e.size = h * (w * 4); break;
                }
                e.table = gs_block_table(s16(s32(e.w)), s16(s32(e.h)), u16(u32(e.psm)), &e.count, 1, 0);

                // an earlier table with the same words?
                const s32 c = e.count;
                s32 m = 0;
                for (; m < n; ++m) {
                    const GsBlockTable& o = tables()[m];
                    if (s32(o.count) != c) continue;
                    if (c == 0) break;
                    if (c < 0) continue;
                    s32 i2 = 0;
                    while (i2 < c && u32(o.table.get()[i2]) == u32(e.table.get()[i2])) ++i2;
                    if (i2 == c) break;
                }
                slot = m;
                if (m == n) {
                    g_gs_vram.table_count = n + 1;
                } else {
                    mem::free(e.table.get());
                    e.table = nullptr;
                }
            }
        }
    }

    // the tables themselves are not kept
    for (s32 t = 0; t < s32(g_gs_vram.table_count); ++t) {
        mem::free(tables()[t].table.get());
        tables()[t].table = nullptr;
    }
    tables()[0].size = 0x100;
}

// @gow1 0018676c @gow2 0027b840
void gs_layout_init() {
#if GOWC_GAME == 1
    std::memset(g_gs_vram.maps, 0, sizeof g_gs_vram.maps);
#else
    // the two maps and the four cursors cleared, and a 128 x 128 buffer placed before the frame buffers are
    // marked
    for (u32 i = 0; i < 0x200; ++i) {
        g_gs_vram.maps[1][i] = 0u;
        g_gs_vram.maps[0][i] = 0u;
    }
    g_gs_vram.cursors[1] = 0u;
    g_gs_vram.cursors[3] = 0u;
    g_gs_vram.cursors[2] = 0u;
    g_gs_vram.cursors[0] = 0u;
    g_gs_vram.page_80 = vram_place(0x80, 0x80, u16(u32(g_video.fmt_14)), nullptr);
#endif
    // the colour/depth buffers (video offsets are pages: << 5 makes blocks)
    vram_claim(u32(g_video.offsets[0]) << 5, s16(u32(g_video.render_w)), s16(u32(g_video.render_h)),
               u16(u32(g_video.fmt_18)));
    vram_claim(u32(g_video.offsets[2]) << 5, s16(u32(g_video.display_w)), s16(u32(g_video.display_h)),
               u16(u32(g_video.fmt_14)));
    vram_claim(u32(g_video.offsets[1]) << 5, s16(u32(g_video.render_w)), s16(u32(g_video.render_h)),
               u16(u32(g_video.color_fmt)));
#if GOWC_GAME == 1
    for (int i = 0; i < 6; ++i) g_gs_vram.cursors[i] = 0u;
#endif
    g_gs_vram.page_40 = vram_place(0x40, s16(u32(g_video.render_h)), u16(u32(g_video.fmt_18)), nullptr);
}

#if GOWC_GAME == 1
void vram_pool_copy_60_to_20(u8* pool);   // 0x1e0ec0 (gs_texture.cpp)
#endif

// @gow1 00184884 @gow2 00279f00  each VRAM pool's map 0x60 becomes its map 0x20 (moved from engine/server_class.cpp,
// )
void vram_pools_copy() {
    for (s32 i = 0; i < s32(g_gs_vram.table_count); ++i) {
        if (u32(g_gs_vram.table_pools[i]) == 0) continue;
        u8* pool = ptr<u8>(u32(g_gs_vram.table_pools[i]));
#if GOWC_GAME == 1
        vram_pool_copy_60_to_20(pool);
#else
        // (GOW2 0x2d9d24, the same function: gs_texture.cpp is not built for gow2 and is not to be split while works in it, so its one line is written out here; move it to src/engine/render/vram_slot.cpp later)
        for (u32 k = 0; k < 8; ++k) reinterpret_cast<be<u32>*>(pool + 0x20)[k] = u32(reinterpret_cast<be<u32>*>(pool + 0x60)[k]);
#endif
    }
}

}  // namespace gowc::render
