// SuperMedo God of War Collection PC - string helpers after memmove (strchr/strstr/strtok/…).
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gowc/types.h"

namespace gowc::ps3std {

// @gow1 0031ea30 @gow2 0036d7e8
u32 strcspn_impl(const char* s, const char* reject) {
    if (!s) return 0;
    if (!reject) return u32(std::strlen(s));
    u32 i = 0;
    for (; s[i]; ++i) {
        for (const char* r = reject; *r; ++r) {
            if (s[i] == *r) return i;
        }
    }
    return i;
}

// @gow1 0031eb70 @gow2 0036d928
char* strchr_impl(const char* s, u32 c) {
    if (!s) return nullptr;
    u8 ch = u8(c & 0xff);
    for (;; ++s) {
        if (u8(*s) == ch) return const_cast<char*>(s);
        if (*s == 0) return ch == 0 ? const_cast<char*>(s) : nullptr;
    }
}

// @gow1 0031ecbc @gow2 0036da74
char* strstr_impl(const char* hay, const char* needle) {
    if (!hay || !needle) return nullptr;
    if (!*needle) return const_cast<char*>(hay);
    for (const char* p = hay; *p; ++p) {
        const char* a = p;
        const char* b = needle;
        while (*a && *b && *a == *b) {
            ++a;
            ++b;
        }
        if (!*b) return const_cast<char*>(p);
    }
    return nullptr;
}

// @lib gow1 0031ed68 strtok @lib gow2 0036db20 strtok
char* strtok_impl(char* s, const char* delim) { return std::strtok(s, delim); }

// Later copy used by strtok / iostream (0x32d0f0).
// @lib gow1 0032d0f0 strspn @lib gow2 0037bea8 strspn
u32 strspn_impl(const char* s, const char* accept) {
    return s ? u32(std::strspn(s, accept ? accept : "")) : 0;
}

// @lib gow1 0031eaa0 atoi @lib gow2 0036d858 atoi
s32 atoi_impl(const char* s) { return s ? s32(std::atoi(s)) : 0; }

// @lib gow1 0031ee4c strtoul @lib gow2 0036dc04 strtoul
u32 strtoul_impl(const char* s, char** end, s32 base) {
    return u32(std::strtoul(s ? s : "", end, base));
}

// String getc/ungetc style helper used by scanf.
// @gow1 0031e98c @gow2 0036d744
u32 scan_getc(u8** pp, u32 /*unused*/, s32 do_get) {
    u8* p = *pp;
    if (do_get == 0) {
        *pp = p - 1;
        return 0;
    }
    if (*p == 0) return 0xffffffffu;
    *pp = p + 1;
    return u32(*p);
}

}  // namespace gowc::ps3std

extern "C" {
gowc::u32 fn_0031ea30(const char* s, const char* reject) {
    return gowc::ps3std::strcspn_impl(s, reject);
}
char* fn_0031eb70(const char* s, gowc::u32 c) { return gowc::ps3std::strchr_impl(s, c); }
char* fn_0031ecbc(const char* hay, const char* needle) {
    return gowc::ps3std::strstr_impl(hay, needle);
}
char* fn_0031ed68(char* s, const char* delim) { return gowc::ps3std::strtok_impl(s, delim); }

// @lib gow1 0031e9cc sscanf @lib gow2 0036d784 sscanf
gowc::s32 fn_0031e9cc(const char* s, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    gowc::s32 r = gowc::s32(std::vsscanf(s, fmt, ap));
    va_end(ap);
    return r;
}

gowc::s32 fn_0031eaa0(const char* s) { return gowc::ps3std::atoi_impl(s); }
gowc::u32 fn_0031ee4c(const char* s, char** end, gowc::s32 base, gowc::u32* /*err*/) {
    return gowc::ps3std::strtoul_impl(s, end, base);
}
gowc::u32 fn_0031e98c(gowc::u8** pp, gowc::u32 a, gowc::s32 do_get) {
    return gowc::ps3std::scan_getc(pp, a, do_get);
}
gowc::u32 fn_0032d0f0(const char* s, const char* accept) {
    return gowc::ps3std::strspn_impl(s, accept);
}
}
