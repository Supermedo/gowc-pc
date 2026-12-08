// SuperMedo God of War Collection PC - decompiled GOW2: the fade's zoomed frame copy (GOW1
// src/gow1/render/vif_packet.cpp gs_frame_zoom_copy 0x172b58 with plain != 0, the only case GOW2 keeps) and the copy
// of the frame back onto the other buffer that it ends with. GOW2 writes the context-2 state through
// gs_context2_state2 (0x239ac4) and the strips through strips_grow; its fade output has no state word (0x56b8fc
// clock, then red, green, blue, alpha, value). Checked against the asm.
#include "gow1/render/vif_packet.h"
#include "gow1/render/video.h"
#include "engine/game/view_packets.h"

extern "C" {
extern gowc::be<gowc::s32> g_0056b900, g_0056b904, g_0056b908;   // the fade's red, green, blue 0..255 (screen_fade2.cpp)
extern gowc::be<gowc::s32> g_0056b90c;                           // its alpha 0..128
extern gowc::be<gowc::s32> g_0056b910;                           // its value (the zoom, 1/16 pixels)
}

namespace gowc::game {
void gs_context2_state_ext(u64 alpha, u64 test, u64 frame, u64 scissor, u64 zbuf, u64 tex0, u64 rgba);   // 0x239ac4 (game_view2.cpp)
}

namespace gowc::render {

namespace {
u64 frame2(u32 fbp, u32 psm, u32 width) {   // FRAME_2, FBMSK 0xff000000
    return u64(fbp) | u64(width >> 6) << 16 | u64(psm) << 24 | 0xff00000000000000ull;
}
u64 tex0_2(u32 fbp, u32 psm, u32 width) {   // a frame buffer as a 1024 x 1024 texture, TCC
    return u64(u32(fbp << 5)) | u64(width >> 6) << 14 | 0x6a8000000ull | u64(psm) << 20;
}
u64 scissor2(u32 w, u32 h) { return (u64(w - 1) << 16 & 0xffffffff0000ull) | u64(h - 1) << 48; }
u64 zbuf2() { return u64(u32(g_video.offsets[1])) | 1ull << 32 | u64(u32(g_video.color_fmt)) << 24; }
void qword(u32 a, u32 b) {
    vif::put_word(a);
    vif::put_word(b);
    vif::put_word(0u);
    vif::put_word(0u);
}
}  // namespace

// @gow2 00267c74  the frame drawn onto the other buffer at the fixed alpha `fix` ((Cs - Cd) * FIX + Cd), grey,
// stretched from the render size to the display size
void gs_frame_copy_blend2(u32 fix) {
    vif::begin_dma(0x10000000u);
    vif::put_word(0u);   // VIF NOP
    vif::begin_direct();
    const u32 dw = g_video.display_w, dh = g_video.display_h;
    game::gs_context2_state_ext(u64(fix) << 32 | 0x64, 0x31001,
                                frame2(g_video.offsets[2], g_video.fmt_14, dw), scissor2(dw, dh), zbuf2(),
                                tex0_2(g_video.offsets[0], g_video.fmt_18, g_video.render_w), 0x80808080u);
    game::strips_grow(s32(u32(g_video.render_w) << 4), s32(u32(g_video.render_h) << 4), s32(dw << 4),
                      s32(u32(g_video.display_h) << 4), 8, 8);
    vif::end_direct();
    vif::end_dma();
}

// @gow2 00268924  the other buffer copied onto the frame, zoomed in by the fade value (the source rectangle cut by
// `value` 1/16 pixels on every side, texel centres +0.5) and blended with the fade colour at the fade alpha
// ((Cd - Cs) * FIX + Cs); then the frame back onto the other buffer at 0x80
void gs_frame_zoom_copy2() {
    vif::begin_dma(0x10000000u);
    vif::put_word(0u);   // VIF NOP
    vif::begin_direct();
    const u32 rw = g_video.render_w, rh = g_video.render_h;
    const u32 rgba = u32(s32(g_0056b908)) << 16 | u32(s32(g_0056b904)) << 8 | u32(s32(g_0056b900)) | 0x80000000u;
    game::gs_context2_state_ext(u64(u32(s32(g_0056b90c))) << 32 | 0x21, 0x30000,
                                frame2(g_video.offsets[0], g_video.fmt_18, rw), scissor2(rw, rh), zbuf2(),
                                tex0_2(g_video.offsets[2], g_video.fmt_14, g_video.display_w), rgba);
    const s32 w16 = s32(rw << 4);
    const s32 n = (w16 + 0x1ff) / 512;
    vif::put_word(u32(n) | 0x8000u);   // NLOOP n, EOP
    vif::put_word(0x41ab4000u);        // NREG 4, PRE, PRIM sprite: TME ABE FST CTXT 2
    vif::put_word(0x5353u);            // UV, XYZ2, UV, XYZ2
    vif::put_word(0u);
    if (n > 0) {
        const s32 step = w16 / n;
        const s32 v = g_0056b910;
        const s32 ustep = (s32(u32(g_video.display_w) << 4) - v - v) / n;
        const u32 v0 = u32(v + 8);
        const u32 v1 = u32(s32(u32(g_video.display_h) << 4) - v + 8);
        const u32 y1 = rh << 4;
        u32 ua = u32(v + 8), ub = u32(v + ustep + 8), x = 0;
        for (s32 i = 0; i < n; ++i) {
            qword(ua, v0);   // UV
            ua += u32(ustep);
            qword(x, 0);     // XYZ2
            x += u32(step);
            qword(ub, v1);   // UV
            ub += u32(ustep);
            qword(x, y1);    // XYZ2
        }
    }
    vif::end_direct();
    vif::end_dma();
    gs_frame_copy_blend2(0x80);
}

}  // namespace gowc::render
