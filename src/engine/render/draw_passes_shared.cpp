// SuperMedo God of War Collection PC - the draw system's pass-list helpers, texture layers' GS registers, VU uploads
// and a model record's animated UVs: the code GOW1 and GOW2 share (split from src/gow1/render/draw_passes_b.cpp).
#include "engine/render/draw_passes_shared.h"

#include <climits>
#include <cmath>

#include "gowc/game.h"
#include "gow1/core/trig.h"
#include "gow1/engine/material_pages.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"

extern "C" {
extern gowc::be<gowc::u32> g_006a2498;        // the VU double-buffer upload's start (0x1010 once written)
extern gowc::be<gowc::u64> g_006a24e0[5];     // the GS registers a texture layer uses when its mode changed (0)
extern gowc::be<gowc::u32> g_006d0a24;        // which of the two copies this frame writes (c13_frame.cpp)
extern gowc::be<gowc::u32> g_006a249c, g_006a24a0;   // the two pass lists (draw_system.cpp)
}

namespace gowc::engine {
// @gow1 0019fac8 @gow2 002973e8  (empty: called for definitions flagged 0x80 with their shader's +0x38; moved here
// from c13_frame.cpp)
void part_shader_hook(u32) {}
}  // namespace gowc::engine

namespace gowc::render {

namespace {
u32 word(u32 addr, u32 off) { return *ptr<be<u32>>(addr + off); }
// writes `v` at the cursor and moves it on
void put(u32 v) {
    *g_0069e1d0.get() = v;
    g_0069e1d0 = g_0069e1d0.get() + 1;
}
// the material pages' band words (0x6a2004 = g_material_pages.bands)
u32 pages_band_word(u32 i) { return u32(engine::g_material_pages.bands[i / 8].w[i % 8]); }
}  // namespace

// ==== the VU buffer uploads

// A DMA REF of [from, to) (whole qwords); `from` is remembered as the upload's start.
// @gow1 0019ada8 @gow2 00291870
void vu_upload_ref(u32 from, u32 to) {
    g_006a2498 = from;
    vif::align16();
    be<u32>* p = g_0069e1d0.get();
    p[1] = from;
    p[0] = ((to - from + 0xf) >> 4) | 0x30000000u;
    g_0069e1d0 = p + 2;
}

// The same, carrying VIF BASE `base` and OFFSET `offset`.
// @gow1 0019ae0c @gow2 002918d4
void vu_upload_ref_base(u32 from, u32 to, u32 base, u32 offset) {
    g_006a2498 = from;
    vif::align16();
    be<u32>* p = g_0069e1d0.get();
    g_0069e1d0 = p + 2;
    p[1] = from;
    p[0] = ((to - from + 0xf) >> 4) | 0x30000000u;
    put(base | 0x03000000u);
    put(offset | 0x02000000u);
}

// ==== the pass-list draws (no callers in the PS3 build)

// the 0x30-byte object made with the draw system (g_006a24c0): its two methods around a pass-list draw
// @gow1 001d843c @gow2 002d1310
void pass_obj_begin(void*) {}
// @gow1 001d8440 @gow2 002d1314
void pass_obj_end(void*, s32) {}

// The shader hooks of every part linked in both halves of group 1, runs [first + 2, end) of row `kind`
// of 0x6a2004 (the group argument only picks the tables).
// @gow1 001a12d8 @gow2 002be838
void pass_list_hook_parts(PassListView* p, u32 group, u32 kind) {
    const s32 first = s32(u32(pages_band_word(kind * 8)));
    const s32 end = s32(u32(pages_band_word(kind * 8 + 7)));
    const s32 from = first + 2;
    if (from == end) return;
    for (u32 half = 0; half < 2; ++half) {
        if (from >= end) continue;
        be<u32>* words = ptr<be<u32>>(u32(p->tables[group][half].words));
        for (s32 i = from; i < end; ++i) {
            const u32 node = words[i];
            if (!node) continue;
            if (const u32 shader = word(word(node, 0xc), GOWC_PICK(0x38, 0x44))) engine::part_shader_hook(shader);   // GOW2 0x2be838
        }
    }
}

// 1 when chain `slot` of group's half-0 table is empty.
// @gow1 001a13ec @gow2 002be94c
u32 pass_list_chain_empty(PassListView* p, u32 group, u32 slot) {
    const s32 v = s32(u32(ptr<be<u32>>(u32(p->tables[group][0].words))[slot]));
    const u32 mag = u32(v < 0 ? -v : v);   // srawi / xor / subf: |v|
    return (mag - 1) >> 31;
}

// The run [from, to) of group `group`'s kind `kind` for pass `pass` (0: by kind; 1: the first runs;
// else the later ones); the kinds after 1 also set *kind to 1.
// @gow1 001a142c @gow2 002be98c
void pass_run(void* /*draw system*/, u32 group, s32* kind, s32 pass, s32* from, s32* to) {
    auto r = [group](u32 i) { return s32(u32(pages_band_word(group * 8 + i - 1))); };   // r(1) .. r(8) = 0x6a2004 .. 0x6a2020
    if (pass == 0) {
        switch (*kind) {
        case 0:
            *from = r(1) + 2;
            *to = r(8);
            return;
        case 1:
            *from = r(1) + 2;
            *to = r(5);
            return;
        case 2:
            *from = r(5);
            *to = r(6);
            *kind = 1;
            return;
        case 3:
            *from = r(6);
            *to = r(7);
            *kind = 1;
            return;
        case 4:
            *from = r(7);
            *to = r(8);
            *kind = 1;
            return;
        default:
            return;
        }
    }
    if (pass == 1) {
        *from = r(1) + 2;
        *to = r(3);
        return;
    }
    *from = r(3);
    *to = *kind == 0 ? r(8) : r(5);
}

// ==== texture layers

namespace {
// the texture's VRAM block, -1 when it has no slot of its own
s32 vram_block(const GsTexture* t) {
    const u8* slot = t->vram.get();
    if (slot && *reinterpret_cast<const be<u32>*>(slot + 4) == addr_of(t))
        return s16(u16(*reinterpret_cast<const be<u16>*>(slot)));
    return -1;
}
}  // namespace

// @gow1 0019fac0 @gow1 0019fac4 @gow1 0019fad0 @gow1 0019fad4 @gow1 0019fe10 @gow2 002973e0 @gow2 002973e4 @gow2 002973ec @gow2 002973f0 @gow2 002973f4 @gow2 002973f8  empty slots (no references)
void draw_empty_slot() {}

// The layer's GS registers for mode `mode` into regs + 0xa0: TEX0 (+0xa0: the texture, the CLUT, TCC, and
// TFX DECAL when mode has bit 4 without bit 2), CLAMP-like wrap bits (+0xb0), TEX1 (+0xc0: magnification
// from mode bit 16, the mip count and filters, K) and MIPTBP1 / MIPTBP2 (+0xd0 / +0xe0) of the mip chain.
// @gow1 0019fad8 @gow2 00297904
void tex_layer_gs(TexLayer* l, MaterialLayer* /*unused*/, u64 mode, u8* regs) {
    auto* out = reinterpret_cast<be<u64>*>(regs + 0xa0);
    u64 clut = 0, clut_fmt = 0;
    if (GsTexture* c = l->clut.get()) {
        clut = u64(s64(vram_block(c))) << 37;   // (-1 sets every bit from 37 up, as on the PS3)
        clut_fmt = u64(u16(c->psm)) << 51 | 0x2000000000000000ull;
    }
    const u64 tfx = ((mode & 4) != 0 && (mode & 2) == 0) ? 0x1800000000ull : 0;
    const u64 mag = (mode >> 16) & 1;
    const GsTexture* t = l->texture.get();
    out[0] = u64(t->log2_w) << 26 | u64(u32(vram_block(t))) | 0x400000000ull | u64(t->tbw) << 14 |
             u64(u16(t->psm)) << 20 | u64(t->log2_h) << 30 | tfx | clut | clut_fmt;
    const u64 wrap = ((mode >> 20) & 3) | ((u32(mode) >> 20) & 0xc);
    TexLayer* m = l->next.get();
    if (!m) {
        out[4] = mag << 5 | 0x40;
        out[2] = wrap;
        return;
    }
    // {block, width / 64} per mip level; the PS3 keeps six on its stack and reads the words past the
    // chain's end as they stand (zero here)
    u32 mip[8][2] = {};
    s32 n = 0;
    do {
        const GsTexture* mt = m->texture.get();
        const u32 w = u32(u16(mt->w)) >> 6;
        mip[n][1] = w != 0 ? w : 1;
        mip[n][0] = u32(vram_block(mt));
        ++n;
        m = m->next.get();
    } while (m);
    auto miptbp = [&](int i) {
        return u64(mip[i][0]) | u64(mip[i][1]) << 14 | u64(mip[i + 1][0]) << 20 | u64(mip[i + 1][1]) << 34 |
               u64(mip[i + 2][0]) << 40 | u64(mip[i + 2][1]) << 54;
    };
    out[6] = miptbp(0);
    if (n > 3) out[8] = miptbp(3);
    out[4] = mag << 5 | ((mode & 0x8000) != 0 ? 0x140 : 0x100) | (u64(s64(n)) << 2 & 0x3fffffffcull) |
             u64(u32(l->lod_k)) << 32;
    out[2] = wrap;
}

// The layer's mode (its kept bits under `mask`, then `bits`) and the registers to use: its own when the
// mode's bits 0x18004 are its default's (the layer marked used), else the zero block.
// @gow1 0019fe14 @gow2 002973fc
u64 tex_layer_state(TexLayer* l, u32* regs, u64 bits, u64 mask) {
    const u64 m = (u64(l->mode) & mask) | bits;
    if ((m & 0x18004) != (u64(l->mode_default) & 0x18004)) {
        *regs = addr_of(&g_006a24e0[0]);
        return m;
    }
    const s32 used = l->used_stamp;
    if (s32(l->stamp) != used) l->used_stamp = used + 1;
    *regs = addr_of(&l->regs[0]);
    return m;
}

// @gow1 0019fe7c @gow2 00297464  the layer marked used this frame
void tex_layer_touch(TexLayer* l) {
    const s32 used = l->used_stamp;
    if (s32(l->stamp) == used) return;
    l->used_stamp = used + 1;
}

// ==== a model record's animated UVs

namespace {
// fctiwz: truncation toward 0, saturating (NaN gives the minimum)
s32 trunc_s32(f32 v) {
    if (std::isnan(v)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return s32(v);
}
}  // namespace

// Part `index`'s UV runs of a model draw record redone for this frame (the record stamped with the frame
// number): for the runs [rec +0x18 + 8i, rec +0x1c + 8i), every UV pair after the first of each run's
// source (+0x10 table, counts +0x14) is written into this frame's copy (+8 / +0xc table): rotated by the
// part's angle (+0x28) about (2048, 2048) and scaled by +0x2c / +0x30 when the part is flagged 2, else
// only scaled (in 4096ths) when it is flagged 4 or 8.
// @gow1 0018e1a4 @gow2 002837a4
void part_uv_animate(u32 rec, u32 index, u32 part) {
    auto* r = ptr<be<u32>>(rec);
    r[0] = u32(g_video.frame);
    const u32 flags = word(part, GOWC_PICK(0x54, 0x3c));   // GOW2 0x2837a4
    const u32 first = r[6 + index * 2];
    const u32 end = r[7 + index * 2];
    auto run = [&](u32 i, auto&& pair) {
        const u32 at = (first + i) * 4;
        const u32 n = word(u32(r[5]), at);
        be<s32>* src = ptr<be<s32>>(word(u32(r[4]), at));
        be<s32>* dst = ptr<be<s32>>(word(u32(r[2 + u32(g_006d0a24)]), at));
        if (n <= 1) return;
        for (u32 e = 1; e < n; ++e) pair(src + e * 2, dst + e * 2);
    };
    if (flags & 2) {
        const f32 angle = *ptr<be<f32>>(part + 0x28);
        const f32 c = math::sin_cos(angle, 1);
        const f32 s = math::sin_cos(angle, 0);
        if (end <= first) return;
        const f32 su = *ptr<be<f32>>(part + 0x2c), sv = *ptr<be<f32>>(part + 0x30);
        for (u32 i = 0; i < end - first; ++i)
            run(i, [&](be<s32>* sp, be<s32>* dp) {
                const f32 dv = f32(s32(sp[1])) - 2048.0f;
                const f32 du = f32(s32(sp[0])) - 2048.0f;
                const f32 u = su * std::fmaf(c, du, -(s * dv));
                const f32 v = sv * std::fmaf(s, du, c * dv);
                dp[0] = trunc_s32(u) + 0x800;
                dp[1] = trunc_s32(v) + 0x800;
            });
        return;
    }
    if ((flags & 0xc) == 0) return;
    const s32 su = trunc_s32(f32(*ptr<be<f32>>(part + 0x2c)) * 4096.0f);
    const s32 sv = trunc_s32(f32(*ptr<be<f32>>(part + 0x30)) * 4096.0f);
    if (end <= first) return;
    for (u32 i = 0; i < end - first; ++i)
        run(i, [&](be<s32>* sp, be<s32>* dp) {
            dp[1] = (s32(u32(sv) * u32(s32(sp[1]) - 0x800)) >> 12) + 0x800;   // (mullw: 32-bit wrap)
            dp[0] = (s32(u32(su) * u32(s32(sp[0]) - 0x800)) >> 12) + 0x800;
        });
}

// ---- moved from src/gow1/render/draw_passes_b.cpp

PassListView* list_a() { return ptr<PassListView>(u32(g_006a249c)); }
PassListView* list_b() { return ptr<PassListView>(u32(g_006a24a0)); }

// the GS FRAME register of the frame buffer: its base, width / 64 and format (the mask in the top word)
u64 gs_frame(u64 mask) {
    return u64(u32(g_video.offsets[0])) | u64((u32(g_video.render_w) >> 6) & 0x3ffffff) << 16 |
           u64(u32(g_video.fmt_18)) << 24 | mask << 32;
}

// a DMA CNT packet holding a VIF FLUSHE and a DIRECT GIF packet of `n` A+D register writes
void gs_regs(u32 n, const u64* pairs) {
    vif::begin_dma(0x10000000);
    put(0x10000000);   // FLUSHE
    vif::begin_direct();
    be<u32>* p = g_0069e1d0.get();
    p[0] = 0x8000 | n;   // GIF tag: n loops, EOP, A+D
    p[1] = 0x10000000;
    p[2] = 0xe;
    p[3] = 0;
    auto* q = reinterpret_cast<be<u64>*>(p + 4);
    for (u32 i = 0; i < n * 2; ++i) q[i] = pairs[i];
    g_0069e1d0 = p + 4 + n * 4;
    vif::end_direct();
    vif::end_dma();
}

// Group 1's pass: the parts' shader hooks first when `hooks`; the frame's colour writes masked off
// around it when `masked`; slot 0x04 of each list for each of its five used rows.
// @gow1 0019bcdc @gow2 002921c4
void pass_lists_group1(void* /*draw system*/, u32, u32 masked, u32 hooks) {
    if (hooks) {
        pass_list_hook_parts(list_b(), 1, 0);
        pass_list_hook_parts(list_a(), 1, 0);
    }
    if (masked) {
        const u64 regs[4] = {gs_frame(0xffffffffull), 0x4c, gs_frame(0xffffffffull), 0x4d};   // FRAME_1, FRAME_2
        gs_regs(2, regs);
    }
    for (u32 row = 0; row < 5; ++row) {
        if (u32(list_b()->used[1][row]) != 0) list_b()->vt->note(list_b(), 1, 0, row, 0);
        if (u32(list_a()->used[1][row]) != 0) list_a()->vt->note(list_a(), 1, 0, row, 0);
    }
    if (masked) {
        const u64 regs[4] = {gs_frame(0), 0x4c, gs_frame(0), 0x4d};
        gs_regs(2, regs);
    }
}

}  // namespace gowc::render
