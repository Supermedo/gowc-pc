// SuperMedo God of War Collection PC - decompiled GOW1: the light target (g_00563a1c), one render command
// of the level that carries the fog and sky-light state: a light set (colour, depth range, the scrolling
// texture coordinates of the fog layer) that SCR_Fog / SCR_LayeredFog and the sub track's flash write into,
// and four double arenas for its packets. Made by the first fog of a level.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/render/render_cmd.h"

namespace gowc::mem { struct DoubleArena; }

namespace gowc::game {

// the light set (0x8c bytes; the target's own at +0x6c, or another one, e.g. the sub track's flash)
struct LightSet {
    engine::Vec4 colour;      // 0x00
    engine::Vec4 vec_10;      // 0x10 (the layered fog's second colour)
    engine::Vec4 vec_20;      // 0x20 (its third)
    be<u32> depth;            // 0x30 0x10000: the view's depth range while set this frame
    be<s16> mode;             // 0x34
    u8 _36[2];
    be<u32> word_38;          // 0x38 -1
    be<f32> scroll_u;         // 0x3c this frame's texture scroll (the fogs add to it, the draw takes it)
    be<f32> scroll_v;         // 0x40
    be<f32> spin;             // 0x44 radians
    be<u32> scale;            // 0x48 the fog's word (read as a float by the draw)
    be<f32> f4c, f50, f54;    // 0x4c 0, 0.5, 1 (the layered fog's three floats)
    be<f32> angle;            // 0x58 0
    be<f32> u[4];             // 0x5c -0.5, -0.5, 0.5, 0.5 the layer's corner coordinates
    be<f32> v[4];             // 0x6c -0.375, 0.375, -0.375, 0.375
    bep<void> texture;        // 0x7c
    be<u32> stamp;            // 0x80 the frame it was set in (g_video.frame)
    be<u32> flags;            // 0x84 bit 0: changed, bit 1: the layered colours set
    bep<void> owner;          // 0x88 the fog object applying it
};
GOWC_SIZE(LightSet, 0x8c);

struct LightTarget : render::RenderCmd {
    engine::Mat4 xform;                   // 0x18 identity
    bep<mem::DoubleArena> arenas[4];      // 0x58 halves of 0x21c0, 0x2040, 0x3c0, 0x2100 bytes
    be<u32> _68;                          // 0x68 1; bit 0 follows the video mode's bit 3
    LightSet own;                         // 0x6c
    bep<LightSet> set;                    // 0xf8 the set in use (normally `own`)
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(LightTarget, own, 0x6c);
GOWC_OFFSET(LightTarget, set, 0xf8);
#pragma clang diagnostic pop
GOWC_SIZE(LightTarget, 0xfc);

LightTarget* light_target();                                                    // g_00563a1c
void light_target_create(u8* level);                                            // 0x1434dc
void light_set_colour(LightSet* s, engine::Vec4 colour, u32 word_38, u32 depth, s32 mode);   // 0x142760
void light_set_layers(f32 a, f32 b, f32 c, LightSet* s, engine::Vec4 colour, engine::Vec4 v10,
                      engine::Vec4 v20);                                        // 0x142a20

}  // namespace gowc::game
