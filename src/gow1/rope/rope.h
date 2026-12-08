// SuperMedo God of War Collection PC - decompiled GOW1: ropes (PS3 0x7c454-0x8c77c).
//
// Two kinds of object live in this unit:
//  * SkinnedRope (vtable 0x4d1ff8 over the actor root 0x4d1af8): the SCR_RopeSkinned script object. A chain
//    of 0x40-byte mass points hangs from a joint of its instance's model; each point drives one joint of the
//    skeleton (the joint's child chain, ordered by distance). It is simulated with springs between
//    neighbours and next-but-one neighbours, plus "anchors" (things holding the rope at a distance along
//    it). Its tuning is a "Rope" tweak template instance (RopeTweaks, the 0xbc-byte pool).
//  * the creature actor classes (PhysActor-derived, vtables 0x4d2098 and 0x4d2140; bar_soldier.cpp).
// Positions inside the simulation are in 1/16 units (the model's are multiplied by 1/16 on the way in).
#pragma once
#include "gow1/engine/object.h"
#include "gow1/vfs/tweak_template.h"

namespace gowc::rope {

using engine::Mat4;
using engine::Vec4;

// one mass point of a skinned rope
struct RopePoint {
    Vec4 pos;                 // 0x00
    Vec4 vel;                 // 0x10
    Vec4 force;               // 0x20 cleared after each step (y: -gravity * mass)
    be<f32> mass;             // 0x30 the template's segment mass, plus the anchors' share
    bep<Mat4> joint;          // 0x34 the skeleton's local joint matrix this point drives
    u8 _38[8];
};
GOWC_SIZE(RopePoint, 0x40);

// something holding the rope at a distance along it (a hand, a foot)
struct RopeAnchor {
    Vec4 force;               // 0x00 applied to the two points around dist (rope_set_anchor); cleared per frame
    be<f32> dist;             // 0x10 distance along the rope (from the top)
    be<f32> strength;         // 0x14 how fast the weight follows: 10 pinned ropes, 100 free ones
    be<f32> weight;           // 0x18 0..strength: the mass the anchor adds
    be<f32> width;            // 0x1c half the length of rope it covers
    be<u32> used;             // 0x20
};
GOWC_SIZE(RopeAnchor, 0x24);

// the "Rope" tweak template's instance (0xbc bytes, the pool at 0x53ae14)
struct RopeTweaks : vfs::TemplateInstance {
    be<f32> segment_mass;     // 0x14 0.2
    be<f32> spring_k;         // 0x18 10000
    be<f32> spring_d;         // 0x1c 10
    be<f32> spring_k2;        // 0x20 500 (next-but-one neighbours)
    be<f32> spring_d2;        // 0x24 5
    be<f32> brace_k;          // 0x28 5000 (the anchors' springs to the top point)
    be<f32> brace_d;          // 0x2c 5
    be<f32> global_damping;   // 0x30 0.003
    be<f32> gravity;          // 0x34 9.82
    be<s32> over_sample;      // 0x38 8 steps per 1/60 s
    char slide_sound[0x18];   // 0x3c
    char grab_sound[0x18];    // 0x54
    char initial_grab_sound[0x18];   // 0x6c
    char grab_effect[0x18];   // 0x84
    char swing_sound[0x18];   // 0x9c
    be<u16> dir_type;         // 0xb4 "Rope Dir Type"
    u8 _b6[2];
    be<u32> frame;            // 0xb8 the video frame (render::g_video.frame, 0x6d09ac) when last touched
};
GOWC_SIZE(RopeTweaks, 0xbc);

// the SCR_RopeSkinned script data (9 words, swapped by rope_skinned_setup 0x3574e0)
struct RopeScript {
    be<s32> tweaks;           // 0x00 the Rope template instance's ref num
    be<f32> length;           // 0x04
    be<u32> _08;
    be<u32> pinned;           // 0x0c the bottom end is pinned at `pin`
    be<u32> pin_hold;         // 0x10 ... and held there (flag 2)
    be<u32> frozen;           // 0x14 never simulated (flag 4)
    be<f32> pin[3];           // 0x18
};
GOWC_SIZE(RopeScript, 0x24);

// a class 15 model part's bounding sphere (at its +0x124), what the visibility code tests
struct RopeBounds {
    u8 _00[4];
    be<f32> radius;           // 0x04
    be<f32> centre[3];        // 0x08 in the joint's space
};

enum : u32 {
    kRopePinned = 1,          // a point (pin_point) is held at `pin`
    kRopePinHold = 2,
    kRopeFrozen = 4,
};

struct SkinnedRope {
    bep<const void> vt;       // 0x000 0x4d1ff8
    bep<engine::Instance> instance;   // 0x004
    Vec4 pin;                 // 0x008 where pin_point is held (1/16 units)
    Vec4 _18;                 // 0x018 the model part's matrix row 2 at construction
    Vec4 root;                // 0x028 the joint's position (1/16 units)
    be<s32> pin_point;        // 0x038 -1
    bep<RopePoint> points;    // 0x03c count of them, from the heap current at construction
    be<u32> joint;            // 0x040 the joint it hangs from
    bep<RopeBounds> bounds;   // 0x044
    be<u32> _48;              // 0x048 from the model part (+0xe8 -> +0 -> +0x34): the joint whose space the bounds use (0x7ca50)
    be<s32> count;            // 0x04c points
    be<f32> seg_rest;         // 0x050 rest length of a segment: length / (count - 1)
    be<f32> seg;              // 0x054 segment length used to place things along the rope
    be<f32> length;           // 0x058
    RopeAnchor anchors[16];   // 0x05c
    be<s32> anchor_count;     // 0x29c
    be<u32> flags;            // 0x2a0 kRope*
    be<f32> settle;           // 0x2a4 time without movement (> 0.2 s: the simulation stops)
    be<f32> damping;          // 0x2a8 velocity loss per step; decays to the template's global damping
    be<u32> frame;            // 0x2ac render::g_video.frame of the last update (-1)
    bep<RopeScript> script;   // 0x2b0
    bep<RopeTweaks> tweaks;   // 0x2b4
};
GOWC_OFFSET(SkinnedRope, points, 0x3c);
GOWC_OFFSET(SkinnedRope, anchors, 0x5c);
GOWC_OFFSET(SkinnedRope, anchor_count, 0x29c);
GOWC_OFFSET(SkinnedRope, tweaks, 0x2b4);
GOWC_SIZE(SkinnedRope, 0x2b8);

// rope.cpp
void rope_point_at(Vec4* out, const SkinnedRope* r, f32 dist);                            // 0x7c878
Vec4* rope_anchor_point(Vec4* out, const SkinnedRope* r, s32 n);                          // 0x7c98c
s32 rope_anchor_add(SkinnedRope* r, f32 dist, f32 width);                                // 0x7c7ac
void rope_anchor_remove(SkinnedRope* r, s32 n);                                          // 0x7c820
f32 rope_anchor_dist(const SkinnedRope* r, s32 n);                                       // 0x7c858
f32 rope_closest(SkinnedRope* r, Vec4 target, f32* dist_out);                            // 0x7cdac
f32 rope_anchor_move(SkinnedRope* r, s32 n, f32 dist);                                   // 0x7cfec the distance got
void rope_set_anchor(SkinnedRope* r, u32 n, Vec4 force);                                 // 0x7cd60
bool rope_anchor_can_move(SkinnedRope* r, s32 n, Vec4 delta);                            // 0x7d724
f32 rope_pin(SkinnedRope* r, f32 dist, Vec4 pos);                                        // 0x7d8cc
void rope_skinned_construct(SkinnedRope* r, engine::Obj* script_obj, RopeScript* s);     // 0x7ddd4
void rope_simulate(SkinnedRope* r);                                                      // 0x7ee58
void rope_tweaks_defaults(RopeTweaks* t);                                                // 0x7c6ec
void rope_tweaks_touch(RopeTweaks* t);                                                   // 0x7c75c

}  // namespace gowc::rope
