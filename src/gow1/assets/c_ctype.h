// SuperMedo God of War Collection PC - the C library's "C" locale character table as the boost::regex code
// in the assets range reads it inline.
//
// The PS3 code loads libc's _Ctype pointer (0x534a28, pointing at 0x47a79a: one big-endian u16 of class
// bits per character 0..255) and tests bits itself (isupper / tolower are macros). The PS3 pointer can't
// be followed in the port, so this is the same table as native data (checked against 0x47a798..0x47a99a).
#pragma once
#include "gowc/types.h"

namespace gowc::assets {

enum : u16 {
    kCtypeXdigit = 0x001,   // 0-9 A-F a-f
    kCtypeUpper = 0x002,
    kCtypeSpaceChar = 0x004,   // ' '
    kCtypePunct = 0x008,
    kCtypeLower = 0x010,
    kCtypeDigit = 0x020,
    kCtypeSpaceCtl = 0x040,    // \t \n \v \f \r
    kCtypeCntrl = 0x080,
    kCtypeBlankCtl = 0x400,    // \t
    // 0x100 / 0x200 (extra alpha / extra space classes) are set for no character in the "C" locale
};

u16 c_ctype(u8 c);   // _Ctype[c]

// tolower / toupper as the PS3 code inlines them: +0x20 for an upper-case letter, -0x20 for a lower-case one
inline u8 c_tolower(u8 c) { return (c_ctype(c) & kCtypeUpper) ? u8(c + 0x20) : c; }
inline u8 c_toupper(u8 c) { return (c_ctype(c) & kCtypeLower) ? u8(c - 0x20) : c; }

}  // namespace gowc::assets
