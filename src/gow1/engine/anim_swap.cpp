// SuperMedo God of War Collection PC - decompiled GOW1: byte order of animation data (see anim_swap.h).
//
// Layout, as far as the swapper reads it (offsets from each block's start, file values little-endian):
//   record   +0x08/+0x0c/+0x14 words, +0x10 u16 entry count, +0x12 u16 group count, +0x18 group offsets (32-bit, wrapping: a linked level group can sit below the record)
//            (from the record), then one 4-byte entry per entry count (its first u16 is swapped)
//   group    +0x00/+0x04/+0x10/+0x2c words, +0x08 flags (0x20000: no animations), +0x0c count,
//            +0x30 animation offsets (from the group)
//   anim     0x64-byte header (+0x08 channel count, +0x24 name), then 0x14-byte channels
//   channel  +0x02 key count, +0x08 key table offset (from the anim), +0x10 element size of its data
//   key      12 bytes; its data block is at key + (key[3] << 16) + key.data_lo
#include "gow1/engine/anim_swap.h"
#include "gow1/engine/name_hash.h"
#include "gow1/vfs/variables.h"

#include <utility>
#include "sdk/libc.h"

extern "C" {
// set up by a static initializer (boot/data_static_init.cpp): the descriptor a key without its own uses
extern gowc::u8 g_00563758[];
}

namespace gowc::engine {

u8 g_anim_swap_wrap;          // @gow1 00563768 1 while swapping "BHAbossKill": runs behind the end move up 64 KB
be<u32> g_anim_swap_end;      // @gow1 0056376c the furthest data byte swapped so far in this animation

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
u16 rd16(const u8* p) { return *reinterpret_cast<const be<u16>*>(p); }
u32 rd32(const u8* p) { return *reinterpret_cast<const be<u32>*>(p); }

// a key's 12 bytes
struct AnimKey {
    be<u16> _0;         // 0x00
    u8 flags;           // 0x02 1: data elements are half the channel's size, 2: own descriptor
    u8 data_hi;         // 0x03 bits 16..23 of the data offset
    be<u16> count;      // 0x04 0: the data block is a segment track
    be<u16> _6;         // 0x06
    be<u16> _8;         // 0x08
    be<u16> data_lo;    // 0x0a
};
GOWC_SIZE(AnimKey, 0xc);

u8* key_data(AnimKey* k) {
    return reinterpret_cast<u8*>(k) + (u32(k->data_hi) << 16) + u16(k->data_lo);
}

// a descriptor: +0 n, +1 elements per item, +2 u16 data offset, +4 n u16s
void swap_descriptor(u8* d) {
    swap16(d + 2);
    const u32 n = d[0];
    for (u32 i = 0; i < n; ++i) swap16(d + 4 + 2 * i);
}

// one run of `n` elements of `elem` bytes; keeps the furthest end seen. The "BHAbossKill" animation's
// data offsets overflow 16 bits, so a run starting behind the end already reached is really 64 KB on.
void swap_run(u32 start, u32 n, u32 elem) {
    u32 end = start + elem * n;
    const u32 seen = g_anim_swap_end;
    if (start < seen && g_anim_swap_wrap) {
        start += 0x10000;
        end += 0x10000;
    }
    if (seen < end) g_anim_swap_end = end;
    if (elem == 2) {
        for (u32 i = 0; i < n; ++i) swap16(ptr<u8>(start + 2 * i));
    } else if (elem == 4) {
        for (u32 i = 0; i < n; ++i) swap32(ptr<u8>(start + 4 * i));
    }
}

// the channel header words that are swapped in both directions
void swap_channels(u8* anim, u32 count) {
    for (u32 i = 0; i < count; ++i) {
        u8* c = anim + 0x64 + i * 0x14;
        swap16(c + 0x00);
        swap16(c + 0x02);
        swap16(c + 0x04);
        swap32(c + 0x08);
        swap32(c + 0x0c);
        swap32(c + 0x10);
    }
}

void swap_key_to_native(AnimKey* k, u32 elem) {
    u8* key = reinterpret_cast<u8*>(k);
    swap16(key + 0x0);
    swap16(key + 0x4);
    swap16(key + 0x6);
    swap16(key + 0x8);
    swap16(key + 0xa);
    const u32 base = addr_of(key) + (u32(k->data_hi) << 16);

    if (u16(k->count) != 0) {
        if (u16(k->count) == 0xffff && u16(k->_6) == 0xffff) return;   // an empty key
        const u8* desc = g_00563758;
        if (k->flags & 2) {
            u8* d = key_data(k);
            swap_descriptor(d);
            desc = d;
        }
        if (elem <= 1) return;
        if (k->flags & 1) {
            if (elem == 2) return;
            elem >>= 1;
        }
        const u32 n = u32(u16(k->count)) * desc[1];
        swap_run(base + u16(k->data_lo) + rd16(desc + 2), n, elem);
        return;
    }

    // a segment track: +0 segments of half-size elements, +1 segments in all, +2 the 8-byte segments
    // (+0 count, +6 data offset), then its descriptor
    u8* t = key_data(k);
    const u32 total = t[1];
    for (u32 s = 0; s < total; ++s) {
        u8* seg = t + 2 + 8 * s;
        swap16(seg + 0);
        swap16(seg + 2);
        swap16(seg + 4);
        swap16(seg + 6);
    }
    const u8* desc = g_00563758;
    if (k->flags & 2) {
        u8* d = t + 2 + t[1] * 8;
        swap_descriptor(d);
        desc = d;
    }
    const u32 halves = t[0];
    const u8* segs = t + 2;
    const u32 half = elem >> 1;
    for (u32 s = 0; s < halves; ++s) {
        if (elem <= 2) continue;
        const u8* seg = segs + 8 * s;
        const u32 n = u32(rd16(seg + 0)) * desc[1];
        swap_run(base + rd16(seg + 6) + rd16(desc + 2), n, half);
    }
    for (u32 s = halves; s < total; ++s) {
        if (elem <= 1) continue;
        const u8* seg = segs + 8 * s;
        const u32 n = u32(rd16(seg + 0)) * desc[1];
        swap_run(base + rd16(seg + 6) + rd16(desc + 2), n, elem);
    }
}

}  // namespace

// @gow1 00132464
void anim_swap_u16(void* p, s32) { swap16(static_cast<u8*>(p)); }

// @gow1 0013247c  the record's group whose word +0x14 is 'hash', null if none
u8* anim_record_find_group(u8* record, u32 hash) {
    const u32 groups = rd16(record + 0x12);
    for (u32 g = 0; g < groups; ++g) {
        u8* group = ptr<u8>(addr_of(record) + rd32(record + 0x18 + 4 * g));
        if (rd32(group + 0x14) == hash) return group;
    }
    return nullptr;
}

// @gow1 001324dc  the index, counted over all groups, of the animation whose word +0x28 is 'hash'; only
// groups with flag 0x40 (any_kind 0) or 0x20 (otherwise) are searched. -1 if none.
s32 anim_record_find_anim(u8* record, u32 hash, s32 any_kind) {
    const u32 groups = rd16(record + 0x12);
    if (groups == 0) return -1;
    // (|any_kind| - 1) >> 26 picks the flag: 0x40 for 0, 0x20 for the usual small values
    const s32 a = any_kind < 0 ? -any_kind : any_kind;
    const u32 mask = ((u32(s32(a - 1) >> 26)) & 0x20) + 0x20;
    s32 base = 0;
    for (u32 g = 0;;) {
        u8* group = ptr<u8>(addr_of(record) + rd32(record + 0x18 + 4 * g));
        const u32 count = rd32(group + 0x0c);
        if ((rd32(group + 0x08) & mask) != 0 && count != 0) {
            for (u32 i = 0; i < count; ++i) {
                if (rd32(group + rd32(group + 0x30 + 4 * i) + 0x28) == hash) return base + s32(i);
            }
        }
        if (++g == groups) return -1;
        base += s32(count);
    }
}

// @gow1 001325dc  a "_Tween" and a "_Cycle" f32 variable in 'dir' for each animation of the record's groups
// (not groups with flag 0x20000), named by hashes seeded with the animation's word at +0x24. Groups with
// flag 0x100000 mark both variables 0x8000000; the others first get each animation's tween set to 0.2.
void anim_record_tween_vars(u8* record, const char* dir) {
    const u32 groups = rd16(record + 0x12);
    for (u32 g = 0; g < groups; ++g) {
        u8* group = ptr<u8>(addr_of(record) + rd32(record + 0x18 + 4 * g));
        const u32 flags = rd32(group + 0x08);
        if (flags & 0x20000) continue;
        if (rd32(group + 0x0c) == 0) continue;
        const bool marked = (flags & 0x100000) != 0;
        for (u32 i = 0; i < rd32(group + 0x0c); ++i) {
            u8* anim = group + rd32(group + 0x30 + 4 * i);
            const u32 seed = rd32(anim + 0x24);
            vfs::Var* tween = vfs::add_f32_hashed(dir, name_hash_cased("_Tween", seed), anim + 0x04);
            if (marked) {
                tween->kind = u32(tween->kind) | 0x8000000;
                vfs::Var* cycle = vfs::add_f32_hashed(dir, name_hash_cased("_Cycle", seed), anim + 0x14);
                cycle->kind = u32(cycle->kind) | 0x8000000;
            } else {
                *reinterpret_cast<be<f32>*>(anim + 0x04) = 0.2f;
                vfs::add_f32_hashed(dir, name_hash_cased("_Cycle", seed), anim + 0x14);
            }
        }
    }
}

// @gow1 001327fc
void anim_swap(u8* anim, s32 to_native) {
    for (u32 off : {0x00u, 0x04u, 0x0cu, 0x10u, 0x14u, 0x1cu, 0x18u, 0x20u, 0x40u, 0x3cu, 0x44u})
        swap32(anim + off);
    for (u32 i = 0; i < 7; ++i) swap32(anim + 0x48 + 4 * i);

    g_anim_swap_wrap = 0;
    g_anim_swap_end = addr_of(anim);
    if (sdk::stricmp(reinterpret_cast<const char*>(anim + 0x24), "BHAbossKill") == 0 &&
        s32(rd32(anim + 0x3c)) == 0x162c0)
        g_anim_swap_wrap = 1;

    if (to_native) {
        swap32(anim + 0x08);
        const u32 count = rd32(anim + 0x08);
        swap_channels(anim, count);
        for (u32 i = 0; i < count; ++i) {
            const u8* c = anim + 0x64 + i * 0x14;
            const u32 keys = rd16(c + 0x02);
            for (u32 j = 0; j < keys; ++j) {
                // the element size is read again for every key (a key with flag 1 halves its own copy)
                auto* k = reinterpret_cast<AnimKey*>(anim + rd32(c + 0x08) + 12 * j);
                swap_key_to_native(k, rd32(c + 0x10));
            }
        }
    } else {
        // Back to file order the PS3 code turns only the keys' first u16 and the headers; the keys'
        // other fields and their data stay in native order.
        u32 count = rd32(anim + 0x08);
        for (u32 i = 0; i < count; ++i) {
            const u8* c = anim + 0x64 + i * 0x14;
            const u32 keys = rd16(c + 0x02);
            for (u32 j = 0; j < keys; ++j) swap16(anim + rd32(c + 0x08) + 12 * j);
        }
        count = rd32(anim + 0x08);
        swap_channels(anim, count);
        swap32(anim + 0x08);
    }
    g_anim_swap_wrap = 0;
}

// @gow1 001333fc
void anim_group_swap(u8* group, s32 to_native) {
    swap32(group + 0x00);
    swap32(group + 0x04);
    swap32(group + 0x10);
    swap32(group + 0x2c);
    if (to_native) {
        swap32(group + 0x0c);
        const u32 count = rd32(group + 0x0c);
        for (u32 i = 0; i < count; ++i) swap32(group + 0x30 + 4 * i);
        swap32(group + 0x08);
        if (rd32(group + 0x08) & 0x20000) return;
        for (u32 i = 0; i < count; ++i) anim_swap(group + rd32(group + 0x30 + 4 * i), to_native);
        return;
    }
    if (!(rd32(group + 0x08) & 0x20000)) {
        const u32 count = rd32(group + 0x0c);
        for (u32 i = 0; i < count; ++i) anim_swap(group + rd32(group + 0x30 + 4 * i), 0);
    }
    swap32(group + 0x08);
    const u32 count = rd32(group + 0x0c);
    for (u32 i = 0; i < count; ++i) swap32(group + 0x30 + 4 * i);
    swap32(group + 0x0c);
}

// @gow1 001336d8
void anim_record_group_swap(u8* record, s32 to_native) { anim_group_swap(record + 8, to_native); }

// @gow1 001336e4
void anim_record_swap(u8* record, s32 to_native) {
    swap32(record + 0x08);
    swap32(record + 0x0c);
    swap32(record + 0x14);
    u8* table = record + 0x18;
    if (to_native) {
        swap16(record + 0x12);
        u32 groups = rd16(record + 0x12);
        for (u32 i = 0; i < groups; ++i) swap32(table + 4 * i);
        u8* entries = table + 4 * groups;
        swap16(record + 0x10);
        const u32 n = rd16(record + 0x10);
        for (u32 i = 0; i < n; ++i) anim_swap_u16(entries + 4 * i, to_native);
        groups = rd16(record + 0x12);
        for (u32 i = 0; i < groups; ++i) anim_group_swap(ptr<u8>(addr_of(record) + rd32(table + 4 * i)), to_native);
        return;
    }
    const u32 n = rd16(record + 0x10);
    u32 groups = rd16(record + 0x12);
    u8* entries = table + 4 * groups;
    for (u32 i = 0; i < n; ++i) anim_swap_u16(entries + 4 * i, 0);
    swap16(record + 0x10);
    groups = rd16(record + 0x12);
    for (u32 i = 0; i < groups; ++i) anim_group_swap(ptr<u8>(addr_of(record) + rd32(table + 4 * i)), 0);
    for (u32 i = 0; i < groups; ++i) swap32(table + 4 * i);
    swap16(record + 0x12);
}

}  // namespace gowc::engine
