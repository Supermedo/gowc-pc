// SuperMedo God of War Collection PC - decompiled GOW1: the game's log output.
#pragma once
#include "gowc/types.h"

namespace gowc::core {

// a hook that may take every log line first (0x562730); when it is unset or returns 0 the line is printed
extern bfn<s32(const char* line)> g_log_hook;

// printf (0x324670): the C library's, to the program's standard output
s32 log_printf(const char* fmt, ...);
// formats into a 16 KB buffer and hands it to the hook, else prints it (0x10af64)
void game_log(const char* fmt, ...);

}  // namespace gowc::core
