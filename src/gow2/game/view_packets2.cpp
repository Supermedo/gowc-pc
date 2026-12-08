// SuperMedo God of War Collection PC - decompiled GOW2: the 17 fixed GS post-process packets built once (GOW1
// src/gow1/game/game_view_b.cpp view_packets_build 0x148b84, the same code with the table in another order: GOW2
// keeps the 64-pixel squares first, the flat frame sprite third and the 256- / 128-pixel squares at 3..6). The
// writers are shared: src/engine/game/view_packets.cpp.
#include "engine/game/view_packets.h"
#include "gow1/render/vif_packet.h"

extern "C" {
extern gowc::u8 g_006ba044[0x44];   // the 17 fixed packet arenas (GOW1 0x563a20)
}

namespace gowc::render::vif {
void nested_begin(mem::Arena* a);   // 0x23914c (src/engine/render/vif_writer.cpp)
void nested_end();                  // 0x239098
}

namespace gowc::game {

namespace {
bep<mem::Arena>* packet_arenas2() { return reinterpret_cast<bep<mem::Arena>*>(g_006ba044); }
}  // namespace

// @gow2 0023b264  GOW1 view_packets_build 0x148b84
void view_packets_build2() {
    namespace vif = render::vif;
    using gsp::packet_arena_make;
    bep<mem::Arena>* t = packet_arenas2();
    t[0] = packet_arena_make(0xc0, 0xc0);
    t[1] = packet_arena_make(0xc0, 0xc0);
    t[5] = packet_arena_make(0x140, 0x140);
    t[6] = packet_arena_make(0x140, 0x140);
    t[3] = packet_arena_make(0x240, 0x250);
    t[4] = packet_arena_make(0x240, 0x250);
    t[7] = packet_arena_make(0x140, 0x140);
    t[8] = packet_arena_make(0x240, 0x250);
    t[9] = packet_arena_make(0x5c0, 0x5c8);
    t[10] = packet_arena_make(0x5c0, 0x5c8);
    t[11] = packet_arena_make(0x240, 0x250);
    t[12] = packet_arena_make(0x140, 0x140);
    t[2] = packet_arena_make(0x300, 0x320);
    t[13] = packet_arena_make(0x540, 0x550);
    t[14] = packet_arena_make(0x540, 0x550);
    t[15] = packet_arena_make(0x2800, 0x2800);
    t[16] = packet_arena_make(0xc80, 0xc80);

    vif::nested_begin(t[0].get());
    strips_square(0x40, 0);
    vif::nested_end();
    vif::nested_begin(t[1].get());
    strips_square(0x40, 0x10);
    vif::nested_end();
    vif::nested_begin(t[5].get());
    strips_square(0x80, 0);
    vif::nested_end();
    vif::nested_begin(t[6].get());
    strips_square(0x80, 0x10);
    vif::nested_end();
    vif::nested_begin(t[3].get());
    strips_square(0x100, 0);
    vif::nested_end();
    vif::nested_begin(t[4].get());
    strips_square(0x100, 0x10);
    vif::nested_end();
    vif::nested_begin(t[7].get());
    strips_grow(0x400, 0x400, 0x800, 0x800, 0, 0);
    vif::nested_end();
    vif::nested_begin(t[8].get());
    strips_grow(0x800, 0x800, 0x1000, 0x1000, 0x10, 0x10);
    vif::nested_end();
    vif::nested_begin(t[9].get());
    strips_grow(0x1000, 0x1000, gsp::frame_w16(), gsp::frame_h16(), 0, 0);
    vif::nested_end();
    vif::nested_begin(t[10].get());
    strips_shrink(gsp::frame_w16(), gsp::frame_h16(), 0x1000, 0x1000, 0x10, 0x10);
    vif::nested_end();
    vif::nested_begin(t[11].get());
    strips_shrink(0x1000, 0x1000, 0x800, 0x800, 0, 0);
    vif::nested_end();
    vif::nested_begin(t[12].get());
    strips_shrink(0x800, 0x800, 0x400, 0x400, 0x10, 0x10);
    vif::nested_end();
    vif::nested_begin(t[2].get());
    frame_flat(0);
    vif::nested_end();
    vif::nested_begin(t[13].get());
    frame_textured(0);
    vif::nested_end();
    vif::nested_begin(t[14].get());
    frame_textured(0xffffffffu);
    vif::nested_end();
    vif::nested_begin(t[15].get());   // left empty
    vif::nested_end();
    vif::nested_begin(t[16].get());
    frame_half_copy(render::g_video.offsets[0], u32(render::g_video.offsets[0]));
    vif::nested_end();
}

}  // namespace gowc::game
