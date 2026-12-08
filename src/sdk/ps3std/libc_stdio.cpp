// SuperMedo God of War Collection PC - PS3 stdio surface used by TinyXML and CRT.
// Public entry points are @lib → host FILE*; callers only pass the pointer through these APIs.
#include <cstdio>
#include <cstring>

#include "gowc/types.h"

namespace gowc::xml {
struct File;   // opaque; host FILE* under the hood for @lib stdio
}

namespace gowc::ps3std {

using File = gowc::xml::File;

static FILE* as_host(File* f) { return reinterpret_cast<FILE*>(f); }
static File* as_ps3(FILE* f) { return reinterpret_cast<File*>(f); }

// @lib gow1 0031b150 fclose @lib gow2 00369f08 fclose
s32 fclose_f(File* f) {
    if (!f) return -1;
    return std::fclose(as_host(f)) == 0 ? 0 : -1;
}

// Close every open stream (exit path).
// @lib gow1 0031b29c fcloseall @lib gow2 0036a054 fcloseall
void fcloseall_f() {
#if defined(_WIN32)
    _fcloseall();
#else
    std::fflush(nullptr);
#endif
}

// @lib gow1 0031b30c fflush @lib gow2 0036a0c4 fflush
s32 fflush_f(File* f) {
    return std::fflush(f ? as_host(f) : nullptr) == 0 ? 0 : -1;
}

// @lib gow1 0031b530 fopen @lib gow2 0036a2e8 fopen
File* fopen_f(const char* name, const char* mode) {
    if (!name || !mode) return nullptr;
    return as_ps3(std::fopen(name, mode));
}

// @lib gow1 0031b5a4 fputc @lib gow2 0036a35c fputc
s32 fputc_f(s32 c, File* f) {
    if (!f) return -1;
    int r = std::fputc(c & 0xff, as_host(f));
    return r == EOF ? -1 : (r & 0xff);
}

// @lib gow1 0031b698 fputs @lib gow2 0036a450 fputs
s32 fputs_f(const char* s, File* f) {
    if (!f) return -1;
    return std::fputs(s ? s : "", as_host(f)) == EOF ? -1 : 0;
}

// @lib gow1 0031b8b4 fread @lib gow2 0036a66c fread
u32 fread_f(void* p, u32 size, u32 n, File* f) {
    if (!f || size == 0 || n == 0) return 0;
    return u32(std::fread(p, size, n, as_host(f)));
}

// @lib gow1 0031bab8 fseek @lib gow2 0036a870 fseek
s32 fseek_f(File* f, s32 offset, s32 whence) {
    if (!f) return -1;
    return std::fseek(as_host(f), long(offset), whence) == 0 ? 0 : -1;
}

// @lib gow1 0031bb2c ftell @lib gow2 0036a8e4 ftell
s32 ftell_f(File* f) {
    if (!f) return -1;
    long r = std::ftell(as_host(f));
    return r < 0 ? -1 : s32(r);
}

// @lib gow1 0031bb88 fwrite @lib gow2 0036a940 fwrite
u32 fwrite_f(const void* p, u32 size, u32 n, File* f) {
    if (!f || size == 0 || n == 0) return 0;
    return u32(std::fwrite(p, size, n, as_host(f)));
}

// @lib gow1 0031dac4 puts @lib gow2 0036c87c puts
s32 puts_f(const char* s) { return std::puts(s ? s : "") == EOF ? -1 : 0; }

}  // namespace gowc::ps3std

extern "C" {
gowc::s32 fn_0031b150(gowc::xml::File* f) { return gowc::ps3std::fclose_f(f); }
void fn_0031b29c() { gowc::ps3std::fcloseall_f(); }
gowc::s32 fn_0031b30c(gowc::xml::File* f) { return gowc::ps3std::fflush_f(f); }
gowc::xml::File* fn_0031b530(const char* name, const char* mode) {
    return gowc::ps3std::fopen_f(name, mode);
}
gowc::s32 fn_0031b5a4(gowc::s32 c, gowc::xml::File* f) { return gowc::ps3std::fputc_f(c, f); }
gowc::s32 fn_0031b698(const char* s, gowc::xml::File* f) { return gowc::ps3std::fputs_f(s, f); }
gowc::u32 fn_0031b8b4(void* p, gowc::u32 size, gowc::u32 n, gowc::xml::File* f) {
    return gowc::ps3std::fread_f(p, size, n, f);
}
gowc::s32 fn_0031bab8(gowc::xml::File* f, gowc::s32 offset, gowc::s32 whence) {
    return gowc::ps3std::fseek_f(f, offset, whence);
}
gowc::s32 fn_0031bb2c(gowc::xml::File* f) { return gowc::ps3std::ftell_f(f); }
gowc::u32 fn_0031bb88(const void* p, gowc::u32 size, gowc::u32 n, gowc::xml::File* f) {
    return gowc::ps3std::fwrite_f(p, size, n, f);
}
gowc::s32 fn_0031dac4(const char* s) { return gowc::ps3std::puts_f(s); }
}
