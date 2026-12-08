// SuperMedo God of War Collection PC - decompiled GOW2: the Pegasus flight's cameras, called by
// the follow camera (follow_cam2.cpp) for the "PegProjCam" camera. Each checked against the asm.
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/engine/model_obj.h"
#include "gow1/game/hero_camera.h"
#include <cmath>
#include "gow1/engine/model.h"
#include "gow1/game/actor.h"
#include "gow1/render/view.h"
#include "gow1/core/trig.h"

extern "C" {
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block
extern gowc::u8 g_0058dc30[0xec];        // the Pegasus table (unit_inits.cpp): +0xc8 the eye, +0xd8 row 1, +0xe8 a tangent
}

namespace gowc::game {
u8* screen_obj2();                          // 0x11f528 (camera_object2.cpp)
void peg_screen_frame_c12(u8* so);          // 0x12a39c (peg_screen_c12.cpp)
void screen_turbulence_shake_c9(u8* src);   // 0x120c78 (pegasus_c9.cpp)
f32 screen_speed_curve_c9();                // 0x11f534 (pegasus_c9.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
// the node's matrix: its local one (+0x20) without a joint (+0x60 -1), else its world one (+0x70), updated first
// when stale
const engine::Mat4* xform_of(u8* in) {
    if (s16(*reinterpret_cast<be<u16>*>(in + 0x60)) == -1) return reinterpret_cast<const engine::Mat4*>(in + 0x20);
    if (u64(*reinterpret_cast<be<u64>*>(in + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return reinterpret_cast<const engine::Mat4*>(in + 0x70);
}
}  // namespace

// @gow2 00122e8c  the "PegProjCam" camera: the turbulence shake from the GBL's +0x290 values (screen +0x68c bit 2;
// else +0x2d4); the camera matrix `mat` is the rider's (the screen's +4 +4 instance) at the camera node's place
// (`def`'s matrix row 3), and its look made from it
void peg_proj_cam_c10(u8* def, u8* look, u8* mat) {
    const u32 g = u32(g_00576790);
    screen_turbulence_shake_c9(p8(g + ((u32(w(screen_obj2(), 0x68c)) & 2) ? 0x290 : 0x2d4)));
    u8* rider = p8(w(p8(w(screen_obj2(), 4)), 4));
    const engine::Mat4& m = *xform_of(rider);
    for (u32 i = 0; i < 16; ++i) f(mat, i * 4) = f32(m.m[i]);
    const engine::Mat4& d = *xform_of(def);
    f(mat, 0x34) = f32(d.m[13]);
    f(mat, 0x3c) = f32(d.m[15]);
    f(mat, 0x30) = f32(d.m[12]);
    f(mat, 0x38) = f32(d.m[14]);
    cam_look_from_mat(reinterpret_cast<const engine::Mat4*>(mat), reinterpret_cast<CamLook*>(look));
}

// @gow2 00123b2c  the "PegCamera01" camera. With the screen object: the turbulence shake (GBL +0x290 with screen
// +0x68c bit 2, else +0x24c); `mat` row 1 the screen's +0x468, row 2 its +0x478 negated, row 0 row 1 x row 2, row 3
// its +0x488. The eye is the screen's +0x498 moved along rows 0 / 1 by its +0x640 / +0x644 over +0x4e0 (when that is
// above 0), times +0x4e4; row 1, the eye and tan of half the speed curve's angle (degrees) are kept in the Pegasus
// table (+0xd8 / +0xc8 / +0xe8). Without one the camera node's matrix and the kept values are used. Then row 3 the
// eye, row 2 the way from the look's point to it (w: eye w - look w), row 0 row 1 x row 2 and row 1 row 2 x row 0,
// each normalised; the look's +0x30 the tangent, and the look made from the matrix.
void peg_camera01_c11(u8* def, u8* look, u8* mat) {
    u8* tb = g_0058dc30;
    f32 ex, ey, ez, ew, tn;
    if (u8* so0 = screen_obj2()) {
        const u32 g = u32(g_00576790);
        screen_turbulence_shake_c9(p8(g + ((u32(w(so0, 0x68c)) & 2) ? 0x290 : 0x24c)));
        u8* so = screen_obj2();
        f32 k1 = 0.0f, k0 = 0.0f;
        const f32 d = f(so, 0x4e0), sc = f(so, 0x4e4);
        if (d > 0.0f) {
            k1 = f32(f(so, 0x644)) / d;
            k0 = f32(f(so, 0x640)) / d;
        }
        k0 = k0 * sc;
        k1 = k1 * sc;
        const f32 ax = f(so, 0x468), ay = f(so, 0x46c), az = f(so, 0x470), aw = f(so, 0x474);
        const f32 bx = -f32(f(so, 0x478)), by = -f32(f(so, 0x47c)), bz = -f32(f(so, 0x480)), bw = -f32(f(so, 0x484));
        f(mat, 0xc) = 0.0f;
        f(mat, 8) = std::fmaf(by, ax, -(bx * ay));
        f(mat, 0) = std::fmaf(bz, ay, -(by * az));
        f(mat, 4) = std::fmaf(bx, az, -(bz * ax));
        f(mat, 0x10) = ax;
        f(mat, 0x14) = ay;
        f(mat, 0x18) = az;
        f(mat, 0x1c) = aw;
        f(mat, 0x20) = bx;
        f(mat, 0x2c) = bw;
        f(mat, 0x24) = by;
        f(mat, 0x28) = bz;
        f(mat, 0x30) = f32(f(so, 0x488));
        f(mat, 0x34) = f32(f(so, 0x48c));
        f(mat, 0x38) = f32(f(so, 0x490));
        f(mat, 0x3c) = f32(f(so, 0x494));
        for (u32 i = 0; i < 4; ++i) f(tb, 0xd8 + i * 4) = f32(f(mat, 0x10 + i * 4));
        const f32 x0 = std::fmaf(k0, f32(f(mat, 0)), f32(f(so, 0x498)));
        const f32 z0 = std::fmaf(k0, f32(f(mat, 8)), f32(f(so, 0x4a0)));
        const f32 y0 = std::fmaf(k0, f32(f(mat, 4)), f32(f(so, 0x49c)));
        ew = 1.0f;
        f(tb, 0xd4) = 1.0f;
        ex = std::fmaf(k1, f32(f(mat, 0x10)), x0);
        ez = std::fmaf(k1, f32(f(mat, 0x18)), z0);
        ey = std::fmaf(k1, f32(f(mat, 0x14)), y0);
        f(tb, 0xc8) = ex;
        f(tb, 0xd0) = ez;
        f(tb, 0xcc) = ey;
        const f32 a = screen_speed_curve_c9() * 0.5f / 360.0f * 6.2831855f;
        const f32 c = math::sin_cos(a, 1);
        tn = math::sin_cos(a, 0) / c;
        f(tb, 0xe8) = tn;
    } else {
        ew = f(tb, 0xd4);
        ez = f(tb, 0xd0);
        ey = f(tb, 0xcc);
        ex = f(tb, 0xc8);
        tn = f(tb, 0xe8);
        const engine::Mat4& m = *xform_of(def);
        for (u32 i = 0; i < 16; ++i) f(mat, i * 4) = f32(m.m[i]);
        for (u32 i = 0; i < 4; ++i) f(mat, 0x10 + i * 4) = f32(f(tb, 0xd8 + i * 4));
    }
    f(mat, 0x30) = ex;
    f(mat, 0x38) = ez;
    f(mat, 0x3c) = ew;
    f(mat, 0x34) = ey;
    {
        const f32 dy = ey - f32(f(look, 4)), dx = ex - f32(f(look, 0)), dz = ez - f32(f(look, 8));
        const f32 lw = f(look, 0xc);
        f32 nx = dx, ny = dy, nz = dz;
        const f32 l = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        if (l != 0.0f) {
            const f32 k = 1.0f / l;
            nz = dz * k;
            nx = dx * k;
            ny = dy * k;
        }
        f(mat, 0x24) = ny;
        f(mat, 0x20) = nx;
        f(mat, 0x28) = nz;
        f(mat, 0x2c) = ew - lw;
    }
    const f32 r1x = f(mat, 0x10), r1y = f(mat, 0x14), r1z = f(mat, 0x18);
    const f32 r2x = f(mat, 0x20), r2y = f(mat, 0x24), r2z = f(mat, 0x28);
    {
        const f32 y = std::fmaf(r2x, r1z, -(r2z * r1x));
        const f32 x = std::fmaf(r2z, r1y, -(r2y * r1z));
        const f32 z = std::fmaf(r2y, r1x, -(r2x * r1y));
        f32 ox = x, oy = y, oz = z;
        const f32 l = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        if (l != 0.0f) {
            const f32 k = 1.0f / l;
            oz = z * k;
            ox = x * k;
            oy = y * k;
        }
        f(mat, 0) = ox;
        f(mat, 4) = oy;
        f(mat, 8) = oz;
        f(mat, 0xc) = 0.0f;
        const f32 uy = std::fmaf(ox, r2z, -(oz * r2x));
        const f32 ux = std::fmaf(oz, r2y, -(oy * r2z));
        const f32 uz = std::fmaf(oy, r2x, -(ox * r2y));
        f32 px = ux, py = uy, pz = uz;
        const f32 l2 = std::sqrt(std::fmaf(uz, uz, std::fmaf(ux, ux, uy * uy)));
        if (l2 != 0.0f) {
            const f32 k = 1.0f / l2;
            pz = uz * k;
            px = ux * k;
            py = uy * k;
        }
        f(mat, 0x10) = px;
        f(mat, 0x14) = py;
        f(mat, 0x18) = pz;
        f(mat, 0x1c) = 0.0f;
    }
    f(look, 0x30) = tn;
    cam_look_from_mat(reinterpret_cast<const engine::Mat4*>(mat), reinterpret_cast<CamLook*>(look));
}


// @gow2 0012b6f8  the point the camera (the screen object) holds the creature at, after its step (0x12a39c): the
// camera's held joint (its +4's slot-13 control +0xea, the world joints of its model) and the creature's (its own
// control +0xea, its model's +0x50 joints), each place scaled by the owner's +0x160 and the control's +0xf0 (w 1); the
// creature's transform becomes the creature joint's inverse times the camera's, and the point is the creature's
// +0x130 through it, its row 3 added once more (as the PS3 does)
engine::Vec4* screen_hold_point_c10(engine::Vec4* out, u8* cam, u8* c) {
    peg_screen_frame_c12(cam);
    u8* cn = p8(w(cam, 4));
    u8* ca = engine::vcall<u8*>(cn, 13);
    u8* cc = engine::vcall<u8*>(c, 13);
    const s32 ja = s16(u16(*reinterpret_cast<be<u16>*>(ca + 0xea)));
    const s32 jc = s16(u16(*reinterpret_cast<be<u16>*>(cc + 0xea)));
    u8* node = p8(w(c, 4));
    auto* model = ptr<engine::Model>(u32(w(p8(w(cn, 4)), 0xfc)));
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    engine::Mat4 a = model->world_joints.get()[ja];
    {
        const f32 s = f32(f(cn, 0x160));
        const f32 k = f(ca, 0xf0);
        a.m[12] = s * a.m[12] * k;
        a.m[13] = s * a.m[13] * k;
        a.m[14] = s * a.m[14] * k;
        a.m[15] = 1.0f;
    }
    engine::Mat4 b = ptr<engine::Mat4>(u32(w(p8(w(node, 0xfc)), 0x50)))[jc];
    {
        const f32 s = f32(f(c, 0x160));
        const f32 k = f(cc, 0xf0);
        b.m[12] = s * b.m[12] * k;
        b.m[13] = s * b.m[13] * k;
        b.m[14] = s * b.m[14] * k;
        b.m[15] = 1.0f;
    }
    engine::Mat4 inv, r;
    render::mat4_inverse_rigid(&inv, &b);
    render::mat4_mul(&r, &inv, &a);
    const f32 vx = f(c, 0x130), vy = f(c, 0x134), vz = f(c, 0x138), vw = f(c, 0x13c);
    const f32 x = std::fmaf(r.m[12], vw, std::fmaf(vz, r.m[8], std::fmaf(vx, r.m[0], vy * r.m[4])));
    const f32 y = std::fmaf(r.m[13], vw, std::fmaf(vz, r.m[9], std::fmaf(vx, r.m[1], vy * r.m[5])));
    const f32 z = std::fmaf(r.m[14], vw, std::fmaf(vz, r.m[10], std::fmaf(vx, r.m[2], vy * r.m[6])));
    const f32 ww = std::fmaf(r.m[15], vw, std::fmaf(vz, r.m[11], std::fmaf(vx, r.m[3], vy * r.m[7])));
    out->y = y + r.m[13];
    out->x = x + r.m[12];
    out->z = z + r.m[14];
    out->w = ww + r.m[15];
    engine::actor_set_xform(reinterpret_cast<engine::Actor*>(c), &r);
    return out;
}

}  // namespace gowc::game
