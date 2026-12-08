// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a model's pose reset (moved from
// src/gow1/engine/model.cpp; GOW2 0x2570fc is the same code with Model's GOW2 layout).
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/instance.h"
#include "gow1/render/view.h"

namespace gowc::engine {

namespace {
inline Vec4& row(Mat4& m, int r) { return reinterpret_cast<Vec4*>(m.m)[r]; }
}  // namespace

// @gow1 001616c0 @gow2 002570fc
void model_reset_pose(Model* m) {
    if (!m->skel) {
        Mat4* j = m->local_joints;
        const Vec4* a = m->angles;
        mat_rotation(a->x, a->y, a->z, j);
        const Vec4* s = m->scale;
        f32 sx = s->x, sz = s->z, sy = s->y;
        for (int c = 0; c < 4; c++) j->m[c] = f32(j->m[c]) * sx;
        for (int c = 4; c < 8; c++) j->m[c] = f32(j->m[c]) * sy;
        for (int c = 8; c < 12; c++) j->m[c] = f32(j->m[c]) * sz;
        row(*j, 3) = *m->pos.get();
    } else {
        const Mat4* bind = reinterpret_cast<const Mat4*>(m->skel.get() + 0x30);
        Mat4* j = m->local_joints;
        for (u32 i = 0; i < u16(m->num_joints); i++) j[i] = bind[i];
    }
    g_xform_stamp = u64(g_xform_stamp) + 1;
    m->stamp = 0;
}

// World matrix of a joint built from the local joint chain (joint 0 is not part of the chain).
// @gow1 00161d3c @gow2 00258024  (GOW2: the same code with Model's GOW2 layout)
Mat4* model_joint_world(Mat4* out, Model* m, s32 joint) {
    Instance* owner = m->owner;
    Mat4* local = m->local_joints;
    JointDef* joints = m->joints;
    Mat4 acc;
    for (int i = 0; i < 16; i++) acc.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    while (joint > 0) {
        Mat4 t;
        gowc::render::mat4_mul(&t, &acc, &local[joint]);
        acc = t;
        joint = s16(joints[joint].parent);
    }
    Mat4 t;
    gowc::render::mat4_mul(&t, &acc, model_root_matrix(m));
    const Mat4* parent = &owner->local;
    if (s16(owner->joint) != kJointNone) {
        if (u64(owner->stamp) != u64(g_xform_stamp)) node_update_world(owner, g_xform_stamp);
        parent = &owner->world;
    }
    gowc::render::mat4_mul(out, &t, parent);
    return out;
}

// @gow1 0018d850 @gow2 00282d70  the class 15 object's level (its class's slot 0x50)
u8* model_obj_level(ModelObj* o) {
    ObjClass* c = obj_class_by_index(15);
    return static_cast<u8*>(c->vt->slot_50(c, o));
}

}  // namespace gowc::engine
