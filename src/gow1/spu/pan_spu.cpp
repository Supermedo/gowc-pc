// SuperMedo God of War Collection PC - the sound SPU programs' speaker panner (see pan_spu.h). Decompiled from
// the effects DSP's copy (LS 0xd138..0xd820) and checked against it with tools/spuemu.py; the next-synth
// program's copy (0x5e28..0x6510) is the same code.
#include "gow1/spu/pan_spu.h"

#include "gow1/spu/spu_math.h"

#include <bit>
#include <cmath>

namespace gowc::spu::pan {

namespace {

const f32 kTwoPi = fbits(kTwoPiBits);   // 0x40c90fda

// a quarter cosine in 16 steps: {cos(k pi / 32), cos(k pi / 32) - cos((k + 1) pi / 32)}, the effects DSP's
// rodata 0xeea0 (next-synth 0xfeb0)
constexpr u32 kQuarterCos[17][2] = {
    {0x3f800000, 0x3b9dc97f}, {0x3f7ec46d, 0x3c6bebc1}, {0x3f7b14bd, 0x3cc35661}, {0x3f74fa0a, 0x3d076ad0},
    {0x3f6c835d, 0x3d2bdc6f}, {0x3f61c596, 0x3d4ea660}, {0x3f54db31, 0x3d6f72df}, {0x3f45e402, 0x3d86f87f},
    {0x3f3504f3, 0x3d94eacf}, {0x3f226798, 0x3da16e00}, {0x3f0e39d9, 0x3dac6323}, {0x3ef15ae8, 0x3db5af54},
    {0x3ec3ef14, 0x3dbd3b8f}, {0x3e94a02f, 0x3dc2f541}, {0x3e47c5bf, 0x3dc6ce4d}, {0x3dc8bd30, 0x3dc8bd30},
    {0x00000000, 0x00000000},
};

// @spu nsynth 05e28 @spu lr1 0d138  the arc from speaker `prev` to speaker `i` (+2pi when it wraps)
void arc(Panner& p, u32 i, u32 prev) {
    if (prev == 0xffffffffu) return;
    f32 d = f32(p.angle[i]) - f32(p.angle[prev]);
    if (prev > i) d = d + kTwoPi;
    const f32 inv = div(16.0f, d);
    p.arc_after[prev] = d;
    p.inv_after[prev] = inv;
    p.arc_before[i] = d;
    p.inv_before[i] = inv;
}

// [0, 16] in quarter-cosine steps, interpolated (the float -> int truncation keeps values of 2^23 and above)
f32 quarter_cos(f32 x) {
    f32 whole = x;
    if (std::fabs(x) < 8388608.0f) whole = f32(s32(x));
    const s32 k = s32(whole);
    const f32 frac = x - whole;
    return fnms(frac, fbits(kQuarterCos[k][1]), fbits(kQuarterCos[k][0]));
}

}  // namespace

// @spu nsynth 05ec8 @spu lr1 0d1d8
void layout(Panner& p, u32 extra, u32 mode) {
    u32 mask = extra == 0xffffffffu ? u32(p.new_mask) : extra;
    if (mode != 0) mask &= u32(p.new_mask);
    if (u32(p.mask) == mask) return;
    u32 count = 0, prev = 0xffffffffu, first = 0xffffffffu;
    for (u32 i = 0; i < 7; ++i) {
        if (!(mask & (1u << i))) {
            p.arc_after[i] = 0.0f;
            p.arc_before[i] = 0.0f;
            p.inv_after[i] = 0.0f;
            p.inv_before[i] = 0.0f;
            continue;
        }
        ++count;
        arc(p, i, prev);
        if (first == 0xffffffffu) first = i;
        prev = i;
    }
    if (count > 1) arc(p, first, prev);
    p.speakers = count;
    p.outputs = (mask & 0x80u) ? count + 1 : count;   // the LFE (the SPU tests the low byte only)
    p.mask = mask;
}

// @spu nsynth 06060 @spu lr1 0d370
void assign(Panner& p, const EffectPlacement& pl, s32 count, be<s32>* out) {
    layout(p, u32(s32(pl.extra)), u32(s32(pl.mode)));
    out[7] = -1;
    const s32 outputs = s32(u32(p.outputs));
    const s32 half = (outputs & 1) ? (outputs >> 1) + 1 : outputs >> 1;
    const bool groups = s32(pl.mode) == 3;
    const s32 group = groups ? half : 0;
    s32 step = groups ? 0 : 1;   // mode 2: the direction; mode 3: the place in the group
    s32 ch = -1;
    for (u32 i = 0; i < 7; ++i) {
        out[i] = -1;
        if (!(u32(p.mask) & (1u << i))) continue;
        const s32 mode = pl.mode;
        if (mode == 2) {
            // back and forth over 0..count-1, never twice in a row
            const s32 before = ch;
            do {
                const s32 next = ch + step;
                if (next >= count || next < 0) {
                    step = -step;
                } else {
                    ch = next;
                }
            } while (ch == before);
        } else if (mode == 3) {
            const s32 at = step + 1;
            if (group > at) {
                step = at;
            } else {
                ++ch;
                step = 0;
            }
        } else if (mode == 1) {
            ++ch;
            if (count <= ch) ch = 0;
        }
        out[i] = ch;
    }
}

// @spu nsynth 06238 @spu lr1 0d548
void gains(Panner& p, const EffectPlacement& pl, be<f32>* out, f32 level) {
    const f32 angle = pl.angle, spread = pl.spread;
    const f32 hi = fma(spread, 0.5f, angle);
    const f32 lo = fma(spread, -0.5f, angle);
    layout(p, u32(s32(pl.extra)), u32(s32(pl.mode)));
    const u32 speakers = p.speakers;
    const u32 mask = p.mask;
    for (u32 i = 0; i < 7; ++i) {
        out[i] = 0.0f;
        if (!(mask & (1u << i))) continue;
        f32 g = 1.0f;
        if (speakers > 1) {
            const f32 a = p.angle[i];
            f32 to_hi = hi - a, from_lo = a - lo;
            if (0.0f > to_hi) to_hi = to_hi + kTwoPi;
            if (0.0f > from_lo) from_lo = from_lo + kTwoPi;
            if (to_hi > kTwoPi) to_hi = to_hi - kTwoPi;
            if (from_lo > kTwoPi) from_lo = from_lo - kTwoPi;
            if ((from_lo + to_hi) - 1e-6f > spread) {
                // outside the arc: the nearer edge over the arc to the neighbour on that side
                f32 x_lo = (kTwoPi - from_lo) * f32(p.inv_after[i]);
                f32 x_hi = (kTwoPi - to_hi) * f32(p.inv_before[i]);
                if (x_lo > 16.0f) x_lo = 16.0f;
                if (x_hi > 16.0f) x_hi = 16.0f;
                const f32 g_lo = quarter_cos(x_lo), g_hi = quarter_cos(x_hi);
                g = g_lo > g_hi ? g_lo : g_hi;
            }
        }
        out[i] = g * level;
    }
}

}  // namespace gowc::spu::pan
