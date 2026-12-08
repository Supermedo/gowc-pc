// SuperMedo God of War Collection PC - decompiled GOW2: the creature's step against the world (0xa0dec, GOW1
// creature_step 0x85e58 in src/gow1/rope/bar_soldier.cpp), called from creature_steer2 / creature_walk2 after the wall
// catch. GOW2 fields: +0x168 the motion state (1 ground, 0x20 wall, 0x40 slide, 0x80..0x200 jump, 0x104c air, 0x800
// ceiling), +0x364 / +0x368 / +0x36c the creature's flag words (GOW1 state / flags / flags2), +0x110 the old point (GOW1
// +0x108), +0xe0 the velocity, +0x254 the ground's material. The hit volumes are the set at +0x1c0.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow1/engine/object.h"
#include "gow1/render/video.h"
#include "gow1/engine/coll_query.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
extern gowc::be<gowc::f32> g_005434a4;   // the gravity (GOW1 0x539bf8)
extern gowc::be<gowc::u32> g_00577bb4;   // set when the plunge path met something other than ground
extern gowc::be<gowc::u32> g_00576838;   // the surface flag table's offset (+0x254 / a contact's material)
extern gowc::be<gowc::u32> g_00577500;   // set when a body segment touched a surface with flag 0x40
extern gowc::be<gowc::f32> g_005434b0;   // the flattest ground counted as a floor (0.5)
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (GOW1 0x53a6b4)
extern gowc::be<gowc::u32> g_00577968;   // the player (PC test aid GOWC_WALLLOG)
// not decompiled yet (GOW2)
extern gowc::be<gowc::u32> g_00577b0c;   // the contact bits of the last wall a creature clung to (GOW1 0x53ae2c)
}

namespace gowc::rope {
struct SkinnedRope;
f32 rope_pin(SkinnedRope* r, f32 dist, engine::Vec4 pos);   // 0x13234c (gow1/rope/rope.cpp)
void rope_simulate2(SkinnedRope* r);                       // 0x133548 (rope2.cpp)
}
namespace gowc::game {
void creature_knock_down2(u8* c);   // 0x9f8c0 (creature2.cpp)
void creature_wall_fall_step2(u8* c, engine::Vec4 p);   // 0xb1ef8 (creature_jump2.cpp)
void creature_plunge2(f32 rate, u8* c);   // 0xb139c (creature_jump2.cpp)
}  // namespace gowc::game
namespace gowc::game {
void move_events2(u8* m);                                                    // 0xea0ec (move_events2.cpp)
void hit_volumes_clear2(u8* hv);                                             // 0xe56a0 (creature2.cpp)
void creature_settle2(u8* c);                                                // 0x99ac8 (creature2.cpp)
void creature_land2(u8* c, f32 rate, u32 how);                               // 0x99e68 (creature2.cpp)
void creature_stand2(u8* c);                                                 // 0x9fa78 (creature2.cpp)
void creature_fall_move2(u8* c);                                             // 0xb1498 (creature_jump2.cpp)
void creature_moves_none2(u8* c);                                            // 0xa4a50 (creature_move2.cpp)
u32 creature_ceiling_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 snap, u32 mask, be<f32>* dot);   // 0x6ba70
u32 creature_ground_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot);             // 0x6c174
u32 creature_step_up2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 mask);                                // 0x6c904
u32 creature_body_test2(u8* c, engine::Vec4* p, u32 mask, s32 woken);       // 0x695e0 (creature_body2.cpp)
u32 creature_feet_test2(u8* c, engine::Vec4* p, engine::Vec4 from, be<f32>* dot);   // 0x6a268 (creature_walltest2.cpp)
u32 creature_cling_test2(u8* c, engine::Vec4* p, engine::Vec4 from);         // 0x6d688 (creature_walltest2.cpp)
void creature_wall_start2(u8* c);                                            // 0xae054 (creature_move2.cpp)
engine::Vec4* creature_wall_drop_step2(engine::Vec4* out, u8* c, engine::Vec4 p, s32 climb);   // 0xae434 (creature_drop_b178.cpp)
void creature_size_set2(u8* c);                                              // 0x99760 (creature2.cpp)
}
namespace gowc::engine {
f32 ease_speed(f32 target, f32 cur, f32 up, f32 down, f32 min_speed);       // 0x67b44 (src/engine/game/actor_fields.cpp)
}
namespace gowc::math {
f32 sin_cos(f32 angle, u32 which);                                           // 0x2ee160
}

namespace gowc::game {

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
engine::Vec4 vec_at(u8* p) { return engine::Vec4{f32(f(p, 0)), f32(f(p, 4)), f32(f(p, 8)), f32(f(p, 0xc))}; }
void set_vec(u8* p, engine::Vec4 v) {
    f(p, 0) = v.x;
    f(p, 4) = v.y;
    f(p, 8) = v.z;
    f(p, 0xc) = v.w;
}
u32 surface_flags2(u32 mat) { return mat != 0 ? u32(w(p8(mat + u32(g_00576838)), 0)) : 0u; }

// what body_push2 hands its report (the query's data): the body's base, its size, the creature and the
// object it ignores
struct BodyPush2 {
    engine::Vec4 base;   // 0x00 the body's foot (the point less the transform's up row * +0x134)
    be<f32> radius;      // 0x10 +0x120 * 0.5
    be<f32> height;      // 0x14 +0x124
    be<u32> actor;       // 0x18 the creature
    be<u32> skip;        // 0x1c +0x184 (+0x16c bit 4) / +0x188 (bit 8) / 0
};

// the creature a handle names (the handle table's entry still holding it), or 0
u32 handle_creature2(u32 h) {
    if (h & 0xe0000000u) return 0;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? u32(w(e, 8)) : 0u;
}

// @gow2 000709f8  GOW1 body_push_report 0x4b008: body_push2's report. The hit shape's owner instance names a creature
// (the first live handle in its +0xf4 list) that is not in states +0x168 0x4000 / 0x2000, not the skipped one, not
// held by this creature (its +0x1b4 handle) and whose hit volume set's current move (+0x1c0 +0xb0, if any) has flag 2
// in its record's byte 5. Both bodies are capsules (radius +0x120 / 2, +0x124 tall; the other's base its point (+0x130
// / +0x138) in its frame); when they overlap the base is pushed apart by the overlap: straight apart (this creature in
// the air, +0x168 & 0x104c, or neither 0x10 nor 0x20 set), along row 1 (+0x16c 0x400: only while below the other's
// base), along row 0 (0x10, or +0x16c 0x300) or both (0x20). Another creature in the air is not pushed against.
s32 body_push_report2() {
    constexpr s32 kIgnore = engine::kCollContinue & 0xb;
    CollQuery2& q = coll_query2();
    CollHit2& h = coll_hit2();
    auto* b = ptr<BodyPush2>(u32(q.data));
    const u32 shape = u32(h.shape);
    if (shape == 0) return kIgnore;
    const u32 inst = u32(w(p8(shape), 0x18));
    if (inst == 0) return kIgnore;
    const u32 list = u32(w(p8(inst), 0xf4));
    u32 hd = 0;
    if (list != 0) {
        for (u32 node = u32(w(p8(list), 0)); node != list; node = u32(w(p8(node), 0))) {
            const u32 v = u32(w(p8(node), 8));
            if ((v & 0xe0000000u) == 0) {
                hd = v;
                break;
            }
        }
    }
    if (hd & 0xe0000000u) return kIgnore;
    u8* e = p8(u32(g_00577518) + 8 + (hd & 0x1ff) * 12);
    if (u32(w(e, 0)) != hd) return kIgnore;
    const u32 oa = u32(w(e, 8));
    if (oa == 0) return kIgnore;
    u8* o = p8(oa);
    if (u32(w(o, 0x168)) & 0x4000) return kIgnore;
    if (u32(w(o, 0x168)) & 0x2000) return kIgnore;
    if (u32(b->skip) == oa) return kIgnore;
    if (u32(b->actor) == handle_creature2(u32(w(o, 0x1b4)))) return kIgnore;
    if (const u32 mv = u32(w(p8(u32(w(o, 0x1c0))), 0xb0)); mv != 0) {
        if (!(p8(u32(w(p8(mv), 0x6c)))[5] & 2)) return kIgnore;
    }

    // the other creature's base: its position, or its point (x / z) in its frame
    f32 qx, qy, qz, qw;
    const f32 opx = f(o, 0x130), opz = f(o, 0x138);
    if (opx == 0.0f && opz == 0.0f) {
        qx = f(o, 0x80), qy = f(o, 0x84), qz = f(o, 0x88), qw = f(o, 0x8c);
    } else {
        f32 r[4];
        for (int i = 0; i < 4; ++i) {
            f32 a = std::fmaf(opx, f32(f(o, 0x50 + 4 * i)), f32(f(o, 0x60 + 4 * i)) * 0.0f);
            a = std::fmaf(opz, f32(f(o, 0x70 + 4 * i)), a);
            a = std::fmaf(f32(f(o, 0x80 + 4 * i)), 0.0f, a);
            r[i] = a + f32(f(o, 0x80 + 4 * i));
        }
        qx = r[0], qy = r[1], qz = r[2], qw = r[3];
    }
    const f32 orad = f32(f(o, 0x120)) * 0.5f;   // (the float at 0x53a244)
    const f32 r = b->radius;
    const f32 bx = b->base.x, by = b->base.y, bz = b->base.z, bw = b->base.w;
    const engine::Vec4 a0{bx + 0.0f, r + by, bz + 0.0f, bw + 0.0f};
    const engine::Vec4 a1{bx + 0.0f, by + (f32(b->height) - r), bz + 0.0f, bw + 0.0f};
    const engine::Vec4 b0{qx + 0.0f, qy + orad, qz + 0.0f, qw + 0.0f};
    const engine::Vec4 b1{qx + 0.0f, qy + (f32(f(o, 0x124)) - orad), qz + 0.0f, qw + 0.0f};
    f32 s, t;
    engine::Vec4 on_a, on_b;
    const f32 d = engine::segment_closest_points(a0, a1, b0, b1, &s, &t, &on_a, &on_b);
    const f32 lim = orad + r;
    if (d >= lim) return kIgnore;

    const f32 ddx = f32(on_a.x) - f32(on_b.x), ddy = f32(on_a.y) - f32(on_b.y), ddz = f32(on_a.z) - f32(on_b.z);
    auto unit = [&](f32& x, f32& y, f32& z) {
        x = ddx, y = ddy, z = ddz;
        const f32 len = std::sqrt(std::fmaf(ddz, ddz, std::fmaf(ddx, ddx, ddy * ddy)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            z = ddz * inv;
            x = ddx * inv;
            y = ddy * inv;
        }
    };
    u8* me = p8(u32(b->actor));
    const u32 st = u32(w(me, 0x168));
    const f32 k = lim - d;
    if (st & 0x104c) {
        f32 nx, ny, nz;
        unit(nx, ny, nz);
        const f32 dw = f32(on_a.w) - f32(on_b.w);
        b->base.x = std::fmaf(nx, k, bx);
        b->base.w = std::fmaf(dw, k, bw);
        b->base.y = std::fmaf(ny, k, by);
        b->base.z = std::fmaf(k, nz, bz);
        return 0;
    }
    if (u32(w(o, 0x168)) & 0x104c) return kIgnore;

    f32 px = 0.0f, py = 0.0f, pz = 0.0f, pw = 0.0f;
    const u32 fl = u32(w(me, 0x16c));
    if ((st & 0x30) == 0) {
        f32 nx, ny, nz;
        unit(nx, ny, nz);
        const f32 dw = f32(on_a.w) - f32(on_b.w);
        px = k * nx, py = k * ny, pz = k * nz, pw = dw * k;
    } else if (fl & 0x400) {
        if (!(by >= qy)) {
            f32 nx, ny, nz;
            unit(nx, ny, nz);
            const f32 mx = f(me, 0x60), my = f(me, 0x64), mz = f(me, 0x68), mw = f(me, 0x6c);
            f32 a = my * ny;
            a = std::fmaf(mx, nx, a);
            a = std::fmaf(nz, mz, a);
            a = a * k;
            px = mx * a, py = my * a, pz = a * mz, pw = mw * a;
        }
    } else if ((st & 0x10) || (fl & 0x300)) {
        f32 nx, ny, nz;
        unit(nx, ny, nz);
        const f32 mx = f(me, 0x50), my = f(me, 0x54), mz = f(me, 0x58), mw = f(me, 0x5c);
        f32 a = ny * my;
        a = std::fmaf(nx, mx, a);
        a = std::fmaf(nz, mz, a);
        a = a * k;
        px = a * mx, py = a * my, pz = a * mz, pw = a * mw;
    } else if (st & 0x20) {
        const f32 m0x = f(me, 0x50), m0y = f(me, 0x54), m0z = f(me, 0x58), m0w = f(me, 0x5c);
        const f32 m1x = f(me, 0x60), m1y = f(me, 0x64), m1z = f(me, 0x68), m1w = f(me, 0x6c);
        f32 nx, ny, nz;
        unit(nx, ny, nz);
        f32 a = ny * m1y;
        a = std::fmaf(nx, m1x, a);
        a = std::fmaf(nz, m1z, a);
        const f32 a1 = a * k;
        unit(nx, ny, nz);   // (the code normalizes the same vector a second time)
        f32 c = ny * m0y;
        c = std::fmaf(nx, m0x, c);
        c = std::fmaf(nz, m0z, c);
        const f32 b2 = k * c;
        pw = std::fmaf(a1, m1w, b2 * m0w);
        px = std::fmaf(a1, m1x, b2 * m0x);
        py = std::fmaf(a1, m1y, b2 * m0y);
        pz = std::fmaf(a1, m1z, b2 * m0z);
    }
    if (static const bool wl = std::getenv("GOWC_WALLLOG") != nullptr;   // (PC test aid, b185: what pushes the hero on a wall)
        wl && (st & 0x20) && u32(g_00577968) && u32(b->actor) == u32(w(p8(u32(g_00577968)), 4))) {
        const u32 def = u32(w(p8(inst), 0x1c));
        const u32 omv = u32(w(p8(u32(w(o, 0x1c0))), 0xb0));
        std::fprintf(stderr, "[bpush] by %08x %s at %.1f %.1f %.1f hp %.1f st %08x move %08x k %.2f push %.2f %.2f %.2f%s", oa, def ? ptr<const char>(def + 8) : "-",
                     qx, qy, qz, f32(f(o, 0x170)), u32(w(o, 0x168)), omv ? u32(w(p8(u32(w(p8(omv), 0x6c))), 0xc)) : 0u, k, px, py, pz, "\n");
    }
    b->base.x = f32(b->base.x) + px;
    b->base.y = f32(b->base.y) + py;
    b->base.z = f32(b->base.z) + pz;
    b->base.w = f32(b->base.w) + pw;
    return 0;
}
}  // namespace (body_push2 is also used by io_misc2.cpp)

// @gow2 00067870  GOW1 body_push_test 0x46dd0: the creature's body (a capsule of radius +0x120 / 2 and height
// +0x124 standing on p less its up row * +0x134) against every object's bounding sphere near it (category 3,
// the report 0x709f8 pushing the base out); when one touched, p = the pushed base raised again. Returns 0x400
// when it touched.
u32 body_push2(u8* c, engine::Vec4* p) {
    BodyPush2 b{};
    b.skip = 0;
    b.actor = addr_of(c);
    const u32 fl = u32(w(c, 0x16c));
    if (fl & 4) b.skip = u32(w(c, 0x184));
    else if (fl & 8) b.skip = u32(w(c, 0x188));
    const f32 lift_h = f(c, 0x134);
    const f32 lx = lift_h * f32(f(c, 0x60)), ly = lift_h * f32(f(c, 0x64)), lz = lift_h * f32(f(c, 0x68)),
              lw = lift_h * f32(f(c, 0x6c));
    const f32 bx = f32(p->x) - lx, by = f32(p->y) - ly, bz = f32(p->z) - lz, bw = f32(p->w) - lw;
    b.base.x = bx;
    b.base.y = by;
    b.base.z = bz;
    b.base.w = bw;
    const f32 radius = f32(f(c, 0x120)) * 0.5f;   // (the float at 0x53a244)
    const f32 half_h = f32(f(c, 0x124)) * 0.5f;
    b.radius = radius;
    b.height = f(c, 0x124);
    CollQuery2& q = coll_query2();
    q._00 = 3;
    q._10[1] = u32(w(c, 4));
    q._20 = 0;
    q.report = body_push_report2;
    q.data = addr_of(&b);
    q.mask = 0;
    q.flags = 0;
    q._10[0] = 0;
    q._10[2] = 0;
    const engine::Vec4 center{std::fmaf(half_h, f32(f(c, 0x60)), bx), std::fmaf(half_h, f32(f(c, 0x64)), by),
                              std::fmaf(half_h, f32(f(c, 0x68)), bz), std::fmaf(half_h, f32(f(c, 0x6c)), bw)};
    u32 r = 0;
    if (level_touch_bounds2(half_h + radius, u32(g_006b9ce8), center) != 0) {
        r = 0x400;
        p->y = ly + f32(b.base.y);
        p->z = lz + f32(b.base.z);
        p->w = lw + f32(b.base.w);
        p->x = lx + f32(b.base.x);
    }
    return r & 0x400;
}
namespace {

// every record on the move list (+0x1c0 +0xa8) flagged 8 in its byte 4 (an empty list: yes)
bool moves_all_flag8(u8* hv) {
    u8* head = hv + 0xa8;
    u8 ok = 8;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) ok &= p8(u32(w(p8(u32(w(n, 8))), 0x6c)))[4];
    return ok != 0;
}
// the hit volumes' objects stamped with this frame (their move events run once per frame), unless the owner's +0x168
// has 0x2000
void volumes_stamp(u8* hv) {
    if (u32(w(p8(u32(w(hv, 0x30))), 0x168)) & 0x2000) return;
    const u32 head = addr_of(hv + 0xa8);
    for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) {
        u8* o = p8(w(p8(n), 8));
        const u32 now = u32(gowc::render::g_video.frame);   // (0x822664)
        if (u32(w(o, 0x50)) != now) {
            w(o, 0x50) = now;
            move_events2(o);
        }
    }
}
// the body's (+0x44 +0x5c) or any volume object's (+0x2b0) flags & bits
u32 volumes_flags(u8* hv, u32 bits) {
    const u32 head = addr_of(hv + 0xa8);
    u32 r = u32(w(p8(w(hv, 0x44)), 0x5c)) & bits;
    for (u32 n = w(hv, 0xa8); n != head; n = w(p8(n), 0)) r |= u32(w(p8(w(p8(n), 8)), 0x2b0)) & bits;
    return r;
}
}  // namespace

// @gow2 000a0b14  (GOW1 creature_pick_landing 0x85d88) the landing by the speed it hits the ground at (`v`.y): the
// set's move events run first (unless dying); a move with flag 0x8000000 knocks it down (0x9f8c0) instead. Flags
// cleared (+0x364 0x2278, +0x368 0x10020d, +0x16c 0x1000001), +0x340 = 1; then the move (+0x3b0 +0xd2, +0xd8 0,
// standing state 1): 0x69 after +0x364 0x200; 0xb faster than the template's +0x3c * 16; from -112 up the plain
// stand (0x9fa78) unless climbing (+0x168 0x1000) with +0x37c 0 (0x6a); below it 0xc with +0x37c up to 0.8, else
// 0xa for a non-player, the plain stand for the player
void creature_pick_landing2(u8* c, engine::Vec4 v) {
    const f32 vy = v.y;
    u8* hv = p8(w(c, 0x1c0));
    const u32 st364 = w(c, 0x364);
    const u32 fl168 = w(c, 0x168);
    u8* head = hv + 0xa8;
    if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) {
        const u32 frame = u32(render::g_video.frame);   // (0x822664)
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
            u8* m = p8(w(n, 8));
            if (u32(w(m, 0x50)) != frame) {
                w(m, 0x50) = frame;
                move_events2(m);
            }
        }
    }
    u32 knock = u32(w(p8(w(hv, 0x44)), 0x5c)) & 0x08000000u;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) knock |= u32(w(p8(w(n, 8)), 0x2b0)) & 0x08000000u;
    if (knock) {
        creature_knock_down2(c);
        return;
    }
    f(c, 0x340) = 1.0f;
    w(c, 0x364) = u32(w(c, 0x364)) & 0xffffdd87u;
    w(c, 0x368) = u32(w(c, 0x368)) & ~0x208u;
    w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x01000000u;
    w(c, 0x368) = u32(w(c, 0x368)) & ~1u;
    w(c, 0x16c) = u32(w(c, 0x16c)) & ~1u;
    w(c, 0x368) = u32(w(c, 0x368)) & 0xffeffffbu;
    const f32 hard = f(p8(w(c, 0x3ac)), 0x3c);
    u16 code;
    if (st364 & 0x200) {
        code = 0x69;
    } else if (-(hard * 16.0f) > vy) {
        code = 0xb;
    } else if (vy >= -112.0f) {
        if (!((fl168 & 0x1000) && f32(f(c, 0x37c)) == 0.0f)) {
            creature_stand2(c);
            return;
        }
        code = 0x6a;
    } else {
        const f32 k = f(c, 0x37c);
        if (k < 0.8f || k == 0.8f) code = 0xc;
        else if (!(u32(w(c, 0x16c)) & 0x200000)) code = 0xa;
        else {
            creature_stand2(c);
            return;
        }
    }
    w(c, 0x2d8) = 0u;
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 1u;
    u8* anim = p8(w(c, 0x3b0));
    w(anim, 0xd8) = 0u;
    at<be<u16>>(anim, 0xd2) = code;
}

// @gow2 000a3d90  (GOW1 creature_update_ground 0x8aab8) the ground under a standing creature (+0x168 bit 0; otherwise
// +0x16c bits 1 and 7 just clear): ground surface flag 4 starts the clinging state (+0x16c 0x80 | 2, bits 4..10 and 12
// cleared, through the plain stand 0x9fa78, the timers +0x33c / +0x348 / +0x34c zeroed) and losing it ends it (bits 1
// and 7 cleared, the stand, +0x33c 0); flag 0x10000000 sets +0x16c bit 1, else it clears. While clinging the hit
// volumes' objects run their move events for this frame and, unless the body or a volume object is flagged 0x08000000
// or the set's +0xb0 is on with its owner's +0x170 at or below 0, the hit volumes are cleared (GOW1 stops the combat
// clip there).
void creature_update_ground2(u8* c) {
    if (!(u32(w(c, 0x168)) & 1)) {
        w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x82u;
        return;
    }
    const u32 m = surface_flags2(u32(w(c, 0x254)));
    u32 fl = w(c, 0x16c);
    if (fl & 0x80) {
        if (!(m & 4)) {
            w(c, 0x16c) = fl & ~0x82u;
            creature_stand2(c);
            w(c, 0x33c) = 0;
            fl = w(c, 0x16c);
        }
    } else if (m & 4) {
        w(c, 0x16c) = (fl & 0xffffe80fu) | 0x82u;
        creature_stand2(c);
        w(c, 0x33c) = 0;
        w(c, 0x348) = 0;
        w(c, 0x34c) = 0;
        fl = w(c, 0x16c);
    }
    fl = (m & 0x10000000u) ? (fl | 2u) : (fl & ~2u);
    w(c, 0x16c) = fl;
    if (!(fl & 0x80)) return;
    u8* hv = p8(u32(w(c, 0x1c0)));
    volumes_stamp(hv);
    if (volumes_flags(hv, 0x08000000u) != 0) return;
    hv = p8(u32(w(c, 0x1c0)));
    if (u32(w(hv, 0xb0)) != 0 && f32(f(p8(u32(w(hv, 0x30))), 0x170)) <= 0.0f) return;   // (the 0 at 0x53ab10)
    hit_volumes_clear2(hv);
}

// @gow2 00067764  (GOW1 body_report_mark) the step segment's contact report: a surface with flag 0x40 is passed
// through (0xb) and marks g_00577500; any other contact (or none without a material) stops the segment (0)
s32 step_report2() {
    const u32 mat = coll_hit2().material;
    s32 r = 0;
    if (mat != 0 && (surface_flags2(mat) & 0x40)) {
        // (PC test aid GOWC_HITLOG, b190: who marks the 0x577500 kill, and where)
        if (static const bool hl = std::getenv("GOWC_HITLOG") != nullptr; hl && !u32(g_00577500)) {
            const CollHit2& kh = coll_hit2();
            const u32 own = u32(kh.shape) ? u32(*ptr<be<u32>>(u32(kh.shape) + 0x18)) : 0u;
            const u32 od = own ? u32(*ptr<be<u32>>(own + 0x1c)) : 0u;
            std::fprintf(stderr, "[hit] kill surface mat %08x flags %08x at %.1f %.1f %.1f own %08x %s\n", mat,
                         surface_flags2(mat), f32(kh.point.x), f32(kh.point.y), f32(kh.point.z), own,
                         od ? ptr<const char>(od + 8) : "-");
        }
        g_00577500 = 1;
        r = 0xb;
    }
    return r & 0xb;
}

// @gow2 000b1340  (GOW1 plunge_report) the plunge path's contact report: ground (a material whose flags
// & 0x2000002 are 2) stops the segment; anything else marks the path blocked (0x577bb4) and is passed through (0xb)
s32 plunge_report2() {
    const u32 mat = coll_hit2().material;
    if (mat != 0 && (surface_flags2(mat) & 0x2000002u) == 2u) return 0;
    g_00577bb4 = 1;
    return 0xb;
}

// @gow2 000b24f8  (GOW1 creature_plunge_path 0x981d8) the fall from p over the times t1 and t2 under half the
// gravity (0x5434a4 * -16): ground on the segment between the two points (or, missing that, from p to the first, its
// result unused) is a plunge. Something else in the way sets +0x368 bit 9 and gives 0
u32 creature_plunge_path2(f32 t1, f32 t2, u8* c, engine::Vec4 p) {
    const f32 g = (f32(g_005434a4) * -16.0f) * 0.5f;
    const f32 s1 = t1 * t1, s2 = t2 * t2;
    const f32 z1 = s1 * 0.0f, z2 = s2 * 0.0f;   // the path's x / z / w acceleration is 0
    const engine::Vec4 v = vec_at(c + 0xe0);
    CollQuery2& q = coll_query2();
    q._00 = 0xfe14e008u;
    q.report = plunge_report2;
    q.flags = 2;
    q._10[1] = u32(w(c, 4));
    q._20 = 0;
    g_00577bb4 = 0;
    q.mask = 0;
    q._10[0] = 0;
    q._10[2] = 0;
    q.data = 0;
    const engine::Vec4 a{std::fmaf(t1, v.x, p.x) + z1, std::fmaf(g, s1, std::fmaf(t1, v.y, p.y)),
                         std::fmaf(t1, v.z, p.z) + z1, std::fmaf(t1, v.w, p.w) + z1};
    const engine::Vec4 b{std::fmaf(t2, v.x, p.x) + z2, std::fmaf(g, s2, std::fmaf(t2, v.y, p.y)),
                         std::fmaf(t2, v.z, p.z) + z2, std::fmaf(t2, v.w, p.w) + z2};
    const s32 r = s32(level_hit_segment2(u32(g_006b9ce8), a, b));
    if (r == 0 && !u32(g_00577bb4)) level_hit_segment2(u32(g_006b9ce8), p, a);   // its result is not used
    if (u32(g_00577bb4)) {
        w(c, 0x368) = u32(w(c, 0x368)) | 0x200u;
        return 0;
    }
    return r != 0;
}

// @gow2 000b2724  (GOW1 creature_plunge_check 0x9854c) a landing that may be a plunge: already plunging (+0x364
// 0x2000) goes on; else not when blocked (+0x368 bit 9) or while any of the hit volumes' (+0x1c0 ring +0xa8) moves
// lacks flag 8; a fall of more than 80 (+0x2d8) while dropping faster than 16 x the template's +0x78 (velocity y,
// +0xe4) plunges when the path (0.2 / 0.35) finds ground
s32 creature_plunge_check2(f32 rate, u8* c, engine::Vec4 p) {
    if (!(u32(w(c, 0x364)) & 0x2000)) {
        if (u32(w(c, 0x368)) & 0x200) return 0;
        const u32 head = u32(w(c, 0x1c0)) + 0xa8;
        u32 n = u32(*ptr<be<u32>>(head));
        if (n != head) {
            u32 b = 8;
            for (; n != head; n = u32(*ptr<be<u32>>(n))) {
                const u32 o = u32(*ptr<be<u32>>(n + 8));
                b &= ptr<u8>(u32(*ptr<be<u32>>(o + 0x6c)))[4];
            }
            if (b == 0) return 0;
        }
        if (!(f32(f(c, 0x2d8)) > 80.0f)) return 0;
        if (!(f32(f(c, 0xe4)) < f32(f(p8(u32(w(c, 0x3ac))), 0x78)) * -16.0f)) return 0;
        if (creature_plunge_path2(0.2f, 0.35f, c, p) == 0) return 0;
    }
    creature_plunge2(rate, c);
    return 1;
}

// @gow2 000b22e8  (GOW1 creature_jump_collide 0x97fc8, with GOW2's fields) the jump's collisions (+0x168 0x380):
// the feet against the ground (mask 0x08020000); a hit above the ground's reach (+0x250 less (1 - the template's
// +0x2c) * +0x124 - +0x134) stands it (0x9fa78), else one below where it started keeps the height and the y speed.
// Then the head against a ceiling (no snap): a hit while falling (+0x168 0x80), or rising (0x100) with +0x36c
// 0x10, starts the fall (0xb1498)
engine::Vec4* creature_jump_collide2(engine::Vec4* out, u8* c, engine::Vec4 p) {
    if (u32(w(c, 0x168)) & 0x380) {
        be<f32> dot;
        const f32 y0 = p.y;
        const f32 vy0 = f(c, 0xe4);
        if (creature_ground_probe2(c, &p, vec_at(c + 0x110), 0x08020000u, &dot) != 0) {
            const f32 reach = std::fmaf(1.0f - f32(f(p8(w(c, 0x3ac)), 0x2c)), f32(f(c, 0x124)), -f32(f(c, 0x134)));
            if (f32(f(c, 0x250)) - reach < f32(p.y)) {
                creature_stand2(c);
            } else if (!(y0 <= f32(p.y))) {
                p.y = y0;
                f(c, 0xe4) = vy0;
            }
        }
        if (creature_ceiling_probe2(c, &p, vec_at(c + 0x110), 0, 0x08020000u, &dot) != 0) {
            const u32 st = w(c, 0x168);
            if ((st & 0x80) || ((u32(w(c, 0x36c)) & 0x10) && (st & 0x100))) creature_fall_move2(c);
        }
    }
    *out = p;
    return out;
}

// @gow2 000a5880  (GOW1 creature_slide_move 0x8fbd0, with GOW2's fields) the move while sliding (+0x168 0x40): the
// feet against the ground (mask 0x08020000); a hit below where it started keeps the height and the velocity, else
// (not while +0x16c has 0x800) it lands: +0x368 bit 4 off and 0x20 on; ground no flatter than 0.5 (0x5434b0) or a
// material with flag 0x20 (unless +0x234 is above 0.95) knocks it down, else it keeps its x / z speed, takes the
// template's +0x90 into +0x338 (+0x348 0) when +0x168 has 0x104c, and stands (0x9fa78). Then the head against a
// ceiling (no snap)
engine::Vec4* creature_slide_move2(engine::Vec4* out, u8* c, engine::Vec4 p) {
    const f32 vx = f(c, 0xe0), vy = f(c, 0xe4), vz = f(c, 0xe8), vw = f(c, 0xec);
    const f32 y0 = p.y;
    be<f32> dot;
    if (creature_ground_probe2(c, &p, vec_at(c + 0x110), 0x08020000u, &dot) != 0) {
        if (f32(p.y) < y0) {
            p.y = y0;
            f(c, 0xe0) = vx;
            f(c, 0xec) = vw;
            f(c, 0xe4) = vy;
            f(c, 0xe8) = vz;
        } else if (!(u32(w(c, 0x16c)) & 0x800)) {
            w(c, 0x368) = (u32(w(c, 0x368)) & ~0x10u) | 0x20u;
            u32 steep = u32(w(p8(u32(w(c, 0x254)) + u32(g_00576838)), 0)) & 0x20u;
            if (steep && !(f32(f(c, 0x234)) <= 0.95f)) steep = 0;   // (0x53abac)
            if (!(f32(dot) <= f32(g_005434b0)) && !steep) {
                f(c, 0xe0) = vx;
                f(c, 0xe8) = vz;
                if (u32(w(c, 0x168)) & 0x104c) {
                    f(c, 0x338) = f(p8(w(c, 0x3ac)), 0x90);
                    w(c, 0x348) = 0u;
                }
                creature_stand2(c);
            } else {
                creature_knock_down2(c);
            }
        }
    }
    creature_ceiling_probe2(c, &p, vec_at(c + 0x110), 0, 0x08020000u, &dot);
    *out = p;
    return out;
}

// @gow2 000a3fd0  (GOW1 creature_cling 0x8ac40) the move while clinging to a wall (+0x16c 0x80 / 2 with motion 1).
// The feet test 0x6a268 holds the body against the wall; its contact bits (bit 0 the wall in front, 1..2 right,
// 3..4 left) go to 0x577b0c. With +0x16c 0x80 the sideways lean +0x2d0 drifts by 1.6 * rate towards the free side,
// +0x348 eases at 1.2 * rate to -1 / 0 / 1 (-0.5 / 0 / 0.5 with the wall in front), the timer +0x33c advances 2 * rate
// and +0x34c becomes the sway (sin t + sin 2.7 (t + 2)) * |sin 2.7 (t + 2)| * 0.15, less under the template's +0x1bc
// (+0x3ac). Then it stands (0x9fa78) on flat ground without surface flag 0x20, else is knocked down. Losing the wall:
// it lands (0x99e68, 2) and, from 1.6 over the point height (+0x134) along the up row, a segment 16 long towards
// the old wall looks for its far face: the creature goes half its depth (+0x128) off it (when reachable), faces
// along it (+0x368 0x1000: the face looks along row 0), the settle 0.1 / 1.15 / 0.1 / 1.1 (+0x148..), +0x16c
// 0x180000, and on a ledge (0x6d688) the hit volumes run their move events and the wall move starts (0xae054).
// Checked against the asm.
void creature_cling2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p) {
    be<f32> ground;
    u8* m = c + 0x50;
    const u32 hit = creature_feet_test2(c, &p, vec_at(c + 0x110), &ground);
    if (hit != 0) {
        g_00577b0c = hit;
        if (u32(w(c, 0x16c)) & 0x80) {
            f32 lean;
            if (hit & 1) {
                f(c, 0x2d0) = 0.0f;
                if (!(hit & 6)) lean = -0.5f;
                else lean = (hit & 0x18) ? 0.0f : 0.5f;
            } else if (hit & 6) {
                if (hit & 0x18) {
                    f(c, 0x2d0) = 0.0f;
                    lean = 0.0f;
                } else {
                    f(c, 0x2d0) = std::fmaf(rate, -1.6f, f32(f(c, 0x2d0)));
                    lean = 1.0f;
                }
            } else {
                f(c, 0x2d0) = std::fmaf(rate, 1.6f, f32(f(c, 0x2d0)));
                lean = -1.0f;
            }
            const f32 r12 = rate * 1.2f;
            f(c, 0x348) = engine::ease_speed(lean, f(c, 0x348), r12, r12, 0.0f);
            f(c, 0x33c) = (rate + rate) + f32(f(c, 0x33c));
            const f32 s1 = math::sin_cos(f(c, 0x33c), 0);
            const f32 s2 = math::sin_cos((f32(f(c, 0x33c)) + 2.0f) * 2.7f, 0);
            const f32 top = f(p8(w(c, 0x3ac)), 0x1bc);
            const f32 k = (top - f32(f(c, 0x2d4))) / top;
            f32 amp;
            if (k <= 0.0f) amp = 0.0f * 0.15f;
            else if (k < 1.0f) amp = k * 0.15f;
            else amp = 0.15f;
            f(c, 0x34c) = amp * ((s1 + s2) * std::fabs(s2));
        }
        if (f32(ground) > f32(g_005434b0) && !(surface_flags2(w(c, 0x254)) & 0x20)) creature_stand2(c);
        else creature_knock_down2(c);
        *out = p;
        return;
    }
    creature_land2(c, rate, 2);
    const u32 last = g_00577b0c;
    f32 dx, dz, dw;
    if (last & 0x12) {
        dx = -f32(f(m, 0x20));
        dz = -f32(f(m, 0x28));
        dw = -f32(f(m, 0x2c));
    } else {
        dw = f(m, 0x2c);
        dz = f(m, 0x28);
        dx = f(m, 0x20);
    }
    if (last & 6) {
        dx = dx + f32(f(m, 0));
        dz = dz + f32(f(m, 8));
        dw = dw + f32(f(m, 0xc));
    }
    if (last & 0x18) {
        dx = dx - f32(f(m, 0));
        dz = dz - f32(f(m, 8));
        dw = dw - f32(f(m, 0xc));
    }
    f32 ux = dx, uz = dz, uy16 = 0.0f;
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        uy16 = (inv * 0.0f) * 16.0f;
        ux = dx * inv;
        uz = dz * inv;
    }
    const f32 h = f32(f(c, 0x134)) + 1.6f;
    u8* at = c + 0x110;
    const f32 h4 = h * f32(f(m, 0x10)), h5 = h * f32(f(m, 0x14)), h6 = h * f32(f(m, 0x18)), h7 = h * f32(f(m, 0x1c));
    const engine::Vec4 from{f32(f(at, 0)) - h4, f32(f(at, 4)) - h5, f32(f(at, 8)) - h6, f32(f(at, 0xc)) - h7};
    const engine::Vec4 to{std::fmaf(ux, 16.0f, from.x), f32(from.y) + uy16, std::fmaf(uz, 16.0f, from.z),
                          std::fmaf(dw, 16.0f, from.w)};   // w goes un-normalized
    CollQuery2& q = coll_query2();
    q._20 = 0;
    q._00 = 0xfe14e008u;
    q.mask = u32(w(c, 0x278)) | 0x49030042u;
    q.flags = 2;
    q._10[1] = w(c, 4);
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q.data = 0;
    if (level_hit_segment2(u32(g_006b9ce8), from, to) == 0) {
        *out = p;
        return;
    }
    if (u32(w(c, 0x16c)) & 0x200000u) creature_size_set2(c);
    const CollHit2& hh = coll_hit2();
    const f32 depth = f(c, 0x128);
    const f32 nx = hh.normal.x, ny = hh.normal.y, nz = hh.normal.z;
    const f32 y = f32(f(at, 4)) - f32(f(c, 0x124));
    const f32 z = std::fmaf(depth * nz, 0.5f, hh.point.z);
    const f32 x = std::fmaf(depth * nx, 0.5f, hh.point.x);
    const f32 ww = std::fmaf(depth * f32(hh.normal.w), 0.5f, hh.point.w);
    // the same query again (not set up anew), from p to the spot off the far face
    if (level_hit_segment2(u32(g_006b9ce8), p, engine::Vec4{x, y, z, ww}) != 0) {
        *out = p;
        return;
    }
    p = engine::Vec4{x, y, z, ww};
    set_vec(at, p);
    const f32 side = std::fmaf(nz, f32(f(m, 8)), std::fmaf(nx, f32(f(m, 0)), ny * f32(f(m, 4))));
    w(c, 0x368) = side > 0.0f ? (u32(w(c, 0x368)) | 0x1000u) : (u32(w(c, 0x368)) & ~0x1000u);
    {
        // the forward row: the face's normal across the ground
        f32 fx = nx, fy = 0.0f, fz = nz;
        const f32 l = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, 0.0f)));
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            fz = nz * inv;
            fx = nx * inv;
            fy = inv * 0.0f;
        }
        set_vec(m + 0x20, engine::Vec4{fx, fy, fz, 0.0f});
    }
    {
        // the up row: (forward x (0, 1, 0)) x forward, each normalized, stored y, x, z as the PS3 does
        const f32 fx = f(m, 0x20), fz = f(m, 0x28), fy = f(m, 0x24);
        const f32 ax = std::fmaf(fz, 0.0f, -(fx * 0.0f));
        const f32 ay = fy * 0.0f - fz;
        const f32 az = fx - fy * 0.0f;
        f32 sx = ax, sy = ay, sz = az;
        const f32 l = std::sqrt(std::fmaf(az, az, std::fmaf(ay, ay, ax * ax)));
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            sz = az * inv;
            sy = ay * inv;
            sx = ax * inv;
        }
        const f32 ux2 = std::fmaf(sz, fx, -(sy * fz));
        const f32 uy2 = std::fmaf(sx, fz, -(sz * fy));
        const f32 uz2 = std::fmaf(sy, fy, -(sx * fx));
        f32 vx = ux2, vy = uy2, vz = uz2;
        const f32 l2 = std::sqrt(std::fmaf(uz2, uz2, std::fmaf(uy2, uy2, ux2 * ux2)));
        if (l2 != 0.0f) {
            const f32 inv = 1.0f / l2;
            vz = uz2 * inv;
            vy = uy2 * inv;
            vx = ux2 * inv;
        }
        set_vec(m + 0x10, engine::Vec4{vy, vx, vz, 0.0f});
    }
    {
        // the right row: up x forward
        const f32 fz = f(m, 0x28), ux1 = f(m, 0x10), fy = f(m, 0x24), fx = f(m, 0x20), uz1 = f(m, 0x18), uy1 = f(m, 0x14);
        const f32 yy = std::fmaf(fx, uz1, -(fz * ux1));
        const f32 xx = std::fmaf(fz, uy1, -(fy * uz1));
        const f32 zz = std::fmaf(fy, ux1, -(fx * uy1));
        f32 ox = xx, oy = yy, oz = zz;
        const f32 l = std::sqrt(std::fmaf(zz, zz, std::fmaf(xx, xx, yy * yy)));
        if (l != 0.0f) {
            const f32 inv = 1.0f / l;
            oz = zz * inv;
            ox = xx * inv;
            oy = yy * inv;
        }
        set_vec(m, engine::Vec4{ox, oy, oz, 0.0f});
    }
    f(c, 0x154) = 1.1f;
    f(c, 0x150) = 0.1f;
    w(c, 0x158) = 0;
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
    f(c, 0x14c) = 1.15f;
    f(c, 0x148) = 0.1f;
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
    f(c, 0x340) = 0.0f;
    f(c, 0x344) = 0.0f;
    f(c, 0xe0) = 0.0f;
    f(c, 0xe8) = 0.0f;
    if (creature_cling_test2(c, &p, vec_at(at)) & 1) {
        u8* hv = p8(w(c, 0x1c0));
        volumes_stamp(hv);
        if (volumes_flags(hv, 0x08000000u) == 0 &&
            (u32(w(hv, 0xb0)) == 0 || !(f32(f(p8(w(hv, 0x30)), 0x170)) <= 0.0f)))
            hit_volumes_clear2(hv);
        creature_wall_start2(c);
    }
    *out = p;
}

// @gow2 000a0dec  (GOW1 creature_step 0x85e58) one step of the body to `p` against the world, up to three passes: a
// segment from the old point +0x110 that hits puts p 0.05 off the contact and tries again. The query category is
// 0xfe14e008 with the mask (+0x278 & 0x4300000) | 0x2030002 and: 0x20000 when not on a wall without +0x364 0x78 /
// 0x80, 0x40000000 off a wall (or with 0x80), 0x08000000 unless the player's moves are not all flagged 8 and no hit
// volume is flagged 0x08000000, 0x20000000 with a volume flagged 0x600000.
// `woken` (the player only): not in the air, or no +0x364 bit 7. The ground snap 0x67870 runs first unless +0x364 bit
// 17; the body test 0x695e0 sets +0x364 bit 1 when it touched (0x32) and, landing from a stop on its first touch, starts
// the 0.1 / 1.11111 blend (+0x150..). Then by the motion: jumping (0x380) 0xb22e8; held (+0x16c 0x80 / 2) on the ground
// 0xa3fd0; sliding (0x40) 0xa5880; on a wall (0x20) 0xae434; rising: the ceiling probe (a ceiling head-on under -0.5
// stops the rise: +0x348 0 in the air, velocity y 0, the volumes cleared unless on the ceiling or flagged, settle; on
// the ceiling without one it lands), then 0x6c904 may lift p; falling: the ground probe, which in the air keeps the
// height when p went down (+0x368 bit 5 else) and on a wall / hanging blends 0.15 / 1.176; ground flatter than 0.5
// that is not a steep slide surface (flag 0x20 unless +0x234 over 0.95) lands it (the player in the air: +0x338 from
// its template +0x90, +0x348 0, 0xa0b14 with the old velocity; else stand), otherwise 0x9f8c0. No ground and nothing
// hit off the ground / wall / jump / 0x1000: +0x368 bit 0 on the ground, then the plunge check (+0x36c bit 6, not held
// 0x8000) or it lands (how from +0x364 bit 9 and +0x368 bit 2). After: +0x36c bit 1 updates the ground (0xa3d90); on
// a surface with flag 0x80 the player is stopped on the spot (stance 0x81, +0x16c bit 23).
engine::Vec4* creature_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p) {
    using engine::Vec4;
    const u32 qbase = (u32(w(c, 0x278)) & 0x4300000u) | 0x2030002u;
    s32 woken = 0;
    if (u32(w(c, 0x16c)) & 0x200000) woken = !(u32(w(c, 0x168)) & 0x104c) ? 1 : ((u32(w(c, 0x364)) & 0x80) == 0);
    const u32 st0 = w(c, 0x364);
    if ((u32(w(c, 0x16c)) & 0x800) && (u32(w(c, 0x168)) & 1))
        w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x40;
    const u32 f364 = w(c, 0x364);
    u32 mask;
    if (!(f364 & 0x78) && !(f364 & 0x80)) {
        mask = (u32(w(c, 0x168)) & 0x20) ? 0u : 0x20000u;
        if (!(u32(w(c, 0x168)) & 0x20)) mask |= 0x40000000u;
    } else if (f364 & 0x80) {
        mask = 0x40000000u;
    } else {
        mask = (u32(w(c, 0x168)) & 0x20) ? 0u : 0x40000000u;
    }
    {
        u8* hv = p8(u32(w(c, 0x1c0)));
        bool flag8 = true;
        if ((u32(w(c, 0x16c)) & 0x200000) && !moves_all_flag8(hv)) {
            volumes_stamp(hv);
            flag8 = volumes_flags(hv, 0x08000000u) != 0;
        }
        if (flag8) mask |= 0x08000000u;
        hv = p8(u32(w(c, 0x1c0)));
        volumes_stamp(hv);
        if (volumes_flags(hv, 0x600000u) != 0) mask |= 0x20000000u;
    }
    const u32 ride = u32(w(c, 0x36c)) & 0x80000;
    const u32 qmask = mask | qbase;
    u32 snapped = 0;
    // (PC test aid GOWC_WALLLOG, b185: the hero's step on a wall, stage by stage)
    static const bool wl = std::getenv("GOWC_WALLLOG") != nullptr;
    const bool slog = wl && u32(g_00577968) && addr_of(c) == u32(w(p8(u32(g_00577968)), 4)) && (u32(w(c, 0x168)) & 0x20);
    if (slog) std::fprintf(stderr, "[step] in %.2f %.2f %.2f old %.2f %.2f %.2f mask %08x\n", f32(p.x), f32(p.y), f32(p.z),
                           f32(f(c, 0x110)), f32(f(c, 0x114)), f32(f(c, 0x118)), mask | qbase);
    if (!(st0 & 0x20000)) snapped = body_push2(c, &p);
    if (slog) std::fprintf(stderr, "[step] push %x %.2f %.2f %.2f\n", snapped, f32(p.x), f32(p.y), f32(p.z));
    auto query = [&]() {
        CollQuery2& q = coll_query2();
        q._00 = 0xfe14e008u;
        q.flags = 2;
        q._10[1] = u32(w(c, 4));
        q._20 = 0;
        q.mask = qmask;
        q.report = step_report2;
        q._10[0] = 0;
        q._10[2] = 0;
        q.data = 0;
    };
    auto push_off = [&]() {
        const CollHit2& h = coll_hit2();
        p.y = std::fmaf(f32(h.normal.y), 0.05f, f32(h.point.y));
        p.z = std::fmaf(f32(h.normal.z), 0.05f, f32(h.point.z));
        p.w = std::fmaf(f32(h.normal.w), 0.05f, f32(h.point.w));
        p.x = std::fmaf(f32(h.normal.x), 0.05f, f32(h.point.x));
    };
    for (s32 i = 0;; ++i) {
        const u32 touch = creature_body_test2(c, &p, mask, woken) | snapped;
        if (slog) std::fprintf(stderr, "[step] %d body %x %.2f %.2f %.2f\n", i, touch, f32(p.x), f32(p.y), f32(p.z));
        snapped = 0;
        u32 fl = w(c, 0x364);
        const u32 held4000 = fl & 0x4000;
        if (touch != 0) {
            if (!(u32(w(c, 0x168)) & 0x30) && !(fl & 2) && held4000 == 0 && f32(f(c, 0x150)) == 1.0f) {
                f(c, 0x150) = 0.1f;
                f(c, 0x154) = 1.11111f;
                w(c, 0x158) = 0;
                w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
                fl = w(c, 0x364);
            }
        }
        w(c, 0x364) = (touch & 0x32) ? (fl | 2u) : (fl & ~2u);
        const u32 st = w(c, 0x168);
        bool airborne = false;
        Vec4 r;
        if (st & 0x380) {
            creature_jump_collide2(&r, c, p);
            p = r;
        } else if (((u32(w(c, 0x16c)) & 0x80) || (u32(w(c, 0x16c)) & 2)) && (st & 1)) {
            creature_cling2(rate, &r, c, p);
            p = r;
        } else if (st & 0x40) {
            creature_slide_move2(&r, c, p);
            p = r;
        } else if (st & 0x20) {
            creature_wall_drop_step2(&r, c, p, s32(ride));
            p = r;
            if (slog) std::fprintf(stderr, "[step] %d wall %.2f %.2f %.2f\n", i, f32(p.x), f32(p.y), f32(p.z));
        } else if (!(f32(f(c, 0xe4)) <= 0.0f)) {
            // rising: the head against a ceiling
            be<f32> dot;
            const u32 hit = creature_ceiling_probe2(c, &p, vec_at(c + 0x110), ride, mask, &dot);
            if (held4000 == 0) {
                if (hit != 0 && ride != 0 && u32(w(c, 0x254)) != 0) {
                    if (-f32(g_005434b0) > f32(dot)) {
                        if (u32(w(c, 0x168)) & 0x104c) f(c, 0x348) = 0.0f;
                        f(c, 0xe4) = 0.0f;
                        if (!(u32(w(c, 0x168)) & 0x800)) {
                            u8* hv = p8(u32(w(c, 0x1c0)));
                            volumes_stamp(hv);
                            if (volumes_flags(hv, 0x08000000u) == 0) {
                                u8* h2 = p8(u32(w(c, 0x1c0)));
                                if (u32(w(h2, 0xb0)) == 0 || !(f32(f(p8(u32(w(h2, 0x30))), 0x170)) <= 0.0f))
                                    hit_volumes_clear2(h2);
                            }
                        }
                        creature_settle2(c);
                    }
                } else if (u32(w(c, 0x168)) & 0x800) {
                    creature_land2(c, rate, 0);
                }
            }
            const f32 y0 = p.y;
            if (creature_step_up2(c, &p, vec_at(c + 0x110), mask) != 0 && f32(p.y) < y0) p.y = y0;
        } else {
            // falling: the feet on the ground
            const Vec4 v = vec_at(c + 0xe0);
            const f32 y0 = p.y;
            be<f32> dot;
            if (creature_ground_probe2(c, &p, vec_at(c + 0x110), mask, &dot) == 0) {
                airborne = true;
            } else {
                bool land = true;
                const u32 s2 = w(c, 0x168);
                if (s2 & 0x104c) {
                    if (f32(p.y) < y0) {
                        p.y = y0;
                        set_vec(c + 0xe0, v);
                        land = false;
                    } else {
                        w(c, 0x368) = (u32(w(c, 0x368)) & ~0x10u) | 0x20u;
                    }
                } else if (s2 & 0x30) {
                    f(c, 0x148) = 0.15f;
                    f(c, 0x14c) = 1.176f;
                    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
                }
                if (land) {
                    u32 slide = surface_flags2(u32(w(c, 0x254))) & 0x20;
                    if (slide && f32(f(c, 0x234)) > 0.95f) slide = 0;
                    if (f32(dot) > f32(g_005434b0) && slide == 0) {
                        f(c, 0xe8) = v.z;
                        f(c, 0xe0) = v.x;
                        if (!(u32(w(c, 0x168)) & 0x104c)) {
                            creature_stand2(c);
                        } else {
                            f(c, 0x338) = f(p8(u32(w(c, 0x3ac))), 0x90);
                            w(c, 0x348) = 0;
                            creature_pick_landing2(c, v);
                        }
                    } else {
                        creature_knock_down2(c);
                    }
                }
            }
        }
        query();
        if (level_hit_segment2(u32(g_006b9ce8), vec_at(c + 0x110), p) != 0) {
            if (slog) {
                const CollHit2& h = coll_hit2();
                std::fprintf(stderr, "[step] %d seg hit %.2f %.2f %.2f n %.2f %.2f %.2f sf %08x\n", i, f32(h.point.x), f32(h.point.y),
                             f32(h.point.z), f32(h.normal.x), f32(h.normal.y), f32(h.normal.z), surface_flags2(u32(h.material)));
            }
            push_off();
            if (i == 2) break;
            continue;
        }
        if (airborne) {
            const u32 s3 = w(c, 0x168);
            if (!(s3 & 0x30) && !(s3 & 0x380) && !(s3 & 0x1000)) {
                if (s3 & 1) w(c, 0x368) = u32(w(c, 0x368)) | 1u;
                bool plunged = false;
                if ((u32(w(c, 0x36c)) & 0x40) && !(u32(w(c, 0x16c)) & 0x8000)) plunged = creature_plunge_check2(rate, c, p) != 0;
                if (!plunged) {
                    const u32 how = (((u32(w(c, 0x364)) >> 9) & 1) << 2) | (((u32(w(c, 0x368)) ^ 4u) >> 2) & 1);
                    creature_land2(c, rate, how & 5);
                }
            }
        }
        break;
    }
    if (u32(w(c, 0x36c)) & 2) creature_update_ground2(c);
    if ((u32(w(c, 0x168)) & 1) && (surface_flags2(u32(w(c, 0x254))) & 0x80)) {
        hit_volumes_clear2(p8(u32(w(c, 0x1c0))));
        f(c, 0x340) = 1.0f;
        w(c, 0x364) = u32(w(c, 0x364)) & 0xffffdd87u;
        w(c, 0x368) = u32(w(c, 0x368)) & ~0x208u;
        w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x01000000u;
        w(c, 0x368) = u32(w(c, 0x368)) & ~1u;
        w(c, 0x16c) = u32(w(c, 0x16c)) & ~1u;
        w(c, 0x368) = u32(w(c, 0x368)) & ~4u;
        creature_moves_none2(c);
        set_vec(c + 0x2d0, Vec4{0.0f, 0.0f, 0.0f, 0.0f});
        set_vec(c + 0xe0, Vec4{0.0f, 0.0f, 0.0f, 0.0f});
        u8* anim = p8(u32(w(c, 0x3b0)));
        f(anim, 0xd8) = 0.0f;
        at<be<u16>>(anim, 0xd2) = 0x81;
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x800000u;
    }
    *out = p;
    return out;
}

namespace {
// the moves on the hit volume set's list (+0xa8) have their events run once this frame (a creature in state 0x2000:
// not); then the set's own record (+0x44 +0x5c) and the moves' +0x2b0 words, or-ed and masked by `bits`
u32 moves_events_bits(u8* hv, u32 bits) {
    u8* head = hv + 0xa8;
    if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) {
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
            u8* rec = p8(w(n, 8));
            const u32 frame = u32(render::g_video.frame);
            if (u32(w(rec, 0x50)) != frame) {
                w(rec, 0x50) = frame;
                move_events2(rec);
            }
        }
    }
    u32 r = u32(w(p8(w(hv, 0x44)), 0x5c)) & bits;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) r |= u32(w(p8(w(n, 8)), 0x2b0)) & bits;
    return r;
}
}  // namespace

// @gow2 000a03dc  (GOW1 creature_move_to 0x82d2c) moves the creature's body towards `p` and returns where it ends.
// The mask: 0x48020000 (+0x364 bit 0x80, or not on a wall), else 0x08020000; 0x20000000 more when a move (or the set's
// record) has +0x2b0 / +0x5c bits 0x600000. With `snap` the body push first. Up to three rounds of the body test, the
// ground probe (none: with `set_state`, +0x36c bit 4 and not +0x16c bit 0x8000 slides (0x40), else, not already, falls
// (8, +0x33c 0); found and not lower: lands (1); lower: the height kept) and the ceiling probe, then a segment from the
// old point (+0x110) that, on a hit, puts p 0.05 off the contact and tries again. +0x36c bit 8: the wall fall step
// (0xb1ef8; in a jump with the jump record's flag 0x10 its +0xa4 and the creature's +0x330 cleared). With `ledge` and a
// move flagged 0x4000 (+0x2b0 / the record's +0x5c), no floor within 32 under p drops the moves and lands the creature
// (2).
engine::Vec4* creature_move_to2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p, s32 snap, s32 set_state,
                                s32 ledge) {
    const u32 x278 = u32(w(c, 0x278));
    const s32 woken = s32(u32(w(c, 0x16c)) & 0x200000u);
    u32 mask = ((u32(w(c, 0x364)) & 0x80) || !(u32(w(c, 0x168)) & 0x20)) ? 0x48020000u : 0x08020000u;
    if (moves_events_bits(p8(u32(w(c, 0x1c0))), 0x600000u)) mask |= 0x20000000u;
    if (snap) body_push2(c, &p);
    const u32 qmask = mask | (x278 & 0x4300000u) | 0x2030002u;
    CollHit2& h = coll_hit2();
    for (int i = 0;; ++i) {
        be<f32> tmp;
        creature_body_test2(c, &p, mask, woken);
        const f32 y0 = p.y;
        if (creature_ground_probe2(c, &p, vec_at(c + 0x110), mask, &tmp) == 0) {
            if (set_state) {
                if ((u32(w(c, 0x36c)) & 4) && !(u32(w(c, 0x16c)) & 0x8000)) {
                    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x40;
                } else if (!(u32(w(c, 0x168)) & 8)) {
                    w(c, 0x33c) = 0u;
                    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 8;
                }
            }
        } else if (f32(p.y) >= y0) {
            if (set_state) w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 1;
        } else {
            p.y = y0;
        }
        creature_ceiling_probe2(c, &p, vec_at(c + 0x110), 0, mask, &tmp);
        CollQuery2& q = coll_query2();
        q._10[1] = u32(w(c, 4));
        q._00 = 0xfe14e008u;
        q.mask = qmask;
        q.report = step_report2;
        q.flags = 2;
        q._10[0] = 0;
        q._10[2] = 0;
        q.data = 0;
        q._20 = 0;
        if (level_hit_segment2(u32(g_006b9ce8), vec_at(c + 0x110), p) == 0) break;
        p.y = std::fmaf(f32(h.normal.y), 0.05f, f32(h.point.y));
        p.z = std::fmaf(f32(h.normal.z), 0.05f, f32(h.point.z));
        p.w = std::fmaf(f32(h.normal.w), 0.05f, f32(h.point.w));
        p.x = std::fmaf(f32(h.normal.x), 0.05f, f32(h.point.x));
        if (i == 2) break;
    }
    if (u32(w(c, 0x36c)) & 8) {
        creature_wall_fall_step2(c, p);
        if (u32(w(c, 0x168)) & 0x380) {
            u8* j = p8(u32(w(c, 0x3b0)));
            u8* o = p8(u32(w(j, 0x9c)));
            if (o && (u16(*reinterpret_cast<be<u16>*>(o)) & 0x10)) {
                w(j, 0xa4) = 0u;
                w(c, 0x330) = 0u;
            }
        }
    }
    if (ledge && moves_events_bits(p8(u32(w(c, 0x1c0))), 0x4000u)) {
        CollQuery2& q = coll_query2();
        q._00 = ~(u32(w(c, 0x274)) | 0x01eb1ff7u);
        q._20 = 0;
        q.mask = (u32(w(c, 0x278)) & 0x4300000u) | 0x49030042u;
        q.flags = 2;
        q._10[1] = u32(w(c, 4));
        q.report = nullptr;
        q._10[0] = 0;
        q._10[2] = 0;
        q.data = 0;
        if (level_hit_segment2(u32(g_006b9ce8), p, engine::Vec4{p.x, f32(p.y) - 32.0f, p.z, p.w}) == 0) {
            hit_volumes_clear2(p8(u32(w(c, 0x1c0))));
            creature_land2(c, rate, 2);
        }
    }
    *out = p;
    return out;
}

// @gow2 000ab66c  (new in GOW2; the rope climb's step, called from 0xacebc) one step of the body to `p` while on a
// rope: the body test (mask 0x08020000, 0x08000000 with +0x364 0x78; woken = +0x16c 0x200000). Swinging (+0x168
// 0x400): a body touch, or else the head against a ceiling while rising (+0xe4 > 0) / the feet on the ground while
// not, ends the swing: a touch (or the ceiling) sets the 0.1 / 1 blend (+0x150 / +0x154, +0x158 0), +0x16c 0x100000
// and stops the velocity, then a held free rope (slot 7; +0x2a0 none of 1 / 4 / 2) is pinned at +0x140 up row 1 from
// p (the distance into +0x314), simulated and unflagged 1, any other lands it (how 2); the ground stands it
// (0x9fa78), or knocks it down when no flatter than 0x5434b0 or on a material with flag 0x20. Last the segment from
// +0x110 to p (category 0xfe14e008, mask (+0x278 & 0x4300000) | 0x2030002 | the body mask, report 0x67764): a hit
// keeps p at +0x110, stops the velocity and lands it (how 2). Checked against the asm.
engine::Vec4* creature_rope_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p) {
    const u32 mask = (u32(w(c, 0x364)) & 0x78) ? 0x08000000u : 0x08020000u;
    const s32 woken = s32(u32(w(c, 0x16c)) & 0x200000u);
    const u32 touch = creature_body_test2(c, &p, mask, woken);
    if (u32(w(c, 0x168)) & 0x400) {
        bool stop = touch != 0;
        be<f32> dot;
        if (!stop) {
            if (!(f32(f(c, 0xe4)) <= 0.0f)) {
                stop = creature_ceiling_probe2(c, &p, vec_at(c + 0x110), 0, 0x08020000u, &dot) != 0;
            } else if (creature_ground_probe2(c, &p, vec_at(c + 0x110), 0x08020000u, &dot) != 0) {
                if (f32(dot) <= f32(g_005434b0) || (surface_flags2(w(c, 0x254)) & 0x20)) creature_knock_down2(c);   // (NaN: by the flag)
                else creature_stand2(c);
            }
        }
        if (stop) {
            f(c, 0x150) = 0.1f;   // (0x53ac90)
            f(c, 0x154) = 1.0f;   // (0x53ac94)
            w(c, 0x158) = 0u;
            w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
            f(c, 0xe0) = 0.0f, f(c, 0xec) = 0.0f, f(c, 0xe4) = 0.0f, f(c, 0xe8) = 0.0f;
            u8* r = p8(engine::vcall<u32>(c, 7));
            const u32 fl = r ? u32(w(r, 0x2a0)) : 0u;
            if (r && !(fl & 1) && !(fl & 4) && !(fl & 2)) {
                const f32 k = f(c, 0x140);
                const engine::Vec4 at{std::fmaf(k, f(c, 0x60), p.x), std::fmaf(k, f(c, 0x64), p.y),
                                      std::fmaf(k, f(c, 0x68), p.z), std::fmaf(k, f(c, 0x6c), p.w)};
                auto* rp = reinterpret_cast<rope::SkinnedRope*>(r);
                f(c, 0x314) = rope::rope_pin(rp, f32(f(c, 0x314)), at);
                rope::rope_simulate2(rp);
                w(r, 0x2a0) = u32(w(r, 0x2a0)) & ~1u;
            } else {
                creature_land2(c, rate, 2);
            }
        }
    }
    CollQuery2& q = coll_query2();
    q._00 = 0xfe14e008u;
    q.mask = mask | ((u32(w(c, 0x278)) & 0x04300000u) | 0x02030002u);
    q.report = step_report2;   // (OPD 0x51bc70 = 0x67764)
    q.flags = 2;
    q._10[0] = 0;
    q._10[1] = u32(w(c, 4));
    q._10[2] = 0;
    q.data = 0;
    q._20 = 0;
    if (level_hit_segment2(u32(g_006b9ce8), vec_at(c + 0x110), p) != 0) {
        p = vec_at(c + 0x110);
        f(c, 0xe0) = 0.0f, f(c, 0xec) = 0.0f, f(c, 0xe4) = 0.0f, f(c, 0xe8) = 0.0f;
        creature_land2(c, rate, 2);
    }
    *out = p;
    return out;
}

}  // namespace gowc::game
