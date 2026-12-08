// SuperMedo God of War Collection PC - mbs/wcs helpers used by snprintf / locale paths.
#include <cstring>
#include <cwchar>

#include "gowc/types.h"
#include "sdk/ps3std/tls.h"

namespace gowc::ps3std {

// _Getpwcstate(): this thread's wctomb state (TLS +0x154)
// @gow1 00323510 @gow2 003722c8
void* wctomb_tls() { return tls_block() + kTlsWcstate; }

// Locale-aware byte copy used by snprintf (0x31f050). Host: copy up to `n` chars, advance *src.
// @lib gow1 00322884 @lib gow2 0037163c
u32 mbs_copy_n(u8* dst, u32 n, u8** src, void* /*locale*/) {
    if (!src || !*src) return 0;
    u8* p = *src;
    u32 i = 0;
    if (n == 0) {
        *src = p;
        return 0;
    }
    while (i < n && p[i] != 0) {
        if (dst) dst[i] = p[i];
        ++i;
    }
    *src = p + i;
    return i == 0 ? 0 : i;   // binary returns count of stored units
}

// wctomb into `dst` (1 byte for C locale).
// @lib gow1 00323520 wctomb @lib gow2 003722d8 wctomb
s32 wctomb_f(u32 wc) {
    if (wc == 0xffffffffu) return -1;
    if (wc > 0xff) return -1;
    return s32(u8(wc));
}

// wcrtomb-style store.
// @lib gow1 00323584 wcrtomb @lib gow2 0037233c wcrtomb
u32 wcrtomb_f(u8* dst, u64 wc, void* /*ps*/, void* /*locale*/, void* /*state*/) {
    if (!dst) {
        // length query
        return 0;
    }
    if (wc > 0xff) return u32(-1);
    *dst = u8(wc);
    return 1;
}

// @lib gow1 00323860 wctomb @lib gow2 00372618 wctomb
s32 wctomb_buf(u8* dst, u16 wc, void* ps) {
    return s32(wcrtomb_f(dst, wc, ps, nullptr, wctomb_tls()));
}

}  // namespace gowc::ps3std

extern "C" {
void* fn_00323510() { return gowc::ps3std::wctomb_tls(); }
gowc::u32 fn_00322884(gowc::u8* dst, gowc::u32 n, gowc::u8** src, void* locale) {
    return gowc::ps3std::mbs_copy_n(dst, n, src, locale);
}
gowc::s32 fn_00323520(gowc::u32 wc) { return gowc::ps3std::wctomb_f(wc); }
gowc::u32 fn_00323584(gowc::u8* dst, gowc::u64 wc, void* ps, void* locale, void* state) {
    return gowc::ps3std::wcrtomb_f(dst, wc, ps, locale, state);
}
gowc::s32 fn_00323860(gowc::u8* dst, gowc::u16 wc, void* ps) {
    return gowc::ps3std::wctomb_buf(dst, wc, ps);
}
}
