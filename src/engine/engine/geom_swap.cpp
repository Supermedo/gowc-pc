// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a level root's geometry blob to and
// from the PS3's byte order (moved from src/gow1/engine/instance_record.cpp).
#include <utility>

#include "gow1/engine/object.h"

namespace gowc::engine {

namespace {

void swap32(u8* p) {
    std::swap(p[0], p[3]);
    std::swap(p[1], p[2]);
}
void swap32s(u8* p, u32 n) {
    for (u32 i = 0; i < n; ++i) swap32(p + i * 4);
}
void swap32s_if(u8* p, u32 n) {
    if (s32(n) != 0) swap32s(p, n);
}

u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }

void swap_geom_header(u8* p) {
    swap32(p);
    swap32(p + 4);
    swap32(p + 8);
    swap32(p + 0xc);
    swap32(p + 0x10);
    swap32(p + 0x20);
    swap32(p + 0x24);
    swap32(p + 0x28);
    swap32(p + 0x2c);
}

void swap_geom_arrays(u8* p) {
    const u32 n0 = word(p, 0);
    swap32s_if(p + 0x30, (n0 & 0x0fffffff) << 4);
    swap32s_if(p + word(p, 4), (word(p, 8) & 0x0fffffff) << 4);
    swap32s(p + (word(p, 0xc) - 0x20), 8);
    swap32s_if(p + word(p, 0xc), (word(p, 0x10) & 0x0fffffff) << 4);
    u32 n = (word(p, 0) & 0x3fffffff) << 2;
    if (s32(n) == 0) return;
    swap32s(p + word(p, 0x20), n);
    n = (word(p, 0) & 0x3fffffff) << 2;
    if (s32(n) != 0) swap32s(p + word(p, 0x24), n);
    n = (word(p, 0) & 0x3fffffff) << 2;
    if (s32(n) == 0) return;
    swap32s(p + word(p, 0x28), n);
    n = (word(p, 0) & 0x3fffffff) << 2;
    if (s32(n) != 0) swap32s(p + word(p, 0x2c), n);
}

}  // namespace

// @gow1 00387aa0 @gow2 0041ff34
// in-place endian swap of a geometry blob. param_2 != 0: header then arrays (file → native);
// param_2 == 0: arrays then header (native → file). +0x14 and +0x18 always swap first.
void geom_endian_swap(u8* p, s32 to_native) {
    swap32(p + 0x18);
    swap32(p + 0x14);
    if (to_native) {
        swap_geom_header(p);
        swap_geom_arrays(p);
    } else {
        swap_geom_arrays(p);
        swap_geom_header(p);
    }
}

}  // namespace gowc::engine
