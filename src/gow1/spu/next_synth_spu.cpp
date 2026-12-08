// SuperMedo God of War Collection PC - the sound mixer's SPU program ("next-synth", SPU ELF 0x4ac000, entry
// 0x4080 -> main 0x9158; "@spu nsynth" addresses are its local-store addresses). Decompiled from the SPU code
// with tools/spudis.py and tools/spulift.py.
//
// main (0x9158) runs one of two jobs: mode bit 2 clear is a synth batch (0x8350): up to 8 voices of one sample
// format decoded, resampled, put through their envelope and filters and mixed into the block's speaker
// outputs and fx buses; mode bit 2 set is the mix job (0x88b8): the block's outputs interleaved into the
// cellAudio block, the mix filters, the meters. The SPU processes voices 4 at a time (one per SIMD lane:
// 0x4c80/0x4b80 transpose them in and out); here each voice runs on its own, in the same order of stages.
//
// Local store is the host's memory: the job's buffers are the PS3 blocks themselves (DMA is the identity), the
// WWS stack allocator (0x6510..0x6778) is plain local arrays. The VoiceSpu block (0x300) is the program's own
// state per voice; the PPU only reads +0x10, +0x14, +0x34 and +0x104, so the rest is laid out natively below.
#include "gow1/spu/next_synth_spu.h"

#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/scream/effects.h"
#include "gow1/spu/filter_spu.h"
#include "gow1/spu/mix_spu.h"
#include "gow1/spu/pan_spu.h"
#include "gow1/spu/spu_math.h"

namespace gowc::spu::nsynth {

namespace {

#include "gow1/spu/_nsynth_tables.inc"

constexpr f32 kRate = 48000.0f;              // Q144.w3
constexpr f32 kInvRate = 1.0f / 48000.0f;    // 0x37aec33e
constexpr f32 kInvFrames = 1.0f / 256.0f;    // 0x3b800000 (the gain ramps)

// the PPU's voice record as the block's snapshot holds it (scream/nsynth_mixer.cpp VoiceState)
struct EnvStage {
    be<f32> level;            // 0x00
    be<f32> curve;            // 0x04 0 linear, else the exponential shape (e^curve)
    be<f32> rate;             // 0x08 seconds (0 = skip the stage)
    be<s32> next;             // 0x0c the stage that follows (8 = done; 7 is the release)
};
struct VoiceIn {
    be<u32> key;              // 0x00 0 ADPCM, 1 PCM16, 2 PCM32
    be<f32> pitch;            // 0x04
    u8 _08[8];
    be<u32> length;           // 0x10 samples
    be<s32> loop_sample;      // 0x14 -1 one-shot
    be<u32> length2;          // 0x18
    be<u32> start;            // 0x1c
    be<u32> loop;             // 0x20
    be<u32> size;             // 0x24
    be<u32> alloc_mode;       // 0x28
    be<u32> source_count;     // 0x2c
    u8 _30[0x50];
    be<u32> flags;            // 0x80 bit 0 key on, 1 key off, 2 hard off
    be<u32> index;            // 0x84
    u8 _88[8];
    be<f32> dry_gain[8];      // 0x90
    be<f32> fx_gain[8];       // 0xb0
    EnvStage env[8];          // 0xd0
    snd::FilterParams band[4];   // 0x150
    snd::FilterParams master;    // 0x190
    be<s32> gain_mode;        // 0x1a0 0: no gain stage (scream init_gain / set_gain_coeffs)
    be<f32> gain;             // 0x1a4 the input gain
    be<f32> gain_b;           // 0x1a8 (not read by the SPU)
    u8 _1ac[4];
    be<f32> clip[8];          // 0x1b0 hi, lo, the value above hi, the value below lo, then the cubic's
                              //       x * (c4 x + c5) * (c6 x + c7)
    u8 _1d0[0x30];
};
static_assert(sizeof(VoiceIn) == 0x200);
GOWC_OFFSET(VoiceIn, flags, 0x80);
GOWC_OFFSET(VoiceIn, dry_gain, 0x90);
GOWC_OFFSET(VoiceIn, env, 0xd0);
GOWC_OFFSET(VoiceIn, band, 0x150);
GOWC_OFFSET(VoiceIn, master, 0x190);
GOWC_OFFSET(VoiceIn, gain_mode, 0x1a0);

// one biquad section: coefficients (normalised by a0) and the direct form I history
struct Biquad {
    f32 b0, b1, b2, a1, a2;
    f32 x1, x2, y1, y2;
    s32 type;                 // the FilterParams type it was designed from (0 passes)
    u8 _28[8];
};
static_assert(sizeof(Biquad) == 0x30);

// the envelope's running state (0x190)
struct Envelope {
    s32 remaining;            // frames left in the stage
    s32 stage;
    f32 level;
    f32 mul;                  // level = level * mul + add per frame
    f32 add;
    f32 target;               // the stage's level (the curve stops there)
    s32 rising;
    u8 _1c[0x14];
};
static_assert(sizeof(Envelope) == 0x30);

// a gain ramp: the gains in use and the per-frame step to the snapshot's (0x110 dry, 0x150 fx)
struct GainRamp {
    f32 gain[8];
    f32 step[8];
};

// the VoiceSpu block (0x300): PPU-visible words at their PS3 places, the program's state around them
struct VoiceSpu {
    f32 phase;                // 0x00 the resampler's fraction
    u32 read;                 // 0x04 the next sample to decode
    u32 ended;                // 0x08 a one-shot sample ran out
    u32 drained;              // 0x0c samples fed since (the window empties after 4)
    be<s32> offset;           // 0x10 PPU: samples into the sample (PCM)
    be<u32> position;         // 0x14 PPU: the read pointer
    f32 window[4];            // 0x18 s[n-3..n] for the interpolator
    f32 hist1, hist2;         // 0x28 ADPCM predictor history
    s32 block;                // 0x30 the ADPCM block in `decoded` (-1 none)
    be<u32> _34;              // 0x34 PPU: the source-list word (streamed sources)
    u8 _38[8];
    f32 decoded[28];          // 0x40 one ADPCM block
    u8 _b0[0x50];
    bep<u8> base;             // 0x100 its own address
    be<s32> sounding;         // 0x104
    be<u32> index;            // 0x108
    u8 _10c[4];
    GainRamp dry;             // 0x110
    GainRamp fx;              // 0x150
    Envelope env;             // 0x190
    Biquad band[4];           // 0x1c0
    Biquad master;            // 0x280
    u8 _2b0[0x50];
};
static_assert(sizeof(VoiceSpu) == 0x300);
GOWC_OFFSET(VoiceSpu, position, 0x14);
GOWC_OFFSET(VoiceSpu, _34, 0x34);
GOWC_OFFSET(VoiceSpu, base, 0x100);
GOWC_OFFSET(VoiceSpu, sounding, 0x104);
GOWC_OFFSET(VoiceSpu, dry, 0x110);
GOWC_OFFSET(VoiceSpu, fx, 0x150);
GOWC_OFFSET(VoiceSpu, env, 0x190);
GOWC_OFFSET(VoiceSpu, band, 0x1c0);
GOWC_OFFSET(VoiceSpu, master, 0x280);

// the per-batch info block the stages share (sp+80 in 0x68e0)
struct Info {
    bool key_on;              // w2: the first block of the voice (gains jump, the envelope starts)
    bool key_off;             // w3: the envelope goes to its release
};

// ---------------------------------------------------------------- sources

// @spu nsynth 05300  one 16-byte ADPCM block into 28 floats (the SPU does 4 voices' blocks at once):
// header byte 0 = filter << 4 | shift, byte 1 flags, then 28 nibbles low first; no clamping
void decode_adpcm(VoiceSpu& v, const u8* src) {
    const u32 shift = src[0] & 0xf;
    const f32* k = kAdpcmFilter[src[0] >> 4];
    f32 s1 = v.hist1, s2 = v.hist2;
    for (u32 i = 0; i < 28; ++i) {
        const u32 byte = src[2 + i / 2];
        const u32 nib = (i & 1) ? byte >> 4 : byte & 0xf;
        const s32 raw = s32(s16(u16(nib << 12))) >> shift;
        const f32 s = f32(raw) * (1.0f / 32768.0f) + k[0] * s1 + k[1] * s2;
        v.decoded[i] = s;
        s2 = s1;
        s1 = s;
    }
    v.hist1 = s1;
    v.hist2 = s2;
}

// the next source sample (the fetch planners 0xcbc0/0xd558 stream the sample through DMA into the decode
// buffer; here it is read in place). The end of a looped sample goes back to its loop point.
f32 next_sample(VoiceSpu& v, const VoiceIn& in) {
    if (v.ended) {
        ++v.drained;
        return 0.0f;
    }
    const u32 key = in.key;
    const u8* data = ptr<u8>(u32(in.start));
    const u32 at = v.read;
    f32 s = 0.0f;
    if (key == 0) {
        const s32 blk = s32(at / 28);
        if (blk != v.block) {
            decode_adpcm(v, data + u32(blk) * 16);
            v.block = blk;
        }
        s = v.decoded[at % 28];
    } else if (key == 1) {
        // @spu nsynth 04600  s16 -> float
        s = f32(s16(bswap(*reinterpret_cast<const u16*>(data + at * 2)))) * (1.0f / 32768.0f);
    } else {
        // key 2: big-endian floats as they are (the format's decoder 0xc9b0 is a bare return)
        s = *reinterpret_cast<const be<f32>*>(data + at * 4);
    }
    u32 next = at + 1;
    if (next >= u32(in.length)) {
        if (s32(in.loop_sample) >= 0) {
            next = u32(s32(in.loop_sample));
        } else {
            v.ended = 1;
        }
    }
    v.read = next;
    return s;
}

// what the PPU reads back: the read pointer (whole ADPCM blocks) and the sample offset of PCM
void write_position(VoiceSpu& v, const VoiceIn& in) {
    const u32 key = in.key;
    if (key == 0) {
        v.position = u32(in.start) + (v.read / 28) * 16;
        v.offset = s32((v.read / 28) * 16);
    } else {
        const u32 bytes = v.read * (key == 1 ? 2 : 4);
        v.position = u32(in.start) + bytes;
        v.offset = s32(v.read);   // samples: the PPU (snd_stream 0x3f78f4) multiplies by the sample size
    }
}

// @spu nsynth 04800  the gaussian resampler: out[i] at phase + i * pitch from s[n-3..n] (the PS2 SPU2's
// 4-tap table), the source advanced by floor(phase + pitch * count)
void resample(VoiceSpu& v, const VoiceIn& in, f32* out, u32 count) {
    const f32 pitch = in.pitch;
    const f32 phase = v.phase;
    u32 taken = 0;
    for (u32 i = 0; i < count; ++i) {
        const f32 pos = phase + f32(i) * pitch;
        const u32 n = u32(pos);
        while (taken < n) {
            v.window[0] = v.window[1];
            v.window[1] = v.window[2];
            v.window[2] = v.window[3];
            v.window[3] = next_sample(v, in);
            ++taken;
        }
        s32 row = s32((pos - f32(n)) * 256.0f);
        if (row > 255) row = 255;
        const f32* w = kGauss[row];
        const f32 p0 = w[0] * v.window[0], p1 = w[1] * v.window[1];
        const f32 p2 = w[2] * v.window[2], p3 = w[3] * v.window[3];
        out[i] = (p1 + p3) + (p0 + p2);
    }
    const f32 end = phase + pitch * f32(count);
    const u32 total = u32(end);
    while (taken < total) {
        v.window[0] = v.window[1];
        v.window[1] = v.window[2];
        v.window[2] = v.window[3];
        v.window[3] = next_sample(v, in);
        ++taken;
    }
    v.phase = end - f32(total);
}

// ---------------------------------------------------------------- envelope

// @spu nsynth 098b8  steps the stage machine when the running stage is over (or on key-off) and sets up the
// next stage's curve: over max(16, rate * 48000) frames from the current level to the stage's, linear when
// curve is 0, else exponential (level' = level * m + a reaching the target exactly at the last frame)
void envelope_setup(Envelope& e, const VoiceIn& in, const Info& info, f32 rate) {
    s32 s = e.stage;
    if (info.key_off && s != 7) {
        e.remaining = 0;
        s = 7;
    } else {
        if (e.remaining != 0) return;
        // advance past the finished stage (and any stage of rate 0)
        do {
            if (info.key_on) e.level = in.env[s].level;
            s = in.env[s].next;
            if (s < 0 || s > 8) s = 8;
        } while (s != 8 && f32(in.env[s].rate) == 0.0f);
    }
    e.stage = s;
    if (s == 8) {
        e.mul = 1.0f;
        e.add = 0.0f;
        e.remaining = 0x400;
        e.target = e.level;
        return;
    }
    const EnvStage& st = in.env[s];
    const f32 level = st.level;
    const f32 curve = st.curve;
    f32 frames = rate * f32(st.rate);
    f32 inv;
    if (frames >= 16.0f) {
        inv = 1.0f / frames;
    } else {
        frames = 16.0f;
        inv = 1.0f / 16.0f;
    }
    if (curve == 0.0f) {
        e.mul = 1.0f;
        e.add = (level - e.level) * inv;
    } else {
        const f32 m = std::exp(curve * inv);
        const f32 whole = std::exp(curve);
        e.mul = m;
        e.add = (level - e.level * whole) * (1.0f - m) / (1.0f - whole);
    }
    e.remaining = s32(u32(frames));
    e.target = level;
    e.rising = level >= e.level;
}

// @spu nsynth 09850  the envelope over the block (0x4d80: the recursion, held at the stage's level once
// it gets there); 1 when the voice is done (stage 8)
bool envelope_apply(Envelope& e, f32* buf, u32 count) {
    f32 level = e.level;
    for (u32 i = 0; i < count; ++i) {
        level = level * e.mul + e.add;
        if (e.rising ? level > e.target : level < e.target) level = e.target;
        buf[i] *= level;
    }
    e.level = level;
    e.remaining = e.remaining > s32(count) ? e.remaining - s32(count) : 0;
    return e.stage == 8;
}

// @spu nsynth 0b540 (gain_mode 0 skips) -> 05000  the gain stage, in place over the voice's buffer: x times
// the gain, then above clip[0] clip[2], below clip[1] clip[3], else the cubic soft clip (init_gain's coefficients
// make it reach 1 at 0.642). The SPU runs 16 samples a step, the count rounded down to 16.
void gain_stage(const VoiceIn& in, f32* buf, u32 count) {
    if (s32(in.gain_mode) == 0) return;
    const f32 g = in.gain;
    const f32 hi = in.clip[0], lo = in.clip[1], above = in.clip[2], below = in.clip[3];
    const f32 c4 = in.clip[4], c5 = in.clip[5], c6 = in.clip[6], c7 = in.clip[7];
    const u32 n = count & ~15u;
    for (u32 i = 0; i < n; ++i) {
        const f32 x = buf[i] * g;
        f32 y = fma(x, c6, c7) * fma(x, c4, c5) * x;
        if (x > hi) y = above;
        if (lo > x) y = below;
        buf[i] = y;
    }
}

// ---------------------------------------------------------------- filters

// @gow1-inline 004bab58 @gow2-inline 004fd458  (0x78 zero bytes in the SPU program image that the PPU function scan listed: no code)
// @gow1-inline 004b2610  (a "function" the PPU scan found in the program image: LS 0xa590, inside 0xa118)
// @spu nsynth 0a118  a FilterParams into the section's coefficients (spu/filter_spu.cpp, the code both programs
// share)
void design(Biquad& q, const snd::FilterParams& p) {
    q.type = p.type;
    filter::Coefs c{q.b0, q.b1, q.b2, q.a1, q.a2};
    filter::design(p.type, p.a, p.b, p.c, kInvRate, c);
    q.b0 = c.b0;
    q.b1 = c.b1;
    q.b2 = c.b2;
    q.a1 = c.a1;
    q.a2 = c.a2;
}

// @spu nsynth 04200  a biquad over a buffer, in place: one lane of the SPU's 4-lane kernel (mix::biquad4, which
// runs 4 voices and is skipped when all 4 types are 0; a type-0 lane passes its input unchanged either way)
void biquad(Biquad& q, f32* buf, u32 count) {
    if (q.type == 0) return;
    for (u32 i = 0; i < count; ++i) {
        const f32 x = buf[i];
        f32 t = q.b0 * x;
        t = fma(q.b1, q.x1, t);
        t = fma(q.b2, q.x2, t);
        t = fnms(q.a2, q.y2, t);
        const f32 y = fnms(q.a1, q.y1, t);
        q.x2 = q.x1;
        q.x1 = x;
        q.y2 = q.y1;
        q.y1 = y;
        buf[i] = y;
    }
}

// ---------------------------------------------------------------- gains and mixing

// @spu nsynth 0b580 @spu lr1 087e8  the snapshot's gains: taken as they are on the voice's first block, else
// reached over the block (step = (target - gain) / 256 per frame)
void gain_setup(GainRamp& g, const be<f32>* target, const Info& info) {
    if (info.key_on) {
        for (u32 i = 0; i < 8; ++i) {
            g.gain[i] = target[i];
            g.step[i] = 0.0f;
        }
        return;
    }
    for (u32 i = 0; i < 8; ++i) g.step[i] = (f32(target[i]) - g.gain[i]) * kInvFrames;
}

// @spu nsynth 0b858 @spu lr1 08ac0  the dry gains: an EffectPlacement in the snapshot (marker 0xe4969569 at
// +0x18) is first turned into speaker gains in place (the SPU's local copy of the snapshot): the panner's
// gains times level_a, the LFE slot level_a * level_b. (A source of more than 3 channels would also get its
// speakers' channels from pan::assign at +0x40; a voice has one.)
void dry_gain_setup(GainRamp& g, const be<f32>* snap_gains, const Info& info, snd::nsynth::Panner& panner) {
    be<f32> gains[8];
    std::memcpy(gains, snap_gains, sizeof(gains));
    if (f32(gains[6]) == std::bit_cast<f32>(0xe4969569u)) {
        auto& pl = *reinterpret_cast<snd::EffectPlacement*>(gains);
        const f32 lfe = f32(pl.level_a) * f32(pl.level_b);
        pan::gains(panner, pl, gains, pl.level_a);
        gains[7] = lfe;
    }
    gain_setup(g, gains, info);
}

// @spu nsynth 0b638 (dry, into the speakers) / 0c6a8 (fx, into the buses)  channels whose gain stays 0 are
// skipped
void mix_out(GainRamp& g, const f32* src, f32* const* out, u32 count) {
    for (u32 ch = 0; ch < 8; ++ch) {
        if (out[ch] == nullptr) continue;
        if (g.gain[ch] == 0.0f && g.step[ch] == 0.0f) continue;
        g.gain[ch] = mix::ramp(src, out[ch], count, g.gain[ch], g.step[ch]);
    }
}

// the layout's planar outputs: speaker n's 256 floats follow the ones of the lower speakers in the mask
void planar_outputs(f32* base, u32 mask, f32** out) {
    f32* at = base;
    for (u32 n = 0; n < 8; ++n) {
        if (mask & (1u << n)) {
            out[n] = at;
            at += kBlockFrames;
        } else {
            out[n] = nullptr;
        }
    }
}

// @spu nsynth 068e0  one batch: per voice the key-on/off handling and the block's set-up (envelope, filters,
// gains), then the sounding voices rendered: decode and resample (the format's table 0xffe0 entry), envelope,
// the gain stage, the 4 band filters, the dry mix, the master filter, the fx mix
void render_batch(const SynthJob& job, f32* const* speakers, f32* const* buses, snd::nsynth::Panner& panner) {
    alignas(16) f32 buf[kBlockFrames];
    for (s32 k = 0; k < job.count && k < 8; ++k) {
        const auto& in = *reinterpret_cast<const VoiceIn*>(job.snap[k]);
        auto& v = *reinterpret_cast<VoiceSpu*>(job.spu[k]);
        const u32 flags = in.flags;
        Info info{};
        if (flags & 1) {
            std::memset(&v, 0, sizeof(v));
            v.base = reinterpret_cast<u8*>(&v);
            v.index = u32(in.index);
            v.sounding = 1;
            v.block = -1;
            info.key_on = true;
        }
        if (flags & 4) v.sounding = 0;
        if (s32(v.sounding) == 0) continue;
        info.key_off = (flags & 2) != 0;
        if (u32(in.key) > 2 || u32(in.source_count) != 0) {
            // streamed sources (voice_alloc_sources: the planner's 0xd204 branch) are not decompiled yet
            // (GOW1 never attaches sources)
            continue;
        }

        envelope_setup(v.env, in, info, kRate);
        for (u32 b = 0; b < 4; ++b) design(v.band[b], in.band[b]);
        design(v.master, in.master);
        dry_gain_setup(v.dry, in.dry_gain, info, panner);
        gain_setup(v.fx, in.fx_gain, info);

        resample(v, in, buf, kBlockFrames);
        write_position(v, in);
        const bool done = envelope_apply(v.env, buf, kBlockFrames);
        gain_stage(in, buf, kBlockFrames);
        for (u32 b = 0; b < 4; ++b) biquad(v.band[b], buf, kBlockFrames);
        mix_out(v.dry, buf, speakers, kBlockFrames);
        biquad(v.master, buf, kBlockFrames);
        mix_out(v.fx, buf, buses, kBlockFrames);

        if (done || (v.ended && v.drained >= 4)) v.sounding = 0;
    }
}

}  // namespace

// @spu nsynth 08350  the synth driver: the job's buffers and the block configuration (256 frames, 48 kHz),
// the outputs cleared by the block's first batch (0x79b0), the batch rendered, the VoiceSpu blocks put back
void synth_job(const SynthJob& job) {
    f32* speakers[8];
    f32* buses[8];
    planar_outputs(job.port, job.mask, speakers);
    planar_outputs(job.fx, 0xff, buses);
    if (job.mode & 1) {
        std::memset(job.port, 0, 8 * kBlockFrames * sizeof(f32));
        std::memset(job.fx, 0, 8 * kBlockFrames * sizeof(f32));
    }
    snd::nsynth::Panner panner;   // the job's copy (DMA'd in, never written back)
    std::memcpy(&panner, job.panner, sizeof(panner));
    render_batch(job, speakers, buses, panner);
}

namespace {

// @spu nsynth 07e98  planar to interleaved: cellAudio channel c takes speaker kOrder[c] (L R C LFE Ls Rs Lb
// Rb from the panner's slots 1 6 0 7 2 5 3 4); speakers outside the layout give 0 (the 2-channel path writes
// zeros there, the 4/6-channel paths are assumed to do the same)
constexpr u32 kOrder[8] = {1, 6, 0, 7, 2, 5, 3, 4};

struct MixMeters {
    be<u32> self;             // 0x00
    u8 _04[0x2c];
    be<f32> peak[8];          // 0x30
    be<f32> rms[8];           // 0x50
    be<f32> _70[8];
    be<f32> _90[8];
};
GOWC_OFFSET(MixMeters, peak, 0x30);
GOWC_OFFSET(MixMeters, rms, 0x50);

struct MixIn {
    be<u32> _00;
    be<u32> magic;
    be<u32> flags;            // 0x08 bit 0: the pre-mix pass, bit 1: it adds to the LFE as it is (else cleared first)
    u8 _0c[4];
    snd::FilterParams filters[4];   // 0x10
    snd::FilterParams master;       // 0x50
};
GOWC_OFFSET(MixIn, master, 0x50);

// one mix filter stage in MixState (+0xb0 + 0x180 * i): the 8 channels' coefficients and history, in lanes
// (0x9e30 runs the 4-lane biquad twice over it with the doubled stride)
struct MixStage {
    be<f32> a1[8], a2[8], b0[8], b1[8], b2[8];   // 0x00..0x9f
    be<f32> x2[8], x1[8], y2[8], y1[8];          // 0xa0..0x11f
    u8 _120[0x60];
};
static_assert(sizeof(MixStage) == 0x180);

// @spu nsynth 0b2a8  a FilterParams designed into {a1, a2, b0, b1 | b2}
filter::Coefs mix_design(const snd::FilterParams& p) {
    filter::Coefs c{};
    filter::design(p.type, p.a, p.b, p.c, kInvRate, c);
    return c;
}

// @spu nsynth 09e30  one stage over the 8 interleaved channels, in place (lanes whose type is 0 pass)
void mix_stage(MixStage& st, const s32* types, f32* buf, u32 frames) {
    for (u32 c = 0; c < 8; ++c) {
        if (types[c] == 0) continue;
        const f32 b0 = st.b0[c], b1 = st.b1[c], b2 = st.b2[c], a1 = st.a1[c], a2 = st.a2[c];
        f32 x1 = st.x1[c], x2 = st.x2[c], y1 = st.y1[c], y2 = st.y2[c];
        for (u32 f = 0; f < frames; ++f) {
            const f32 x = buf[f * 8 + c];
            f32 t = b0 * x;
            t = fma(b1, x1, t);
            t = fma(b2, x2, t);
            t = fnms(a2, y2, t);
            const f32 y = fnms(a1, y1, t);
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            buf[f * 8 + c] = y;
        }
        st.x1[c] = x1;
        st.x2[c] = x2;
        st.y1[c] = y1;
        st.y2[c] = y2;
    }
}

}  // namespace

// @spu nsynth 088b8  the mix job. With MixParams._08 bit 0 (GOW1's reset_mix sets 0) the speakers 0..6 are first
// summed into the LFE output, each times 1 / the panner's speaker count (0x8c48..0x8cf4, 0x9080 the clear). The
// 4 mix filters run as stages over all 8 channels, the LFE
// lane taking the master filter in each (0x9e30, designed every block by 0xb2a8); the meters (0x9308: peaks and
// sums of squares) are kept per cellAudio channel (approximated: the SPU keeps dB values; GOW1 never reads
// them).
void mix_job(const MixJob& job) {
    const auto& p = *reinterpret_cast<const MixIn*>(job.params);
    f32* speakers[8];
    planar_outputs(job.port, job.mask, speakers);
    if ((u32(p.flags) & 1) && speakers[7] != nullptr) {
        f32* lfe = speakers[7];
        if ((u32(p.flags) & 2) == 0) std::memset(lfe, 0, kBlockFrames * sizeof(f32));
        const f32 g = inv(f32(u32(job.panner->speakers)));
        for (u32 ch = 0; ch < 7; ++ch)
            if (speakers[ch] != nullptr) mix::ramp(speakers[ch], lfe, kBlockFrames, g, 0.0f);
    }
    alignas(16) f32 out[8 * kBlockFrames];
    for (u32 c = 0; c < 8; ++c) {
        const f32* src = speakers[kOrder[c]];
        for (u32 f = 0; f < kBlockFrames; ++f) out[f * 8 + c] = src ? src[f] : 0.0f;
    }
    const filter::Coefs cm = mix_design(p.master);
    for (u32 i = 0; i < 4; ++i) {
        auto& st = *reinterpret_cast<MixStage*>(job.state + 0xb0 + 0x180 * i);
        const filter::Coefs cf = mix_design(p.filters[i]);
        s32 types[8];
        for (u32 c = 0; c < 8; ++c) {
            const filter::Coefs& k = c == 3 ? cm : cf;
            types[c] = c == 3 ? s32(p.master.type) : s32(p.filters[i].type);
            st.a1[c] = k.a1;
            st.a2[c] = k.a2;
            st.b0[c] = k.b0;
            st.b1[c] = k.b1;
            st.b2[c] = k.b2;
        }
        mix_stage(st, types, out, kBlockFrames);
    }

    auto& m = *reinterpret_cast<MixMeters*>(job.state);
    for (u32 c = 0; c < 8; ++c) {
        f32 peak = 0.0f, sum = 0.0f;
        for (u32 f = 0; f < kBlockFrames; ++f) {
            const f32 s = out[f * 8 + c];
            const f32 a = std::fabs(s);
            if (a > peak) peak = a;
            sum += s * s;
        }
        m.peak[c] = peak;
        m.rms[c] = std::sqrt(sum * kInvFrames);
    }
    // the SPU's DMA puts the block into the cellAudio port as big-endian floats (main memory order); the
    // stages above work in host order, so the store swaps
    auto* dst = reinterpret_cast<be<f32>*>(job.port);
    for (u32 i = 0; i < 8 * kBlockFrames; ++i) dst[i] = out[i];
}

}  // namespace gowc::spu::nsynth
