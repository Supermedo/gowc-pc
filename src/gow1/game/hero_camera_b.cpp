// SuperMedo God of War Collection PC - decompiled GOW1: the hero camera's two debug states (game/hero_camera.cpp
// hero_cam_frame runs state 2 "viewer" and state 3 "free") - (A's area 0x550d4-0x55db0).
//
// Both move the game camera node (the hero camera's +8) straight from the pad channels (the hero camera's
// channel set +0x864: value[2..8] the sticks and triggers, bits 0x01000000 / 0x02000000 two buttons).
// The free state also keeps a cursor and a picked object:
//   +0x8b4 / +0x8b8  the cursor's x / y on the view (-1..1)
//   +0x8bc..+0x8c8   the picked point in the picked object's frame
//   +0x8cc           1 while an object is picked (a hit instance with flag 4 in its +0xec)
//   +0x8d0           a distance the third channel moves (not read here)
//   +0x8d4           the picked instance
#include "gow1/engine/camera.h"
#include "gow1/engine/channel_set.h"
#include "gow1/engine/coll_query.h"
#include "gow1/engine/object.h"
#include "gow1/core/quat.h"
#include "gow1/core/trig.h"
#include "gow1/game/hero_camera.h"
#include "gow1/render/view.h"
#include "gow1/vfs/variables.h"

#include <cmath>
#include <cstdio>

extern "C" {
extern gowc::bep<gowc::engine::ObjClass> g_00563984;   // the default level (the collision world)
extern gowc::be<gowc::u32> g_hero_cam;                // hero_camera.cpp 0x53a1ac
}

namespace gowc::vfs {
Var* add_bits(const char* dir, const char* name, void* value, u32 mask);   // 0x1c37e8 variables_b.cpp
s32 add_vec(const char* dir, const char* name, void* value, u32 mask, f32 min, f32 max, f32 step, s32 extra,
            const char* letters);                                          // 0x1c3c30 variables_b.cpp
Var* add_string32_flagged(const char* dir, const char* name, char* buf);   // 0x1c40d0 variables_b.cpp
}  // namespace gowc::vfs

namespace gowc::game {

namespace {

template <class T>
T& at(u8* base, u32 off) { return *reinterpret_cast<T*>(base + off); }

engine::Camera* game_cam(u8* cam) { return at<bep<engine::Camera>>(cam, 8).get(); }
engine::ChannelSet* pads(u8* cam) { return at<bep<engine::ChannelSet>>(cam, 0x864).get(); }

// the node's new local matrix: a new stamp (kept only without a parent joint), its view redone (+0x100),
// +0xf0 cleared (the PS3 code writes these in this order)
void cam_local_put(engine::Camera* c, const engine::Mat4& m) {
    c->local = m;
    const u64 s = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = s;
    c->dirty = 1u;
    c->_f0 = 0u;
    c->stamp = s16(c->joint) == engine::kJointNone ? s : 0;
}

engine::Mat4 identity() {
    engine::Mat4 m;
    for (int i = 0; i < 16; ++i) m.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    return m;
}

// the segment from the camera along dir for 16000 units through the default level (query flags 2, the
// given first word)
s32 cam_ray(const V4& from, const V4& dir, u32 first) {
    engine::CollQuery& q = engine::g_coll_query;
    q._10[5] = 0;
    q._00 = first;
    q.flags = 2;
    q.mask = 0;
    q.report = nullptr;
    for (int i = 0; i < 5; ++i) q._10[i] = 0;
    const engine::Vec4 to{std::fma(dir.x * 16.0f, 1000.0f, from.x), std::fma(dir.y * 16.0f, 1000.0f, from.y),
                          std::fma(dir.z * 16.0f, 1000.0f, from.z), std::fma(dir.w * 16.0f, 1000.0f, from.w)};
    return engine::level_hit_segment(g_00563984.get(), engine::Vec4{from.x, from.y, from.z, from.w}, to);
}

}  // namespace

// State 3, the free camera: with button 0x01000000 held the sticks slide the camera (x/y) and move the
// cursor, else they turn it (x by channel 4, y by 3, z by 5) and slide it on all three axes (z by channel
// 8). A press of 0x02000000 picks what lies under the cursor (an instance with flag 4: its point kept in the
// instance's frame); channel 2 moves +0x8d0; while something is picked the cursor's ray is cast again each
// frame (query word 0x80000000; the result is not used).
// @gow1 000550d4
void cam_free_frame(u8* cam) {
    engine::ChannelSet* js = pads(cam);
    const be<f32>* v = js->value.get();
    const f32 v6 = v[6], v7 = v[7];
    const bool held = (u32(js->bits) & 0x01000000) != 0;
    engine::Mat4 move;
    if (held) {
        move = identity();
    } else {
        engine::mat_from_angles(f32(v[4]) * 0.02f, f32(v[3]) * 0.02f, f32(v[5]) * 0.1f, &move);
        move.m[14] = f32(v[8]) * 20.0f;
    }
    move.m[12] = -v6 * 10.0f;
    move.m[13] = v7 * 10.0f;
    move.m[15] = 1.0f;
    engine::Camera* node = game_cam(cam);
    engine::Mat4 m;
    render::mat4_mul(&m, &move, &cam_node_world(node));
    cam_local_put(node, m);

    // the cursor
    f32 x = at<be<f32>>(cam, 0x8b4), y = at<be<f32>>(cam, 0x8b8);
    if (held) {   // the PS3 reads the bit again
        x = std::fma(f32(pads(cam)->value.get()[3]), -0.02f, x);
        at<be<f32>>(cam, 0x8b4) = x;
        y = std::fma(f32(pads(cam)->value.get()[4]), -0.02f, y);
        at<be<f32>>(cam, 0x8b8) = y;
    }
    // kept within -1..1 (the held path tests "<= -1", the other "> -1": they differ only for a NaN, and
    // y's test follows the path x took)
    const bool x_low = held ? x <= -1.0f : !(x > -1.0f);
    if (x_low) {
        x = -1.0f;
    } else if (!(x < 1.0f)) {
        x = 1.0f;
    }
    at<be<f32>>(cam, 0x8b4) = x;
    const bool y_low = x_low ? !(y > -1.0f) : y <= -1.0f;
    if (y_low) {
        y = -1.0f;
    } else if (!(y < 1.0f)) {
        y = 1.0f;
    }
    at<be<f32>>(cam, 0x8b8) = y;

    // the cursor's ray: x and y times the field of view along the camera's x and y rows, and -z
    node = game_cam(cam);
    const engine::Mat4& w = cam_node_world(node);
    const f32 fx = node->fov;
    const f32 cx = f32(at<be<f32>>(cam, 0x8b4)), cy = f32(at<be<f32>>(cam, 0x8b8));
    const auto el = [&w](int i) { return f32(w.m[i]); };
    const f32 dy = std::fma(fx * el(1), cx, -el(5) * fx * cy) - el(9);
    const f32 dx = std::fma(fx * el(0), cx, -el(4) * fx * cy) - el(8);
    const f32 dz = std::fma(fx * el(2), cx, -el(6) * fx * cy) - el(10);
    const f32 dw = std::fma(fx * el(3), cx, -el(7) * fx * cy) - el(11);
    V4 dir = {dx, dy, dz, dw};
    const f32 len = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        dir.z = dz * k;
        dir.x = dx * k;
        dir.y = dy * k;
    }
    const V4 from = {el(12), el(13), el(14), el(15)};

    js = pads(cam);
    if (u32(js->bits) & ~u32(js->prev_bits) & 0x02000000) {
        if (!cam_ray(from, dir, 0)) {
            // nothing hit: the pick is kept
        } else {
            const engine::CollHit& h = engine::g_coll_hit;
            u8* inst = static_cast<u8*>(h.instance.get());
            if (!inst || !(u32(at<be<u32>>(inst, 0xec)) & 4)) {
                at<be<u32>>(cam, 0x8cc) = 0u;
            } else {
                at<be<u32>>(cam, 0x8cc) = 1u;
                const f32 px = h.point.x, pw = h.point.w, pz = h.point.z, py = h.point.y;
                engine::Mat4 inv;
                render::mat4_inverse_rigid(&inv, &cam_node_world(reinterpret_cast<engine::WorldNode*>(inst)));
                const auto iv = [&inv](int i) { return f32(inv.m[i]); };
                for (int c = 0; c < 4; ++c) {
                    at<be<f32>>(cam, 0x8bc + 4 * c) =
                        std::fma(pw, iv(12 + c), std::fma(pz, iv(8 + c), std::fma(px, iv(c), py * iv(4 + c))));
                }
                at<bep<u8>>(cam, 0x8d4) = inst;
            }
        }
    }
    js = pads(cam);
    at<be<f32>>(cam, 0x8d0) = std::fma(f32(js->value.get()[2]), -0.1f, f32(at<be<f32>>(cam, 0x8d0)));
    if (u32(at<be<u32>>(cam, 0x8cc))) cam_ray(from, dir, 0x80000000u);
}

// State 2, the viewer: the camera turned in place (x by channel 4, y by 3, z by 5 / 100) and slid along its
// turned axes (x by channel 6, y by 7, z by channel 8 x -20).
// @gow1 0005595c
void cam_viewer_frame(u8* cam) {
    const be<f32>* v = pads(cam)->value.get();
    const f32 rz = v[5], rx = v[4], ry = v[3], sx = v[6], sz = v[8], sy = v[7];
    engine::Mat4 mx = identity(), my = identity(), mz = identity();
    engine::mat_rotate_x(&mx, rx * 0.02f);
    engine::mat_rotate_y(&my, ry * 0.02f);
    engine::mat_rotate_z(&mz, rz * 0.01f);
    engine::Camera* node = game_cam(cam);
    engine::Mat4 a, b, c;
    render::mat4_mul(&a, &cam_node_world(node), &mz);
    render::mat4_mul(&b, &mx, &a);
    a = b;
    render::mat4_mul(&c, &a, &my);
    const f32 kx = sx * 10.0f, ky = sy * 10.0f, kz = sz * -20.0f;
    const auto el = [&c](int i) { return f32(c.m[i]); };
    engine::Mat4 out;
    for (int i = 0; i < 12; ++i) out.m[i] = c.m[i];
    out.m[12] = f32(b.m[12]) + std::fma(kz, el(8), std::fma(kx, el(0), ky * el(4)));
    out.m[13] = std::fma(kz, el(9), std::fma(kx, el(1), ky * el(5))) + f32(b.m[13]);
    out.m[14] = std::fma(kz, el(10), std::fma(kx, el(2), ky * el(6))) + f32(b.m[14]);
    out.m[15] = 1.0f;
    cam_local_put(game_cam(cam), out);
}

// @gow1 00053010  the follow camera turned toward its focus: the view angle eases (by
// `fade`) toward twice the angle the hero camera's focus radius (+0x758, x16) subtends at the focus point
// (the target +0x174's +0x64..+0x70); the camera matrix's rotation slerps (by `fade`) to the one looking
// along the focus-to-camera direction with the camera's up (+0x740) across it (rows: up x dir, dir x side,
// dir; the last row's w is the camera's w less the focus's)
void cam_focus_turn(f32 fade, u8* cam, engine::Mat4* m, be<f32>* fov) {
    if (fade == 0.0f) return;
    u8* t = ptr<u8>(u32(at<be<u32>>(cam, 0x174)));
    const f32 fx = at<be<f32>>(t, 0x64), fy = at<be<f32>>(t, 0x68), fz = at<be<f32>>(t, 0x6c);
    const f32 fw = at<be<f32>>(t, 0x70);
    {
        const f32 dy = f32(m->m[13]) - fy, dx = f32(m->m[12]) - fx, dz = f32(m->m[14]) - fz;
        const f32 r = f32(at<be<f32>>(ptr<u8>(u32(g_hero_cam)), 0x758)) * 16.0f;
        const f32 a = math::atan_poly(r / std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))));
        const f32 cur = *fov;
        *fov = std::fmaf(fade, (a + a) - cur, cur);
    }
    f32 dy = f32(m->m[13]) - fy, dx = f32(m->m[12]) - fx, dz = f32(m->m[14]) - fz;
    const f32 mw = m->m[15];
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz *= inv, dx *= inv, dy *= inv;
    }
    // side = up x dir
    const f32 ux = at<be<f32>>(cam, 0x740), uy = at<be<f32>>(cam, 0x744), uz = at<be<f32>>(cam, 0x748);
    f32 sy = std::fmaf(uz, dx, -(ux * dz));
    f32 sx = std::fmaf(uy, dz, -(uz * dy));
    f32 sz = std::fmaf(ux, dy, -(uy * dx));
    const f32 sl = std::sqrt(std::fmaf(sz, sz, std::fmaf(sx, sx, sy * sy)));
    if (sl != 0.0f) {
        const f32 inv = 1.0f / sl;
        sz *= inv, sx *= inv, sy *= inv;
    }
    be<f32> from[4];
    math::mat3_to_quat(from, m->m);
    be<f32> rows[12] = {sx, sy, sz, 0.0f,
                        std::fmaf(sz, dy, -(sy * dz)), std::fmaf(sx, dz, -(sz * dx)), std::fmaf(sy, dx, -(sx * dy)), 0.0f,
                        dx, dy, dz, mw - fw};
    be<f32> to[4];
    math::mat3_to_quat(to, rows);
    be<f32> q[4];
    math::quat_slerp(fade, 0.0f, q, from, to);
    const f32 x = q[0], y = q[1], z = q[2], w = q[3];
    const f32 x2 = x + x, y2 = y + y, z2 = z + z;
    const f32 xx = x2 * x, yy = y2 * y, zz = z2 * z, zw = z2 * w, xy = y2 * x, xw = x2 * w, yw = y2 * w,
              xz = z2 * x, yz = z2 * y;
    m->m[3] = 0.0f;
    m->m[4] = xy - zw;
    m->m[1] = zw + xy;
    m->m[2] = xz - yw;
    m->m[0] = 1.0f - (zz + yy);
    m->m[5] = 1.0f - (zz + xx);
    m->m[6] = yz + xw;
    m->m[7] = 0.0f;
    m->m[8] = xz + yw;
    m->m[11] = 0.0f;
    m->m[9] = yz - xw;
    m->m[10] = 1.0f - (yy + xx);
}

// @gow1 000519f0  the debug variables of a camera definition (nothing calls it): the view (position, elevation,
// rotation, angle of view), the definition's flags (+4) and values, its 12 "from camera" tweens (0x20
// bytes each: name, time +0x18, ignore +0x1c) and its state filter bits; each part only when given
void hero_cam_vars_add(void*, const char* dir, u8* view, u8* def, u8* from) {
    using namespace vfs;
    if (view) {
        add_vec(dir, "Position", view, 7, -10000.0f, 10000.0f, 0.05f, 0, "XYZW");
        add_f32(dir, "Elevation", view + 0x14);
        add_f32(dir, "Rotation", view + 0x10);
        add_f32(dir, "Angle of View", view + 0x18);
        if (!def) return;
        end_group(dir);
    } else if (!def) {
        return;
    }
    u8* flags = def + 4;
    add_bits(dir, "Dynamic", flags, 0x100);
    add_choice(dir, "Elevation Mode", def + 8, nullptr, 0);
    add_choice(dir, "Rotation Mode", def + 0xa, nullptr, 0);
    add_f32(dir, "Boom Ratio", def + 0xc);
    add_f32(dir, "Max To Dolly", def + 0x10);
    add_f32(dir, "Min To Dolly", def + 0x14);
    add_f32(dir, "Max To Target", def + 0x18);
    add_f32(dir, "Min To Target", def + 0x1c);
    add_f32(dir, "Elevation Constraint", def + 0x20);
    add_f32(dir, "Rotation Constraint", def + 0x24);
    add_bits(dir, "Move Dolly", flags, 0x200);
    add_bits(dir, "Rail Relative", flags, 0x400);
    add_f32(dir, "Dolly Damping", def + 0x38);
    add_f32(dir, "Safe Zone Top", def + 0x28);
    add_f32(dir, "Safe Zone Bottom", def + 0x2c);
    add_f32(dir, "Safe Zone Left", def + 0x30);
    add_f32(dir, "Safe Zone Right", def + 0x34);
    add_bits(dir, "Jump Compensation", flags, 0x800);
    add_bits(dir, "Double Jump Comp", flags, 0x4000);
    add_bits(dir, "Trigger Animation", flags, 0x1000);
    add_bits(dir, "Action Zoom", flags, 0x2000);
    add_bits(dir, "Multiple Targets", flags, 0x10000);
    add_bits(dir, "Mic Underwater", flags, 0x8000);
    add_bits(dir, "Use Static Target", flags, 0x40000);
    add_bits(dir, "Ignore Mic Max Distance", flags, 0x80000);
    add_bits(dir, "Override Mic Boom Ratio", flags, 0x100000);
    add_s32(dir, "Priority", def + 0x4c);
    end_group(dir);
    add_f32(dir, "Tween Default", def + 0x48);
    if (from) {
        char name[0x20];
        for (s32 i = 1; i <= 12; ++i, from += 0x20) {
            std::sprintf(name, "From Camera %i", i);
            add_string32_flagged(dir, name, reinterpret_cast<char*>(from));
            std::sprintf(name, "Tween Time %i", i);
            add_f32(dir, name, from + 0x18);
            std::sprintf(name, "Ignore %i", i);
            add_flag(dir, name, from + 0x1c);
        }
    }
    end_group(dir);
    add_bits(dir, "In Combat", flags, 1);
    add_bits(dir, "On Ground", flags, 2);
    add_bits(dir, "On Rope", flags, 4);
    add_bits(dir, "Climbing", flags, 8);
    add_bits(dir, "Flying", flags, 0x10);
    add_bits(dir, "Swimming", flags, 0x20);
    add_bits(dir, "Jumping", flags, 0x40);
    add_bits(dir, "Falling", flags, 0x80);
    end_group(dir);
    add_s32(dir, "Filter Template", def + 0x40);
    add_f32(dir, "Mic Boom Ratio", def + 0x3c);
}

}  // namespace gowc::game

