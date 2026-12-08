// SuperMedo God of War Collection PC - decompiled GOW1: the model (skeleton) state of an Instance.
//
// Instance::model points at one of these. It holds the local joint matrices (animated), the world joint
// matrices computed from them on demand (stamped like the transform nodes), per-joint flags and the
// joint visibility bits.
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

// one joint of the skeleton description (16 bytes)
struct JointDef {
    be<u32> flags;      // 0x00 kJointFix*
    be<s16> child;      // 0x04 first child (-1: none); entry 0's child is the first joint to compute
    be<s16> sibling;    // 0x06 next child of the same parent (-1: none)
    be<s16> parent;     // 0x08
    u8 _unk_0a[2];
    be<f32> lod;        // 0x0c computed only when the draw's depth is at least this
};
GOWC_SIZE(JointDef, 0x10);

enum : u32 {
    kJointFixOrtho = 0x2000,   // rebuild the rotation rows, keep the scale of row 0
    kJointFixUniform = 0x4000, // rows 0..2 become an axis-aligned uniform scale
};

// type-4 model definition from the level data (only the fields the engine reads)
// Per-game layout (GOW2 offsets in brackets; docs/DECOMP_GUIDE.md "Per-game struct layouts"): GOW2's
// model data has 4 bytes less before num_joints (its model_construct 0x257bec reads every field 4 earlier).
struct ModelDef {
    be<u32> id;                     // 0x00
#if GOWC_GAME == 1
    u8 _unk_04[0x24];
#else
    u8 _unk_04[0x20];
#endif
    be<u32> num_joints;             // 0x28 [0x24] low 26 bits
    bep<JointDef> joints;           // 0x2c [0x28]
    u8 _unk_30[4];
    bep<be<u32>> joint_ids;         // 0x34 [0x30]
    bep<u8> skel;                   // 0x38 [0x34]
    be<u32> root_joint;             // 0x3c [0x38]
    be<u32> flags;                  // 0x40 [0x3c] 1: per-joint flags
};
GOWC_OFFSET(ModelDef, joint_ids, GOWC_PICK(0x34, 0x30));
GOWC_OFFSET(ModelDef, flags, GOWC_PICK(0x40, 0x3c));

// Per-game layout: GOW2 keeps world_joints right after local_joints (0x54), so the fields from joint_flags
// to anim sit 4 bytes later (GOW2 offsets in brackets; checked in GOW2's model_construct 0x257bec,
// model_update 0x25881c, model_skin 0x258240, node_update_world 0x24b408, model_find_joint 0x256c6c).
struct Model {
    Mat4 root;                      // 0x00 root matrix (used when skel->_18 >= 0)
    be<u64> stamp;                  // 0x40 g_xform_stamp of the world joint matrices (0: never)
    bep<Instance> owner;            // 0x48
    bep<const ModelDef> def;        // 0x4c
    bep<Mat4> local_joints;         // 0x50
#if GOWC_GAME == 2
    bep<Mat4> world_joints;         // [0x54]
#endif
    bep<be<u32>> joint_flags;       // 0x54 [0x58] one word per joint
    bep<JointDef> joints;           // 0x58 [0x5c]
    be<u16> num_joints;             // 0x5c [0x60]
    be<u16> flags;                  // 0x5e [0x62] 1: animation bound, 2: it drives the pose
    bep<u8> skel;                   // 0x60 [0x64] skeleton resource: +0x18 s32, +0x30 bind pose matrices
    be<u32> joint_visible[8];       // 0x64 [0x68] one bit per joint
    be<u16> num_visible_words;      // 0x84 [0x88]
    be<u16> root_joint;             // 0x86 [0x8a]
    bep<Obj> anim;                  // 0x88 [0x8c] the animation player bound to this model
#if GOWC_GAME == 1
    bep<Mat4> world_joints;         // 0x8c allocated on first use (GOW2: by model_construct)
#endif
    bep<Vec4> angles;               // 0x90 single-joint models (no skel): rotation angles
    bep<Vec4> pos;                  // 0x94
    bep<Vec4> scale;                // 0x98
    bep<u8> _9c;                    // 0x9c
};
GOWC_SIZE(Model, 0xa0);
GOWC_OFFSET(Model, owner, 0x48);
GOWC_OFFSET(Model, joint_visible, GOWC_PICK(0x64, 0x68));
GOWC_OFFSET(Model, root_joint, GOWC_PICK(0x86, 0x8a));
GOWC_OFFSET(Model, world_joints, GOWC_PICK(0x8c, 0x54));
GOWC_OFFSET(Model, angles, 0x90);

inline s32 skel_root_mode(const Model* m) { return reinterpret_cast<const be<s32>*>(m->skel.get())[0x18 / 4]; }
// the model's root matrix: its own (skel->_18 >= 0) or the root joint's local matrix
inline const Mat4* model_root_matrix(const Model* m) {
    if (skel_root_mode(m) < 0) return &m->local_joints.get()[u16(m->root_joint)];
    return &m->root;
}
inline bool model_joint_is_visible(const Model* m, u32 j) {
    return (1u << (j & 31)) & u32(m->joint_visible[j >> 5]);
}

u8* anim_first_frame(u8* res);   // frame 0 of an animation resource (null: compressed); inlined in 0x37da44 / 0x136200
void model_construct(Model* m, Instance* owner, const ModelDef* def);         // 0x1622bc / 0x1624dc
void model_alloc_joint_flags(Model* m);                                  // 0x1621dc
void model_update(Model* m, u64 stamp);                                  // 0x163d48
void model_skin(Model* m, Mat4* out, const Mat4* root);                  // 0x16376c
void model_world_joints_from(Model* m, s32 joint, s32 to);               // 0x162cd4 world matrices from `joint` on (to -1: all)
void joint_fix_scale(Vec4* r0, Vec4* r1, Vec4* r2, Vec4* r3, u32 flags); // 0x161f58
void joint_mul(Mat4& w, const Mat4& L, const Mat4& P);   // (inlined) w = L x P in the PPU's order (model_joints.cpp)
// the draw's joint matrices (camera space) from mv, joints at most `depth` far; the blended variants also
// make the skinning matrices (the skeleton's inverse bind matrices times the skinned joints')
void model_draw_joints(f32 depth, Model* m, Mat4* out, const Mat4* mv);                 // 0x1631bc
void model_draw_joints_flagged(f32 depth, Model* m, Mat4* out, const Mat4* mv);         // 0x1626fc
void model_draw_joints_blend(f32 depth, Model* m, Mat4* out, Mat4* blend, const Mat4* mv);           // 0x164e40
void model_draw_joints_blend_flagged(f32 depth, Model* m, Mat4* out, Mat4* blend, const Mat4* mv);   // 0x164010
void model_free(Model* m);                                               // 0x161580 / 0x1615f0
s32 model_find_joint(Model* m, u32 id);                                  // 0x161660
void model_reset_pose(Model* m);                                         // 0x1616c0
void model_set_joint_flag(Model* m, u32 joint, u32 value);               // 0x161ab0
void model_bind_anim(Model* m, Obj* anim);                               // 0x161ac8
Mat4* model_joint_world(Mat4* out, Model* m, s32 joint);                 // 0x161d3c
bool model_bone_closest(Model* m, Vec4 p, u32 joint, u32 parent, Vec4* best, Vec4* dir);   // 0x161230
s32 model_bones_closest_down(Model* m, Vec4 p, u32 joint, s32 depth, Vec4* best, Vec4* dir);   // 0x1613e0
s32 model_bones_closest(Model* m, Vec4 p, u32 joint, s32 depth, Vec4* best, Vec4* dir);   // 0x1618f0

void instance_joint_matrix(Instance* in, s32 joint, Mat4* out);          // 0x159708
Mat4* instance_model_matrix(Mat4* out, Instance* in);                    // 0x1589a4

}  // namespace gowc::engine
