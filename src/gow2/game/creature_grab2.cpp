// SuperMedo God of War Collection PC - decompiled GOW2: a creature grabbing what is in front of it (GOW1
// src/gow1/rope/creature_grab.cpp: creature_grab_search, its report, creature_try_grab). GOW2's search keeps the grab
// point before the normal and leaves the fitting of the object's grab joints / sides to 0xe2ae0.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow2/engine/coll2.h"

namespace gowc::game {
// the grab search's state (0x577b10; GOW1 g_grab_search 0x53aecc without the timer)
struct GrabSearch2 {
    be<u32> hit;              // 0x00 the shape's owner the grab was found on
    be<u32> found;            // 0x04 the object to grab (0: none)
    engine::Vec4 center;      // 0x08 the sphere's centre
    engine::Vec4 facing;      // 0x18 the creature's forward (-row 2)
    engine::Vec4 point;       // 0x28 the grab point
    engine::Vec4 normal;      // 0x38 the grab's normal
    engine::Vec4 _48;         // 0x48
    be<s32> joint;            // 0x58 the grab joint (-1: a side of the object's box)
    be<s32> index;            // 0x5c the joint's index in the object's list (-1: nothing fits)
};
GOWC_SIZE(GrabSearch2, 0x60);
}  // namespace gowc::game

extern "C" {
extern gowc::game::GrabSearch2 g_00577b10;
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries: +8 the handle, +0x10 the object)
extern gowc::u8 g_0056bc90[0x30];          // a constants block (+0x28 the far distance)
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
extern gowc::be<gowc::f32> g_00577b70;   // the lift input (0x577b10 + 0x60; io_tandf2.cpp)
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::u8 g_005775b8[];            // the hero state (+0xa0 flags)
extern gowc::be<gowc::f32> g_00577b74[4];   // the point the held creature is tied to (GOW1 g_tied_point)
extern gowc::be<gowc::f32> g_005434a4;      // the gravity (GOW1 0x539bf8)
}

namespace gowc::game {
void fates_mode_set2(s32 on, s32 drain, s32 follow, s32 restart);   // 0x112968 (fates_bar2.cpp)

namespace {
be<u32>& w(const void* base, u32 off) {
    return *reinterpret_cast<be<u32>*>(const_cast<u8*>(static_cast<const u8*>(base)) + off);
}
f32 f(const void* base, u32 off) { return *reinterpret_cast<const be<f32>*>(static_cast<const u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
}  // namespace

void actor_tie2(u8* a, u8* o, s32 joint, u32 kind);   // 0x63124 (creature2.cpp)
}  // namespace gowc::game
namespace gowc::engine { extern s32 g_listen_dbg; }   // (PC test aid, b193; listeners.cpp)
namespace gowc::game {
s32 g_b193_watch = 0;   // (PC test aid) player frames left to print after a grab

// @gow2 0008cbc0  the player starts a lift: its +0x24 cleared, hero state +0xa0 bits 18 / 19 set
void player_lift_begin2(u8* p) {
    w(p, 0x24) = 0u;
    w(g_005775b8, 0xa0) = u32(w(g_005775b8, 0xa0)) | 0xc0000u;
}

namespace {
// a template's self-relative pointer at +off (0: none)
u32 rel_at(u8* t, u32 off) {
    const u32 v = w(t, off);
    return v ? v + addr_of(t + off) : 0u;
}
}  // namespace

// @gow2 000a9f94  (GOW1 creature_grab_take 0x9048c) takes hold of `obj` (+0x364 bit 10 off): by its instance's +0xec
// kind 0x800 (1), 0x1000 (2, or 0x80000002 with `alt`), 0x200000 (0x10, a TandF: the hold's +0x24/+0x28/+0x2c from
// its template's +0x18/+0x1c/+0x20, the player's lift begun, the lift input cleared), 0x400000 (0x20, or 0x40 in
// the air +0x168 bit 9; the hold's +0x30/+0x34 from the template's +4/+8), 0x10000 (4), 0x20000 (8, +0x348
// cleared); then the hold (+0x3b8) gets the normal (`n` flattened onto x / z, unit, w kept) at +4 and the point `p`
// at +0x14
void creature_grab_take2(u8* c, u8* obj, engine::Vec4 n, engine::Vec4 p, s32 joint, s32 alt) {
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x400u;
    const u32 kind = w(p8(w(obj, 4)), 0xec);
    if (kind & 0x800) {
        actor_tie2(c, obj, joint, 1);
    } else if (kind & 0x1000) {
        actor_tie2(c, obj, joint, alt == 0 ? 2u : 0x80000002u);
    } else if (kind & 0x200000) {
        actor_tie2(c, obj, joint, 0x10);
        u8* t = p8(w(obj, 0x1e0));
        u8* h = p8(w(c, 0x3b8));
        w(h, 0x24) = rel_at(t, 0x18);
        w(h, 0x28) = rel_at(t, 0x1c);
        w(h, 0x2c) = rel_at(t, 0x20);
        player_lift_begin2(p8(u32(g_00577968)));
        g_00577b70 = 0.0f;
    } else if (kind & 0x400000) {
        actor_tie2(c, obj, joint, (u32(w(c, 0x168)) & 0x200) ? 0x40u : 0x20u);
        u8* t = p8(w(obj, 0x1e0));
        u8* h = p8(w(c, 0x3b8));
        w(h, 0x30) = rel_at(t, 4);
        w(h, 0x34) = rel_at(t, 8);
    } else if (kind & 0x10000) {
        actor_tie2(c, obj, joint, 4);
    } else if (kind & 0x20000) {
        actor_tie2(c, obj, joint, 8);
        w(c, 0x348) = 0u;
    }
    f32 x = n.x, y = 0.0f, z = n.z;
    const f32 len = std::sqrt(std::fmaf(n.z, n.z, std::fmaf(n.x, n.x, 0.0f)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        z = inv * n.z;
        x = inv * n.x;
        y = inv * 0.0f;
    }
    u8* h = p8(w(c, 0x3b8));
    auto* hv = reinterpret_cast<be<f32>*>(h + 4);
    hv[0] = x; hv[1] = y; hv[2] = z; hv[3] = n.w;
    hv[4] = p.x; hv[5] = p.y; hv[6] = p.z; hv[7] = p.w;
}

// @gow2 000e2ae0  (GOW1 inline in creature_grab_report 0x91e64) fits a grab on `obj` for a creature at `center`
// facing `facing`. The object's grab list (vtable slot 15; GOW2 layout: +4 a flags byte pointer, +8 up to 8 joints,
// +0x28 the count, +0x2c height, +0x30 radius, +0x34 facing, +0x38 depth, all but the facing * 16):
//  - flags bit 0 (a hold point above the object): the point is the object's position raised by height * 16; the
//    centre must be within radius * 16 of it; then the visible joint nearest that point gives the normal (its row 2)
//    and the joint; with none the normal is the object's row 2, `local` the point and the joint -1. Returns 0 or the
//    joint's index;
//  - else with joints: GOW1's test (each visible joint within the height, the centre in front of the joint moved
//    `depth` back, within the radius across, facing the creature); `point` its position, `normal` its row 2;
//  - else (no list, no flags or no joints) the four sides of the object's box as GOW1, `local` the side's point and
//    the joint -1.
// Returns the index fitted (-1: none).
s32 grab_fit2(u8* obj, engine::Vec4 center, engine::Vec4 facing, engine::Vec4* point, engine::Vec4* normal,
              engine::Vec4* local, be<s32>* joint) {
    using engine::Vec4;
    const f32 cx = center.x, cy = center.y, cz = center.z;
    const f32 fx = facing.x, fy = facing.y, fz = facing.z;
    u8* list = engine::vcall<u8*>(obj, 15);
    auto* model = ptr<engine::Model>(u32(w(p8(w(obj, 4)), 0xfc)));
    const s32 count = list ? s32(w(list, 0x28)) : 0;
    const u8* flagp = list ? p8(w(list, 4)) : nullptr;
    auto joint_at = [&](s32 i) { return s32(w(list, 8 + 4 * u32(i))); };
    auto joint_world = [&](s32 j) -> const engine::Mat4& {
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        return model->world_joints.get()[j];
    };
    if (flagp && (*flagp & 1)) {
        const f32 px = f(obj, 0x80) + 0.0f, py = std::fmaf(f(list, 0x2c), 16.0f, f(obj, 0x84)),
                  pz = f(obj, 0x88) + 0.0f;
        const f32 dy = py - cy, dx = px - cx, dz = pz - cz;
        if (f(list, 0x30) * 16.0f <= std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)))) return -1;
        const f32 pw = f(obj, 0x8c) + 0.0f;
        f32 best = *reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28);
        s32 found = -1;
        for (s32 i = 0; i < count; ++i) {
            const s32 j = joint_at(i);
            if (j == -1 || !engine::model_joint_is_visible(model, u32(j))) continue;
            const engine::Mat4& jm = joint_world(j);
            const f32 ey = py - f32(jm.m[13]), ex = px - f32(jm.m[12]), ez = pz - f32(jm.m[14]);
            const f32 d = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey)));
            if (d >= best) continue;
            best = d;
            *point = Vec4{px, py, pz, pw};
            *normal = Vec4{jm.m[8], jm.m[9], jm.m[10], jm.m[11]};
            found = i;
            *joint = j;
        }
        if (found >= 0) return found;
        *point = Vec4{px, py, pz, pw};
        *normal = Vec4{f(obj, 0x70), f(obj, 0x74), f(obj, 0x78), f(obj, 0x7c)};
        *local = Vec4{px, py, pz, pw};
        *joint = -1;
        return 0;
    }
    if (flagp && count != 0) {
        for (s32 i = 0; i < count; ++i) {
            const s32 j = joint_at(i);
            if (j == -1 || !engine::model_joint_is_visible(model, u32(j))) continue;
            const engine::Mat4 jm = joint_world(j);
            const f32 r2x = jm.m[8], r2y = jm.m[9], r2z = jm.m[10], r2w = jm.m[11];
            const f32 px = jm.m[12], py = jm.m[13], pz = jm.m[14], pw = jm.m[15];
            if (f(list, 0x2c) * 16.0f <= std::fabs(py - cy)) continue;
            const f32 depth = f(list, 0x38);
            const f32 by = py - (depth * r2y) * 16.0f, bx = px - (depth * r2x) * 16.0f, bz = pz - (depth * r2z) * 16.0f;
            if (std::fmaf(cz - bz, r2z, std::fmaf(cx - bx, r2x, (cy - by) * r2y)) <= 0.0f) continue;
            const f32 ax = px - cx, az = pz - cz;
            if (f(list, 0x30) * 16.0f <= std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, 0.0f)))) continue;
            f32 dx = bx - cx, dy = 0.0f, dz = bz - cz;
            const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                dz = inv * dz;
                dx = inv * dx;
                dy = inv * 0.0f;
            }
            if (std::fmaf(fz, r2z, std::fmaf(fx, r2x, fy * r2y)) >= -f(list, 0x34)) continue;
            if (!(std::fmaf(dz, fz, std::fmaf(dx, fx, dy * fy)) > 0.0f)) continue;
            *joint = j;
            *point = Vec4{px, py, pz, pw};
            *normal = Vec4{r2x, r2y, r2z, r2w};
            return i;
        }
        return -1;
    }
    // the box's four sides: their points (local) and outward normals (rows at +0x50 .. +0x80)
    const f32 sx = f(obj, 0x120), sz = f(obj, 0x128);
    auto row = [&](u32 r) { return Vec4{f(obj, 0x50 + r), f(obj, 0x54 + r), f(obj, 0x58 + r), f(obj, 0x5c + r)}; };
    auto neg = [](const Vec4& v) { return Vec4{-f32(v.x), -f32(v.y), -f32(v.z), -f32(v.w)}; };
    const Vec4 r0 = row(0), r1 = row(0x10), r2 = row(0x20), pos = row(0x30);
    const Vec4 pts[4] = {{0.0f, 16.0f, sz * -0.5f, 1.0f},
                         {sx * 0.5f, 16.0f, 0.0f, 1.0f},
                         {0.0f, 16.0f, sz * 0.5f, 1.0f},
                         {sx * -0.5f, 16.0f, 0.0f, 1.0f}};
    const Vec4 nrm[4] = {neg(r2), r0, r2, neg(r0)};
    for (s32 i = 0; i < 4; ++i) {
        const f32 x = pts[i].x, y = pts[i].y, z = pts[i].z, ww = pts[i].w;
        const f32 wy = std::fmaf(ww, pos.y, std::fmaf(z, r2.y, std::fmaf(x, r0.y, y * f32(r1.y))));
        const f32 wx = std::fmaf(ww, pos.x, std::fmaf(z, r2.x, std::fmaf(x, r0.x, y * f32(r1.x))));
        const f32 wz = std::fmaf(ww, pos.z, std::fmaf(z, r2.z, std::fmaf(x, r0.z, y * f32(r1.z))));
        const f32 wv = std::fmaf(ww, pos.w, std::fmaf(z, r2.w, std::fmaf(x, r0.w, y * f32(r1.w))));
        const f32 ey = wy - cy, ex = wx - cx, ez = wz - cz;
        const Vec4& n = nrm[i];
        if (static const bool gl = std::getenv("GOWC_GRABLOG") && std::getenv("GOWC_GRABLOG")[0] == '2'; gl)   // (PC test aid: =2)
            std::fprintf(stderr, "grabfit side %d point %.1f %.1f %.1f centre %.1f %.1f %.1f dist %.1f facing.n %.2f size %.1f %.1f\n", i, wx, wy, wz, cx, cy, cz,
                         std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))), std::fmaf(fz, f32(n.z), std::fmaf(fx, f32(n.x), fy * f32(n.y))), sx, sz);
        if (std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))) >= 20.0f) continue;
        if (!(std::fmaf(fz, f32(n.z), std::fmaf(fx, f32(n.x), fy * f32(n.y))) < -0.5f)) continue;
        *joint = -1;
        *point = Vec4{wx, wy, wz, wv};
        *normal = n;
        *local = pts[i];
        return i;
    }
    return -1;
}

// @gow2 000a9b8c  (GOW1 creature_grab_report 0x91e64) the grab search's report: the touched shape's owner holds the
// object through its first listed object handle (+0xf4); a live object standing or landed (+0x168 bit 0 / 1) whose
// grab joints or sides fit the search (0xe2ae0, giving the point, normal, +0x48 and joint) is found (stop)
s32 grab_report2() {
    CollHit2& h = coll_hit2();
    if (!u32(h.shape)) return engine::kCollContinue;
    u8* owner = p8(w(p8(h.shape), 0x18));
    if (!owner) return engine::kCollContinue;
    u32 handle = 0;
    if (u8* ring = p8(w(owner, 0xf4))) {
        for (u8* l = p8(w(ring, 0)); l != ring; l = p8(w(l, 0))) {
            if (!(u32(w(l, 8)) & 0xe0000000u)) {
                handle = w(l, 8);
                break;
            }
        }
    }
    if (handle & 0xe0000000u) return engine::kCollContinue;
    u8* e = p8(u32(g_00577518) + (handle & 0x1ff) * 12);
    if (u32(w(e, 8)) != handle) return engine::kCollContinue;
    u8* obj = p8(w(e, 0x10));
    if (!obj) return engine::kCollContinue;
    const u32 st = w(obj, 0x168);
    if (!(st & 1) && !(st & 2)) return engine::kCollContinue;
    GrabSearch2& g = g_00577b10;
    g.index = grab_fit2(obj, g.center, g.facing, &g.point, &g.normal, &g._48, &g.joint);
    if (s32(g.index) == -1) return engine::kCollContinue;
    g.found = addr_of(obj);
    g.hit = addr_of(owner);
    return engine::kCollStop;
}

// @gow2 000a97d4  (GOW1 creature_grab_search 0x90314) the grab in front of the creature: a sphere of 32 at the
// transform's position raised half the height (+0x124 along row 1) and moved half the depth (+0x128) forward, the
// report keeping the grab. Returns the object found (0: none)
u8* creature_grab_search2(u8* c) {
    GrabSearch2& g = g_00577b10;
    g.hit = 0;
    g.found = 0;
    const f32 sy = f(c, 0x124), sz = f(c, 0x128);
    g.center.y = std::fmaf(sy * f(c, 0x64), 0.5f, f(c, 0x84)) - sz * f(c, 0x74) * 0.5f;
    g.center.z = std::fmaf(sy * f(c, 0x68), 0.5f, f(c, 0x88)) - sz * f(c, 0x78) * 0.5f;
    g.center.x = std::fmaf(sy * f(c, 0x60), 0.5f, f(c, 0x80)) - sz * f(c, 0x70) * 0.5f;
    g.center.w = std::fmaf(sy * f(c, 0x6c), 0.5f, f(c, 0x8c)) - sz * f(c, 0x7c) * 0.5f;
    g.facing = engine::Vec4{-f(c, 0x70), -f(c, 0x74), -f(c, 0x78), -f(c, 0x7c)};
    CollQuery2& q = coll_query2();
    q._00 = 0x00631800u;
    q.mask = 0;
    q.report = grab_report2;   // (OPD 0x51d460 = 0xa9b8c)
    q._20 = 0;
    q._10[1] = w(c, 4);
    q.flags = 0;
    q._10[0] = 0;
    q._10[2] = 0;
    q.data = 0;
    level_touch_bounds2(32.0f, u32(g_006b9ce8), g.center);
    return p8(g.found);
}

// @gow2 000aa2c0  (GOW1 creature_try_grab 0x90bc0) with the grab command (+0x3a8 bit 7), standing or in the air
// (+0x168 bit 0 / 9), not already holding (+0x16c bits 2 / 7) and every animation layer (+0x1c0 +0xa8 list) allowing it
// (its +0x6c byte 4 bit 3): the grab searched; with the way from the creature's middle to 3.2 out from the grab point
// clear, and in the air only onto objects of kind 0x420000, it takes hold (0xa9f94, the normal turned back), the time
// bar fades back, +0x148 / +0x150 = 0.1 and +0x14c / +0x154 = 1/0.9, +0x16c bits 19 / 20, +0x158 and +0x33c cleared
void creature_try_grab2(u8* c, engine::Vec4 /*d*/) {
    if (u32(w(c, 0x16c)) & 4) return;
    if (!(u32(w(c, 0x3a8)) & 0x80)) return;
    if (static const bool gl = std::getenv("GOWC_GRABLOG") != nullptr; gl && addr_of(c) == u32(w(p8(u32(g_00577968)), 4)))   // (PC test aid, b193)
        std::fprintf(stderr, "trygrab cmd st168 %08x st16c %08x\n", u32(w(c, 0x168)), u32(w(c, 0x16c)));
    const u32 st = w(c, 0x168);
    if (!(st & 1) && !(st & 0x200)) return;
    {
        u8* head = p8(u32(w(c, 0x1c0)) + 0xa8);
        u8* n = p8(w(head, 0));
        if (n != head) {
            u32 bits = 8;
            do {
                bits &= p8(w(p8(w(n, 8)), 0x6c))[4];
                n = p8(w(n, 0));
            } while (n != head);
            if (!bits) return;
        }
    }
    if (u32(w(c, 0x16c)) & 0x80) return;
    creature_grab_search2(c);
    GrabSearch2& g = g_00577b10;
    if (static const bool gl = std::getenv("GOWC_GRABLOG") != nullptr; gl && addr_of(c) == u32(w(p8(u32(g_00577968)), 4)))
        std::fprintf(stderr, "trygrab st168 %08x found %08x hit %08x index %d centre %.1f %.1f %.1f\n", u32(w(c, 0x168)), u32(g.found), u32(g.hit), s32(g.index),
                     f32(g.center.x), f32(g.center.y), f32(g.center.z));
    if (!u32(g.found)) return;
    if (std::getenv("GOWC_GRABLOG")) { g_b193_watch = 400; engine::g_listen_dbg = 30; }   // (PC test aid, b193: the next 400 player frames printed)
    const f32 sy = f(c, 0x124);
    const engine::Vec4 from{std::fmaf(sy * f(c, 0x60), 0.5f, f(c, 0x80)), std::fmaf(sy * f(c, 0x64), 0.5f, f(c, 0x84)),
                            std::fmaf(sy * f(c, 0x68), 0.5f, f(c, 0x88)), std::fmaf(sy * f(c, 0x6c), 0.5f, f(c, 0x8c))};
    const engine::Vec4 to{std::fmaf(g.normal.x, 3.2f, g.point.x), std::fmaf(g.normal.y, 3.2f, g.point.y),
                          std::fmaf(g.normal.z, 3.2f, g.point.z), std::fmaf(g.normal.w, 3.2f, g.point.w)};
    CollQuery2& q = coll_query2();
    q._00 = 0xfe14e008u;
    q.data = 0;
    q.mask = (u32(w(c, 0x278)) & 0x4300000u) | 0x49030042u;
    q.flags = 2;
    q._10[1] = w(c, 4);
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._20 = 0;
    if (level_hit_segment2(u32(g_006b9ce8), from, to) != 0) {
        if (std::getenv("GOWC_GRABLOG")) std::fprintf(stderr, "trygrab segment blocked\n");   // (PC test aid, b193)
        return;
    }
    if ((u32(w(c, 0x168)) & 0x200) && !(u32(w(p8(w(p8(g.found), 4)), 0xec)) & 0x420000u)) return;
    fates_mode_set2(0, 1, 0, 1);
    creature_grab_take2(c, p8(g.found), engine::Vec4{-f32(g.normal.x), -f32(g.normal.y), -f32(g.normal.z), -f32(g.normal.w)},
                g._48, s32(g.joint), s32((u32(g.index) + 1) & 1));
    *reinterpret_cast<be<f32>*>(c + 0x148) = 0.1f;
    *reinterpret_cast<be<f32>*>(c + 0x14c) = std::bit_cast<f32>(0x3f8e38dau);
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
    w(c, 0x158) = 0;
    *reinterpret_cast<be<f32>*>(c + 0x150) = 0.1f;
    *reinterpret_cast<be<f32>*>(c + 0x154) = std::bit_cast<f32>(0x3f8e38dau);
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
    w(c, 0x33c) = 0;
}


s32 stick_direction2(f32 thr, u8* player, s32 stick, u8* pad);   // 0x8a31c (hit_volume2.cpp)
void actor_untie2(u8* a);                                         // 0x6226c (creature2.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);   // 0x1fc8c (script_frame2.cpp)
engine::Vec4* creature_jump_ground_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p);   // 0xb192c (creature_jump2.cpp)
engine::Vec4* creature_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p);   // 0xa0dec (creature_step2.cpp)

// @gow2 0008cf8c  the player's button smash of kind `kind` this frame (1: one more press): 0..3 the pad's button
// 0x10 << kind pressed; 4 the left stick turned on to the next quarter either way (the last direction kept at +0x24;
// the first one only taken); 5 the two shoulder presses in turn (hero state +0xa0 bit 18: press 4 wanted, bit 19:
// press 8); else 0
s32 player_smash2(u8* p, s32 kind) {
    u8* pad = p8(w(p8(w(p, 8)), 4));
    const u32 pressed = u32(w(pad, 0x28)) & ~u32(w(pad, 0x2c));
    if (kind == 4) {
        const s32 dir = stick_direction2(0.6f, p, 0, pad);
        const s32 last = s32(w(p, 0x24));
        if (last == 0) {
            w(p, 0x24) = u32(dir);
            return 0;
        }
        if ((last & 3) + 1 == dir || ((last - 2) & 3) + 1 == dir) {
            w(p, 0x24) = u32(dir);
            return 1;
        }
        return 0;
    }
    if (kind == 5) {
        be<u32>& hf = w(g_005775b8, 0xa0);
        const u32 v = hf;
        if ((v & 0x40000) && (pressed & 4)) {
            hf = (v & ~0x40000u) | 0x80000u;
            return 1;
        }
        if ((v & 0x80000) && (pressed & 8)) {
            hf = (v & ~0x80000u) | 0x40000u;
            return 1;
        }
        return 0;
    }
    if (kind < 0 || kind > 5) return 0;
    return s32(pressed & (1u << u32(kind + 4)));
}

namespace {
be<f32>& fr(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
// how far an animation player (move +0xac) has played: time +0xc over its clip's (+0x3c) length +0x14 (0 without one)
f32 anim_progress(u8* a) {
    f32 len = 0.0f;
    if (u32 clip = w(a, 0x3c)) len = f(p8(clip), 0x14);
    return f(a, 0xc) / len;
}
// the current move's (+0x3b0) code
u16 move_code(u8* c) { return *reinterpret_cast<be<u16>*>(p8(w(c, 0x3b0)) + 0xd0); }
// the move's animation has played to its end (false without one)
bool move_done(u8* c) {
    u8* a = p8(w(p8(w(c, 0x3b0)), 0xac));
    return a && !(anim_progress(a) < 1.0f);
}
}  // namespace

// @gow2 000aa614  (GOW1 creature_hold_move 0x90ec0, with its hold_ends inline) the move of a creature holding on to
// another actor (+0x16c bit 2; `d` the wanted direction scaled by .w, `push` an extra offset): it faces the hold (row
// 2 the other's joint +0x18c flattened, or with -1 the hold's (+0x3b8) normal +4 and point +0x14 through the other's
// transform), row 1 up, and is put at the hold point down half its height and back half its depth (with the tie not
// 0x48 at its own height: a ledge tie (1) more than 32 off unties), point.y (+0x134) up (the tied point 0x577b74).
// Ties 1 / 2 (not +0x364 bit 10): +0x2d0 x / z = `d` across / along it times the template's (+0x3ac) +0x134 (by the
// other's slot 31) * 16, kept between +0x128 * 16 and that. The velocity from +0x2d0 through the rows (* +0x234 when
// +0x254 is set; y keeps the old one and falls); with no tie bit 1..6 the point moves by it and `push`.
// The hold ends (untie) when the other stops standing / landing, the creature neither stands nor hangs (+0x168 1 /
// 0x200), an animation layer forbids it, +0x16c bit 7, or the tie's own test says so:
// - 2 on an object with +0xec 0x1000 (a push block): with the command 0x100 held the speed pushed along -row 2 from
//   the step taken (1.6 .. 160 a second, capped by slot 36's +4 * 16; 0 with 0x80) into +0x2d8, nothing else;
//   while +0x364 bit 10 (pulling) only once the move is 0x54 (bit 10 cleared, the other's +0x2c1 bit 1 set);
// - 1 (a ledge pull-up): 0x100 + 0x400 held counts +0x33c up (bit 10); let go, the pull (+0x33c / template +0x158,
//   0..1) throws the other along -row 2 (template +0x140..+0x14c by slot 31, * 16), event 0x41d (its +0x2b8, the
//   percent), command bit 0 and bit 10 cleared;
// - 0x10 (a TandF lift): the lift input 0x577b70 counts up, cleared by each button smash of the template's kind
//   (+0x70) during move 0x60; move 0x61 played out clears the object's +0xec 0x200000 (lifted); else it holds while
//   0x100 is not held and `d` is at most 0.5 along the joint's row 2 with the object resting (0x200000);
// - 0x20 / 0x40: move 0x62 holds while the template's +0x46 bit 0 and 0x100 is not held; else the move played out
//   clears the object's 0x400000;
// - 4 / 8: holds until moves 0x5d / 0x5e have played out.
// Then the point goes through 0xb192c (+0x36c bit 3) and the step (0xa0dec).
engine::Vec4* creature_hold_move2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 push) {
    w(c, 0x270) = 0xffffffffu;
    w(c, 0x26c) = 0u;
    fr(c, 0x2d4) = 0.0f;
    u8* l = p8(w(c, 0x184));
    const s32 joint = s32(w(l, 0x18c));
    f32 nx, ny, nz, nw, px, py, pz, pw;
    if (joint == -1) {
        u8* hold = p8(w(c, 0x3b8));
        auto lm = [l](u32 i) { return f(l, 0x50 + 4 * i); };
        const f32 hx = f(hold, 0x14), hy = f(hold, 0x18), hz = f(hold, 0x1c), hw = f(hold, 0x20);
        px = std::fmaf(hw, lm(12), std::fmaf(hz, lm(8), std::fmaf(hx, lm(0), hy * lm(4))));
        py = std::fmaf(hw, lm(13), std::fmaf(hz, lm(9), std::fmaf(hx, lm(1), hy * lm(5))));
        pz = std::fmaf(hw, lm(14), std::fmaf(hz, lm(10), std::fmaf(hx, lm(2), hy * lm(6))));
        pw = std::fmaf(hw, lm(15), std::fmaf(hz, lm(11), std::fmaf(hx, lm(3), hy * lm(7))));
        nx = -f(hold, 4);
        ny = -f(hold, 8);
        nz = -f(hold, 0xc);
        nw = -f(hold, 0x10);
    } else {
        auto* model = ptr<engine::Model>(u32(w(p8(w(l, 4)), 0xfc)));
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        const engine::Mat4 jm = model->world_joints.get()[joint];
        nx = jm.m[8];
        nz = jm.m[10];
        ny = 0.0f;
        const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, 0.0f)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nz = nz * inv;
            nx = nx * inv;
            ny = inv * 0.0f;
        }
        nw = jm.m[11];
        px = jm.m[12];
        py = jm.m[13];
        pz = jm.m[14];
        pw = jm.m[15];
    }
    auto* m = reinterpret_cast<be<f32>*>(c + 0x50);
    m[8] = nx;
    m[11] = nw;
    m[9] = ny;
    m[10] = nz;
    m[4] = 0.0f;
    m[7] = 0.0f;
    m[5] = 1.0f;
    m[6] = 0.0f;
    {
        // row 0 = row 1 x row 2, unit
        const f32 cy = std::fmaf(m[8], m[6], -(f32(m[10]) * f32(m[4])));
        const f32 cx = std::fmaf(m[10], m[5], -(f32(m[9]) * f32(m[6])));
        const f32 cz = std::fmaf(m[9], m[4], -(f32(m[8]) * f32(m[5])));
        f32 x = cx, y = cy, z = cz;
        const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            z = cz * inv;
            x = cx * inv;
            y = cy * inv;
        }
        m[0] = x;
        m[1] = y;
        m[2] = z;
        m[3] = 0.0f;
    }
    auto* v = reinterpret_cast<be<f32>*>(c + 0x2d0);   // the hold's wanted velocity
    v[0] = 0.0f; v[1] = 0.0f; v[2] = 0.0f; v[3] = 0.0f;
    u32 tie = w(c, 0x190);
    if (((tie & 1) || (tie & 2)) && !(u32(w(c, 0x364)) & 0x400)) {
        const f32 sx = d.w * d.x, sy = d.w * d.y, sz = d.w * d.z;
        const f32 across = std::fmaf(sz, m[2], std::fmaf(sx, m[0], sy * f32(m[1])));
        const f32 along = -std::fmaf(sz, m[10], std::fmaf(sx, m[8], sy * f32(m[9])));
        f32 ax = 0.0f, az = 0.0f;
        if (across != 0.0f || along != 0.0f) {
            u8* t = p8(w(c, 0x3ac));
            const f32 lo = f(t, 0x128 + 4 * engine::vcall<u32>(l, 31));
            const f32 hi = f(t, 0x134 + 4 * engine::vcall<u32>(l, 31)) * 16.0f;
            ax = across * hi;
            az = along * hi;
            const f32 len = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, 0.0f)));
            bool scale;
            f32 to;
            if (!(hi >= len)) {
                scale = true;
                to = hi;
            } else {
                to = lo * 16.0f;
                scale = to > len;
            }
            if (scale) {
                f32 ux = ax, uz = az;
                if (len != 0.0f) {
                    const f32 inv = 1.0f / len;
                    uz = az * inv;
                    ux = ax * inv;
                }
                ax = ux * to;
                az = uz * to;
            }
        }
        v[0] = ax;
        v[2] = az;
        tie = w(c, 0x190);
    }
    // the hold point down half the height (row 1) and back half the depth (row 2); row 1 read again after an untie
    const f32 sy = f(c, 0x124), sz = f(c, 0x128);
    const f32 r2x = m[8], r2y = m[9], r2z = m[10], r2w = m[11];
    const f32 s1x = m[4], s1z = m[6], s1w = m[7];
    f32 r1x = m[4], r1y = m[5], r1z = m[6], r1w = m[7];
    f32 y = py - std::fmaf(sy * r1y, 0.5f, -((sz * r2y) * 0.5f));
    if (!(tie & 0x48)) {
        const f32 cur = m[13];
        if ((tie & 1) && std::fabs(cur - y) > 32.0f) {
            actor_untie2(c);
            r1x = m[4];
            r1y = m[5];
            r1z = m[6];
            r1w = m[7];
        }
        y = cur;
    }
    const f32 h = f(c, 0x134);
    const f32 oy = std::fmaf(h, r1y, y);
    const f32 ox = std::fmaf(h, r1x, px - std::fmaf(sy * s1x, 0.5f, -((sz * r2x) * 0.5f)));
    const f32 ow = std::fmaf(h, r1w, pw - std::fmaf(sy * s1w, 0.5f, -((sz * r2w) * 0.5f)));
    const f32 oz = std::fmaf(h, r1z, pz - std::fmaf(sy * s1z, 0.5f, -((sz * r2z) * 0.5f)));
    g_00577b74[1] = oy;
    g_00577b74[3] = ow;
    g_00577b74[0] = ox;
    g_00577b74[2] = oz;
    *out = engine::Vec4{ox, oy, oz, ow};
    // the velocity: +0x2d0 through the rows (x along row 0, y row 1, z against row 2)
    {
        f32 k = 1.0f;
        const f32 vy0 = f(c, 0xe4);
        if (u32(w(c, 0x254)) != 0) k = f(c, 0x234);
        const f32 ax = v[0], ay = v[1], az = v[2];
        const f32 ty = vy0 + std::fmaf(k, ax * f32(m[1]), ay * f32(m[5]));
        const f32 tz = std::fmaf(k, ax * f32(m[2]), ay * f32(m[6])) + 0.0f;
        const f32 tx = std::fmaf(k, ax * f32(m[0]), ay * f32(m[4])) + 0.0f;
        const f32 tw = std::fmaf(k, ax * f32(m[3]), ay * f32(m[7])) + 0.0f;
        f32 vy = std::fmaf(k, -f32(m[9]) * az, ty);
        const f32 vz = std::fmaf(k, -f32(m[10]) * az, tz) + 0.0f;
        const f32 vx = std::fmaf(k, -f32(m[8]) * az, tx) + 0.0f;
        const f32 vw = std::fmaf(k, -f32(m[11]) * az, tw) + 0.0f;
        fr(c, 0xe8) = vz;
        fr(c, 0xe0) = vx;
        fr(c, 0xec) = vw;
        vy = std::fmaf(rate * f32(g_005434a4), -16.0f, vy);
        fr(c, 0xe4) = vy;
        if (!(u32(w(c, 0x190)) & 0x7e)) {
            out->z = f32(out->z) + std::fmaf(rate, vz, push.z);
            out->x = f32(out->x) + std::fmaf(rate, vx, push.x);
            out->w = f32(out->w) + std::fmaf(rate, vw, push.w);
            out->y = f32(out->y) + std::fmaf(rate, vy, push.y);
        }
    }
    if (static const bool gl = std::getenv("GOWC_GRABLOG") != nullptr; gl && (u32(w(c, 0x16c)) & 4)) {   // (PC test aid) the hold, every 20th frame
        static u32 hn = 0;
        if (hn++ % 20 == 0) {
            u8* lo = p8(w(c, 0x184));
            std::fprintf(stderr, "hold tie %x cmd %08x charge %.3f f364 %08x st168 %08x move %x d %.2f %.2f %.2f w %.2f obj %08x st %08x pos %.1f %.1f %.1f vel %.1f %.1f %.1f\n",
                         u32(w(c, 0x190)), u32(w(c, 0x3a8)), f(c, 0x33c), u32(w(c, 0x364)), u32(w(c, 0x168)), u32(move_code(c)), f32(d.x), f32(d.y), f32(d.z), f32(d.w),
                         addr_of(lo), lo ? u32(w(lo, 0x168)) : 0u, lo ? f(lo, 0x80) : 0.0f, lo ? f(lo, 0x84) : 0.0f, lo ? f(lo, 0x88) : 0.0f,
                         lo ? f(lo, 0xe0) : 0.0f, lo ? f(lo, 0xe4) : 0.0f, lo ? f(lo, 0xe8) : 0.0f);
            if (lo) {
                u8* t = p8(w(c, 0x3ac));
                const u32 s31 = engine::vcall<u32>(lo, 31);
                std::fprintf(stderr, "hold2 want %.1f %.1f %.1f hero move %.2f %.2f %.2f hero pos %.1f %.1f %.1f slot31 %u lo %.2f hi %.2f f2d4 %.2f\n", f(c, 0x2d0), f(c, 0x2d4), f(c, 0x2d8),
                             f(c, 0x100), f(c, 0x104), f(c, 0x108), f(c, 0x80), f(c, 0x84), f(c, 0x88), s31, f(t, 0x128 + 4 * s31), f(t, 0x134 + 4 * s31), f(c, 0x2d4));
            }
        }
    }
    if (u32(w(c, 0x16c)) & 4) {
        bool untie = true;
        int why = 0;   // (PC test aid, b193: which test untied)
        [&] {
            l = p8(w(c, 0x184));
            if (!l) return;
            why = 1;
            if (!(u32(w(l, 0x168)) & 1) && !(u32(w(l, 0x168)) & 2)) return;
            why = 2;
            const u32 st = w(c, 0x168);
            if (!(st & 1) && !(st & 0x200)) return;
            why = 3;
            {
                u8* head = p8(u32(w(c, 0x1c0)) + 0xa8);
                u8* n = p8(w(head, 0));
                if (n != head) {
                    u32 bits = 8;
                    do {
                        bits &= p8(w(p8(w(n, 8)), 0x6c))[4];
                        n = p8(w(n, 0));
                    } while (n != head);
                    if (!bits) return;
                }
            }
            why = 4;
            if (u32(w(c, 0x16c)) & 0x80) return;
            why = 5;
            untie = false;
            tie = w(c, 0x190);
            if ((tie & 2) && (u32(w(p8(w(l, 4)), 0xec)) & 0x1000)) {
                if (!(u32(w(c, 0x364)) & 0x400)) {
                    const u32 cmd = w(c, 0x3a8);
                    if (cmd & 0x100) {
                        f32 spd = 0.0f;
                        if (!(cmd & 0x80)) {
                            const f32 dy = oy - f(c, 0x114), dx = ox - f(c, 0x110), dz = oz - f(c, 0x118);
                            spd = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))) / rate;
                            if (spd >= 160.0f) goto ledge;
                            if (spd < 1.6f) {
                                spd = 0.0f;
                            } else {
                                const f32 cap = f(engine::vcall<u8*>(c, 36), 4) * 16.0f;
                                if (!(cap > spd)) spd = cap;
                                if (std::fmaf(dz, m[10], std::fmaf(dx, m[8], dy * f32(m[9]))) > 0.0f) spd = -spd;
                            }
                        }
                        v[2] = spd;
                        v[3] = 0.0f;
                        v[0] = 0.0f;
                        v[1] = 0.0f;
                        return;
                    }
                } else {
                    if (move_code(c) != 0x54) return;
                    w(c, 0x364) = u32(w(c, 0x364)) & ~0x400u;
                    l[0x2c1] = u8(l[0x2c1] | 2);
                    tie = w(c, 0x190);
                }
            }
        ledge:
            if (tie & 1) {
                const u32 cmd = w(c, 0x3a8);
                bool pull = false;
                if (cmd & 0x100) {
                    if (cmd & 0x400) {
                        fr(c, 0x33c) = rate + f(c, 0x33c);
                        w(c, 0x364) = u32(w(c, 0x364)) | 0x400u;
                        return;
                    }
                    if (!(u32(w(c, 0x364)) & 0x400)) return;
                    pull = true;
                } else {
                    pull = (u32(w(c, 0x364)) & 0x400) != 0;
                }
                if (pull) {
                    w(l, 0x168) = (u32(w(l, 0x168)) & 0xffff0000u) | 2u;
                    u8* t = p8(w(c, 0x3ac));
                    f32 k = f(c, 0x33c) / f(t, 0x158);
                    s32 pct;
                    if (k <= 0.0f) {
                        k = 0.0f;
                        pct = s32(k * 100.0f + 0.5f);
                    } else if (k < 1.0f) {
                        pct = s32(k * 100.0f + 0.5f);
                    } else {
                        k = 1.0f;
                        pct = 100;
                    }
                    u8* tw = t + 4 * engine::vcall<u32>(l, 31);
                    const f32 a = f(tw, 0x140);
                    const f32 s = std::fmaf(k, f(tw, 0x14c) - a, a);
                    fr(l, 0xe0) = f(l, 0xe0) - s * f32(m[8]) * 16.0f;
                    fr(l, 0xe4) = f(l, 0xe4) - s * f32(m[9]) * 16.0f;
                    fr(l, 0xe8) = f(l, 0xe8) - s * f32(m[10]) * 16.0f;
                    fr(l, 0xec) = f(l, 0xec) - s * f32(m[11]) * 16.0f;
                    if (pct <= 0) pct = 0;
                    else if (pct > 99) pct = 100;
                    if (std::getenv("GOWC_GRABLOG"))   // (PC test aid) the shove of a tie-1 hold
                        std::fprintf(stderr, "holdpull charge %.3f of %.3f k %.2f s %.2f (%.2f..%.2f slot31 %u) row2 %.2f %.2f %.2f obj vel %.1f %.1f %.1f pos %.1f %.1f %.1f arg %u pct %d\n",
                                     f(c, 0x33c), f(t, 0x158), k, s, a, f(tw, 0x14c), engine::vcall<u32>(l, 31), f32(m[8]), f32(m[9]), f32(m[10]), f(l, 0xe0), f(l, 0xe4),
                                     f(l, 0xe8), f(l, 0x80), f(l, 0x84), f(l, 0x88), u32(w(l, 0x2b8)), pct);
                    script_event_post2(0x41d, w(l, 0x2b8), u32(pct), 0, w(c, 4));
                    w(c, 0x3a8) = u32(w(c, 0x3a8)) & ~1u;
                    w(c, 0x364) = u32(w(c, 0x364)) & ~0x400u;
                    tie = w(c, 0x190);
                }
            }
            if (tie & 0x10) {
                g_00577b70 = rate + f32(g_00577b70);
                if (move_code(c) == 0x60) {
                    u8* t = engine::vcall<u8*>(l, 33);
                    if (player_smash2(p8(u32(g_00577968)), s32(t[0x70]))) {
                        g_00577b70 = 0.0f;
                        return;
                    }
                }
                if (move_code(c) == 0x61) {
                    if (!move_done(c)) return;
                    u8* in = p8(w(l, 4));
                    w(in, 0xec) = u32(w(in, 0xec)) & ~0x200000u;
                    tie = w(c, 0x190);
                } else {
                    if (u32(w(c, 0x3a8)) & 0x100) return;
                    u8* in = p8(w(l, 4));
                    auto* model = ptr<engine::Model>(u32(w(in, 0xfc)));
                    const s32 j = s32(w(l, 0x18c));
                    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
                    const engine::Mat4 jm = model->world_joints.get()[j];
                    const f32 dot = std::fmaf(d.z, jm.m[10], std::fmaf(d.x, jm.m[8], d.y * jm.m[9]));
                    if (dot <= 0.5f && (u32(w(in, 0xec)) & 0x200000)) return;
                    tie = w(c, 0x190);
                }
            }
            if (tie & 0x60) {
                if (move_code(c) == 0x62) {
                    if (!(p8(w(l, 0x1e0))[0x46] & 1)) return;
                    if (u32(w(c, 0x3a8)) & 0x100) return;
                } else {
                    if (!move_done(c)) return;
                    u8* in = p8(w(l, 4));
                    w(in, 0xec) = u32(w(in, 0xec)) & ~0x400000u;
                    tie = w(c, 0x190);
                }
            }
            if (tie & 4) {
                if (move_code(c) != 0x5d || !move_done(c)) return;
            }
            if (!(tie & 8)) {
                untie = true;
                return;
            }
            if (move_code(c) != 0x5e) return;
            untie = move_done(c);
        }();
        if (untie && std::getenv("GOWC_GRABLOG"))
            std::fprintf(stderr, "hold untie why %d tie %x cmd %08x st168 %08x f16c %08x move %x obj st %08x\n", why, u32(w(c, 0x190)), u32(w(c, 0x3a8)), u32(w(c, 0x168)),
                         u32(w(c, 0x16c)), u32(move_code(c)), l ? u32(w(l, 0x168)) : 0u);
        if (untie) actor_untie2(c);
    }
    engine::Vec4 t;
    if (u32(w(c, 0x36c)) & 8) {
        creature_jump_ground_step2(rate, &t, c, *out);
        *out = t;
    }
    creature_step2(rate, &t, c, *out);
    *out = t;
    return out;
}

}  // namespace gowc::game
