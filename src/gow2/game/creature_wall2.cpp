// SuperMedo God of War Collection PC - decompiled GOW2: the creature's wall / ledge catch (0xaf0d8, GOW1
// creature_wall_catch 0x95ec8 in src/gow1/rope/creature_wall.cpp), called from creature_steer2 when +0x36c bit 0 is set.
// GOW2 rewrote it: no grip timer (+0x28c) but the hold timer +0x328, its wall tests are 0x6f708 (the side test,
// GOW1 creature_side_test), 0x6d688 (the cling / ledge test), 0x6b0ec (a wall to climb), 0x6ad78 / 0x6b6e0 (the
// ceiling ones, motion 0x800) and 0x6aaa0 (the hang-off); the start / set of the wall are 0xae054 / 0xaddb0.
// The motion state +0x168: 1 ground, 2 / 4 / 8 / 0x40 / 0x1000 air, 0x10 hanging, 0x20 on a wall, 0x80 landing,
// 0x800 on the ceiling. The transform is at +0x50 (rows +0x50 / +0x60 / +0x70), the wall's normal at +0x240.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow1/engine/object.h"
#include "gow2/engine/coll2.h"
#include "engine/game/frame_rows.h"

extern "C" {
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
extern gowc::be<gowc::u32> g_0057683c;   // a ground material's flags word's offset (+0x254)
extern gowc::be<gowc::u32> g_00576838;   // the surface flag table's offset (+0x258 / a contact's material)
extern gowc::be<gowc::f32> g_0056bcb8;   // FLT_MAX (the hold timer's rest value)
extern gowc::be<gowc::u32> g_00577968;   // the player (+4 its creature)
}

namespace gowc::game {
void creature_ladder_fit2(u8* c, engine::Vec4* p);   // 0x68884 (creature_walltest2.cpp)
void creature_land2(u8* c, f32 rate, u32 how);   // 0x99e68 (creature2.cpp)
void creature_stand2(u8* c);                     // 0x9fa78 (creature2.cpp)
void creature_size_set2(u8* c);                  // 0x99760 (creature2.cpp)
void hit_volumes_clear2(u8* hv);                 // 0xe56a0 (creature2.cpp)
u32 creature_side_test2(u8* c, engine::Vec4* p, engine::Vec4 from, s32 ledge, s32 back, s32 near);   // 0x6f708 (creature_walltest2.cpp)
u32 creature_cling_test2(u8* c, engine::Vec4* p, engine::Vec4 from);   // 0x6d688 (creature_walltest2.cpp)
void creature_wall_set2(u8* c, s32 fresh);        // 0xaddb0 (creature_move2.cpp; GOW1 creature_wall_set)
void creature_wall_start2(u8* c);                 // 0xae054 (creature_move2.cpp; GOW1 creature_wall_start)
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

// every record on the creature's move list (+0x1c0 +0xa8) has flag 8 in its byte 4 (an empty list: yes)
bool moves_all_flag8(u8* c) {
    u8* head = p8(u32(w(c, 0x1c0))) + 0xa8;
    u8 ok = 8;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) ok &= p8(u32(w(p8(u32(w(n, 8))), 0x6c)))[4];
    return ok != 0;
}

// +0x150 / +0x154 / +0x158 (the catch's blend in / scale / kind) and +0x16c bit 20
void catch_set(u8* c, f32 a, f32 b, u32 kind) {
    w(c, 0x158) = kind;
    f(c, 0x150) = a;
    f(c, 0x154) = b;
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
}

// the motion state changed to `kind` (+0x168's low half), the animation told stance `stance`, the slide (+0x2d8) and
// +0x15c cleared, velocity y = vy, +0x364 bit 14 and the hit volumes cleared
void motion_switch(u8* c, u32 kind, u16 stance, f32 vy) {
    w(c, 0x15c) = 0;
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | kind;
    u8* anim = p8(u32(w(c, 0x3b0)));
    w(anim, 0xd8) = 0;
    at<be<u16>>(anim, 0xd2) = stance;
    w(c, 0x2d8) = 0;
    f(c, 0xe4) = vy;
    w(c, 0x364) = u32(w(c, 0x364)) | 0x4000u;
    hit_volumes_clear2(p8(u32(w(c, 0x1c0))));
}
}  // namespace

// @gow2 000ae3a8  the side sweep's contact report: only a material with flag 0x40000000 counts (0), else go on (0xb)
s32 wall_sweep_report2() {
    const u32 mat = coll_hit2().material;
    s32 r = 0;
    if (mat == 0 || !(u32(w(p8(mat + u32(g_00576838)), 0)) & 0x40000000u)) r = 0xb;
    return r & 0xb;
}

// @gow2 0006b0ec  (GOW1 creature_climb_test) a wall to climb onto: a segment from the body's top back edge (p - row 1
// * size.y - row 2 * size.y) along row 2 by size.z / 2 + size.y must hit a material with flag 0x18 (+0x258's table)
// and without ground flag 0x800, and the point half the body depth out from that wall must be reachable from p.
// Then p moves there, the wall's group (shape +0x48) / material / normal go to +0x264 / +0x258 / +0x240: 9. Else 0.
s32 creature_climb_test2(u8* c, engine::Vec4* p) {
    const f32 sy = f(c, 0x124), sz = f(c, 0x128);
    const engine::Vec4 r1 = vec_at(c + 0x60), r2 = vec_at(c + 0x70);
    const f32 reach = std::fmaf(sz, 0.5f, sy);
    const engine::Vec4 p0 = *p;
    const engine::Vec4 a{std::fmaf(sy, -f32(r2.x), -(f32(r1.x) * sy)) + f32(p0.x),
                         std::fmaf(sy, -f32(r2.y), -(f32(r1.y) * sy)) + f32(p0.y),
                         std::fmaf(sy, -f32(r2.z), -(f32(r1.z) * sy)) + f32(p0.z),
                         std::fmaf(sy, -f32(r2.w), -(f32(r1.w) * sy)) + f32(p0.w)};
    const engine::Vec4 b{std::fmaf(reach, f32(r2.x), f32(a.x)), std::fmaf(reach, f32(r2.y), f32(a.y)),
                         std::fmaf(reach, f32(r2.z), f32(a.z)), std::fmaf(reach, f32(r2.w), f32(a.w))};
    CollQuery2& q = coll_query2();
    q._20 = 0u;
    q._00 = 0xfe14e008u;
    q.mask = u32(w(c, 0x278)) | 0x49030042u;
    q.flags = 2u;
    q._10[1] = w(c, 4);
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    const u32 level = u32(g_006b9ce8);
    if (level_hit_segment2(level, a, b) == 0) return 0;
    const CollHit2& h = coll_hit2();
    const u32 mat = h.material;
    if (mat == 0) return 0;
    if (!(u32(w(p8(mat + u32(g_00576838)), 0)) & 0x18)) return 0;
    if (u32(w(p8(mat + u32(g_0057683c)), 0)) & 0x800) return 0;
    const u32 shape = h.shape;
    const u32 group = shape ? u32(*ptr<be<u32>>(shape + 0x48)) : 0u;
    const f32 nx = h.normal.x, ny = h.normal.y, nz = h.normal.z, nw = h.normal.w;
    const engine::Vec4 at{std::fmaf(nx * sz, 0.5f, f32(h.point.x)), std::fmaf(ny * sz, 0.5f, f32(h.point.y)),
                          std::fmaf(nz * sz, 0.5f, f32(h.point.z)), std::fmaf(nw * sz, 0.5f, f32(h.point.w))};
    if (level_hit_segment2(level, *p, at) != 0) return 0;
    *p = at;
    w(c, 0x264) = group;
    w(c, 0x258) = mat;
    f(c, 0x240) = nx;
    f(c, 0x244) = ny;
    f(c, 0x248) = nz;
    f(c, 0x24c) = nw;
    return 9;
}

// @gow2 0006ad78  from the ceiling onto a wall: a segment from p + row 1 * size.y - row 2 * size.y along row 2 by
// size.z / 2 + size.y must hit a material with surface flags 0x18 (+0x258's table) on a wall (|normal.y| <= 0.1), and
// the point half the body depth out from it (at +0x124 - 2 * +0x134 above p's height) must be clear from p raised by
// the same. Then p moves out from the wall (its height kept), the wall's group (shape +0x48) / material / normal go to
// +0x264 / +0x258 / +0x240: 9. Else 0. Checked against the asm.
s32 creature_ceiling_to_wall2(u8* c, engine::Vec4* p) {
    const f32 sy = f(c, 0x124), sz = f(c, 0x128);
    const engine::Vec4 r1 = vec_at(c + 0x60), r2 = vec_at(c + 0x70);
    const engine::Vec4 p0 = *p;
    const f32 reach = std::fmaf(sz, 0.5f, sy);
    CollQuery2& q = coll_query2();
    q._20 = 0u;
    q._00 = 0xfe14e008u;
    q.mask = u32(w(c, 0x278)) | 0x49030042u;
    q.flags = 2u;
    q._10[1] = w(c, 4);
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    const engine::Vec4 a{std::fmaf(sy, f32(r1.x), sy * -f32(r2.x)) + f32(p0.x),
                         std::fmaf(sy, f32(r1.y), sy * -f32(r2.y)) + f32(p0.y),
                         std::fmaf(sy, f32(r1.z), sy * -f32(r2.z)) + f32(p0.z),
                         std::fmaf(sy, f32(r1.w), sy * -f32(r2.w)) + f32(p0.w)};
    const engine::Vec4 b{std::fmaf(reach, f32(r2.x), f32(a.x)), std::fmaf(reach, f32(r2.y), f32(a.y)),
                         std::fmaf(reach, f32(r2.z), f32(a.z)), std::fmaf(reach, f32(r2.w), f32(a.w))};
    const u32 level = u32(g_006b9ce8);
    if (level_hit_segment2(level, a, b) == 0) return 0;
    const CollHit2& h = coll_hit2();
    const u32 mat = h.material;
    if (mat == 0) return 0;
    if (!(u32(w(p8(mat + u32(g_00576838)), 0)) & 0x18)) return 0;
    const f32 ny = h.normal.y;
    if (std::fabs(ny) > 0.1f) return 0;
    const f32 nx = h.normal.x, nz = h.normal.z, nw = h.normal.w;
    const u32 shape = h.shape;
    const u32 group = shape ? u32(*ptr<be<u32>>(shape + 0x48)) : 0u;
    const f32 ox = sz * nx * 0.5f, oz = sz * nz * 0.5f, ow = sz * nw * 0.5f;
    const f32 hx = h.point.x, hz = h.point.z, hw = h.point.w;
    const engine::Vec4 from{f32(p0.x) + 0.0f, f32(p0.y) + std::fmaf(f(c, 0x134), -2.0f, sy), f32(p0.z) + 0.0f,
                            f32(p0.w) + 0.0f};
    const engine::Vec4 to{ox + hx, std::fmaf(sz * ny, 0.5f, f32(h.point.y)), oz + hz, ow + hw};
    if (level_hit_segment2(level, from, to) != 0) return 0;
    p->x = hx - ox;
    p->y = p0.y;
    p->z = hz - oz;
    p->w = hw - ow;
    w(c, 0x264) = group;
    w(c, 0x258) = mat;
    f(c, 0x240) = nx;
    f(c, 0x244) = ny;
    f(c, 0x248) = nz;
    f(c, 0x24c) = nw;
    return 9;
}

// @gow2 0006aaa0  room to hang off a ledge: a segment from p - row 1 * size.y + n * size.y along -n by size.z / 2 +
// size.y (n: row 2, negated without +0x16c bit 8) must hit a material with neither flag 0x20 (bitfield0) nor
// NoWallHang (bitfield1 0x10), and the point half the body depth out from it must be clear from p: 1. Else 0.
// Checked against the asm (issue #77: the NoWallHang test was the wrong way round, so the R1 drop from a ledge to a
// hang never found a wall it could use).
s32 creature_hang_off_test2(u8* c, engine::Vec4* p) {
    engine::Vec4 n = vec_at(c + 0x70);
    if (!(u32(w(c, 0x16c)) & 0x100)) n = engine::Vec4{-f32(n.x), -f32(n.y), -f32(n.z), -f32(n.w)};
    const f32 sy = f(c, 0x124), sz = f(c, 0x128);
    const engine::Vec4 r1 = vec_at(c + 0x60);
    const engine::Vec4 p0 = *p;
    const f32 reach = std::fmaf(sz, 0.5f, sy);
    const engine::Vec4 a{std::fmaf(sy, f32(n.x), -(f32(r1.x) * sy)) + f32(p0.x),
                         std::fmaf(sy, f32(n.y), -(f32(r1.y) * sy)) + f32(p0.y),
                         std::fmaf(sy, f32(n.z), -(f32(r1.z) * sy)) + f32(p0.z),
                         std::fmaf(sy, f32(n.w), -(f32(r1.w) * sy)) + f32(p0.w)};
    const engine::Vec4 b{std::fmaf(reach, -f32(n.x), f32(a.x)), std::fmaf(reach, -f32(n.y), f32(a.y)),
                         std::fmaf(reach, -f32(n.z), f32(a.z)), std::fmaf(reach, -f32(n.w), f32(a.w))};
    CollQuery2& q = coll_query2();
    q._00 = 0xfe14e008u;
    q._20 = 0u;
    q.mask = u32(w(c, 0x278)) | 0x49030042u;
    q.flags = 2u;
    q._10[1] = w(c, 4);
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    const u32 level = u32(g_006b9ce8);
    if (level_hit_segment2(level, a, b) == 0) return 0;
    const CollHit2& h = coll_hit2();
    const u32 mat = h.material;
    if (mat == 0) return 0;
    if (u32(w(p8(mat + u32(g_00576838)), 0)) & 0x20) return 0;
    if (u32(w(p8(mat + u32(g_0057683c)), 0)) & 0x10) return 0;   // (NoWallHang)
    const engine::Vec4 to{std::fmaf(sz * f32(h.normal.x), 0.5f, f32(h.point.x)),
                          std::fmaf(sz * f32(h.normal.y), 0.5f, f32(h.point.y)),
                          std::fmaf(sz * f32(h.normal.z), 0.5f, f32(h.point.z)),
                          std::fmaf(sz * f32(h.normal.w), 0.5f, f32(h.point.w))};
    return level_hit_segment2(level, p0, to) == 0 ? 1 : 0;
}

// @gow2 0006b6e0  from a wall onto the ceiling: the move from `old` to p (at least 3.2; reach twice it, else 6.4) up
// to the point above p by +0x134 - the move along -row 1 and by +0x128 / 2 + 3.2 along -row 2: a segment from that
// far below must hit a material with surface flags 0x118 (+0x258's table) whose normal points down (y <= -0.99), and
// the point below the hit by +0x124 - +0x134 must be clear from p. Then p.y = the hit's y + +0x134, the ceiling's
// material / group (shape +0x48) / normal / hit +0x30 / shape +0x18 go to +0x254 / +0x260 / +0x230 / +0x270 /
// +0x26c: 1. Else 0. Checked against the asm.
s32 creature_ceiling_test2(u8* c, engine::Vec4* p, engine::Vec4 old) {
    const engine::Vec4 p0 = *p;
    const f32 dy = f32(p0.y) - f32(old.y), dx = f32(p0.x) - f32(old.x), dz = f32(p0.z) - f32(old.z);
    f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    f32 reach;
    if (len > 3.2f) {
        reach = len + len;
    } else {
        len = 3.2f;
        reach = 6.4f;
    }
    const f32 h = f32(f(c, 0x134)) - len;
    const f32 back = std::fmaf(f(c, 0x128), 0.5f, 3.2f);
    const engine::Vec4 r1 = vec_at(c + 0x60), r2 = vec_at(c + 0x70);
    CollQuery2& q = coll_query2();
    q.mask = u32(w(c, 0x278)) | 0x49030042u;
    q._20 = 0u;
    q._00 = 0xfe14e008u;
    q.flags = 2u;
    q._10[1] = w(c, 4);
    q.report = nullptr;
    q._10[0] = 0u;
    q._10[2] = 0u;
    q.data = 0u;
    const f32 ay = f32(p0.y) + std::fmaf(-f32(r2.y), back, -(h * f32(r1.y)));
    const f32 aw = std::fmaf(-f32(r2.w), back, -(h * f32(r1.w))) + f32(p0.w);
    const f32 ax = f32(p0.x) + std::fmaf(-f32(r2.x), back, -(h * f32(r1.x)));
    const f32 az = f32(p0.z) + std::fmaf(-f32(r2.z), back, -(h * f32(r1.z)));
    const u32 level = u32(g_006b9ce8);
    if (level_hit_segment2(level, engine::Vec4{ax, ay - reach, az, aw}, engine::Vec4{ax, ay, az, aw}) == 0) return 0;
    const CollHit2& hit = coll_hit2();
    const u32 mat = hit.material;
    if (mat == 0) return 0;
    if (!(u32(w(p8(mat + u32(g_00576838)), 0)) & 0x118)) return 0;
    const f32 ny = hit.normal.y;
    if (!(ny <= -0.99f)) return 0;
    const f32 nx = hit.normal.x, nz = hit.normal.z, nw = hit.normal.w;
    const f32 s134 = f(c, 0x134);
    const f32 hy = hit.point.y;
    const u16 k30 = hit._30;
    const u32 shape = hit.shape;
    const engine::Vec4 to{f32(hit.point.x), hy - (f32(f(c, 0x124)) - s134), f32(hit.point.z), f32(hit.point.w)};
    if (level_hit_segment2(level, p0, to) != 0) return 0;
    p->y = s134 + hy;
    w(c, 0x254) = mat;
    w(c, 0x260) = shape ? u32(*ptr<be<u32>>(shape + 0x48)) : 0u;
    f(c, 0x230) = nx;
    f(c, 0x234) = ny;
    f(c, 0x238) = nz;
    f(c, 0x23c) = nw;
    w(c, 0x270) = u32(k30);
    w(c, 0x26c) = shape ? u32(*ptr<be<u32>>(shape + 0x18)) : 0u;
    return 1;
}

// @gow2 000af0d8  (GOW1 creature_wall_catch 0x95ec8) the wall catch: `p` the point moved to, `d` the stick (w its
// reach), `steer` the steer's move flags (& 0x18). The result is `p` as the tests leave it. On the ground, a slope,
// landing or a wall (+0x168 1 / 2 / 0x80 / 0x20) +0x368 bit 11 is cleared and the hold timer +0x328 = FLT_MAX. Then:
// - free (not 0x10 / 0x20), not rising (or landing): in the air (0x104c) with every move flagged 8: a running hold
//   timer asks the cling test (found: the cling, +0x158 1, the slide 0), else (no +0x368 bit 4 / +0x364 0x78) the
//   side test puts it on a wall (+0x158 = +0x16c 0x300 set). On the ceiling (0x800, moving or not all moves flag 8)
//   the near side test turns it onto a wall (stance 0x7d, velocity y -0.1), else 0x6ad78 a wall it faces (stance
//   0x7f, the transform facing -the normal, +0x148.. set directly). On the ground / landing (all moves flag 8, no
//   +0x368 bit 4, moving: +0x368 bit 5 or a slide): the side test (velocity y 0.1, p y + 1.6), with +0x368 bit 5 the
//   flat one (+0x154 1), else (not landing, nothing at all) a wall to climb (+0x110 = p, the velocity 0).
// - hanging (0x10): the jump command (+0x3a8 0x8000) drops it (land, +0x16c bit 24 cleared, the slide 0); else the
//   hold timer counts down (out: it lands); the cling test keeps it, with the stick away from the wall (under -0.9
//   along -row 2) the side test may put it on the wall, else the cling restarts.
// - on a wall (0x20): moving down or along the wall (or not all moves flag 8) on a non-flat wall: the cling test
//   catches a ledge (state 1, stance 0x4b) or starts the cling; going down (or not all flag 8) without +0x16c bit 9:
//   0x6b6e0 onto the ceiling (0x800, stance 0x80); then the side test: none -> at a ledge's side (+0x16c 0x300) it
//   stands (+0x368 bit 4, +0x324 0.25), else the near test on +0x110 (none: it lands). Found: a ledge with the jump
//   command hangs off (0x6aaa0: +0x110 = p, velocity 0, stance 0x3e / 0x3f); otherwise the edge sweep: four
//   segments from p + row 1 * (+0x140 - +0x124 / 2) along +-row 0 (+0x120 * 0.55) and +-row 1 (+0x124 * 0.55) by the
//   move (+0x2d0 / +0x2d4, or the stick on rows 0 / 1 when not all moves flag 8) set +0x364 bits 3..6.
// Afterwards +0x368 bit 5 is cleared. On a wall: +0x33c 0, row 2 = the normal (negated on a ceiling wall +0x16c
// 0x200), the frame rebuilt; a ladder (+0x16c 0x400) not there at the start fits (0x68884) or drops the ladder bit.
// Off the wall: a corner (bit 3) with the stick against the normal (or no steer) faces the normal flat. Then (unless
// hanging with +0x16c bit 27) +0x148 / +0x14c = 0.1 / 1.11111 with +0x16c bit 19; off a ladder and not in a
// switch (+0x364 bit 14) on a surface with flag 0x10 the point moves along row 0 by 48 per second (bit 5 out, 4 in).
engine::Vec4* creature_wall_catch2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p, engine::Vec4 d, s32 steer) {
    using engine::Vec4;
    const f32 dx = d.x, dy = d.y, dz = d.z, dw = d.w;
    u32 st = w(c, 0x168);
    const u32 ladder0 = (st & 0x20) ? (u32(w(c, 0x16c)) >> 10) & 1 : 0;
    if ((st & 1) || (st & 2) || (st & 0x80) || (st & 0x20)) {
        w(c, 0x368) = u32(w(c, 0x368)) & ~0x800u;
        f(c, 0x328) = g_0056bcb8;
    }
    u32 r = 0;   // the last wall test's mask (bit 0 a wall, 3 a corner, 4 / 5 pushed in / out)
    static const bool wl = std::getenv("GOWC_WALLLOG") != nullptr;   // (PC test aid)
    const bool hero = wl && u32(g_00577968) && addr_of(c) == u32(w(p8(u32(g_00577968)), 4));
    if (hero)
        std::fprintf(stderr, "[wall] in %.2f %.2f %.2f at %.2f %.2f %.2f st %x\n", f32(p.x), f32(p.y), f32(p.z),
                     f32(f(c, 0x80)), f32(f(c, 0x84)), f32(f(c, 0x88)), st);
    auto ret = [&]() {
        *out = p;
        if (hero) std::fprintf(stderr, "[wall] out %.2f %.2f %.2f r %x\n", f32(p.x), f32(p.y), f32(p.z), r);
        return out;
    };
    auto land = [&]() {
        creature_land2(c, rate, 2);
        return ret();
    };
    st = w(c, 0x168);
    if (!(st & 0x30)) {
        // free
        const f32 vy = f(c, 0xe4);
        const bool rising = !(vy <= 0.0f) && !(st & 0x80);
        if (rising && !(st & 0x800)) {
            r = 0;
        } else if (st & 0x104c) {
            if (!moves_all_flag8(c)) {
                r = 0;
            } else if (f32(f(c, 0x328)) > 0.0f && (r = creature_cling_test2(c, &p, vec_at(c + 0x110))) != 0) {
                if (r & 1) {
                    catch_set(c, 0.1f, 1.111f, 1);
                    creature_wall_start2(c);
                    f(c, 0x2d8) = 0.0f;
                }
            } else if ((u32(w(c, 0x368)) & 0x10) || (u32(w(c, 0x364)) & 0x78)) {
                r = 0;
            } else {
                r = creature_side_test2(c, &p, vec_at(c + 0x110), 1, 0, 1);
                if (r & 1) {
                    creature_wall_set2(c, 1);
                    catch_set(c, 0.1f, 1.111f, (u32(w(c, 0x16c)) & 0x300) != 0 ? 1u : 0u);
                }
            }
        } else {
            bool ground = true;
            if (st & 0x800) {
                ground = false;
                if (!moves_all_flag8(c) || f32(f(c, 0x2d8)) > 0.0f) {
                    r = creature_side_test2(c, &p, vec_at(c + 0x110), 0, 0, 1);
                    if (r & 1) {
                        motion_switch(c, 0x20, 0x7d, -0.1f);
                        catch_set(c, 0.1f, 1.111f, 0);
                    } else if (creature_ceiling_to_wall2(c, &p) != 0) {
                        motion_switch(c, 0x20, 0x7f, 0.1f);
                        set_vec(c + 0x70, Vec4{-f32(f(c, 0x240)), -f32(f(c, 0x244)), -f32(f(c, 0x248)),
                                               -f32(f(c, 0x24c))});
                        engine::frame_from_forward(&f(c, 0x50));
                        f(c, 0x150) = 0.05f;
                        f(c, 0x154) = 1.052f;
                        w(c, 0x158) = 0;
                        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
                        f(c, 0x14c) = 1.11111f;
                        f(c, 0x148) = 0.1f;
                        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
                        return ret();
                    }
                } else {
                    ground = true;   // still on the ceiling: the ground checks below
                }
            }
            if (ground) {
                if (!(st & 1) && !(st & 0x80)) {
                    r = 0;
                } else if (!moves_all_flag8(c) || (u32(w(c, 0x368)) & 0x10)) {
                    r = 0;
                } else if (!(u32(w(c, 0x368)) & 0x20) && f32(f(c, 0x2d8)) <= 0.0f) {
                    r = 0;
                } else {
                    r = creature_side_test2(c, &p, vec_at(c + 0x110), 0, 0, 1);
                    if (r & 1) {
                        creature_wall_set2(c, 1);
                        f(c, 0xe4) = 0.1f;
                        p.y = f32(p.y) + 1.6f;
                        if (u32(w(c, 0x16c)) & 0x200000) creature_size_set2(c);
                        catch_set(c, 0.1f, 1.111f, 0);
                    } else if (u32(w(c, 0x368)) & 0x20) {
                        r = creature_side_test2(c, &p, vec_at(c + 0x110), 0, 1, 1);
                        if (r & 1) {
                            creature_wall_set2(c, 1);
                            f(c, 0xe4) = 0.1f;
                            catch_set(c, 0.1f, 1.0f, 0);
                        }
                    } else if (!(u32(w(c, 0x168)) & 0x80) && r == 0) {
                        r = creature_climb_test2(c, &p);
                        if (r != 0) {
                            set_vec(c + 0x110, p);
                            creature_wall_set2(c, 1);
                            catch_set(c, 0.05f, 1.052f, 0);
                            if (u32(w(c, 0x16c)) & 0x200000) creature_size_set2(c);
                            set_vec(c + 0xe0, Vec4{0.0f, 0.0f, 0.0f, 0.0f});
                        }
                    }
                }
            }
        }
    } else if (!(st & 0x20)) {
        // hanging
        if (u32(w(c, 0x3a8)) & 0x8000) {
            w(c, 0x328) = 0;
            creature_land2(c, rate, 2);
            w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x1000000u;
            w(c, 0x2d8) = 0;
            return ret();
        }
        const f32 t = f32(f(c, 0x328)) - rate;
        if (t <= 0.0f) {
            f(c, 0x328) = 0.0f;
            return land();
        }
        f(c, 0x328) = t;
        if (!(creature_cling_test2(c, &p, vec_at(c + 0x110)) & 1)) return land();
        bool away = false;
        if (!(u32(w(c, 0x16c)) & 0x8000000)) {
            const f32 k = std::fmaf(dz, -f32(f(c, 0x78)), std::fmaf(dy, -f32(f(c, 0x74)), -(f32(f(c, 0x70)) * dx)));
            away = dw * k < -0.9f;
        }
        if (!away) {
            r = 0;
            creature_wall_start2(c);
        } else {
            r = creature_side_test2(c, &p, vec_at(c + 0x110), 0, 0, 0);
            if (r & 1) creature_wall_set2(c, 1);
            else creature_wall_start2(c);
        }
    } else {
        // on a wall
        const bool blocked = !moves_all_flag8(c);   // a move without flag 8
        const f32 vy = f(c, 0xe4);
        bool cling = false;   // ask the cling test
        if (vy > 0.0f || blocked) cling = true;
        else if ((u32(w(c, 0x16c)) & 0x400) && vy >= 0.0f) cling = true;
        bool down = false;   // go to the ceiling test
        if (cling) {
            if (!(u32(w(c, 0x16c)) & 0x200) && (creature_cling_test2(c, &p, vec_at(c + 0x110)) & 1)) {
                if (!(u32(w(c, 0x16c)) & 0x400) && !blocked) {
                    catch_set(c, 0.1f, 1.111f, 0);
                    r = 0;
                    creature_wall_start2(c);
                } else {
                    r = 0;
                    w(c, 0x15c) = 0;
                    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 1;
                    u8* anim = p8(u32(w(c, 0x3b0)));
                    at<be<u16>>(anim, 0xd2) = 0x4b;
                    w(anim, 0xd8) = 0;
                    f(c, 0xe4) = 0.1f;
                    w(c, 0x2d8) = 0;
                    w(c, 0x364) = u32(w(c, 0x364)) | 0x4000u;
                    w(p8(u32(w(c, 0x3b0))), 0xa4) = 0;
                    w(c, 0x330) = 0;
                    hit_volumes_clear2(p8(u32(w(c, 0x1c0))));
                }
                goto common;
            }
            down = blocked || f32(f(c, 0xe4)) < 0.0f;
        } else {
            down = f32(f(c, 0xe4)) < 0.0f;
        }
        if (down && !(u32(w(c, 0x16c)) & 0x200) && creature_ceiling_test2(c, &p, vec_at(c + 0x110)) != 0) {
            r = 0;
            motion_switch(c, 0x800, 0x80, 0.1f);
            catch_set(c, 0.1f, 1.111f, 0);
            goto common;
        }
        r = creature_side_test2(c, &p, vec_at(c + 0x110), 1, s32(u32(w(c, 0x16c)) & 0x200), 1);
        if (hero) {   // (PC test aid GOWC_WALLLOG)
            const u32 m = w(c, 0x258);
            std::fprintf(stderr, "[wall] p %.1f %.1f %.1f side %x mat %08x sf %08x 16c %08x 364 %08x vy %.2f d %.2f %.2f %.2f %.2f mv %.2f %.2f%s\n",
                         f32(p.x), f32(p.y), f32(p.z), r, m, m ? u32(w(p8(m + u32(g_00576838)), 0)) : 0u,
                         u32(w(c, 0x16c)), u32(w(c, 0x364)), f32(f(c, 0xe4)), dx, dy, dz, dw, f32(f(c, 0x2d0)),
                         f32(f(c, 0x2d4)), blocked ? " blocked" : "");
            u8* head = p8(u32(w(c, 0x1c0))) + 0xa8;
            std::fprintf(stderr, "[wall]   stance %x moves", u32(at<be<u16>>(p8(u32(w(c, 0x3b0))), 0xd2)));
            for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) {
                u8* rec = p8(u32(w(p8(u32(w(n, 8))), 0x6c)));
                std::fprintf(stderr, " %08x/%02x", addr_of(rec), u32(rec[4]));
            }
            std::fprintf(stderr, "\n");
        }
        if (!(r & 1)) {
            if (u32(w(c, 0x16c)) & 0x300) {
                creature_stand2(c);
                w(c, 0x368) = u32(w(c, 0x368)) | 0x10u;
                f(c, 0x324) = 0.25f;
            } else {
                r = creature_side_test2(c, reinterpret_cast<Vec4*>(c + 0x110), vec_at(c + 0x110), 1,
                                s32(u32(w(c, 0x16c)) & 0x200), 1);
                if (!(r & 1)) return land();
                creature_wall_set2(c, 0);
                p = vec_at(c + 0x110);
            }
            goto common;
        }
        w(c, 0x364) = u32(w(c, 0x364)) & ~0x80u;
        if ((u32(w(c, 0x16c)) & 0x300) && (u32(w(c, 0x3a8)) & 0x8000) &&
            !(u32(w(p8(u32(w(c, 0x254)) + u32(g_0057683c)), 0)) & 0x800) && creature_hang_off_test2(c, &p) != 0) {
            set_vec(c + 0x110, p);
            set_vec(c + 0xe0, Vec4{0.0f, 0.0f, 0.0f, 0.0f});
            creature_wall_start2(c);
            u8* anim = p8(u32(w(c, 0x3b0)));
            f(anim, 0xd8) = 0.0f;
            at<be<u16>>(anim, 0xd2) = (u32(w(c, 0x16c)) & 0x100) ? 0x3f : 0x3e;
            w(c, 0x364) = u32(w(c, 0x364)) | 0x4000u;
            return ret();
        }
        {
            // the edge sweep
            const f32 hw = f(c, 0x120), hh = f(c, 0x124);
            const f32 k = std::fmaf(hh, -0.5f, f32(f(c, 0x140)));
            const Vec4 r0 = vec_at(c + 0x50), r1 = vec_at(c + 0x60);
            const Vec4 ctr{std::fmaf(r1.x, k, p.x), std::fmaf(r1.y, k, p.y), std::fmaf(r1.z, k, p.z),
                           std::fmaf(r1.w, k, p.w)};
            const f32 nh = -hw;
            const Vec4 side{(nh * r0.x) * 0.55f, (nh * r0.y) * 0.55f, (nh * r0.z) * 0.55f, (nh * r0.w) * 0.55f};
            CollQuery2& q = coll_query2();
            q._00 = ~(u32(w(c, 0x274)) | 0x1eb1ff7u);
            q._20 = 0;
            q.flags = 2;
            q.report = wall_sweep_report2;
            q._10[1] = u32(w(c, 4));
            q.mask = 0;
            q._10[0] = 0;
            q._10[2] = 0;
            q.data = 0;
            const u32 lvl = g_006b9ce8;
            level_query_begin2(lvl, ctr, 32.0f);
            w(c, 0x364) = u32(w(c, 0x364)) & ~0x78u;
            f32 mx, my;   // the move along rows 0 / 1
            if (blocked) {
                mx = std::fmaf(dz, r0.z, std::fmaf(dx, r0.x, dy * r0.y));
                my = std::fmaf(dz, r1.z, std::fmaf(dx, r1.x, dy * r1.y));
            } else {
                mx = f(c, 0x2d0);
                my = f(c, 0x2d4);
            }
            auto add = [](Vec4 a, Vec4 b) { return Vec4{b.x + a.x, b.y + a.y, b.z + a.z, b.w + a.w}; };
            auto sub = [](Vec4 a, Vec4 b) { return Vec4{a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w}; };
            auto hit = [&](Vec4 to, u32 bit) {
                if (level_hit_segment2(u32(g_006b9ce8), ctr, to) == 0) return false;
                w(c, 0x364) = (u32(w(c, 0x364)) & ~0x78u) | bit;
                return true;
            };
            bool found = false;
            if (mx < 0.0f) found = hit(add(side, ctr), 8);
            if (!found && mx > 0.0f) found = hit(sub(ctr, side), 0x10);
            if (!found) {
                const Vec4 up{(r1.x * hh) * 0.55f, (r1.y * hh) * 0.55f, (r1.z * hh) * 0.55f, (r1.w * hh) * 0.55f};
                if (my < 0.0f) found = hit(sub(ctr, up), 0x40);
                if (!found && my > 0.0f) hit(add(up, ctr), 0x20);
            }
            level_query_end2(u32(g_006b9ce8));
            if (blocked && (u32(w(c, 0x364)) & 0x78)) hit_volumes_clear2(p8(u32(w(c, 0x1c0))));
            creature_wall_set2(c, 0);
        }
    }

common:
    w(c, 0x368) = u32(w(c, 0x368)) & ~0x20u;
    be<f32>* m = &f(c, 0x50);
    if (u32(w(c, 0x168)) & 0x30) {
        w(c, 0x33c) = 0;
        if (u32(w(c, 0x16c)) & 0x200)
            set_vec(c + 0x70, Vec4{-f32(f(c, 0x240)), -f32(f(c, 0x244)), -f32(f(c, 0x248)), -f32(f(c, 0x24c))});
        else
            set_vec(c + 0x70, vec_at(c + 0x240));
        engine::frame_from_forward(m);
        const u32 fl = w(c, 0x16c);
        if ((fl & 0x400) && ladder0 == 0) {
            if (!(u32(w(c, 0x364)) & 0x4000)) {
                creature_ladder_fit2(c, &p);
                catch_set(c, 0.1f, 1.111f, 0);
            } else {
                w(c, 0x16c) = fl & ~0x400u;
            }
        }
    } else {
        if (!(r & 8)) return ret();
        if (steer != 0 &&
            std::fmaf(dz, f32(f(c, 0x248)), std::fmaf(dx, f32(f(c, 0x240)), dy * f32(f(c, 0x244)))) >= 0.0f)
            return ret();
        engine::frame_face_flat(m, f(c, 0x240), f(c, 0x248));
    }
    if (!(u32(w(c, 0x168)) & 0x10) || !(u32(w(c, 0x16c)) & 0x8000000)) {
        f(c, 0x148) = 0.1f;
        f(c, 0x14c) = 1.11111f;
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
    }
    if ((u32(w(c, 0x16c)) & 0x400) || (u32(w(c, 0x364)) & 0x4000)) return ret();
    if (!(u32(w(p8(u32(w(c, 0x258)) + u32(g_00576838)), 0)) & 0x10)) return ret();
    if (r & 0x20) {
        p = Vec4{std::fmaf(rate, (f32(m[0]) * 3.0f) * 16.0f, p.x), std::fmaf(rate, (f32(m[1]) * 3.0f) * 16.0f, p.y),
                 std::fmaf(rate, (f32(m[2]) * 3.0f) * 16.0f, p.z), std::fmaf(rate, (f32(m[3]) * 3.0f) * 16.0f, p.w)};
    } else if (r & 0x10) {
        p = Vec4{f32(p.x) - ((f32(m[0]) * 3.0f) * 16.0f) * rate, f32(p.y) - ((f32(m[1]) * 3.0f) * 16.0f) * rate,
                 f32(p.z) - ((f32(m[2]) * 3.0f) * 16.0f) * rate, f32(p.w) - ((f32(m[3]) * 3.0f) * 16.0f) * rate};
    }
    return ret();
}

}  // namespace gowc::game
