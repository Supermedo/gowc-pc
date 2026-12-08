// SuperMedo God of War Collection PC - decompiled GOW1: the PS2-style packet writer (see vif_packet.h).
#include "gow1/render/vif_packet.h"
#include "gow1/render/video.h"
#include "gow1/render/gs_texture.h"
#include "gow1/render/screen_fade.h"

extern "C" {
extern gowc::u8 g_006d2120[0x14];            // frame-arena list head {next, prev}, then three arenas
extern gowc::be<gowc::u32> g_0052b878;       // set: the frame started (class 11 exists)
// the GS frame layout (render/gs_layout; still stub storage)
extern gowc::be<gowc::u32> g_006d0a18;       // set: an immediate upload / black screen kick went out
extern gowc::u8 g_0052b264[0x28];            // the screen fade's clock and output (FadeOutput, screen_fade.cpp)
// FadeOutput.dirty by its own name: GOW2's output has no state word (clock 0x56b8fc, dirty 0x56b914 = clock + 0x18,
// GOW2 0x268400), so the GOW1 struct offset +0x1c does not carry over (gen_stubs maps 0x52b280 to 0x56b914)
extern gowc::be<gowc::u32> g_0052b280;
// not decompiled yet
}

namespace gowc::boot {
void frame_finish_hook();              // app_init.cpp 0x1c42e8 (empty)
void lock_print(const char* name);     // app_init.cpp 0x1cb254 (a profiler marker, empty)
}

namespace gowc::render::vif {

// use_arena .. end_unpack, packet_marker, use_buffer, gif_set_eop, begin_gif(_ex):
// src/engine/render/vif_writer.cpp (shared with GOW2)

namespace {
bep<mem::Arena>* arenas() { return reinterpret_cast<bep<mem::Arena>*>(g_0069e1f4); }   // (also in vif_writer.cpp)
}  // namespace

// (frame_arena_swap 0x1ddb98 moved to src/engine/render/vif_writer.cpp)

// frame_arena_callbacks 0x1dde0c: src/engine/render/vif_writer.cpp (GOW2 0x2d6b84 is the same)

// kick_first_ready 0x1dd9d4: src/engine/render/vif_writer.cpp (GOW2 0x2d6744 the same but for the
// byte-wide marks count)

// (nested_begin 0x146a7c and nested_end 0x1469c8 moved to src/engine/render/vif_writer.cpp)


}  // namespace gowc::render::vif

namespace gowc::render {

namespace {
// the fade output read here by its global, as the PS3 code does (screen_fade.cpp is GOW1-only in the gow2 build)
FadeOutput& fade_out() { return *reinterpret_cast<FadeOutput*>(g_0052b264); }

// a GIF A+D register write: data, then the register number
void gs_ad(be<u64>* p, u64 data, u64 reg) {
    p[0] = data;
    p[1] = reg;
}
}  // namespace

// gs_frame_state_packet 0x1dd068 and gs_frame_end_packet 0x1dd410: src/engine/render/vif_writer.cpp

namespace {
// the arena on top of the writer's stack emptied (its marks unused) and written from its start
void restart_top_arena() {
    mem::Arena* a = vif::arenas()[u32(g_0069e1dc)].get();
    g_0052b280 = 1u;   // fade_out().dirty
    a->lo_start = a->lo.get();
    for (u32 i = 0; i < 99; ++i) a->marks[i] = -1;
    vif::use_arena(vif::arenas()[u32(g_0069e1dc)].get());
}

// a DMA CNT, a VIF NOP and a DIRECT GIF A+D list of n registers; the data follows the tag
be<u64>* begin_ad_list(u32 n) {
    vif::begin_dma(0x10000000u);
    *g_0069e1d0.get() = 0u;   // VIF NOP
    g_0069e1d0 = g_0069e1d0.get() + 1;
    vif::begin_direct();
    be<u32>* tag = g_0069e1d0.get();
    tag[3] = 0u;
    tag[0] = 0x8000u | n;   // NLOOP n, EOP
    tag[1] = 0x10000000u;   // NREG 1
    tag[2] = 0xeu;          // A+D
    return reinterpret_cast<be<u64>*>(tag + 4);
}

void end_list(be<u64>* end) {
    g_0069e1d0 = reinterpret_cast<be<u32>*>(end);
    vif::end_direct();
    vif::end_dma();
}

u64 frame_reg(u32 fbp, u32 psm, u32 width) { return u64(fbp) | u64(psm) << 24 | u64((width << 10) & 0x3f0000); }

// a packed GIF sprite (PRIM 6 from the tag, two XYZ2) over 0,0 .. w,h
void sprite_packet(u32 w, u32 h) {
    vif::begin_dma(0x10000000u);
    *g_0069e1d0.get() = 0u;   // VIF NOP
    g_0069e1d0 = g_0069e1d0.get() + 1;
    vif::begin_direct();
    be<u32>* p = g_0069e1d0.get();
    p[0] = 0x8001u;       // NLOOP 1, EOP
    p[1] = 0x21034000u;   // NREG 2, PRE, PRIM sprite
    p[2] = 0x55u;         // XYZ2, XYZ2
    p[3] = 0u;
    p += 4;
    for (u32 i = 0; i < 4; ++i) p[i] = 0u;
    p += 4;
    p[0] = w << 4;
    p[1] = h << 4;
    p[2] = 0u;
    p[3] = 0u;
    g_0069e1d0 = p + 4;
    vif::end_direct();
    vif::end_dma();
}
}  // namespace

// The black screen: the top arena restarted, then context 2's state on the other frame buffer (Z writes
// masked, alpha blending, an opaque black RGBAQ) and a full-screen sprite there, then context 2 moved to the
// frame buffer and a sprite over it; FINISH and the DMA END.
// @gow1 00173444 @gow2 00268388
void gs_black_screen_packets() {
    restart_top_arena();
    be<u64>* p = begin_ad_list(11);
    const u32 ow = g_video.display_w, oh = g_video.display_h;
    gs_ad(p + 0, frame_reg(g_video.offsets[2], g_video.fmt_14, ow), 0x4d);                      // FRAME_2
    gs_ad(p + 2, u64(u32(g_video.offsets[1])) | 1ull << 32 | u64(u32(g_video.color_fmt)) << 24, 0x4f);   // ZBUF_2, ZMSK
    gs_ad(p + 4, 0, 0x19);                                                          // XYOFFSET_2
    gs_ad(p + 6, (u64(ow - 1) << 16 & 0xffffffff0000ull) | u64(oh - 1) << 48, 0x41);   // SCISSOR_2
    gs_ad(p + 8, 0x30000, 0x48);                    // TEST_2: ZTE, ZTST ALWAYS
    gs_ad(p + 10, 0x8000008080ull, 0x3b);           // TEXA
    gs_ad(p + 12, 1, 0x1a);                         // PRMODECONT
    gs_ad(p + 14, 1, 0x46);                         // COLCLAMP
    gs_ad(p + 16, 0, 0x45);                         // DTHE off
    gs_ad(p + 18, 0x44, 0x43);                      // ALPHA_2: (Cs - Cd) * As + Cd
    gs_ad(p + 20, 0x3f80000080000000ull, 0x01);     // RGBAQ: black, A 0x80, Q 1.0
    end_list(p + 22);
    sprite_packet(ow, oh);

    const u32 w = g_video.render_w, h = g_video.render_h;
    p = begin_ad_list(2);
    gs_ad(p + 0, frame_reg(g_video.offsets[0], g_video.fmt_18, w), 0x4d);                      // FRAME_2
    gs_ad(p + 2, u64(u32(g_video.offsets[1])) | u64(u32(g_video.color_fmt)) << 24, 0x4f);         // ZBUF_2
    end_list(p + 4);
    sprite_packet(w, h);

    gs_finish_packet();
    vif::end_packet();
}

// The last MPEG frame (decoded into the depth buffer's memory) copied onto the other frame buffer: context 2
// with Z writes masked, the alpha test failing into the frame only, a fixed-alpha blend, the frame's alpha
// bits masked, and the depth buffer read as a texture of the frame's PSM; then two textured sprites, the top
// and bottom halves of the screen from texture rows 224.5 .. 448.5 and 0.5 .. 224.5 (U 0.5 .. 640.5).
// @gow1 00172fb0
void gs_mpeg_end_copy_packets() {
    restart_top_arena();
    vif::begin_dma(0x10000000u);
    *g_0069e1d0.get() = 0u;   // VIF NOP
    g_0069e1d0 = g_0069e1d0.get() + 1;
    vif::begin_direct();
    be<u32>* tag = g_0069e1d0.get();
    tag[0] = 0xau;          // NLOOP 10 (no EOP: the sprites follow)
    tag[3] = 0u;
    tag[1] = 0x10000000u;   // NREG 1
    tag[2] = 0xeu;          // A+D
    be<u64>* p = reinterpret_cast<be<u64>*>(tag + 4);
    const u32 ow = g_video.display_w, oh = g_video.display_h;
    gs_ad(p + 0, u64(u32(g_video.color_fmt)) << 24 | u64(u32(g_video.offsets[1])) | 1ull << 32, 0x4f);   // ZBUF_2, ZMSK
    gs_ad(p + 2, 0x31001, 0x48);       // TEST_2: ATE, ATST NEVER, AFAIL FB_ONLY, ZTE, ZTST ALWAYS
    gs_ad(p + 4, 0, 0x19);             // XYOFFSET_2
    gs_ad(p + 6, (u64(ow - 1) << 16 & 0xffffffff0000ull) | u64(oh - 1) << 48, 0x41);   // SCISSOR_2
    gs_ad(p + 8, 0, 0x3f);             // TEXFLUSH
    gs_ad(p + 10, 0x8000000064ull, 0x43);           // ALPHA_2: (Cs - Cd) * FIX + Cd, FIX 0x80
    gs_ad(p + 12, 0x3f80000080808080ull, 0x01);     // RGBAQ: 0x80 grey, Q 1.0
    gs_ad(p + 14, 0x60, 0x15);                      // TEX1_2: bilinear
    gs_ad(p + 16, u64(u32(g_video.offsets[2])) | u64(ow >> 6) << 16 | u64(u32(g_video.fmt_14)) << 24 | 0xff00000000000000ull,
          0x4d);                                    // FRAME_2, FBMSK over alpha
    gs_ad(p + 18, u64(u32(g_video.fmt_18)) << 20 | u64(u32(g_video.offsets[1])) << 5 | 0x6a8028000ull, 0x07);   // TEX0_2
    be<u32>* q = reinterpret_cast<be<u32>*>(p + 20);
    q[0] = 0x8002u;       // NLOOP 2, EOP
    q[3] = 0u;
    q[1] = 0x41ab4000u;   // NREG 4, PRE, PRIM sprite: TME ABE FST CTXT 2
    q[2] = 0x5353u;       // UV, XYZ2, UV, XYZ2
    q += 4;
    const u32 x = ow << 4;
    const u32 h = oh << 4;
    const u32 half = u32(s32(h) >> 1);
    const u32 words[8][2] = {{8, 0xe08}, {0, half}, {0x2808, 0x1c08}, {x, h},
                             {8, 8},     {0, 0},    {0x2808, 0xe08},  {x, half}};
    for (const auto& w : words) {
        q[0] = w[0];
        q[1] = w[1];
        q[2] = 0u;
        q[3] = 0u;
        q += 4;
    }
    g_0069e1d0 = q;
    vif::end_direct();
    vif::end_dma();
    gs_finish_packet();
    vif::end_packet();
}

namespace {
// a DMA CNT, a VIF NOP and a DIRECT GIF A+D tag of n registers without EOP (a sprite tag follows)
be<u64>* begin_ad_open(u32 n) {
    vif::begin_dma(0x10000000u);
    *g_0069e1d0.get() = 0u;   // VIF NOP
    g_0069e1d0 = g_0069e1d0.get() + 1;
    vif::begin_direct();
    be<u32>* tag = g_0069e1d0.get();
    tag[0] = n;             // NLOOP n
    tag[3] = 0u;
    tag[1] = 0x10000000u;   // NREG 1
    tag[2] = 0xeu;          // A+D
    return reinterpret_cast<be<u64>*>(tag + 4);
}

// a packed GIF tag at the cursor for nloop textured sprites (UV, XYZ2, UV, XYZ2)
void sprite_tag(u32 nloop_eop, u32 prim_word) {
    be<u32>* q = g_0069e1d0.get();
    q[3] = 0u;
    q[1] = prim_word;
    q[2] = 0x5353u;
    q[0] = nloop_eop;
    g_0069e1d0 = q + 4;
}

// a GIF A+D tag of one register at the cursor (no EOP); returns where its data goes
be<u64>* one_reg_tag() {
    be<u32>* t = g_0069e1d0.get();
    t[0] = 1u;              // NLOOP 1
    t[3] = 0u;
    t[2] = 0xeu;            // A+D
    t[1] = 0x10000000u;     // NREG 1
    return reinterpret_cast<be<u64>*>(t + 4);
}

// one packed qword (UV or XYZ2): two words, then zeros
void put_qword(u32 a, u32 b) {
    be<u32>* q = g_0069e1d0.get();
    q[0] = a;
    q[3] = 0u;
    q[1] = b;
    q[2] = 0u;
    g_0069e1d0 = q + 4;
}

// FRAME_2 data with the alpha bits masked (FBMSK 0xff000000)
u64 frame_reg_rgb(u32 fbp, u32 psm, u32 width) {
    return u64(psm) << 24 | u64(fbp) | u64(width >> 6) << 16 | 0xff00000000000000ull;
}

// a frame buffer read as a texture: TBP0 = FBP * 32, TBW = width / 64, its PSM, TW = TH = 1024, TCC
u64 frame_tex0(u32 fbp, u32 psm, u32 width) {
    return u64(psm) << 20 | u64(u32(fbp << 5)) | u64(width >> 6) << 14 | 0x6a8000000ull;
}

// the copies run in 32-pixel wide strips (the GS texture page): the source width in 1/16 pixels over
// 512, rounded up
s32 strip_count(u32 width) { return s32(width * 16u + 0x1ffu) / 512; }

// the strip width in 1/16 pixels (divw: no trap on a zero count, the value is unused then)
s32 strip_step(s32 total, s32 n) { return n > 0 ? total / n : 0; }

// context 2's Z buffer with writes masked, the alpha test failing into the frame only, no offset, the
// scissor over w x h, a texture-cache flush
be<u64>* copy_state(be<u64>* p, u32 w, u32 h) {
    gs_ad(p + 0, u64(u32(g_video.color_fmt)) << 24 | u64(u32(g_video.offsets[1])) | 1ull << 32, 0x4f);   // ZBUF_2, ZMSK
    gs_ad(p + 2, 0x31001, 0x48);       // TEST_2: ATE, ATST NEVER, AFAIL FB_ONLY, ZTE, ZTST ALWAYS
    gs_ad(p + 4, 0, 0x19);             // XYOFFSET_2
    gs_ad(p + 6, (u64(w - 1) << 16 & 0xffffffff0000ull) | u64(h - 1) << 48, 0x41);   // SCISSOR_2
    gs_ad(p + 8, 0, 0x3f);             // TEXFLUSH
    return p + 10;
}

constexpr u32 kSpriteBlend = 0x41ab4000u;   // NREG 4, PRE, PRIM sprite: TME ABE FST CTXT 2
constexpr u32 kSpriteCopy = 0x418b4000u;    // NREG 4, PRE, PRIM sprite: TME FST CTXT 2
}  // namespace

// The frame buffer copied onto the other frame buffer, blended over it at a fixed alpha (0x80: the frame
// as is), read as a bilinear texture in 32-pixel strips (texel centres +0.5, stretched to the other buffer).
// @gow1 00171f58
void gs_frame_copy_blend(u32 alpha) {
    be<u64>* p = begin_ad_open(10);
    const u32 ow = g_video.display_w, oh = g_video.display_h;
    p = copy_state(p, ow, oh);
    gs_ad(p + 0, u64(alpha) << 32 | 100, 0x43);     // ALPHA_2: (Cs - Cd) * FIX + Cd
    gs_ad(p + 2, 0x3f80000080808080ull, 0x01);      // RGBAQ: 0x80 grey, Q 1.0
    gs_ad(p + 4, 0x60, 0x15);                       // TEX1_2: bilinear
    gs_ad(p + 6, frame_reg_rgb(g_video.offsets[2], g_video.fmt_14, ow), 0x4d);              // FRAME_2: the other buffer
    gs_ad(p + 8, frame_tex0(g_video.offsets[0], g_video.fmt_18, g_video.render_w), 0x07);      // TEX0_2: the frame
    g_0069e1d0 = reinterpret_cast<be<u32>*>(p + 10);

    const u32 w = g_video.render_w, h = g_video.render_h;
    const s32 n = strip_count(w);
    sprite_tag(u32(n) | 0x8000u, kSpriteBlend);   // EOP
    const s32 step = strip_step(s32(ow << 4), n);
    u32 u = 8, x = 0;
    for (s32 i = 0; i < n; ++i) {
        put_qword(u, 8);               // UV
        u += 0x200;
        put_qword(x, 0);               // XYZ2
        x += u32(step);
        put_qword(u, h * 16 + 8);      // UV
        put_qword(x, oh << 4);         // XYZ2
    }
    vif::end_direct();
    vif::end_dma();
}

// The frame buffer copied onto the other frame buffer through a vertical half-pixel filter: first the frame
// drawn onto itself from its own texture (bilinear, texels at the pixel corners, clamped), then drawn onto
// the other buffer half a pixel down (y + 0.5) so each line is the average of two; the other buffer's top
// line is then drawn over in black (alpha 0).
// @gow1 00172334
void gs_frame_copy_filtered() {
    be<u64>* p = begin_ad_open(10);
    const u32 ow = g_video.display_w, oh = g_video.display_h;
    p = copy_state(p, ow, oh);
    gs_ad(p + 0, 0x3f80000080808080ull, 0x01);      // RGBAQ: 0x80 grey, Q 1.0
    gs_ad(p + 2, 0x60, 0x15);                       // TEX1_2: bilinear
    gs_ad(p + 4, frame_reg_rgb(g_video.offsets[0], g_video.fmt_18, g_video.render_w), 0x4d);   // FRAME_2: the frame
    gs_ad(p + 6, frame_tex0(g_video.offsets[0], g_video.fmt_18, g_video.render_w), 0x07);      // TEX0_2: the frame
    gs_ad(p + 8, 5, 0x09);                          // CLAMP_2: clamp both ways
    g_0069e1d0 = reinterpret_cast<be<u32>*>(p + 10);

    const u32 w = g_video.render_w;
    const u32 h16 = u32(g_video.render_h) << 4;
    const s32 n = strip_count(w);
    sprite_tag(u32(n), kSpriteCopy);
    s32 step = strip_step(s32(w * 16), n);
    u32 x = 0;
    for (s32 i = 0; i < n; ++i) {
        const u32 u = u32(i) << 9;
        put_qword(u, 0);               // UV
        put_qword(x, 0);               // XYZ2
        x += u32(step);
        put_qword(u + 0x200, h16);     // UV
        put_qword(x, h16);             // XYZ2
    }

    // the second pass: only the destination changes
    p = one_reg_tag();
    gs_ad(p, frame_reg_rgb(g_video.offsets[2], g_video.fmt_14, ow), 0x4d);   // FRAME_2: the other buffer
    g_0069e1d0 = reinterpret_cast<be<u32>*>(p + 2);
    sprite_tag(u32(n), kSpriteCopy);
    step = strip_step(s32(ow << 4), n);
    x = 0;
    for (s32 i = 0; i < n; ++i) {
        const u32 u = u32(i) << 9;
        put_qword(u, 0);               // UV
        put_qword(x, 8);               // XYZ2
        x += u32(step);
        put_qword(u + 0x200, h16);     // UV
        put_qword(x, oh * 16 + 8);     // XYZ2
    }

    // the top line, untextured, from 0,0 to the right edge
    p = one_reg_tag();
    gs_ad(p, 0x3f80000000000000ull, 0x01);   // RGBAQ: black, A 0, Q 1.0
    be<u32>* t = reinterpret_cast<be<u32>*>(p + 2);
    t[0] = 0x8002u;         // NLOOP 2, EOP
    t[2] = 5u;              // XYZ2
    t[1] = 0x1100c000u;     // NREG 1, PRE, PRIM line: CTXT 2
    t[3] = 0u;
    g_0069e1d0 = t + 4;
    put_qword(0, 0);
    put_qword(ow << 4, 0);
    vif::end_direct();
    vif::end_dma();
}

// The other frame buffer copied back onto the frame, zoomed in by the fade value (the source rectangle cut
// by `value` 1/16 pixels on every side) and blended with the fade colour at the fade alpha:
// (Cd - Cs) * FIX + Cs. With plain == 0 the source moves by one pixel (and 1.5 down) and the result then
// goes through the filtered copy; otherwise through the blend copy at 0x80. No caller is left.
// @gow1 00172b58
void gs_frame_zoom_copy(s32 plain) {
    const FadeOutput& fade = fade_out();
    be<u64>* p = begin_ad_open(10);
    const u32 w = g_video.render_w, h = g_video.render_h;
    gs_ad(p + 0, u64(u32(g_video.color_fmt)) << 24 | u64(u32(g_video.offsets[1])) | 1ull << 32, 0x4f);   // ZBUF_2, ZMSK
    gs_ad(p + 2, 0x30000, 0x48);       // TEST_2: ZTE, ZTST ALWAYS
    gs_ad(p + 4, 0, 0x19);             // XYOFFSET_2
    gs_ad(p + 6, (u64(w - 1) << 16 & 0xffffffff0000ull) | u64(h - 1) << 48, 0x41);   // SCISSOR_2
    gs_ad(p + 8, u64(u32(s32(fade.alpha))) << 32 | 0x21, 0x43);   // ALPHA_2: (Cd - Cs) * FIX + Cs
    gs_ad(p + 10, 0, 0x3f);            // TEXFLUSH
    gs_ad(p + 12, u64(u32(s32(fade.blue))) << 16 | u64(u32(s32(fade.red))) | u64(u32(s32(fade.green))) << 8 |
                      0x3f80000080000000ull, 0x01);   // RGBAQ: the fade colour, A 0x80, Q 1.0
    gs_ad(p + 14, 0x60, 0x15);         // TEX1_2: bilinear
    gs_ad(p + 16, frame_reg_rgb(g_video.offsets[0], g_video.fmt_18, w), 0x4d);              // FRAME_2: the frame
    gs_ad(p + 18, frame_tex0(g_video.offsets[2], g_video.fmt_14, g_video.display_w), 0x07);     // TEX0_2: the other buffer
    g_0069e1d0 = reinterpret_cast<be<u32>*>(p + 20);

    const s32 value = fade.value;
    s32 u0 = value;                                  // the source rectangle in 1/16 pixels
    s32 v0 = value;
    s32 u1 = s32(u32(g_video.display_w) << 4) - value;
    s32 v1 = s32(u32(g_video.display_h) << 4) - value;
    if (plain == 0) {
        u0 += 0x10;
        u1 += 0x10;
        v0 += 0x18;
        v1 += 0x18;
    }
    const s32 n = strip_count(w);
    sprite_tag(u32(n) | 0x8000u, kSpriteBlend);   // EOP
    const s32 step = strip_step(s32(w * 16), n);
    if (n > 0) {
        const s32 ustep = strip_step(u1 - u0, n);
        u32 ua = u32(u0 + 8), ub = u32(u0 + ustep + 8), x = 0;
        for (s32 i = 0; i < n; ++i) {
            put_qword(ua, u32(v0 + 8));    // UV
            ua += u32(ustep);
            put_qword(x, 0);               // XYZ2
            x += u32(step);
            put_qword(ub, u32(v1 + 8));    // UV
            ub += u32(ustep);
            put_qword(x, h << 4);          // XYZ2
        }
    }
    vif::end_direct();
    vif::end_dma();
    if (plain == 0)
        gs_frame_copy_filtered();
    else
        gs_frame_copy_blend(0x80);
}

// the third frame arena written with the black screen packets
// @gow1 001dd860 @gow2 002d65cc
void gs_black_screen_kick() {
    vif::push_arena(reinterpret_cast<bep<mem::Arena>*>(g_006d2120 + 0x10)->get());
    gs_black_screen_packets();
    g_006d0a18 = 1u;
    vif::packet_marker(1, 0);
    boot::lock_print("Black Screen Kick");
    vif::align16();
    vif::pop_arena();
}

// the third frame arena written with the packets that copy the last MPEG frame (no caller is left)
// @gow1 001de1cc
void gs_mpeg_end_copy_kick() {
    vif::push_arena(reinterpret_cast<bep<mem::Arena>*>(g_006d2120 + 0x10)->get());
    gs_mpeg_end_copy_packets();
    g_006d0a18 = 1u;
    vif::packet_marker(1, 0);
    boot::lock_print("MPEG End Copy Kick");
    vif::align16();
    vif::pop_arena();
}

// gs_finish_packet 0x1dd348: src/engine/render/vif_writer.cpp

}  // namespace gowc::render

#define GOW1_FN(name) fn_##name
extern "C" void GOW1_FN(001ddb98)() { gowc::render::vif::frame_arena_swap(); }
extern "C" void GOW1_FN(001dde0c)() { gowc::render::vif::frame_arena_callbacks(); }
// frame_arena.cpp (mem/) registers these by their PS3 names
extern "C" void GOW1_FN(001dd068)() { gowc::render::gs_frame_state_packet(); }
extern "C" void GOW1_FN(001dd410)() { gowc::render::gs_frame_end_packet(); }
