// SuperMedo God of War Collection PC - decompiled GOW2: the Fog and CameraFilter settings blended from their keys,
// and the Fog's PS2-style GS packets.
//
// Settings: the scripts give an effect keys (EffectKey: owner = a settings block, key = its group, value = its
// weight). fog_params_from_keys2 (0x42cc04, the fog's view-depth pass) and filter_tint_from_keys2 (0x42d3d0, the
// CameraFilter's apply) blend the blocks the way the Bloom's keys are blended (bloom2.cpp 0x42d15c): the keys of one
// group in order by their running share, each further group over the result by its total weight (at most 1), and a
// total below 0.9999 fades the result. The fog's block is Fog +0x40 (0x84 bytes), the filter's CameraFilter +0x40
// (0x50 bytes).
//
// Packets: GS register lists and sprite strips written at the VIF cursor (src/engine/game/view_packets.cpp has the
// shared helpers). Nothing in the PS3 build reaches these packet writers (no caller, no table); they are the PS2
// fog's left-overs and are kept as the PS3 code has them.
#include <cmath>
#include <cstring>

#include "engine/game/view_packets.h"
#include "gow1/render/vif_packet.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow2/render/effects.h"

namespace gowc::game {
void view_sky_gradient(render::View* v, const be<f32>* color, const be<f32>* key, u32 z);   // 0x239db8 (game_view_b.cpp)
}

namespace gowc::render {

s32 sky_bands2(View* view, const be<f32>* color, be<f32>* band_color, const be<f32>* key, be<f32>* band_at);   // 0x23922c

// the Fog's settings (Fog +0x40, 0x84 bytes): what its keys' owners point at
struct FogParams {
    u8 _00[0x0c];
    be<u32> level;          // 0x0c the level the material is looked up in (Fog +0x4c)
    be<f32> color[3][4];    // 0x10 the tint's three colours (Fog +0x50)
    be<f32> split[3];       // 0x40 0, 0.5, 1: the layered strip's split floats (Fog +0x80)
    be<s32> depth;          // 0x4c 0x10000 (Fog +0x8c)
    be<f32> scroll_rate[3]; // 0x50 (Fog +0x90)
    be<f32> strength;       // 0x5c 1 (Fog +0x9c)
    char material[0x18];    // 0x60 (Fog +0xa0)
    be<s32> mode;           // 0x78 the blend (Fog +0xb8)
    be<s32> light_level;    // 0x7c -1 (Fog +0xbc)
    be<s32> layered;        // 0x80 (Fog +0xc0)
};
GOWC_OFFSET(FogParams, color, 0x10);
GOWC_OFFSET(FogParams, depth, 0x4c);
GOWC_OFFSET(FogParams, material, 0x60);
GOWC_OFFSET(FogParams, layered, 0x80);
GOWC_SIZE(FogParams, 0x84);

// the CameraFilter's settings (CameraFilter +0x40, 0x50 bytes)
struct FilterTint {
    be<f32> head[4];        // 0x00 (CameraFilter +0x40..+0x4c)
    be<f32> color[3][4];    // 0x10 (the tint, CameraFilter +0x50)
    be<f32> split[3];       // 0x40 0, 0.5, 1
    be<s32> mode;           // 0x4c 0
};
GOWC_OFFSET(FilterTint, color, 0x10);
GOWC_OFFSET(FilterTint, mode, 0x4c);
GOWC_SIZE(FilterTint, 0x50);

namespace {

using game::gsp::cursor;
using game::gsp::put4;
using game::gsp::set_cursor;

inline f32 fmadd(f32 a, f32 b, f32 c) { return std::fma(a, b, c); }   // PPU fmadds: one rounding

// a register write of a GIF A+D list (value, register) at the cursor
void put_ad(u64 value, u32 reg) {
    auto* d = reinterpret_cast<be<u64>*>(cursor());
    d[0] = value;
    d[1] = u64(reg);
    set_cursor(cursor() + 4);
}

void put_float4(f32 a, f32 b, f32 c, f32 d) {
    auto* q = reinterpret_cast<be<f32>*>(cursor());
    q[0] = a;
    q[1] = b;
    q[2] = c;
    q[3] = d;
    set_cursor(cursor() + 4);
}

// SCISSOR over the whole render target ((w - 1) at bit 16, `h` - 1 at bit 48); the 64-bit subtract of the PS3 code
u64 scissor_bits(u32 w, u32 h) { return ((u64(w) - 1) << 16 & 0xffffffff0000ull) | (u64(h) - 1) << 48; }

// the default settings blocks (inlined fog_construct / camera filter parts)
void fog_params_default(FogParams* p) {
    for (auto& row : p->color)
        for (auto& c : row) c = 0.0f;
    p->split[0] = 0.0f;
    p->split[1] = 0.5f;
    p->split[2] = 1.0f;
    p->depth = 0x10000;
    p->scroll_rate[0] = 0.0f;
    p->scroll_rate[1] = 0.0f;
    p->scroll_rate[2] = 0.0f;
    p->light_level = -1;
    p->strength = 1.0f;
    p->material[0] = 0;
    p->mode = 0;
    p->layered = 0;
}
void filter_tint_default(FilterTint* p) {
    for (auto& row : p->color)
        for (auto& c : row) c = 0.0f;
    p->split[0] = 0.0f;
    p->split[1] = 0.5f;
    p->split[2] = 1.0f;
    p->mode = 0;
}

// The blend of an effect's keys into `out` (bloom2.cpp's bloom_params_from_keys2 is the Bloom's copy): 1 when two
// blocks were blended. With no keys the PS3 fades a block at address 0 (both callers pass keys).
template <class P, auto Default, auto Lerp, auto Faded>
u32 params_from_keys(P* out, EffectKey* k) {
    P a, b;
    Default(&a);
    f32 total = 0.0f;
    Default(&b);
    const P* src = nullptr;
    u32 changed = 0;
    if (k) {
        const P* acc = nullptr;
        for (;;) {
            const s32 group = k->key;
            src = nullptr;
            f32 sum = 0.0f;
            do {
                const f32 v = k->value;
                sum = sum + v;
                if (src) {
                    changed = 1;
                    Lerp(src, ptr<P>(k->owner), &a, v / sum);
                    src = &a;
                } else {
                    src = ptr<P>(k->owner);
                }
                k = k->next.get();
            } while (k && s32(k->key) == group);
            total = total + sum;
            const f32 w = sum <= 1.0f ? sum : 1.0f;
            if (acc) {
                changed = 1;
                Lerp(acc, src, &b, w);
                acc = &b;
                if (!k) {
                    src = &b;
                    break;
                }
            } else {
                if (!k) break;
                std::memcpy(&b, src, sizeof(P));   // @lib gow2 0036ade0 memcpy
                acc = &b;
            }
        }
        if (!(total <= 0.9999f)) {
            std::memcpy(out, src, sizeof(P));
            return changed;
        }
    }
    Faded(src, out, total);
    return changed;
}

}  // namespace

// ---- the Fog's settings

// @gow2 002c28e4  out = src with its three colours' alpha scaled by f (out may be src)
void fog_params_faded2(const FogParams* src, FogParams* out, f32 f) {
    std::memmove(out, src, sizeof(FogParams));   // @lib gow2 0036ade0 memcpy
    for (int i = 0; i < 3; ++i) {
        const f32 alpha = f * f32(src->color[i][3]);
        for (int j = 0; j < 3; ++j) out->color[i][j] = f32(src->color[i][j]);
        out->color[i][3] = alpha;
    }
}

// @gow2 0042c958  out = a + t (b - a) for the three colours and the split floats; layered (+0x80) is set when either is
// (as 0 / 1). When only one is layered the floats are taken from the layered one as they are, and the other one's
// first colour stands for all three of its bands (0x42c9c8 / 0x42ca64 read it at +0x10 for every band: a fog that is
// not layered has one colour; its other two are unused, often 0, and lerping toward those made the haze drop out
// the moment a layered fog's key came in)
void fog_params_lerp_colors2(const FogParams* a, const FogParams* b, FogParams* out, f32 t) {
    const u32 la = s32(a->layered) != 0 ? 1 : 0;
    const u32 lb = s32(b->layered) != 0 ? 1 : 0;
    out->layered = la == lb ? s32(lb) : 1;
    for (int i = 0; i < 3; ++i) {
        const int ia = la == lb || la != 0 ? i : 0;
        const int ib = la == lb || lb != 0 ? i : 0;
        for (int j = 0; j < 4; ++j) {
            const f32 x = a->color[ia][j];
            out->color[i][j] = fmadd(t, f32(b->color[ib][j]) - x, x);
        }
        if (la == lb) {
            const f32 x = a->split[i];
            out->split[i] = fmadd(t, f32(b->split[i]) - x, x);
        } else {
            out->split[i] = f32(la == 0 ? b->split[i] : a->split[i]);
        }
    }
}

// @gow2 002c397c  a blend of two fog settings at t. The same blend mode and a material both agree on (the same name, or
// one of them empty: then the other's) lerp everything: the colours, the depth and light level (as integers), the
// scroll rates and strength; the result gets that material and its level; 1. Otherwise the first fades out over
// [0, 0.5) and the second in over [0.5, 1]; 0.
s32 fog_params_lerp2(const FogParams* a, const FogParams* b, FogParams* out, f32 t) {
    const s32 same_name = std::strcmp(a->material, b->material);   // @lib gow2 00372984 strcmp
    const FogParams* named = nullptr;
    if (s32(a->mode) == s32(b->mode)) {
        if (same_name == 0) named = a->material[0] == 0 ? b : a;
        else if (a->material[0] == 0) named = b;
        else if (b->material[0] == 0) named = a;
    }
    if (!named) {
        if (t < 0.5f) fog_params_faded2(a, out, fmadd(t, -2.0f, 1.0f));
        else fog_params_faded2(b, out, (t + t) - 1.0f);
        return 0;
    }
    out->level = u32(named->level);
    std::memmove(out->material, named->material, std::strlen(named->material) + 1);   // @lib gow2 00372ad8 strcpy (out may be a)
    out->mode = s32(a->mode);
    fog_params_lerp_colors2(a, b, out, t);
    const s32 depth = a->depth, light = a->light_level;
    const f32 dd = f32(s32(u32(s32(b->depth)) - u32(depth)));
    const f32 dl = f32(s32(u32(s32(b->light_level)) - u32(light)));
    f32 rate[3];
    for (int i = 0; i < 3; ++i) rate[i] = fmadd(t, f32(b->scroll_rate[i]) - f32(a->scroll_rate[i]), a->scroll_rate[i]);
    const f32 strength = fmadd(t, f32(b->strength) - f32(a->strength), a->strength);
    out->scroll_rate[0] = rate[0];
    out->scroll_rate[1] = rate[1];
    out->scroll_rate[2] = rate[2];
    out->light_level = s32(u32(light) + u32(s32(t * dl)));
    out->strength = strength;
    out->depth = s32(u32(depth) + u32(s32(t * dd)));
    return 1;
}

// @gow2 0042cc04  the fog's settings (Fog +0x40) from its keys; 1 when two blocks were blended
u32 fog_params_from_keys2(FogParams* out, EffectKey* keys) {
    return params_from_keys<FogParams, fog_params_default, fog_params_lerp2, fog_params_faded2>(out, keys);
}

// ---- the CameraFilter's settings

// @gow2 002c6ffc  out's three colours = f times src's (all four channels), and src's split floats and mode; out's first
// 0x10 bytes are left as they are
void filter_tint_faded2(const FilterTint* src, FilterTint* out, f32 f) {
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 4; ++j) out->color[i][j] = f * f32(src->color[i][j]);
    out->mode = s32(src->mode);
    out->split[0] = f32(src->split[0]);
    out->split[1] = f32(src->split[1]);
    out->split[2] = f32(src->split[2]);
}

// @gow2 002c70c8  a blend of two filter settings at t. Different modes: the nearer one copied whole (a below 0.5).
// The same mode: the first twelve floats (+0x00..+0x2c: GOW2 starts at the block's head, not at the colours, so the
// third colour and the split floats keep out's values) lerped, and the mode copied.
void filter_tint_lerp2(const FilterTint* a, const FilterTint* b, FilterTint* out, f32 t) {
    if (s32(a->mode) != s32(b->mode)) {
        std::memcpy(out, t < 0.5f ? a : b, sizeof(FilterTint));   // @lib gow2 0036ade0 memcpy
        return;
    }
    const auto* fa = reinterpret_cast<const be<f32>*>(a);
    const auto* fb = reinterpret_cast<const be<f32>*>(b);
    auto* fo = reinterpret_cast<be<f32>*>(out);
    for (int i = 0; i < 12; ++i) {
        const f32 x = fa[i];
        fo[i] = fmadd(t, f32(fb[i]) - x, x);
    }
    out->mode = s32(a->mode);
}

// @gow2 0042d3d0  the CameraFilter's settings (CameraFilter +0x40) from its keys; 1 when two blocks were blended
u32 filter_tint_from_keys2(FilterTint* out, EffectKey* keys) {
    return params_from_keys<FilterTint, filter_tint_default, filter_tint_lerp2, filter_tint_faded2>(out, keys);
}

// ---- the Fog's GS packets (no caller in the PS3 build)

// @gow2 002c29b8  the ALPHA register of a blend mode (+0x78): 0 -> 0x54, 1 -> 0x58, 2 -> 0x52, others 0
u32 fog_mode_alpha2(const FogParams* p) {
    const s32 mode = p->mode;
    if (mode == 1) return 0x58;
    if (u32(mode) < 1) return 0x54;
    return mode == 2 ? 0x52 : 0;
}

// @gow2 002c2638  SCISSOR_2 back over the whole render target (one A+D write, end of packet)
void fog_scissor_reset2() {
    put4(0x8001u, 0x10000000u, 0xeu, 0u);
    put_ad(scissor_bits(g_video.render_w, g_video.render_h), 0x41);
}

// @gow2 002c2f70  a textured strip from (x0, y0) to (x1, y1) at depth z: 32-pixel (0x200) columns, each a pair of
// vertices (STQ, XYZ2) top and bottom; s runs from s[0] / s[1] (top / bottom) to s[2] / s[3] across, t likewise
// from t[]. The last pair sits at x1 (or past the columns' end, whichever is less).
void fog_strip_textured2(s32 x0, s32 y0, s32 x1, s32 y1, u32 z, const be<f32>* s, const be<f32>* t) {
    const s32 n = game::gsp::strips_of(x1 - x0);
    put4(u32(n + 1) | 0x8000u, 0x412a4000u, 0x5252u, 0u);
    const f32 cols = f32(n);
    const f32 ds_top = (f32(s[2]) - f32(s[0])) / cols, ds_bot = (f32(s[3]) - f32(s[1])) / cols;
    const f32 dt_top = (f32(t[2]) - f32(t[0])) / cols, dt_bot = (f32(t[3]) - f32(t[1])) / cols;
    f32 s_top = s[0], s_bot = s[1], t_top = t[0], t_bot = t[1];
    s32 x = x0;
    s32 end = x0;
    if (n > 0) {
        for (s32 i = 0; i < n; ++i) {
            put_float4(s_top, t_top, 1.0f, 0.0f);
            s_top = s_top + ds_top;
            t_top = t_top + dt_top;
            put4(u32(x), u32(y0), z, 0u);
            put_float4(s_bot, t_bot, 1.0f, 0.0f);
            s_bot = s_bot + ds_bot;
            t_bot = t_bot + dt_bot;
            put4(u32(x), u32(y1), z, 0u);
            x += 0x200;
        }
        end = x0 + s32(u32(n) << 9);
    }
    const s32 last = x1 > end ? end : x1;
    put_float4(s_top, t_top, 1.0f, 0.0f);
    put4(u32(last), u32(y0), z, 0u);
    put_float4(s_bot, t_bot, 1.0f, 0.0f);
    put4(u32(last), u32(y1), z, 0u);
}

// @gow2 002c2a10  the fog's gradient as a textured strip over (x0, y0)..(x1, y1) at depth z: the sky bands of
// `color` / `key` (sky_bands2) give the rows, 32-pixel columns the columns; per column and band a pair of vertices
// (RGBAQ x255 / alpha x128, STQ, XYZ2) whose s / t are lerped down the bands between the column's top and bottom
// values (s[] and t[] as fog_strip_textured2's). The first row's pairs do not draw (0xf000); the first column's
// right edge is x0 + 0x1ff (not clipped to x1).
void fog_gradient_textured2(View* view, s32 x0, s32 y0, s32 x1, s32 y1, u32 z, const be<f32>* color,
                            const be<f32>* key, const be<f32>* s, const be<f32>* t) {
    be<f32> band_color[20];   // sp+0xe8
    be<f32> band_at[5];       // sp+0xd4
    const s32 n = sky_bands2(view, color, band_color, key, band_at);
    s32 y[5];                 // sp+0xc0
    y[0] = y0;
    y[n - 1] = y1;
    for (s32 i = 1; i < n - 1; ++i) y[i] = s32(fmadd(f32(s32(u32(y[n - 1]) - u32(y[0]))), band_at[i], f32(y[0])));
    const s32 cols = game::gsp::strips_of(x1 - x0);
    put4(u32(n * cols) | 0x8000u, 0x512e4000u, 0x52521u, 0u);
    const f32 fc = f32(cols);
    const f32 dt_top = (f32(t[2]) - f32(t[0])) / fc, ds_bot = (f32(s[3]) - f32(s[1])) / fc;
    const f32 dt_bot = (f32(t[3]) - f32(t[1])) / fc, ds_top = (f32(s[2]) - f32(s[0])) / fc;
    u32 r[5], g[5], b[5], a[5];
    for (s32 i = 0; i < n; ++i) {
        const be<f32>* c = &band_color[i * 4];
        a[i] = u32(s32(f32(c[3]) * 128.0f));
        b[i] = u32(s32(f32(c[2]) * 255.0f));
        g[i] = u32(s32(f32(c[1]) * 255.0f));
        r[i] = u32(s32(f32(c[0]) * 255.0f));
    }
    if (cols <= 0) return;
    f32 s_top = s[0], s_bot = s[1], t_top = t[0], t_bot = t[1];
    s32 left = x0, right = x0 + 0x1ff;
    for (s32 col = 0;;) {
        const f32 s_top_r = s_top + ds_top, t_top_r = t_top + dt_top;
        const f32 s_bot_r = s_bot + ds_bot, t_bot_r = t_bot + dt_bot;
        put4(r[0], g[0], b[0], a[0]);
        put_float4(s_top, t_top, 1.0f, 0.0f);
        put4(u32(left), u32(y[0]), z, 0xf000u);
        put_float4(s_top_r, t_top_r, 1.0f, 0.0f);
        put4(u32(right), u32(y[0]), z, 0xf000u);
        if (n > 1) {
            const f32 ds_l = s_bot - s_top, dt_l = t_bot - t_top;
            const f32 ds_r = s_bot_r - s_top_r, dt_r = t_bot_r - t_top_r;
            for (s32 i = 1; i < n; ++i) {
                const f32 at = band_at[i];
                const f32 sl = fmadd(at, ds_l, s_top), tl = fmadd(dt_l, at, t_top);
                const f32 tr = fmadd(dt_r, at, t_top_r), sr = fmadd(ds_r, at, s_top_r);
                put4(r[i], g[i], b[i], a[i]);
                put_float4(sl, tl, 1.0f, 0.0f);
                put4(u32(left), u32(y[i]), z, 0u);
                put_float4(sr, tr, 1.0f, 0.0f);
                put4(u32(right), u32(y[i]), z, 0u);
            }
        }
        if (++col == cols) return;
        const s32 next = right + 0x200;
        left += 0x200;
        right = x1 > next ? next : x1;
        t_top = t_top_r;
        t_bot = t_bot_r;
        s_top = s_top_r;
        s_bot = s_bot_r;
    }
}

// @gow2 002c3178  the frame copied at half height into buffer `fbp` (16-bit, alpha masked): a DMA CNT with a NOP and a
// DIRECT list: FRAME_2, ZBUF_2 (no writes), TEST_2 always, XYOFFSET_2 0, SCISSOR_2 (w x 2h), ALPHA_2 0, RGBAQ grey,
// TEXA (TA1 0x80), TEXFLUSH, TEX1_2 0, TEX0_2 (the depth buffer as a texture); then 16-pixel columns of sprites
// (UV, XYZ2 pairs) over the view's rectangle, and the scissor reset
void fog_half_copy2(View* view, u32 fbp) {
    vif::begin_dma(0x10000000u);
    vif::put_word(0u);
    vif::begin_direct();
    const u32 w = g_video.render_w;
    put4(0xbu, 0x10000000u, 0xeu, 0u);
    put_ad(u64(fbp) | (u64(w >> 6) << 16 | 0x3fff02000000ull), 0x4d);   // FRAME_2: FBW w / 64, PSM 2, FBMSK 0x3fff
    put_ad(game::gsp::zbuf_masked(), 0x4f);
    put_ad(0x30000u, 0x48);
    put_ad(0u, 0x19);
    put_ad(scissor_bits(w, u32(g_video.render_h) << 1), 0x41);
    put_ad(0u, 0x43);
    put_ad(0x3f80000080808080ull, 1);
    put_ad(0x80ull << 32, 0x3b);
    put_ad(0u, 0x3f);
    put_ad(0u, 0x15);
    put_ad(u64(w >> 6) << 14 | (u64(u32(g_video.offsets[1]) << 5) | 0xeab200000ull), 7);
    const f32 w16 = f32(s32(u32(g_video.render_w) << 4));
    const s32 x0 = s32(w16 * f32(view->vp_x0));
    const s32 x1 = s32(w16 * f32(view->vp_x1));
    const s32 n = (x1 - x0 + 0xff) / 256;
    put4(u32(n), 0x418b4000u, 0x5353u, 0u);
    if (n > 0) {
        const f32 h32 = f32(s32(u32(g_video.render_h) << 5));
        const s32 y0 = s32(h32 * f32(view->vp_y0));
        const s32 y1 = s32(h32 * f32(view->vp_y1));
        s32 u = x0 + 8, x = x0 + 0x80;
        for (s32 i = 0; i < n; ++i) {
            const s32 next = x + 0x100;
            put4(u32(u), u32(y0 + 8), 0u, 0u);
            put4(u32(u + 0x78), u32(y0), 0u, 0u);
            put4(u32(x + 8), u32(y1 - 1), 0u, 0u);
            put4(u32(x + 0x80), u32(y1 - 9), 0u, 0u);
            u += 0x100;
            x = x1 > next ? next : x1;
        }
    }
    fog_scissor_reset2();
    vif::end_direct();
    vif::end_dma();
}

// @gow2 002c3700  the fog colour over the frame into buffer `fbp`: a DMA CNT with a NOP and a DIRECT list (FRAME_2 in
// the display format, ZBUF_2 without writes, TEST_2 greater-equal, ALPHA_2 `alpha`, RGBAQ the colour x255 / alpha
// x128), then a flat sprite over the frame at depth 0x80ffff, or the sky gradient of `color` by `key` when given
void fog_flat_packet2(View* view, const be<f32>* color, u32 fbp, u64 alpha, const be<f32>* key) {
    vif::begin_dma(0x10000000u);
    vif::put_word(0u);
    vif::begin_direct();
    put4(5u, 0x10000000u, 0xeu, 0u);
    put_ad(u64(fbp) | (u64(u32(g_video.render_w) >> 6) << 16 | u64(u32(g_video.fmt_18)) << 24), 0x4d);
    put_ad(game::gsp::zbuf_masked(), 0x4f);
    put_ad(0x70000u, 0x48);
    put_ad(alpha, 0x43);
    const u64 cr = u64(s64(f32(color[0]) * 255.0f));
    const u64 cg = u64(s64(f32(color[1]) * 255.0f));
    const u64 cb = u64(s64(f32(color[2]) * 255.0f));
    const u64 ca = u64(s64(f32(color[3]) * 128.0f));
    put_ad((cr & 0xffffffffull) | (cg << 8 & 0xffffffff00ull) | (cb << 16 & 0xffffffff0000ull) |
               (ca << 24 & 0xffffffff000000ull) | 0x3f80000000000000ull,
           1);
    if (key) game::view_sky_gradient(view, color, key, 0x80ffffu);
    else game::frame_flat(0x80ffffu);
    vif::end_direct();
    vif::end_dma();
}

}  // namespace gowc::render
