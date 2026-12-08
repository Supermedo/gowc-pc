// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: SCR_cloth, a grid of points hung from a model's
// joints (one joint per point of the level data's grid), simulated with Verlet steps and length constraints,
// pushed out of spheres on the model's joints, and written back into the model's joints each frame.
// Per-game layout (docs/DECOMP_GUIDE.md "Per-game struct layouts"; GOW2 offsets in brackets): GOW2 adds the
// placed point count at 0x78 (everything after it sits 4 bytes later) and replaces GOW1's tweak instance tail
// with its wind limits and the cloth's named parameter block (0xf34 bytes). The code both games share is in
// src/engine/game/cloth.cpp; GOW1-only code in cloth.cpp here, GOW2-only in src/gow2/game/cloth2.cpp.
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"

namespace gowc::vfs {
struct TemplateInstance;
}

namespace gowc::game {

// the level data of a cloth (SCR_Cloth's words, byte-swapped by scr_cloth_setup)
struct ClothData {
    be<u32> version;          // 0x00 0x102
    be<s32> base_joint;       // 0x04 the joint of point 0 (point i follows joint base + i)
    be<s32> rows;             // 0x08
    be<s32> cols;             // 0x0c
    be<u32> tweaks;           // 0x10 the reference number of its "Cloth" tweak instance
    be<s32> pin_count;        // 0x14
    be<s32> sphere_count;     // 0x18
    be<u32> flags;            // 0x1c (bit 3: the capsule collision)
    // 0x20: pin_count joint numbers of the pinned points, then sphere_count spheres of 6 words: local x, y,
    // z, radius, joint, a word kept at the sphere's +0x30
};
GOWC_SIZE(ClothData, 0x20);

struct ClothPoint {
    engine::Vec4 pos;         // 0x00
    engine::Vec4 prev;        // 0x10 the position one step ago
};
GOWC_SIZE(ClothPoint, 0x20);

// a collision sphere on a model joint (0x48 bytes)
struct ClothSphere {
    engine::Vec4 pos;         // 0x00 in the world
    engine::Vec4 pos0;        // 0x10 the position at the last frame
    be<f32> radius;           // 0x20
    be<f32> radius_now;       // 0x24 radius * grow
    be<f32> radius_now_sq;    // 0x28
    be<f32> grow;             // 0x2c eased toward 1 + (CollisionSphereScale - 1) * min(moved / 2, 1)
    be<u32> extra;            // 0x30 the data's sixth word
    engine::Vec4 local;       // 0x34 in the joint's space (w 1)
    be<s32> joint;            // 0x44
};
GOWC_SIZE(ClothSphere, 0x48);

// a bounding sphere over consecutive spheres on one joint (0x38 bytes); a group of more than three is split
// into sub-chains of two (count -1, `first` the index after the last sub-chain)
struct ClothChain {
    engine::Vec4 world;       // 0x00 the center in the world
    engine::Vec4 center;      // 0x10 in the joint's space without its scale (w 1)
    be<f32> radius;           // 0x20
    be<f32> radius_now;       // 0x24 radius * the largest sphere grow
    be<f32> radius_now_sq;    // 0x28
    be<s32> joint;            // 0x2c
    be<s32> first;            // 0x30 the first sphere
    be<s32> count;            // 0x34 spheres it covers
};
GOWC_SIZE(ClothChain, 0x38);

#if GOWC_GAME == 2
// GOW2: a cloth's parameters, a named block of the level (found by the hash in the data's +0x10)
struct ClothParams {
    be<f32> mass_min;         // 0x00
    be<f32> mass_max;         // 0x04
    be<f32> damp;             // 0x08
    be<f32> bounce;           // 0x0c
    be<f32> sphere_scale;     // 0x10
    be<f32> response_ground;  // 0x14
    be<f32> response_air;     // 0x18
    be<f32> wind[6];          // 0x1c high x, low x, high y, low y, high z, low z
    be<s32> strand_motion;    // 0x34 self-relative: (word >> 12) bytes from here (0: none), a float per point
    be<s32> sphere_grow;      // 0x38 self-relative: a float per sphere, added to its data radius
};
GOWC_SIZE(ClothParams, 0x3c);
#endif

struct Cloth {
    bep<ClothPoint> points;   // 0x000 rows x cols
    bep<engine::Vec4> rest;   // 0x004 per point: rest lengths down, right, down-left, down-right
    be<s32> count;            // 0x008 rows * cols
    be<s32> cols;             // 0x00c
    be<s32> rows;             // 0x010
    be<s32> pins[16];         // 0x014 pinned points
    be<s32> pin_count;        // 0x054
    be<f32> damp;             // 0x058 DampGravity (the velocity kept)
    be<f32> bounce;           // 0x05c CollisionBounce
    be<f32> response_ground;  // 0x060 MotionResponceGround
    be<f32> response_air;     // 0x064 MotionResponceAir
    be<f32> mass_min;         // 0x068 ClothMassMin
    be<f32> mass_max;         // 0x06c ClothMassMax
    bep<engine::Model> model; // 0x070
    be<s32> base_joint;       // 0x074
#if GOWC_GAME == 2
    be<s32> placed;           // [0x078] rows * cols when the grid was placed (the strand motions read)
#endif
    be<s32> parent_joint;     // 0x078 [0x7c] the base joint's parent
    bep<const ClothData> data;// 0x07c
    be<s32> sphere_count;     // 0x080
    ClothChain chains[24];    // 0x084
    be<s32> chain_count;      // 0x5c4
    be<u32> flags;            // 0x5c8 the data's flags | 2 (bit 1: the first frame follows the motion fully)
    ClothSphere spheres[24];  // 0x5cc
    engine::Vec4 pin_pos[16]; // 0xc8c the pinned points' targets
    engine::Mat4 frame;       // 0xd8c the parent joint's world matrix at the last frame
    engine::Mat4 motion;      // 0xdcc how it moved since (identity at first)
    bep<be<u32>> point_flags; // 0xe0c per point: bit 0 pinned, bit 1 free
    be<s32> _e10;             // 0xe10 1
    be<s32> subdiv;           // 0xe14 1, doubled by each column subdivision
    be<s32> bind_cols;        // 0xe18 the columns of the bind pose grid
    be<s32> pin_cols;         // 0xe1c 1 + the last pinned column
    be<f32> _e20;             // 0xe20 0.85
    be<f32> sphere_scale;     // 0xe24 CollisionSphereScale
    be<f32> cell_area;        // 0xe28 the first row's mean cell area (halved by the subdivision)
    be<f32> mean_motion;      // 0xe2c the spheres' mean min(moved / 2, 1) of the last frame
#if GOWC_GAME == 1
    be<f32> strand_motion[48];// 0xe30 per row: "Strand NN Motion"
    bep<vfs::TemplateInstance> tweaks;   // 0xef0
    be<u32> render_grid;      // 0xef4
    be<u32> render_spheres;   // 0xef8
    be<u32> reset;            // 0xefc
    be<u32> show_collisions;  // 0xf00
    // 0xf04: the points, the rest lengths and the point flags (made for twice the columns and rows)
#else
    be<f32> strand_motion[48];// [0xe34] per point of the data's grid (`placed` of them; row * cols + col)
    u8 _ef4[8];               // [0xef4]
    engine::Vec4 wind_low;    // [0xefc] the wind's limits (the parameters' +0x20/+0x28/+0x30, * 16, w 0)
    engine::Vec4 wind_high;   // [0xf0c] (+0x1c/+0x24/+0x2c, * 16, w 0)
    bep<const ClothParams> params;    // [0xf1c] the level's named parameter block (data +0x10 hash)
    u8 _f20[0x14];            // [0xf20]
    // [0xf34]: the points, the rest lengths and the point flags
#endif
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Cloth, model, 0x70);
GOWC_OFFSET(Cloth, data, GOWC_PICK(0x7c, 0x80));
GOWC_OFFSET(Cloth, chains, GOWC_PICK(0x84, 0x88));
GOWC_OFFSET(Cloth, chain_count, GOWC_PICK(0x5c4, 0x5c8));
GOWC_OFFSET(Cloth, flags, GOWC_PICK(0x5c8, 0x5cc));
GOWC_OFFSET(Cloth, spheres, GOWC_PICK(0x5cc, 0x5d0));
GOWC_OFFSET(Cloth, pin_pos, GOWC_PICK(0xc8c, 0xc90));
GOWC_OFFSET(Cloth, frame, GOWC_PICK(0xd8c, 0xd90));
GOWC_OFFSET(Cloth, motion, GOWC_PICK(0xdcc, 0xdd0));
GOWC_OFFSET(Cloth, point_flags, GOWC_PICK(0xe0c, 0xe10));
GOWC_OFFSET(Cloth, bind_cols, GOWC_PICK(0xe18, 0xe1c));
GOWC_OFFSET(Cloth, sphere_scale, GOWC_PICK(0xe24, 0xe28));
GOWC_OFFSET(Cloth, mean_motion, GOWC_PICK(0xe2c, 0xe30));
GOWC_OFFSET(Cloth, strand_motion, GOWC_PICK(0xe30, 0xe34));
#if GOWC_GAME == 1
GOWC_OFFSET(Cloth, tweaks, 0xef0);
#else
GOWC_OFFSET(Cloth, wind_low, 0xefc);
GOWC_OFFSET(Cloth, params, 0xf1c);
#endif
#pragma clang diagnostic pop
GOWC_SIZE(Cloth, GOWC_PICK(0xf04, 0xf34));

void cloth_tweaks_changed(Cloth* c, vfs::TemplateInstance* inst);   // 0x11bb34 (GOW1)

// shared (src/engine/game/cloth.cpp)
f32 cloth_rest_lengths(Cloth* c);
f32 cloth_place(Cloth* c, const engine::Mat4* bind);
void cloth_chain_build(f32 scale, ClothChain* ch, ClothSphere* s, s32 first, s32 end);
void cloth_subdivide_columns(Cloth* c);
void cloth_link(f32 rest, be<f32>* a, be<f32>* b, u32 fa, u32 fb, f32& sum);
s32 cloth_spheres_update(Cloth* c);
f32 cloth_constrain(Cloth* c);
void cloth_collide_spheres(Cloth* c, ClothPoint* points);
void cloth_collide_chains(Cloth* c, ClothPoint* points);
void cloth_write_joints(Cloth* c, engine::Mat4* out);
engine::Mat4 cloth_joint_world(engine::Model* m, s32 joint);

}  // namespace gowc::game
