// SuperMedo God of War Collection PC - decompiled GOW1: the GS register cache's flush.
// The cache on top of the stack 0x69e1b4 (count at +0x10) keeps, for GS registers 0..0x62, the value last
// sent (+r*8) and the value wanted (+0x318 + r*8), with a 128-bit dirty mask at +0x630 / +0x638
// (draw_passes_b.cpp's tex_layer_regs_set fills it). The flush sends, in one A+D GIF packet, RGBAQ always
// and each dirty register of a fixed set whose wanted value differs from the sent one. No caller left in GOW1.
#include "gow1/render/vif_packet.h"

namespace gowc::render {

namespace {

be<u64>& sent(u8* cache, u32 r) { return *reinterpret_cast<be<u64>*>(cache + r * 8); }
be<u64>& wanted(u8* cache, u32 r) { return *reinterpret_cast<be<u64>*>(cache + 0x318 + r * 8); }

// the register's A+D pair (data, address) at q when it is dirty and its wanted value is new
be<u64>* put_if_changed(u8* cache, be<u64>* q, u64 dirty, u32 bit, u32 r) {
    if (!(dirty & 1ull << bit)) return q;
    const u64 v = wanted(cache, r);
    if (u64(sent(cache, r)) == v) return q;
    sent(cache, r) = v;
    q[1] = u64(r);
    q[0] = v;
    return q + 2;
}

}  // namespace

// The cache's changed registers sent: a DMA CNT packet with a VIF NOP and a DIRECT holding one A+D GIF tag
// (EOP from `eop`, its loop count filled when it closes); RGBAQ (1) first, then each dirty one of TEX0 and
// CLAMP (6..9), TEX1 (0x14, 0x15), XYOFFSET (0x18, 0x19), PRMODECONT (0x1a), TEXA (0x3b), SCISSOR, ALPHA,
// DIMX, DTHE, COLCLAMP, TEST (0x40..0x48), FRAME and ZBUF (0x4c..0x4f); the dirty mask cleared after.
// @gow1 00170008
void gs_reg_cache_flush(u8* cache, u32 eop) {
    vif::begin_dma(0x10000000);
    be<u32>* w = g_0069e1d0.get();
    *w = 0u;
    g_0069e1d0 = w + 1;
    vif::begin_direct();
    be<u32>* tag = g_0069e1d0.get();
    g_0069e1e4 = 0x10;
    g_0069e1e0 = tag;
    tag[1] = 0x10000000u;
    tag[3] = 0u;
    tag[0] = eop << 15;
    tag[2] = 0xeu;
    g_0069e1d0 = tag + 4;
    const u64 d0 = *reinterpret_cast<be<u64>*>(cache + 0x630);
    const u64 d1 = *reinterpret_cast<be<u64>*>(cache + 0x638);
    auto* q = reinterpret_cast<be<u64>*>(tag + 4);
    const u64 rgbaq = wanted(cache, 1);
    sent(cache, 1) = rgbaq;
    q[0] = rgbaq;
    q[1] = 1ull;
    q += 2;
    q = put_if_changed(cache, q, d0, 6, 6);
    q = put_if_changed(cache, q, d0, 7, 7);
    q = put_if_changed(cache, q, d0, 8, 8);
    q = put_if_changed(cache, q, d0, 9, 9);
    q = put_if_changed(cache, q, d0, 0x14, 0x14);
    q = put_if_changed(cache, q, d0, 0x15, 0x15);
    q = put_if_changed(cache, q, d0, 0x18, 0x18);
    q = put_if_changed(cache, q, d0, 0x19, 0x19);
    q = put_if_changed(cache, q, d0, 0x1a, 0x1a);
    q = put_if_changed(cache, q, d0, 0x3b, 0x3b);
    for (u32 r = 0x40; r <= 0x48; ++r) q = put_if_changed(cache, q, d1, r - 0x40, r);
    for (u32 r = 0x4c; r <= 0x4f; ++r) q = put_if_changed(cache, q, d1, r - 0x40, r);
    g_0069e1d0 = reinterpret_cast<be<u32>*>(q);
    vif::end_gif();
    vif::end_direct();
    vif::end_dma();
    *reinterpret_cast<be<u64>*>(cache + 0x630) = 0ull;
    *reinterpret_cast<be<u64>*>(cache + 0x638) = 0ull;
}

// The flush of the cache on top of the stack, when anything is dirty (the two mask words' sum non-zero)
// @gow1 001705b8
void gs_reg_cache_flush_top(u32 eop) {
    const s32 top = s32(*reinterpret_cast<be<s32>*>(g_0069e1b4 + 0x10));
    u8* cache = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(g_0069e1b4 + top * 4)));
    if (u64(*reinterpret_cast<be<u64>*>(cache + 0x630)) + u64(*reinterpret_cast<be<u64>*>(cache + 0x638)) == 0)
        return;
    gs_reg_cache_flush(cache, eop);
}

}  // namespace gowc::render
