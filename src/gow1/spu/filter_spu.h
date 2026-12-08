// SuperMedo God of War Collection PC - the filter design both sound SPU programs link (next-synth 0xa118,
// effects DSP 0x6920; the same code): a FilterParams (type, a, b, c) into biquad coefficients normalised by a0.
#pragma once
#include "gowc/types.h"

namespace gowc::spu::filter {

struct Coefs {
    f32 b0, b1, b2, a1, a2;
};

// type 0 passes, 1 low-pass, 2 high-pass, 3 all-pass (c = Q), 4 band-pass, 5 notch, 6 peaking (c = bandwidth in
// octaves), 7 low shelf, 8 high shelf (c = slope), 9 a band-pass between two edges set by the gains a and b
// (0..1); a the linear gain (A = sqrt(a)), b the frequency in Hz, inv_rate 1 / the sample rate. Another type leaves `out` as it is.
void design(s32 type, f32 a, f32 b, f32 c, f32 inv_rate, Coefs& out);   // nsynth 0a118 / lr1 06920

}  // namespace gowc::spu::filter
