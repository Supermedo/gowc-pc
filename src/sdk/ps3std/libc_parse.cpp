// SuperMedo God of War Collection PC - strtod/strtol bodies + _Printf + locale getters.
#include <cctype>
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gowc/types.h"
#include "sdk/ps3std/tls.h"

namespace gowc::ps3std {

static f64 g_huge_val = 1e300 * 1e300;   // HUGE_VAL stand-in

// @gow1 00320df0 @gow2 0036fba8
f64* huge_val_ptr() { return &g_huge_val; }

// _Getpmbstate(): this thread's mbstate (TLS +0xd4)
// @gow1 00320e04 @gow2 0036fbbc
void* mbstate_tls() { return tls_block() + kTlsMbstate; }

// Full strtod body (thunk 0x3211ac already @lib'd to host; this is the real entry).
// @lib gow1 00320e14 strtod @lib gow2 0036fbcc strtod
f64 strtod_body(const char* s, char** end, s32* err) {
    if (err) *err = 0;
    char* e = nullptr;
    f64 v = std::strtod(s ? s : "", &e);
    if (end) *end = e;
    return v;
}

// Skip whitespace / sign / NaN / Inf token prep used by strtod.
// @lib gow1 003216b0 @lib gow2 00370468
u32 scan_num_prefix(const char** /*pp*/, void* /*out_flags*/) { return 0; }

// strtol body (thunk 0x321c88 → here on PS3). The digits are gathered in 32 bits, so "0xFF000000" is
// 0xff000000 (a host strtol with a 32-bit long clamps it to 0x7fffffff); more digits than the base's
// table entry (after the leading zeros), or a last step that wraps, answers -1 without the sign
// (*err = 1). No digits: 0 with *end at the start.
// @lib gow1 00321940 strtol @lib gow2 003706f8 strtol
s32 strtol_body(const char* s, char** end, u32 base, s32* err) {
    static constexpr char kDigits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    static constexpr u8 kMaxDigits[37] = {0, 0, 33, 21, 17, 14, 13, 12, 11, 11, 10, 10, 9, 9, 9, 9, 9, 8, 8,
                                          8, 8, 8, 8, 8, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7};   // 0x47aa40
    if (err) *err = 0;
    const char* p = s;
    while (std::isspace(u8(*p))) ++p;
    char sign = '+';
    if (*p == '-' || *p == '+') sign = *p++;
    const s32 b = s32(base);
    if (b < 0 || b == 1 || b > 36) {
        if (end) *end = const_cast<char*>(s);
        return 0;
    }
    u32 n = u32(b);
    if (b == 0) {
        n = 10;
        if (p[0] == '0') {
            if (p[1] == 'x' || p[1] == 'X') {
                p += 2;
                n = 16;
            } else {
                n = 8;
            }
        }
    } else if (b == 16 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        p += 2;
    }
    const char* first = p;
    while (*p == '0') ++p;
    const char* sig = p;
    u32 acc = 0, prev = 0, last = 0;
    for (;;) {
        s32 c = u8(*p);
        if (std::isupper(c)) c += 0x20;
        const void* d = std::memchr(kDigits, c, n);
        if (!d) break;
        last = u32(static_cast<const char*>(d) - kDigits);
        ++p;
        prev = acc;
        acc = acc * n + last;
    }
    if (p == first) {
        if (end) *end = const_cast<char*>(s);
        return 0;
    }
    const s32 over = s32(p - sig) - s32(kMaxDigits[n]);
    bool overflow = over > 0;
    if (over == 0) {
        const u32 x = acc - last;
        overflow = acc < x || x / n != prev;
    }
    if (overflow) {
        errno = ERANGE;
        if (err) *err = 1;
        acc = 0xffffffffu;
    } else if (sign == '-') {
        acc = 0u - acc;
    }
    if (end) *end = const_cast<char*>(p);
    return s32(acc);
}

// Integer digit gather helper for strtoul/strtol.
// @lib gow1 003211b4 @lib gow2 0036ff6c
u32 scan_digits(const u8* /*s*/, const u8* /*end*/, u8** /*out*/, u32* /*val*/, u64 /*base*/) {
    return 0;
}

// Alternate integer parser used by scanf.
// @lib gow1 00321c90 @lib gow2 00370a48
s32 scan_int_val(const u8* /*s*/, const u8* /*end*/, u8** /*out*/, u32* /*val*/, u64 /*base*/) {
    return 0;
}

// _Printf engine used by sscanf on PS3; host sscanf bypasses this.
// @lib gow1 00320828 _Printf @lib gow2 0036f5e0 _Printf
s32 printf_engine(void* /*cb*/, void* /*arg*/, const char* fmt, void* /*args*/) {
    (void)fmt;
    return 0;
}

}  // namespace gowc::ps3std

extern "C" {
gowc::f64* fn_00320df0() { return gowc::ps3std::huge_val_ptr(); }
void* fn_00320e04() { return gowc::ps3std::mbstate_tls(); }
gowc::f64 fn_00320e14(const char* s, char** end, gowc::s32* err) {
    return gowc::ps3std::strtod_body(s, end, err);
}
gowc::u32 fn_003216b0(const char** pp, void* flags) {
    return gowc::ps3std::scan_num_prefix(pp, flags);
}
gowc::s32 fn_00321940(const char* s, char** end, gowc::u32 base, gowc::s32* err) {
    return gowc::ps3std::strtol_body(s, end, base, err);
}
gowc::u32 fn_003211b4(const gowc::u8* s, const gowc::u8* end, gowc::u8** out, gowc::u32* val,
                      gowc::u64 base) {
    return gowc::ps3std::scan_digits(s, end, out, val, base);
}
gowc::s32 fn_00321c90(const gowc::u8* s, const gowc::u8* end, gowc::u8** out, gowc::u32* val,
                      gowc::u64 base) {
    return gowc::ps3std::scan_int_val(s, end, out, val, base);
}
gowc::s32 fn_00320828(void* cb, void* arg, const char* fmt, void* args) {
    return gowc::ps3std::printf_engine(cb, arg, fmt, args);
}
}
