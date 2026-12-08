// SuperMedo God of War Collection PC - the sound SPU programs' filter design (see filter_spu.h), decompiled from
// the effects DSP's copy (LS 0x6920..0x7b58) and checked against it with tools/spuemu.py. The RBJ cookbook
// designs with the SPU's own sin/cos (inlined: a quadrant reduction by pi/2 and two short series), its
// divides (spu_math.h) and its square roots; the band designs call the runtime's sinh (0xdbf0, software float:
// the host's here, the same to the last bit or so).
#include "gow1/spu/filter_spu.h"

#include <bit>
#include <cmath>
#include <limits>

#include "gow1/spu/spu_math.h"

namespace gowc::spu::filter {

namespace {

// sin or cos of x reduced to [-pi/4, pi/4] by quadrant q (q = k for sin, k + 1 for cos)
f32 sin_quadrant(f32 x, s32 q) {
    const f32 x2 = x * x;
    const f32 c = fma(fma(fma(x2, fbits(0xbab24992), fbits(0x3d2aa035)), x2, fbits(0xbeffffdf)), x2, 1.0f);
    const f32 s = fma(fma(fma(x2, fbits(0xb94c8c6d), fbits(0x3c088342)), x2, fbits(0xbe2aaaa1)), x2 * x, x);
    const f32 v = (q & 1) == 0 ? s : c;
    return (q & 2) == 0 ? v : -v;
}

// @spu lr1 0dbf0 @spu nsynth 0ec10  the runtime's sinhf (Dinkumware; called with y = 1): x itself below 2^-12,
// a rational series in double below 0.549, else h - 0.25 / h with h = e^|x| / 2 (the exponential the host's;
// from 8 on h alone)
f32 sinh_rt(f32 x) {
    const bool neg = x < 0.0f;
    const f32 ax = neg ? -x : x;
    f32 r;
    if (fbits(0x39800000) > ax) {
        r = ax;
    } else if (fbits(0x3f0c9f53) > ax) {
        const f32 x2 = ax * ax;
        const f32 num = fma(ax * x2, fbits(0x3dd854ec), ax);
        const f32 den = fma(x2, fms(x2, fbits(0x3af12b62), fbits(0x3d7a00db)), 1.0f);
        r = f32(f64(num) / f64(den));
    } else if (fbits(0x41000000) > ax) {
        const f32 h = std::ldexp(f32(std::exp(f64(ax))), -1);
        r = h + div(-0.25f, h);
    } else {
        r = std::ldexp(f32(std::exp(f64(ax))), -1);
    }
    return neg ? -r : r;
}

// cflts: toward zero, saturating
s32 to_int(f32 v) {
    if (!(v == v)) return 0;
    if (v >= 2147483648.0f) return 0x7fffffff;
    if (v <= -2147483648.0f) return s32(0x80000000u);
    return s32(v);
}

// the SPU math library's logf series, inlined: x = m 2^E with m in [sqrt(1/2), sqrt(2)), z = (m - 1) / (m + 1)
// (one Newton step on the reciprocal), r = z (z^2 P(z^2) - (m - 1)); the callers add E log 2 and (m - 1) in
// their base. A zero (or denormal: the SPU reads it as zero) gives 0xffffffff, which the SPU takes as its most
// negative value (it has no NaN): -FLT_MAX here.
struct LogParts {
    f32 e;       // E
    f32 q;       // m - 1
    f32 r;       // the series
    bool zero;
};
LogParts log_parts(f32 x) {
    const u32 bits = std::bit_cast<u32>(x);
    f32 m = std::bit_cast<f32>((bits & 0x807fffffu) | 0x3f000000u);   // the mantissa, in [0.5, 1)
    s32 e = s32((bits & 0x7f800000u) >> 23) - 126;
    if (fbits(0x3f3504f3) > m) {
        m = m + m;
        e = e - 1;
    }
    const f32 p = m + 1.0f, q = m - 1.0f;
    const f32 y = recip(p);
    const f32 qy = q * y;
    const f32 z = fma(fnms(p, y, fbits(0x3f800001)), qy, qy);
    const f32 z2 = z * z;
    const f32 poly = fma(fma(z2, fbits(0x3e990214), fbits(0x3eccae10)), z2, fbits(0x3f2aaabf));
    return {f32(e), q, z * fms(poly, z2, q), (bits & 0x7f800000u) == 0};
}

// log10(x) (0x71f4: log 2 and log e as two-part constants)
f32 log10_spu(f32 x) {
    const LogParts l = log_parts(x);
    if (l.zero) return -std::numeric_limits<f32>::max();
    const f32 hi = fma(l.q, fbits(0x3ede5bd8), l.e * fbits(0x3e9a2097));
    const f32 lo = fma(l.q, fbits(0x32a93728), fma(l.e, fbits(0x33a13ef3), l.r * fbits(0x3ede5bd8)));
    return hi + lo;
}

// log2(x) as ln(x) times log2 e (0x76c0)
f32 log2_spu(f32 x) {
    const LogParts l = log_parts(x);
    if (l.zero) return -std::numeric_limits<f32>::max();
    const f32 ln = fma(l.e, fbits(0x3f317215), l.q) + fma(l.e, fbits(0x33fbe8e7), l.r);
    return ln * fbits(0x3fb8aa3c);
}

// 2^x, the library's powf for a positive base inlined (0x7578): n = ceil(x) (x + 0.99999994 truncated, for
// x >= 0), 2^n from the exponent bits, times e^-t for t = (n - x) ln 2 by a polynomial; above 128 the SPU's
// largest value, below -126 0
f32 exp2_spu(f32 x) {
    const f32 up = std::signbit(x) ? 0.0f : fbits(0x3f7fffff);
    const s32 n = to_int(x + up);
    const f32 half = std::bit_cast<f32>(u32(n + 126) << 23);
    const f32 scale = half + half;
    const f32 t = (f32(n) - x) * fbits(0x3f317217);
    const f32 t2 = t * t;
    const f32 a = fma(t, fma(t, fma(t, fbits(0xbe2aaa4f), fbits(0x3efffffd)), -1.0f), 1.0f);
    const f32 b = fma(t, fma(t, fbits(0xb9142e40), fbits(0x3aae4f6f)), fbits(0xbc08026d));
    f32 r = fma(t2 * t2, fma(t, b, fbits(0x3d2aa0e5)), a) * scale;
    if (x > fbits(0x4300ffff)) r = std::numeric_limits<f32>::max();
    if (fbits(0xc2fc0000) > x) r = 0.0f;
    return r;
}

// 20 log10(x) in [-32, 0] dB
f32 decibels(f32 x) {
    const f32 db = log10_spu(x) * 20.0f;
    if (-32.0f > db) return -32.0f;
    if (db > 0.0f) return 0.0f;
    return db;
}

// @spu lr1 071f4..077e8 @spu nsynth (the same code inlined in 0a118)  type 9: two gains in 0..1 into a band-pass
// (the type 4 design, with a kept): a sets the low edge, 80 Hz * 2^((-3 - dB) / 6) (10 Hz at 0 dB, 1 octave
// per 6 dB below -3), b the high edge, 2000 Hz * 2^((-3 - dB) / -4) (above -3 dB the divisor goes from -4 to
// -0.7); the band is their ratio in octaves (0.05..14.55), the centre the low edge times 2^(band / 2).
// (The SPU multiplies each exponent by log2 2, its powf's inlined log of the base: exactly 1.)
void design_band(f32 a, f32 b, f32& freq, f32& octaves) {
    const f32 da = decibels(a), db = decibels(b);
    const f32 lo = exp2_spu(div(-3.0f - da, da > -3.0f ? 1.0f : 6.0f)) * 80.0f;
    const f32 div_b = db > -3.0f ? -fma(db, fbits(0xbef77774), fbits(0x3f333333)) : -4.0f;
    const f32 hi = exp2_spu(div(-3.0f - db, div_b)) * 2000.0f;
    f32 band = log2_spu(div(hi, lo));
    if (band > fbits(0x4168cfdb)) band = fbits(0x4168cfdb);
    if (fbits(0x3d4ccccc) > band) band = fbits(0x3d4ccccc);
    octaves = band;
    freq = lo * exp2_spu(band * 0.5f);
}

}  // namespace

// @spu nsynth 0a118 @spu lr1 06920
void design(s32 type, f32 a, f32 b, f32 c, f32 inv_rate, Coefs& out) {
    if (type == 9) {
        design_band(a, b, b, c);
        type = 4;
    }
    f32 n = 1.0f;   // 1 / a0
    if (type == 0) {
        out = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    } else {
        // w = 2 pi f / rate in [1.92e-8, pi]
        f32 w = b * (inv_rate * fbits(kTwoPiBits));
        if (w > fbits(0x40490fb0)) w = fbits(0x40490fb0);
        const f32 kMinW = fbits(0x32a501ac);
        if (kMinW > w) w = kMinW;
        const f32 r = w * fbits(0x3f22f983);   // 2 / pi
        const s32 k = to_int(r + std::copysign(0.5f, r));
        const f32 kf = f32(k);
        const f32 x = fnms(kf, fbits(0x33a22168), fnms(kf, fbits(0x3fc90fd9), w));
        const f32 sn = sin_quadrant(x, k);
        const f32 cs = sin_quadrant(x, k + 1);
        if (type <= 3) {
            const f32 alpha = div(sn, c + c);
            if (type == 1) {
                const f32 t = 1.0f - cs;
                const f32 h = t * 0.5f;
                out = {h, t, h, cs * -2.0f, 1.0f - alpha};
                n = inv(alpha + 1.0f);
            } else if (type == 2) {
                const f32 t = -1.0f - cs;
                const f32 h = t * -0.5f;
                out = {h, t, h, cs * -2.0f, 1.0f - alpha};
                n = inv(alpha + 1.0f);
            } else if (type == 3) {
                const f32 lo = 1.0f - alpha, hi = alpha + 1.0f, m = cs * -2.0f;
                out = {lo, m, hi, m, lo};
                n = inv(hi);
            }
        } else if (type <= 6) {
            const f32 s = sn == 0.0f ? kMinW : sn;
            const f32 alpha = s * sinh_rt(div(w * (c * fbits(0x3eb17217)), s));   // ln 2 / 2
            const f32 m = cs * -2.0f;
            if (type == 4) {
                out = {alpha, 0.0f, -alpha, m, 1.0f - alpha};
                n = inv(alpha + 1.0f);
            } else if (type == 5) {
                out = {1.0f, m, 1.0f, m, 1.0f - alpha};
                n = inv(alpha + 1.0f);
            } else {
                const f32 A = sqrt(a);
                const f32 aA = A * alpha;
                const f32 ia = div(alpha, A);
                out = {aA + 1.0f, m, 1.0f - aA, m, 1.0f - ia};
                n = inv(ia + 1.0f);
            }
        } else if (type <= 8) {
            const f32 A = sqrt(a);
            const f32 ap = A + 1.0f, am = A - 1.0f;
            const f32 beta = sn * sqrt(fma(a + 1.0f, inv(c) - 1.0f, A + A));
            const f32 cap = cs * ap, cam = cs * am;
            if (type == 7) {
                const f32 p = ap - cam, q = ap + cam;
                out = {A * (beta + p), (A + A) * (am - cap), A * (p - beta), (am + cap) * -2.0f, q - beta};
                n = inv(beta + q);
            } else {
                const f32 p = ap + cam, q = ap - cam;
                const f32 d = am - cap;
                out = {A * (beta + p), (am + cap) * (A * -2.0f), A * (p - beta), d + d, q - beta};
                n = inv(beta + q);
            }
        }
    }
    out.b0 = out.b0 * n;
    out.b1 = out.b1 * n;
    out.b2 = out.b2 * n;
    out.a1 = out.a1 * n;
    out.a2 = out.a2 * n;
}

}  // namespace gowc::spu::filter
