// SuperMedo God of War Collection PC - fprintf + _Printf fwrite sink (TinyXML print path).
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gowc/types.h"
#include "sdk/ps3std/locale.h"

namespace gowc::xml {
struct File;
}

namespace gowc::ps3std {

// @lib gow1 00324568 fprintf @lib gow2 00373320 fprintf
s32 fprintf_f(xml::File* f, const char* fmt, ...) {
    if (!f || !fmt) return -1;
    va_list ap;
    va_start(ap, fmt);
    s32 r = s32(std::vfprintf(reinterpret_cast<FILE*>(f), fmt, ap));
    va_end(ap);
    return r;
}

// _Printf sink: fwrite `n` bytes from `p` to FILE `f`; return f on full write else 0.
// @gow1 00324600 @gow2 003733b8
void* printf_fwrite_sink(void* f, const void* p, u32 n) {
    if (!f || !p) return nullptr;
    u32 wrote = u32(std::fwrite(p, 1, n, static_cast<FILE*>(f)));
    return wrote == n ? f : nullptr;
}

// @lib gow1 00322210 atoi @lib gow2 00370fc8 atoi (body; 0x31eaa0 thunks here on PS3)
s32 atoi_body(const char* s) { return s ? s32(std::atoi(s)) : 0; }

// _Getptoupper(): the "C" toupper table (indexable by -1..255)
// @gow1 003231e8 @gow2 00371fa0
const be<s16>* get_ptoupper() { return &g_c_tables.upper[1]; }

// Store a u32 via memcpy (va_arg helper).
// @gow1 003234e0 @gow2 00372298
void store_u32(void* dst, u32 v) {
    if (dst) std::memcpy(dst, &v, 4);
}

}  // namespace gowc::ps3std

extern "C" {
gowc::s32 fn_00324568(gowc::xml::File* f, const char* fmt, ...) {
    if (!f || !fmt) return -1;
    va_list ap;
    va_start(ap, fmt);
    gowc::s32 r = gowc::s32(std::vfprintf(reinterpret_cast<FILE*>(f), fmt, ap));
    va_end(ap);
    return r;
}
void* fn_00324600(void* f, const void* p, gowc::u32 n) {
    return gowc::ps3std::printf_fwrite_sink(f, p, n);
}
gowc::s32 fn_00322210(const char* s) { return gowc::ps3std::atoi_body(s); }
const gowc::be<gowc::s16>* fn_003231e8() { return gowc::ps3std::get_ptoupper(); }
void fn_003234e0(void* dst, gowc::u32 v) { gowc::ps3std::store_u32(dst, v); }
}
