// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: a model's joint matrices for drawing (moved from
// src/gow1/engine/model.cpp). The same code in both games over the per-game Model layout
// (model.h); GOW2's fmadds take some operands the other way round (the same products).
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"

#include <bit>
#include <cmath>

namespace gowc::engine {

namespace {
inline f32 fmadd(f32 a, f32 b, f32 c) { return std::fma(a, b, c); }   // PPU fmadds: one rounding
inline f32 fmsub(f32 a, f32 b, f32 c) { return std::fma(a, b, -c); }  // fmsubs
inline Vec4& row(Mat4& m, int r) { return reinterpret_cast<Vec4*>(m.m)[r]; }
}  // namespace

// Rows 0..2 of a joint matrix after the joint's fix-up flags; the scale is the length of row 0.
// @gow1 00161f58 @gow2 002577c0
void joint_fix_scale(Vec4* r0, Vec4* r1, Vec4* r2, Vec4* r3, u32 flags) {
    f32 len = std::sqrt(fmadd(r0->z, r0->z, fmadd(r0->x, r0->x, f32(r0->y) * f32(r0->y))));
    if (flags & kJointFixUniform) {
        *r0 = Vec4{len, 0.0f, 0.0f, 0.0f};
        *r1 = Vec4{0.0f, len, 0.0f, 0.0f};
        r2->w = 0.0f;
        r2->x = 0.0f;
        r2->y = 0.0f;
        r2->z = len;
    }
    if (flags & kJointFixOrtho) {
        // row 0 is rebuilt as row1 x row3 (sic: the translation row), then the rotation is orthonormalized
        f32 ax = r3->x, ay = r3->y, az = r3->z;
        f32 bx = r1->x, by = r1->y, bz = r1->z;
        Mat4 in, res;
        row(in, 0) = Vec4{fmsub(az, by, ay * bz), fmsub(ax, bz, az * bx), fmsub(ay, bx, ax * by), 0.0f};
        row(in, 1) = *r1;
        row(in, 2) = *r2;
        row(in, 3) = *r3;
        mat4_orthonormalize(&res, &in);
        Vec4* rows[3] = {r0, r1, r2};
        for (int r = 0; r < 3; r++) {
            rows[r]->x = len * f32(res.m[r * 4 + 0]);
            rows[r]->y = len * f32(res.m[r * 4 + 1]);
            rows[r]->z = len * f32(res.m[r * 4 + 2]);
            rows[r]->w = len * f32(res.m[r * 4 + 3]);
        }
    }
}

// w = L x P with the PPU's order: row r of w is l1 * P.row1, then + l0 * P.row0, + l2 * P.row2, + l3 * P.row3
void joint_mul(Mat4& w, const Mat4& L, const Mat4& P) {
    for (int r = 0; r < 4; r++) {
        const f32 l0 = L.m[r * 4], l1 = L.m[r * 4 + 1], l2 = L.m[r * 4 + 2], l3 = L.m[r * 4 + 3];
        for (int c = 0; c < 4; c++) {
            f32 v = l1 * f32(P.m[4 + c]);
            v = fmadd(l0, P.m[c], v);
            v = fmadd(l2, P.m[8 + c], v);
            w.m[r * 4 + c] = fmadd(l3, P.m[12 + c], v);
        }
    }
}

namespace {
// The skinned joints are the set bits of the bitmap just before the skeleton's inverse bind matrices,
// taken lowest first (consumed bits are cleared from the current word).
struct SkinBits {
    const be<u32>* words = nullptr;
    u32 word = 0;   // index of the current word
    u32 bits = 0;   // its bits not taken yet
    void start(const be<u32>* w) {
        words = w;
        bits = words[0];
        while (bits == 0) bits = words[++word];
    }
    u32 next() {
        while (bits == 0) bits = words[++word];
        const u32 low = bits & (0u - bits);
        bits ^= low;
        return word * 32 + u32(std::countr_zero(low));
    }
};

// 0x1631bc / 0x1626fc / 0x164e40 / 0x164010 are one routine compiled four times: with or without the
// per-joint flags (a joint with flag 0 is skipped) and with or without the skinning matrices.
// The PS3 code keeps the last parent matrix in registers; it always equals out[parent].
template <bool kFlagged, bool kBlend>
void draw_joints(f32 depth, Model* m, Mat4* out, Mat4* blend, const Mat4* mv) {
    JointDef* joints = m->joints;
    Mat4* local = m->local_joints;
    be<u32>* jflags = m->joint_flags;
    const Mat4* bind = nullptr;
    u32 nbind = 0, k = 0, next = 0;
    SkinBits bits;
    if constexpr (kBlend) {
        u8* skel = m->skel;
        bind = reinterpret_cast<const Mat4*>(skel + u32(*reinterpret_cast<be<u32>*>(skel + 0xc)));
        nbind = *reinterpret_cast<be<u32>*>(skel + 0x10);
        bits.start(reinterpret_cast<const be<u32>*>(bind) - 8);
        next = bits.next();
    }
    out[0] = *mv;
    if constexpr (kBlend) {
        if (next == 0) {
            joint_mul(blend[0], bind[0], *mv);
            k = 1;
            if (nbind > 1) next = bits.next();
        } else {
            blend[0] = *mv;
        }
    }
    const s32 first = s16(joints[0].child);
    const s32 n = u16(m->num_joints);
    if (first < 0 || first >= n) return;
    for (s32 j = first; j < n; j++) {
        const s32 p = s16(joints[j].parent);
        const bool shown = model_joint_is_visible(m, u32(p)) && (!kFlagged || u32(jflags[j]) != 0) &&
                           f32(joints[j].lod) <= depth;
        if (!shown) {
            if constexpr (kBlend) {
                // a skipped skinned joint still uses up its bind matrix
                if (next == u32(j)) {
                    ++k;
                    if (k < nbind) next = bits.next();
                }
            }
            continue;
        }
        Mat4 w;
        joint_mul(w, local[j], out[p]);
        const u32 f = joints[j].flags;
        if (f & (kJointFixOrtho | kJointFixUniform)) joint_fix_scale(&row(w, 0), &row(w, 1), &row(w, 2), &row(w, 3), f);
        out[j] = w;
        m->joint_visible[u32(j) >> 5] = u32(m->joint_visible[u32(j) >> 5]) | (1u << (j & 31));
        if constexpr (kBlend) {
            if (next == u32(j)) {
                joint_mul(blend[j], bind[k], w);
                ++k;
                if (k < nbind) next = bits.next();
            } else {
                blend[j] = w;
            }
        }
    }
}
}  // namespace

// @gow1 001631bc @gow2 0025b120
void model_draw_joints(f32 depth, Model* m, Mat4* out, const Mat4* mv) {
    draw_joints<false, false>(depth, m, out, nullptr, mv);
}

// @gow1 001626fc @gow2 0025a660
void model_draw_joints_flagged(f32 depth, Model* m, Mat4* out, const Mat4* mv) {
    draw_joints<true, false>(depth, m, out, nullptr, mv);
}

// @gow1 00164e40 @gow2 00259888
void model_draw_joints_blend(f32 depth, Model* m, Mat4* out, Mat4* blend, const Mat4* mv) {
    draw_joints<false, true>(depth, m, out, blend, mv);
}

// @gow1 00164010 @gow2 00258a58
void model_draw_joints_blend_flagged(f32 depth, Model* m, Mat4* out, Mat4* blend, const Mat4* mv) {
    draw_joints<true, true>(depth, m, out, blend, mv);
}

// The world matrices of joint `joint` and the joints after it, up to `to` (-1: all), from their local ones
// (after an IK pass changed a local matrix): the walk stops at the first joint outside `joint`'s subtree.
// The PS3 keeps the parent matrix in registers (the one just made when the parent is the joint before);
// it always equals world[parent].
// Moved from src/gow1/engine/model.cpp; GOW2's 0x25ac38 is the same code over its Model layout.
// @gow1 00162cd4 @gow2 0025ac38
void model_world_joints_from(Model* m, s32 joint, s32 to) {
    if (joint < 0) return;
    JointDef* joints = m->joints;
    Mat4* world = m->world_joints;
    const Mat4* local = m->local_joints;
    if (to == -1) to = u16(m->num_joints);
    for (s32 j = joint; j < to; j++) {
        const s32 p = s16(joints[j].parent);
        if (p < joint && joint < j) return;
        Mat4 w;
        joint_mul(w, local[j], world[p]);
        const u32 f = joints[j].flags;
        if (f & (kJointFixOrtho | kJointFixUniform)) joint_fix_scale(&row(w, 0), &row(w, 1), &row(w, 2), &row(w, 3), f);
        world[j] = w;
    }
}

}  // namespace gowc::engine
