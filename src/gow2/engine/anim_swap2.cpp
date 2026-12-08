// SuperMedo God of War Collection PC - decompiled GOW2: byte order of animation data (GOW1:
// src/gow1/engine/anim_swap.cpp, not built for gow2). GOW2's layout, as far as the swapper reads it:
//   record   +0x08/+0x0c/+0x14 words, +0x10 u16 entry count, +0x12 u16 group count, +0x18 group offsets, then
//            8-byte entries (+0 u16, +4 word; GOW1: 4 bytes, one u16)
//   group    +0x00/+0x04/+0x10/+0x2c/+0x30 words, +0x08 flags (0x20000: no animations), +0x0c count,
//            +0x34 animation offsets (GOW1 +0x30); a group record has one more word (+8) before the group
//   anim     0x60-byte header (+0x08 channel count; u16s at +0x18..+0x1e), then 0x10-byte channels
//   channel  +0x00 byte (0x10: keys without data), +0x02 key count, +0x06 element size, +0x08 key table offset
//   key      12 bytes; its data at key + (key[3] << 16) + (bits 14-15 of u16 +8) << 16 + u16 +0xa (18 bits
//            below the high byte; GOW1 16). GOW2 has no "BHAbossKill" wrap of GOW1.
#include <utility>

#include "gowc/types.h"

extern "C" {
extern gowc::u8 g_006b9acc[];   // GOW2 0x6b9acc: the descriptor a key without its own uses (data_static_init.cpp)
}

namespace gowc::engine {

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
u16 rd16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }
u32 rd32(const u8* p) { return *reinterpret_cast<const be<u32>*>(p); }

// data at base + 18-bit offset: bits 14-15 of 'hi' are bits 16-17, 'lo' the rest
u8* offset18(u8* base, u16 hi, u16 lo) { return base + (((u32(hi) << 2) & 0x30000) | lo); }

// a descriptor: +0 n, +1 elements per item, +2 u16 data offset, +4 n u16s
void swap_descriptor(u8* d) {
    swap16(d + 2);
    const u32 n = d[0];
    for (u32 i = 0; i < n; ++i) swap16(d + 4 + 2 * i);
}

void swap_run(u8* p, u32 n, u32 elem) {
    if (elem == 2) {
        for (u32 i = 0; i < n; ++i) swap16(p + 2 * i);
    } else if (elem == 4) {
        for (u32 i = 0; i < n; ++i) swap32(p + 4 * i);
    }
}

// the channel header fields swapped in both directions
void swap_channels(u8* anim, u32 count) {
    for (u32 i = 0; i < count; ++i) {
        u8* c = anim + 0x60 + i * 0x10;
        swap32(c + 0x08);
        swap16(c + 0x02);
        swap16(c + 0x04);
        swap32(c + 0x0c);
        swap16(c + 0x06);
    }
}

void swap_key_fields(u8* key) {
    swap16(key + 0x0);
    swap16(key + 0x4);
    swap16(key + 0x6);
    swap16(key + 0x8);
    swap16(key + 0xa);
}

void swap_key_to_native(u8* key, u32 elem) {
    swap_key_fields(key);
    u8* base = key + (u32(key[3]) << 16);
    const u16 count = rd16(key + 4);
    if (count != 0) {
        if (count == 0xffff && rd16(key + 6) == 0xffff) return;   // an empty key
        const u8* desc = g_006b9acc;
        if (key[2] & 2) {
            u8* d = offset18(base, rd16(key + 8), rd16(key + 0xa));
            swap_descriptor(d);
            desc = d;
        }
        if (elem <= 1) return;
        if (key[2] & 1) {
            if (elem == 2) return;
            elem >>= 1;
        }
        swap_run(offset18(base, rd16(key + 8), rd16(key + 0xa)) + rd16(desc + 2), u32(count) * desc[1], elem);
        return;
    }

    // a segment track: +0 segments of half-size elements, +1 segments in all, +2 the 8-byte segments (+0 count,
    // +4 / +6 the data offset), then its descriptor
    u8* t = offset18(base, rd16(key + 8), rd16(key + 0xa));
    const u32 total = t[1];
    for (u32 s = 0; s < total; ++s) {
        u8* seg = t + 2 + 8 * s;
        swap16(seg + 0);
        swap16(seg + 2);
        swap16(seg + 4);
        swap16(seg + 6);
    }
    const u8* desc = g_006b9acc;
    if (key[2] & 2) {
        u8* d = t + 2 + t[1] * 8;
        swap_descriptor(d);
        desc = d;
    }
    const u32 halves = t[0];
    const u32 all = t[1];
    const u8* segs = t + 2;
    for (u32 s = 0; s < halves; ++s) {
        if (elem <= 2) continue;
        const u8* seg = segs + 8 * s;
        swap_run(offset18(base, rd16(seg + 4), rd16(seg + 6)) + rd16(desc + 2), u32(rd16(seg)) * desc[1], elem >> 1);
    }
    for (u32 s = halves; s < all; ++s) {
        if (elem <= 1) continue;
        const u8* seg = segs + 8 * s;
        swap_run(offset18(base, rd16(seg + 4), rd16(seg + 6)) + rd16(desc + 2), u32(rd16(seg)) * desc[1], elem);
    }
}

}  // namespace

// @gow2 00224b74  a record entry: its u16 and its word
void anim_entry_swap2(u8* e, s32) {
    swap32(e + 4);
    swap16(e + 0);
}

// @gow2 00224fc8  GOW1 anim_swap 0x1327fc over GOW2's layout
void anim_swap2(u8* anim, s32 to_native) {
    for (u32 off : {0x00u, 0x04u, 0x0cu, 0x10u, 0x14u}) swap32(anim + off);
    for (u32 off : {0x18u, 0x1au, 0x1cu, 0x1eu}) swap16(anim + off);
    for (u32 off : {0x20u, 0x3cu, 0x40u}) swap32(anim + off);
    for (u32 i = 0; i < 7; ++i) swap32(anim + 0x44 + 4 * i);

    if (to_native) {
        swap32(anim + 0x08);
        const u32 count = rd32(anim + 0x08);
        swap_channels(anim, count);
        for (u32 i = 0; i < rd32(anim + 0x08); ++i) {
            u8* c = anim + 0x60 + i * 0x10;
            const u32 keys = rd16(c + 0x02);
            for (u32 j = 0; j < keys; ++j) {
                u8* key = anim + rd32(c + 0x08) + 12 * j;
                if (c[0] == 0x10) swap_key_fields(key);   // keys without data
                else swap_key_to_native(key, rd16(c + 0x06));
            }
        }
        return;
    }
    // back to file order: the keys' first u16 (all fields of data-less keys) and the headers
    const u32 count = rd32(anim + 0x08);
    for (u32 i = 0; i < count; ++i) {
        u8* c = anim + 0x60 + i * 0x10;
        const u32 keys = rd16(c + 0x02);
        for (u32 j = 0; j < keys; ++j) {
            u8* key = anim + rd32(c + 0x08) + 12 * j;
            if (c[0] == 0x10) swap_key_fields(key);
            else swap16(key);
        }
    }
    swap_channels(anim, rd32(anim + 0x08));
    swap32(anim + 0x08);
}

// @gow2 00225bb8  GOW1 anim_group_swap 0x1333fc: one more word (+0x30), the animation offsets at +0x34
void anim_group_swap2(u8* group, s32 to_native) {
    for (u32 off : {0x00u, 0x04u, 0x10u, 0x2cu, 0x30u}) swap32(group + off);
    if (to_native) {
        swap32(group + 0x0c);
        const u32 count = rd32(group + 0x0c);
        for (u32 i = 0; i < count; ++i) swap32(group + 0x34 + 4 * i);
        swap32(group + 0x08);
        if (rd32(group + 0x08) & 0x20000) return;
        for (u32 i = 0; i < rd32(group + 0x0c); ++i) anim_swap2(group + rd32(group + 0x34 + 4 * i), to_native);
        return;
    }
    if (!(rd32(group + 0x08) & 0x20000)) {
        const u32 count = rd32(group + 0x0c);
        for (u32 i = 0; i < count; ++i) anim_swap2(group + rd32(group + 0x34 + 4 * i), 0);
    }
    swap32(group + 0x08);
    const u32 count = rd32(group + 0x0c);
    for (u32 i = 0; i < count; ++i) swap32(group + 0x34 + 4 * i);
    swap32(group + 0x0c);
}

// @gow2 00225ec4  a group record: its word +8, then the group at +0xc (GOW1 anim_record_group_swap 0x1336d8: +8)
void anim_record_group_swap2(u8* record, s32 to_native) {
    swap32(record + 8);
    anim_group_swap2(record + 0xc, to_native);
}

// @gow2 00225ef8  GOW1 anim_record_swap 0x1336e4 with 8-byte entries
void anim_record_swap2(u8* record, s32 to_native) {
    swap32(record + 0x08);
    swap32(record + 0x0c);
    swap32(record + 0x14);
    u8* table = record + 0x18;
    if (to_native) {
        swap16(record + 0x12);
        u32 groups = rd16(record + 0x12);
        for (u32 i = 0; i < groups; ++i) swap32(table + 4 * i);
        u8* entries = table + 4 * rd16(record + 0x12);
        swap16(record + 0x10);
        const u32 n = rd16(record + 0x10);
        for (u32 i = 0; i < n; ++i) anim_entry_swap2(entries + 8 * i, to_native);
        groups = rd16(record + 0x12);
        for (u32 i = 0; i < groups; ++i) anim_group_swap2(ptr<u8>(addr_of(record) + rd32(table + 4 * i)), to_native);
        return;
    }
    const u32 n = rd16(record + 0x10);
    u8* entries = table + 4 * rd16(record + 0x12);
    for (u32 i = 0; i < n; ++i) anim_entry_swap2(entries + 8 * i, 0);
    swap16(record + 0x10);
    const u32 groups = rd16(record + 0x12);
    for (u32 i = 0; i < groups; ++i) anim_group_swap2(ptr<u8>(addr_of(record) + rd32(table + 4 * i)), 0);
    for (u32 i = 0; i < groups; ++i) swap32(table + 4 * i);
    swap16(record + 0x12);
}

}  // namespace gowc::engine
