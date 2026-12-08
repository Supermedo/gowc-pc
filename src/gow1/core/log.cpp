// SuperMedo God of War Collection PC - decompiled GOW1: the game's log output (see log.h).
#include "gow1/core/log.h"

#include <cstdarg>
#include <cstdio>

namespace gowc::core {

bfn<s32(const char*)> g_log_hook;   // @gow1 00562730 @gow2 006b8a58

// @lib gow1 00324670 printf
s32 log_printf(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const s32 n = std::vprintf(fmt, ap);
    va_end(ap);
    std::fflush(stdout);
    return n;
}

// @gow1 0010af64 @gow2 001f214c
void game_log(const char* fmt, ...) {
    char line[0x4050];
    va_list ap;
    va_start(ap, fmt);
    std::vsprintf(line, fmt, ap);
    va_end(ap);
    if (g_log_hook && g_log_hook(line)) return;
    log_printf("%s", line);
}

}  // namespace gowc::core
