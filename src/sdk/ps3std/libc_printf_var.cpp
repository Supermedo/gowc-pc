// SuperMedo God of War Collection PC - printf/sprintf/vfprintf family + _Printf sinks.
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "gowc/types.h"

namespace gowc::xml {
struct File;
}

namespace gowc::ps3std {

using File = xml::File;

static FILE* as_host(File* f) { return reinterpret_cast<FILE*>(f); }

// Shared fwrite sink used by several _Printf descriptors.
static void* fwrite_sink(void* f, const void* p, u32 n) {
    if (!f || !p) return nullptr;
    u32 w = u32(std::fwrite(p, 1, n, static_cast<FILE*>(f)));
    return w == n ? f : nullptr;
}

// Bounded buffer cursor {char* ptr; u32 left} - same as 0x31f204.
struct BufCursor {
    bep<char> ptr;
    be<u32> left;
};

BufCursor* buf_write2(BufCursor* self, const void* src, u32 n) {
    u32 take = u32(self->left);
    if (n < take) take = n;
    if (take) {
        std::memcpy(self->ptr.get(), src, take);
        self->ptr = self->ptr.get() + take;
        self->left = u32(self->left) - take;
    }
    return self;
}

// @lib gow1 00324670 printf @lib gow2 00373428 printf
s32 printf_f(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    s32 r = s32(std::vprintf(fmt, ap));
    va_end(ap);
    return r;
}

// @lib gow1 00324770 snprintf @lib gow2 00373528 snprintf
s32 snprintf_f(char* buf, u32 n, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    s32 r = s32(std::vsnprintf(buf, n ? n : 0, fmt, ap));
    va_end(ap);
    return r;
}

// @gow1 003247fc @gow2 003735b4
BufCursor* buf_write_printf(BufCursor* self, const void* src, u32 n) {
    return buf_write2(self, src, n);
}

// @lib gow1 00324880 sprintf @lib gow2 00373638 sprintf
s32 sprintf_f(char* buf, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    s32 r = s32(std::vsprintf(buf, fmt, ap));
    va_end(ap);
    return r;
}

// memcpy and return dst+n.
// @gow1 003248fc @gow2 003736b4
void* memcpy_end(void* dst, const void* src, u32 n) {
    std::memcpy(dst, src, n);
    return static_cast<u8*>(dst) + n;
}

// @lib gow1 00324938 vfprintf @lib gow2 003736f0 vfprintf
s32 vfprintf_f(File* f, const char* fmt, void* ap) {
    if (!f || !fmt) return -1;
    return s32(std::vfprintf(as_host(f), fmt, *static_cast<va_list*>(ap)));
}

// @gow1 003249ac @gow2 00373764
void* fwrite_sink_a(void* f, const void* p, u32 n) { return fwrite_sink(f, p, n); }

// @lib gow1 00324a1c vprintf @lib gow2 003737d4 vprintf
s32 vprintf_f(const char* fmt, void* ap) {
    if (!fmt) return -1;
    return s32(std::vprintf(fmt, *static_cast<va_list*>(ap)));
}

// @gow1 00324a94 @gow2 0037384c
void* fwrite_sink_b(void* f, const void* p, u32 n) { return fwrite_sink(f, p, n); }

// @lib gow1 00324b04 vsprintf @lib gow2 003738bc vsprintf
s32 vsprintf_f(char* buf, const char* fmt, void* ap) {
    if (!buf || !fmt) return -1;
    return s32(std::vsprintf(buf, fmt, *static_cast<va_list*>(ap)));
}

// @gow1 00324b60 @gow2 00373918
void* memcpy_end2(void* dst, const void* src, u32 n) {
    std::memcpy(dst, src, n);
    return static_cast<u8*>(dst) + n;
}

// stdout fwrite sink for printf.
// @gow1 00324700 @gow2 003734b8
void* fwrite_sink_stdout(void* f, const void* p, u32 n) { return fwrite_sink(f, p, n); }

// Real _Printf engine - host paths use vfprintf/vsprintf; keep a no-crash stub.
// @lib gow1 00324b9c _Printf @lib gow2 00373954 _Printf
s32 printf_engine2(void* /*cb*/, void* /*arg*/, const char* /*fmt*/, void* /*args*/) { return 0; }

// Float/format helper inside _Printf.
// @lib gow1 003252b8 @lib gow2 00374070
s32 printf_float_fmt(void*, void*, s32, void*) { return 0; }

}  // namespace gowc::ps3std

extern "C" {
gowc::s32 fn_00324670(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    gowc::s32 r = gowc::s32(std::vprintf(fmt, ap));
    va_end(ap);
    return r;
}
void* fn_00324700(void* f, const void* p, gowc::u32 n) {
    return gowc::ps3std::fwrite_sink_stdout(f, p, n);
}
gowc::s32 fn_00324770(char* buf, gowc::u32 n, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    gowc::s32 r = gowc::s32(std::vsnprintf(buf, n ? n : 0, fmt, ap));
    va_end(ap);
    return r;
}
gowc::ps3std::BufCursor* fn_003247fc(gowc::ps3std::BufCursor* self, const void* src, gowc::u32 n) {
    return gowc::ps3std::buf_write_printf(self, src, n);
}
gowc::s32 fn_00324880(char* buf, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    gowc::s32 r = gowc::s32(std::vsprintf(buf, fmt, ap));
    va_end(ap);
    return r;
}
void* fn_003248fc(void* dst, const void* src, gowc::u32 n) {
    return gowc::ps3std::memcpy_end(dst, src, n);
}
gowc::s32 fn_00324938(gowc::xml::File* f, const char* fmt, void* ap) {
    return gowc::ps3std::vfprintf_f(f, fmt, ap);
}
void* fn_003249ac(void* f, const void* p, gowc::u32 n) {
    return gowc::ps3std::fwrite_sink_a(f, p, n);
}
gowc::s32 fn_00324a1c(const char* fmt, void* ap) { return gowc::ps3std::vprintf_f(fmt, ap); }
void* fn_00324a94(void* f, const void* p, gowc::u32 n) {
    return gowc::ps3std::fwrite_sink_b(f, p, n);
}
gowc::s32 fn_00324b04(char* buf, const char* fmt, void* ap) {
    return gowc::ps3std::vsprintf_f(buf, fmt, ap);
}
void* fn_00324b60(void* dst, const void* src, gowc::u32 n) {
    return gowc::ps3std::memcpy_end2(dst, src, n);
}
gowc::s32 fn_00324b9c(void* cb, void* arg, const char* fmt, void* args) {
    return gowc::ps3std::printf_engine2(cb, arg, fmt, args);
}
gowc::s32 fn_003252b8(void* a, void* b, gowc::s32 c, void* d) {
    return gowc::ps3std::printf_float_fmt(a, b, c, d);
}
}
