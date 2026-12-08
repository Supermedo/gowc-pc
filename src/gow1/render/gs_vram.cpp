// SuperMedo God of War Collection PC - decompiled GOW1 and GOW2: the GS memory allocator (see gs_layout.h).
// GOW1 keeps three page-usage maps of 0x200 pages (4 MB), one bit per block: map 0 the colour bytes (RGB), maps 1
// and 2 the high byte's low and high nibbles (what PSMT8H and PSMT4HL/HH textures live in). GOW2 keeps two: RGB
// and the alpha byte (PSMT8H), and has no PSMT4HL/HH buffers. A buffer is a block table (gs_block_table) placed
// at a block address; find looks for the first block where it overlaps nothing.
#include "gow1/render/gs_layout.h"

namespace gowc::render {

namespace {

constexpr u32 kPages = 0x200;
constexpr u32 kRGB = 0, kLo = 0x200, kHi = 0x400;   // map word offsets (GOW2: kLo is the alpha map)

// map word i (map * 0x200 + page). The PS3 code reads one word past a map at the end of memory: past the
// last map that is the first cursor
be<u32>& mw(u32 i) { return vram_word(i); }

// 0: first page not full in all maps  1: first page with a run of 4 free blocks  2: RGB  3: nibbles (GOW2:
// alpha)  4: low nibble  5: high nibble (and any other map index)
be<u32>& cursor(int i) { return g_gs_vram.cursors[i]; }

// a page's used blocks in every map. GOW2 still ORs three words 0x200 apart: its third is past the two maps
// (the cursors, the ring and the block tables)
u32 used(u32 p) { return u32(mw(kRGB + p)) | u32(mw(kLo + p)) | u32(mw(kHi + p)); }

// the used blocks of pages p and p + 1 (the search window: GOW2 looks at its two maps only)
u64 window(u32 p) {
#if GOWC_GAME == 1
    return (u64(used(p + 1)) << 32) | used(p);
#else
    return (u64(u32(mw(kRGB + p + 1)) | u32(mw(kLo + p + 1))) << 32) | (u32(mw(kRGB + p)) | u32(mw(kLo + p)));
#endif
}

#if GOWC_GAME == 2
// one map's pages p and p + 1
u64 window_of(u32 map, u32 p) { return (u64(u32(mw(map + p + 1))) << 32) | u32(mw(map + p)); }

// page by page from p, then the 32 shifts in it: the first block where the table overlaps nothing in the
// window (the first word is tested before the count, so a count of 0 behaves like 1)
template <class Win>
s32 search_pages(const be<u32>* t, s32 n, u32 p, Win win) {
    const u32 last = kPages - u32(n);
    if (p >= last) return -1;
    do {
        for (u32 s = 0; s < 32; ++s) {
            if ((u64(u32(t[0])) << s) & win(p)) continue;
            if (u32(n) < 2) return s32(p * 32 + s);
            for (u32 i = 1;; ++i) {
                if ((u64(u32(t[i])) << s) & win(p + i)) break;
                if (i + 1 == u32(n)) return s32(p * 32 + s);
            }
        }
    } while (++p != last);
    return -1;
}
#endif

// no 4 free blocks in a row start in page p
bool no_free_run4(u32 p) {
    u64 z = (window(p) << 1) | 1;
    z |= z << 1;
    z |= z << 2;
    return u32(z >> 4) == 0xffffffffu;
}

// OR the table into a map at block base (spilling into the next page when not page aligned)
void mark_map(u32 map, u32 base, const be<u32>* t, s32 n) {
    const u32 p = base >> 5, sh = base & 31;
    for (u32 i = 0; i < u32(n); ++i) {
        const u32 v = t[i];
        mw(map + p + i) = u32(mw(map + p + i)) | (v << sh);
        if (sh) mw(map + p + i + 1) = u32(mw(map + p + i + 1)) | (v >> (32 - sh));
    }
}

#if GOWC_GAME == 1
// the table at block b overlaps nothing in map a (and map b2, unless ~0)
bool fits(const be<u32>* t, s32 n, s32 b, u32 a, u32 b2) {
    const u32 p = u32(b >> 5), sh = u32(b) & 31;
    for (u32 i = 0; i < u32(n); ++i) {
        const u32 lo = u32(t[i]) << sh;
        const u32 hi = sh ? u32(t[i]) >> (32 - sh) : 0;   // srw by 32 gives 0
        if ((lo & mw(a + p + i)) || (hi & mw(a + p + i + 1))) return false;
        if (b2 != ~0u && ((lo & mw(b2 + p + i)) || (hi & mw(b2 + p + i + 1)))) return false;
    }
    return true;
}

// block by block from the cursor page: the first block where the table fits, or -1
s32 find_blocks(const be<u32>* t, s32 n, s32 page, u32 a, u32 b2) {
    s32 b = s32(u32(page) << 5);
    if (b > 0x3fff) return -1;
    u32 end = u32(b) + (u32(n) << 5);
    if (end > 0x4000) return -1;
    if (n == 0) return b;
    for (;;) {
        if (fits(t, n, b, a, b2)) return b;
        if (b == 0x3fff) return -1;
        ++b;
        if (++end > 0x4000) return -1;
    }
}
#endif

// move a cursor past the pages whose map words are all full
template <class Full>
s32 advance(int c, Full full) {
    s32 p = s32(cursor(c));
    if (p <= 0x1ff && full(u32(p))) {
        do ++p;
        while (p < s32(kPages) && full(u32(p)));
    }
    cursor(c) = u32(p);
    return p;
}

}  // namespace

// every map (GOW2: RGB and alpha)
// @gow1 001833d0 @gow2 00278e74
void vram_mark(u32 base, const be<u32>* t, s32 n) {
    mark_map(kRGB, base, t, n);
    mark_map(kLo, base, t, n);
#if GOWC_GAME == 1
    mark_map(kHi, base, t, n);
#endif
}

// @gow1 001834e4 @gow2 00278f48
void vram_mark_rgb(u32 base, const be<u32>* t, s32 n) { mark_map(kRGB, base, t, n); }

// both nibbles (GOW2: the alpha map)
// @gow1 001835b0 @gow2 00279014
void vram_mark_alpha(u32 base, const be<u32>* t, s32 n) {
    mark_map(kLo, base, t, n);
#if GOWC_GAME == 1
    mark_map(kHi, base, t, n);
#endif
}

#if GOWC_GAME == 1
// @gow1 0018368c
void vram_mark_nibble(u32 base, const be<u32>* t, s32 n, s32 half) { mark_map(u32(half) << 9, base, t, n); }
#endif

// page by page, then the 32 shifts in it; pages from 0x200 - n on are never tried
// @gow1 00183768 @gow2 002790cc
s32 vram_find(const be<u32>* t, s32 n) {
    u32 p;
    if ((u32(t[0]) & 0xf) == 0xf) {
        // the table starts with 4 blocks in a row: skip the pages where no such run starts
        p = cursor(1);
        if (p <= 0x1ff) {
            while (no_free_run4(p))
                if (++p == kPages) break;
        }
        cursor(1) = p;
    } else {
        p = cursor(0);
        if (p <= 0x1ff && used(p) == 0xffffffffu) {
            do ++p;
            while (p < kPages && used(p) == 0xffffffffu);
        }
        cursor(0) = p;
        if (p > u32(cursor(1))) cursor(1) = p;
    }
#if GOWC_GAME == 1
    const u32 last = kPages - u32(n);
    if (p >= last) return -1;
    for (; p != last; ++p) {
        for (u32 s = 0; s < 32; ++s) {
            u32 i = 0;
            for (; i < u32(n); ++i)
                if ((u64(u32(t[i])) << s) & window(p + i)) break;
            if (i >= u32(n)) return s32(p * 32 + s);
        }
    }
    return -1;
#else
    return search_pages(t, n, p, window);
#endif
}

// GOW1 goes block by block, GOW2 page by page and the 32 shifts in it
// @gow1 00183ab8 @gow2 002794ac
s32 vram_find_rgb(const be<u32>* t, s32 n) {
    const s32 p = advance(2, [](u32 q) { return u32(mw(kRGB + q)) == 0xffffffffu; });
#if GOWC_GAME == 1
    return find_blocks(t, n, p, kRGB, ~0u);
#else
    return search_pages(t, n, u32(p), [](u32 q) { return window_of(kRGB, q); });
#endif
}

// @gow1 00183c50 @gow2 00279698
s32 vram_find_alpha(const be<u32>* t, s32 n) {
#if GOWC_GAME == 1
    const s32 p = advance(3, [](u32 q) {
        return u32(mw(kLo + q)) == 0xffffffffu && u32(mw(kHi + q)) == 0xffffffffu;
    });
    return find_blocks(t, n, p, kLo, kHi);
#else
    const s32 p = advance(3, [](u32 q) { return u32(mw(kLo + q)) == 0xffffffffu; });
    return search_pages(t, n, u32(p), [](u32 q) { return window_of(kLo, q); });
#endif
}

#if GOWC_GAME == 1
// the cursor skips pages full in the nibble's map only, but the search also checks the RGB map
// @gow1 00183ea4
s32 vram_find_nibble(const be<u32>* t, s32 n, s32 half) {
    const u32 map = u32(half) << 9;
    const s32 p = advance(half == 1 ? 4 : 5, [map](u32 q) { return u32(mw(map + q)) == 0xffffffffu; });
    return find_blocks(t, n, p, kRGB, map);
}
#endif

namespace {
// clear the table's blocks (bit i of the table = block base + i) in a map
void clear_map(u32 map, s32 base, const be<u32>* t, s32 n) {
    const s32 bits = n << 5;
    for (s32 i = 0; i < bits; ++i) {
        if (!(u32(t[i >> 5]) & (1u << (i & 31)))) continue;
        const s32 b = i + base;
        be<u32>& w = mw(map + u32(b >> 5));
        w = u32(w) & ~(1u << (b & 31));
    }
}
}  // namespace

// @gow1 00185558 @gow2 0027acdc  the maps cleared per format as vram_claim marked them (GOW1: one pass over the
// table bits per map in the PS3 code, GOW2 one pass for both; the same result), then the cursors of those maps
// back to page 0
void vram_release(s32 base, s16 w, s16 h, u16 psm) {
    be<s32> n;
    const be<u32>* t = gs_block_table(w, h, psm, &n, 0, 1);
    switch (psm) {
    case 0x00: case 0x02: case 0x0a: case 0x13: case 0x14: case 0x30: case 0x32: case 0x3a:
        clear_map(kRGB, base, t, n);
        clear_map(kLo, base, t, n);
#if GOWC_GAME == 1
        clear_map(kHi, base, t, n);
#endif
        cursor(1) = 0u;
        cursor(0) = 0u;
        break;
    case 0x01: case 0x31:
        clear_map(kRGB, base, t, n);
        cursor(2) = 0u;
        break;
    case 0x1b:
        clear_map(kLo, base, t, n);
#if GOWC_GAME == 1
        clear_map(kHi, base, t, n);
#endif
        cursor(3) = 0u;
        break;
#if GOWC_GAME == 1
    case 0x24:
        clear_map(kLo, base, t, n);
        cursor(4) = 0u;
        break;
    case 0x2c:
        clear_map(kHi, base, t, n);
        cursor(5) = 0u;
        break;
#endif
    default:
        break;
    }
}

}  // namespace gowc::render
