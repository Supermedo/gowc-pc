// SuperMedo God of War Collection PC - time() / clock offset / assert fail.
#include <cstdio>
#include <cstdlib>
#include <ctime>

#include "gowc/types.h"

namespace gowc::ps3std {

static s64 g_time_origin;   // PS3 subtracts a boot origin from system time
static bool g_time_origin_set = false;

// Microseconds since an arbitrary origin (sys_time_get_system_time - origin).
// @lib gow1 003263e8 @lib gow2 003751a0
s64 time_usec_since_origin() {
    // Host: steady milliseconds * 1000 as a stand-in for system usec.
    auto now = s64(std::clock()) * 1000;
    if (!g_time_origin_set) {
        g_time_origin = now;
        g_time_origin_set = true;
    }
    return now - g_time_origin;
}

// time(tloc) - store/return current time_t.
// @lib gow1 00326418 time @lib gow2 003751d0 time
s64 time_f(s64* tloc) {
    std::time_t t = std::time(nullptr);
    if (tloc) *tloc = s64(t);
    return s64(t);
}

// __assert_fail - print and abort.
// @lib gow1 0032648c __assert_fail @lib gow2 00375244 __assert_fail
[[noreturn]] void assert_fail(const char* expr, const char* file, s32 line, const char* func) {
    if (func && *func) std::fprintf(stderr, "In function %s\n", func);
    std::fprintf(stderr, "%s:%d: %s -- assertion failed\n", file ? file : "?", int(line),
                 expr ? expr : "?");
    std::abort();
}

}  // namespace gowc::ps3std

extern "C" {
gowc::s64 fn_003263e8() { return gowc::ps3std::time_usec_since_origin(); }
gowc::s64 fn_00326418(gowc::s64* tloc) { return gowc::ps3std::time_f(tloc); }
void fn_0032648c(const char* expr, const char* file, gowc::s32 line, const char* func) {
    gowc::ps3std::assert_fail(expr, file, line, func);
}
}
