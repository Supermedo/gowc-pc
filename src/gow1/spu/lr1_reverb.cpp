// SuperMedo God of War Collection PC - the effects DSP SPU program's reverb (see lr1_spu.h): its block set-up
// (0x9c88) and the block (0xa828). Decompiled from the SPU code with tools/spudis.py and checked against it with
// tools/spuemu.py.
#include "gow1/spu/lr1_spu.h"

#include <cstring>

#include "gow1/spu/mix_spu.h"
#include "gow1/spu/spu_math.h"

namespace gowc::spu::lr1 {

namespace {

// rodata 0xee50: the 16 feedback lines' lengths (frames), by group of 4
constexpr f32 kLineLength[16] = {601, 691, 773, 839, 919, 997, 1061, 1093,
                                 1129, 1151, 1171, 1187, 1237, 1289, 1361, 1447};
// rodata 0xee90: the taps' times as parts of drf_time (0.471, 0.591, 0.919, 0.989, a bit under the nearest floats)
constexpr u32 kTapTime[4] = {0x3ef126e9, 0x3f174bc6, 0x3f6b4395, 0x3f7d2f1a};
// the sweep's depth (frames) around each line's length
constexpr f32 kSweepDepth = 6.0f;
// the pole of the DC blockers
constexpr u32 kDcPole = 0x3f7ff972;
// the taps' mix into the output (lane signs of the 4 taps' 4-lane frame)
constexpr u32 kTapMix[4] = {0x3f6b851e, 0xbf1eb851, 0xbf1eb851, 0x3f6b851e};   // 0.92, -0.62, -0.62, 0.92

void splat(f32 v[4], f32 x) { v[0] = v[1] = v[2] = v[3] = x; }

// log2(10) as the program's inline powf works it out for the base 10 (10 = 1.25 * 2^3; s = 0.25 / 2.25,
// the atanh series in s^2)
f32 log2_10() {
    const f32 m1 = 0.25f, m2 = 2.25f;
    const f32 hi = fma(m1, fbits(0x3fb8aa3a), 3.0f);
    const f32 y = recip(m2);
    const f32 e = fnms(m2, y, fbits(0x3f800001));
    const f32 q = m1 * y;
    const f32 s = fma(e, q, q);
    const f32 z = s * s;
    const f32 p = fma(fma(z, fbits(0x3e990214), fbits(0x3eccae10)), z, fbits(0x3f2aaabf));
    const f32 r = s * fms(p, z, m1);
    return hi + fma(m1, fbits(0x32a5705f), r * fbits(0x3fb8aa3b));
}

// 2^t the program's way: n = t rounded up (toward zero for t < 0), 2^n * e^-((n - t) ln 2) (a degree 7
// polynomial); past 128 the float of 0x7fffffff, below -126 zero
f32 exp2_spu(f32 t) {
    const f32 bias = std::signbit(t) ? 0.0f : fbits(0x3f7fffff);
    const f32 tb = t + bias;
    const s32 n = std::fabs(tb) < 2147483648.0f ? s32(tb) : (tb > 0 ? 0x7fffffff : s32(0x80000000u));
    const f32 half = fbits(u32(n + 126) << 23);
    const f32 scale = half + half;
    const f32 f = (f32(n) - t) * fbits(0x3f317217);
    const f32 lo = fma(f, fma(f, fma(f, fbits(0xbe2aaa4f), fbits(0x3efffffd)), -1.0f), 1.0f);
    const f32 hi = fma(f, fma(f, fma(f, fbits(0xb9142e40), fbits(0x3aae4f6f)), fbits(0xbc08026d)), fbits(0x3d2aa0e5));
    const f32 f2 = f * f;
    f32 v = fma(f2 * f2, hi, lo) * scale;
    if (t > fbits(0x4300ffff)) v = fbits(0x7fffffff);
    if (fbits(0xc2fc0000) > t) v = 0.0f;
    return v;
}

// a feedback group's 4 lines set up for the block and their windows loaded: the lengths swept by the
// group's oscillators; the lines' delay memory follows the tap line's, each line's after the one before
void load_group(Work& r, State& s, u32 g, u32& memory, const Info& info, Ctx& ctx) {
    f32 delay[4];
    osc_step(s.osc[g], 1.0f, delay);
    for (u32 k = 0; k < 4; ++k) {
        const u32 n = g * 4 + k;
        LineDesc& q = r.lines[n];
        q.memory = memory;
        q.max_delay = kLineLength[n] + kSweepDepth;
        q.delay = delay[k];
        q.flags = (n << 24) | 2;
        line_load(q, s.lines[n], info, ctx);
        memory += u32(s.lines[n].alloc);
    }
}

}  // namespace

// @spu lr1 09c88  the block's set-up from the parameters: the taps (pre-delay and early reflections, the two
// cut so that they add up to at most 1 s) and their filters, the feedback lines' RT60 gains and filters, the
// oscillators (on the first block), the output filters. Nothing to do while the reverb is silent, except on
// the first block.
void reverb_setup(Work& r, State& s, const Info& info, Ctx& ctx) {
    snd::Lr1Params& p = r.params;
    if (ctx.first == 0 && f32(p.wet_level) == 0.0f) return;
    const f32 rate = f32(info.rate);
    f32 one[4], half[4], v[4];
    splat(one, 1.0f);
    splat(half, 0.5f);

    f32 pdl = p.pdl_time, drf = p.drf_time;
    const f32 over = (pdl + drf) - 1.0f;
    if (over > 0.0f) {
        if (!(over > pdl)) {
            pdl = pdl - over;
            p.pdl_time = pdl;
        } else {
            const f32 rest = over - pdl;
            pdl = 0.0f;
            p.pdl_time = 0.0f;
            if (rest > 0.0f) {
                const f32 cut = rest > drf ? drf : rest;
                drf = drf - cut;
                p.drf_time = drf;
            }
        }
    }

    // the taps
    f32 times[4] = {};
    u32 count = 0;
    const bool taps = pdl > 0.0f || drf > 0.0f;
    if (taps) {
        for (u32 i = 0; i < 4; ++i) times[i] = fma(drf, fbits(kTapTime[i]), pdl);
        count = 4;
    }
    taps_set(r.taps, r.delay_memory, count, info.block_time, 1.0f, times, 1);
    taps_load(r.taps, s.taps, info, ctx);
    if (taps) {
        const f32 a = f32(p.drf_abs);
        splat(v, rate * ((a * a) * 0.5f));
        filter_expand(r.tap_lp, 1, one, v, half);
        filter_design4(r.tap_lp, s.tap_lp, info.inv_rate);
        first_order_set(r.tap_dc, 1, fbits(kDcPole));
        first_order_design(r.tap_dc, s.tap_dc, info);
    }

    // the feedback lines
    if (f32(p.fbk_level) > 0.0f && f32(p.fbk_time60) > 0.0f) {
        const f32 l2 = log2_10();
        for (u32 g = 0; g < 4; ++g) {
            const f32 t60 = p.fbk_time60;
            f32 gain[4] = {};
            if (t60 > 0.0f) {
                if (!(10.0f > t60)) {
                    splat(gain, fbits(0x3f7fffff));
                } else {
                    const f32 q = div(info.inv_rate, t60);
                    for (u32 k = 0; k < 4; ++k) gain[k] = exp2_spu((q * (kLineLength[g * 4 + k] * -3.0f)) * l2);
                }
            }
            for (u32 k = 0; k < 4; ++k) s.line_gain[g * 4 + k] = gain[k];
            const f32 a = f32(p.fbk_abs);
            splat(v, rate * ((a * a) * 0.5f));
            filter_expand(r.group_lp[g], 1, one, v, half);
            filter_design4(r.group_lp[g], s.group_lp[g].q, info.inv_rate);
            first_order_set(r.group_dc[g].f, 1, fbits(kDcPole));
            first_order_design(r.group_dc[g].f, s.group_dc[g].f, info);
        }
    }

    // the oscillators: 1 Hz + 0.1 Hz per line, the 16 lines' phases a 16th of a turn apart
    if (ctx.first) {
        f32 base = 1.0f;
        for (u32 g = 0; g < 4; ++g) {
            OscDesc& d = r.osc[g];
            const f32 at = f32(g) * 0.25f;
            const f32 rates[4] = {base, base + fbits(0x3dcccccc), base + fbits(0x3e4ccccc), base + fbits(0x3e999999)};
            const f32 step[4] = {0.0f, 0.0625f, 0.125f, 0.1875f};
            for (u32 k = 0; k < 4; ++k) {
                d.depth[k] = kSweepDepth;
                d.length[k] = kLineLength[g * 4 + k];
                d.rate[k] = rates[k];
                d.phase[k] = (at + step[k]) * 360.0f;
            }
            base = base + fbits(0x3ecccccc);
            osc_init(d, s.osc[g], u32(rate * info.inv_frames), f32(info.frames) * info.inv_rate);
        }
    }

    // the output filters: a low-pass below 0.86 (of the Nyquist frequency), a high-pass from 0.0014 on
    const f32 lp = p.lp_cutoff;
    splat(v, rate * (lp * 0.5f));
    filter_expand(r.out_lp, lp > fbits(0x3f5c28f5) ? 0 : 1, one, v, half);
    filter_design4(r.out_lp, s.out_lp, info.inv_rate);
    const f32 hp = p.hp_cutoff;
    splat(v, rate * (hp * 0.5f));
    filter_expand(r.out_hp, fbits(0x3ab78034) > hp ? 0 : 2, one, v, half);
    filter_design4(r.out_hp, s.out_hp, info.inv_rate);
}

// @spu lr1 0a828  the block: the bus's input (mono) through the taps and the feedback network into the 4-lane
// output (info.out), then the output filters. Mode 0 feeds the network the filtered taps (+ into group 0,
// - into group 1; the dry input when there are no taps) and writes the input (and the slap-back, lane 3 of
// the taps) into the tap line; mode 1 feeds it the input and writes the network's group 2 and the input (and
// the slap-back) into the tap line. The network runs while it has feedback (or on the first block).
// @gow1-inline 004c4538
void reverb(Work& r, State& s, const f32* in, const Info& info, Ctx& ctx) {
    const snd::Lr1Params& p = r.params;
    const u32 frames = info.frames;
    const f32 wet = p.wet_level;
    const f32 fbk_mix = wet * f32(p.fbk_level);
    const bool fbk_on = fbk_mix > 0.0f && f32(p.fbk_time60) > 0.0f;
    const u32 bpf = info.lanes > 3 ? 16 : 4;
    if (info.out) std::memset(info.out, 0, frames * bpf);
    if (wet == 0.0f) return;
    Heap& heap = *ctx.heap;
    f32* in4 = reinterpret_cast<f32*>(alloc_high(heap, frames * 16));
    f32* mono = reinterpret_cast<f32*>(alloc_high(heap, frames * 4));
    const s32 mode = p.mode;
    f32 g[4], zero[4] = {};

    // group 0's windows first (the program starts their DMA before the taps' work)
    u32 memory = u32(r.delay_memory) + u32(s.taps.size);
    u32 loaded = 0;
    if (ctx.first || fbk_on) {
        load_group(r, s, 0, memory, info, ctx);
        loaded = 1;
    }

    const f32 drf_mix = wet * f32(p.drf_level);
    const bool no_taps = u32(s.taps.count) == 0;
    if (!no_taps) {
        f32* tmp = reinterpret_cast<f32*>(alloc_low(heap, frames * 16));
        const f32* part[4] = {};
        for (u32 i = 0; i < u32(s.taps.count); ++i) {
            part[i] = tmp + i * frames;
            taps_read(s.taps, i, tmp + i * frames, frames);
        }
        interleave4(part[0], part[1], part[2], part[3], in4, frames);
        biquad(r.tap_lp, s.tap_lp, in4, in4, frames);
        free_low(heap, frames * 16);
        if (mode == 0) {
            if (drf_mix != 0.0f) {
                for (u32 k = 0; k < 4; ++k) g[k] = fbits(kTapMix[k]) * drf_mix;
                mix4(in4, info.out, frames, g, zero);
            }
            const f32 slap = p.drf_slapback;
            const f32* block = in;
            if (slap > 0.0f) {
                f32* buf = reinterpret_cast<f32*>(alloc_low(heap, frames * 4));
                std::memmove(buf, in, frames * 4);
                mix_lane4(in4, buf, frames, 3, slap, 0.0f);
                block = buf;
                free_low(heap, frames * 4);
            }
            taps_set_block(s.taps, const_cast<f32*>(block));
            taps_store(r.taps, s.taps, frames, ctx);
        } else if (fbk_mix != 0.0f) {
            for (u32 k = 0; k < 4; ++k) g[k] = fbits(kTapMix[k]) * fbk_mix;
            mix4(in4, info.out, frames, g, zero);
        }
    }

    if (ctx.first || fbk_on) {
        f32* fdn = reinterpret_cast<f32*>(alloc_high(heap, frames * 64));
        for (u32 grp = 0; grp < 4; ++grp) {
            if (loaded < 4) {
                load_group(r, s, loaded, memory, info, ctx);
                ++loaded;
            }
            f32* x = fdn + grp * frames * 4;
            f32* tmp = reinterpret_cast<f32*>(alloc_low(heap, frames * 16));
            for (u32 k = 0; k < 4; ++k) line_read(s.lines[grp * 4 + k], tmp + k * frames, frames);
            interleave4(tmp, tmp + frames, tmp + 2 * frames, tmp + 3 * frames, x, frames);
            free_low(heap, frames * 16);
            f32 frac[4];
            for (u32 k = 0; k < 4; ++k) frac[k] = s.lines[grp * 4 + k].frac;
            first_order_set4(r.group_ap[grp].f, 3, frac);
            first_order_design(r.group_ap[grp].f, s.group_ap[grp].f, info);
            first_order_run(s.group_ap[grp].f, x, x, frames);
            first_order_run(s.group_dc[grp].f, x, x, frames);
            biquad(r.group_lp[grp], s.group_lp[grp].q, x, x, frames);
        }
        for (u32 grp = 0; grp < 4; ++grp) {
            f32* x = fdn + grp * frames * 4;
            for (u32 k = 0; k < 4; ++k) g[k] = s.line_gain[grp * 4 + k];
            scale4(x, x, frames, g, zero);
        }
        f32* const grp_ptr[4] = {fdn, fdn + frames * 4, fdn + frames * 8, fdn + frames * 12};
        hadamard16(grp_ptr, grp_ptr, frames, 1.0f);

        // the network's group 2 out (not in mode 1 with taps, whose group 2 goes into the tap line)
        if (mode == 0 || no_taps) {
            splat(g, fbk_mix);
            mix4(grp_ptr[2], info.out, frames, g, zero);
        }
        // its input: the filtered taps (mode 0, or another mode than 1 with taps) or the dry input
        if (!no_taps && mode != 1) {
            for (u32 k = 0; k < 2; ++k) {
                splat(g, k == 0 ? 1.0f : -1.0f);
                mix4(in4, grp_ptr[k], frames, g, zero);
            }
        } else {
            for (u32 k = 0; k < 2; ++k) {
                splat(g, k == 0 ? 1.0f : -1.0f);
                spread4(in, grp_ptr[k], frames, g, zero);
            }
        }
        // mode 1: the tap line takes group 2 (half its 4 lanes' sum), the input and the slap-back
        if (mode == 1) {
            mix_sum4(grp_ptr[2], mono, frames, fbk_mix * 0.5f, 0.0f);
            mix::ramp(in, mono, frames, drf_mix, 0.0f);
            const f32 slap = p.drf_slapback;
            f32* block = mono;
            if (slap > 0.0f) {
                f32* buf = reinterpret_cast<f32*>(alloc_low(heap, frames * 4));
                std::memmove(buf, mono, frames * 4);
                mix_lane4(in4, buf, frames, 3, slap, 0.0f);
                block = buf;
                free_low(heap, frames * 4);
            }
            taps_set_block(s.taps, block);
            taps_store(r.taps, s.taps, frames, ctx);
        }
        // the network back into its lines
        for (u32 grp = 0; grp < 4; ++grp) {
            f32* tmp = reinterpret_cast<f32*>(alloc_low(heap, frames * 16));
            deinterleave4(grp_ptr[grp], tmp, tmp + frames, tmp + 2 * frames, tmp + 3 * frames, frames);
            for (u32 k = 0; k < 4; ++k) line_write(s.lines[grp * 4 + k], tmp + k * frames, frames);
            for (u32 k = 0; k < 4; ++k) line_store(r.lines[grp * 4 + k], s.lines[grp * 4 + k], info, ctx);
            free_low(heap, frames * 16);
        }
        free_high(heap, frames * 64);
    }

    biquad(r.out_lp, s.out_lp, info.out, info.out, frames);
    biquad(r.out_hp, s.out_hp, info.out, info.out, frames);
    free_high(heap, frames * 4);
    free_high(heap, frames * 16);
}

}  // namespace gowc::spu::lr1
