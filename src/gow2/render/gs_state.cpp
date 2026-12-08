// SuperMedo God of War Collection PC - gow2: class 8's GS state packets and their double-buffered copies
// (GOW1 level_sets.cpp gs_state_template / c8_set_construct; GOW2 keeps the copies in a block at 0x7f2e6c).
#include "gow1/engine/object.h"
#include "gow1/engine/material_pages.h"
#include "engine/mem/heap.h"
#include <cstring>
#include <initializer_list>

extern "C" {
extern gowc::be<gowc::s32> g_008226d0;        // the frame's buffer parity
extern const gowc::be<gowc::u32> g_0056b9b4[2];   // copies per buffer: 0x110 full, 0x20 bare
}

namespace gowc::engine {

u32 gs_template_build2(bool bare);   // src/engine/engine/gow2_bridge.cpp

namespace {
// g_material_pages (0x7f2e6c, material_pages.h): +0 full stride (0xf0), +4 cursor, +8 two buffers, +0x10 used, +0x14 most used, +0x18 end;
// +0x1c bare stride (0x90), +0x20 cursor, +0x24 two buffers, +0x2c used, +0x30 most used, +0x34 end;
// +0x10fc the full template, +0x1100 the bare one
be<u32>& blk(u32 off) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(&g_material_pages) + off); }
}  // namespace

// @gow2 0028139c  the GS state packet (GOW1 gs_state_template 0x18beac without the PacketTemplate header)
u32 gs_state_template2() { return gs_template_build2(false); }

// @gow2 00281ee0  the same without the DMA tag, 0x50000 for register 0x3b (GOW1 gs_state_template_bare 0x18ca24)
u32 gs_state_template_bare2() { return gs_template_build2(true); }

// @gow2 002802ec  the frame flip: counts what the last frame used of each kind and starts this frame's buffers
void gs_copies_flip2() {
    const s32 p = s32(g_008226d0);
    const u32 old = u32(p ^ 1);
    const s32 used = s32(u32(blk(4)) - u32(blk(8 + old * 4))) / s32(u32(blk(0)));
    blk(0x10) = u32(used);
    if (used > s32(u32(blk(0x14)))) blk(0x14) = u32(used);
    const s32 used2 = s32(u32(blk(0x20)) - u32(blk(0x24 + old * 4))) / s32(u32(blk(0x1c)));
    const u32 cur = u32(blk(8 + u32(p) * 4));
    blk(4) = cur;
    blk(0x2c) = u32(used2);
    blk(0x18) = cur + u32(blk(0)) * u32(g_0056b9b4[0]);
    if (used2 > s32(u32(blk(0x30)))) blk(0x30) = u32(used2);
    const u32 cur2 = u32(blk(0x24 + u32(p) * 4));
    blk(0x20) = cur2;
    blk(0x34) = cur2 + u32(blk(0x1c)) * u32(g_0056b9b4[1]);
}

// (the tail of GOW2's class 8 set constructor 0x2829d4, tagged in level_tables.cpp) the two templates and
// two buffers of copies of each, then the first flip
void gs_copies_init2() {
    blk(0x10fc) = gs_state_template2();
    blk(0x1100) = gs_state_template_bare2();
    struct Kind { u32 stride, src, base; };
    for (Kind k : {Kind{0xf0, 0x10fc, 0}, Kind{0x90, 0x1100, 0x1c}}) {
        blk(k.base) = k.stride;
        const u32 n = u32(g_0056b9b4[k.base ? 1 : 0]);
        void* buf = mem::heap_alloc(mem::heap_current(), (n * k.stride * 2) & ~0x1fu, 0x40);
        blk(k.base + 8) = addr_of(buf);
        blk(k.base + 0xc) = addr_of(buf) + n * u32(blk(k.base));
        for (u32 i = 0; i < n * 2; ++i)
            std::memcpy(ptr<u8>(u32(blk(k.base)) * i + u32(blk(k.base + 8))), ptr<u8>(u32(blk(k.src))), u32(blk(k.base)));
    }
    gs_copies_flip2();
}

}  // namespace gowc::engine
