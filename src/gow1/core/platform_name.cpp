// SuperMedo God of War Collection PC - decompiled GOW1 (P02): the global std::string at 0x5626dc (built
// from "") and the fix-up that swaps a "****" placeholder in it, found case-insensitively, for "_ps3".
#include <memory>
#include <new>

#include "gowc/types.h"
#include "sdk/libc.h"
#include "sdk/ps3std/string.h"

extern "C" gowc::u8 g_005626dc[];

namespace gowc::core {

using string = ps3std::basic_string<char>;

static int lower(char c) { return (c >= 'A' && c <= 'Z') ? c + 0x20 : u8(c); }   // the ctype table at 0x534a28

// @gow1 00103e34 @gow2 001deb6c
void replace_platform_placeholder(string* s) {
    const char* pat = "****";
    const u32 patlen = 4;
    const char* data = s->data();
    u32 size = s->size();
    if (size == 0 || patlen > size) return;
    // find: scan for the first pattern char (lowered), then compare the rest case-insensitively
    u32 left = size - patlen + 1;
    for (const char* p = data; left;) {
        const char* hit = nullptr;
        for (const char* q = p; left; ++q, --left)
            if (lower(*q) == lower(pat[0])) { hit = q; break; }
        if (!hit) return;
        if (sdk::strnicmp(hit, pat, patlen) == 0) {
            s->replace(u32(hit - data), 4, "_ps3", 4);
            return;
        }
        --left;
        p = hit + 1;
    }
}

// @gow1 00104640 @gow2 001df378 @gow1 00104b44 @gow2 001df87c  a copy of a name with its "****" placeholder swapped for "_ps3" (basic_string(name.c_str())
// inlined, then the fix-up)
void platform_name_copy(string* out, const string* name) {
    new (out) string(name->c_str());
    replace_platform_placeholder(out);
}

// @gow1 0010405c @gow2 001ded94
static void platform_name_init_and_destruction(int initialize, int priority) {
    auto* s = reinterpret_cast<string*>(g_005626dc);
    if (initialize == 1) {
        if (priority != 0xffff) return;
        new (s) string("");
        replace_platform_placeholder(s);
    } else if (initialize == 0 && priority == 0xffff) {
        std::destroy_at(s);
    }
}
// @gow1 00104140 @gow2 001dee78
void platform_name_static_init() { platform_name_init_and_destruction(1, 0xffff); }
// @gow1 00104130 @gow2 001dee68
void platform_name_static_term() { platform_name_init_and_destruction(0, 0xffff); }

}  // namespace gowc::core

