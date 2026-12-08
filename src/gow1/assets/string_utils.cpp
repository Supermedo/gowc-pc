// SuperMedo God of War Collection PC - decompiled GOW1: small std::string helpers of the asset code: replace-all, the parts around the last separator, whitespace trim. Nothing in this build calls
// them; each returns its result in `out` (constructed here). The library members they inlined (find, rfind,
// find_first_not_of / find_last_not_of over " \t\n\r", the substring constructor) are written as the loops
// they are.
#include <new>

#include "gow1/assets/asset_path.h"
#include "gow1/assets/c_ctype.h"

namespace gowc::assets {

namespace {

constexpr char kSpace[4] = {' ', '\t', '\n', '\r'};   // 0x482bc8

bool is_space(char c) {
    for (char s : kSpace)
        if (s == c) return true;
    return false;
}

}  // namespace

// @gow1 0010bf58 @gow2 001f3140  out = s with every `from` replaced by `to`, the search going on after each replacement
string* string_replace_all(string* out, const string* s, const string* from, const string* to) {
    new (out) string(*s);
    u32 pos = 0;
    while ((pos = out->find(*from, pos)) != string::npos) {
        out->replace(pos, from->size(), *to);
        pos += to->size();
    }
    return out;
}

// @gow1 0010c678 @gow2 001f3860  what follows the last `sep` (all of s when there is none)
string* string_after_last(string* out, const string* s, char sep) {
    const u32 p = s->rfind(sep);
    if (p == string::npos) new (out) string(*s);
    else new (out) string(*s, p + 1, string::npos);
    return out;
}

// @gow1 0010cd60 @gow2 001f3f48  what precedes the last `sep` (all of s when there is none)
string* string_before_last(string* out, const string* s, char sep) {
    const u32 p = s->rfind(sep);
    if (p == string::npos) new (out) string(*s);
    else new (out) string(*s, 0, p);
    return out;
}

// @gow1 0010d380 @gow2 001f4568  s without leading and trailing spaces, tabs and line breaks (s itself when it is all
// whitespace)
string* string_trim(string* out, const string* s) {
    string copy(*s);
    const u32 n = copy.size();
    const char* p = copy.c_str();
    u32 first = 0;
    while (first < n && is_space(p[first])) ++first;
    u32 last = n;
    while (last != 0 && is_space(p[last - 1])) --last;
    if (first < n && last != 0) new (out) string(copy, first, last - first);
    else new (out) string(*s);
    return out;
}

// @gow1 00110664 @gow2 00206aa4  an empty string (constructed from the empty literal at 0x482c28)
string* string_empty(string* out) {
    new (out) string("");
    return out;
}

// @gow1 00110878 @gow2 00206cb8  the extension from the last '.' on (the dot included); with no dot the substring start is
// npos, past the end, and the library throws out_of_range
string* path_extension(string* out, const string* path) {
    new (out) string(*path, path->rfind('.'), string::npos);
    return out;
}

// @gow1 0010fbf0 @gow2 00206030  the path without its extension (up to the last '.'; all of it when there is none)
string* path_strip_extension(string* out, const string* path) {
    const u32 p = path->rfind('.');
    if (p == string::npos) new (out) string(*path);
    else new (out) string(*path, 0, p);
    return out;
}

// @gow1 00110d18 @gow2 00207158  dir and name joined with a '/' unless dir is empty or already ends in '/' or '\\'
string* path_join(string* out, const string* dir, const string* name) {
    new (out) string(*dir);
    const u32 n = out->size();
    if (n != 0) {
        const char last = out->c_str()[n - 1];
        if (last != '/' && last != '\\') out->append("/");
    }
    out->append(*name);
    return out;
}

// @gow1 0011168c @gow2 00207acc  the directory part of a path, up to and including its last '/' or '\\' (all of it when
// there is none)
string* path_directory(string* out, const string* path) {
    new (out) string(*path);
    const u32 n = out->size();
    for (u32 i = n; i != 0; --i) {
        const char c = out->c_str()[i - 1];
        if (c == '/' || c == '\\') {
            if (i < n) out->erase(i);
            break;
        }
    }
    return out;
}

// @gow1 0016633c @gow2 0025c068  case-insensitive compare of two C strings up to the end of either (1: equal so far, 0: a
// difference). The PS3 code folds a character when libc's _Ctype pointer (0x534a28 -> 0x47a79a) marks it
// lower case, indexing by the signed char: for bytes 0x80..0xff it reads the 256 bytes in front of the table,
// whose 0x10 bit is set for the bytes listed in kFoldHigh (checked against GOW1 0x47a69a..0x47a799).
s32 cstr_iequal_prefix(const char* a, const char* b) {
    static constexpr u8 kFoldHigh[] = {0xbc, 0xbf, 0xc0, 0xc2, 0xc3, 0xc4, 0xc7, 0xc8, 0xca, 0xcc, 0xd0, 0xd2,
                                       0xd5, 0xd6, 0xdc, 0xdd, 0xde, 0xdf, 0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6};
    auto lower = [](s32 c) {
        if (c >= 0) return (c_ctype(u8(c)) & kCtypeLower) != 0;
        for (u8 h : kFoldHigh)
            if (h == u8(c)) return true;
        return false;
    };
    for (;;) {
        s32 ca = s8(*a++);
        if (ca == 0) return 1;
        s32 cb = s8(*b++);
        if (cb == 0) return 1;
        if (lower(ca)) ca -= 0x20;
        if (lower(cb)) cb -= 0x20;
        if (ca != cb) return 0;
    }
}

}  // namespace gowc::assets
