// SuperMedo God of War Collection PC - decompiled GOW2: the model's world joints.
// GOW1's are engine/model.cpp model_update 0x163d48 and model_skin 0x16376c (not a shared file: most of its
// functions are still unchecked against GOW2). GOW2's model_skin is GOW1's code over the GOW2 Model layout
// (model.h; its fmadds take the operands the other way round: the same products); GOW2's model_update has no
// lazy allocation of the world joints (GOW2's model_construct allocates them).
#include <cmath>

#include "gow1/engine/model.h"
#include "gow1/render/view.h"

namespace gowc::engine {

namespace {
inline f32 fmadd(f32 a, f32 b, f32 c) { return std::fma(a, b, c); }
inline Vec4& row(Mat4& m, int r) { return reinterpret_cast<Vec4*>(m.m)[r]; }
}  // namespace

// World joint matrices from the local ones, parents before children, starting below the root (out[0]).
// A joint is visible when there are no joint flags, or its parent is visible and its flag is set.
// @gow2 00258240
void model_skin(Model* m, Mat4* out, const Mat4* root) {
    JointDef* joints = m->joints;
    Mat4* local = m->local_joints;
    be<u32>* jflags = m->joint_flags;
    out[0] = *root;
    s32 first = s16(joints[0].child);
    s32 n = u16(m->num_joints);
    if (first < 0 || first >= n) return;
    for (s32 j = first; j < n; j++) {
        s32 p = s16(joints[j].parent);
        const Mat4& P = out[p];
        const Mat4& L = local[j];
        Mat4 w;
        for (int r = 0; r < 4; r++) {
            f32 l0 = L.m[r * 4], l1 = L.m[r * 4 + 1], l2 = L.m[r * 4 + 2], l3 = L.m[r * 4 + 3];
            for (int c = 0; c < 4; c++) {
                f32 v = l1 * f32(P.m[4 + c]);
                v = fmadd(l0, P.m[c], v);
                v = fmadd(l2, P.m[8 + c], v);
                w.m[r * 4 + c] = fmadd(l3, P.m[12 + c], v);
            }
        }
        u32 f = joints[j].flags;
        if (f & (kJointFixOrtho | kJointFixUniform)) joint_fix_scale(&row(w, 0), &row(w, 1), &row(w, 2), &row(w, 3), f);
        out[j] = w;
        if (!jflags || (model_joint_is_visible(m, p) && u32(jflags[j]) != 0))
            m->joint_visible[j >> 5] = u32(m->joint_visible[j >> 5]) | (1u << (j & 31));
    }
}

// The world joints when the owner moved since they were made: the root (the owner's world times the model's
// root matrix), the visibility bits cleared but the root joint's, then the skeleton below it.
// @gow2 0025881c
void model_update(Model* m, u64 stamp) {
    Instance* owner = m->owner;
    const Mat4* parent = &owner->local;
    if (s16(owner->joint) != kJointNone) {
        if (u64(owner->stamp) != u64(g_xform_stamp)) node_update_world(owner, g_xform_stamp);
        parent = &owner->world;
    }
    if (u64(owner->stamp) <= u64(m->stamp)) return;
    Mat4 r;
    gowc::render::mat4_mul(&r, model_root_matrix(m), parent);
    if (u16(m->num_visible_words) != 0)
        for (u32 i = 0; i < u16(m->num_visible_words); i++) m->joint_visible[i] = 0;
    u32 rj = u16(m->root_joint);
    m->joint_visible[rj >> 5] = u32(m->joint_visible[rj >> 5]) | (1u << (rj & 31));
    if (s16(m->joints.get()[rj].child) < 0) {
        m->world_joints.get()[rj] = r;
        m->stamp = stamp;
    } else {
        model_skin(m, m->world_joints, &r);
        m->stamp = stamp;
    }
}

}  // namespace gowc::engine
