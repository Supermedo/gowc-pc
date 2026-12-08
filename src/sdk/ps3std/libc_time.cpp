// SuperMedo God of War Collection PC - localtime / mktime / locale pointer (CRT time).
#include <ctime>

#include "gowc/types.h"

namespace gowc::ps3std {

// localeconv (0x31be50) is in sdk/ps3std/locale.cpp.

// localtime(timer) - TLS tm on PS3; host localtime is fine for field layout used by callers.
// @lib gow1 0031be00 localtime @lib gow2 0036abb8 localtime
std::tm* localtime_f(const std::time_t* timer) {
    if (!timer) return nullptr;
    return std::localtime(timer);
}

// localtime with timezone syscall adjust - host localtime already applies local TZ.
// @lib gow1 0031be58 localtime @lib gow2 0036ac10 localtime
std::tm* localtime_tz(std::time_t* timer) {
    if (!timer) return nullptr;
    return std::localtime(timer);
}

// @lib gow1 0031d8c0 mktime @lib gow2 0036c678 mktime
std::time_t mktime_f(std::tm* t) { return t ? std::mktime(t) : -1; }

}  // namespace gowc::ps3std

extern "C" {
std::tm* fn_0031be00(const std::time_t* t) { return gowc::ps3std::localtime_f(t); }
std::tm* fn_0031be58(std::time_t* t) { return gowc::ps3std::localtime_tz(t); }
std::time_t fn_0031d8c0(std::tm* t) { return gowc::ps3std::mktime_f(t); }
}
