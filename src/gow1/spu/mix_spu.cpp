// SuperMedo God of War Collection PC - the sound SPU programs' mixing kernels (see mix_spu.h), checked against
// the SPU code with tools/spuemu.py.
#include "gow1/spu/mix_spu.h"

#include "gow1/spu/spu_math.h"

namespace gowc::spu::mix {

// @spu nsynth 05200 @spu lr1 04500
f32 ramp(const f32* src, f32* dst, u32 count, f32 g0, f32 dg) {
    f32 g[16];
    for (u32 k = 0; k < 16; ++k) g[k] = fma(f32(k), dg, g0);   // the lane table 0xf2b0
    const f32 d16 = 16.0f * dg;
    for (u32 b = 0; b < count / 16; ++b) {
        for (u32 k = 0; k < 16; ++k) dst[b * 16 + k] = fma(src[b * 16 + k], g[k], dst[b * 16 + k]);
        for (u32 k = 0; k < 16; ++k) g[k] = g[k] + d16;
    }
    return g[0];
}

f32 biquad_lane(Biquad4& q, u32 l, f32 x) {
    f32 t = q.b0[l] * x;
    t = fma(q.b1[l], q.x1[l], t);
    t = fma(q.b2[l], q.x2[l], t);
    t = fnms(q.a2[l], q.y2[l], t);
    const f32 y = fnms(q.a1[l], q.y1[l], t);
    q.x2[l] = q.x1[l];
    q.x1[l] = x;
    q.y2[l] = q.y1[l];
    q.y1[l] = y;
    return y;
}

// @spu nsynth 04200 @spu lr1 04200  (software-pipelined on the SPU; its 8th argument, 0 at every call, would
// scale the coefficient offsets)
void biquad4(const be<s32>* types, Biquad4& q, const f32* in, f32* out, u32 frames) {
    if (s32(types[0]) == 0 && s32(types[1]) == 0 && s32(types[2]) == 0 && s32(types[3]) == 0 && in == out) return;
    for (u32 i = 0; i < frames; ++i)
        for (u32 l = 0; l < 4; ++l) out[i * 4 + l] = biquad_lane(q, l, in[i * 4 + l]);
}

}  // namespace gowc::spu::mix
