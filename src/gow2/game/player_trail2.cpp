// SuperMedo God of War Collection PC - decompiled GOW2: the player's own sword trail a frame (player_frame2's last
// step 0x94694; GOW1 has no such step): the "MAT_swordtrail" object at the player +0x18c keeps two points in the
// hero's space (the middle of the two hand joints and the trail joint), its brightness follows how much the trail
// faces the camera, and it is drawn while a move asks for it (flag 2).
#include <cmath>

#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/render/view.h"
#include "gow2/game/follow_cam2.h"

namespace gowc::engine {
Mat4* model_joint_world(Mat4* out, Model* m, s32 joint);   // 0x258024 (src/engine/engine/model_pose.cpp)
f32 obj_time_rate2(ObjHdr* o, s32 group);                  // 0x24be88 (class3_track2.cpp)
}  // namespace gowc::engine
namespace gowc::render {
void mat4_inverse_rigid(engine::Mat4* out, const engine::Mat4* in);              // 0x2b86a0 (view_math.cpp)
engine::Vec4* view_to_camera2(engine::Vec4* out, View* v, engine::Vec4 p);      // 0x29af0c (gow2 view.cpp)
}  // namespace gowc::render

namespace gowc::game {
void trail_obj_set_on2(u8* o, u32 on);   // 0x23be40 (blades2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

using engine::Mat4;
using engine::Vec4;

struct V {
    f32 x, y, z, w;
};

// a joint's world matrix: the model's cached one when current, else built
Mat4 joint_world(engine::Model* m, s32 j) {
    if (u64(m->stamp) == u64(engine::g_xform_stamp)) return m->world_joints.get()[j];
    Mat4 out;
    engine::model_joint_world(&out, m, j);
    return out;
}
V row3(const Mat4& m) { return {m.m[12], m.m[13], m.m[14], m.m[15]}; }
}  // namespace

// @gow2 0023be48  a trail object's colour (+0x14c..+0x158)
void trail_obj_set_color2(u8* o, Vec4 c) {
    f(o, 0x14c) = f32(c.x);
    f(o, 0x150) = f32(c.y);
    f(o, 0x154) = f32(c.z);
    f(o, 0x158) = f32(c.w);
}

// @gow2 00094694  the player's sword trail a frame: no trail joint (creature +0x27c -1) or hand joints (+0x3d0 / +0x3d2,
// 2 on) leaves it. P = the trail joint's place, M = the middle of the hands. The points kept last frame (trail
// +0x20: two, in the hero's space x1/16) are brought out through the last hero matrix (trail +0x24..); the
// brightness is (|z| of (M - P) x (B - P) + |z| of (B - A) x (M - A), in the camera's space) / 512, at most 1. Then
// the hero's matrix is kept, M and P go back in the hero's space (x16), the trail runs at the hero's time rate
// (+0x15c, flag 4 at +0x140) and is drawn while a hit volume move has flag 2
void player_trail2(u8* p) {
    u8* c = p8(u32(w(p, 4)));
    const s16 jt = s16(at<be<u16>>(c, 0x27c));
    if (jt == -1) return;
    auto* model = ptr<engine::Model>(u32(w(p8(u32(w(c, 4))), 0xfc)));
    const V P = row3(joint_world(model, jt));
    const s16 ja = s16(u16(u32(at<be<u16>>(c, 0x3d0)) + 2));
    if (ja == -1) return;
    const s16 jb = s16(u16(u32(at<be<u16>>(c, 0x3d2)) + 2));
    if (jb == -1) return;
    const V a = row3(joint_world(model, ja));
    const V b = row3(joint_world(model, jb));
    const V M{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f, (a.w + b.w) * 0.5f};   // TOC 0x53a784

    u8* view = nullptr;
    if (const u32 st = g_follow_vols2.state; st) view = p8(u32(w(p8(st), 0xc)));
    u8* t = p8(u32(w(p, 0x18c)));
    const f32 k = 0.0625f;   // TOC 0x53a82c
    u8* pts = p8(u32(w(t, 0x20)));
    // the old points through the old matrix (rows at trail +0x24 / +0x34 / +0x44 / +0x54)
    auto old = [&](u32 o) {
        const f32 x = f32(f(pts, o)) * k, y = f32(f(pts, o + 4)) * k, z = f32(f(pts, o + 8)) * k,
                  ww = f32(f(pts, o + 0xc)) * k;
        V r;
        for (int i = 0; i < 3; i++) {
            const u32 col = 4 * u32(i);
            f32 v = y * f32(f(t, 0x34 + col));
            v = std::fmaf(x, f(t, 0x24 + col), v);
            v = std::fmaf(z, f(t, 0x44 + col), v);
            v = std::fmaf(ww, f(t, 0x54 + col), v);
            (&r.x)[i] = v;
        }
        r.w = 0.0f;
        return r;
    };
    const V A = old(0), B = old(0x10);
    // n1 = (M - P) x (B - P)
    const f32 ux = M.x - P.x, uy = M.y - P.y, uz = M.z - P.z;
    const f32 vx = B.x - P.x, vy = B.y - P.y, vz = B.z - P.z;
    Vec4 n1;
    n1.x = std::fmaf(uy, vz, -(uz * vy));
    n1.y = std::fmaf(uz, vx, -(ux * vz));
    n1.z = std::fmaf(ux, vy, -(uy * vx));
    n1.w = 0.0f;
    Vec4 c1;
    render::view_to_camera2(&c1, ptr<render::View>(addr_of(view)), n1);
    // n2 = (B - A) x (M - A)
    const f32 dx = B.x - A.x, dy = B.y - A.y, dz = B.z - A.z;
    const f32 ex = M.x - A.x, ey = M.y - A.y, ez = M.z - A.z;
    Vec4 n2;
    n2.x = std::fmaf(dy, ez, -(dz * ey));
    n2.y = std::fmaf(dz, ex, -(dx * ez));
    n2.z = std::fmaf(dx, ey, -(dy * ex));
    n2.w = 0.0f;
    Vec4 c2;
    render::view_to_camera2(&c2, ptr<render::View>(addr_of(view)), n2);
    f32 s = (std::fabs(f32(c1.z)) + std::fabs(f32(c2.z))) * 0.001953125f;   // TOC 0x53a924
    if (s <= 0.0f) s = 0.0f;
    else if (!(s < 1.0f)) s = 1.0f;
    Vec4 col;
    col.x = s;
    col.y = s;
    col.z = s;
    col.w = 1.0f;
    trail_obj_set_color2(p8(u32(w(p, 0x190))), col);

    // the hero's matrix (its world one when it follows a joint) kept; M and P put in its space
    auto* inst = ptr<engine::Instance>(u32(w(c, 4)));
    const Mat4* hm = &inst->local;
    if (s16(inst->joint) != -1) {
        if (u64(inst->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(inst, engine::g_xform_stamp);
        hm = &inst->world;
    }
    Mat4 inv;
    render::mat4_inverse_rigid(&inv, hm);
    auto local = [&](const V& q) {
        V r;
        for (int i = 0; i < 4; i++) {
            f32 v = q.y * f32(inv.m[4 + i]);
            v = std::fmaf(q.x, inv.m[i], v);
            v = std::fmaf(q.z, inv.m[8 + i], v);
            v = std::fmaf(q.w, inv.m[12 + i], v);
            (&r.x)[i] = v;
        }
        return r;
    };
    const V ml = local(M), pl = local(P);
    t = p8(u32(w(p, 0x18c)));
    for (u32 i = 0; i < 16; i++) f(t, 0x24 + 4 * i) = f32(hm->m[i]);
    t = p8(u32(w(p, 0x18c)));
    pts = p8(u32(w(t, 0x20)));
    const f32 k16 = 16.0f;   // TOC 0x53a8a8
    f(pts, 0) = ml.x * k16;
    f(pts, 4) = ml.y * k16;
    f(pts, 8) = ml.z * k16;
    f(pts, 0xc) = ml.w * k16;
    f(pts, 0x10) = pl.x * k16;
    f(pts, 0x14) = pl.y * k16;
    f(pts, 0x18) = pl.z * k16;
    f(pts, 0x1c) = pl.w * k16;

    u8* tm = p8(u32(w(p, 0x190)));
    const f32 rate = engine::obj_time_rate2(reinterpret_cast<engine::ObjHdr*>(inst), 0);
    f(tm, 0x15c) = rate;
    w(tm, 0x140) = u32(w(tm, 0x140)) | 4u;
    u8* hv = p8(u32(w(c, 0x1c0)));
    u32 flags = u32(w(p8(u32(w(hv, 0x44))), 0x5c)) & 2u;
    u8* head = hv + 0xa8;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) flags |= u32(w(p8(u32(w(n, 8))), 0x2b0)) & 2u;
    trail_obj_set_on2(p8(u32(w(p, 0x190))), flags ? 1u : 0u);
}

}  // namespace gowc::game
