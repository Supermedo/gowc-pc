// SuperMedo God of War Collection PC - scanf/_Getfld field parsers (0x32dde8–0x330a4c).
// Public sscanf / _Scanf engine are already @lib'd to host; these bodies are unused.
#include "gowc/types.h"

namespace gowc::ps3std {

// @gow1 0032dde8 @gow2 0037cba0
s32 getfld(void* /*ctx*/) { return 0; }

// Integer field.
// @gow1 0032e1f8 @gow2 0037cfb0
s32 getfld_int(void* /*ctx*/) { return 0; }

// Floating field.
// @gow1 0032f210 @gow2 0037dfc8
s32 getfld_float(void* /*ctx*/) { return 0; }

// @gow1 0032f958 @gow2 0037e710
s32 getfld_helper(void* /*a*/, void* /*b*/) { return 0; }

// String / scanset field.
// @gow1 0032fa04 @gow2 0037e7bc
s32 getfld_str(void* /*ctx*/, s32 /*wide*/) { return 0; }

// ldexp-ish used inside float getfld - host.
// @lib gow1 00330048 @lib gow2 0037ee00
f64 getfld_ldexp(f64 x, s32 exp) {
    // Match PS3: scale binary exponent.
    while (exp > 0) {
        x *= 2.0;
        --exp;
    }
    while (exp < 0) {
        x *= 0.5;
        ++exp;
    }
    return x;
}

// Main float conversion for scanf (dead under @lib sscanf).
// @gow1 00330070 @gow2 0037ee28
s32 getfld_float_body(void* /*ctx*/) { return 0; }

// @gow1 00330a24 @gow2 0037f7dc
void getfld_float_tail(void* /*ctx*/) {}

// Wide-char field.
// @gow1 00330a4c @gow2 0037f804
s32 getfld_wchar(void* /*ctx*/) { return 0; }

}  // namespace gowc::ps3std

extern "C" {
gowc::s32 fn_0032dde8(void* ctx) { return gowc::ps3std::getfld(ctx); }
gowc::s32 fn_0032e1f8(void* ctx) { return gowc::ps3std::getfld_int(ctx); }
gowc::s32 fn_0032f210(void* ctx) { return gowc::ps3std::getfld_float(ctx); }
gowc::s32 fn_0032f958(void* a, void* b) { return gowc::ps3std::getfld_helper(a, b); }
gowc::s32 fn_0032fa04(void* ctx, gowc::s32 wide) { return gowc::ps3std::getfld_str(ctx, wide); }
gowc::f64 fn_00330048(gowc::f64 x, gowc::s32 exp) { return gowc::ps3std::getfld_ldexp(x, exp); }
gowc::s32 fn_00330070(void* ctx) { return gowc::ps3std::getfld_float_body(ctx); }
void fn_00330a24(void* ctx) { gowc::ps3std::getfld_float_tail(ctx); }
gowc::s32 fn_00330a4c(void* ctx) { return gowc::ps3std::getfld_wchar(ctx); }
}
