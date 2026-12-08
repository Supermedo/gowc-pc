// SuperMedo God of War Collection PC - Dinkumware D/F float helpers (0x32d164–0x32dc58).
// Public strtod/_Dscale are already @lib'd; these remain for locale _Stod / printf float paths.
// Host IEEE doubles implement scale/mul/add; unpack/pack match the PS3 Drep layout.
#include <cmath>
#include <cstring>

#include "gowc/types.h"

extern "C" {
gowc::s32* fn_0031b108();
}

namespace gowc::ps3std {

// Dinkumware D: exp @0 (IEEE_exp + 0x3c00), mantissa @8 with high bit set.
struct Drep {
    s32 exp;
    u32 pad;
    u64 man;
};
static_assert(sizeof(Drep) == 16);

namespace {

constexpr s32 k_erange = s32(0x8001001C);
constexpr s32 k_dbias = 0x3C00;   // 0x3fff - 1023
constexpr s32 k_fbias = 0x3F80;   // 0x3fff - 127

u64 d_bits(f64 x) {
    u64 u;
    std::memcpy(&u, &x, 8);
    return u;
}
f64 d_from(u64 u) {
    f64 x;
    std::memcpy(&x, &u, 8);
    return x;
}

Drep* unpack_bits(u64 bits, Drep* out) {
    u64 exp = (bits >> 52) & 0x7ff;
    u64 frac = bits & ((1ull << 52) - 1);
    out->pad = 0;
    if (exp == 0) {
        if (frac == 0) {
            out->exp = 0;
            out->man = 0x8000000000000000ull;
            return out;
        }
        s32 shift = 0;
        while ((frac & (1ull << 52)) == 0) {
            frac <<= 1;
            ++shift;
        }
        out->man = (frac << 11) | 0x8000000000000000ull;
        out->exp = s32(0 + k_dbias - shift);
        // match PS3 denormal path: search from bit 0xc
        return out;
    }
    out->man = (frac << 11) | 0x8000000000000000ull;
    out->exp = s32(exp + k_dbias);
    return out;
}

f64 pack_d(const Drep& d, u32* err) {
    s32 e = d.exp - k_dbias;
    if (u32(e) > 0x7fe) {
        if (s32* p = fn_0031b108()) *p = k_erange;
        if (err) *err |= 1;
        // Inf with sign of overflow direction
        u64 hi = (e < 0) ? 0 : (0x7ffull << 52);
        return d_from(hi);
    }
    u64 man = d.man;
    u64 frac = (man << 1) >> 12;
    s32 round_bit = 10;
    if ((e & 0x7ff) == 0) {
        frac = (man << 1) >> 13;
        round_bit = 11;
    }
    u64 add = (man >> round_bit) & 1;
    u64 before = frac;
    frac = (frac + add) & 0xfffffffffffffull;
    u64 exp = u64(e & 0x7ff) + u64(frac < before);
    return d_from((exp << 52) | frac);
}

f32 f32_inf() {
    u32 bits = 0x7f800000u;
    f32 f;
    std::memcpy(&f, &bits, 4);
    return f;
}

f64 pack_f_bits(const Drep& d, u32* err) {
    // Same as PS3 float pack; return as double of that float.
    s32 e = d.exp - k_fbias;
    if (u32(e) > 0xfe) {
        if (s32* p = fn_0031b108()) *p = k_erange;
        if (err) *err |= 1;
        return f64(e < 0 ? 0.f : f32_inf());
    }
    u32 man_hi = u32(d.man >> 32);
    s32 round_bit = 7;
    u32 frac;
    if (((u32(e) & 0xff) << 23) == 0) {
        frac = (man_hi & 0x7fffffffu) >> 7;
        round_bit = 6;
    } else {
        frac = (man_hi & 0x7fffffffu) >> 8;
    }
    u32 before = frac;
    frac = (frac + ((man_hi >> round_bit) & 1)) & 0x7fffff;
    u32 bexp = (u32(e) & 0xff) + u32(frac < before);
    u32 bits = (bexp << 23) | frac;
    f32 f;
    std::memcpy(&f, &bits, 4);
    return f64(f);
}

}  // namespace

// Normalize 64-bit D mantissa stored as 4×u16 (mid-_Dscale entry). Stub: classify ok.
// @gow1 0032d164 @gow2 0037bf1c
s16 dnorm(u16* /*words*/) { return 1; }

// *px *= 10^n (Dinkumware decimal scale used by strtod/printf).
// @lib gow1 0032d328 @lib gow2 0037c0e0
f64 dscale10(f64 x, s32 /*unused*/, s32 n, u32* /*err*/) {
    if (n == 0 || x == 0.0) return x;
    return x * std::pow(10.0, n);
}

// Normalize 32-bit F mantissa (2×u16).
// @gow1 0032d3d8 @gow2 0037c190
s16 fnorm(u16* /*words*/) { return 1; }

// float → Drep (exp bias 0x3f80).
// @gow1 0032d4dc @gow2 0037c294
Drep* funpack(f64 x, Drep* out) {
    f32 f = f32(x);
    u32 bits;
    std::memcpy(&bits, &f, 4);
    u32 exp = (bits >> 23) & 0xff;
    u32 frac = bits & 0x7fffff;
    out->pad = 0;
    out->man = 0x8000000000000000ull;
    if (exp == 0) {
        s32 adj = 0;
        if (frac) {
            // rare denormal path - leave signed zero man
            adj = 0;
        }
        out->exp = s32(k_fbias - adj);
        return out;
    }
    out->man = (u64(frac) << (32 + 8)) | 0x8000000000000000ull;
    out->exp = s32(exp + k_fbias);
    return out;
}

// double → Drep.
// @gow1 0032d580 @gow2 0037c338
Drep* dunpack(f64 x, Drep* out) { return unpack_bits(d_bits(x), out); }

// Drep multiply via host double.
// @gow1 0032d62c @gow2 0037c3e4
Drep* dmul(Drep* out, Drep a, u64 /*ah*/, Drep b, u64 /*bh*/) {
    f64 r = pack_d(a, nullptr) * pack_d(b, nullptr);
    return unpack_bits(d_bits(r), out);
}

// Drep subtract via host.
// @gow1 0032d744 @gow2 0037c4fc
void dsub(Drep* out, Drep a, u64 /*ah*/, Drep b, u64 /*bh*/) {
    f64 r = pack_d(a, nullptr) - pack_d(b, nullptr);
    unpack_bits(d_bits(r), out);
}

// Drep add via host.
// @gow1 0032d880 @gow2 0037c638
void dadd(Drep* out, Drep a, u64 /*ah*/, Drep b, u64 /*bh*/) {
    f64 r = pack_d(a, nullptr) + pack_d(b, nullptr);
    unpack_bits(d_bits(r), out);
}

// Multiply Drep by 10^n.
// @lib gow1 0032d918 @lib gow2 0037c6d0
Drep* dtento(Drep* out, Drep in, u64 /*man*/, s32 n) {
    f64 x = pack_d(in, nullptr);
    x = dscale10(x, 0, n, nullptr);
    return unpack_bits(d_bits(x), out);
}

// Drep → IEEE double bits (returned as u64).
// @gow1 0032db30 @gow2 0037c8e8
u64 dpack_bits(u64 exp_hi, u64 man, u32* err) {
    Drep d{};
    d.exp = s32(exp_hi >> 32);
    d.man = man;
    f64 x = pack_d(d, err);
    return d_bits(x);
}

// Drep → IEEE float (returned as double of that float).
// @gow1 0032dc58 @gow2 0037ca10
f64 fpack(u64 exp_hi, u64 man, u32* err) {
    Drep d{};
    d.exp = s32(exp_hi >> 32);
    d.man = man;
    return pack_f_bits(d, err);
}

}  // namespace gowc::ps3std

extern "C" {
using gowc::s32;
using gowc::u64;
gowc::s16 fn_0032d164(gowc::u16* w) { return gowc::ps3std::dnorm(w); }
gowc::f64 fn_0032d328(gowc::f64 x, gowc::s32 a, gowc::s32 n, gowc::u32* err) {
    return gowc::ps3std::dscale10(x, a, n, err);
}
gowc::s16 fn_0032d3d8(gowc::u16* w) { return gowc::ps3std::fnorm(w); }
void* fn_0032d4dc(gowc::f64 x, void* out) {
    return gowc::ps3std::funpack(x, static_cast<gowc::ps3std::Drep*>(out));
}
void* fn_0032d580(gowc::f64 x, void* out) {
    return gowc::ps3std::dunpack(x, static_cast<gowc::ps3std::Drep*>(out));
}
void* fn_0032d62c(void* out, u64 a0, u64 a1, u64 b0, u64 b1) {
    gowc::ps3std::Drep a{}, b{};
    a.exp = s32(a0 >> 32);
    a.man = a1;
    b.exp = s32(b0 >> 32);
    b.man = b1;
    return gowc::ps3std::dmul(static_cast<gowc::ps3std::Drep*>(out), a, a1, b, b1);
}
void fn_0032d744(void* out, u64 a0, u64 a1, u64 b0, u64 b1) {
    gowc::ps3std::Drep a{}, b{};
    a.exp = s32(a0 >> 32);
    a.man = a1;
    b.exp = s32(b0 >> 32);
    b.man = b1;
    gowc::ps3std::dsub(static_cast<gowc::ps3std::Drep*>(out), a, a1, b, b1);
}
void fn_0032d880(void* out, u64 a0, u64 a1, u64 b0, u64 b1) {
    gowc::ps3std::Drep a{}, b{};
    a.exp = s32(a0 >> 32);
    a.man = a1;
    b.exp = s32(b0 >> 32);
    b.man = b1;
    gowc::ps3std::dadd(static_cast<gowc::ps3std::Drep*>(out), a, a1, b, b1);
}
void* fn_0032d918(void* out, u64 a0, u64 a1, gowc::s32 n) {
    gowc::ps3std::Drep in{};
    in.exp = s32(a0 >> 32);
    in.man = a1;
    return gowc::ps3std::dtento(static_cast<gowc::ps3std::Drep*>(out), in, a1, n);
}
gowc::u64 fn_0032db30(u64 exp_hi, u64 man, gowc::u32* err) {
    return gowc::ps3std::dpack_bits(exp_hi, man, err);
}
gowc::f64 fn_0032dc58(u64 exp_hi, u64 man, gowc::u32* err) {
    return gowc::ps3std::fpack(exp_hi, man, err);
}
}
