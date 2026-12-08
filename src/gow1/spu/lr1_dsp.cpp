// SuperMedo God of War Collection PC - the effects DSP SPU program's kernels (see lr1_spu.h): the 4-lane
// mixes, the Hadamard transform, the first-order sections, the delay sweep oscillators and the filter
// blocks. Decompiled from the SPU code with tools/spudis.py and checked against it with tools/spuemu.py.
// Buffers of "4-lane" frames hold the 4 lanes of a frame interleaved (16 bytes a frame).
#include "gow1/spu/lr1_spu.h"

#include <cmath>

#include "gow1/spu/filter_spu.h"
#include "gow1/spu/mix_spu.h"
#include "gow1/spu/spu_math.h"

namespace gowc::spu::lr1 {

namespace {

// cflts x, 0: truncated toward zero, saturated
s32 to_int(f32 x) {
    if (std::fabs(x) < 2147483648.0f) return s32(x);
    return x > 0.0f ? 0x7fffffff : s32(0x80000000u);
}

// the gains of a 4-lane mix: lane k of frame 4b + j uses g[k] + j * dg[k] (g, g + dg, then + dg twice),
// every 4 frames stepped by 4 dg
struct Ramp4 {
    f32 g[4][4];   // [frame of 4][lane]
    f32 d4[4];
    Ramp4(const f32 g0[4], const f32 dg[4]) {
        for (u32 k = 0; k < 4; ++k) {
            g[0][k] = g0[k];
            g[1][k] = g0[k] + dg[k];
            g[2][k] = g[1][k] + dg[k];
            g[3][k] = g[2][k] + dg[k];
            d4[k] = dg[k] * 4.0f;
        }
    }
    void step() {
        for (u32 j = 0; j < 4; ++j)
            for (u32 k = 0; k < 4; ++k) g[j][k] = g[j][k] + d4[k];
    }
};

// sin of x (radians) the program's way: x reduced by the quadrant q = round(x * 2/pi) (pi/2 in two parts),
// the sine or cosine polynomial by q's bit 0 and negated by its bit 1. `shift` 1 gives the cosine.
f32 sin_q(f32 x, u32 shift) {
    const f32 t = x * fbits(0x3f22f983);
    const f32 half = std::copysign(0.5f, t);
    const s32 q = to_int(t + half);
    const f32 qf = f32(q);
    const f32 r = fnms(qf, fbits(0x33a22168), fnms(qf, fbits(0x3fc90fd9), x));
    const f32 z = r * r;
    const f32 c = fma(fma(fma(z, fbits(0xbab24992), fbits(0x3d2aa035)), z, fbits(0xbeffffdf)), z, 1.0f);
    const f32 s = fma(fma(fma(z, fbits(0xb94c8c6d), fbits(0x3c088342)), z, fbits(0xbe2aaaa1)), z * r, r);
    const u32 k = (u32(q) & 3) + shift;
    const f32 v = (k & 1) ? c : s;
    return (k & 2) ? -v : v;
}

}  // namespace

// @spu lr1 04600  4 lanes interleaved into 4 planar buffers
void deinterleave4(const f32* src, f32* o0, f32* o1, f32* o2, f32* o3, u32 frames) {
    for (u32 i = 0; i < frames; ++i) {
        o0[i] = src[i * 4 + 0];
        o1[i] = src[i * 4 + 1];
        o2[i] = src[i * 4 + 2];
        o3[i] = src[i * 4 + 3];
    }
}

// @spu lr1 04700  4 planar buffers interleaved
void interleave4(const f32* i0, const f32* i1, const f32* i2, const f32* i3, f32* dst, u32 frames) {
    for (u32 i = 0; i < frames; ++i) {
        dst[i * 4 + 0] = i0[i];
        dst[i * 4 + 1] = i1[i];
        dst[i * 4 + 2] = i2[i];
        dst[i * 4 + 3] = i3[i];
    }
}

// @spu lr1 08c48  dst += g * src per lane (fused)
void mix4(const f32* src, f32* dst, u32 frames, f32 g[4], const f32 dg[4]) {
    Ramp4 r(g, dg);
    for (u32 b = 0; b < frames / 4; ++b) {
        for (u32 j = 0; j < 4; ++j)
            for (u32 k = 0; k < 4; ++k) {
                const u32 i = (b * 4 + j) * 4 + k;
                dst[i] = fma(r.g[j][k], src[i], dst[i]);
            }
        r.step();
    }
    for (u32 k = 0; k < 4; ++k) g[k] = r.g[0][k];
}

// @spu lr1 08f58  dst = g * src per lane
void scale4(const f32* src, f32* dst, u32 frames, f32 g[4], const f32 dg[4]) {
    Ramp4 r(g, dg);
    for (u32 b = 0; b < frames / 4; ++b) {
        for (u32 j = 0; j < 4; ++j)
            for (u32 k = 0; k < 4; ++k) {
                const u32 i = (b * 4 + j) * 4 + k;
                dst[i] = r.g[j][k] * src[i];
            }
        r.step();
    }
    for (u32 k = 0; k < 4; ++k) g[k] = r.g[0][k];
}

// @spu lr1 094b0  dst += g * the mono src per lane (fused)
void spread4(const f32* src, f32* dst, u32 frames, f32 g[4], const f32 dg[4]) {
    Ramp4 r(g, dg);
    for (u32 b = 0; b < frames / 4; ++b) {
        for (u32 j = 0; j < 4; ++j)
            for (u32 k = 0; k < 4; ++k) {
                const u32 i = (b * 4 + j) * 4 + k;
                dst[i] = fma(r.g[j][k], src[b * 4 + j], dst[i]);
            }
        r.step();
    }
    for (u32 k = 0; k < 4; ++k) g[k] = r.g[0][k];
}

// @spu lr1 0ca40  the 16 lines of a frame (line 4b + l = lane l of buffer b) through the in-place fast
// Walsh-Hadamard transform (butterflies a + b, a - b at strides 1, 2, 4, 8; natural order), times gain / 4.
// The program also has an 8-point version (0xce90) nothing calls.
void hadamard16(const f32* const in[4], f32* const out[4], u32 frames, f32 gain) {
    const f32 g = gain * 0.25f;
    for (u32 i = 0; i < frames; ++i) {
        f32 x[16];
        for (u32 b = 0; b < 4; ++b)
            for (u32 l = 0; l < 4; ++l) x[b * 4 + l] = in[b][i * 4 + l];
        for (u32 h = 1; h < 16; h <<= 1)
            for (u32 j = 0; j < 16; ++j)
                if (!(j & h)) {
                    const f32 a = x[j], c = x[j + h];
                    x[j] = a + c;
                    x[j + h] = a - c;
                }
        for (u32 b = 0; b < 4; ++b)
            for (u32 l = 0; l < 4; ++l) out[b][i * 4 + l] = g * x[b * 4 + l];
    }
}

// @spu lr1 07ed0  one type and value for the 4 lanes: the type clamped into [0, 3], the value into [0, 1]
void first_order_set(FirstOrderDesc& d, s32 type, f32 value) {
    const f32 v[4] = {value, value, value, value};
    first_order_set4(d, type, v);
}

// @spu lr1 08020  the same with a value per lane
void first_order_set4(FirstOrderDesc& d, s32 type, const f32 value[4]) {
    s32 t = type > 3 ? 3 : type;
    if (!(t > -1)) t = 0;
    for (u32 l = 0; l < 4; ++l) {
        f32 v = value[l] > 1.0f ? 1.0f : value[l];
        if (0.0f > v) v = 0.0f;
        d.type[l] = t;
        d.value[l] = v;
    }
}

// @spu lr1 08080  the coefficients of each lane's type (y = c1 x + c2 x1 - c0 y1): 0 (0, 1, 0) passes,
// 1 (-v, (1+v)/2, -(1+v)/2) blocks DC, 2 (-v, (1+v)/2, (1+v)/2) a one-pole low-pass, 3 (a, a, 1) with
// a = (1-v)/(1+v) the all-pass of a fraction v of a frame; another type gives 0s. The section moves from its
// coefficients to these over the block: only the steps are set. Its one-lane twins 0x7d48 (set) and 0x7d98
// (design: {c0, c1, c2, d0}, {d1, d2}) have no callers; 0x7e4c inside the latter is what the PPU scan took
// for a function.
// @gow1-inline 004c144c
void first_order_design(const FirstOrderDesc& d, FirstOrder& f, const Info& info) {
    const f32 k = info.inv_frames;
    for (u32 l = 0; l < 4; ++l) {
        const f32 v = d.value[l];
        f32 c0 = 0.0f, c1 = 0.0f, c2 = 0.0f;
        switch (u32(s32(d.type[l]))) {
        case 0: c1 = 1.0f; break;
        case 1:
            c0 = -v;
            c1 = (v + 1.0f) * 0.5f;
            c2 = -c1;
            break;
        case 2:
            c0 = -v;
            c1 = (v + 1.0f) * 0.5f;
            c2 = c1;
            break;
        case 3: c0 = c1 = div(1.0f - v, v + 1.0f); c2 = 1.0f; break;
        default: break;
        }
        f.d0[l] = (c0 - f32(f.c0[l])) * k;
        f.d1[l] = (c1 - f32(f.c1[l])) * k;
        f.d2[l] = (c2 - f32(f.c2[l])) * k;
    }
}

// @spu lr1 07f40  the section over 4-lane frames, the coefficients stepped per frame
void first_order_run(FirstOrder& f, const f32* in, f32* out, u32 frames) {
    for (u32 l = 0; l < 4; ++l) {
        f32 c0 = f.c0[l], c1 = f.c1[l], c2 = f.c2[l];
        const f32 d0 = f.d0[l], d1 = f.d1[l], d2 = f.d2[l];
        f32 x1 = f.x1[l], y1 = f.y1[l];
        for (u32 i = 0; i < frames; ++i) {
            const f32 x = in[i * 4 + l];
            const f32 t = c2 * x1;
            c2 = c2 + d2;
            const f32 u = fma(c1, x, t);
            c1 = c1 + d1;
            const f32 y = fnms(c0, y1, u);
            c0 = c0 + d0;
            out[i * 4 + l] = y;
            y1 = y;
            x1 = x;
        }
        f.c0[l] = c0;
        f.c1[l] = c1;
        f.c2[l] = c2;
        f.x1[l] = x1;
        f.y1[l] = y1;
    }
}

// @spu lr1 083c8  a group's oscillators: rate clamped into [1e-8, the blocks' Nyquist rate], w = 2 pi rate *
// the block time; y1 = sin(phase), y2 = sin(phase - w), coef 2 cos(w)
void osc_init(const OscDesc& d, OscState& o, u32 blocks_per_second, f32 block_time) {
    const f32 nyq = f32(blocks_per_second) * 0.5f;
    const f32 bw = block_time * fbits(0x40c90fda);
    for (u32 l = 0; l < 4; ++l) {
        f32 rate = d.rate[l];
        if (rate > nyq) rate = nyq;
        if (!(rate > fbits(0x32a501ac))) rate = fbits(0x32a501ac);
        const f32 w = bw * rate;
        const f32 ph = f32(d.phase[l]) * fbits(0x3c8efa34);
        o.coef[l] = sin_q(w, 1) * 2.0f;
        o.y1[l] = sin_q(ph, 0);
        o.y2[l] = sin_q(ph - w, 0);
        o.depth[l] = d.depth[l];
        o.length[l] = d.length[l];
    }
}

// @spu lr1 08370  the next value of each lane, clamped into [-1, 1]; out = (length + depth * y) * scale
void osc_step(OscState& o, f32 scale, f32 out[4]) {
    for (u32 l = 0; l < 4; ++l) {
        const f32 y1 = o.y1[l];
        f32 y = fms(o.coef[l], y1, o.y2[l]);
        if (y > 1.0f) y = 1.0f;
        if (-1.0f > y) y = -1.0f;
        o.y2[l] = y1;
        o.y1[l] = y;
        out[l] = fma(f32(o.depth[l]), y, f32(o.length[l])) * scale;
    }
}

// @spu lr1 067f8  a FilterBlock's 4 lanes as set_filter clamps them: the type into [0, 9], a (gain) into
// [0, 32] ([0, 1] for type 9), b (frequency) as given ([0, 1] for type 9), c into [1e-8, 32]
void filter_expand(snd::FilterBlock& f, s32 type, const f32 a[4], const f32 b[4], const f32 c[4]) {
    s32 t = type > 9 ? 9 : type;
    if (!(t > -1)) t = 0;
    const f32 amax = type == 9 ? 1.0f : 32.0f;   // by the type as given (b's clamp goes by the clamped one)
    for (u32 l = 0; l < 4; ++l) {
        f32 va = a[l] > amax ? amax : a[l];
        if (0.0f > va) va = 0.0f;
        f32 vb = b[l];
        if (t == 9) {
            if (vb > 1.0f) vb = 1.0f;
            if (0.0f > vb) vb = 0.0f;
        }
        f32 vc = c[l] > 32.0f ? 32.0f : c[l];
        if (fbits(0x32a501ac) > vc) vc = fbits(0x32a501ac);
        f.type[l] = t;
        f.a[l] = va;
        f.b[l] = vb;
        f.c[l] = vc;
    }
}

// @spu lr1 07b58  each lane designed (filter::design) into the biquad's coefficients; the history is kept.
// (A lane of an unknown type keeps the coefficients of the lane before it: the program's stack copy.)
void filter_design4(const snd::FilterBlock& f, Biquad& q, f32 inv_rate) {
    filter::Coefs c{};
    for (u32 l = 0; l < 4; ++l) {
        filter::design(f.type[l], f.a[l], f.b[l], f.c[l], inv_rate, c);
        q.b0[l] = c.b0;
        q.b1[l] = c.b1;
        q.b2[l] = c.b2;
        q.a1[l] = c.a1;
        q.a2[l] = c.a2;
    }
}

// @spu lr1 04200  (mix::biquad4 on the state block's big-endian copy)
void biquad(const snd::FilterBlock& f, Biquad& q, const f32* in, f32* out, u32 frames) {
    mix::Biquad4 n;
    const be<f32>* src = &q.a1[0];
    f32* dst = &n.a1[0];
    for (u32 i = 0; i < 0x24; ++i) dst[i] = src[i];
    mix::biquad4(f.type, n, in, out, frames);
    be<f32>* back = &q.a1[0];
    for (u32 i = 0; i < 0x24; ++i) back[i] = dst[i];
}

}  // namespace gowc::spu::lr1
