// SuperMedo God of War Collection PC - memset / memcmp in the ps3std range.
#include <cstring>

#include "gowc/types.h"

namespace gowc::ps3std {

// Earlier memchr in this range (game-called from render/xml).
// @lib gow1 0031bedc memchr @lib gow2 0036ac94 memchr
void* memchr_f(void* p, s32 c, u32 n) { return std::memchr(p, int(c) & 0xff, n); }

// @lib gow1 0032808c memset @lib gow2 00376e44 memset
void* memset_f(void* dst, s32 c, u32 n) { return std::memset(dst, int(c), n); }

// @lib gow1 00328160 memcmp @lib gow2 00376f18 memcmp
s32 memcmp_f(const void* a, const void* b, u32 n) { return std::memcmp(a, b, n); }

}  // namespace gowc::ps3std

extern "C" {
void* fn_0031bedc(void* p, gowc::s32 c, gowc::u32 n) { return gowc::ps3std::memchr_f(p, c, n); }
void* fn_0032808c(void* dst, gowc::s32 c, gowc::u32 n) { return gowc::ps3std::memset_f(dst, c, n); }
gowc::s32 fn_00328160(const void* a, const void* b, gowc::u32 n) {
    return gowc::ps3std::memcmp_f(a, b, n);
}
}
