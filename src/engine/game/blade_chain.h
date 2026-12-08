// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the Blades' chain (the curve from the wrist
// to the blade, its strip and its links / glow / shadow volume). Moved here from
// src/gow1/game/blade_trail.cpp (GOW1 0xc6bf8 / 0xc4f24 and their inline helpers); GOW2's 0xdb234 / 0xd953c
// (src/gow2/game/blades_frame2.cpp) are the same code on the tChained's fields. src/engine/game/blade_chain.cpp.
#pragma once
#include "gowc/types.h"

namespace gowc::render {
struct VuBatch;
}
namespace gowc::engine {
struct Mat4;
struct WorldNode;

struct ChainV4 {
    f32 x, y, z, w;
};

// the chain's cubic curve: start, two controls, end
struct BladeCurve {
    ChainV4 p0, c0, c1, p1;
};

// the curve's weights ((1-t)^3, 3t(1-t)^2, 3t^2(1-t), t^3; GOW1 TOC 0x4fd948.., GOW2 0x53b4bc..) at
// t = 0.2, 0.325, 0.45, 0.575, 0.7, 0.775, 0.85, 0.925, 1
extern const f32 kChainT020[4], kChainT033[4], kChainT045[4], kChainT058[4], kChainT070[4], kChainT078[4],
    kChainT085[4], kChainT093[4], kChainT100[4];

// the curve at one t's weights, summed in the PS3's order
ChainV4 chain_at(const BladeCurve& c, const f32* w);

// the PS3's length: y squared first
f32 chain_len3(f32 x, f32 y, f32 z);

// row vector v * m, x16 (the trail's shape points, in the blade's space)
void chain_shape_point(be<f32>* out, const Mat4* m, const ChainV4& v);

// GOW1 0xc6bf8 / GOW2 0xdb234: the chain's strip (nothing when `ended`; activated while the trail emits): 16
// vertices along the curve from the wrist (x16, fixed point; w 0x8000 breaks the strip) fanned around its points at
// 0.2 and 0.7, the blade's tip last; u steps 1/8 of the texture a vertex up to 0.7, then the second half is shared out
// over the chain past 0.7 and the blade (`reach` past the chain's end) by their lengths
void blade_chain_build(render::VuBatch* strip, bool ended, bool emitting, f32 reach, const BladeCurve& c,
                       const ChainV4& tip);

// what GOW1 0xc4f24 / GOW2 0xd953c draw into (the effect's fields)
struct BladeChainDraw {
    render::VuBatch* links;     // the links' strip
    render::VuBatch* glow;      // the glow's strip (+0xb0 its colour)
    render::VuBatch* stencil;   // the shadow volume
    s32 records, verts;         // records of the links and glow batches, vertices a record holds
    s32 st_records, st_verts;   // the stencil's
    const be<f32>* ground;      // the plane the shadow falls on (normal, d)
    const be<f32>* shadow_from; // where the shadow is cast from (w 1: a point, 0: a direction)
    bool shadow;                // on the ground: the shadow volume drawn
    WorldNode* cam;             // the camera's node (null: the PS3 reads through address 0)
    f32 link_d, glow_d, shadow_d, seg_len;   // the "Link / Glow / Shadow Diameter" and "Segment Length" tweaks
    void (*halt)(u8* fx);       // the effect's halt (its links, glow and stencil deactivated)
    u8* fx;
};

// GOW1 0xc4f24 / GOW2 0xd953c: the chain from the wrist (p0, leaving along d0) to the blade (p1, along d1) as a cubic
// curve (controls a third of the way out), walked from the blade back to the wrist in steps of the segment length (x16,
// fixed point): the links' strip (half the link diameter x 8 to each side, across the view) and the glow's (half the
// glow diameter x 8, moved one unit along the camera's row 2), their u running with the links' count and 0..1; with
// `shadow` also its shadow volume: the curve cast onto the ground plane from shadow_from, each step a 10-vertex box 4.8
// down the plane's normal, capped at both ends. The glow fades in over the first 16 links; a chain of one link or less
// halts the effect's pieces.
void blade_chain_draw(const BladeChainDraw& fx, const ChainV4& p0, const ChainV4& d0, const ChainV4& p1,
                      const ChainV4& d1);

}  // namespace gowc::engine
