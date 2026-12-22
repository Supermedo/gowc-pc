// SuperMedo God of War Collection PC - host math for Dinkumware pow/sqrt (and thunks).
// Full polynomial bodies remain for a later pass; these match IEEE results for normal inputs.
#include <cmath>
#include <limits>
#include <cstdlib>

#include "gowc/types.h"

namespace gowc::ps3std {

// @lib gow1 00319844 pow @lib gow2 002ec658 pow
f64 pow_d(f64 base, f64 exp) { return std::pow(base, exp); }

// @lib gow1 00319e68 sqrt @lib gow2 002ed298 sqrt
f64 sqrt_d(f64 x) { return std::sqrt(x); }

// float-ABI sin (arg/result as double). Full body later.
// @lib gow1 00319fc4 sinf @lib gow2 002ed534 sinf
f64 sin_f(f64 x) { return f64(std::sin(f32(x))); }

// @lib gow1 0031a5b4 log @lib gow2 002ee338 log
f64 log_d(f64 x) { return std::log(x); }

// @lib gow1 0031a7dc _Sin @lib gow2 002ee560 _Sin
// Dinkumware's _Sin(x, qoff): sin(x + qoff * pi/2), so qoff 0 is sine and 1 cosine (the quadrant offset is
// taken mod 4). As the PS3 code: an infinity gives NaN, a NaN comes back as is, a zero gives x for qoff 0 and
// 1 otherwise; the infinity case also sets errno EDOM on the PS3. (Called from the template block 0x43a860.)
f64 sin_quadrant(f64 x, u32 qoff) {
    if (std::isnan(x)) return x;
    if (std::isinf(x)) return std::numeric_limits<f64>::quiet_NaN();
    if (x == 0.0) return qoff == 0 ? x : 1.0;   // (any nonzero qoff gives 1, as the PS3 code)
    switch (qoff & 3) {
    case 0: return std::sin(x);
    case 1: return std::cos(x);
    case 2: return -std::sin(x);
    default: return -std::cos(x);
    }
}

// _Exp helper used by pow - scale `*px` by exp2-ish of `y`; return overflow code.
// @lib gow1 0031a434 _Exp @lib gow2 002ed9a4 _Exp
s16 exp_scale(f64 /*x*/, f64* px, s16 /*code*/) {
    if (!px) return 0;
    *px = std::exp(*px);
    return 0;
}

// @lib gow1 0031a9dc fmod @lib gow2 002ee8c4 fmod
f64 fmod_d(f64 x, f64 y) { return std::fmod(x, y); }

}  // namespace gowc::ps3std

extern "C" {
gowc::f64 fn_00319844(gowc::f64 a, gowc::f64 b) { return gowc::ps3std::pow_d(a, b); }
gowc::f64 fn_00319e68(gowc::f64 x) { return gowc::ps3std::sqrt_d(x); }
gowc::f64 fn_00319fc4(gowc::f64 x) { return gowc::ps3std::sin_f(x); }
gowc::f64 fn_0031a5b4(gowc::f64 x) { return gowc::ps3std::log_d(x); }
gowc::f64 fn_0031a7dc(gowc::f64 x, gowc::u32 qoff) { return gowc::ps3std::sin_quadrant(x, qoff); }
gowc::s16 fn_0031a434(gowc::f64 x, gowc::f64* px, gowc::u64 /*a*/, gowc::s16 code) {
    return gowc::ps3std::exp_scale(x, px, code);
}
gowc::f64 fn_0031a9dc(gowc::f64 x, gowc::f64 y) { return gowc::ps3std::fmod_d(x, y); }

// strtod / strtol thunks used by expression→number
// @lib gow1 003211ac strtod @lib gow2 0036ff64 strtod
gowc::f64 fn_003211ac(const char* s, char** end, long* /*err*/) { return std::strtod(s, end); }

// @lib gow1 00321c88 strtol @lib gow2 00370a40 strtol  the PS3 body with no error word
gowc::s32 fn_00321940(const char* s, char** end, gowc::u32 base, gowc::s32* err);   // libc_parse.cpp
gowc::s32 fn_00321c88(const char* s, char** end, int base) {
    return fn_00321940(s, end, gowc::u32(base), nullptr);
}

// @lib gow1 0031eacc strlen @lib gow2 0036d884 strlen
gowc::u32 fn_0031eacc(const char* s) {
    gowc::u32 n = 0;
    if (!s) return 0;
    while (s[n]) ++n;
    return n;
}
}
