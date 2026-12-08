// SuperMedo God of War Collection PC - decompiled GOW1: the screen fade. A fade is four colour keys (RGB and
// alpha as 0..1 floats, plus an integer per key) and three segment lengths; fade_start copies one into the
// live state (0x69e5f4) and restarts the clock, fade_update steps the clock by the frame time and writes the
// interpolated colour as PS2 values (RGB 0..255, alpha 0..128) into the fade output (0x52b264).
#include "gow1/render/screen_fade.h"
#include "gow1/render/gfx.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"
#include "gow1/core/log.h"
#include "gow1/platform/trophy.h"
#include "gow1/render/draw_context.h"
#include "gow1/sound/sound_init.h"
#include "sdk/ps3_api.h"
#include "platform/exit_trace.h"

#include <cmath>

extern "C" {
extern gowc::u8 g_0069e5f4[0x60];             // the fade in progress (FadeKeys)
extern gowc::u8 g_0052b264[0x28];             // its clock and output (FadeOutput; +0x24 is another global)
extern gowc::be<gowc::f32> g_0052b74c;        // the frame time (seconds)
void fn_0031f610(gowc::s32 code);             // _Exit (sdk/ps3std/crt_atexit.cpp)
}

namespace gowc::render {

extern u8 g_renderer_state[0x134980];   // renderer_state.cpp (0x563a78)

namespace {
FadeKeys& live_fade() { return *reinterpret_cast<FadeKeys*>(g_0069e5f4); }

// what the Fade pass draws (R+0x3450c; draw_system.cpp's fade pass reads it): the Fade.fx mode, the colour,
// the zoom of the last frame and its UV offset
struct FadePass {
    be<s32> mode;        // 0x00 0 none, 1 a colour over the last frame
    be<f32> color[4];    // 0x04
    be<f32> zoom[2];     // 0x14
    be<f32> uv[2];       // 0x1c
};
FadePass& fade_pass() { return *reinterpret_cast<FadePass*>(g_renderer_state + 0x3450c); }

// @gow1 0014f47c  no fade: mode 0, white with alpha 0 (the game stores integer 0 to the alpha), zoom 1
void fade_pass_clear() {
    FadePass& f = fade_pass();
    f.mode = 0;
    f.color[0] = 1.0f;
    f.color[1] = 1.0f;
    f.color[2] = 1.0f;
    f.color[3] = 0.0f;
    f.zoom[0] = 1.0f;
    f.zoom[1] = 1.0f;
    f.uv[0] = 0.0f;
    f.uv[1] = 0.0f;
}

// @gow1 0015038c  a colour over the screen; the zoom scaled by the current layout's safe area (the layout's
// second width/height, gfx+0x34 picking it) over its full size
void fade_pass_color(const be<f32>* rgba, f32 sx, f32 sy) {
    FadePass& f = fade_pass();
    const Gfx* g = g_gfx;
    f.mode = 1;
    for (u32 c = 0; c < 4; ++c) f.color[c] = f32(rgba[c]);
    const u32 sel = u32(g->_034);
    const be<u32>* widths = &g->layout.width;
    const be<u32>* heights = &g->layout.height;
    f.uv[0] = 0.0f;
    f.uv[1] = 0.0f;
    f.zoom[1] = f32(s32(u32(heights[sel]))) * sy / f32(s32(u32(g->layout.height)));
    f.zoom[0] = f32(s32(u32(widths[sel]))) * sx / f32(s32(u32(g->layout.width)));
}

// fctiwz: toward zero, saturating
s32 to_int(f32 v) {
    if (std::isnan(v)) return s32(0x80000000u);
    if (v >= 2147483648.0f) return 0x7fffffff;
    if (v <= -2147483648.0f) return s32(0x80000000u);
    return s32(v);
}
}  // namespace

// @gow1 001c08f8 @gow2-twin 002b52c8  the pad library closed (only the shutdown calls it; it sits in the pad unit)
void pad_end() {
    if (const s32 r = cellPadEnd()) core::log_printf("ERROR: cellPadEnd () error %d\n", r);
}

// @gow1 0014f43c @gow2-twin 00242370  the game's shutdown: pads, trophies, a last flip, sound, then _Exit(1). The fade pass
// clear inlined after it is never reached (_Exit does not return; the PS3 compiler did not know that).
void render_shutdown() {
    pad_end();
    platform::trophy_shutdown();
    draw_context_flip_and_wait(g_draw_context.get());
    sound::platform_shutdown();
    platform::exit_trace::note("game shutdown: the system asked the game to exit, _Exit(1)");   // PC diagnostics
    fn_0031f610(1);
    fade_pass_clear();
}

FadeOutput& fade_output() { return *reinterpret_cast<FadeOutput*>(g_0052b264); }

// @gow1 00171c1c
void fade_start(const FadeKeys* f) {
    FadeKeys& live = live_fade();
    for (u32 k = 0; k < 4; ++k)
        for (u32 c = 0; c < 4; ++c) live.key[k][c] = f32(f->key[k][c]);
    for (u32 s = 0; s < 3; ++s) live.length[s] = f32(f->length[s]);
    for (u32 k = 0; k < 4; ++k) live.value[k] = s32(f->value[k]);
    fade_output().state = 2u;
    fade_output().time = 0.0f;
    live.total = f32(f32(f32(f->length[0]) + f32(f->length[1])) + f32(f->length[2]));
}

// @gow1 00171d14  the key pair the clock is between (the last key once it passes them all)
void fade_update() {
    const FadeKeys& f = live_fade();
    FadeOutput& out = fade_output();
    f32 t = out.time;
    out.time = t + f32(g_0052b74c);

    s32 seg = -1;
    f32 frac = 0.0f;
    const f32 len0 = f.length[0];
    if (len0 > 0.0f && t < len0) {
        seg = 0;
        frac = t / len0;
    } else {
        t -= len0;
        const f32 len1 = f.length[1];
        if (len1 > 0.0f && t < len1) {
            seg = 1;
            frac = t / len1;
        } else {
            const f32 len2 = f.length[2];
            if (len2 > 0.0f) {
                const f32 t2 = t - len1;
                if (t2 < len2) {
                    seg = 2;
                    frac = t2 / len2;
                }
            }
        }
    }

    f32 r, g, b, a;
    s32 value;
    if (seg < 0) {
        r = f.key[3][0];
        g = f.key[3][1];
        b = f.key[3][2];
        a = f.key[3][3];
        value = f.value[3];
    } else {
        const auto& k0 = f.key[seg];
        const auto& k1 = f.key[seg + 1];
        const s32 v0 = f.value[seg];
        value = to_int(std::fmaf(frac, f32(s32(u32(f.value[seg + 1]) - u32(v0))), f32(v0)));
        r = std::fmaf(frac, f32(k1[0]) - f32(k0[0]), f32(k0[0]));
        a = std::fmaf(frac, f32(k1[3]) - f32(k0[3]), f32(k0[3]));
        b = std::fmaf(frac, f32(k1[2]) - f32(k0[2]), f32(k0[2]));
        g = std::fmaf(frac, f32(k1[1]) - f32(k0[1]), f32(k0[1]));
    }
    out.value = value;
    out.alpha = to_int(a * 128.0f);
    out.blue = to_int(b * 255.0f);
    out.red = to_int(r * 255.0f);
    out.green = to_int(g * 255.0f);
}

// (an empty function after fade_update, with no caller or table entry left)
// @gow1 00171f50
void fade_nop() {}

// @gow1 00172910
void fade_frame() {
    FadeKeys& f = live_fade();
    FadeOutput& out = fade_output();
    const f32 total = f.total;
    if (total > 0.0f) {
        f32 left = total - f32(g_0052b74c);
        out.dirty = 1u;
        if (left < 0.0f) left = 0.0f;
        f.total = left;
    } else {
        f.total = 0.0f;
        const s32 request = s16(out.request);
        if (request == s32(out.state)) {
            if (u32(out.dirty) == 0) return;
        } else {
            out.state = u32(request);
            out.dirty = 1u;
        }
    }

    const f32 t = out.time;
    out.dirty = 0u;
    if (t >= 0.0f)
        fade_update();
    else
        out.time = -1.0f;

    switch (s32(out.state)) {
    case 0:
    case 3:
        fade_pass_clear();
        break;
    case 1:
        if (s32(g_video._30) == 0x50)
            gs_frame_copy_blend(0x80);
        else
            gs_frame_copy_filtered();
        break;
    case 2: {
        // the colour over the screen, the alpha inverted (PS2 0..128 -> 1..0), the width cut by the value
        // on both sides
        const s32 w16 = s32(u32(g_video.display_w) << 4);
        const f32 scale = f32(s32(u32(w16) - (u32(s32(out.value)) << 1))) / f32(w16);
        const be<f32> rgba[4] = {f32(s32(out.red)) * 0.0078125f, f32(s32(out.green)) * 0.0078125f,
                                 f32(s32(out.blue)) * 0.0078125f,
                                 std::fmaf(f32(s32(out.alpha)), -0.0078125f, 1.0f)};
        fade_pass_color(rgba, scale, scale);
        out.dirty = 1u;
        break;
    }
    default: break;
    }
}

}  // namespace gowc::render
