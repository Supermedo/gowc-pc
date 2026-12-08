// SuperMedo God of War Collection PC - decompiled GOW1: the game view's blur command
// (game_view.cpp's ArenaCmdA, table 0x4d7178): a render command with a fade and a small double arena. When
// pending, the arena is flipped and rewritten with two passes of the PS2 frame feedback blur: the frame is
// copied in 32-pixel strips into a 64-pixel-wide page (g_006a0f9c) and drawn back over itself squeezed by the
// fade, so the last frames stay visible as a soft trail. Every frame the view's DMA chain calls the arena.
#include <cmath>

#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gs_layout.h"
#include "gow1/render/render_cmd.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"
#include "gow1/render/view.h"

extern "C" {
}

namespace gowc::game {

// read only here: the strips' corner offsets (never written, all 0) and the copy-back's texel inset
be<s32> g_blur_offsets[3];        // @gow1 006d15a8
be<s32> g_blur_inset = 15;        // @gow1 0052b884

namespace {

using render::RenderCmd;
using render::RenderCmdVt;

struct FrameBlurCmd : RenderCmd {
    be<f32> fade;                  // 0x18 0: off (0.5 once it has run)
    bep<mem::DoubleArena> arena;   // 0x1c
};
GOWC_SIZE(FrameBlurCmd, 0x20);

bep<mem::Arena>* arenas() { return reinterpret_cast<bep<mem::Arena>*>(g_0069e1f4); }

// a GIF tag (the 4th word 0)
void gif_tag(u32 w0, u32 w1, u32 w2) {
    be<u32>* t = g_0069e1d0.get();
    t[0] = w0;
    t[1] = w1;
    t[2] = w2;
    t[3] = 0u;
    g_0069e1d0 = t + 4;
}

// one A+D register write
void ad(be<u64>*& q, u64 data, u64 reg) {
    q[0] = data;
    q[1] = reg;
    q += 2;
}

// one PACKED UV / XYZ2 qword: x, y and two zero words
void packed_xy(s32 x, s32 y) {
    be<u32>* p = g_0069e1d0.get();
    p[0] = u32(x);
    p[1] = u32(y);
    p[2] = 0u;
    p[3] = 0u;
    g_0069e1d0 = p + 4;
}

}  // namespace

// @gow1 001d53bc  one blur pass for the view's viewport (12.4 fixed point): GS context 2 set to draw with
// no depth write, then strip by strip (512 = 32 pixels): the frame's strip copied into the page (sprites of
// UV/XYZ2 pairs, the destination squeezed by the fade, at most 4 a round) and the page drawn back onto the
// frame `tex` (at most 3 a round); the rounds advance by 3 strips.
void frame_blur_pass(f32 fade, render::View* v, u32 tex) {
    auto& video = render::g_video;
    render::vif::begin_dma(0x10000000u);
    *g_0069e1d0.get() = 0u;   // VIF NOP
    g_0069e1d0 = g_0069e1d0.get() + 1;
    render::vif::begin_direct();
    gif_tag(8, 0x10000000u, 0xeu);   // NLOOP 8, A+D
    auto* q = reinterpret_cast<be<u64>*>(g_0069e1d0.get());
    ad(q, u64(u32(video.color_fmt)) << 24 | u64(u32(video.offsets[1])) | 0x100000000ull, 0x4f);   // ZBUF_2, ZMSK
    ad(q, 0x30000, 0x48);   // TEST_2
    ad(q, 0, 0x19);         // XYOFFSET_2
    ad(q, (((u64(u32(video.render_w)) - 1) << 16) & 0x0000ffffffff0000ull) | (u64(u32(video.render_h)) - 1) << 48,
       0x41);               // SCISSOR_2
    ad(q, 0, 0x43);         // ALPHA_2
    ad(q, 0, 0x3f);         // TEXFLUSH
    ad(q, 0x3f80000080808080ull, 1);   // RGBAQ (Q 1.0)
    ad(q, 0x60, 0x15);      // TEX1_2 bilinear
    g_0069e1d0 = reinterpret_cast<be<u32>*>(q);

    const u32 rw = video.render_w, rh = video.render_h;
    const f32 w16 = f32(s32(rw << 4)), h16 = f32(s32(rh << 4));
    const s32 x0 = s32(w16 * f32(v->vp_x0));
    const s32 y0 = s32(h16 * f32(v->vp_y0));
    const s32 y1 = s32(std::fmaf(h16, f32(v->vp_y1), -8.0f));   // fmsubs: one rounding
    const s32 x1 = s32(w16 * f32(v->vp_x1));
    const u32 page = u32(render::g_gs_vram.page_40);
    const s32 dx = x1 - x0;
    const s32 strips = (dx + 0x1ff) / 512;
    const s32 ymid = y0 + s32(fade * f32(y1 - y0));
    if (strips > 0) {
        // (the PS3 divides before the test; a zero count only skips the loop)
        const s32 step = s32(f32(dx) * fade) / strips;
        const u64 fmt = u64(u32(video.fmt_18)) << 24;
        const u64 page_frame = fmt | u64(page >> 5) | 0x10000;                       // FRAME_2: the page, FBW 1
        const u64 frame_tex = u64(rw >> 6) << 14 | 0x6a8000000ull | u64(u32(tex << 5));   // TEX0_2: the frame
        const u64 frame_frame = u64(tex) | u64(rw >> 6) << 16 | fmt;                 // FRAME_2: the frame
        const u64 page_tex = u64(page) | 0x6a8004000ull;                             // TEX0_2: the page, TBW 1
        s32 left = strips;
        s32 x = x0;
        for (;;) {
            gif_tag(2, 0x10000000u, 0xeu);
            q = reinterpret_cast<be<u64>*>(g_0069e1d0.get());
            ad(q, page_frame, 0x4d);
            ad(q, frame_tex, 7);
            g_0069e1d0 = reinterpret_cast<be<u32>*>(q);
            const s32 n = left > 4 ? 4 : left;
            gif_tag(u32(n) | 0x8000u, 0x41ab4000u, 0x5353u);   // EOP, sprites: UV XYZ2 UV XYZ2
            s32 sx = x, u = 0;
            for (s32 i = 0; i < n; ++i) {
                const s32 t0 = g_blur_offsets[0], t1 = g_blur_offsets[1];
                packed_xy(sx + t0, y0 + t0);
                packed_xy(u + t1, y0 + t1);
                sx += 0x200;
                u += step;
                packed_xy(sx + s32(g_blur_offsets[0]), y1 + s32(g_blur_offsets[0]));
                packed_xy(u + s32(g_blur_offsets[1]), ymid + s32(g_blur_offsets[1]));
            }

            gif_tag(2, 0x10000000u, 0xeu);
            q = reinterpret_cast<be<u64>*>(g_0069e1d0.get());
            ad(q, frame_frame, 0x4d);
            ad(q, page_tex, 7);
            g_0069e1d0 = reinterpret_cast<be<u32>*>(q);
            const s32 n2 = n > 3 ? 3 : n;
            gif_tag(u32(n2) | 0x8000u, 0x418b4000u, 0x5353u);
            sx = x;
            u = 0;
            for (s32 i = 0; i < n2; ++i) {
                const s32 k = g_blur_inset;
                packed_xy(u + k, y0 + k);
                u += step;
                const s32 t2 = g_blur_offsets[2];
                packed_xy(sx + t2, y0 + t2);
                sx += 0x200;
                packed_xy(u + s32(g_blur_inset), ymid + s32(g_blur_inset) - 8);
                packed_xy(sx + s32(g_blur_offsets[2]), y1 + s32(g_blur_offsets[2]));
            }
            left -= 3;
            if (left <= 0) break;
            x += n2 << 9;
        }
    }
    render::vif::end_direct();
    render::vif::end_dma();
}

extern const RenderCmdVt k_frame_blur_cmd_vt;

// @gow1 00398058  its arena destroyed, then the base table
void frame_blur_cmd_dtor(RenderCmd* self) {
    auto* c = static_cast<FrameBlurCmd*>(self);
    mem::DoubleArena* a = c->arena.get();
    c->vt = &k_frame_blur_cmd_vt;
    if (a) a->vt->destroy(a);
    c->vt = &render::g_render_cmd_vt;
}

// @gow1 00397fd4
void frame_blur_cmd_destroy(RenderCmd* self) {
    frame_blur_cmd_dtor(self);
    mem::free(self);
}

// @gow1 001d5ad0  nothing while the fade is 0; when pending the fade becomes 0.5 and the arena is flipped and
// rewritten (two blur passes onto the frame buffer, then a DMA RET); then (always) a DMA CALL of the arena
void frame_blur_cmd_apply(RenderCmd* self, render::View* view) {
    auto* c = static_cast<FrameBlurCmd*>(self);
    if (f32(c->fade) == 0.0f) return;
    if (c->vt->pending(c) != 0) {
        c->fade = 0.5f;
        render::vif::push_arena(c->arena.get());
        mem::Arena* top = arenas()[u32(g_0069e1dc)].get();
        top->vt->swap(top);
        render::vif::use_arena(arenas()[u32(g_0069e1dc)].get());
        frame_blur_pass(f32(c->fade), view, u32(render::g_video.offsets[0]));
        frame_blur_pass(f32(c->fade), view, u32(render::g_video.offsets[0]));
        render::vif::align16();
        be<u32>* p = g_0069e1d0.get();
        p[1] = 0u;
        p[0] = 0x60000000u;   // DMA RET
        g_0069e1d0 = p + 2;
        render::vif::align16();
        render::vif::pop_arena();
        c->flags = u32(c->flags) & ~2u;
    }
    const u32 lo = addr_of(c->arena->lo.get());
    render::vif::align16();
    be<u32>* p = g_0069e1d0.get();
    p[1] = lo;
    p[0] = 0x50000000u;   // DMA CALL
    g_0069e1d0 = p + 2;
}

const RenderCmdVt k_frame_blur_cmd_vt = {frame_blur_cmd_dtor, frame_blur_cmd_destroy, frame_blur_cmd_apply,
                                         render::render_cmd_pending};   // 0x4d7178 (tagged on game_view.cpp's
                                                                         // k_arena_cmd_a_vt until A uses this one)

}  // namespace gowc::game
