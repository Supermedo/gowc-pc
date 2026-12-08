// SuperMedo God of War Collection PC - decompiled GOW2: a Hammer soul's flight. Checked against the
// asm. The soul slot layout is in hammer_c9.cpp; its release point record (+0x20): +8 the soul's scale, +0x10 the
// damage it may deal in all, +0x14 a hit's damage, +0x18 its speed, +0x1c its turn rate, +0x20 the move the block
// test uses, +0x24 the block / resist mask.
#include <cmath>

#include "gowc/types.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow2/engine/coll2.h"
#include "gow2/game/effect_handle2.h"
#include "gow1/render/video.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;      // the player
extern gowc::be<gowc::u32> g_00577518;      // the object handle table (12-byte entries: +8 the handle)
extern gowc::be<gowc::u32> g_00576758;      // (nonzero: every creature counts as having flag 0x1000000)
extern gowc::be<gowc::u32> g_006b9ce8;      // the default collision level
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[3];   // the time-scale groups' rates
extern gowc::be<gowc::u32> g_007eec74[];    // the instances' child-list slots by class
}

namespace gowc::orb {
void fx_handle_construct_named_up2(FxHandle2* h, const char* name, u32 flags, engine::Vec4 pos, engine::Vec4 up,
                                   engine::Instance* parent, s32 joint);   // 0xc806c (effect_handle2.cpp)
void fx_handle_construct_named_at2(FxHandle2* h, const char* name, u32 flags, engine::Mat4 m, engine::Instance* parent,
                                   s32 joint);                             // 0xc7ad4 (effect_handle2.cpp)
}  // namespace gowc::orb

namespace gowc::game {
using engine::Vec4;
struct GhostTrail;
void ghost_trail_frame2(GhostTrail* g);                           // 0x10dc1c (ghost_trail2.cpp)
void move_events2(u8* m);                                         // 0xea0ec (move_events2.cpp)
s32 hv_try_block2(u8* hv, u8* attacker, u32 data, s32 move, u32 mask);   // 0xe34dc (combat_contact2.cpp)
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, Vec4 push, u32 team,
                 u32 flags);                                      // 0xeeeac (combat_contact2.cpp)
void player_hits_add2(f32 n, u32 player, u8* victim);             // 0x8a4d4 (rage_titans2.cpp)

namespace {
be<u32>& w(void* base, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(base) + off); }
be<f32>& f(void* base, u32 off) { return *reinterpret_cast<be<f32>*>(static_cast<u8*>(base) + off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* world_matrix(u8* in) {
    if (s16(u16(*reinterpret_cast<be<u16>*>(in + 0x60))) == -1) return in + 0x20;
    if (u64(*reinterpret_cast<be<u64>*>(in + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(in), engine::g_xform_stamp);
    return in + 0x70;
}
bool hv_untouchable(u8* hv) {
    u8* head = hv + 0xa8;
    if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) {
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
            u8* m = p8(w(n, 8));
            const u32 now = ::gowc::render::g_video.frame;
            if (u32(w(m, 0x50)) != now) {
                w(m, 0x50) = now;
                move_events2(m);
            }
        }
    }
    u32 bits = u32(w(p8(w(hv, 0x44)), 0x5c)) & 0x1000000u;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) bits |= u32(w(p8(w(n, 8)), 0x2b0)) & 0x1000000u;
    return bits || u32(g_00576758) != 0;
}
u32 hv_resist_bits(u8* hv) {
    u8* head = hv + 0xa8;
    u32 have = w(p8(w(hv, 0x44)), 0x10);
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) have |= u32(w(p8(w(n, 8)), 0x10));
    return have;
}
orb::FxHandle2* fx_new() {
    engine::ObjClass* c22 = engine::class_by_type(22);
    return orb::fx_handle_alloc2(p8(c22->vt->slot_48(c22)));
}
}  // namespace

// @gow2 001114a0  a live soul's flight. It steers toward its target (+0x28, a live object with +0x170 nonzero: its
// place, half its height x 16 up), else toward its place on the circle (+0; the target forgotten). Older than half a
// second and within 32 of the target, it hits it unless the target is untouchable, blocks the point's move / mask or
// resists the mask: a "goHammerSoulHit" effect at the soul, one hit for the player's count, the point's damage
// (+0x14, team 1); its age back to 0 and its dealt damage (+0x2c) up, the soul ending (+0x44 bit 0 off) once that
// reaches the point's +0x10. Otherwise the velocity (+0x10) turns by speed x turn rate x 60 x the time step toward
// the goal, is renormalised to the speed and moves the soul 16 x that x the step; a wall in the way (category
// 0x80000000, mask 0x4d330042) plays "goHammerSoulDeath" there. The soul's matrix faces along the velocity (up x v,
// v x that; a near-still soul keeps its rows orthonormalised), scaled by the point's +8, at the new place. Then its
// ghost trail (class 4 child) runs.
void hammer_soul_flight_c11(u8* s) {
    u8* in = p8(w(s, 0x24));
    u8* rp = p8(w(s, 0x20));
    engine::Mat4 m;
    for (u32 i = 0; i < 16; ++i) m.m[i] = f32(f(in, 0x20 + i * 4));
    const f32 px = m.m[12], py = m.m[13], pz = m.m[14], pw = m.m[15];
    f32 dx, dy, dz, dw, d2, age;
    bool targeted = false;
    u8* obj = nullptr;
    if (u32(w(s, 0x44)) & 1) {
        const u32 h = w(s, 0x28);
        if (!(h & 0xe0000000u)) {
            u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
            if (u32(w(e, 0)) == h && w(e, 8) && f32(f(p8(w(e, 8)), 0x170)) != 0.0f) obj = p8(w(e, 8));
        }
    }
    bool dead = false;
    if (obj) {
        targeted = true;
        u8* tm = world_matrix(p8(w(obj, 4)));
        const f32 tx = f(tm, 0x30), tw = f(tm, 0x3c), tz = f(tm, 0x38), ty = f(tm, 0x34);
        const f32 ht = engine::vcall<f32>(obj, 24) * 0.5f;
        age = f(s, 0x30);
        const f32 aw = tw + 0.0f, ax = tx + 0.0f, az = tz + 0.0f, ay = std::fmaf(ht, 16.0f, ty);
        dy = ay - py;
        dx = ax - px;
        dz = az - pz;
        dw = aw;
        d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
        if (age > 0.5f && std::sqrt(d2) < 32.0f) {
            u8* pl = p8(u32(g_00577968));
            u8* hero = p8(w(pl, 4));
            u8* hv = p8(w(obj, 0x1c0));
            if (hv && !hv_untouchable(hv) && !hv_try_block2(hv, p8(w(hero, 4)), 0, s16(u16(*reinterpret_cast<be<u16>*>(rp + 0x20))), w(rp, 0x24)) &&
                !(hv_resist_bits(hv) & u32(w(rp, 0x24)))) {
                orb::FxHandle2* fx = fx_new();
                orb::fx_handle_construct_named_at2(fx, "goHammerSoulHit", 0, m, nullptr, -1);
                player_hits_add2(1.0f, addr_of(pl), nullptr);
                // (r4: whatever player_hits_add2 left there on the PS3; 0 here)
                hv_take_hit2(f(rp, 0x14), hv, 0, 0, s16(u16(*reinterpret_cast<be<u16>*>(rp + 0x20))), -1, 0,
                             Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 1, 0);
                f(s, 0x30) = 0.0f;
                age = 0.0f;
                const f32 dealt = f32(f(s, 0x2c)) + f32(f(rp, 0x14));
                f(s, 0x2c) = dealt;
                if (f32(f(rp, 0x10)) <= dealt) {
                    w(s, 0x44) = u32(w(s, 0x44)) & ~1u;
                    dead = true;
                }
            }
        }
    } else {
        dy = f32(f(s, 4)) - py;
        dx = f32(f(s, 0)) - px;
        dz = f32(f(s, 8)) - pz;
        dw = f(s, 0xc);
        w(s, 0x28) = 0u;
        d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
        age = f(s, 0x30);
    }
    (void)targeted;
    if (!dead) {
        const f32 step = f32(g_0056bafc[2]) * f32(g_0056baf0);
        f(s, 0x30) = step + age;
        const f32 len = std::sqrt(d2);
        f32 nx = dx, ny = dy, nz = dz;
        if (len != 0.0f) {
            const f32 k = 1.0f / len;
            nz = dz * k;
            nx = dx * k;
            ny = k * dy;
        }
        const f32 nw = dw - pw;
        const f32 sp = f(rp, 0x18), turn = f(rp, 0x1c);
        u8* v = s + 0x10;
        const f32 vx0 = std::fmaf(step, sp * nx * turn * 60.0f, f32(f(v, 0)));
        const f32 vy0 = std::fmaf(step, ny * sp * turn * 60.0f, f32(f(v, 4)));
        const f32 vz0 = std::fmaf(step, sp * nz * turn * 60.0f, f32(f(v, 8)));
        const f32 vw0 = std::fmaf(step, nw * sp * turn * 60.0f, f32(f(v, 0xc)));
        f32 ux = vx0, uy = vy0, uz = vz0;
        const f32 vl = std::sqrt(std::fmaf(vz0, vz0, std::fmaf(vx0, vx0, vy0 * vy0)));
        if (vl != 0.0f) {
            const f32 k = 1.0f / vl;
            uz = vz0 * k;
            ux = vx0 * k;
            uy = vy0 * k;
        }
        const f32 sp2 = f(rp, 0x18);
        const f32 vw = sp2 * vw0, vx = sp2 * ux, vy = sp2 * uy, vz = sp2 * uz;
        f(v, 0xc) = vw;
        f(v, 0) = vx;
        f(v, 4) = vy;
        f(v, 8) = vz;
        const f32 qw = std::fmaf(step, vw * 16.0f, pw), qx = std::fmaf(step, vx * 16.0f, px);
        const f32 qy = std::fmaf(step, vy * 16.0f, py), qz = std::fmaf(step, vz * 16.0f, pz);
        CollQuery2& q = coll_query2();
        q._00 = 0x80000000u;
        q._20 = 0u;
        q.mask = 0x4d330042u;
        q.flags = 2u;
        q.report = nullptr;
        q._10[0] = 0u;
        q._10[1] = 0u;
        q._10[2] = 0u;
        q.data = 0u;
        if (level_hit_segment2(u32(g_006b9ce8), Vec4{px, py, pz, pw}, Vec4{qx, qy, qz, qw})) {
            const CollHit2& hit = coll_hit2();
            const Vec4 at{f32(hit.point.x), f32(hit.point.y), f32(hit.point.z), f32(hit.point.w)};
            const Vec4 up{f32(hit.normal.x), f32(hit.normal.y), f32(hit.normal.z), f32(hit.normal.w)};
            orb::FxHandle2* fx = fx_new();
            orb::fx_handle_construct_named_up2(fx, "goHammerSoulDeath", 0, at, up, nullptr, -1);
        }
        const f32 cx = f(v, 0), cy = f(v, 4), cz = f(v, 8), cw = f(v, 0xc);
        const f32 sq = std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy));
        engine::Mat4 r;
        if (sq <= 0.01f) {
            engine::Mat4 o;
            engine::mat4_orthonormalize(&o, &m);
            r = o;
        } else {
            const f32 l2 = std::sqrt(sq);
            f32 ax = cx, ay = cy, az = cz;
            if (l2 != 0.0f) {
                const f32 k = 1.0f / l2;
                az = cz * k;
                ax = cx * k;
                ay = cy * k;
            }
            const f32 z = 0.0f;
            f32 sy = std::fmaf(ax, z, -(az * z)), sx = az - ay * z, sz = ay * z - ax;
            const f32 sl = std::sqrt(std::fmaf(sz, sz, std::fmaf(sx, sx, sy * sy)));
            if (sl != 0.0f) {
                const f32 k = 1.0f / sl;
                sz = sz * k;
                sx = sx * k;
                sy = sy * k;
            }
            r.m[0] = sx;
            r.m[1] = sy;
            r.m[2] = sz;
            r.m[3] = 0.0f;
            r.m[4] = std::fmaf(sz, ay, -(az * sy));
            r.m[5] = std::fmaf(az, sx, -(sz * ax));
            r.m[6] = std::fmaf(sy, ax, -(sx * ay));
            r.m[7] = 0.0f;
            r.m[8] = ax;
            r.m[9] = ay;
            r.m[10] = az;
            r.m[11] = cw;
        }
        const f32 sc = f(rp, 8);
        for (u32 i = 0; i < 12; ++i) f(in, 0x20 + i * 4) = f32(r.m[i]) * sc;
        f(in, 0x50) = qx;
        f(in, 0x54) = qy;
        f(in, 0x58) = qz;
        f(in, 0x5c) = qw;
        engine::g_xform_stamp = u64(engine::g_xform_stamp) + 1;
        const bool own = s16(u16(*reinterpret_cast<be<u16>*>(in + 0x60))) == -1;
        *reinterpret_cast<be<u64>*>(in + 0x68) = own ? u64(engine::g_xform_stamp) : u64(0);
    }
    const u32 link = w(p8(w(s, 0x24)), 0xb8 + u32(g_007eec74[4]) * 4);
    if (link && link - 0x14)
        ghost_trail_frame2(ptr<GhostTrail>(u32(w(p8(link - 0x14), 0x50))));
}

}  // namespace gowc::game
