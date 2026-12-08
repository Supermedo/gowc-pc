// SuperMedo God of War Collection PC - decompiled GOW1: CRC-32 of names.
#include "gow1/core/crc32.h"

#include "gow1/game/std_string.h"

namespace gowc::crc {

namespace {
constexpr u32 entry(u32 i) {
    for (int k = 0; k < 8; ++k) i = (i & 1) ? (i >> 1) ^ 0xedb88320u : i >> 1;
    return i;
}
struct Table {
    u32 v[256];
    constexpr Table() : v() {
        for (u32 i = 0; i < 256; ++i) v[i] = entry(i);
    }
};
constexpr Table kTable;
static_assert(kTable.v[1] == 0x77073096 && kTable.v[3] == 0x990951ba, "matches the table at 0x493148");
}  // namespace

// The PS3 build stores the table as data; it is the standard one, so the port computes it at compile time.
const u32 g_crc32_table[256] = {   // @gow1 00493148 @gow2 004d58f8
#define R(i) kTable.v[i], kTable.v[i + 1], kTable.v[i + 2], kTable.v[i + 3]
#define R16(i) R(i), R(i + 4), R(i + 8), R(i + 12)
    R16(0), R16(16), R16(32), R16(48), R16(64), R16(80), R16(96), R16(112),
    R16(128), R16(144), R16(160), R16(176), R16(192), R16(208), R16(224), R16(240),
#undef R16
#undef R
};

// @gow1 00446b04 @gow2 0048be84
u32 crc32_string(const char* s) {
    if (!s || !*s) return 0;
    u32 crc = 0xffffffff;
    for (; *s; ++s) crc = (crc >> 8) ^ g_crc32_table[(crc ^ u8(*s)) & 0xff];
    return ~crc;
}

// @gow1 0020e5f0 @gow2 00164070
u32 crc32_name(const char* s) {
    u32 crc = 0xffffffffu;
    if (!s || !*s)
        return crc;
    for (; *s; ++s) {
        u32 x = (crc ^ u8(*s)) & 0xff;
        for (int bit = 0; bit < 8; ++bit)
            x = (x & 1) ? (x >> 1) ^ 0xedb88320u : x >> 1;
        crc = x ^ (crc >> 8);
    }
    return crc;
}

// @gow1 002bdff8 @gow2 001de848
// QUIRK: the byte is sign-extended before the xor, so a character >= 0x80 indexes before the table; the
// names hashed with it are ASCII.
u32 crc32_name_table(const char* s) {
    if (!*s)
        return 0;
    u32 crc = 0xffffffffu;
    for (; *s; ++s)
        crc = (crc >> 8) ^ g_crc32_table[(crc ^ u32(s32(s8(*s)))) & 0xff];
    return ~crc;
}

// the same over the upper-cased name (ctype: a lower-case letter loses 0x20)
// @gow1 002be050 @gow2 001de8a0
u32 crc32_name_upper(const char* s) {
    if (!*s)
        return 0;
    u32 crc = 0xffffffffu;
    for (; *s; ++s) {
        s8 c = s8(*s);
        if (c >= 'a' && c <= 'z') c = s8(c - 0x20);
        crc = (crc >> 8) ^ g_crc32_table[(crc ^ u32(s32(c))) & 0xff];
    }
    return ~crc;
}

// @gow1 002bdf90 @gow2 001de7e0
u32 crc32_bytes(const void* data, s32 len) {
    if (len <= 0) return 0;
    u32 crc = 0xffffffffu;
    const auto* p = static_cast<const u8*>(data);
    for (s32 i = 0; i < len; ++i)
        crc = (crc >> 8) ^ g_crc32_table[(crc ^ u32(s32(s8(p[i])))) & 0xff];
    return ~crc;
}

// @gow1 002be0d8 @gow2 001de928
u32 crc32_std_string(const void* std_string) {
    const auto* s = static_cast<const game::StdString*>(std_string);
    return crc32_bytes(s->myptr(), s32(u32(s->size)));
}

}  // namespace gowc::crc
