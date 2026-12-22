// SuperMedo God of War Collection PC - decompiled GOW2: the screen fade's frame step (GOW1 src/gow1/render/screen_fade.cpp
// fade_frame 0x172910 / fade_update 0x171d14 / fade_pass_clear 0x14f47c / fade_pass_color 0x15038c). GOW2 keeps the fade
// keys at 0x7f0be0 with 16-bit values (+0x4c), its state, requested state and remaining time apart (0x7f0c44 / 0x7f0c48 /
// 0x7f0c4c) with a "cleared" switch (0x7f0c40), the output (clock, colour, value) at 0x56b8fc and its dirty word at
// 0x56b914; the fade pass sits at R+0x34544 (GOW1 R+0x3450c). GOW2 has no frame-copy state: state 1 is the colour
// over the screen, 0 and 2 none.
#include <cmath>
#include <climits>
#include <cstring>

#include "gow1/render/gfx.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::f32> g_007f0be0[0x10];   // the fade's four RGBA keys (0..1)
extern gowc::be<gowc::f32> g_007f0c20[3];      // the seconds from key n to key n + 1
extern gowc::be<gowc::s16> g_007f0c2c[4];      // an integer per key, interpolated too
extern gowc::be<gowc::u32> g_007f0c40;         // set: no fade drawn (the pass cleared when the output is dirty)
extern gowc::be<gowc::u32> g_007f0c44;         // the state: 1 the fade colour; 0 / 2 none
extern gowc::be<gowc::u32> g_007f0c48;         // the state to switch to once the fade time runs out
extern gowc::be<gowc::f32> g_007f0c4c;         // the fade time left
extern gowc::be<gowc::f32> g_0056b8fc;         // the fade clock (seconds since the start; < 0 stopped)
extern gowc::be<gowc::s32> g_0056b900, g_0056b904, g_0056b908;   // red, green, blue 0..255
extern gowc::be<gowc::s32> g_0056b90c;         // alpha 0..128
extern gowc::be<gowc::s32> g_0056b910;         // the value
extern gowc::be<gowc::u32> g_0056b914;         // the effect must be redrawn
extern gowc::be<gowc::f32> g_0056baec;         // the frame's step in seconds (GOW1 0x52b750)
}

namespace gowc::render {

extern u8 g_renderer_state[];   // renderer_state.cpp (0x6ba098)

namespace {

// what the Fade pass draws (R+0x34544; GOW1 R+0x3450c): the Fade.fx mode, the colour, the zoom and its UV offset
struct FadePass2 {
    be<s32> mode;        // 0x00 0 none, 1 a colour over the last frame
    be<f32> color[4];    // 0x04
    be<f32> zoom[2];     // 0x14
    be<f32> uv[2];       // 0x1c
};
FadePass2& fade_pass2() { return *reinterpret_cast<FadePass2*>(g_renderer_state + 0x34544); }

// fctiwz: toward zero, saturating
s32 to_int2(f32 v) {
    if (std::isnan(v)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v <= -2147483648.0f) return INT32_MIN;
    return s32(v);
}

}  // namespace

// @gow2 002423b0  GOW1 fade_pass_clear 0x14f47c: no fade: mode 0, white with alpha 0 (integer 0), zoom 1
void fade_pass_clear2() {
    FadePass2& f = fade_pass2();
    f.zoom[1] = 1.0f;
    f.mode = 0;
    *reinterpret_cast<be<u32>*>(&f.uv[0]) = 0;
    *reinterpret_cast<be<u32>*>(&f.color[3]) = 0;
    f.color[2] = 1.0f;
    f.color[1] = 1.0f;
    f.color[0] = 1.0f;
    *reinterpret_cast<be<u32>*>(&f.uv[1]) = 0;
    f.zoom[0] = 1.0f;
}

// @gow2 00242a20  GOW1 fade_pass_color 0x15038c: a colour over the screen; the zoom scaled by the current layout's
// safe area (gfx+0x34 picking the layout's second width / height) over its full size
void fade_pass_color2(const be<f32>* rgba, f32 sx, f32 sy) {
    FadePass2& f = fade_pass2();
    const Gfx* g = g_gfx;
    f.mode = 1;
    for (u32 c = 0; c < 4; ++c) f.color[c] = f32(rgba[c]);
    const u32 sel = u32(g->_034);
    const be<u32>* widths = &g->layout.width;
    const be<u32>* heights = &g->layout.height;
    *reinterpret_cast<be<u32>*>(&f.uv[0]) = 0;
    *reinterpret_cast<be<u32>*>(&f.uv[1]) = 0;
    f.zoom[1] = f32(s32(u32(heights[sel]))) * sy / f32(s32(u32(g->layout.height)));
    f.zoom[0] = f32(s32(u32(widths[sel]))) * sx / f32(s32(u32(g->layout.width)));
}

// @gow2 00267944  GOW1 fade_update 0x171d14: the clock stepped; the colour and value from the key pair the clock is
// between (the last key once it passes them all)
void fade_update2() {
    f32 t = g_0056b8fc;
    g_0056b8fc = t + f32(g_0056baec);
    const be<f32>* key = g_007f0be0;
    s32 seg = -1;
    f32 frac = 0.0f;
    const f32 len0 = g_007f0c20[0];
    if (len0 > 0.0f && t < len0) {
        seg = 0;
        frac = t / len0;
    } else {
        t -= len0;
        const f32 len1 = g_007f0c20[1];
        if (len1 > 0.0f && t < len1) {
            seg = 1;
            frac = t / len1;
        } else {
            const f32 len2 = g_007f0c20[2];
            if (len2 > 0.0f && t - len1 < len2) {
                seg = 2;
                frac = (t - len1) / len2;
            }
        }
    }
    f32 r, g, b, a;
    if (seg < 0) {
        g_0056b910 = s32(s16(g_007f0c2c[3]));
        r = key[12];
        g = key[13];
        b = key[14];
        a = key[15];
    } else {
        const be<f32>* k0 = key + 4 * seg;
        const be<f32>* k1 = k0 + 4;
        const s32 v0 = s16(g_007f0c2c[seg]);
        const s32 v1 = s16(g_007f0c2c[seg + 1]);
        g_0056b910 = to_int2(std::fmaf(frac, f32(v1 - v0), f32(v0)));
        r = std::fmaf(frac, f32(k1[0]) - f32(k0[0]), f32(k0[0]));
        g = std::fmaf(frac, f32(k1[1]) - f32(k0[1]), f32(k0[1]));
        b = std::fmaf(frac, f32(k1[2]) - f32(k0[2]), f32(k0[2]));
        a = std::fmaf(frac, f32(k1[3]) - f32(k0[3]), f32(k0[3]));
    }
    g_0056b90c = to_int2(a * 128.0f);
    g_0056b908 = to_int2(b * 255.0f);
    g_0056b900 = to_int2(r * 255.0f);
    g_0056b904 = to_int2(g * 255.0f);
}

// @gow2 00267e2c  GOW1 fade_frame 0x172910: once a frame: the fade time counted down (then the requested state taken),
// the fade stepped while its clock runs and the current effect drawn when it changed: state 1 the colour over the screen
// (the alpha inverted, PS2 0..128 -> 1..0, the width cut by the value on both sides; it stays dirty), 0 / 2 the pass
// cleared. With 0x7f0c40 set only the clear, when dirty.
void fade_frame2() {
    u32 state = g_007f0c44;
    if (u32(g_007f0c40) == 0) {
        bool step = true;
        if (f32(g_007f0c4c) > 0.0f) {
            f32 left = f32(g_007f0c4c) - f32(g_0056baec);
            if (left < 0.0f) left = 0.0f;
            g_007f0c4c = left;
        } else {
            g_007f0c4c = 0.0f;
            state = g_007f0c48;
            if (state == u32(g_007f0c44)) step = false;
        }
        if (step) {
            g_007f0c44 = state;
            g_0056b914 = 0;
            if (f32(g_0056b8fc) < 0.0f) g_0056b8fc = -1.0f;
            else fade_update2();
            state = g_007f0c44;
            if (state == 1) {
                const s32 w16 = s32(u32(g_video.display_w) << 4);
                const f32 scale = f32(s32(u32(w16) - (u32(s32(g_0056b910)) << 1))) / f32(w16);
                const be<f32> rgba[4] = {f32(s32(g_0056b900)) * 0.0078125f, f32(s32(g_0056b904)) * 0.0078125f,
                                         f32(s32(g_0056b908)) * 0.0078125f,
                                         std::fmaf(f32(s32(g_0056b90c)), -0.0078125f, 1.0f)};
                fade_pass_color2(rgba, scale, scale);
                g_0056b914 = state;
                return;
            }
            if (state != 2 && state != 0) return;
            fade_pass_clear2();
            return;
        }
    }
    // unchanged (or cleared): redrawn only when dirty
    if (u32(g_0056b914) == 0) return;
    g_0056b914 = 0;
    if (u32(g_007f0c40) != 0) {
        fade_pass_clear2();
        return;
    }
    state = g_007f0c44;
    g_007f0c44 = state;
    if (f32(g_0056b8fc) < 0.0f) g_0056b8fc = -1.0f;
    else fade_update2();
    state = g_007f0c44;
    if (state == 1) {
        const s32 w16 = s32(u32(g_video.display_w) << 4);
        const f32 scale = f32(s32(u32(w16) - (u32(s32(g_0056b910)) << 1))) / f32(w16);
        const be<f32> rgba[4] = {f32(s32(g_0056b900)) * 0.0078125f, f32(s32(g_0056b904)) * 0.0078125f,
                                 f32(s32(g_0056b908)) * 0.0078125f, std::fmaf(f32(s32(g_0056b90c)), -0.0078125f, 1.0f)};
        fade_pass_color2(rgba, scale, scale);
        g_0056b914 = state;
        return;
    }
    if (state != 2 && state != 0) return;
    fade_pass_clear2();
}

// @gow2 00267c0c  (GOW1 fade_start 0x171c1c) a fade started from a fade record (0x54 bytes: the keys, the lengths and
// the values, copied as they are): the colour state (1), the clock at 0, the time left the three lengths' sum
void fade_start2(const u8* rec) {
    // the PS3 copies the record over 0x7f0be0..0x7f0c33 in one memcpy (@lib gow2 0036ade0, 0x54 bytes): the keys,
    // the lengths (0x7f0c20) and the 16-bit values (0x7f0c2c). Ours are three arrays, so three copies (fix,
    // issue #107: the one 0x54 copy into the 0x40 key array aborted the Linux build, "buffer overflow detected",
    // and on Windows left the values in the wrong slots)
    std::memcpy(reinterpret_cast<u8*>(g_007f0be0), rec, 0x40);
    std::memcpy(reinterpret_cast<u8*>(g_007f0c20), rec + 0x40, 0xc);
    std::memcpy(reinterpret_cast<u8*>(g_007f0c2c), rec + 0x4c, 8);
    g_007f0c44 = 1u;
    *reinterpret_cast<be<u32>*>(&g_0056b8fc) = 0u;
    g_007f0c4c = f32(f32(g_007f0c20[0]) + f32(g_007f0c20[1])) + f32(g_007f0c20[2]);
}

// @gow2 00267bdc  (GOW1 fade_stop) the fade stopped: the output redrawn, no time left, the pass not cleared, the state
// taken from the requested one's upper halfword (the PS3 reads 0x7f0c48 as a halfword)
void fade_stop2() {
    g_0056b914 = 1u;
    *reinterpret_cast<be<u32>*>(&g_007f0c4c) = 0u;
    g_007f0c40 = 0u;
    g_007f0c44 = u32(s32(s16(u16(u32(g_007f0c48) >> 16))));
}

}  // namespace gowc::render

// TEMP b130: the fade pass for the camera log
extern "C" gowc::u8 b130_fade_dump(gowc::f32* out) {
    auto& f = *reinterpret_cast<gowc::be<gowc::f32>*>(gowc::render::g_renderer_state + 0x34548);
    const gowc::be<gowc::f32>* c = &f;
    for (int i = 0; i < 4; ++i) out[i] = c[i];
    out[4] = gowc::f32(gowc::s32(*reinterpret_cast<gowc::be<gowc::s32>*>(gowc::render::g_renderer_state + 0x34544)));
    return 0;
}
