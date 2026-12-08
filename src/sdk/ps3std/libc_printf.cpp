// SuperMedo God of War Collection PC - sprintf / snprintf helpers + strtoul thunk.
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "gowc/types.h"
#include "sdk/ps3std/locale.h"
#include "sdk/ps3std/tls.h"

namespace gowc::ps3std {

// Bounded copy used by printf %s path: {char* ptr; u32 left}.
struct BufCursor {
    bep<char> ptr;
    be<u32> left;
};

// @gow1 0031f204 @gow2 0036dfbc
BufCursor* buf_write(BufCursor* self, const void* src, u32 n) {
    u32 take = u32(self->left);
    if (n < take) take = n;
    if (take != 0) {
        std::memcpy(self->ptr.get(), src, take);
        self->ptr = self->ptr.get() + take;
        self->left = u32(self->left) - take;
    }
    return self;
}

// _Getptables(): this thread's 0x40-byte table scratch (TLS +0x94)
// @gow1 0031f288 @gow2 0036e040
void* ctype_tls() { return tls_block() + kTlsCtype; }

// _Getpctype(): the "C" locale's _Ctype table (0x47a79a, past its EOF entry), read from 0x534a24
// @gow1 0031f298 @gow2 0036e050
void* ctype_table() { return const_cast<be<s16>*>(&g_c_tables.ctype[1]); }

}  // namespace gowc::ps3std

extern "C" {
gowc::u32 fn_0031ee4c(const char* s, char** end, gowc::s32 base, gowc::u32* err);

// @gow1 0031f048 @gow2 0036de00
gowc::u32 fn_0031f048(const char* s, char** end, gowc::s32 base, gowc::u32* err) {
    return fn_0031ee4c(s, end, base, err);
}

// @lib gow1 0031f050 snprintf @lib gow2 0036de08 snprintf
gowc::s32 fn_0031f050(char* buf, gowc::u32 n, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    gowc::s32 r = gowc::s32(std::vsnprintf(buf, n ? n : 0, fmt, ap));
    va_end(ap);
    return r;
}

// @lib gow1 0031f188 snprintf @lib gow2 0036df40 snprintf
gowc::s32 fn_0031f188(char* buf, gowc::u32 n, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    gowc::s32 r = gowc::s32(std::vsnprintf(buf, n ? n : 0, fmt, ap));
    va_end(ap);
    return r;
}

// @lib gow1 0031f194 sprintf @lib gow2 0036df4c sprintf
gowc::s32 fn_0031f194(char* buf, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    gowc::s32 r = gowc::s32(std::vsprintf(buf, fmt, ap));
    va_end(ap);
    return r;
}

gowc::ps3std::BufCursor* fn_0031f204(gowc::ps3std::BufCursor* self, const void* src, gowc::u32 n) {
    return gowc::ps3std::buf_write(self, src, n);
}
void* fn_0031f288() { return gowc::ps3std::ctype_tls(); }
void* fn_0031f298() { return gowc::ps3std::ctype_table(); }
}
