// SuperMedo God of War Collection PC - thin assert wrappers over __assert_fail.
#include <cstdlib>

#include "gowc/types.h"

extern "C" {
void fn_0032648c(const char* expr, const char* file, gowc::s32 line, const char* func);
[[noreturn]] void fn_0032cfc0();   // abort-ish (outside / later)
}

namespace gowc::ps3std {

// @gow1 00326588 @gow2 00375340
[[noreturn]] void assert_trap(const char* expr, const char* file, s32 line, const char* func) {
    fn_0032648c(expr, file, line, func);
    std::abort();
}

// @gow1 003265ac @gow2 00375364
[[noreturn]] void assert_abort(const char* expr, const char* file, s32 line, const char* func) {
    fn_0032648c(expr, file, line, func);
    std::abort();
}

}  // namespace gowc::ps3std

extern "C" {
void fn_00326588(const char* expr, const char* file, gowc::s32 line, const char* func) {
    gowc::ps3std::assert_trap(expr, file, line, func);
}
void fn_003265ac(const char* expr, const char* file, gowc::s32 line, const char* func) {
    gowc::ps3std::assert_abort(expr, file, line, func);
}
}
