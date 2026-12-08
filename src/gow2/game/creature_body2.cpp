// SuperMedo God of War Collection PC - decompiled GOW2: the creature's body against the world (0x6780c, 0x68c70-0x6a268;
// GOW1 src/gow1/rope/creature_walltest.cpp 0x46d6c, 0x4798c-0x48d90). The same tests as GOW1 with GOW2's fields: the
// body box size at +0x120 (wide, row 0) / +0x124 (tall, row 1) / +0x128 (deep, row 2; GOW1 size.x/y/z), +0x140 the
// height of the upper ring (GOW1 +0x138), +0x134 the point height (GOW1 point.y), the transform at +0x50, +0x184 the
// tied creature (GOW1 +0x174), +0x274 / +0x278 the query bits (GOW1 +0x240 / +0x244). +0x168 is the motion state
// (0x10 / 0x20 clinging / on a wall, 0x800 under a ceiling, 0x380 jumping), +0x16c bits 0x100 / 0x200 are GOW1's state
// bits 20 / 21 (0x200: a flat wall). The returned bits are GOW1's (listed at the top of creature_walltest.cpp):
// 0x02 front left, 0x04 back left, 0x08 back right, 0x10 front right, 0x20 front, 0x40 left, 0x80 back, 0x100 right.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gow1/engine/object.h"
#include "gow2/engine/coll2.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577968;   // the player (PC test aid GOWC_WALLLOG)
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
extern gowc::be<gowc::u32> g_00576838;   // the surface flag table's offset (a contact's material)
extern gowc::u8 g_0056bc90[0x30];          // the player vars (+0x28 the default water height, GOW1 0x52bbc0 +0x28)
}

namespace gowc::game {
void actor_note_hit2(u8* a, CollHit2* hit);   // 0x6766c (creature2.cpp)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// native float vectors for the arithmetic (every operation single precision, as the PPU's)
struct V4 {
    f32 x, y, z, w;
};
V4 ld(const engine::Vec4& v) { return V4{v.x, v.y, v.z, v.w}; }
V4 ld_at(u8* p) { return V4{f(p, 0), f(p, 4), f(p, 8), f(p, 0xc)}; }
engine::Vec4 vec(const V4& v) { return engine::Vec4{v.x, v.y, v.z, v.w}; }
void st(engine::Vec4* d, const V4& v) {
    d->x = v.x;
    d->y = v.y;
    d->z = v.z;
    d->w = v.w;
}
V4 add(const V4& a, const V4& b) { return V4{a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; }
V4 sub(const V4& a, const V4& b) { return V4{a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w}; }
V4 neg(const V4& a) { return V4{-a.x, -a.y, -a.z, -a.w}; }
V4 mul(const V4& a, f32 k) { return V4{a.x * k, a.y * k, a.z * k, a.w * k}; }
// m * k + a, fused (fmadds)
V4 madd(const V4& m, f32 k, const V4& a) {
    return V4{std::fmaf(m.x, k, a.x), std::fmaf(m.y, k, a.y), std::fmaf(m.z, k, a.z), std::fmaf(m.w, k, a.w)};
}
V4 row(u8* c, int r) { return ld_at(c + 0x50 + 0x10 * r); }
// the body's half extents: right = (row 0 * -size.x) / 2, front = (-row 2 * size.z) / 2
V4 half_right(u8* c) { return mul(mul(row(c, 0), -f32(f(c, 0x120))), 0.5f); }
V4 half_front(u8* c) { return mul(mul(neg(row(c, 2)), f32(f(c, 0x128))), 0.5f); }

u32 surface_flags2(u32 mat) { return mat != 0 ? u32(w(p8(mat + u32(g_00576838)), 0)) : 0u; }

// the query of the body tests: the creature's own instance (+4) skipped, its +0x274 / +0x278 bits mixed in
void body_query2(u8* c, u32 mask, s32 (*report)()) {
    CollQuery2& q = coll_query2();
    q._20 = 0;
    q._00 = ~(u32(w(c, 0x274)) | 0x01eb1ff7u);
    q.mask = mask | (u32(w(c, 0x278)) & 0x04300000u) | 0x00010042u;
    q.report = report;
    q.flags = 2;
    q._10[0] = 0;
    q._10[1] = u32(w(c, 4));
    q._10[2] = 0;
    q.data = 0;
}
}  // namespace

// @gow2 0006780c  (GOW1 body_report_wall 0x46d6c) the body test's report: contacts facing up (normal.y >= 0.5) are
// floor, not wall, and are passed over, unless the surface has flag 0x20 (always a wall)
s32 body_report_wall2() {
    const CollHit2& h = coll_hit2();
    const u32 mat = h.material;
    if (mat != 0 && (surface_flags2(mat) & 0x20)) return 0;
    if (!(f32(h.normal.y) >= 0.5f)) return 0;
    return engine::kCollContinue & 0xb;
}

// @gow2 00068c70  (GOW1 body_ray 0x4798c) a segment from p to p + d against the collected shapes. A hit on the tied
// creature's (+0x184) instance does not count (the hit's object's +0x18; no object: 0); otherwise p is pushed back
// along the hit normal by how far the end went past the surface, the hit is noted (actor_note_hit2): 1.
u32 body_ray2(u8* c, engine::Vec4* p, engine::Vec4 d) {
    const V4 end = add(ld(*p), ld(d));
    if (level_hit_segment2(u32(g_006b9ce8), *p, vec(end)) == 0) return 0;
    CollHit2& h = coll_hit2();
    if (const u32 tied = w(c, 0x184)) {
        const u32 inst = u32(h.shape) != 0 ? u32(w(p8(h.shape), 0x18)) : 0u;
        if (u32(w(p8(tied), 4)) == inst) return 0;
    }
    const V4 n = ld(h.normal);
    const V4 hp = ld(h.point);
    if (static const char* wl = std::getenv("GOWC_WALLLOG");   // (PC test aid, b185: the hero's wall body hits; b192: "2" all of its body hits)
        wl && ((wl[0] == '3' && (u32(w(c, 0x16c)) & 8)) || (u32(g_00577968) && addr_of(c) == u32(w(p8(u32(g_00577968)), 4)) && ((u32(w(c, 0x168)) & 0x20) || wl[0] == '2')))) {   // (b193: "3" a carried box's hits)
        const u32 inst = u32(h.shape) != 0 ? u32(w(p8(h.shape), 0x18)) : 0u;
        const u32 def = inst ? u32(w(p8(inst), 0x1c)) : 0u;
        std::fprintf(stderr, "[ray] d %.2f %.2f %.2f at %.2f %.2f %.2f n %.2f %.2f %.2f mat %08x sf %08x inst %08x %s\n", f32(d.x), f32(d.y),
                     f32(d.z), hp.x, hp.y, hp.z, n.x, n.y, n.z, u32(h.material), surface_flags2(u32(h.material)), inst, def ? ptr<const char>(def + 8) : "-");
    }
    f32 depth = (end.y - hp.y) * n.y;
    depth = std::fmaf(end.x - hp.x, n.x, depth);
    depth = std::fmaf(end.z - hp.z, n.z, depth);
    st(p, sub(ld(*p), mul(n, depth)));
    actor_note_hit2(c, &h);
    return 1;
}

// @gow2 00072f3c  (GOW1 push_object_walls 0x677b0) a push object's side walls around p: rays from p along the half
// extents A (right, row 0 x -size.x / 2) and B (front, -row 2 x size.z / 2) and their sums, then four more from p
// lifted by the box height (row 1 x +0x140), all in one level query of radius 48 at p raised half that height.
// Bits: 2 B - A, 4 -A - B, 8 A - B, 0x10 A + B, 0x20 B, 0x40 -A, 0x80 -B, 0x100 A; p follows the pushes.
u32 push_object_walls2(u8* c, engine::Vec4* p, u32 mask) {
    const V4 a = half_right(c);
    const V4 b = half_front(c);
    const V4 up = mul(row(c, 1), f32(f(c, 0x140)));
    const V4 centre = madd(up, 0.5f, ld(*p));
    const V4 na = neg(a), nb = neg(b);
    const V4 bma = add(b, na), bpa = add(b, a), amb = sub(a, b), namb = sub(na, b);
    body_query2(c, mask, body_report_wall2);
    const u32 level = g_006b9ce8;
    level_query_begin2(level, vec(centre), 48.0f);
    u32 r = body_ray2(c, p, vec(b)) ? 0x20 : 0;
    if (body_ray2(c, p, vec(bma))) r |= 2;
    if (body_ray2(c, p, vec(na))) r |= 0x40;
    if (body_ray2(c, p, vec(bpa))) r |= 0x10;
    if (body_ray2(c, p, vec(a))) r |= 0x100;
    if (body_ray2(c, p, vec(namb))) r |= 4;
    if (body_ray2(c, p, vec(amb))) r |= 8;
    if (body_ray2(c, p, vec(nb))) r |= 0x80;
    engine::Vec4 top = vec(add(up, ld(*p)));
    if (body_ray2(c, &top, vec(bpa))) r |= 0x10;
    if (body_ray2(c, &top, vec(bma))) r |= 2;
    if (body_ray2(c, &top, vec(amb))) r |= 8;
    if (body_ray2(c, &top, vec(namb))) r |= 4;
    level_query_end2(level);
    st(p, sub(ld(top), up));
    return r;
}

// @gow2 00068e50  (GOW1 body_wall_test 0x47b58) the body test of a creature on a wall (+0x168 0x20 without +0x16c
// 0x300): from a point lifted to the box's middle (+0x140 - size.y / 2 up row 1), rays to the side corners and edges
// of the box (half height, then a third of it); 0x40 the left side hit, 0x100 the right side. p moves with the pushes.
u32 body_wall_test2(u8* c, engine::Vec4* p, u32 mask) {
    const f32 sy = f(c, 0x124);
    const f32 lift_k = std::fmaf(sy, -0.5f, f32(f(c, 0x140)));
    const V4 up = row(c, 1);
    const V4 lift = mul(up, lift_k);
    const V4 r = half_right(c);
    V4 u = mul(mul(up, sy), 0.5f);
    body_query2(c, mask, nullptr);
    st(p, add(lift, ld(*p)));
    const u32 level = g_006b9ce8;
    level_query_begin2(level, *p, 32.0f);
    const V4 l = neg(r);
    u32 bits = body_ray2(c, p, vec(add(u, l))) ? 0x40 : 0;
    if (body_ray2(c, p, vec(add(r, u)))) bits |= 0x100;
    if (body_ray2(c, p, vec(u))) bits |= 0x40;
    if (body_ray2(c, p, vec(sub(l, u)))) bits |= 0x40;
    if (body_ray2(c, p, vec(sub(r, u)))) bits |= 0x100;
    if (body_ray2(c, p, vec(neg(u)))) bits |= 0x40;
    u = mul(u, 0.333333f);
    if (body_ray2(c, p, vec(add(l, u)))) bits |= 0x40;
    if (body_ray2(c, p, vec(add(r, u)))) bits |= 0x100;
    if (body_ray2(c, p, vec(sub(l, u)))) bits |= 0x40;
    if (body_ray2(c, p, vec(sub(r, u)))) bits |= 0x100;
    level_query_end2(level);
    st(p, sub(ld(*p), lift));
    return bits;
}

// @gow2 00069354  (GOW1 body_ray_pair 0x48060) rays to two corners (a, b) and then to the middle of the edge between
// them, that edge first clipped by the level from both ends; nonzero: one of the three hit
u32 body_ray_pair2(u8* c, engine::Vec4* p, engine::Vec4 a, engine::Vec4 b) {
    const u32 r1 = body_ray2(c, p, a);
    const u32 r2 = body_ray2(c, p, b);
    V4 pa = add(ld(*p), ld(a));
    V4 pb = add(ld(*p), ld(b));
    const u32 level = g_006b9ce8;
    if (level_hit_segment2(level, vec(pa), vec(pb)) != 0) pa = ld(coll_hit2().point);
    if (level_hit_segment2(level, vec(pb), vec(pa)) != 0) pb = ld(coll_hit2().point);
    const V4 mid = madd(sub(pb, pa), 0.5f, pa);
    const u32 r3 = body_ray2(c, p, vec(sub(mid, ld(*p))));
    return r1 | r3 | r2;
}

// @gow2 000695e0  (GOW1 creature_body_test 0x482ec; one function to 0x6a268, work/gow2/functions_manual.tsv) the body
// against the world: rays from p (and for most motions from p lifted by +0x140 along row 1) to the box's corners and
// sides, pushing p out of what they hit, the query around the box's middle (radius 32, report body_report_wall2).
//   on the ground (+0x168 & 0x30 clear):
//     under a ceiling (+0x168 0x800, new in GOW2): from p raised by +0x140 - +0x134, the front edge as one clipped
//       pair and the back corners; p lowered back;
//     not `woken`: the front, its corners and the back corners (p left as the pushes moved it);
//     `woken`: the front edge as a clipped pair, the back corners, then from the lifted point the front corners
//       (jumping, +0x168 & 0x380: as one clipped pair, 0x20) and the back (0x80);
//   clinging (0x10 / 0x20) without +0x16c 0x200: the back corners and the sides, from p and from the lifted point;
//   with +0x16c 0x200 (a flat wall): the front corners and the sides, from p and from the lifted point.
// After a lifted pass p = the lifted point less the lift. On a wall (+0x168 0x20 without +0x16c 0x300) body_wall_test2.
u32 creature_body_test2(u8* c, engine::Vec4* p, u32 mask, s32 woken) {
    if ((u32(w(c, 0x168)) & 0x20) && (u32(w(c, 0x16c)) & 0x300) == 0) return body_wall_test2(c, p, mask);

    const f32 top = f(c, 0x140);
    const V4 up = row(c, 1);
    const V4 t = mul(up, top);
    const V4 mid = madd(t, 0.5f, ld(*p));
    const V4 f0 = half_front(c);
    const V4 r = half_right(c);
    body_query2(c, mask, body_report_wall2);
    const u32 level = g_006b9ce8;
    level_query_begin2(level, vec(mid), 32.0f);
    const V4 fr = add(f0, r), fl = add(f0, neg(r)), bl = add(neg(f0), neg(r)), br = add(neg(f0), r);

    u32 bits;
    engine::Vec4 lifted;
    const u32 st0 = w(c, 0x168);
    if ((st0 & 0x30) == 0) {
        if (st0 & 0x800) {
            const V4 k = mul(up, f32(f(c, 0x140)) - f32(f(c, 0x134)));
            engine::Vec4 raised;
            st(&raised, add(k, ld(*p)));
            bits = body_ray_pair2(c, &raised, vec(fr), vec(fl)) ? 0x20 : 0;
            if (body_ray2(c, &raised, vec(bl))) bits |= 0x04;
            if (body_ray2(c, &raised, vec(br))) bits |= 0x08;
            st(p, sub(ld(raised), k));
            level_query_end2(level);
            return bits;
        }
        if (woken == 0) {
            bits = body_ray2(c, p, vec(f0)) ? 0x20 : 0;
            if (body_ray2(c, p, vec(fl))) bits |= 0x02;
            if (body_ray2(c, p, vec(fr))) bits |= 0x10;
        } else {
            bits = body_ray_pair2(c, p, vec(fr), vec(fl)) ? 0x20 : 0;
        }
        if (body_ray2(c, p, vec(bl))) bits |= 0x04;
        if (body_ray2(c, p, vec(br))) bits |= 0x08;
        if (woken == 0) {
            level_query_end2(level);
            return bits;
        }
        st(&lifted, add(t, ld(*p)));
        if ((u32(w(c, 0x168)) & 0x380) == 0) {
            if (body_ray2(c, &lifted, vec(fr))) bits |= 0x10;
            if (body_ray2(c, &lifted, vec(fl))) bits |= 0x02;
        } else if (body_ray_pair2(c, &lifted, vec(fr), vec(fl))) {
            bits |= 0x20;
        }
        if (body_ray2(c, &lifted, vec(neg(f0)))) bits |= 0x80;
    } else if ((u32(w(c, 0x16c)) & 0x200) == 0) {
        bits = body_ray2(c, p, vec(bl)) ? 0x04 : 0;
        if (body_ray2(c, p, vec(br))) bits |= 0x08;
        if (body_ray2(c, p, vec(neg(r)))) bits |= 0x40;
        if (body_ray2(c, p, vec(r))) bits |= 0x100;
        st(&lifted, add(t, ld(*p)));
        if (body_ray2(c, &lifted, vec(bl))) bits |= 0x04;
        if (body_ray2(c, &lifted, vec(br))) bits |= 0x08;
        if (body_ray2(c, &lifted, vec(neg(r)))) bits |= 0x40;
        if (body_ray2(c, &lifted, vec(r))) bits |= 0x100;
    } else {
        bits = body_ray2(c, p, vec(fr)) ? 0x10 : 0;
        if (body_ray2(c, p, vec(fl))) bits |= 0x02;
        if (body_ray2(c, p, vec(r))) bits |= 0x100;
        if (body_ray2(c, p, vec(neg(r)))) bits |= 0x40;
        st(&lifted, add(t, ld(*p)));
        if (body_ray2(c, &lifted, vec(fr))) bits |= 0x10;
        if (body_ray2(c, &lifted, vec(fl))) bits |= 0x02;
        if (body_ray2(c, &lifted, vec(r))) bits |= 0x100;
        if (body_ray2(c, &lifted, vec(neg(r)))) bits |= 0x40;
    }
    st(p, sub(ld(lifted), t));   // NB (p + t) - t: p may move by a rounding step even when nothing hit
    level_query_end2(level);
    return bits;
}

// @gow2 0006a7d0  (GOW1 creature_water_test 0x4a3dc; GOW2 has no unused r7 word, `keep` is the only int) water (surface
// flags 0x02000002) at p: one segment from above p (by h, plus twice the move from `from`, at least 6.4) down to below
// its feet (+0x134 under p). The surface height goes to +0x250, the material / group to +0x25c / +0x268 (no hit: the
// default height of 0x56bc90 +0x28, 0, 0). With `keep` 0: 1 while p is at least `h` under the surface (rising: at it or
// under; else: not above it). With `keep`: p.y goes to `h` under the surface (unless +0x168 bit 7 is clear and p is not
// deeper) and the vertical speed (+0xe4) stops: 1.
u32 creature_water_test2(u8* c, engine::Vec4* p, engine::Vec4 from, f32 h, u32 keep) {
    const f32 py = p->y;
    const f32 dy = py - f32(from.y);
    const f32 dx = f32(p->x) - f32(from.x);
    const f32 dz = f32(p->z) - f32(from.z);
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    const f32 ext = len > 3.2f ? len + len : 6.4f;
    const f32 top = py + h;
    const f32 feet = py - f32(f(c, 0x134));
    const f32 x0 = f32(p->x) + 0.0f, z0 = f32(p->z) + 0.0f, w0 = f32(p->w) + 0.0f;
    f32 bottom = top - ext;
    if (bottom > feet) bottom = feet;
    const engine::Vec4 a{x0 + 0.0f, top + ext, z0 + 0.0f, w0 + 0.0f};
    const engine::Vec4 b{x0, bottom, z0, w0};
    CollQuery2& q = coll_query2();
    q._00 = 0xfe14e008u;
    q._20 = 0;
    q.mask = 0xfdfffffdu;
    q.flags = 2;
    q._10[1] = u32(w(c, 4));
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q.data = 0;
    if (level_hit_segment2(u32(g_006b9ce8), a, b) == 0) {
        f(c, 0x250) = f32(*reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28));
        w(c, 0x268) = 0;
        w(c, 0x25c) = 0;
        return 0;
    }
    const CollHit2& hit = coll_hit2();
    const u32 mat = hit.material;
    // (the PS3 reads the flags before knowing there is a material; a hit always has one)
    if (!(surface_flags2(mat) & 0x02000002u)) return 0;
    const f32 surface = hit.point.y;
    f(c, 0x250) = surface;
    w(c, 0x25c) = mat;
    w(c, 0x268) = u32(hit.shape) != 0 ? u32(w(p8(hit.shape), 0x48)) : 0u;
    const f32 y = surface - h;
    if (keep == 0) {
        if (!(f32(f(c, 0xe4)) <= 0.0f)) return (y <= f32(p->y)) ? 1 : 0;
        return (y < f32(p->y)) ? 0 : 1;
    }
    if (!(u32(w(c, 0x168)) & 0x80) && f32(p->y) <= y) return 0;
    p->y = y;
    w(c, 0xe4) = 0;
    return 1;
}

}  // namespace gowc::game
