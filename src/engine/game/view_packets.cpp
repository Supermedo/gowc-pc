// SuperMedo God of War Collection PC - the PS2 game's fixed GS post-process packets' writers that GOW1 and GOW2 share
// (moved from src/gow1/game/game_view_b.cpp; see that file's head for what they build).
#include "engine/game/view_packets.h"

#include "gow1/mem/heap.h"
#include "gow1/render/vif_packet.h"

namespace gowc::game {

using render::g_video;

namespace gsp {

be<u32>* cursor() { return g_0069e1d0.get(); }
void set_cursor(be<u32>* p) { g_0069e1d0 = p; }

// one packed GIF qword at the cursor: four words
void put4(u32 a, u32 b, u32 c, u32 d) {
    be<u32>* q = cursor();
    q[0] = a;
    q[1] = b;
    q[2] = c;
    q[3] = d;
    set_cursor(q + 4);
}

// a GIF tag at the cursor (word 3 zero)
void gif_tag(u32 nloop, u32 prim_word, u32 regs) { put4(nloop, prim_word, regs, 0u); }

// the strip count of a span of `span` 1/16 pixels: 32-pixel (0x200) strips, signed, rounded up (srawi + addze)
s32 strips_of(s32 span) { return (span + 0x1ff) / 512; }

// the GS frame size in 1/16 pixels (slwi then extsw: the 32-bit product, sign-extended)
s32 frame_w16() { return s32(u32(g_video.render_w) << 4); }
s32 frame_h16() { return s32(u32(g_video.render_h) << 4); }

// ZBUF_2 of the depth buffer with writes masked (the frame-time packets' Z state)
u64 zbuf_masked() { return u64(u32(g_video.color_fmt)) << 24 | u64(u32(g_video.offsets[1])) | 1ull << 32; }


// The 8-byte DMA CALL of a fixed packet arena (word 0 CALL, word 1 the arena's buffer), after zero words up
// to a qword (no VIF codes in the upper half: the PS3 writes only these two words)
void dma_call(mem::Arena* a) {
    const u32 target = addr_of(a->lo.get());
    be<u32>* p = cursor();
    while (addr_of(p) & 0xf) *p++ = 0u;
    p[1] = target;
    p[0] = 0x50000000u;
    set_cursor(p + 2);
}

// a fixed packet arena: an Arena over a 64-byte aligned buffer of `size` bytes on the current heap; the high
// cursor is set `hi` bytes up (for some sizes the PS3 sets it past the end: 0x240 -> 0x250 and so on)
mem::Arena* packet_arena_make(u32 size, u32 hi) {
    auto* a = static_cast<mem::Arena*>(mem::alloc(0x658));
    a->flags = 0;
    a->vt = &mem::g_arena_vt;
    for (auto& m : a->marks) m = -1;
    a->_648 = 0;
    a->_650 = 0;
    u8* buf = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x40));
    a->hi = buf + hi;
    a->flags = u32(a->flags) | mem::kArenaOwnsBuffer;
    a->base = buf;
    a->lo_start = buf;
    a->lo = buf;
    return a;
}

}  // namespace gsp

using namespace gsp;

// ---- the GS state of the frame-time packets

// A GIF A+D block of 7 registers at the cursor (the tag is written over the cursor's qword; the data
// follows): ZBUF_2, TEST_2, XYOFFSET_2 0, SCISSOR_2 over the frame, ALPHA_2, RGBAQ (Q 1.0), FRAME_2
// @gow1 00145fb4 @gow2 00238684
void gs_context2_state(u64 alpha, u64 test, u64 frame, u64 zbuf, u64 rgba) {
    be<u32>* t = cursor();
    t[0] = 7u;              // NLOOP 7
    t[3] = 0u;
    t[2] = 0xeu;            // A+D
    t[1] = 0x10000000u;     // NREG 1
    auto* d = reinterpret_cast<be<u64>*>(t + 4);
    d[0] = zbuf;
    d[1] = 0x4f;
    d[2] = test;
    d[3] = 0x48;
    d[4] = 0;
    d[5] = 0x19;
    d[6] = ((u64(u32(g_video.render_w)) - 1) << 16 & 0xffffffff0000ull) | (u64(u32(g_video.render_h)) - 1) << 48;
    d[7] = 0x41;
    d[8] = alpha;
    d[9] = 0x43;
    d[10] = rgba | 0x3f80000000000000ull;
    d[11] = 1;
    d[12] = frame;
    d[13] = 0x4d;
    set_cursor(t + 0x20);
}

// ---- the fixed packets' sprite strips (texture coordinates and positions in 1/16 pixels)

// A shrinking copy: n = strips over src_w, no EOP; each strip's UV steps 0x200 from (u0, v0) to
// (u0 + .., v0 + src_h), its XYZ2 steps dst_w / n from (0, 0) down to dst_h
// @gow1 00146110 @gow2 002387e0
void strips_shrink(s32 src_w, s32 src_h, s32 dst_w, s32 dst_h, u32 u0, u32 v0) {
    const s32 n = strips_of(src_w);
    const s32 step = n != 0 ? dst_w / n : 0;   // divw: no trap; unused when n <= 0
    gif_tag(u32(n), kSpriteBlend, kUvXyzUvXyz);
    if (n <= 0) return;
    u32 u = u0;
    u32 x = 0;
    for (s32 i = 0; i < n; ++i) {
        put4(u, v0, 0u, 0u);                     // UV
        u += 0x200;
        put4(x, 0u, 0u, 0u);                     // XYZ2
        x += u32(step);
        put4(u, v0 + u32(src_h), 0u, 0u);        // UV
        put4(x, u32(dst_h), 0u, 0u);             // XYZ2
    }
}

// A growing copy: n = strips over dst_w, EOP; the UV steps src_w / n from (u0, v0), the XYZ2 0x200
// @gow1 00146200 @gow2 002388d0
void strips_grow(s32 src_w, s32 src_h, s32 dst_w, s32 dst_h, u32 u0, u32 v0) {
    const s32 n = strips_of(dst_w);
    const s32 step = n != 0 ? src_w / n : 0;
    gif_tag(u32(n) | 0x8000u, kSpriteBlend, kUvXyzUvXyz);
    if (n <= 0) return;
    u32 u = u0;
    u32 x = 0;
    for (s32 i = 0; i < n; ++i) {
        put4(u, v0, 0u, 0u);                     // UV
        u += u32(step);
        put4(x, 0u, 0u, 0u);                     // XYZ2
        x += 0x200;
        put4(u, v0 + u32(src_h), 0u, 0u);        // UV
        put4(x, u32(dst_h), 0u, 0u);             // XYZ2
    }
}

// A same-size copy of a size x size square (size in pixels), the texture coordinates offset by `base`
// @gow1 001462fc @gow2 002389cc
void strips_square(u32 size, u32 base) {
    const u32 s16 = size << 4;
    const s32 n = strips_of(s32(s16));
    gif_tag(u32(n) | 0x8000u, kSpriteBlend, kUvXyzUvXyz);
    if (n <= 0) return;
    u32 x = 0;
    for (s32 i = 0; i < n; ++i) {
        put4(base + x, base, 0u, 0u);            // UV
        put4(x, 0u, 0u, 0u);                     // XYZ2
        x += 0x200;
        put4(base + x, s16 + base, 0u, 0u);      // UV
        put4(x, s16, 0u, 0u);                    // XYZ2
    }
}

// Flat sprites (XYZ2 pairs, no texture) from (x0, y0) to (x1, y1) at depth z, in 32-pixel strips; the first
// strip's right edge is x0 + 0x200 unclamped, the later ones are clamped to x1
// @gow1 001463f4 @gow2 00238ac4
void strips_flat(s32 x0, s32 y0, s32 x1, s32 y1, u32 z) {
    const s32 n = strips_of(x1 - x0);
    gif_tag(u32(n) | 0x8000u, 0x21234000u, 0x55u);   // NREG 2, PRE, PRIM sprite CTXT 2: XYZ2, XYZ2
    if (n <= 0) return;
    s32 x = x0;
    s32 xe = x0 + 0x200;
    for (s32 i = 0; i < n; ++i) {
        const s32 next = xe + 0x200;
        put4(u32(x), u32(y0), z, 0u);
        x += 0x200;
        put4(u32(xe), u32(y1), z, 0u);
        xe = x1 <= next ? x1 : next;
    }
}

// @gow1 001464bc @gow2 00238b8c  a flat sprite over the whole frame at depth z
void frame_flat(u32 z) { strips_flat(0, 0, frame_w16(), frame_h16(), z); }

// Textured sprites from (x0, y0) to (x1, y1) at depth z sampling the same place (texel centres +0.5:
// UV = XYZ + 8), the strips as strips_flat's
// @gow1 001464e8 @gow2 00238bb8
void strips_textured(s32 x0, s32 y0, s32 x1, s32 y1, u32 z) {
    const s32 n = strips_of(x1 - x0);
    gif_tag(u32(n) | 0x8000u, kSpriteBlend, kUvXyzUvXyz);
    if (n <= 0) return;
    s32 x = x0;
    s32 xe = x0 + 0x200;
    for (s32 i = 0; i < n; ++i) {
        const s32 next = xe + 0x200;
        put4(u32(x + 8), u32(y0 + 8), 0u, 0u);   // UV
        put4(u32(x), u32(y0), z, 0u);            // XYZ2
        x += 0x200;
        put4(u32(xe + 8), u32(y1 + 8), 0u, 0u);  // UV
        put4(u32(xe), u32(y1), z, 0u);           // XYZ2
        xe = x1 <= next ? x1 : next;
    }
}

// @gow1 00146630 @gow2 00238d00  a textured sprite over the whole frame at depth z
void frame_textured(u32 z) { strips_textured(0, 0, frame_w16(), frame_h16(), z); }

// The frame halved into the buffer at `dst` (FRAME_2 data without the FBW: the frame's width is or'ed
// in): context-2 state (Z masked, TEST 0x30000, the scissor two frames high, grey RGBAQ, TEXA alpha 0x80,
// a texture flush, point sampling, TEX0 the frame at block `src` * 32), then 16-pixel strips: each samples
// 16 pixels (u + 8 .. +0x80) and lands 8 pixels (0x80) to the right
// @gow1 0014665c @gow2 00238d2c
void frame_half_copy(u32 src, u64 dst) {
    be<u32>* t = cursor();
    t[0] = 10u;             // NLOOP 10
    t[3] = 0u;
    t[2] = 0xeu;            // A+D
    t[1] = 0x10000000u;     // NREG 1
    auto* d = reinterpret_cast<be<u64>*>(t + 4);
    const u32 w = g_video.render_w;
    d[0] = zbuf_masked();
    d[1] = 0x4f;            // ZBUF_2
    d[2] = 0x30000;
    d[3] = 0x48;            // TEST_2
    d[4] = 0;
    d[5] = 0x19;            // XYOFFSET_2
    d[6] = ((u64(w) - 1) << 16 & 0xffffffff0000ull) | (u64(u32(u32(g_video.render_h) << 1)) - 1) << 48;
    d[7] = 0x41;            // SCISSOR_2
    d[8] = 0x3f80000080808080ull;
    d[9] = 1;               // RGBAQ
    d[10] = 0x8000000000ull;
    d[11] = 0x3b;           // TEXA
    d[12] = 0;
    d[13] = 0x3f;           // TEXFLUSH
    d[14] = 0;
    d[15] = 0x15;           // TEX1_2
    d[16] = u64(u32(src << 5)) | u64(u32(g_video.render_w) >> 6) << 14 | 0xea8200000ull;
    d[17] = 7;              // TEX0_2
    d[18] = dst | u64(u32(g_video.render_w) >> 6) << 16 | 0x3fff02000000ull;
    d[19] = 0x4d;           // FRAME_2
    set_cursor(t + 0x2c);

    const u32 h = g_video.render_h;
    const s32 w16 = s32(u32(g_video.render_w) << 4);
    const s32 n = (w16 + 0xff) / 256;
    gif_tag(u32(n) | 0x8000u, 0x418b4000u, kUvXyzUvXyz);   // sprite: TME FST CTXT 2
    if (n <= 0) return;
    const u32 v1 = (h << 5) - 1;
    const u32 y1 = (h << 5) - 9;
    u32 u = 8;
    s32 xe = 0x80;
    for (s32 i = 0; i < n; ++i) {
        const s32 next = xe + 0x100;
        put4(u, 8u, 0u, 0u);                     // UV
        put4(u + 0x78, 0u, 0u, 0u);              // XYZ2
        u += 0x100;
        put4(u32(xe + 8), v1, 0u, 0u);           // UV
        put4(u32(xe + 0x80), y1, 0u, 0u);        // XYZ2
        xe = w16 <= next ? w16 : next;
    }
}

}  // namespace gowc::game
