// SuperMedo God of War Collection PC - decompiled GOW2: the screen effects (new in GOW2). Each is a render
// command (render_cmd.h) the draw system keeps in its rings: Bloom, FSWarp (the full-screen warp grid),
// CameraFilter, Fog and the spare-target command. Bloom, FSWarp, CameraFilter and Fog share a base (0x34 bytes):
// a name, a list of keyed values the scripts animate (0x14-byte nodes from one pool) and a second list (0x24-byte
// nodes). Every effect draws through its own double arena (mem/frame_arena.h).
#pragma once
#include "gow1/mem/frame_arena.h"
#include "gow1/render/render_cmd.h"

namespace gowc::engine {
struct C4Obj;
}

namespace gowc::render {

// a node of the effect's key list (0x14 bytes, pool 0x7f0e8c)
struct EffectKey {
    bep<EffectKey> next;   // 0x00
    bep<EffectKey> prev;   // 0x04
    be<u32> owner;         // 0x08 who set it (e.g. a camera definition's effect handle)
    be<s32> key;           // 0x0c the list is sorted by it
    be<f32> value;         // 0x10
};
GOWC_SIZE(EffectKey, 0x14);

struct RenderEffect : RenderCmd {
    bep<const char> name;        // 0x18 the name it was claimed under (0x278294)
    bep<EffectKey> keys;         // 0x1c the key list
    bep<EffectKey> keys_tail;    // 0x20
    be<u32> list2, list2_tail;   // 0x24 the second list (0x24-byte nodes, pool 0x7f0e90)
    u8 enabled;                  // 0x2c 1 when made
    u8 _2d[3];
    be<u32> _30;                 // 0x30
};
GOWC_SIZE(RenderEffect, 0x34);

// the colour block of Bloom (+0x40) (0x2c5524)
struct BloomParams {
    u8 _00[0x10];
    be<f32> color[3][4];   // 0x10 all 1
    be<f32> _40;           // 0x40 0
    be<f32> _44;           // 0x44 0.5
    be<f32> _48;           // 0x48 1
    be<u32> mode;          // 0x4c 1: the bloom's blend (0 over, 1 added at half alpha and double size, 2 subtracted)
    be<f32> scale_x;       // 0x50 0: the first down-sample's scale (a separate pass when x and y differ)
    be<f32> scale_y;       // 0x54 0
    be<u32> split;         // 0x58 0: set, the result goes back as a split strip (by +0x40) and a GS packet is made
};
GOWC_SIZE(BloomParams, 0x5c);

struct Bloom : RenderEffect {
    u8 _34[0x0c];
    BloomParams params;               // 0x40
    u8 _9c[4];
    be<u32> passes;                   // 0xa0 4
    be<u32> _a4;                      // 0xa4 1
    bep<mem::DoubleArena> arena;      // 0xa8 0xd80 bytes
    bep<mem::DoubleArena> arena_big;  // 0xac 0x3f00 bytes
};
GOWC_SIZE(Bloom, 0xb0);

// the screen tint block CameraFilter and Fog begin with (+0x50)
struct EffectTint {
    be<f32> color[3][4];   // 0x50 0
    be<f32> _80;           // 0x80 0
    be<f32> _84;           // 0x84 0.5
    be<f32> _88;           // 0x88 1
    be<u32> _8c;           // 0x8c CameraFilter 0, Fog 0x10000
};
GOWC_SIZE(EffectTint, 0x40);

struct CameraFilter : RenderEffect {
    u8 _34[0x1c];
    EffectTint tint;               // 0x50
    bep<mem::DoubleArena> arena;   // 0x90 0x2800 bytes
    u8 _94[0x0c];
};
GOWC_SIZE(CameraFilter, 0xa0);

struct Fog : RenderEffect {
    u8 _34[0x18];
    be<u32> level;                   // 0x4c the level its material is looked up in
    EffectTint tint;                 // 0x50
    be<f32> scroll_rate[3];          // 0x90 0: the layers' drift a frame (u, v, turn in degrees)
    be<f32> strength;                // 0x9c 1: how far the corners spread from their centre; the camera's share
    char material[0x18];             // 0xa0 "": the layer material's name (MAT_<name>)
    be<s32> mode;                    // 0xb8 0: the blend (fog_layer_draw2)
    be<s32> light_level;             // 0xbc -1 (the resolve's level)
    be<s32> layered;                 // 0xc0 0: > 0 splits the strip by the tint's floats (+0x80)
    u8 _c4[0x0c];
    be<f32> mtx[16];                 // 0xd0 identity: the camera's view matrix of the last frame
    be<s32> _110[3];                 // 0x110 -1
    be<f32> _11c;                    // 0x11c -1
    be<s32> _120;                    // 0x120 -1
    bep<mem::DoubleArena> arenas[3]; // 0x124 0x1700, 0x4080, 0x4300 bytes
    bep<u8> cluts;                   // 0x130 two 0x460-byte palettes (0x10 header + 256 colours, CSM1 order)
    bep<u8> clut2;                   // 0x134 the second one (cluts + 0x460)
    be<u32> _138;                    // 0x138 0
    char material_seen[0x18];        // 0x13c "": the name `texture` was looked up for
    be<u32> texture;                 // 0x154 0: the material's texture (its first layer's, +0x54 -> +0x44)
    be<u32> level_seen;              // 0x158 the level it was looked up in
    be<f32> step[4];                 // 0x15c 0: this frame's u, v, turn (radians) and a fourth (always 0)
    be<f32> roll;                    // 0x16c 0: the layer's turn so far, in [0, 2 pi]
    be<f32> u[4];                    // 0x170 -0.5, -0.5, 0.5, 0.5: the corners' texture u
    be<f32> v[4];                    // 0x180 -0.375, 0.375, -0.375, 0.375
    be<u32> on;                      // 0x190 0: drawn (and the resolve takes its light) when set
    u8 _194[0x0c];
};
GOWC_OFFSET(Fog, level, 0x4c);
GOWC_OFFSET(Fog, material, 0xa0);
GOWC_OFFSET(Fog, mtx, 0xd0);
GOWC_OFFSET(Fog, material_seen, 0x13c);
GOWC_OFFSET(Fog, step, 0x15c);
GOWC_OFFSET(Fog, u, 0x170);
GOWC_OFFSET(Fog, on, 0x190);
GOWC_SIZE(Fog, 0x1a0);

// FSWarp's buffers (+0x34): ten self-relative pointers (target - &field) and a flag (0x2cc8a4)
struct WarpBuffers {
    u8 _00[0x10];
    be<s32> rel[10];   // 0x10 10, 0x1c, 8, 0x18 bytes (alloc), 0x20, 0x20, 0x50, 0x40, 8, 0x20 (16-aligned)
    u8 ready;          // 0x38 0 (0x80 after a reset)
    u8 _39[3];
    // the target of rel[i], or null (the lwzu/add/beq every reader inlines)
    u8* buf(int i) {
        const s32 v = rel[i];
        return v == 0 ? nullptr : ptr<u8>(u32(addr_of(&rel[i]) + u32(v)));
    }
};
GOWC_SIZE(WarpBuffers, 0x3c);
void warp_state_construct(u8* s);         // 0x2c803c
void warp_buffers_reset2(WarpBuffers* w);  // 0x2c80ec

// a cell of the warp grid (0x14 bytes)
struct WarpCell {
    be<f32> d[4];      // 0x00 0
    be<u32> color;     // 0x10 0x80808080
};

struct FSWarp : RenderEffect {
    WarpBuffers bufs;                // 0x34
    be<f32> draw_v[5][4];            // 0x70 the draw's vectors (fswarp_draw2.cpp: centre, radii, three colours x128)
    be<f32> draw_f;                  // 0xc0 buffer 6's float
    be<f32> _c4;                     // 0xc4 0: the ripple phase (kept in 0 .. 0x20000, grid mode 3)
    be<f32> pos[4];                  // 0xc8 the warp's world point (buffer 6's projected mode)
    be<s16> _d8;                     // 0xd8 -1
    be<s16> _da;
    be<s16> _dc;                     // 0xdc -1
    be<u16> _de;                     // 0xde 0
    be<s32> cols;                    // 0xe0 render width / 32 + 1
    be<s32> rows;                    // 0xe4 render height / 32 + 1
    bep<WarpCell> grid;              // 0xe8 cols * rows cells
    be<u32> _ec;                     // 0xec 0
    be<u32> _f0;                     // 0xf0 1
    be<s32> _f4;                     // 0xf4 -1
    be<u64> _f8;                     // 0xf8 0
    be<u32> _100;                    // 0x100 1
    bep<mem::DoubleArena> arena;     // 0x104 0xde00 bytes (0x11500 from 640 pixels wide)
};
GOWC_SIZE(FSWarp, 0x108);

// the spare-target command (0x24 bytes): saves the colour target to the spare one, or brings it back
struct SpareTargetCmd : RenderCmd {
    be<u32> restored;              // 0x18
    be<u32> save;                  // 0x1c
    bep<mem::DoubleArena> arena;   // 0x20 0xb80 bytes
};
GOWC_SIZE(SpareTargetCmd, 0x24);

void render_effect_construct(RenderEffect* e, u32 mask);   // 0x278bfc
void render_effect_keys_clear(RenderEffect* e);            // 0x2782a8
void render_effect_claim(RenderEffect* e, u32 kind);       // 0x278294 (the effect of its kind, 0x7f0e78)
EffectKey* render_effect_key_add(RenderEffect* e, s32 key, u32 owner, f32 value);   // 0x2783a0
void render_effect_ramps2(RenderEffect* e);                  // 0x278914 the second list's keys
void bloom_construct(void* fx, u32 mask);          // 0x2c6518
void fswarp_construct(void* fx, u32 mask);         // 0x2cd8d8
void spare_target_cmd_construct(void* fx, u32 mask);   // 0x2cdf4c
void camera_filter_construct(void* fx, u32 mask);  // 0x2c74c8
void fog_construct(void* fx, u32 mask);            // 0x2c4da0
void effect_script_activate2(engine::C4Obj* o);    // 0x4257a8 ... (the effects' script objects, effects.cpp)
void effect_script_release2(engine::C4Obj* o);     // 0x4257e4 ...
void bloom_script_run2(engine::C4Obj* o);          // 0x425c18
void fswarp_script_run2(engine::C4Obj* o);         // 0x425d20
void camera_filter_script_run2(engine::C4Obj* o);  // 0x425a08
void fog_script_run2(engine::C4Obj* o);            // 0x425b10

}  // namespace gowc::render
