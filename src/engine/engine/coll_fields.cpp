// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the collision records' named fields
// and the default collision level's resource tag / bitfield lookup (moved from src/gow1/engine/coll_record.cpp,
// see coll_fields.h).
#include "engine/engine/coll_fields.h"

#include <cstring>
#include <utility>

#include "sdk/libc.h"
#include "sdk/ps3std/exception.h"

namespace gowc::engine {

namespace {
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}
u16 load16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }
void store16(u8* p, u16 v) { *reinterpret_cast<be<u16>*>(p) = v; }
u32 load32(const u8* p) { return *reinterpret_cast<const be<u32>*>(p); }
void store32(u8* p, u32 v) { *reinterpret_cast<be<u32>*>(p) = v; }
u32 rotl(u32 v, u32 n) { return (v << n) | (v >> (32 - n)); }
be<u32>& level_word(void* level, u32 off) {
    return *reinterpret_cast<be<u32>*>(static_cast<u8*>(level) + off);
}
}  // namespace

// @gow1 0013d2b0 @gow2 0022f740  the default level keeps the first resource's tag
void level_note_resource(void* level, u32 tag) {
    if (!tag) return;
    if (u32(level_word(level, 0x1068))) return;
    level_word(level, 0x1068) = tag;
}

// @gow1 0013d9d0 @gow2 0022f88c  a named bitfield's byte offset in a material (its +0x3c plus the header)
u32 level_bitfield_offset(void* level, const char* name) {
    const u32 n = level_word(level, 0x106c);
    u8* fields = ptr<u8>(u32(level_word(level, 0x1070)));
    if (!n || !fields) return 0;
    for (u32 i = 0; i < n; ++i) {
        auto* f = reinterpret_cast<FieldDesc*>(fields + i * sizeof(FieldDesc));
        if (sdk::stricmp(name, f->name) == 0) return u32(f->a) + 0x18;
    }
    return 0;
}

// @gow1 001d3a3c @gow2 002c0c38  (GOW2: the same code, other registers)
void field_table_init(FieldTable* t, const FieldSrc* src, u32 n) {
    t->extra_count = n;
    if (n >= kFieldMax) ps3std::throw_length_error("vector<T> too long");
    t->fields.reserve(n);
    for (u32 i = 0; i < n; ++i) {
        FieldDesc d;
        std::memset(&d, 0, sizeof(d));
        std::strcpy(d.name, src[i].name);
        const u32 ty = u32(src[i].type);
        d.type = ty;
        if (ty == 0) std::memcpy(d.extra, src[i].rest, 12);
        else if (ty == 1) std::memcpy(d.extra, src[i].rest + 0x0c, 12);
        else if (ty == 2) std::memcpy(d.extra, src[i].rest + 0x18, 4);
        else if (ty == 3 || ty == 4)
            std::strcpy(reinterpret_cast<char*>(d.extra), reinterpret_cast<const char*>(&src[i]) + 0x40);
        std::memcpy(&d.a, src[i].rest + 0x34, 16);   // the source's +0x58
        t->fields.push_back(d);
        t->extra_count = u32(t->extra_count) + 1;
    }
}

// @gow1 001d3988 @gow2 002c0b98  a payload walked by the field table: types 0,1,2,4 swap a word; type 3 skips 0x18
void field_payload_swap(FieldTable* t, u8* p) {
    FieldDesc* f = t->fields.first.get();
    FieldDesc* last = t->fields.last.get();
    if (f == last) return;
    for (; f != last; ++f) {
        if (u32(f->b) != 0) continue;
        const u32 ty = u32(f->type);
        if (ty > 4) continue;
        if (ty == 3) {
            p += 0x18;
            continue;
        }
        swap32(p);
        p += 4;
    }
}

// @gow1 001d46e0 @gow2 002c18d4  a packed flag halfword: swapped, then rotated right one
void packed_flag_swap(u8* p) {
    u16 v = load16(p);
    v = static_cast<u16>(v >> 8 | v << 8);
    store16(p, static_cast<u16>((v >> 1) | (v << 15)));
}

// @gow1 001d48a0 @gow2 002c1b0c
void word3_swap(u8* p) { swap32s(p, 3); }

// @gow1 001d47d0 @gow2 002c1a3c  an 8-byte packed entry (the low bit of the first byte picks the layout)
void packed8_swap(u8* p) {
    if (p[0] & 1) {
        const u32 v = load32(p);
        u32 r11 = (v >> 24) | (rotl(v, 24) & 0x0000ff00) | (v << 24);
        u32 r0 = (rotl(v, 8) & 0x00ff0000) | r11;
        u32 r9 = rotl(v | 0x80000000u, 1) & 0x000000ff;
        r9 = rotl(r9, 31);
        r0 = rotl(r0, 6) & 0x7fffff80u;
        store32(p, r9 | r0);
        swap16(p + 4);
        return;
    }
    const u32 v = load32(p);
    store32(p, v & 0x7fffffff);
    store32(p, (v & 0x1fffffff) | (u32(p[0] & 6) << 28));
    swap16(p + 2);
    swap32(p + 4);
}

}  // namespace gowc::engine
