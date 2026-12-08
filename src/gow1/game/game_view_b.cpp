// SuperMedo God of War Collection PC - decompiled GOW1: the PS2 game's GS post-process
// packets around the game view. A set-up (0x148b84, no caller left) builds 17 small fixed packets into their
// own arenas (0x563a20): textured sprite copies in 32-pixel strips between the frame buffer and
// power-of-two buffers (the PS2 glow / blur chain: 0x400 -> 0x800 -> 0x1000 and back), flat sprites over
// the screen, and the frame-to-half copy. The frame-time packets then set the GS context-2 state and
// DMA-CALL one of those fixed packets. The gradient strips (0x1476d8 / 0x147bf0) cut the screen into the
// sky bands of render::sky_bands. None of this is reached any more in GOW1 (the remaster draws through
// render/), but it is decompiled faithfully.
#include <cmath>

#include "gowc/game.h"

#include "engine/game/view_packets.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"
#include "gow1/render/view.h"

extern "C" {
extern gowc::u8 g_00563a20[0x44];   // the 17 fixed packet arenas (0x563a58 = [14] is read by game_view.cpp)
}

namespace gowc::render {
s32 sky_bands(void* viewport, const be<f32>* color, be<f32>* band_color, const be<f32>* key, be<f32>* band_at);   // draw_system.cpp 0x146b58
#if GOWC_GAME == 2
// GOW2's own (src/gow2/render/bloom2.cpp 0x23922c): the view itself, the gfx aspect
s32 sky_bands2(View* view, const be<f32>* color, be<f32>* band_color, const be<f32>* key, be<f32>* band_at);
#endif
}
namespace gowc::render::vif {
void nested_begin(mem::Arena* a);   // vif_packet.cpp 0x146a7c
void nested_end();                  // vif_packet.cpp 0x1469c8
}

namespace gowc::game {

using render::g_video;
namespace vif = render::vif;

namespace {

bep<mem::Arena>* packet_arenas() { return reinterpret_cast<bep<mem::Arena>*>(g_00563a20); }

}  // namespace

using namespace gsp;   // the packet helpers (src/engine/game/view_packets.cpp)

// (moved to src/engine/game/view_packets.cpp: the packet helpers, gs_context2_state 0x145fb4,
// strips_shrink 0x146110, strips_grow 0x146200, strips_square 0x1462fc, strips_flat 0x1463f4, frame_flat 0x1464bc,
// strips_textured 0x1464e8, frame_textured 0x146630, frame_half_copy 0x14665c)

// the sky bands the gradients cut the view into: GOW1's sky_bands 0x146b58, GOW2's own 0x23922c
s32 bands_of(render::View* v, const be<f32>* color, be<f32>* band_color, const be<f32>* key, be<f32>* band_at) {
#if GOWC_GAME == 2
    return render::sky_bands2(v, color, band_color, key, band_at);
#else
    return render::sky_bands(v, color, band_color, key, band_at);
#endif
}

// ---- the view rectangle's strips

namespace {
struct ViewRect {
    s32 x0, y0, x1, y1;
};
// the view's viewport fractions over the frame (1/16 pixels), each truncated toward zero
ViewRect view_rect(const render::View* v) {
    const f32 w = f32(frame_w16());
    const f32 h = f32(frame_h16());
    return {s32(w * f32(v->vp_x0)), s32(h * f32(v->vp_y0)), s32(w * f32(v->vp_x1)), s32(h * f32(v->vp_y1))};
}
}  // namespace

// @gow1 001473e4 @gow2 00239d10  flat sprites over the view's viewport at depth z
void view_flat(const render::View* v, u32 z) {
    const ViewRect r = view_rect(v);
    strips_flat(r.x0, r.y0, r.x1, r.y1, z);
}

// @gow1 00147b48 @gow2 0023a228  textured sprites over the view's viewport at depth z
void view_textured(const render::View* v, u32 z) {
    const ViewRect r = view_rect(v);
    strips_textured(r.x0, r.y0, r.x1, r.y1, z);
}

// A point of the view's viewport: (x0 + (x1 - x0) * p.x, y0 + (y1 - y0) * p.y) in frame pixels; z and w
// are q's times 0 (the PS3's fused multiply-adds with 0: NaN for an infinite q)
// @gow1 001a2438
struct ViewPointArg {
    f32 x, y;
};
engine::Vec4* view_screen_point(engine::Vec4* out, const render::View* v, ViewPointArg p, ViewPointArg q) {
    const f32 h = f32(u32(g_video.render_h));
    const f32 w = f32(u32(g_video.render_w));
    const f32 y0 = h * f32(v->vp_y0);
    const f32 x0 = w * f32(v->vp_x0);
    auto* o = reinterpret_cast<be<f32>*>(out);
    o[3] = std::fmaf(q.y, 0.0f, 0.0f);
    o[2] = std::fmaf(q.x, 0.0f, 0.0f);
    o[1] = std::fmaf(std::fmaf(h, f32(v->vp_y1), -y0), p.y, y0);
    o[0] = std::fmaf(std::fmaf(w, f32(v->vp_x1), -x0), p.x, x0);
    return out;
}

// The inverse: a frame-pixel point as fractions of the view's viewport, ((p.x - x0) / (x1 - x0), ..); z and
// w are q's times 0
// @gow1 001a22e8
engine::Vec4* view_viewport_point(engine::Vec4* out, const render::View* v, ViewPointArg p, ViewPointArg q) {
    const f32 h = f32(u32(g_video.render_h));
    const f32 y0 = h * f32(v->vp_y0);
    const f32 w = f32(u32(g_video.render_w));
    const f32 dy = std::fmaf(h, f32(v->vp_y1), -y0);
    const f32 x0 = w * f32(v->vp_x0);
    auto* o = reinterpret_cast<be<f32>*>(out);
    const f32 dx = std::fmaf(w, f32(v->vp_x1), -x0);
    o[3] = q.y * 0.0f;
    o[2] = q.x * 0.0f;
    o[0] = (p.x - x0) * (1.0f / dx);
    o[1] = (p.y - y0) * (1.0f / dy);
    return out;
}

// ---- the sky-band gradients over the view's viewport

namespace {
// the band rows: y[0] the viewport's top, y[n-1] its bottom (less `bottom_less`), the ones between at the
// bands' positions (band_at) between them
void band_rows(s32* y, const be<f32>* band_at, s32 n, s32 top, s32 bottom) {
    y[0] = top;
    y[n - 1] = bottom;
    for (s32 i = 1; i < n - 1; ++i) {
        const s32 span = y[n - 1] - y[0];
        y[i] = s32(std::fmaf(f32(span), f32(band_at[i]), f32(y[0])));
    }
}
}  // namespace

// The sky gradient as untextured Gouraud strips over the view's viewport at depth z: per 32-pixel column,
// per band a colour (r, g, b * 255, a * 128) and the two vertices of the band's row (the first row's with
// ADC set, no kick)
// @gow1 001476d8 @gow2 00239db8
void view_sky_gradient(render::View* v, const be<f32>* color, const be<f32>* key, u32 z) {
    be<f32> band_at[5];       // sp+0xd4
    be<f32> band_color[20];   // sp+0xe8
    const s32 n = bands_of(v, color, band_color, key, band_at);
    const ViewRect r = view_rect(v);
    s32 y[5];                 // sp+0xc0
    band_rows(y, band_at, n, r.y0, r.y1);

    const s32 strips = strips_of(r.x1 - r.x0);
    gif_tag(u32(n * strips) | 0x8000u, 0x31264000u, 0x551u);   // NREG 3, PRE, tri-strip, IIP CTXT 2: RGBAQ XYZ2 XYZ2
    s32 cr[5], cg[5], cb[5], ca[5];
    for (s32 i = 0; i < n; ++i) {
        ca[i] = s32(f32(band_color[i * 4 + 3]) * 128.0f);
        cb[i] = s32(f32(band_color[i * 4 + 2]) * 255.0f);
        cg[i] = s32(f32(band_color[i * 4 + 1]) * 255.0f);
        cr[i] = s32(f32(band_color[i * 4 + 0]) * 255.0f);
    }
    if (strips <= 0) return;
    s32 x = r.x0;
    s32 xe = r.x0 + 0x200;
    for (s32 s = 0;;) {
        put4(u32(cr[0]), u32(cg[0]), u32(cb[0]), u32(ca[0]));   // RGBAQ
        put4(u32(x), u32(y[0]), z, 0xf000u);                   // XYZ2 (ADC)
        put4(u32(xe), u32(y[0]), z, 0xf000u);
        for (s32 i = 1; i < n; ++i) {
            put4(u32(cr[i]), u32(cg[i]), u32(cb[i]), u32(ca[i]));
            put4(u32(x), u32(y[i]), z, 0u);
            put4(u32(xe), u32(y[i]), z, 0u);
        }
        if (++s == strips) break;
        const s32 next = xe + 0x200;
        x += 0x200;
        xe = r.x1 <= next ? r.x1 : next;
    }
}

// The same gradient as textured strips over the frame (white, the band's alpha * 128; UV = XYZ + 8), the
// right and bottom edges 8 (half a pixel) in
// @gow1 00147bf0 @gow2 0023a2d0
void view_sky_gradient_textured(render::View* v, const be<f32>* color, const be<f32>* key, u32 z) {
    const ViewRect r = view_rect(v);
    const s32 x1 = r.x1 - 8;
    be<f32> band_at[5];       // sp+0x70
    be<f32> band_color[20];   // sp+0xac
    const s32 n = bands_of(v, color, band_color, key, band_at);
    s32 y[5];                 // sp+0x84
    band_rows(y, band_at, n, r.y0, r.y1 - 8);

    const s32 strips = strips_of(x1 - r.x0);
    gif_tag(u32(n * strips) | 0x8000u, 0x51ae4000u, 0x53531u);   // NREG 5, PRE, tri-strip, IIP TME ABE FST CTXT 2
    s32 ca[5];
    for (s32 i = 0; i < n; ++i) ca[i] = s32(f32(band_color[i * 4 + 3]) * 128.0f);
    if (strips <= 0) return;
    s32 x = r.x0;
    s32 xe = r.x0 + 0x200;
    for (s32 s = 0;;) {
        put4(0xffu, 0xffu, 0xffu, u32(ca[0]));                 // RGBAQ
        put4(u32(x + 8), u32(y[0] + 8), 0u, 0u);               // UV
        put4(u32(x), u32(y[0]), z, 0xf000u);                   // XYZ2 (ADC)
        put4(u32(xe + 8), u32(y[0] + 8), 0u, 0u);
        put4(u32(xe), u32(y[0]), z, 0xf000u);
        for (s32 i = 1; i < n; ++i) {
            put4(0xffu, 0xffu, 0xffu, u32(ca[i]));
            put4(u32(x + 8), u32(y[i] + 8), 0u, 0u);
            put4(u32(x), u32(y[i]), z, 0u);
            put4(u32(xe + 8), u32(y[i] + 8), 0u, 0u);
            put4(u32(xe), u32(y[i]), z, 0u);
        }
        if (++s == strips) break;
        const s32 next = xe + 0x200;
        x += 0x200;
        xe = x1 <= next ? x1 : next;
    }
}

// ---- the frame-time packets: the state, then a CALL of a fixed packet

namespace {
void state_packet_begin() {
    vif::begin_dma(0x10000000u);
    *cursor() = 0u;   // VIF NOP
    set_cursor(cursor() + 1);
    vif::begin_direct();
}
void state_packet_end() {
    vif::end_direct();
    vif::end_dma();
}
u64 frame_reg_main() {
    return u64(u32(g_video.offsets[0])) | u64(u32(g_video.render_w) >> 6) << 16 | u64(u32(g_video.fmt_18)) << 24;
}
}  // namespace

// The frame blended (ALPHA_2 `alpha`, TEST 0x3c000) with the flat frame sprite at colour `rgba`
// @gow1 00148034 @gow2 0023a9bc
void frame_flat_blend(u64 alpha, u32 rgba) {
    state_packet_begin();
    gs_context2_state(alpha, 0x3c000, frame_reg_main(), zbuf_masked(), rgba);
    state_packet_end();
    dma_call(packet_arenas()[0].get());
}

// The frame's alpha channel cleared to 0x7f00 (FBMSK keeps r, g and b) by the flat frame sprite
// @gow1 00148164 @gow2 0023aaec
void frame_alpha_fill() {
    state_packet_begin();
    gs_context2_state(0, 0x30000, frame_reg_main() | 0xffff00ff00000000ull, zbuf_masked(), 0x7f00);
    state_packet_end();
    dma_call(packet_arenas()[0].get());
}

// The depth buffer's place drawn as a 24-bit frame (PSM 1) in white with ALPHA_2 0x80000000a4 by the flat
// frame sprite
// @gow1 00148288 @gow2 0023ac10
void depth_white_fill() {
    state_packet_begin();
    gs_context2_state(0x80000000a4ull, 0x30000,
                      u64(u32(g_video.render_w) >> 6) << 16 | u64(u32(g_video.offsets[1])) | 0x1000000ull, zbuf_masked(),
                      0xffffff);
    state_packet_end();
    dma_call(packet_arenas()[0].get());
}

namespace {
// FRAME_2 at block a / 32 (FBW `fbw`, the PSM of buffer format fmt_14, alpha masked) and TEX0_2 at b, then
// a CALL of `call`
void square_pass(u64 frame_at, u64 tex_at, u32 fbw_bits, u64 tex_bits, mem::Arena* call) {
    state_packet_begin();
    be<u32>* t = cursor();
    t[0] = 2u;              // NLOOP 2
    t[1] = 0x10000000u;     // NREG 1
    t[2] = 0xeu;            // A+D
    t[3] = 0u;
    auto* d = reinterpret_cast<be<u64>*>(t + 4);
    d[0] = u64(u32(g_video.fmt_14)) << 24 | fbw_bits | (frame_at >> 5 & 0x7ffffff) | 0xff00000000000000ull;
    d[1] = 0x4d;            // FRAME_2
    d[2] = (tex_at & 0xffffffffull) | tex_bits;
    d[3] = 7;               // TEX0_2
    set_cursor(t + 0xc);
    state_packet_end();
    dma_call(call);
}
}  // namespace

// The 256-pixel squares: b drawn from a (packet [1]), then a drawn from b (packet [2])
// @gow1 00148394 @gow2 0023ad1c
void squares_256(u64 a, u64 b) {
    square_pass(b, a, 0x40000, 0x620110000ull, packet_arenas()[1].get());
    square_pass(a, b, 0x40000, 0x620110000ull, packet_arenas()[2].get());
}

// The 128-pixel squares (packets [3], [4])
// @gow1 00148634 @gow2 0023afbc
void squares_128(u64 a, u64 b) {
    square_pass(b, a, 0x20000, 0x5dc108000ull, packet_arenas()[3].get());
    square_pass(a, b, 0x20000, 0x5dc108000ull, packet_arenas()[4].get());
}

// The 64-pixel squares (packets [5], [6])
// @gow1 001488dc
void squares_64(u64 a, u64 b) {
    square_pass(b, a, 0x10000, 0x598104000ull, packet_arenas()[5].get());
    square_pass(a, b, 0x10000, 0x598104000ull, packet_arenas()[6].get());
}

// The 17 fixed packets built once, each into its own arena (sizes from the PS3; the high cursor of some is
// set past the end)
// @gow1 00148b84
void view_packets_build() {
    bep<mem::Arena>* t = packet_arenas();
    t[5] = packet_arena_make(0xc0, 0xc0);
    t[6] = packet_arena_make(0xc0, 0xc0);
    t[3] = packet_arena_make(0x140, 0x140);
    t[4] = packet_arena_make(0x140, 0x140);
    t[1] = packet_arena_make(0x240, 0x250);
    t[2] = packet_arena_make(0x240, 0x250);
    t[7] = packet_arena_make(0x140, 0x140);
    t[8] = packet_arena_make(0x240, 0x250);
    t[9] = packet_arena_make(0x5c0, 0x5c8);
    t[10] = packet_arena_make(0x5c0, 0x5c8);
    t[11] = packet_arena_make(0x240, 0x250);
    t[12] = packet_arena_make(0x140, 0x140);
    t[0] = packet_arena_make(0x300, 0x320);
    t[13] = packet_arena_make(0x540, 0x550);
    t[14] = packet_arena_make(0x540, 0x550);
    t[15] = packet_arena_make(0x2800, 0x2800);
    t[16] = packet_arena_make(0xc80, 0xc80);

    vif::nested_begin(t[5].get());
    strips_square(0x40, 0);
    vif::nested_end();
    vif::nested_begin(t[6].get());
    strips_square(0x40, 0x10);
    vif::nested_end();
    vif::nested_begin(t[3].get());
    strips_square(0x80, 0);
    vif::nested_end();
    vif::nested_begin(t[4].get());
    strips_square(0x80, 0x10);
    vif::nested_end();
    vif::nested_begin(t[1].get());
    strips_square(0x100, 0);
    vif::nested_end();
    vif::nested_begin(t[2].get());
    strips_square(0x100, 0x10);
    vif::nested_end();
    vif::nested_begin(t[7].get());
    strips_grow(0x400, 0x400, 0x800, 0x800, 0, 0);
    vif::nested_end();
    vif::nested_begin(t[8].get());
    strips_grow(0x800, 0x800, 0x1000, 0x1000, 0x10, 0x10);
    vif::nested_end();
    vif::nested_begin(t[9].get());
    strips_grow(0x1000, 0x1000, frame_w16(), frame_h16(), 0, 0);
    vif::nested_end();
    vif::nested_begin(t[10].get());
    strips_shrink(frame_w16(), frame_h16(), 0x1000, 0x1000, 0x10, 0x10);
    vif::nested_end();
    vif::nested_begin(t[11].get());
    strips_shrink(0x1000, 0x1000, 0x800, 0x800, 0, 0);
    vif::nested_end();
    vif::nested_begin(t[12].get());
    strips_shrink(0x800, 0x800, 0x400, 0x400, 0x10, 0x10);
    vif::nested_end();
    vif::nested_begin(t[0].get());
    frame_flat(0);
    vif::nested_end();
    vif::nested_begin(t[13].get());
    frame_textured(0);
    vif::nested_end();
    vif::nested_begin(t[14].get());
    frame_textured(0xffffffffu);
    vif::nested_end();
    vif::nested_begin(t[15].get());   // left empty
    vif::nested_end();
    vif::nested_begin(t[16].get());
    frame_half_copy(g_video.offsets[0], u32(g_video.offsets[0]));
    vif::nested_end();
}

}  // namespace gowc::game
