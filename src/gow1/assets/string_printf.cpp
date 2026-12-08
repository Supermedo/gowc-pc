// SuperMedo God of War Collection PC - decompiled GOW1: printf into a std::string.
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <new>

#include "gow1/assets/asset_path.h"
#include "gow1/core/log.h"

namespace gowc::assets {

// @gow1 0010baf4 @gow2 001f2cdc  vsprintf (0x324b04) into a 0x800-byte stack buffer, then out constructed from it
string* string_printf(string* out, const char* fmt, ...) {
    char buf[0x800];
    va_list ap;
    va_start(ap, fmt);
    std::vsprintf(buf, fmt, ap);
    va_end(ap);
    new (out) string();
    out->assign(buf);
    return out;
}

}  // namespace gowc::assets

namespace gowc::assets {

// the second log hook, next to core::g_log_hook (0x562730); nothing in the game sets it
bfn<s32(const char* line)> g_log_hook_first;   // @gow1 00562734

// @gow1 0010b2c4 @gow2 001f24ac  @gow1 0010b028 @gow2 001f2210 (the same code)  the asset loaders' timing / debug log: the line formatted (16 KB buffer) and given to
// g_log_hook_first, else printed; then formatted again and given to core::g_log_hook, else printed (so with
// no hooks set the line is printed twice, as on the PS3)
void debug_log(const char* fmt, ...) {
    char line[0x4010];
    va_list ap;
    va_start(ap, fmt);
    va_list ap2;
    va_copy(ap2, ap);
    std::vsprintf(line, fmt, ap);
    if (!(g_log_hook_first && g_log_hook_first(line))) core::log_printf("%s", line);
    std::vsprintf(line, fmt, ap2);
    va_end(ap2);
    va_end(ap);
    if (core::g_log_hook && core::g_log_hook(line)) return;
    core::log_printf("%s", line);
}


// @gow1 0010b188 @gow2 001f2370  debug_log with a va_list (not called): the same two hooks, the list formatted twice
void debug_vlog(const char* fmt, va_list ap) {
    char line[0x4010];
    va_list ap2;
    va_copy(ap2, ap);
    std::vsprintf(line, fmt, ap);
    if (!(g_log_hook_first && g_log_hook_first(line))) core::log_printf("%s", line);
    std::vsprintf(line, fmt, ap2);
    va_end(ap2);
    if (core::g_log_hook && core::g_log_hook(line)) return;
    core::log_printf("%s", line);
}

// @gow1 0010b428 @gow2 001f2610  reverse a C string in place (xor swaps from both ends; null or "" left alone)
char* str_reverse(char* s) {
    if (!s || !*s) return s;
    char* p = s;
    char* q = s + std::strlen(s) - 1;
    while (p < q) {
        *p ^= *q;
        *q ^= *p;
        *p ^= *q;
        ++p;
        --q;
    }
    return s;
}

}  // namespace gowc::assets

#include <cstdio>

namespace gowc::assets {

// @gow1 001025e8 @gow2 00193064  "%f %f %f" of a vector (no caller in this build)
string* vec3_to_string(string* out, const be<f32>* v) {
    return string_printf(out, "%f %f %f", f64(f32(v[0])), f64(f32(v[1])), f64(f32(v[2])));
}

// @gow1 0010265c @gow2 001930d8  @gow1 00102710 @gow2 0019318c  a vector read back with sscanf "%f %f %f" (fields not matched keep their
// values; no caller in this build)
void vec3_from_string(be<f32>* v, const string* s) {
    f32 x = v[0], y = v[1], z = v[2];
    std::sscanf(s->c_str(), "%f %f %f", &x, &y, &z);
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

}  // namespace gowc::assets
