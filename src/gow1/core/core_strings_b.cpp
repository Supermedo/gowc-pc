// SuperMedo God of War Collection PC - decompiled GOW1: two small std::string makers
// of the core unit: a name made from C text with its "****" placeholder swapped for "_ps3"
// (platform_name.cpp), and a four-character code as an upper-case string.
#include <new>

#include "gowc/types.h"
#include "gow1/assets/c_ctype.h"
#include "sdk/ps3std/string.h"

namespace gowc::core {

using string = ps3std::basic_string<char>;

void replace_platform_placeholder(string* s);   // platform_name.cpp 0x103e34

// basic_string(name) inlined, then the fix-up (platform_name_copy 0x104640 does the same from a string)
// @gow1 00104150 @gow2 001dee88
void platform_name_make(string* out, const char* name) {
    new (out) string(name);
    replace_platform_placeholder(out);
}

// A four-character code (high byte first) as a string of five: the four characters upper-cased through the
// C ctype table, then a zero kept inside the string (its size stays 5)
// @gow1 0010b880 @gow2 001f2a68
string* fourcc_string(string* out, u32 code) {
    new (out) string(5, ' ');
    (*out)[0] = char(assets::c_toupper(u8(code >> 24)));
    (*out)[1] = char(assets::c_toupper(u8(code >> 16)));
    (*out)[2] = char(assets::c_toupper(u8(code >> 8)));
    (*out)[3] = char(assets::c_toupper(u8(code)));
    (*out)[4] = 0;
    return out;
}

}  // namespace gowc::core
