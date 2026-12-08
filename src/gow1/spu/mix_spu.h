// SuperMedo God of War Collection PC - the mixing kernels both sound SPU programs link (next-synth "@spu
// nsynth", effects DSP "@spu lr1"). Buffers are local-store floats (native here); block lengths are
// multiples of 16 frames.
#pragma once
#include "gowc/types.h"

namespace gowc::spu::mix {

// dst[i] += src[i] * gain, the gain starting at g0 and moving by dg per frame (kept per lane of 16 and
// stepped by 16 * dg every 16 frames, as the SPU does); returns the gain of the frame after the block
f32 ramp(const f32* src, f32* dst, u32 count, f32 g0, f32 dg);   // nsynth 05200 / lr1 04500

// a biquad section for 4 lanes (0x90): the coefficients (normalised by a0) and the direct form I history
struct Biquad4 {
    f32 a1[4], a2[4];         // 0x00 0x10
    f32 b0[4], b1[4], b2[4];  // 0x20 0x30 0x40
    f32 x2[4], x1[4];         // 0x50 0x60
    f32 y2[4], y1[4];         // 0x70 0x80
};
static_assert(sizeof(Biquad4) == 0x90);

// the 4-lane biquad over `frames` frames of 4 interleaved lanes, y = b0 x + b1 x1 + b2 x2 - a2 y2 - a1 y1
// (fused in that order); skipped when all 4 lanes' filter types are 0 and it runs in place
void biquad4(const be<s32>* types, Biquad4& q, const f32* in, f32* out, u32 frames);   // nsynth 04200 / lr1 04200
// one lane of it (what a voice gets on its lane)
f32 biquad_lane(Biquad4& q, u32 lane, f32 x);

}  // namespace gowc::spu::mix
