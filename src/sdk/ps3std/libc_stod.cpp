// SuperMedo God of War Collection PC - locale _Stod / _Stoll / scale (0x33100c–0x332e90).
// Game-called numeric parsers map to host strtod/strtoll; printf-only helpers are stubs.
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "gowc/types.h"

namespace gowc::ps3std {

// Wide put helpers inside _Printf (already @lib'd) - no-ops.
// @gow1 0033100c @gow2 0037fdc4
s32 printf_wchar_put(void* /*ctx*/, const wchar_t* /*s*/) { return 0; }

// @gow1 00331260 @gow2 00380018
s32 printf_flush_buf(void* /*ctx*/, void* /*buf*/) { return 0; }

// Locale-aware string→double (game-called). Host strtod is correct.
// @lib gow1 00331690 @lib gow2 00380448
f64 stod_locale(const char* s, char** end, s32 /*mode*/, u32* err) {
    char* e = nullptr;
    f64 v = std::strtod(s ? s : "", &e);
    if (end) *end = e;
    if (err) *err = 0;
    return v;
}

// Trampoline: stod with err=null.
// @lib gow1 00331a28 @lib gow2 003807e0
f64 stod_simple(const char* s, char** end, s32 mode) { return stod_locale(s, end, mode, nullptr); }

// Signed integer parse (strtoll family) - game-called.
// @lib gow1 00331a30 @lib gow2 003807e8
s64 stoll_locale(const char* s, char** end, s32 base, u32* err) {
    char* e = nullptr;
    s64 v = std::strtoll(s ? s : "", &e, base);
    if (end) *end = e;
    if (err) *err = 0;
    return v;
}

// @lib gow1 00331c20 @lib gow2 003809d8
s64 stoll_simple(const char* s, char** end, s32 base) { return stoll_locale(s, end, base, nullptr); }

// Unsigned digit accumulator used by stoll.
// @lib gow1 00331c28 @lib gow2 003809e0
u64 stoull_digits(const char* s, char** end, s32 base, u32* err) {
    char* e = nullptr;
    u64 v = std::strtoull(s ? s : "", &e, base);
    if (end) *end = e;
    if (err) *err = 0;
    return v;
}

// @lib gow1 00331f7c @lib gow2 00380d34
u64 stoull_simple(const char* s, char** end, s32 base) {
    return stoull_digits(s, end, base, nullptr);
}

// Console/tty read leftover (also in console thread) - return 0 bytes.
// @gow1 00331f84 @gow2 00380d3c
s32 tty_read_buf(void* /*buf*/, u32 /*n*/) { return 0; }

// @gow1 00331ff4 @gow2 00380dac
s32 tty_read_line(void* /*buf*/, u32 /*n*/) { return 0; }

// @gow1 00332078 @gow2 00380e30
void tty_read_fini() {}

// scanf float table helper (dead).
// @gow1 00332098 @gow2 00380e50
s32 scanf_float_table(void* /*ctx*/) { return 0; }

// Same as 0x32d328 - scale by 10^n.
// @lib gow1 003326e4 @lib gow2 0038149c
f64 dscale10_b(f64 x, s32 /*a*/, s32 n, u32* /*err*/) {
    if (n == 0 || x == 0.0) return x;
    return x * std::pow(10.0, n);
}

// Locale syscall stubs (get local char / int).
// @gow1 0033279c @gow2 00381554
s32 locale_get_char(s32 a, void* /*b*/, u8* out) {
    if (out) *out = 0;
    return a;
}

// @gow1 003327d8 @gow2 00381590
s32 locale_get_int(s32 a, void* /*b*/, s32* out) {
    if (out) *out = 0;
    return a;
}

// Locale collation / ctype walk - unused by current game paths.
// @gow1 00332814 @gow2 003815cc
s32 locale_walk(void* /*cb*/, s32 /*a*/, s32 /*b*/, s32 /*c*/) { return 0; }

// Store quot = a/b, return rem (div_t style mid-helper).
// @gow1 00332db4 @gow2 00381b6c
s32 div_store(s32* quot, s32 a, s32 b) {
    if (!quot || b == 0) return 0;
    *quot = a / b;
    return a - (*quot) * b;
}

// @gow1 00332dd4 @gow2 00381b8c
s32 div_helper(s32 a, s32 b, s32* quot) { return div_store(quot, a, b); }

// Large locale object method - stub.
// @gow1 00332e90 @gow2 00381c48
s32 locale_method(void* /*self*/) { return 0; }

}  // namespace gowc::ps3std

extern "C" {
gowc::s32 fn_0033100c(void* ctx, const wchar_t* s) { return gowc::ps3std::printf_wchar_put(ctx, s); }
gowc::s32 fn_00331260(void* ctx, void* buf) { return gowc::ps3std::printf_flush_buf(ctx, buf); }
gowc::f64 fn_00331690(const char* s, char** end, gowc::s32 mode, gowc::u32* err) {
    return gowc::ps3std::stod_locale(s, end, mode, err);
}
gowc::f64 fn_00331a28(const char* s, char** end, gowc::s32 mode) {
    return gowc::ps3std::stod_simple(s, end, mode);
}
gowc::s64 fn_00331a30(const char* s, char** end, gowc::s32 base, gowc::u32* err) {
    return gowc::ps3std::stoll_locale(s, end, base, err);
}
gowc::s64 fn_00331c20(const char* s, char** end, gowc::s32 base) {
    return gowc::ps3std::stoll_simple(s, end, base);
}
gowc::u64 fn_00331c28(const char* s, char** end, gowc::s32 base, gowc::u32* err) {
    return gowc::ps3std::stoull_digits(s, end, base, err);
}
gowc::u64 fn_00331f7c(const char* s, char** end, gowc::s32 base) {
    return gowc::ps3std::stoull_simple(s, end, base);
}
gowc::s32 fn_00331f84(void* buf, gowc::u32 n) { return gowc::ps3std::tty_read_buf(buf, n); }
gowc::s32 fn_00331ff4(void* buf, gowc::u32 n) { return gowc::ps3std::tty_read_line(buf, n); }
void fn_00332078() { gowc::ps3std::tty_read_fini(); }
gowc::s32 fn_00332098(void* ctx) { return gowc::ps3std::scanf_float_table(ctx); }
gowc::f64 fn_003326e4(gowc::f64 x, gowc::s32 a, gowc::s32 n, gowc::u32* err) {
    return gowc::ps3std::dscale10_b(x, a, n, err);
}
gowc::s32 fn_0033279c(gowc::s32 a, void* b, gowc::u8* out) {
    return gowc::ps3std::locale_get_char(a, b, out);
}
gowc::s32 fn_003327d8(gowc::s32 a, void* b, gowc::s32* out) {
    return gowc::ps3std::locale_get_int(a, b, out);
}
gowc::s32 fn_00332814(void* cb, gowc::s32 a, gowc::s32 b, gowc::s32 c) {
    return gowc::ps3std::locale_walk(cb, a, b, c);
}
gowc::s32 fn_00332db4(gowc::s32* quot, gowc::s32 a, gowc::s32 b) {
    return gowc::ps3std::div_store(quot, a, b);
}
gowc::s32 fn_00332dd4(gowc::s32 a, gowc::s32 b, gowc::s32* quot) {
    return gowc::ps3std::div_helper(a, b, quot);
}
gowc::s32 fn_00332e90(void* self) { return gowc::ps3std::locale_method(self); }
}
