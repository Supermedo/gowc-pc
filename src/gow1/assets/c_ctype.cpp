// SuperMedo God of War Collection PC - the C library's "C" locale character table (see c_ctype.h).
#include "gow1/assets/c_ctype.h"

namespace gowc::assets {

namespace {

constexpr u16 class_of(u32 c) {
    if (c >= 0x80) return 0;
    if (c == '\t') return kCtypeBlankCtl | kCtypeSpaceCtl | kCtypeCntrl;
    if (c >= '\n' && c <= '\r') return kCtypeSpaceCtl | kCtypeCntrl;
    if (c < 0x20 || c == 0x7f) return kCtypeCntrl;
    if (c == ' ') return kCtypeSpaceChar;
    if (c >= '0' && c <= '9') return kCtypeDigit | kCtypeXdigit;
    if (c >= 'A' && c <= 'F') return kCtypeUpper | kCtypeXdigit;
    if (c >= 'G' && c <= 'Z') return kCtypeUpper;
    if (c >= 'a' && c <= 'f') return kCtypeLower | kCtypeXdigit;
    if (c >= 'g' && c <= 'z') return kCtypeLower;
    return kCtypePunct;
}

struct Table {
    u16 bits[256];
    constexpr Table() : bits() {
        for (u32 c = 0; c < 256; ++c) bits[c] = class_of(c);
    }
};
constexpr Table k_table;

}  // namespace

u16 c_ctype(u8 c) {
    return k_table.bits[c];
}

}  // namespace gowc::assets
