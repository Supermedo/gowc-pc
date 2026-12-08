// SuperMedo God of War Collection PC - classic C string funcs (optimized PPU copies).
#include <cstring>

#include "gowc/types.h"

namespace gowc::ps3std {

// @lib gow1 00323894 strcat @lib gow2 0037264c strcat
char* strcat_f(char* dst, const char* src) { return std::strcat(dst, src); }

// Second strchr (0x31eb70 is the earlier copy).
// @lib gow1 003239c0 strchr @lib gow2 00372778 strchr
char* strchr_f(const char* s, s32 c) { return const_cast<char*>(std::strchr(s, c)); }

// @lib gow1 00323bcc strcmp @lib gow2 00372984 strcmp
s32 strcmp_f(const char* a, const char* b) { return std::strcmp(a, b); }

// @lib gow1 00323d20 strcpy @lib gow2 00372ad8 strcpy
char* strcpy_f(char* dst, const char* src) { return std::strcpy(dst, src); }

// @lib gow1 00323e0c strncat @lib gow2 00372bc4 strncat
char* strncat_f(char* dst, const char* src, u32 n) { return std::strncat(dst, src, n); }

// @lib gow1 00323f70 strncmp @lib gow2 00372d28 strncmp
s32 strncmp_f(const char* a, const char* b, u32 n) { return std::strncmp(a, b, n); }

// @lib gow1 00324134 strncpy @lib gow2 00372eec strncpy
char* strncpy_f(char* dst, const char* src, u32 n) { return std::strncpy(dst, src, n); }

}  // namespace gowc::ps3std

extern "C" {
char* fn_00323894(char* dst, const char* src) { return gowc::ps3std::strcat_f(dst, src); }
char* fn_003239c0(const char* s, gowc::s32 c) { return gowc::ps3std::strchr_f(s, c); }
gowc::s32 fn_00323bcc(const char* a, const char* b) { return gowc::ps3std::strcmp_f(a, b); }
char* fn_00323d20(char* dst, const char* src) { return gowc::ps3std::strcpy_f(dst, src); }
char* fn_00323e0c(char* dst, const char* src, gowc::u32 n) {
    return gowc::ps3std::strncat_f(dst, src, n);
}
gowc::s32 fn_00323f70(const char* a, const char* b, gowc::u32 n) {
    return gowc::ps3std::strncmp_f(a, b, n);
}
char* fn_00324134(char* dst, const char* src, gowc::u32 n) {
    return gowc::ps3std::strncpy_f(dst, src, n);
}
}
