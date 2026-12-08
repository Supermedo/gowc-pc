// SuperMedo God of War Collection PC - decompiled GOW1: a view's per-frame packet (view_packet.cpp; GOW2's in
// src/gow2/engine/view_packet2.cpp, the setters both share in src/engine/engine/view_packet_set.cpp).
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::render {
struct View;
}

namespace gowc::engine {

// GOW1: 0x150 bytes, a VIF UNPACK packet of A+D pairs and the same pairs under a GIF tag. GOW2: 0xf0 bytes, only
// the GIF packet, and the view it was made for.
struct ViewPacket {
    engine::Vec4 proj;              // 0x000 proj[0], proj[5], proj[10], proj[14]
    engine::Vec4 screen_scale;      // 0x010 the view's
    engine::Vec4 screen_offset;     // 0x020 the view's
    engine::Vec4 cull;              // 0x030 sqrt(1 + 1/tan_x^2), sqrt(1 + 1/tan_y^2), near, far
    engine::Vec4 gs_cull;           // 0x040 the same against the screen scale over the GS tangents
    be<u64> scissor;                // 0x050 GS SCISSOR (x0, x1, y0, y1)
    be<u64> xyoffset;               // 0x058 GS XYOFFSET (centre of the viewport at 2048)
#if GOWC_GAME == 2
    u8 gif_area[0x40];              // 0x060 where the GIF packet is written (+0: then its VU address)
    u8 gif[0x40];                   // 0x0a0 the GIF packet
    bep<u8> gif_head;               // 0x0e0 = gif_area
    bep<u8> gif_data;               // 0x0e4 = gif
    bep<render::View> view;         // 0x0e8 the view
    be<u32> _ec;                    // 0x0ec
#else
    u8 unpack_area[0x30];           // 0x060 where the UNPACK packet is written (+0: then its VU address + 1)
    u8 unpack[0x30];                // 0x090 the UNPACK packet
    u8 gif_area[0x40];              // 0x0c0 where the GIF packet is written (+0: then its VU address)
    u8 gif[0x40];                   // 0x100 the GIF packet
    bep<u8> unpack_head;            // 0x140 = unpack_area
    bep<u8> unpack_data;            // 0x144 = unpack
    bep<u8> gif_head;               // 0x148 = gif_area
    bep<u8> gif_data;               // 0x14c = gif
#endif
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(ViewPacket, scissor, 0x50);
GOWC_OFFSET(ViewPacket, gif_head, GOWC_PICK(0x148, 0xe0));
#pragma clang diagnostic pop
GOWC_SIZE(ViewPacket, GOWC_PICK(0x150, 0xf0));

void view_packet_set_offset(ViewPacket* p, Vec4 offset);                   // 0x1a1ecc
void view_packet_set_scale(ViewPacket* p, Vec4 scale);                     // 0x1a1efc
void view_packet_set_proj(ViewPacket* p, Mat4 proj);                       // 0x1a1f2c
void view_packet_set_cull(ViewPacket* p, const be<f32>* tans, Vec4 scale); // 0x1a1f6c

void view_packet_build(ViewPacket* p, render::View* v);   // 0x1a4f5c
u32 view_packet_new(render::View* v);                     // 0x1a5afc from the top of the frame arena

}  // namespace gowc::engine
