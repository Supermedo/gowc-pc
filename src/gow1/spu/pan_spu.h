// SuperMedo God of War Collection PC - the speaker panner both sound SPU programs link (the next-synth voice
// program, "@spu nsynth", and the effects DSP, "@spu lr1"; the same code at different local-store addresses).
// It works on the PPU's Panner block (scream/next_synth.h) as the job's buffer set 5 brings it in.
#pragma once
#include "gow1/scream/effects.h"
#include "gow1/scream/next_synth.h"

namespace gowc::spu::pan {

using snd::EffectPlacement;
using snd::nsynth::Panner;

// the layout an effect or voice asks for: `extra` the speaker mask (-1 the panner's new layout), masked by
// the panner's layout unless `mode` is 0; the arcs between neighbouring speakers recomputed when it changed
void layout(Panner& p, u32 extra, u32 mode);                               // nsynth 05ec8 / lr1 0d1d8
// the source channel each speaker plays (0..count-1, -1 all of them): mode 0 every speaker -1, 1 round robin,
// 2 back and forth, 3 in groups of half the speakers; out[7] is -1
void assign(Panner& p, const EffectPlacement& pl, s32 count, be<s32>* out);   // nsynth 06060 / lr1 0d370
// the speakers' gains for a placement: 1 inside the arc [angle - spread/2, angle + spread/2], outside it
// falling as a quarter cosine over the arc to the neighbouring speaker; times `level`. out[0..6]
void gains(Panner& p, const EffectPlacement& pl, be<f32>* out, f32 level);    // nsynth 06238 / lr1 0d548

}  // namespace gowc::spu::pan
