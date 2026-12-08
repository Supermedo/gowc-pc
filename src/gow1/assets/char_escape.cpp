// SuperMedo God of War Collection PC � decompiled GOW1: boost::re_detail::lookup_default_collate_name, the
// POSIX collating-element names ("[[.space.]]", "[[.ch.]]") boost::regex knows without a locale.
#include "sdk/ps3std/string.h"

#include <new>

namespace gowc::assets {

// def_coll_names: the name of each character 0..127 (the index is the character), "" ends the list.
// The PS3 array holds string addresses; the port keeps native pointers (only this function reads it).
static const char* const k_def_coll_names[] = {   // @gow1 005346f8 @gow2 0056c65c
    "NUL", "SOH", "STX", "ETX", "EOT", "ENQ", "ACK", "alert", "backspace", "tab", "newline", "vertical-tab",
    "form-feed", "carriage-return", "SO", "SI", "DLE", "DC1", "DC2", "DC3", "DC4", "NAK", "SYN", "ETB", "CAN",
    "EM", "SUB", "ESC", "IS4", "IS3", "IS2", "IS1", "space", "exclamation-mark", "quotation-mark",
    "number-sign", "dollar-sign", "percent-sign", "ampersand", "apostrophe", "left-parenthesis",
    "right-parenthesis", "asterisk", "plus-sign", "comma", "hyphen", "period", "slash", "zero", "one", "two",
    "three", "four", "five", "six", "seven", "eight", "nine", "colon", "semicolon", "less-than-sign",
    "equals-sign", "greater-than-sign", "question-mark", "commercial-at", "A", "B", "C", "D", "E", "F", "G",
    "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    "left-square-bracket", "backslash", "right-square-bracket", "circumflex", "underscore", "grave-accent",
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q", "r", "s", "t", "u",
    "v", "w", "x", "y", "z", "left-curly-bracket", "vertical-line", "right-curly-bracket", "tilde", "DEL", "",
};

// def_multi_coll: the multi-character collating elements, "" ends the list.
static const char* const k_def_multi_coll[] = {   // @gow1 005348fc @gow2 0056c860
    "ae", "Ae", "AE", "ch", "Ch", "CH", "ll", "Ll", "LL", "ss", "Ss", "SS", "nj", "Nj", "NJ", "dz", "Dz",
    "DZ", "lj", "Lj", "LJ", "",
};

// @gow1 002d2438 @gow2 001f14f8  lookup_default_collate_name(name): a one-character string for a character name, the
// element itself for a multi-character one, else an empty string (constructed into *out).
ps3std::string* lookup_default_collate_name(ps3std::string* out, const ps3std::string* name) {
    for (u32 i = 0; *k_def_coll_names[i] != 0; ++i) {
        if (k_def_coll_names[i] == *name) return new (out) ps3std::string(1, char(i));
    }
    for (u32 i = 0; *k_def_multi_coll[i] != 0; ++i) {
        if (k_def_multi_coll[i] == *name) return new (out) ps3std::string(k_def_multi_coll[i]);
    }
    return new (out) ps3std::string();
}

}  // namespace gowc::assets
