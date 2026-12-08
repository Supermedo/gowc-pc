// SuperMedo God of War Collection PC - decompiled GOW1: a tiny formatter for shader option strings.
// Copies the format into a static buffer, replacing each "%x" (any one character after '%') with the next
// int argument written as one digit (0..9) or two digits (10..99). Returns the buffer.
#include <cstdarg>
#include <cstdio>

#include <memory>
#include <new>

#include "gowc/types.h"
#include "sdk/ps3std/string.h"

extern "C" char g_00562738[];   // the static output buffer
extern "C" char g_00563738[];   // the unit's std::string (component.cpp reads it as a context)

namespace gowc::core {

// @gow1 0010b4fc @gow2 001f26e4
const char* int_format(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char* out = g_00562738;
    for (; *fmt; ++fmt) {
        if (*fmt != '%') {
            *out++ = *fmt;
            continue;
        }
        ++fmt;   // the conversion character
        s32 v = va_arg(ap, s32);
        if (v > 9) {
            *out++ = char('0' + v / 10);
            *out++ = char('0' + v % 10);
        } else {
            *out++ = char('0' + v);
        }
        if (!*fmt) break;
    }
    *out = 0;
    va_end(ap);
    return g_00562738;
}

// @gow1 0010b614 @gow2 001f27fc
const char* string_format(const char* fmt, ...) {
    char* out = g_00562738 + 0x800;
    out[0] = 0;
    va_list ap;
    va_start(ap, fmt);
    std::vsprintf(out, fmt, ap);   // @lib vsprintf 0x324b04
    va_end(ap);
    return out;
}

// the unit's std::string after the two buffers (0x563738)
// @gow1 0010b78c @gow2 001f2974
static void format_string_init_and_destruction(int initialize, int priority) {
    auto* str = reinterpret_cast<ps3std::basic_string<char>*>(g_00563738);   // s74: was g_00562738 + 0x1000, past that stub
    if (initialize == 1) {
        if (priority == 0xffff) new (str) ps3std::basic_string<char>();
    } else if (initialize == 0 && priority == 0xffff) {
        std::destroy_at(str);
    }
}
// @gow1 0010b870 @gow2 001f2a58
void format_string_static_init() { format_string_init_and_destruction(1, 0xffff); }
// @gow1 0010b860 @gow2 001f2a48
void format_string_static_term() { format_string_init_and_destruction(0, 0xffff); }

}  // namespace gowc::core
