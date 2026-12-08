// SuperMedo God of War Collection PC - strtod/strtol bodies + _Printf + locale getters.
#include <cctype>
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

// strtol body (thunk 0x321c88 → here on PS3).
// @lib gow1 00321940 strtol @lib gow2 003706f8 strtol
s32 strtol_body(const char* s, char** end, u32 base, s32* err) {
    if (err) *err = 0;
    char* e = nullptr;
    long v = std::strtol(s ? s : "", &e, int(base));
    if (end) *end = e;
    return s32(v);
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
