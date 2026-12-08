// SuperMedo God of War Collection PC - decompiled GOW1: the visibility zones of a level's sheet (0x1a8da0):
// boxes in the world, each with a list of records; type-2 records list the levels seen from inside the box.
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

namespace {
struct ZoneBox {
    be<f32> min[3];   // 0x00
    be<f32> max[3];   // 0x0c
    be<s32> list;     // 0x18 index of its record list (in u16s) in the zone words
};
GOWC_SIZE(ZoneBox, 0x1c);
}  // namespace

// @gow1 001a8da0  nonzero when a box holding `pos` (x, y, z) lists `level` among its seen levels.
// zones: +0x08 the header (+0x5c the box count), +0x10 the record words, +0x30 the boxes, +0x4c the levels
u32 vis_zones_see_level(u8* zones, Vec4 pos, const void* level) {
    const f32 x = pos.x, y = pos.y, z = pos.z;
    const u32 n = *reinterpret_cast<be<u16>*>(ptr<u8>(*reinterpret_cast<be<u32>*>(zones + 8)) + 0x5c);
    if (s32(n) <= 0) return 0;
    auto* boxes = ptr<ZoneBox>(*reinterpret_cast<be<u32>*>(zones + 0x30));
    const u32 words = *reinterpret_cast<be<u32>*>(zones + 0x10);
    const auto* levels = reinterpret_cast<be<u32>*>(zones + 0x4c);
    for (u32 i = 0; i < n; ++i) {
        const ZoneBox& b = boxes[i];
        if (!(f32(b.min[0]) <= x) || !(f32(b.max[0]) >= x)) continue;
        if (!(f32(b.min[1]) <= y) || !(f32(b.max[1]) >= y)) continue;
        if (!(f32(b.min[2]) <= z) || !(f32(b.max[2]) >= z)) continue;
        const auto* p = ptr<be<u16>>(words + u32(s32(b.list)) * 2 + 2);
        const u32 records = *p++;
        for (u32 r = 0; r != records; r = u16(r + 1)) {
            const u32 type = p[0], count = p[1];
            p += 2;
            switch (type) {
            case 0:
            case 1:
            case 3:
                p += count;
                break;
            case 2:
                for (u32 k = 0; k != count; k = u16(k + 1)) {
                    if (ptr<void>(u32(levels[u32(p[0])])) == level) return 1;
                    ++p;
                }
                break;
            case 4:
                p += count * 13;
                break;
            case 5:
            case 6:
            case 7:
                p += count * 12;
                break;
            default:
                break;
            }
        }
    }
    return 0;
}

}  // namespace gowc::engine
