// SuperMedo God of War Collection PC - Dinkumware ceil / floor / modf (double + float ABI).
#include "gow1/libm/libm.h"
#include <cstring>

#include "gowc/types.h"

extern "C" {
gowc::s16 fn_0031a208(gowc::f64* px, gowc::s64 bits);
}

namespace gowc::ps3std {

// @gow1 00319584 @gow2 003698d8
f64 ceil_d(f64 x) {
    f64 t = x;
    s16 r = fn_0031a208(&t, 0);
    if (r < 0 && x > 0.0) return t + 1.0;
    return t;
}

// float ceil; arg/result travel as doubles in the PPU ABI.
// @gow1 003195fc @gow2 002ec254
f64 ceil_f(f64 x) {
    f32 f = f32(x);
    s16 r = libm::drop_fraction(&f, 0);
    if (r < 0 && x > 0.0) return f64(f + 1.0f);
    return f64(f);
}

// @gow1 0031967c @gow2 00369950
f64 floor_d(f64 x) {
    f64 t = x;
    s16 r = fn_0031a208(&t, 0);
    if (r < 0 && x < 0.0) return t - 1.0;
    return t;
}

// @gow1 003196f4 @gow2 002ec2d4
f64 floor_f(f64 x) {
    f32 f = f32(x);
    s16 r = libm::drop_fraction(&f, 0);
    if (r < 0 && x < 0.0) return f64(f - 1.0f);
    return f64(f);
}

// Split into truncated integer (stored at *iptr) and fraction return.
// @gow1 00319774 @gow2 002ec588
f64 modf_d(f64 x, f64* iptr) {
    *iptr = x;
    s16 r = fn_0031a208(iptr, 0);
    if (r < 0) return x - *iptr;
    if (r <= 1) {
        // zero or inf: return +-0 matching the sign of x
        u64 bits;
        std::memcpy(&bits, &x, sizeof(bits));
        u64 z = bits & (1ull << 63);   // signed zero
        f64 out;
        std::memcpy(&out, &z, sizeof(out));
        return out;
    }
    // NaN: leave *iptr as NaN, return NaN (x)
    return x;
}

}  // namespace gowc::ps3std

extern "C" {
gowc::f64 fn_00319584(gowc::f64 x) { return gowc::ps3std::ceil_d(x); }
gowc::f64 fn_003195fc(gowc::f64 x) { return gowc::ps3std::ceil_f(x); }
gowc::f64 fn_0031967c(gowc::f64 x) { return gowc::ps3std::floor_d(x); }
gowc::f64 fn_003196f4(gowc::f64 x) { return gowc::ps3std::floor_f(x); }
gowc::f64 fn_00319774(gowc::f64 x, gowc::f64* iptr) { return gowc::ps3std::modf_d(x, iptr); }
}
