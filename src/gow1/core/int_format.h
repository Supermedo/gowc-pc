// SuperMedo God of War Collection PC - decompiled GOW1: the tiny shader-option formatter (int_format.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::core {
const char* int_format(const char* fmt, ...);   // 0x10b4fc
// 0x10b614: vsprintf into a second static buffer (0x562738 + 0x800); returns it
const char* string_format(const char* fmt, ...);
}  // namespace gowc::core
