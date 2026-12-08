// SuperMedo God of War Collection PC - decompiled GOW1: kind 1 model data (see model_data.h).
#include "gow1/engine/model_data.h"

#include <utility>

namespace gowc::engine {

namespace {

void swap16(u8* p) { std::swap(p[0], p[1]); }
void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap32s(u8* p, u32 count) {
    for (u32 i = 0; i < count; ++i) swap32(p + i * 4);
}

u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
u16 half(const u8* p, u32 off) { return *reinterpret_cast<const be<u16>*>(p + off); }

// the way back stores the counts with only their low half swapped (the high half is lost)
void put_count_swapped_low(u8* p) {
    const u32 v = word(p, 0);
    *reinterpret_cast<be<u32>*>(p) = (v & 0xff) << 8 | ((v >> 8) & 0xff);
}

}  // namespace

// @gow1 001e46c8 @gow2 002dd3cc  two halves, four words
void model_data_entry_swap(u8* e) {
    swap16(e);
    swap16(e + 2);
    swap32(e + 0x04);
    swap32(e + 0x08);
    swap32(e + 0x0c);
    swap32(e + 0x10);
}

// @gow1 001e4b04
void model_data_swap(u8* d, s32 to_native) {
    for (u32 off : {0x04u, 0x20u, 0x28u, 0x2cu, 0x34u, 0x0cu, 0x10u, 0x14u, 0x1cu, 0x24u}) swap32(d + off);
    u8* offsets = d + 0x50;
    if (to_native) {
        swap32(d + 0x08);
        swap32s(offsets, word(d, 0x08));
        swap32(d + 0x18);
        u8* entries = offsets + word(d, 0x08) * 4;
        for (u32 i = 0; i < word(d, 0x18); ++i) model_data_entry_swap(entries + i * 0x14);
        swap32(d + 0x30);
        swap32s(entries + word(d, 0x18) * 0x14, word(d, 0x30));
        return;
    }
    u8* entries = offsets + word(d, 0x08) * 4;
    swap32s(entries + word(d, 0x18) * 0x14, word(d, 0x30));
    put_count_swapped_low(d + 0x30);
    for (u32 i = 0; i < word(d, 0x18); ++i) model_data_entry_swap(entries + i * 0x14);
    put_count_swapped_low(d + 0x18);
    swap32s(offsets, word(d, 0x08));
    put_count_swapped_low(d + 0x08);
}

// @gow1 001e502c @gow2 002ddba0
void model_group_swap(u8* g, s32 to_native) {
    if (to_native) {
        swap16(g + 2);
        swap32s(g + 4, half(g, 2));
        swap16(g);
        swap32s(g + 4 + half(g, 2) * 4, half(g, 0));
        return;
    }
    swap32s(g + 4 + half(g, 2) * 4, half(g, 0));
    swap16(g);
    swap32s(g + 4, half(g, 2));
    swap16(g + 2);
}

// @gow1 001e479c
void model_track_swap(u8* t, s32 to_native) {
    const auto swap_records = [t]() {
        u8* records = t + 0x0c + word(t, 0x04) * 8;
        for (u32 i = 0; i < word(t, 0x04); ++i) swap32s(records + i * 0x10, 4);
    };
    swap32(t);
    if (to_native) {
        swap32(t + 0x04);
        swap32(t + 0x08);
        swap32s(t + 0x0c, word(t, 0x04));
        if (word(t, 0x08) & 1) swap_records();
        return;
    }
    if (word(t, 0x08) & 1) swap_records();
    swap32(t + 0x08);
    swap32s(t + 0x0c, word(t, 0x04));
    swap32(t + 0x04);
}

// @gow1 0018fcdc
void model_data_setup(u8* d) {
    const u32 groups = word(d, 0x08);
    for (u32 i = 0; i < groups; ++i) {
        u8* g = d + word(d, 0x50 + i * 4);
        model_group_swap(g, 1);
        const u32 tracks = half(g, 2);
        for (u32 j = 0; j < tracks; ++j) {
            u8* t = g + word(g, 4 + j * 4);
            model_track_swap(t, 1);
            const u32 channels = word(t, 0x04);
            for (u32 k = 0; k < channels; ++k) {
                u8* c = t + word(t, 0x0c + k * 4);
                swap32(c);
                swap32(c + 0x04);
                swap16(c + 0x08);
                swap16(c + 0x0a);
                swap32(c + 0x0c);
                const u32 type = word(c, 0) & 0xffff;
                if (type != 0x1d && type != 0x0e) continue;
                swap32(c + 0x10);
                swap32(c + 0x14);
                swap16(c + 0x1c);
                swap16(c + 0x1e);
                u8* keys = c + 0x20;
                const u32 per_set = word(c, 0x04);
                const u32 sets = u32(c[0x18]) * word(c, 0x0c);
                swap32s(keys, sets * per_set * 4);
                for (u32 s = 0; s < sets; ++s) {
                    for (u32 m = 0; m < per_set; ++m) {
                        auto* p = reinterpret_cast<be<u32>*>(keys + (s * per_set + m) * 0x10 + 4);
                        *p = u32(*p) + addr_of(c);
                    }
                }
            }
        }
    }
}

}  // namespace gowc::engine
