// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath lex_test_id (0x314db4).
// Classifies an NCName as a keyword (or/and/axes/node types) or leaves it as lex_ncname (0x1c).
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

// Keyword table: lex values 0x25..0x39, matching the TOC strings used by the binary.
static const char* const kKeywords[] = {
    "or",                     // 0x25
    "and",                    // 0x26
    "mod",                    // 0x27
    "div",                    // 0x28
    "ancestor",               // 0x29
    "ancestor-or-self",       // 0x2a
    "attribute",              // 0x2b
    "child",                  // 0x2c
    "descendant",             // 0x2d
    "descendant-or-self",     // 0x2e
    "following",              // 0x2f
    "following-sibling",      // 0x30
    "namespace",              // 0x31
    "parent",                 // 0x32
    "preceding",              // 0x33
    "preceding-sibling",      // 0x34
    "self",                   // 0x35
    "processing-instruction", // 0x36
    "comment",                // 0x37
    "node",                   // 0x38
    "text",                   // 0x39
};

enum : s32 {
    kLexOParen = 0x10,
    kLexNcName = 0x1c,
    kLexOr = 0x25,
    kLexText = 0x39,
};

// Returns the keyword lex value, or lex_ncname (0x1c). `next_lex` is the look-ahead token class;
// "text" is only a keyword when followed by '('.
// @gow1 00314db4 @gow2 0036528c
s32 lex_test_id(const char* text, u32 len, s32 next_lex) {
    if (!text) return kLexNcName;
    auto* buf = static_cast<char*>(mem::alloc(len + 1));
    std::memcpy(buf, text, len);
    buf[len] = 0;

    s32 result = kLexNcName;
    for (s32 lex = kLexOr; lex <= kLexText; ++lex) {
        if (std::strcmp(buf, kKeywords[lex - kLexOr]) != 0) continue;
        if (lex == kLexText && next_lex != kLexOParen) {
            result = kLexNcName;
            break;
        }
        result = lex;
        break;
    }
    mem::free_checked(buf);
    return result;
}

}  // namespace gowc::xpath
