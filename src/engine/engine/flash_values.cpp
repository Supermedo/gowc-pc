// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the Flash action interpreter's value
// stack pushes and value conversions (see flash_values.h). Moved from src/gow1/engine/flash_actions.cpp. The value copies come from each game's flash pools (GOW1 flash_alloc 0x17b9d8 / flash_free 0x17b878,
// five pools; GOW2 flash_alloc2 0x270f3c / flash_free2 0x270ce8, eight pools): the only difference in value_alloc,
// flash_value_free and value_text. float_to_text: GOW2 takes the sign from the float, GOW1 from its integer part.
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "engine/engine/flash_values.h"
#include "gow1/engine/name_hash.h"
#include "gowc/game.h"

extern "C" gowc::s32 fn_00321c88(const char* s, char** end, int base);   // sdk/ps3std/math_lib.cpp

namespace gowc::engine {

#if GOWC_GAME == 2
void* flash_alloc2(u32 size);   // src/gow2/engine/flash_display2.cpp
void flash_free2(void* p);
#endif

namespace {

enum : u32 { kText = 0, kFloat = 1, kBool = 5, kInt = 7 };

void* pools_alloc(u32 n) {
#if GOWC_GAME == 2
    return flash_alloc2(n);
#else
    return flash_alloc(n);
#endif
}

void pools_free(void* p) {
#if GOWC_GAME == 2
    flash_free2(p);
#else
    flash_free(p);
#endif
}

// fctiwz: toward zero, saturating (NaN gives the most negative)
s32 fctiwz(f32 v) {
    if (!(v > -2147483648.0f)) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    return s32(v);
}

void push_entry(FlashStack& st, u32 type) {
    FlashStackEntry& e = st.e[s32(st.count)];
    e.type = u16(type);
    e.off = u16(u32(st.top));
    st.count = s32(st.count) + 1;
}

// len bytes of src onto the stack's data: by words when src is word aligned (up to 3 bytes more), else by
// bytes; the data rounded up to 4 bytes
void push_data(FlashStack& st, const void* src, s32 len) {
    u8* const dst = st.data + u32(st.top);
    const auto* s = static_cast<const u8*>(src);
    if ((reinterpret_cast<std::uintptr_t>(src) & 3) == 0) {
        const s32 words = (len - 1) >> 2;
        if (words >= 0) std::memcpy(dst, s, u32(words + 1) * 4);
    } else if (len > 0) {
        std::memcpy(dst, s, u32(len));
    }
    st.top = u32(st.top) + (u32(len + 3) & ~3u);
}

}  // namespace

// @gow1 00173a74 @gow2 00268c9c  a float as text with up to 3 decimals (trailing zeros dropped), in the static
// buffer
const char* float_to_text(f32 f) {
    char* const buf = g_text_scratch.number;
    s32 ip = fctiwz(f);
    const f32 d = f - f32(ip);
    const f32 m = d * 1000.0f;
    s32 fr = fctiwz(m);
    bool neg = false;
#if GOWC_GAME == 2
    if (f < 0.0f) {
#else
    if (ip < 0) {
#endif
        ip = -ip;
        fr = -fr;
        neg = true;
    }
    s32 i = 0x1f;
    buf[i] = 0;
    if (fr != 0) {
        s32 v = fr;
        s32 q;
        do {
            q = v / 10;
            const s32 r = v - q * 10;
            if (r != 0 || i <= 0x1e) buf[--i] = char(r + 0x30);
            v = q;
        } while (q > 0);
        buf[--i] = '.';
    }
    s32 v = ip;
    s32 q;
    do {
        q = v / 10;
        buf[--i] = char(v - q * 10 + 0x30);
        v = q;
    } while (q > 0);
    if (neg) buf[--i] = '-';
    return buf + i;
}

// @gow1 00173dc0 @gow2 00269070
void push_bool(FlashStack& st, u32 v) {
    push_entry(st, kBool);
    *reinterpret_cast<be<u32>*>(st.data + u32(st.top)) = v;
    st.top = u32(st.top) + 4;
}

#if GOWC_GAME == 2
// @gow2 00269128  (GOW2 only) an int
void push_int(FlashStack& st, u32 v) {
    push_entry(st, kInt);
    *reinterpret_cast<be<u32>*>(st.data + u32(st.top)) = v;
    st.top = u32(st.top) + 4;
}
#endif

// @gow1 00173e1c @gow2 002690cc
void push_float(FlashStack& st, f32 v) {
    push_entry(st, kFloat);
    *reinterpret_cast<be<f32>*>(st.data + u32(st.top)) = v;
    st.top = u32(st.top) + 4;
}

// @gow1 00173ed4 @gow2 002691e0  len bytes of text (with its terminator); null pushes "(NULL)" (len unchanged)
void push_text(FlashStack& st, const char* src, s32 len) {
    push_entry(st, kText);
    if (!src) src = "(NULL)";
    push_data(st, src, len);
}

// @gow1 0017462c @gow2 00269a80  a value of any type pushed: text with its terminator ("(NULL)" for null), 4 bytes for
// floats, bools, ints and type 9, nothing for the rest
void push_value(FlashStack& st, u32 type, const void* v) {
    s32 len = 0;
    if (type <= 9 && ((1u << type) & 0x2a2)) {
        len = 4;
    } else if (type == kText) {
        if (!v) v = "(NULL)";
        len = s32(std::strlen(static_cast<const char*>(v))) + 1;
    }
    push_entry(st, type);
    if (len == 0) return;
    push_data(st, v, len);
}

// @gow1 0017419c @gow2 00269620
void* value_alloc(s32 n) { return pools_alloc(u32(n)); }

// @gow1 00174080 @gow2 00269498
void flash_value_free(void* v) {
    if (v) pools_free(v);
}

// @gow1 0017480c @gow2 00269c60  a value as text, a copy in the flash pools
char* value_text(u32 type, const void* v) {
    const char* s;
    switch (type) {
    case kText: s = v ? static_cast<const char*>(v) : ""; break;
    case kFloat: s = float_to_text(*static_cast<const be<f32>*>(v)); break;
    case 2: s = "0"; break;
    case kBool: s = u32(*static_cast<const be<u32>*>(v)) ? "true" : "false"; break;
    case kInt: s = int_to_text(s32(*static_cast<const be<s32>*>(v))); break;
    default: s = nullptr; break;   // the PS3 takes the length of address 0
    }
    auto* c = static_cast<char*>(value_alloc(s32(std::strlen(s) + 1)));
    std::strcpy(c, s);
    return c;
}

// @gow1 00174f74 @gow2 0026a4e8  a value as an int (text by the PS3 strtol in any base: "0xFF000000" stays
// 0xff000000, the DropShadowColor of the area titles)
s32 value_int(u32 type, const void* v) {
    switch (s32(type)) {
    case kFloat: return fctiwz(*static_cast<const be<f32>*>(v));
    case kBool: return u32(*static_cast<const be<u32>*>(v)) != 0;
    case kInt: return *static_cast<const be<s32>*>(v);
    case kText: {
        char* end;
        return fn_00321c88(static_cast<const char*>(v), &end, 0);   // the PS3 strtol (all 32 bits)
    }
    default: return 0;
    }
}

// @gow1 001773a4 @gow2 0026c414  (moved from src/gow1/flash/flash_inst_ops.cpp) the UTF-8 character at s[*at] (two- and three-byte forms; the index is moved to the
// sequence's last byte even when it runs past `len`, and then the lead byte itself is answered; other bytes
// from 0x80 on are answered as they are)
s32 utf8_char(const u8* s, s32* at, s32 len) {
    const s32 i = *at;
    const u32 b0 = s[i];
    u16 c = u16(b0);
    if (!(b0 & 0x80)) return c;
    if (u16(b0 - 0xc0) <= 0x1f) {
        *at = i + 1;
        if (len <= i + 1) return c;
        return s32(((b0 << 6) & 0x7c0) + (s[i + 1] & 0x3f));
    }
    if (u16(b0 - 0xe0) <= 0xf) {
        *at = i + 2;
        if (len <= i + 2) return c;
        c = u16(((b0 << 12) & 0xf000) + ((u32(s[i + 1]) << 6) & 0xfc0) + (s[i + 2] & 0x3f));
    }
    return c;
}

}  // namespace gowc::engine
