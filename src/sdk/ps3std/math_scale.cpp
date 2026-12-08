// SuperMedo God of War Collection PC - _Dscale / _Dunscale (ldexp / frexp) + float variants.
#include <cmath>
#include <cstring>

#include "gowc/types.h"

extern "C" {
gowc::s16 fn_0031a394(gowc::f64* px);   // dtest_classify
}

namespace gowc::ps3std {

// _Dscale: *px *= 2^exp; return classify code.
// @lib gow1 0031f2a4 _Dscale @lib gow2 0036e05c _Dscale
s16 dscale(f64* px, s32 exp) {
    if (!px) return 0;
    *px = std::ldexp(*px, exp);
    return fn_0031a394(px);
}

// _Dunscale: write unbiased exp to *pexp, normalize *px into [0.5, 1).
// @lib gow1 0031f4f0 _Dunscale @lib gow2 0036e2a8 _Dunscale
s16 dunscale(s16* pexp, f64* px) {
    if (!px) return 0;
    int e = 0;
    u64 bits;
    std::memcpy(&bits, px, 8);
    u64 exp = (bits >> 52) & 0x7ff;
    u64 frac = bits & ((1ull << 52) - 1);
    if (exp == 0x7ff) {
        if (pexp) *pexp = 0;
        return frac ? 2 : 1;
    }
    if (exp == 0 && frac == 0) {
        if (pexp) *pexp = 0;
        return 0;
    }
    *px = std::frexp(*px, &e);
    if (pexp) *pexp = s16(e);
    return -1;
}

// float _Fscale
// @lib gow1 0031f624 _Fscale @lib gow2 0036e3dc _Fscale
s16 fscale(f32* px, s32 exp) {
    if (!px) return 0;
    *px = std::ldexp(*px, exp);
    // classify float
    if (std::isnan(*px)) return 2;
    if (std::isinf(*px)) return 1;
    if (*px == 0.0f) return 0;
    return -1;
}

// float frexp-ish
// @lib gow1 0031f7fc _Funscale @lib gow2 0036e5b4 _Funscale
s16 funscale(s16* pexp, f32* px) {
    if (!px) return 0;
    if (std::isnan(*px)) {
        if (pexp) *pexp = 0;
        return 2;
    }
    if (std::isinf(*px)) {
        if (pexp) *pexp = 0;
        return 1;
    }
    if (*px == 0.0f) {
        if (pexp) *pexp = 0;
        return 0;
    }
    int e = 0;
    *px = std::frexp(*px, &e);
    if (pexp) *pexp = s16(e);
    return -1;
}

}  // namespace gowc::ps3std

extern "C" {
gowc::s16 fn_0031f2a4(gowc::f64* px, gowc::s32 exp) { return gowc::ps3std::dscale(px, exp); }
gowc::s16 fn_0031f4f0(gowc::s16* pexp, gowc::f64* px) { return gowc::ps3std::dunscale(pexp, px); }
gowc::s16 fn_0031f624(gowc::f32* px, gowc::s32 exp) { return gowc::ps3std::fscale(px, exp); }
gowc::s16 fn_0031f7fc(gowc::s16* pexp, gowc::f32* px) { return gowc::ps3std::funscale(pexp, px); }
}
