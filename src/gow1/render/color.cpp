// SuperMedo God of War Collection PC - decompiled GOW1: the colour helpers (see color.h). The unit is
// 0x2670b8-0x267674; rgba_to_argb 0x2670fc in the middle of it lives in texture.cpp, and the four-float
// read 0x267674 (an identical copy of 0x27220c) in core/reader.cpp.
#include <cmath>

#include "gow1/core/reader.h"
#include "gow1/core/stream.h"
#include "gow1/libm/libm.h"
#include "gow1/render/color.h"

namespace gowc::ps3std {
f64 floor_f(f64 x);   // 0x3196f4 (sdk/ps3std/math_round.cpp)
}

namespace gowc::render {

namespace {

// the smallest channel value and the largest log luminance color_pack_logluv uses (rodata; the code
// takes a value from here by address when the clamp applies)
const f32 k_logluv_clamp[2] = {1e-5f, 40.0f};   // @gow1 00479728 @gow2 004ba078

}  // namespace

// @gow1 002670b8 @gow2 001880d0
void read_color32(be<u32>* out, core::Reader* r) {
    be<u32> c;
    core::reader_read(r, &c, 4);
    *out = c;
}

// @gow1 00267110 @gow2 00188128
s32 color_is_opaque(const be<f32>* rgba) {
    return std::fabs(1.0f - f32(rgba[3])) < 0.0001f ? 1 : 0;
}

// @gow1 0026713c @gow2 00188154
be<f32>* color_from_hsv(be<f32>* out, f32 hue, f32 sat, f32 value, f32 alpha) {
    const f32 h = hue / 60.0f;
    const s32 sector = s32(h) % 6;
    // NB the fraction is taken against the sector (h mod 6), not against floor(h): a hue of 360 degrees
    // or more gives a fraction above 1, as on the PS3
    const f32 f = h - f32(sector);
    const f32 p = (1.0f - sat) * value;
    const f32 t = value * (1.0f - sat * (1.0f - f));
    if (sector == 0) {
        out[0] = value, out[1] = t, out[2] = p, out[3] = alpha;
        return out;
    }
    const f32 q = value * (1.0f - f * sat);
    switch (sector) {
    case 1: out[0] = q, out[1] = value, out[2] = p; break;
    case 2: out[0] = p, out[1] = value, out[2] = t; break;
    case 3: out[0] = p, out[1] = q, out[2] = value; break;
    case 4: out[0] = t, out[1] = p, out[2] = value; break;
    default: out[0] = value, out[1] = p, out[2] = q; break;   // 5, and the negative sectors
    }
    out[3] = alpha;
    return out;
}

// @gow1 00267260 @gow2 00188278
be<u32>* color_pack_logluv(be<u32>* out, const be<f32>* rgb) {
    const f32 r = f32(rgb[0]) > 1e-5f ? f32(rgb[0]) : k_logluv_clamp[0];
    const f32 g = f32(rgb[1]) > 1e-5f ? f32(rgb[1]) : k_logluv_clamp[0];
    const f32 b = f32(rgb[2]) > 1e-5f ? f32(rgb[2]) : k_logluv_clamp[0];
    // the u'v' denominator X + 15Y + 3Z, taken straight from the three inputs (fmadds)
    const f32 denom = std::fma(b, 3.0f, std::fma(g, 15.0f, r));

    f32 log_lum = libm::log_base(g, 0) + 16.68f;
    if (log_lum > 40.0f) log_lum = k_logluv_clamp[1];
    const f32 lum = log_lum / 40.0f;
    const f32 lum255 = lum * 255.0f;
    const f32 lum_frac = lum255 - f32(s32(lum255));

    // the chromaticities from the sRGB X and Y rows, each capped at 255 (NaN gives 255 too)
    f32 u = std::fma(b, 0.1805f, std::fma(r, 0.4124f, g * 0.3576f)) * 8.0f / denom / 255.0f * 255.0f;
    if (!(u < 255.0f)) u = 255.0f;
    f32 v = std::fma(b, 0.0722f, std::fma(r, 0.2126f, g * 0.7152f)) * 16.0f / denom / 255.0f * 255.0f;
    if (!(v < 255.0f)) v = 255.0f;

    // NB the luminance bytes are never scaled back up by 255: the top byte is the rounded fraction of
    // lum * 255 and the low byte the rounded lum less a 1/65025 step, so both come out 0 or 1
    f32 lo = lum + f32(ps3std::floor_f(lum_frac * 255.0f)) / 255.0f / -255.0f;
    lo = lo / 255.0f * 255.0f;
    if (!(lo < 255.0f)) lo = 255.0f;
    f32 hi = lum_frac / 255.0f * 255.0f;
    if (!(hi < 255.0f)) hi = 255.0f;

    const u32 hi_b = u32(s32(hi + 0.5f)) & 0xff;
    const u32 v_b = u32(s32(v + 0.5f)) & 0xff;
    const u32 u_b = u32(s32(u + 0.5f)) & 0xff;
    const u32 lo_b = u32(s32(lo + 0.5f)) & 0xff;
    *out = hi_b << 24 | u_b << 16 | v_b << 8 | lo_b;
    return out;
}

// @gow1 00267538 @gow2 00188550
bool color_differs(const be<f32>* a, const be<f32>* b) {
    const f32 eps = 1.1920929e-7f;   // 2^-23
    const bool same = std::fabs(f32(b[0]) - f32(a[0])) < eps && std::fabs(f32(b[1]) - f32(a[1])) < eps &&
                      std::fabs(f32(b[2]) - f32(a[2])) < eps && std::fabs(f32(b[3]) - f32(a[3])) < eps;
    return !same;
}

// @gow1 002675c0 @gow2 001885d8 @gow1 00272158 @gow2 001933a8
void write_color(const be<f32>* rgba, core::Stream* s) {
    for (int i = 0; i < 4; ++i) {
        const be<f32> c = rgba[i];
        core::stream_write(s, &c, 4);
    }
}

}  // namespace gowc::render
