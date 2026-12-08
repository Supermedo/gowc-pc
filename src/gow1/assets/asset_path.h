// SuperMedo God of War Collection PC - decompiled GOW1: asset-name normalisation / data-root paths
// (assets/asset_path.cpp).
#pragma once
#include "gowc/types.h"
#include "sdk/ps3std/string.h"

namespace gowc::assets {

using string = ps3std::basic_string<char>;

// both construct *out (it is the caller's return slot)
string* asset_name_normalize(string* out, const string* name);   // 0x1101f8
string* asset_platform_path(string* out, const string* name);    // 0x109c98
string* asset_data_path(string* out, const string* name);        // 0x108de4 a host path as "$/..."

}  // namespace gowc::assets

namespace gowc::assets {
// printf into a new std::string at out (a 0x800-byte stack buffer, as on the PS3)
string* string_printf(string* out, const char* fmt, ...);   // 0x10baf4
// the loaders' timing log (both log hooks, else printed twice)
void debug_log(const char* fmt, ...);   // 0x10b2c4
string* vec3_to_string(string* out, const be<f32>* v);   // 0x1025e8 "%f %f %f"
void vec3_from_string(be<f32>* v, const string* s);      // 0x10265c / 0x102710
// string helpers (string_utils.cpp; no callers in this build)
string* string_replace_all(string* out, const string* s, const string* from, const string* to);   // 0x10bf58
string* string_after_last(string* out, const string* s, char sep);    // 0x10c678
string* string_before_last(string* out, const string* s, char sep);   // 0x10cd60
string* string_trim(string* out, const string* s);                    // 0x10d380
string* string_empty(string* out);                                     // 0x110664
string* path_extension(string* out, const string* path);               // 0x110878 (throws without a '.')
string* path_strip_extension(string* out, const string* path);   // 0x10fbf0
string* path_join(string* out, const string* dir, const string* name);   // 0x110d18
string* path_directory(string* out, const string* path);               // 0x11168c
}  // namespace gowc::assets

namespace gowc::assets {
// CFileUtils::LoadFileAsString: body cleared, then the whole file at path (a PS3 path) as a C string; the
// file size, or -1 when it could not be opened (logged unless it does not exist)
s64 load_file_as_string(const char* path, string* body);   // 0x111a78
}  // namespace gowc::assets
