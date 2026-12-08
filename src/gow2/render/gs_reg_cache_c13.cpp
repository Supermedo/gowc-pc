// SuperMedo God of War Collection PC - decompiled GOW2: the GS register cache's flush (GOW1
// src/gow1/render/gs_reg_cache_b.cpp gs_reg_cache_flush 0x170008; material.cpp's GsShadow2 is the cache). The
// same code as GOW1's but with the GIF tag's close (end_gif) inlined; the register set is GOW1's. The caller is
// small_engine_c6.cpp's context_run_c6 0x26630c (GOW1 gs_reg_cache_flush_top). Checked against the asm.
#include "gowc/types.h"
#include "gow1/render/vif_packet.h"

namespace gowc::render {

namespace {

be<u64>& sent(u8* cache, u32 r) { return *reinterpret_cast<be<u64>*>(cache + r * 8); }
be<u64>& wanted(u8* cache, u32 r) { return *reinterpret_cast<be<u64>*>(cache + 0x318 + r * 8); }

// a 64-bit value at the cursor as the PS3's std writes it (high word first)
void put64(u64 v) {
    vif::put_word(u32(v >> 32));
    vif::put_word(u32(v));
}

// the register's A+D pair (data, address) when it is dirty and its wanted value is new
void put_if_changed(u8* cache, u64 dirty, u32 bit, u32 r) {
    if (!(dirty & 1ull << bit)) return;
    const u64 v = wanted(cache, r);
    if (u64(sent(cache, r)) == v) return;
    sent(cache, r) = v;
    put64(v);
    put64(r);
}

}  // namespace

// The cache's changed registers sent: a DMA CNT packet with a VIF NOP and a DIRECT holding one A+D GIF tag (EOP
// from `eop`); RGBAQ (1) always, then each dirty one of TEX0 / CLAMP (6..9), TEX1 (0x14, 0x15), XYOFFSET (0x18,
// 0x19), PRMODECONT (0x1a), TEXA (0x3b), 0x40..0x48 and FRAME / ZBUF (0x4c..0x4f); the dirty mask cleared after.
// @gow2 00265d3c
void gs_reg_cache_flush_c13(u32 cache_addr, u32 eop) {
    u8* cache = ptr<u8>(cache_addr);
    vif::begin_dma(0x10000000);
    vif::put_word(0);
    vif::begin_direct();
    vif::open_gif(eop << 15, 0x10000000u, 0xeu, 0u, 0x10);
    const u64 d0 = *reinterpret_cast<be<u64>*>(cache + 0x630);
    const u64 d1 = *reinterpret_cast<be<u64>*>(cache + 0x638);
    const u64 rgbaq = wanted(cache, 1);
    sent(cache, 1) = rgbaq;
    put64(rgbaq);
    put64(1);
    put_if_changed(cache, d0, 6, 6);
    put_if_changed(cache, d0, 7, 7);
    put_if_changed(cache, d0, 8, 8);
    put_if_changed(cache, d0, 9, 9);
    put_if_changed(cache, d0, 0x14, 0x14);
    put_if_changed(cache, d0, 0x15, 0x15);
    put_if_changed(cache, d0, 0x18, 0x18);
    put_if_changed(cache, d0, 0x19, 0x19);
    put_if_changed(cache, d0, 0x1a, 0x1a);
    put_if_changed(cache, d0, 0x3b, 0x3b);
    for (u32 r = 0x40; r <= 0x48; ++r) put_if_changed(cache, d1, r - 0x40, r);
    for (u32 r = 0x4c; r <= 0x4f; ++r) put_if_changed(cache, d1, r - 0x40, r);
    vif::end_gif();   // inlined in GOW2: the tag's loop count, (cursor - tag - 0x10) / 0x10
    vif::end_direct();
    vif::end_dma();
    *reinterpret_cast<be<u64>*>(cache + 0x630) = 0ull;
    *reinterpret_cast<be<u64>*>(cache + 0x638) = 0ull;
}

}  // namespace gowc::render
