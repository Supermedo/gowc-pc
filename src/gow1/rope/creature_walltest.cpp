// SuperMedo God of War Collection PC - decompiled GOW1: the creature's wall and ground tests (0x48060-0x4e5f8,
// ) and the body-against-world helpers they share (0x46c2c-0x46dd0, 0x4798c, 0x47b58). They test the
// actor's body box against the level's collision shapes and return contact bits; the shape that was hit is
// noted in the actor (PhysActor +0x1fc normal, +0x220 material, +0x22c group, +0x238 instance, +0x23c joint).
//
// The body box: size.x wide (row 0), size.y tall (row 1), size.z deep (row 2; the actor faces -row 2), its
// base at the actor's position; point.y is the height of the point the tests treat as the actor's position.
// Body test bits (creature_body_test): 0x02 front left, 0x04 back left, 0x08 back right, 0x10 front right,
// 0x20 front, 0x40 left, 0x80 back (the upper ring), 0x100 right, 0x400 pushed out of another actor.
#include <cmath>
#include "gow1/rope/creature.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/model.h"
#include "gow1/render/view.h"
#include "gow1/engine/coll_query.h"

extern "C" {
// not decompiled yet
// the closest points of segments a0-a1 and b0-b1: their distance, the parameters and the points
extern gowc::be<gowc::u32> g_00563984;   // the default level
extern gowc::be<gowc::u32> g_00539c3c;   // offset of "bitfield0" in a collision material record
extern gowc::be<gowc::u32> g_00539c40;   // offset of "bitfield1"
extern gowc::be<gowc::u32> g_00539c54;   // offset of "Damage"
extern gowc::be<gowc::u32> g_00539c58;   // offset of "AIDamage"
extern gowc::be<gowc::u32> g_00539c60;   // offset of "SheetFX"
extern gowc::bep<void> g_0053a6b4;        // the object handle table
extern gowc::u8 g_0052bbc0[0x2c];         // +0x28: the default water height (PhysActor +0x21c)
}

namespace gowc::engine {
extern CollQuery g_coll_query;   // 0x563988 collision.cpp
extern CollHit g_coll_hit;       // 0x5639b0
}

namespace gowc::rope {

using engine::Actor;
using engine::CollHit;
using engine::CollQuery;
using engine::PhysActor;
using engine::Vec4;
using engine::g_coll_hit;
using engine::g_coll_query;

BodyPush g_body_push;   // @gow1 0053a070

namespace {

// native float vectors for the arithmetic (every operation stays single precision, as the PPU's)
struct V4 {
    f32 x, y, z, w;
};
V4 ld(const Vec4& v) { return {v.x, v.y, v.z, v.w}; }
Vec4 vec(const V4& v) { return Vec4{v.x, v.y, v.z, v.w}; }
void st(Vec4* d, const V4& v) {
    d->x = v.x;
    d->y = v.y;
    d->z = v.z;
    d->w = v.w;
}
V4 add(const V4& a, const V4& b) { return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; }
V4 sub(const V4& a, const V4& b) { return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w}; }
V4 neg(const V4& a) { return {-a.x, -a.y, -a.z, -a.w}; }
V4 mul(const V4& a, f32 k) { return {a.x * k, a.y * k, a.z * k, a.w * k}; }
// m * k + a, fused (fmadds)
V4 madd(const V4& m, f32 k, const V4& a) {
    return {std::fmaf(m.x, k, a.x), std::fmaf(m.y, k, a.y), std::fmaf(m.z, k, a.z), std::fmaf(m.w, k, a.w)};
}
V4 row_of(const engine::Mat4& m, int r) { return {m.m[r * 4 + 0], m.m[r * 4 + 1], m.m[r * 4 + 2], m.m[r * 4 + 3]}; }
V4 row(const Actor* a, int r) { return row_of(a->xf, r); }
void set_row(engine::Mat4* m, int r, const V4& v) {
    m->m[r * 4 + 0] = v.x;
    m->m[r * 4 + 1] = v.y;
    m->m[r * 4 + 2] = v.z;
    m->m[r * 4 + 3] = v.w;
}
// the body's half extents: right = (row 0 * -size.x) / 2, front = (-row 2 * size.z) / 2, back = -front
V4 half_right(const Actor* a) { return mul(mul(row(a, 0), -f32(a->size.x)), 0.5f); }
V4 half_front(const Actor* a) { return mul(mul(neg(row(a, 2)), f32(a->size.z)), 0.5f); }
V4 half_back(const Actor* a) { return mul(mul(row(a, 2), f32(a->size.z)), 0.5f); }

// the query filter of the body tests: the actor's own instance skipped, its +0x240 / +0x244 bits mixed in
void body_query(Actor* c, u32 mask, u32 base, s32 (*report)()) {
    PhysActor* p = static_cast<PhysActor*>(c);
    CollQuery& q = g_coll_query;
    q._00 = ~(u32(p->_240) | 0x006b1ff3u);
    q.mask = mask | (u32(p->_244) & 0x04300000u) | base;
    q.flags = 2;
    q._10[1] = addr_of(c->instance.get());
    q.report = report;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[5] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
}
void body_query_setup(Actor* c, u32 mask) { body_query(c, mask, 0x01010042u, nullptr); }

u32 bitfield0(u32 material) { return *ptr<be<u32>>(material + u32(g_00539c3c)); }
u32 bitfield1(u32 material) { return *ptr<be<u32>>(material + u32(g_00539c40)); }

}  // namespace

// @gow1 00046c2c  the actor stands on / runs into the hit's material: a material with Damage (the player,
// state bit 31) or AIDamage (others) hurts it through slot 21 (the amount, the hit normal, the SheetFX value)
void actor_note_hit(Actor* a, CollHit* hit) {
    const u32 mat = hit->material;
    if (mat == 0) return;
    const u32 field = s32(u32(a->state)) < 0 ? u32(g_00539c54) : u32(g_00539c58);
    const s32 damage = *ptr<be<s32>>(mat + field);
    if (damage == 0) return;
    const s32 fx = *ptr<be<s32>>(mat + u32(g_00539c60));
    reinterpret_cast<void (*)(Actor*, f32, Vec4, s32, u32)>(a->vt.get()[21])(a, f32(f64(damage)), hit->normal, fx,
                                                                            0);
}

// @gow1 00046d14  a segment test's report: a material with bitfield0 bit 6 sets g_body_push.flag and is
// ignored; anything else counts
s32 body_report_mark() {
    s32 r = 0;
    const u32 mat = g_coll_hit.material;
    if (mat != 0 && (bitfield0(mat) & 0x40)) {
        g_body_push.flag = 1;
        r = engine::kCollContinue;
    }
    return r & 0xb;
}

// @gow1 00046d64  an empty function (no callers)
void walltest_nop() {}

// @gow1 00046d6c  the body test's report: contacts facing up (normal.y >= 0.5) are floor, not wall, and are
// ignored, unless the material has bitfield0 bit 5 (always a wall)
s32 body_report_wall() {
    s32 r = engine::kCollContinue;
    const u32 mat = g_coll_hit.material;
    if (mat != 0 && (bitfield0(mat) & 0x20)) return 0;
    if (!(f32(g_coll_hit.normal.y) >= 0.5f)) r = 0;
    return r & 0xb;
}

// @gow1 00046dd0  pushes p (the actor's position) out of the other actors' bodies (as capsules, see
// body_push_report); the actor it is tied to (state bit 14: +0x174, bit 15: +0x178) is skipped.
// 0x400: it was pushed.
u32 body_push_test(Actor* c, Vec4* p) {
    BodyPush& g = g_body_push;
    g.skip = nullptr;
    g.actor = c;
    const u32 st0 = c->state;
    if (st0 & 0x4000) {
        g.skip = c->link.get();
    } else if (st0 & 0x8000) {
        g.skip = c->link2.get();
    }
    const f32 py = c->point.y;
    const V4 up = row(c, 1);
    const V4 lift = mul(up, py);
    st(&g.base, sub(ld(*p), lift));
    const f32 r = f32(c->size.x) * 0.5f;
    const f32 half_h = f32(c->size.y) * 0.5f;
    g.radius = r;
    g.height = c->size.y;
    CollQuery& q = g_coll_query;
    q.report = body_push_report;
    q._10[5] = 0;
    q._00 = 3;
    q._10[1] = addr_of(c->instance.get());
    q.mask = 0;
    q.flags = 0;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    const V4 centre = madd(up, half_h, ld(g.base));
    u32 res = 0;
    if (gowc::engine::level_touch_bounds(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(centre), half_h + r) != 0) {
        res = 0x400;
        st(p, add(lift, ld(g.base)));
    }
    return res & 0x400;
}

// @gow1 0004798c  a segment from p to p + d against the collected shapes. A hit on the actor's tied actor's
// instance does not count; otherwise p is pushed back along the hit normal by how far the end went past the
// surface, the hit is noted (actor_note_hit) and the result is 1. The caller sets up the query.
u32 body_ray(Actor* c, Vec4* p, Vec4 d) {
    const V4 end = add(ld(*p), ld(d));
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), *p, vec(end)) == 0) return 0;
    if (Actor* tied = c->link.get()) {
        if (addr_of(g_coll_hit.instance.get()) == addr_of(tied->instance.get())) return 0;
    }
    const V4 n = ld(g_coll_hit.normal);
    const V4 h = ld(g_coll_hit.point);
    f32 depth = (end.y - h.y) * n.y;
    depth = std::fmaf(end.x - h.x, n.x, depth);
    depth = std::fmaf(end.z - h.z, n.z, depth);
    st(p, sub(ld(*p), mul(n, depth)));
    actor_note_hit(c, &g_coll_hit);
    return 1;
}

// @gow1 00047b58  the body test of an actor on a wall (state bit 5 without bits 20 / 21): from a point
// lifted to the box's middle (+0x138 - size.y / 2 up row 1), rays to the side corners and edges of the box
// (half height, then a third of it); 0x40 the left side hit, 0x100 the right side. p moves with the pushes.
u32 body_wall_test(Actor* c, Vec4* p, u32 mask) {
    const f32 sy = c->size.y;
    const f32 lift_k = std::fmaf(sy, -0.5f, f32(c->_138));
    body_query(c, mask, 0x00010042u, nullptr);
    const V4 up = row(c, 1);
    const V4 lift = mul(up, lift_k);
    const V4 r = half_right(c);
    V4 u = mul(mul(up, sy), 0.5f);
    const V4 l = neg(r);
    st(p, add(lift, ld(*p)));
    const u32 level = g_00563984;
    gowc::engine::level_query_begin(gowc::ptr<gowc::engine::ObjClass>(level), *p, 32.0f);
    u32 bits = body_ray(c, p, vec(add(u, l))) ? 0x40 : 0;
    if (body_ray(c, p, vec(add(r, u)))) bits |= 0x100;
    if (body_ray(c, p, vec(u))) bits |= 0x40;
    if (body_ray(c, p, vec(sub(l, u)))) bits |= 0x40;
    if (body_ray(c, p, vec(sub(r, u)))) bits |= 0x100;
    if (body_ray(c, p, vec(neg(u)))) bits |= 0x40;
    u = mul(u, 0.333333f);
    if (body_ray(c, p, vec(add(l, u)))) bits |= 0x40;
    if (body_ray(c, p, vec(add(r, u)))) bits |= 0x100;
    if (body_ray(c, p, vec(sub(l, u)))) bits |= 0x40;
    if (body_ray(c, p, vec(sub(r, u)))) bits |= 0x100;
    gowc::engine::level_query_end(gowc::ptr<gowc::engine::ObjClass>(level));
    st(p, sub(ld(*p), lift));
    return bits;
}

// @gow1 00048060  (GOW2: body_ray_pair2 0x69354 in src/gow2/game/creature_body2.cpp) rays to two corners (a, b) and then to the middle of the edge between them, that edge
// first clipped by the level from both ends; nonzero: one of the three hit
u32 body_ray_pair(Actor* c, Vec4* p, Vec4 a, Vec4 b) {
    const u32 r1 = body_ray(c, p, a);
    const u32 r2 = body_ray(c, p, b);
    V4 pa = add(ld(*p), ld(a));
    V4 pb = add(ld(*p), ld(b));
    const u32 level = g_00563984;
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), vec(pa), vec(pb)) != 0) pa = ld(g_coll_hit.point);
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), vec(pb), vec(pa)) != 0) pb = ld(g_coll_hit.point);
    const V4 mid = madd(sub(pb, pa), 0.5f, pa);
    const u32 r3 = body_ray(c, p, vec(sub(mid, ld(*p))));
    return r2 | r1 | r3;
}

// @gow1 000482ec  the body against the world: rays from p (and, for most kinds, from p lifted by +0x138
// along row 1) to the box's corners and sides, pushing p out of what they hit. Which rays depends on the
// motion: on the ground (state & 0x30 clear) the front, its corners and the back corners (`woken`: the front
// edge as one clipped pair, plus an upper ring of front corners and back); clinging (bit 4 or 5, bit 21
// clear) the back corners and the sides; bit 21 (a flat wall) the front corners and the sides. An actor on a
// wall (bit 5 without bits 20 / 21) uses body_wall_test instead. The bits are listed at the top of the file.
u32 creature_body_test(Actor* c, Vec4* p, u32 mask, s32 woken) {
    const u32 st0 = c->state;
    if ((st0 & 0x20) && !(st0 & 0x00300000)) return body_wall_test(c, p, mask);

    const f32 top = c->_138;
    const V4 up = row(c, 1);
    const V4 t = mul(up, top);
    const V4 mid = madd(t, 0.5f, ld(*p));
    const V4 r = half_right(c);
    const V4 f = half_front(c);
    body_query(c, mask, 0x00010042u, body_report_wall);
    const u32 level = g_00563984;
    gowc::engine::level_query_begin(gowc::ptr<gowc::engine::ObjClass>(level), vec(mid), 32.0f);
    const V4 fl = add(f, neg(r)), fr = add(f, r), bl = add(neg(f), neg(r)), br = add(neg(f), r);

    u32 bits;
    Vec4 lifted;
    const u32 st1 = c->state;
    if ((st1 & 0x30) == 0) {
        if (woken == 0) {
            bits = body_ray(c, p, vec(f)) ? 0x20 : 0;
            if (body_ray(c, p, vec(fl))) bits |= 0x02;
            if (body_ray(c, p, vec(fr))) bits |= 0x10;
        } else {
            bits = body_ray_pair(c, p, vec(fr), vec(fl)) ? 0x20 : 0;
        }
        if (body_ray(c, p, vec(bl))) bits |= 0x04;
        if (body_ray(c, p, vec(br))) bits |= 0x08;
        st(&lifted, add(t, ld(*p)));
        if (woken != 0) {
            if (body_ray(c, &lifted, vec(fr))) bits |= 0x10;
            if (body_ray(c, &lifted, vec(fl))) bits |= 0x02;
            if (body_ray(c, &lifted, vec(neg(f)))) bits |= 0x80;
        }
    } else if ((st1 & 0x00200000) == 0) {
        bits = body_ray(c, p, vec(bl)) ? 0x04 : 0;
        if (body_ray(c, p, vec(br))) bits |= 0x08;
        if (body_ray(c, p, vec(neg(r)))) bits |= 0x40;
        if (body_ray(c, p, vec(r))) bits |= 0x100;
        st(&lifted, add(t, ld(*p)));
        if (body_ray(c, &lifted, vec(bl))) bits |= 0x04;
        if (body_ray(c, &lifted, vec(br))) bits |= 0x08;
        if (body_ray(c, &lifted, vec(neg(r)))) bits |= 0x40;
        if (body_ray(c, &lifted, vec(r))) bits |= 0x100;
    } else {
        bits = body_ray(c, p, vec(fr)) ? 0x10 : 0;
        if (body_ray(c, p, vec(fl))) bits |= 0x02;
        if (body_ray(c, p, vec(r))) bits |= 0x100;
        if (body_ray(c, p, vec(neg(r)))) bits |= 0x40;
        st(&lifted, add(t, ld(*p)));
        if (body_ray(c, &lifted, vec(fr))) bits |= 0x10;
        if (body_ray(c, &lifted, vec(fl))) bits |= 0x02;
        if (body_ray(c, &lifted, vec(r))) bits |= 0x100;
        if (body_ray(c, &lifted, vec(neg(r)))) bits |= 0x40;
    }
    gowc::engine::level_query_end(gowc::ptr<gowc::engine::ObjClass>(level));
    st(p, sub(ld(lifted), t));   // NB (p + t) - t: p may move by a rounding step even when nothing hit
    return bits;
}

// @gow1 00048d90  the head against a ceiling: segments from below the head (as far down as the move from
// `from` plus the point height, at most size.y - point.y - 1) up to above it, through the box's corners
// (on the ground: the middle and the four corners; clinging: the back corners and the sides). The first
// hit facing down (cos < -0.1 against row 1, written to *dot) that is below the head lowers p.y so the head
// fits: 1.
u32 creature_ceiling_test(Actor* c, Vec4* p, Vec4 from, u32 mask, be<f32>* dot) {
    const f32 pt = c->point.y;
    const f32 sy = c->size.y;
    const f32 reach = pt + std::fabs(f32(p->y) - f32(from.y));
    f32 down = (sy - pt) - 1.0f;
    if (!(reach > down)) down = reach;
    const V4 up = row(c, 1);
    const f32 base_k = sy - (down + pt);
    const V4 r = half_right(c);
    const V4 g = half_back(c);
    const V4 gr_p = add(g, r), gr_m = add(g, neg(r));
    const V4 s = madd(up, base_k, ld(*p));   // the segments' start
    const V4 e = madd(up, down + reach, s);  // their ends' centre
    V4 ends[5];
    int n;
    if (u32(c->state) & 0x30) {
        n = 4;
        ends[0] = add(gr_m, e);
        ends[1] = add(gr_p, e);
        ends[2] = add(r, e);
        ends[3] = sub(e, r);
    } else {
        n = 5;
        const V4 b = mul(mul(neg(row(c, 2)), f32(c->size.z)), 0.5f);
        ends[0] = e;
        ends[1] = add(add(neg(r), b), e);
        ends[2] = add(add(r, b), e);
        ends[3] = add(gr_m, e);
        ends[4] = add(gr_p, e);
    }
    body_query_setup(c, mask);
    const u32 level = g_00563984;
    gowc::engine::level_query_begin(gowc::ptr<gowc::engine::ObjClass>(level), *p, 40.0f);
    u32 ok = 0;
    for (int i = 0; i < n; ++i) {
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), vec(s), vec(ends[i])) == 0) continue;
        f32 cs = f32(g_coll_hit.normal.y) * up.y;
        cs = std::fmaf(f32(g_coll_hit.normal.x), up.x, cs);
        cs = std::fmaf(f32(g_coll_hit.normal.z), up.z, cs);
        *dot = cs;
        actor_note_hit(c, &g_coll_hit);
        if (f32(*dot) >= -0.1f) continue;
        const f32 y = pt + (f32(g_coll_hit.point.y) - sy);
        if (!(f32(p->y) > y)) continue;
        p->y = y;
        ok = 1;
        break;
    }
    gowc::engine::level_query_end(gowc::ptr<gowc::engine::ObjClass>(level));
    return ok;
}

// @gow1 00049370  the feet on the ground: segments from above p (by the move from `from`, at least 3.2, less
// the point height) down to below it through the box's sole (on the ground: the middle, the front and back
// quarter corners; clinging: the back's outer corners and the quarter sides). The first hit decides: facing
// up (cos > 0.1 against row 1, written to *dot) it is the ground: noted in the actor, p.y set on it, the
// velocity loses its part into the ground (and any upward speed): 1. Either way the hit is noted
// (actor_note_hit).
u32 creature_ground_test(Actor* c, Vec4* p, Vec4 from, u32 mask, be<f32>* dot) {
    PhysActor* pa = static_cast<PhysActor*>(c);
    const V4 p0 = ld(*p);
    const f32 dy = p0.y - f32(from.y);
    const f32 dx = p0.x - f32(from.x);
    const f32 dz = p0.z - f32(from.z);
    const f32 pt = c->point.y;
    f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (!(len > 3.2f)) len = 3.2f;
    f32 k = len - pt;
    if (k <= 0.0f) k = 0.0f;
    const V4 up = row(c, 1);
    const V4 g = half_back(c);
    const V4 q = mul(half_right(c), 0.5f);   // a quarter of the width
    const V4 s = madd(up, k, p0);
    const V4 e = sub(p0, mul(up, len + pt));
    V4 ends[5];
    int n;
    if (u32(c->state) & 0x30) {
        n = 4;
        const V4 q2 = add(q, q);
        ends[0] = add(sub(g, q2), e);
        ends[1] = add(add(g, q2), e);
        ends[2] = add(q, e);
        ends[3] = sub(e, q);
    } else {
        n = 5;
        const V4 b = mul(mul(neg(row(c, 2)), f32(c->size.z)), 0.5f);
        ends[0] = e;
        ends[1] = add(add(b, neg(q)), e);
        ends[2] = add(add(g, neg(q)), e);
        ends[3] = add(add(g, q), e);
        ends[4] = add(add(q, b), e);
    }
    body_query_setup(c, mask);
    const u32 level = g_00563984;
    gowc::engine::level_query_begin(gowc::ptr<gowc::engine::ObjClass>(level), *p, 32.0f);
    u32 ok = 0;
    for (int i = 0; i < n; ++i) {
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), vec(s), vec(ends[i])) == 0) continue;
        f32 cs = up.y * f32(g_coll_hit.normal.y);
        cs = std::fmaf(up.x, f32(g_coll_hit.normal.x), cs);
        cs = std::fmaf(up.z, f32(g_coll_hit.normal.z), cs);
        *dot = cs;
        if (cs > 0.1f) {
            const u32 group = g_coll_hit.group;
            pa->_22c = group;
            pa->_220 = u32(g_coll_hit.material);
            pa->_1fc = g_coll_hit.normal;
            if (group == 0) {
                pa->_23c = 0;
                pa->_238 = 0;
            }
            p->y = pt + f32(g_coll_hit.point.y);
            const V4 n4 = ld(pa->_1fc);
            V4 v = ld(c->vel);
            f32 into = n4.y * v.y;
            into = std::fmaf(n4.x, v.x, into);
            into = std::fmaf(n4.z, v.z, into);
            v = sub(v, mul(n4, into));
            st(&c->vel, v);
            if (v.y > 0.0f) c->vel.y = 0.0f;
            pa->_238 = addr_of(g_coll_hit.instance.get());
            pa->_23c = s32(u16(g_coll_hit.joint));
            ok = 1;
        }
        actor_note_hit(c, &g_coll_hit);
        break;
    }
    gowc::engine::level_query_end(gowc::ptr<gowc::engine::ObjClass>(level));
    return ok;
}

// @gow1 0004b008  body_push_test's report: the shape's owner is an actor (the first live handle in its
// instance's list) that is not the skipped one and whose animation flags have bit 1. Both bodies are taken
// as capsules (radius size.x / 2, standing size.y tall; the other's base at its transformed point); when
// they overlap the base is pushed apart by the overlap: straight apart (bodies on the ground, or the
// pushing actor in states 0x4c), along row 1 (bit 22: only while below the other's base), along row 0
// (bits 4 / 20 / 21) or both (bit 5). Another actor in states 0x4c is not pushed against. Returns 0 to go
// on, kCollContinue to ignore the contact.
s32 body_push_report() {
    constexpr s32 kIgnore = engine::kCollContinue & 0xb;
    const u32 inst = addr_of(g_coll_hit.instance.get());
    const u32 list = *ptr<be<u32>>(inst + 0xf4);
    u32 h = 0;
    if (list != 0) {
        for (u32 node = *ptr<be<u32>>(list); node != list; node = *ptr<be<u32>>(node)) {
            const u32 v = *ptr<be<u32>>(node + 8);
            if ((v & 0xe0000000u) == 0) {
                h = v;
                break;
            }
        }
    }
    if (h & 0xe0000000u) return kIgnore;
    const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12;
    if (u32(*ptr<be<u32>>(e)) != h) return kIgnore;
    Actor* o = ptr<Actor>(u32(*ptr<be<u32>>(e + 8)));
    BodyPush& g = g_body_push;
    if (o == nullptr || o == g.skip.get()) return kIgnore;
    const u32 anim = addr_of(reinterpret_cast<void* (*)(Actor*)>(o->vt.get()[12])(o));
    u32 aflags;
    if (*ptr<be<u32>>(anim + 0x4c) != 0) {
        aflags = ptr<u8>(u32(*ptr<be<u32>>(anim + 0x54)))[0x12];
    } else {
        aflags = *ptr<be<u16>>(u32(*ptr<be<u32>>(anim + 0x3c)) + 0x34);
    }
    if (!(aflags & 2)) return kIgnore;

    // the other actor's base: its position, or its point (x / z) in its frame
    V4 qb;
    const f32 opx = o->point.x, opz = o->point.z;
    if (opx == 0.0f && opz == 0.0f) {
        qb = row(o, 3);
    } else {
        const V4 r0 = row(o, 0), r1 = row(o, 1), r2 = row(o, 2), r3 = row(o, 3);
        V4 a = madd(r0, opx, mul(r1, 0.0f));
        a = madd(r2, opz, a);
        a = madd(r3, 0.0f, a);
        qb = add(a, r3);
    }
    const f32 orad = f32(o->size.x) * 0.5f;
    const V4 base = ld(g.base);
    const f32 r = g.radius;
    const Vec4 a0{base.x + 0.0f, r + base.y, base.z + 0.0f, base.w + 0.0f};
    const Vec4 a1{base.x + 0.0f, base.y + (f32(g.height) - r), base.z + 0.0f, base.w + 0.0f};
    const Vec4 b0{qb.x + 0.0f, qb.y + orad, qb.z + 0.0f, qb.w + 0.0f};
    const Vec4 b1{qb.x + 0.0f, qb.y + (f32(o->size.y) - orad), qb.z + 0.0f, qb.w + 0.0f};
    f32 s, t;
    Vec4 on_a, on_b;
    const f32 d = gowc::engine::segment_closest_points(a0, a1, b0, b1, &s, &t, &on_a, &on_b);
    const f32 lim = orad + r;
    if (!(d < lim)) return kIgnore;

    const V4 ca = ld(on_a), cb = ld(on_b);
    const f32 ddx = ca.x - cb.x, ddy = ca.y - cb.y, ddz = ca.z - cb.z;
    // the direction between the closest points, normalized when it has a length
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
    Actor* me = g.actor.get();
    const u32 st0 = me->state;
    const f32 k = lim - d;
    if (st0 & 0x4c) {
        f32 nx, ny, nz;
        unit(nx, ny, nz);
        const f32 dw = ca.w - cb.w;
        g.base.x = std::fmaf(nx, k, f32(g.base.x));
        g.base.w = std::fmaf(dw, k, f32(g.base.w));
        g.base.y = std::fmaf(k, ny, f32(g.base.y));
        g.base.z = std::fmaf(k, nz, f32(g.base.z));
        return 0;
    }
    if (u32(o->state) & 0x4c) return kIgnore;

    V4 push = {0.0f, 0.0f, 0.0f, 0.0f};
    if ((st0 & 0x30) == 0) {
        f32 nx, ny, nz;
        unit(nx, ny, nz);
        const f32 dw = ca.w - cb.w;
        push = {k * nx, k * ny, k * nz, dw * k};
    } else if (st0 & 0x00400000) {
        if (!(f32(g.base.y) >= qb.y)) {
            f32 nx, ny, nz;
            unit(nx, ny, nz);
            const V4 m1 = row(me, 1);
            f32 a = m1.y * ny;
            a = std::fmaf(m1.x, nx, a);
            a = std::fmaf(m1.z, nz, a);
            a = a * k;
            push = mul(m1, a);
        }
    } else if ((st0 & 0x10) || (st0 & 0x00300000)) {
        f32 nx, ny, nz;
        unit(nx, ny, nz);
        const V4 m0 = row(me, 0);
        f32 a = m0.y * ny;
        a = std::fmaf(m0.x, nx, a);
        a = std::fmaf(m0.z, nz, a);
        a = a * k;
        push = mul(m0, a);
    } else if (st0 & 0x20) {
        const V4 m0 = row(me, 0), m1 = row(me, 1);
        f32 nx, ny, nz;
        unit(nx, ny, nz);
        f32 a = ny * m1.y;
        a = std::fmaf(nx, m1.x, a);
        a = std::fmaf(nz, m1.z, a);
        const f32 a1 = a * k;
        unit(nx, ny, nz);   // (the code normalizes the same vector a second time)
        f32 b = ny * m0.y;
        b = std::fmaf(m0.x, nx, b);
        b = std::fmaf(nz, m0.z, b);
        const f32 b2 = k * b;
        push.w = std::fmaf(a1, m1.w, b2 * m0.w);
        push.x = std::fmaf(a1, m1.x, m0.x * b2);
        push.y = std::fmaf(a1, m1.y, b2 * m0.y);
        push.z = std::fmaf(a1, m1.z, b2 * m0.z);
    }
    st(&g.base, add(ld(g.base), push));
    return 0;
}

// @gow1 00049ac4  fits a climber to a ladder: from p, two points step out sideways (left and right by row 0 *
// 2) as long as a segment forward (3/4 of the body depth along -row 2) still hits a material with bitfield0
// bit 4; p ends between the last left and right points that did.
void creature_ladder_fit(Actor* c, Vec4* p) {
    CollQuery& q = g_coll_query;
    q._10[5] = 0;
    q.mask = 0x00030042u;
    q._00 = 0xff94e00cu;
    q._10[1] = addr_of(c->instance.get());
    q.flags = 2;
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    const u32 level = g_00563984;
    gowc::engine::level_query_begin(gowc::ptr<gowc::engine::ObjClass>(level), *p, 48.0f);
    const V4 side = mul(mul(row(c, 0), 16.0f), 0.125f);
    const V4 fwd = mul(mul(neg(row(c, 2)), f32(c->size.z)), 0.75f);
    V4 left = ld(*p), right = left;
    bool left_done = false, right_done = false;
    auto on_ladder = [&](const V4& at) {
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), vec(at), vec(add(fwd, at))) == 0) return false;
        const u32 mat = g_coll_hit.material;
        return mat != 0 && (bitfield0(mat) & 0x10) != 0;
    };
    do {
        if (!left_done) {
            const V4 at = sub(left, side);
            if (on_ladder(at)) {
                left = at;
            } else {
                left_done = true;
            }
        }
        if (!right_done) {
            const V4 at = add(side, right);
            if (on_ladder(at)) {
                right = at;
            } else {
                right_done = true;
            }
        }
    } while (!left_done || !right_done);
    st(p, madd(sub(right, left), 0.5f, left));
    gowc::engine::level_query_end(gowc::ptr<gowc::engine::ObjClass>(level));
}

// @gow1 00049eb4  the feet of a creature on a wall or ladder: five segments down through the sole (the
// middle, then the front / back quarter corners), like creature_ground_test; every hit facing up (cos > 0.1
// against row 1) sets its bit (1 << segment) and the first one sets the ground: the hit noted in the actor,
// p.y on it, the vertical speed 0, *dot its cos.
u32 creature_feet_test(Actor* c, Vec4* p, Vec4 from, be<f32>* dot) {
    PhysActor* pa = static_cast<PhysActor*>(c);
    const V4 p0 = ld(*p);
    const f32 dy = p0.y - f32(from.y);
    const f32 dx = p0.x - f32(from.x);
    const f32 dz = p0.z - f32(from.z);
    const f32 pt = c->point.y;
    const V4 up = row(c, 1);
    f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (!(len > 3.2f)) len = 3.2f;
    f32 k = len - pt;
    if (k <= 0.0f) k = 0.0f;
    const V4 g = half_back(c);
    const V4 e = sub(p0, mul(up, len + pt));
    const V4 qr = mul(half_right(c), 0.5f);
    const V4 qp = add(qr, e), qm = sub(e, qr);
    const V4 ends[5] = {e, add(neg(g), qm), add(g, qm), add(g, qp), add(neg(g), qp)};
    CollQuery& q = g_coll_query;
    q._00 = 0xff94e00cu;
    q._10[5] = 0;
    q.mask = 0x00030042u;
    q.flags = 2;
    q._10[1] = addr_of(c->instance.get());
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    const V4 s = madd(up, k, p0);
    const u32 level = g_00563984;
    gowc::engine::level_query_begin(gowc::ptr<gowc::engine::ObjClass>(level), *p, 32.0f);
    u32 bits = 0;
    for (u32 i = 0; i < 5; ++i) {
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), vec(s), vec(ends[i])) == 0) continue;
        f32 cs = f32(g_coll_hit.normal.y) * up.y;
        cs = std::fmaf(f32(g_coll_hit.normal.x), up.x, cs);
        cs = std::fmaf(f32(g_coll_hit.normal.z), up.z, cs);
        if (cs <= 0.1f) continue;
        if (bits == 0) {
            const u32 group = g_coll_hit.group;
            pa->_220 = u32(g_coll_hit.material);
            pa->_22c = group;
            pa->_1fc = g_coll_hit.normal;
            if (group == 0) {
                pa->_238 = 0;
                pa->_23c = 0;
            }
            pa->_23c = s32(u16(g_coll_hit.joint));
            pa->_238 = addr_of(g_coll_hit.instance.get());
            p->y = pt + f32(g_coll_hit.point.y);
            c->vel.y = 0.0f;
            *dot = cs;
        }
        bits |= 1u << i;
    }
    gowc::engine::level_query_end(gowc::ptr<gowc::engine::ObjClass>(level));
    return bits;
}

// @gow1 0004a3dc  water (bitfield0 0x02000002) at p: one segment from above p (by h, plus twice the move
// from `from`, at least 6.4) down to below its feet. The surface height goes to +0x21c, the material / group
// to +0x228 / +0x234 (no hit: the default +0x21c, 0, 0). With `keep` 0: 1 while p is at least `h` under the
// surface (rising: at it or under; else: not above it). With `keep`: p.y goes to `h` under the surface
// (unless state bit 7 is clear and p is not deeper) and the vertical speed stops: 1. `unused` (r7) is not read.
u32 creature_water_test(Actor* c, Vec4* p, Vec4 from, f32 h, u32 unused, u32 keep) {
    (void)unused;
    PhysActor* pa = static_cast<PhysActor*>(c);
    const f32 py = p->y;
    const f32 dy = py - f32(from.y);
    const f32 dx = f32(p->x) - f32(from.x);
    const f32 dz = f32(p->z) - f32(from.z);
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    const f32 ext = len > 3.2f ? len + len : 6.4f;
    const f32 top = py + h;
    const f32 feet = py - f32(c->point.y);
    const f32 x0 = f32(p->x) + 0.0f, z0 = f32(p->z) + 0.0f, w0 = f32(p->w) + 0.0f;
    f32 bottom = top - ext;
    if (bottom > feet) bottom = feet;
    const Vec4 a{x0 + 0.0f, top + ext, z0 + 0.0f, w0 + 0.0f};
    const Vec4 b{x0, bottom, z0, w0};
    CollQuery& q = g_coll_query;
    q._00 = 0xff94e00cu;
    q._10[5] = 0;
    q.mask = 0xfdfffffdu;
    q.flags = 2;
    q._10[1] = addr_of(c->instance.get());
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), a, b) == 0) {
        pa->_21c = u32(*reinterpret_cast<const be<u32>*>(g_0052bbc0 + 0x28));
        pa->_234 = 0;
        pa->_228 = 0;
        return 0;
    }
    const u32 mat = g_coll_hit.material;
    // (the PS3 reads the flags before knowing there is a material; a hit always has one)
    if (mat == 0 || !(bitfield0(mat) & 0x02000002u)) return 0;
    const f32 surface = g_coll_hit.point.y;
    pa->_228 = mat;
    pa->_234 = u32(g_coll_hit.group);
    *reinterpret_cast<be<f32>*>(&pa->_21c) = surface;
    const f32 y = surface - h;
    if (keep == 0) {
        if (!(f32(c->vel.y) <= 0.0f)) return (y <= f32(p->y)) ? 1 : 0;
        return (y < f32(p->y)) ? 0 : 1;
    }
    if (!(u32(c->state) & 0x80) && !(f32(p->y) > y)) return 0;
    p->y = y;
    c->vel.y = 0.0f;
    return 1;
}

// @gow1 0004a6a8  a wall to climb onto: a segment from the body's top front edge (size.y above p, size.y
// forward) forward by size.z / 2 + size.y must hit a material with bitfield0 bit 3 or 4, and the point half
// the body depth out from that wall must be reachable from p. Then p moves there and the wall's group /
// material / normal go to +0x230 / +0x224 / +0x20c: 9. Else 0.
u32 creature_climb_test(Actor* c, Vec4* p) {
    PhysActor* pa = static_cast<PhysActor*>(c);
    const f32 sy = c->size.y;
    const V4 up = row(c, 1), r2 = row(c, 2);
    const V4 u = mul(up, sy);
    const f32 reach = std::fmaf(f32(c->size.z), 0.5f, sy);
    const V4 p0 = ld(*p);
    const V4 a = {std::fmaf(sy, -r2.x, -u.x) + p0.x, std::fmaf(sy, -r2.y, -u.y) + p0.y,
                  std::fmaf(sy, -r2.z, -u.z) + p0.z, std::fmaf(sy, -r2.w, -u.w) + p0.w};
    const V4 b = madd(r2, reach, a);
    CollQuery& q = g_coll_query;
    q._10[5] = 0;
    q._00 = 0xff94e00cu;
    q.mask = u32(pa->_244) | 0x09030042u;
    q.flags = 2;
    q._10[1] = addr_of(c->instance.get());
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    const u32 level = g_00563984;
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), vec(a), vec(b)) == 0) return 0;
    const u32 mat = g_coll_hit.material;
    if (mat == 0 || !(bitfield0(mat) & 0x18)) return 0;
    const f32 sz = c->size.z;
    const V4 n = ld(g_coll_hit.normal);
    const V4 at = madd(mul(n, sz), 0.5f, ld(g_coll_hit.point));
    const u32 group = g_coll_hit.group;
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), *p, vec(at)) != 0) return 0;
    st(p, at);
    pa->_230 = group;
    pa->_224 = mat;
    st(&pa->_20c, n);
    return 9;
}

// @gow1 0004a984  a corner beside a climber: segments forward (0.6 of row 2 * 16) from p shifted 3/4 of the
// width to one side (side bit 4: +row 0 * size.x, else -), and the same from p lifted by +0x138 - 1. A hit
// nearly side-on (|cos| against row 2 below 0.25) on a material with bitfield0 bit 3 or 4 is the corner: its
// group / material / normal go to +0x230 / +0x224 / +0x20c and the result is side | 8. Else 0.
u32 creature_corner_test(Actor* c, Vec4* p, u32 side) {
    PhysActor* pa = static_cast<PhysActor*>(c);
    const V4 p0 = ld(*p);
    const V4 r2 = row(c, 2);
    const V4 a0 = madd(mul(r2, 16.0f), 0.6f, p0);
    const V4 s = mul(mul(row(c, 0), f32(c->size.x)), 0.75f);
    const V4 a = (side & 0x10) ? add(a0, s) : sub(a0, s);
    const V4 t = mul(row(c, 1), f32(c->_138) - 1.0f);
    const V4 from[2] = {p0, add(t, p0)};
    const V4 to[2] = {a, add(t, a)};
    CollQuery& q = g_coll_query;
    q._00 = 0xff94e00cu;
    q.mask = u32(pa->_244) | 0x09030042u;
    q.flags = 2;
    q._10[1] = addr_of(c->instance.get());
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    q._10[5] = 0;
    const u32 level = g_00563984;
    for (int i = 0; i < 2; ++i) {
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), vec(from[i]), vec(to[i])) == 0) continue;
        const V4 n = ld(g_coll_hit.normal);
        f32 cs = r2.y * n.y;
        cs = std::fmaf(r2.x, n.x, cs);
        cs = std::fmaf(r2.z, n.z, cs);
        if (!(std::fabs(cs) < 0.25f)) continue;
        const u32 mat = g_coll_hit.material;
        if (mat == 0 || !(bitfield0(mat) & 0x18)) continue;
        pa->_230 = u32(g_coll_hit.group);
        pa->_224 = mat;
        st(&pa->_20c, n);
        return side | 8;
    }
    return 0;
}

// @gow1 0004ad0c  two segments from pts[2], to pts[0] and to pts[1] (the caller sets up the query): each hit
// is copied to hits[i] and its material to mats[i]. Result: 1 / 2 the first hit without / with a material
// matching `flags` (bitfield0); 4 / 8 the same for the second.
u32 wall_ray_pair(const Vec4* pts, CollHit* hits, u32* mats, u32 flags) {
    const u32 level = g_00563984;
    u32 r = 0;
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), pts[2], pts[0]) != 0) {
        hits[0] = g_coll_hit;
        const u32 mat = g_coll_hit.material;
        mats[0] = mat;
        // (the PS3 reads the flags of a hit without a material at address 0 + offset)
        r = (mat != 0 && (flags & bitfield0(mat)) != 0) ? 2 : 1;
    }
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), pts[2], pts[1]) != 0) {
        hits[1] = g_coll_hit;
        const u32 mat = g_coll_hit.material;
        mats[1] = mat;
        r |= (mat != 0 && (flags & bitfield0(mat)) != 0) ? 8 : 4;
    }
    return r;
}

namespace {
// the cling test's query: the actor's own instance skipped, its +0x244 bits 20 / 21 / 26 mixed in
void cling_query(Actor* c) {
    PhysActor* pa = static_cast<PhysActor*>(c);
    CollQuery& q = g_coll_query;
    q._00 = 0xff94e00cu;
    q._10[5] = 0;
    q.mask = (u32(pa->_244) & 0x04300000u) | 0x09030042u;
    q.flags = 2;
    q._10[1] = addr_of(c->instance.get());
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
}

// the edge of a ledge goes to +0x1fc (normal) / +0x220 (material) / +0x22c (group); without a group the
// ride (+0x238 / +0x23c) is cleared
void cling_note(PhysActor* pa, const CollHit& h) {
    pa->_220 = u32(h.material);
    pa->_22c = u32(h.group);
    pa->_1fc = h.normal;
    if (u32(h.group) == 0) {
        pa->_23c = 0;
        pa->_238 = 0;
    }
}
}  // namespace

// @gow1 0004b770  a ledge to cling to: two segments down (2 * the move from `from`, at least 3.2, from that
// plus +0x138 above) at a quarter width left and right of the point 3.2 in front of p, just past the body's
// front. A material with bitfield0 bit 5 or bitfield1 bit 4 does not count.
// One side only: if p (raised the same way) cannot see the hit point and a level segment from p out to that
// side's lower end hits, that hit's flattened normal / material / group go to +0x20c / +0x224 / +0x230: 8 (a
// wall beside the ledge). Both sides, both facing up (normal.y above 0.85), p not already below the edge
// while dropping, and the edge's middle (M) hidden from raised p: the ledge. A ladder-like edge (bitfield0
// 0x10000004) checks the wall just under M and puts p half the body depth out from it, size.y - point.y
// under M (unless state bits 4 / 5). Else two pairs of side-by-side segments into the wall under M (or 2
// lower) and one along the wall's face find the wall, and p goes half the body depth out from it, onto the
// plane through M, with the velocity into the wall removed (a move under 0.001: the facing, row 2, is the
// normal). The ledge: +0x1fc / +0x220 / +0x22c the edge, +0x20c / +0x224 / +0x230 / +0x238 / +0x23c the
// wall: 1. Else 0.
u32 creature_cling_test(Actor* c, Vec4* p, Vec4 from) {
    PhysActor* pa = static_cast<PhysActor*>(c);
    const V4 f0 = ld(from);
    V4 pp = ld(*p);
    const f32 ddy = pp.y - f0.y, ddx = pp.x - f0.x, ddz = pp.z - f0.z;
    f32 d = std::sqrt(std::fmaf(ddz, ddz, std::fmaf(ddx, ddx, ddy * ddy)));
    if (!(d > 3.2f)) d = 3.2f;
    const V4 r0 = row(c, 0), r1 = row(c, 1), r2 = row(c, 2);
    f32 nx = -r2.x, ny = -r2.y, nz = -r2.z;
    const f32 nl = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
    if (nl != 0.0f) {
        const f32 inv = 1.0f / nl;
        nz *= inv;
        nx *= inv;
        ny *= inv;
    }
    const V4 up = mul(r1, d + f32(c->_138));
    const V4 hf = mul(mul(r2, f32(c->size.z)), 0.5f);
    const V4 qw = mul(mul(mul(r0, -f32(c->size.x)), 0.5f), 0.5f);
    const V4 a = sub(up, hf);
    const V4 b = {std::fmaf(nx * 16.0f, 0.2f, pp.x) + a.x, std::fmaf(ny * 16.0f, 0.2f, pp.y) + a.y,
                  std::fmaf(nz * 16.0f, 0.2f, pp.z) + a.z, std::fmaf(-r2.w * 16.0f, 0.2f, pp.w) + a.w};
    const V4 dn = mul(r1, d);
    const V4 down = add(dn, dn);
    const V4 s[2] = {add(qw, b), sub(b, qw)};
    const V4 e[2] = {sub(s[0], down), sub(s[1], down)};
    cling_query(c);

    CollHit h[2];
    u32 got[2];
    for (int i = 0; i < 2; ++i) {
        got[i] = gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(s[i]), vec(e[i]));
        h[i] = g_coll_hit;
        const u32 mat = h[i].material;
        // (the PS3 reads the flags of a hit without a material at address 0 + offset)
        if (got[i] != 0 && mat != 0 && ((bitfield0(mat) & 0x20) || (bitfield1(mat) & 0x10))) got[i] = 0;
    }

    if (got[0] == 0 || got[1] == 0) {
        // one side: a wall beside the ledge
        if (got[0] == 0 && got[1] == 0) return 0;
        const int i = got[0] != 0 ? 0 : 1;
        pp = ld(*p);
        const V4 hp = ld(h[i].point);
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(add(up, pp)), Vec4{hp.x + 0.0f, hp.y + 1.0f, hp.z + 0.0f, hp.w + 0.0f}) != 0)
            return 0;
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(pp), Vec4{e[i].x, pp.y, e[i].z, 0.0f}) == 0) return 0;
        const f32 wx = g_coll_hit.normal.x, wz = g_coll_hit.normal.z, ww = g_coll_hit.normal.w;
        const f32 len = std::sqrt(std::fmaf(wz, wz, std::fmaf(wx, wx, 0.0f)));
        pa->_230 = u32(g_coll_hit.group);
        pa->_224 = u32(g_coll_hit.material);
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            st(&pa->_20c, {wx * inv, inv * 0.0f, wz * inv, ww});
        } else {
            st(&pa->_20c, {wx, 0.0f, wz, ww});
        }
        return 8;
    }

    // both sides: the edge must face up
    if (!(f32(h[0].normal.y) > 0.85f)) return 0;
    if (!(f32(h[1].normal.y) > 0.85f)) return 0;
    const V4 h0 = ld(h[0].point), h1 = ld(h[1].point);
    const f32 my = std::fmaf(h1.y - h0.y, 0.5f, h0.y);
    const f32 py = p->y;
    if (!(py >= f0.y) && my - f32(c->_138) < py) return 0;   // dropping, already below the edge
    const V4 m = {std::fmaf(h1.x - h0.x, 0.5f, h0.x), my, std::fmaf(h1.z - h0.z, 0.5f, h0.z),
                  std::fmaf(h1.w - h0.w, 0.5f, h0.w)};
    pp = ld(*p);
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(add(up, pp)), Vec4{m.x + 0.0f, m.y + 1.0f, m.z + 0.0f, m.w + 0.0f}) != 0)
        return 0;

    const V4 m2hf = add(neg(hf), neg(hf));
    const u32 mat0 = h[0].material;
    if (mat0 != 0 && (bitfield0(mat0) & 0x10000004u)) {
        // a ladder-like edge: the wall just under it
        const f32 k = f32(c->_138) - 2.0f;
        const V4 ma = sub(m, a);
        const V4 ws = {std::fmaf(k, r1.x, ma.x), std::fmaf(k, r1.y, ma.y), std::fmaf(k, r1.z, ma.z),
                       std::fmaf(k, r1.w, ma.w)};
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(ws), vec(add(ws, m2hf))) == 0) return 0;
        cling_note(pa, h[0]);
        const f32 wx = g_coll_hit.normal.x, wz = g_coll_hit.normal.z, ww = g_coll_hit.normal.w;
        const f32 len = std::sqrt(std::fmaf(wz, wz, std::fmaf(wx, wx, 0.0f)));
        V4 n = {wx, 0.0f, wz, ww};
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            n.z = inv * wz;
            n.x = inv * wx;
            n.y = inv * 0.0f;
        }
        if ((u32(c->state) & 0x30) == 0) {
            const f32 sz = c->size.z;
            const f32 lift = f32(c->size.y) - f32(c->point.y);
            p->w = 1.0f;
            p->x = std::fmaf(n.x * sz, 0.5f, f32(g_coll_hit.point.x));
            p->z = std::fmaf(n.z * sz, 0.5f, f32(g_coll_hit.point.z));
            p->y = my - lift;
        }
        pa->_230 = u32(g_coll_hit.group);
        pa->_224 = u32(g_coll_hit.material);
        st(&pa->_20c, n);
        pa->_238 = addr_of(g_coll_hit.instance.get());
        pa->_23c = s32(u16(g_coll_hit.joint));
        return 1;
    }

    // the wall under the edge: side by side segments into it from under M (then from 2 lower)
    const V4 hr = mul(mul(r0, -f32(c->size.x)), 0.5f);
    const V4 hr2 = add(hr, hr);
    const V4 q0 = sub(m, a);
    struct Seen {
        V4 point, normal;
        u32 instance, group, material, joint;
    } first{};
    auto keep = [&first]() {
        first.point = ld(g_coll_hit.point);
        first.normal = ld(g_coll_hit.normal);
        first.instance = addr_of(g_coll_hit.instance.get());
        first.group = g_coll_hit.group;
        first.material = g_coll_hit.material;
        first.joint = u16(g_coll_hit.joint);
    };
    bool both = false;
    const V4 e1 = add(hr, add(q0, m2hf));
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(q0), vec(e1)) != 0) {
        keep();
        both = gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(q0), vec(sub(e1, hr2))) != 0;
    }
    if (!both) {
        const f32 k = f32(c->_138) - 2.0f;
        const V4 q2 = {std::fmaf(k, r1.x, q0.x), std::fmaf(k, r1.y, q0.y), std::fmaf(k, r1.z, q0.z),
                       std::fmaf(k, r1.w, q0.w)};
        const V4 e2 = add(hr, add(m2hf, q2));
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(q2), vec(e2)) == 0) return 0;
        keep();
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(q2), vec(sub(e2, hr2))) == 0) return 0;
    }
    const V4 sp = ld(g_coll_hit.point);   // the second of the pair
    const V4 sn = ld(g_coll_hit.normal);
    cling_note(pa, h[0]);

    // along the wall's face: (the wall normal x up) x the normal
    V4 nn;
    if ((u32(c->state) & 0x30) == 0) {
        const f32 x = sn.x + first.normal.x, y = sn.y + first.normal.y, z = sn.z + first.normal.z;
        nn = {x, y, z, 0.0f};
        const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            nn.z = z * inv;
            nn.x = x * inv;
            nn.y = y * inv;
        }
    } else {
        nn = {pa->_20c.x, pa->_20c.y, pa->_20c.z, 0.0f};
    }
    const f32 z0 = 0.0f;
    const f32 t0 = nn.y * z0, t1 = nn.x * z0;
    const f32 tz = nn.x - t0;
    const f32 ty = std::fmaf(nn.z, z0, -t1);
    const f32 tx = t0 - nn.z;
    f32 by = std::fmaf(tx, nn.z, -(tz * nn.x));
    f32 bx = std::fmaf(tz, nn.y, -(ty * nn.z));
    f32 bz = std::fmaf(ty, nn.x, -(tx * nn.y));
    const f32 bl = std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, by * by)));
    if (bl != z0) {
        const f32 inv = 1.0f / bl;
        bz *= inv;
        bx *= inv;
        by *= inv;
    }
    const f32 k1 = f32(c->_138) - 1.0f;
    const V4 fs = {std::fmaf(-bx, k1, q0.x), std::fmaf(-by, k1, q0.y), std::fmaf(-bz, k1, q0.z),
                   std::fmaf(k1, -0.0f, q0.w)};
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(fs), vec(add(m2hf, fs))) == 0) return 0;

    pp = ld(*p);
    const f32 vy = pp.y - f0.y, vx = pp.x - f0.x, vz = pp.z - f0.z;
    const f32 moved = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
    if (!(moved > 0.001f)) {
        pa->_224 = first.material;
        pa->_230 = first.group;
        st(&pa->_20c, r2);
    } else {
        // the wall's normal from the three hit points (flattened), p half the body depth out from it
        const V4 cp = ld(g_coll_hit.point);
        const V4 h1p = first.point, h2p = sp;
        const f32 ay = h1p.y - cp.y, cy = h2p.y - cp.y;
        f32 wx = std::fmaf(ay, h2p.z - cp.z, -((h1p.z - cp.z) * cy));
        f32 wz = std::fmaf(h1p.x - cp.x, cy, -(ay * (h2p.x - cp.x)));
        f32 wy = z0;
        const f32 len = std::sqrt(std::fmaf(wz, wz, std::fmaf(wx, wx, z0)));
        if (len != z0) {
            const f32 inv = 1.0f / len;
            wz = wz * inv;
            wx = wx * inv;
            wy = inv * z0;
        }
        pa->_224 = first.material;
        pa->_230 = first.group;
        st(&pa->_20c, {wx, wy, wz, 0.0f});
        const f32 sz = c->size.z;
        const V4 mid = {std::fmaf(h2p.x - h1p.x, 0.5f, h1p.x), std::fmaf(h2p.y - h1p.y, 0.5f, h1p.y),
                        std::fmaf(h2p.z - h1p.z, 0.5f, h1p.z), std::fmaf(h2p.w - h1p.w, 0.5f, h1p.w)};
        p->y = std::fmaf(sz * wy, 0.5f, mid.y);
        p->z = std::fmaf(sz * wz, 0.5f, mid.z);
        p->x = std::fmaf(sz * wx, 0.5f, mid.x);
        p->w = std::fmaf(sz * 0.0f, 0.5f, mid.w);
        // onto the plane through M across the wall (the wall's normal x row 0), +0x138 off it
        const V4 n = ld(pa->_20c);
        f32 ux = std::fmaf(n.y, r0.z, -(n.z * r0.y));
        f32 uy = std::fmaf(n.z, r0.x, -(n.x * r0.z));
        f32 uz = std::fmaf(n.x, r0.y, -(n.y * r0.x));
        const f32 ul = std::sqrt(std::fmaf(uz, uz, std::fmaf(ux, ux, uy * uy)));
        if (ul != 0.0f) {
            const f32 inv = 1.0f / ul;
            uz = uz * inv;
            ux = ux * inv;
            uy = uy * inv;
        }
        pp = ld(*p);
        f32 t = uy * (my - pp.y);
        t = std::fmaf(ux, m.x - pp.x, t);
        t = std::fmaf(uz, m.z - pp.z, t);
        t = t - f32(c->_138);
        p->w = std::fmaf(t, 0.0f, pp.w);
        p->x = std::fmaf(ux, t, pp.x);
        p->y = std::fmaf(uy, t, pp.y);
        p->z = std::fmaf(uz, t, pp.z);
        // the velocity into the wall is removed
        const V4 v = ld(c->vel);
        f32 dot = v.y * n.y;
        dot = std::fmaf(v.x, n.x, dot);
        dot = std::fmaf(v.z, n.z, dot);
        st(&c->vel, sub(v, mul(n, dot)));
    }
    pa->_23c = s32(first.joint);
    pa->_238 = first.instance;
    return 1;
}

namespace {
f32 dot3(const V4& a, const V4& b) {
    f32 d = a.y * b.y;
    d = std::fmaf(a.x, b.x, d);
    d = std::fmaf(a.z, b.z, d);
    return d;
}

// a segment into the wall along its face: from p moved +0x138 - 1 down the face ((n x up) x n), 0.75 of
// the body depth along -n
u32 face_ray(Actor* c, const Vec4* p, const V4& n) {
    const f32 z0 = 0.0f;
    const f32 t0 = n.y * z0, t1 = n.x * z0;
    const f32 tz = n.x - t0;
    const f32 ty = std::fmaf(n.z, z0, -t1);
    const f32 tx = t0 - n.z;
    f32 by = std::fmaf(tx, n.z, -(tz * n.x));
    f32 bx = std::fmaf(tz, n.y, -(ty * n.z));
    f32 bz = std::fmaf(ty, n.x, -(tx * n.y));
    const f32 len = std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, by * by)));
    if (len != z0) {
        const f32 inv = 1.0f / len;
        bz = bz * inv;
        bx = bx * inv;
        by = by * inv;
    }
    const f32 k = f32(c->_138) - 1.0f;
    const V4 pp = ld(*p);
    const V4 s = {std::fmaf(-bx, k, pp.x), std::fmaf(-by, k, pp.y), std::fmaf(-bz, k, pp.z),
                  std::fmaf(k, -0.0f, pp.w)};
    const V4 e = madd(mul(neg(n), f32(c->size.z)), 0.75f, s);
    return gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), vec(s), vec(e));
}

// the face segment's hit grips (a material with bitfield0 0x1008001c, facing within ~32 degrees of n)
bool face_grips(const V4& n) {
    const u32 mat = g_coll_hit.material;
    // (the PS3 reads the flags of a hit without a material at address 0 + offset)
    return mat != 0 && (bitfield0(mat) & 0x1008001cu) != 0 && dot3(n, ld(g_coll_hit.normal)) > 0.85f;
}

bool mat_ladder(u32 mat) { return mat != 0 && (bitfield0(mat) & 0x10080004u) != 0; }
}  // namespace

// @gow1 0004cd64  the walls in front of a climber: segments from p to both front corners (half of row 0 * 16
// to each side, 0.75 of the body depth forward; `back`: turned around), against materials with bitfield0
// 0x1008001c (r = wall_ray_pair's bits).
// Both corners on one grippable wall (normals within ~26 degrees): its material / group to +0x224 / +0x230;
// the wall (the two normals, or +0x20c in state bits 4 / 5) upright enough (|row 1 . n| below 0.5) and a
// segment along its face hitting it again (0x20, else 0x10): the wall's normal from the three hits goes to
// +0x20c, p (when it moved) half the body depth out from between the corners, and a ladder-like material
// (0x10080004) also drops p onto the ground below (its normal against row 1 above 0.1): p.y at the hit +
// point.y unless already above (state bits 0 / 5 always). Then 1, else the ride is the first corner's: 1.
// One corner on a grippable wall: 0x18 (the first) / 0x28 (the second) with its material / group / normal in
// +0x224 / +0x230 / +0x20c; in state bits 4 / 5 the face segment against +0x20c adds 0x20 / 0x10.
// `ledge`: the same from p raised by +0x138 - 1 against bitfield0 bit 3; one wall there with an upright
// facing is the ledge's face: +0x20c its inward normal, p (when it moved) half the body depth out from it and
// +0x138 - 1 lower, the ride the first corner's: 0x41.
// `stop` (state bit 5, a hit on the wall's face or a gripped corner, a non ladder-like +0x224, not rising in
// state bit 22): p goes back to `from`, and the result is 0 (both corners), 5 / 3 (the first / second corner
// with 0x20, the ride from it), else 1.
u32 creature_side_test(Actor* c, Vec4* p, Vec4 from, u32 ledge, u32 back, u32 stop) {
    PhysActor* pa = static_cast<PhysActor*>(c);
    const V4 f0 = ld(from);
    const V4 r1 = row(c, 1);
    V4 r0 = row(c, 0), r2 = row(c, 2);
    if (back != 0) {
        r0 = neg(r0);
        r2 = neg(r2);
    }
    const V4 fw = neg(r2);
    const V4 s16 = mul(r0, 16.0f);
    const V4 hs = mul(s16, 0.5f);
    const f32 sz = c->size.z;
    Vec4 pts[3];
    pts[2] = *p;
    {
        const V4 a0 = madd(mul(fw, sz), 0.75f, sub(ld(*p), hs));
        pts[0] = vec(a0);
        pts[1] = vec(add(s16, a0));
    }
    CollQuery& q = g_coll_query;
    q._10[5] = 0;
    q._00 = 0xff94e00cu;
    q.mask = u32(pa->_244) | 0x09030042u;
    q.flags = 2;
    q._10[1] = addr_of(c->instance.get());
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    CollHit h[2];
    u32 mats[2];
    u32 r = wall_ray_pair(pts, h, mats, 0x1008001cu);
    u32 ret = 0;

    if ((r & 0xa) == 0xa) {
        // both corners on one wall
        const V4 n0 = ld(h[0].normal), n1 = ld(h[1].normal);
        if (!(dot3(n1, n0) > 0.9f)) goto tail;
        pa->_230 = u32(h[0].group);
        pa->_224 = u32(h[0].material);
        V4 n;
        if ((u32(c->state) & 0x30) == 0) {
            const f32 y = n0.y + n1.y, x = n0.x + n1.x, z = n0.z + n1.z, w = n0.w + n1.w;
            n = {x, y, z, w};
            const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                n.z = z * inv;
                n.x = x * inv;
                n.y = y * inv;
            }
        } else {
            n = ld(pa->_20c);
        }
        const f32 dd = dot3(r1, n);
        if (!(dd >= -0.5f) || !(dd < 0.5f)) goto tail;
        if (face_ray(c, p, n) != 0) r |= face_grips(n) ? 0x20u : 0x10u;
        if (!(r & 0x20)) goto tail;
        {
            // the wall's normal from the corners and the face hit
            const V4 cp = ld(g_coll_hit.point);
            const V4 h0 = ld(h[0].point), h1 = ld(h[1].point);
            const V4 a = sub(h0, cp), b = sub(h1, cp);
            f32 cy = std::fmaf(a.z, b.x, -(a.x * b.z));
            f32 cx = std::fmaf(a.y, b.z, -(a.z * b.y));
            f32 cz = std::fmaf(a.x, b.y, -(a.y * b.x));
            const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                cz = cz * inv;
                cx = cx * inv;
                cy = cy * inv;
            }
            st(&pa->_20c, {cx, cy, cz, 0.0f});
            const f32 e = 0.001f;
            if (std::fabs(f32(p->x) - f0.x) > e || std::fabs(f32(p->y) - f0.y) > e ||
                std::fabs(f32(p->z) - f0.z) > e) {
                const V4 mid = {std::fmaf(h1.x - h0.x, 0.5f, h0.x), std::fmaf(h1.y - h0.y, 0.5f, h0.y),
                                std::fmaf(h1.z - h0.z, 0.5f, h0.z), std::fmaf(h1.w - h0.w, 0.5f, h0.w)};
                p->y = std::fmaf(sz * cy, 0.5f, mid.y);
                p->z = std::fmaf(sz * cz, 0.5f, mid.z);
                p->w = std::fmaf(sz * 0.0f, 0.5f, mid.w);
                p->x = std::fmaf(sz * cx, 0.5f, mid.x);
            }
        }
        if (!mat_ladder(pa->_224)) {
            pa->_23c = s32(u16(h[0].joint));
            pa->_238 = addr_of(h[0].instance.get());
            return 1;
        }
        {
            // a ladder-like wall: the ground under p
            const V4 pp = ld(*p);
            const f32 dy = pp.y - f0.y, dx = pp.x - f0.x, dz = pp.z - f0.z;
            f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            if (!(d > 3.2f)) d = 3.2f;
            const f32 py0 = c->point.y;
            d = d + py0;
            const V4 e = madd(mul(fw, sz), 0.5f, sub(pp, mul(r1, d)));
            if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), *p, vec(e)) == 0) goto tail;
            const f32 up = dot3(r1, ld(g_coll_hit.normal));
            const f32 top = py0 + f32(g_coll_hit.point.y);
            pa->_23c = s32(u16(h[0].joint));
            pa->_238 = addr_of(h[0].instance.get());
            if (!(up > 0.1f)) goto tail;
            const u32 s = c->state;
            if ((s & 0x20) || (s & 1) || !(f32(p->y) >= top)) {
                p->y = top;
                return 1;
            }
        }
        goto tail;
    }

    if (r & 2) {
        ret = 0x18;
        pa->_224 = u32(h[0].material);
        pa->_230 = u32(h[0].group);
        pa->_20c = h[0].normal;
    } else if (r & 8) {
        ret = 0x28;
        pa->_224 = u32(h[1].material);
        pa->_230 = u32(h[1].group);
        pa->_20c = h[1].normal;
    }
    if ((u32(c->state) & 0x30) != 0) {
        const V4 n = ld(pa->_20c);
        if (face_ray(c, p, n) != 0) r |= face_grips(n) ? 0x20u : 0x10u;
    }

tail:
    if (ledge != 0) {
        // the ledge's face, from p raised by +0x138 - 1
        const f32 k = f32(c->_138) - 1.0f;
        const V4 pp = ld(*p);
        const V4 lp = {std::fmaf(k, r1.x, pp.x), std::fmaf(k, r1.y, pp.y), std::fmaf(k, r1.z, pp.z),
                       std::fmaf(k, r1.w, pp.w)};
        const V4 a0 = madd(mul(fw, sz), 0.75f, sub(lp, hs));
        pts[2] = vec(lp);
        pts[0] = vec(a0);
        pts[1] = vec(add(s16, a0));
        if ((wall_ray_pair(pts, h, mats, 8) & 0xa) == 0xa && dot3(ld(h[0].normal), ld(h[1].normal)) > 0.9f) {
            pa->_230 = u32(h[0].group);
            pa->_224 = u32(h[0].material);
            const f32 dd = dot3(r1, ld(pa->_20c));
            if (dd >= -0.5f && dd < 0.5f) {
                const V4 h0 = ld(h[0].point), h1 = ld(h[1].point);
                const V4 m = {std::fmaf(h1.x - h0.x, 0.5f, h0.x), std::fmaf(h1.y - h0.y, 0.5f, h0.y) - 16.0f,
                              std::fmaf(h1.z - h0.z, 0.5f, h0.z), 0.0f};
                const V4 a = sub(h0, m), b = sub(h1, m);
                f32 cy = std::fmaf(a.z, b.x, -(a.x * b.z));
                f32 cx = std::fmaf(a.y, b.z, -(a.z * b.y));
                f32 cz = std::fmaf(a.x, b.y, -(a.y * b.x));
                const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
                if (len != 0.0f) {
                    const f32 inv = 1.0f / len;
                    cz = cz * inv;
                    cx = cx * inv;
                    cy = cy * inv;
                }
                const f32 nw = -0.0f;
                st(&pa->_20c, {-cx, -cy, -cz, nw});
                const f32 e = 0.001f;
                if (std::fabs(f32(p->x) - f0.x) > e || std::fabs(f32(p->y) - f0.y) > e ||
                    std::fabs(f32(p->z) - f0.z) > e) {
                    const V4 mid = {std::fmaf(h1.x - h0.x, 0.5f, h0.x), std::fmaf(h1.y - h0.y, 0.5f, h0.y),
                                    std::fmaf(h1.z - h0.z, 0.5f, h0.z), std::fmaf(h1.w - h0.w, 0.5f, h0.w)};
                    const f32 y = std::fmaf(sz * -cy, 0.5f, mid.y);
                    p->y = y;
                    p->z = std::fmaf(sz * -cz, 0.5f, mid.z);
                    p->w = std::fmaf(sz * nw, 0.5f, mid.w);
                    p->x = std::fmaf(sz * -cx, 0.5f, mid.x);
                    p->y = y - (f32(c->_138) - 1.0f);
                }
                pa->_23c = s32(u16(h[0].joint));
                pa->_238 = addr_of(h[0].instance.get());
                return 0x41;
            }
        }
    }
    if (stop == 0) return ret;
    {
        const u32 s = c->state;
        if (!(s & 0x20)) return ret;
        const u32 hit = r & 0x2a;
        if (hit == 0) return ret;
        if (mat_ladder(pa->_224)) return ret;
        if ((s & 0x400000) && !(f32(p->y) > f0.y)) return ret;
        if ((r & 0xa) == 0xa) {
            ret = 0;
        } else if (r & 2) {
            pa->_23c = s32(u16(h[0].joint));
            pa->_238 = addr_of(h[0].instance.get());
            ret = hit == 0x22 ? 5 : 1;
        } else if (r & 8) {
            pa->_23c = s32(u16(h[1].joint));
            pa->_238 = addr_of(h[1].instance.get());
            ret = hit == 0x28 ? 3 : 1;
        } else {
            ret = 1;
        }
        st(p, f0);
        return ret;
    }
}

// @gow1 0004ddb4  rides what the actor stands on (+0x238 the instance, +0x23c its joint): tells the instance
// (message 0x408 with the actor's instance), then turns the actor by how the joint turned since +0x1ac (kept
// upright: only the turn about the world's up is applied, to both transforms) and moves it by how far the
// joint carried the point +0x1ec. A direction `v` (w 0) is turned along with the joint; a point (w != 0) is
// returned as is. Nothing stood on: v.
Vec4* creature_ride(Vec4* out, Actor* c, Vec4 v) {
    PhysActor* pa = static_cast<PhysActor*>(c);
    V4 rv = ld(v);
    const u32 on = pa->_238;
    if (on == 0) {
        st(out, rv);
        return out;
    }
    struct {
        be<u16> kind;
        u16 _02;
        be<u32> w[4];
    } msg{};
    msg.kind = 0x408;
    msg.w[3] = addr_of(c->instance.get());
    engine::message_post(g_006cffd0[21].get(), ptr<void>(on), &msg);

    const u32 joint = pa->_23c;
    engine::Model* model = ptr<engine::Instance>(u32(pa->_238))->model.get();
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    engine::Mat4 jm = model->world_joints.get()[joint];
    const V4 jpos = row_of(jm, 3);
    set_row(&jm, 3, {0.0f, 0.0f, 0.0f, 1.0f});
    // the joint's turn since the last frame: the stored joint frame transposed (its inverse rotation) * now
    engine::Mat4 inv;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) inv.m[i * 4 + j] = pa->xform.m[j * 4 + i];
    engine::Mat4 turn;
    render::mat4_mul(&turn, &inv, &jm);
    auto unit3 = [](V4 a) {
        const f32 len = std::sqrt(std::fmaf(a.z, a.z, std::fmaf(a.x, a.x, a.y * a.y)));
        if (len != 0.0f) {
            const f32 inv_len = 1.0f / len;
            a.z = a.z * inv_len;
            a.x = a.x * inv_len;
            a.y = a.y * inv_len;
        }
        return a;
    };
    const V4 t0 = row_of(turn, 0), t1 = row_of(turn, 1), t2 = row_of(turn, 2), t3 = row_of(turn, 3);
    const V4 u0 = unit3(t0), u1 = unit3(t1), u2 = unit3(t2);
    // the upright turn: row 2 = unit(u0 x up), row 0 = unit(up x row 2), row 1 = up, row 3 the turn's
    V4 b2 = unit3({u0.y * 0.0f - u0.z, std::fmaf(u0.z, 0.0f, -(u0.x * 0.0f)), u0.x - u0.y * 0.0f, 0.0f});
    V4 b0 = unit3({b2.z - b2.y * 0.0f, std::fmaf(b2.x, 0.0f, -(b2.z * 0.0f)), b2.y * 0.0f - b2.x, 0.0f});
    engine::Mat4 upright;
    set_row(&upright, 0, b0);
    set_row(&upright, 1, {0.0f, 1.0f, 0.0f, 0.0f});
    set_row(&upright, 2, b2);
    set_row(&upright, 3, t3);
    // a point / direction through the turn (rows u0 u1 u2 with the turn's w column, row 3 the turn's)
    auto through = [&](const V4& a) {
        V4 o;
        o.x = std::fmaf(t3.x, a.w, std::fmaf(u2.x, a.z, std::fmaf(u0.x, a.x, u1.x * a.y)));
        o.w = std::fmaf(t3.w, a.w, std::fmaf(t2.w, a.z, std::fmaf(t0.w, a.x, t1.w * a.y)));
        o.y = std::fmaf(t3.y, a.w, std::fmaf(u2.y, a.z, std::fmaf(u0.y, a.x, u1.y * a.y)));
        o.z = std::fmaf(t3.z, a.w, std::fmaf(u2.z, a.z, std::fmaf(u0.z, a.x, u1.z * a.y)));
        return o;
    };
    st(&pa->_1ec, through(ld(pa->_1ec)));
    if (rv.w == 0.0f) rv = through(rv);

    const V4 d = sub(add(jpos, ld(pa->_1ec)), row(c, 3));
    const V4 prev3 = row_of(c->xf_prev, 3);
    const V4 now3 = row(c, 3);
    set_row(&c->xf_prev, 3, {0.0f, 0.0f, 0.0f, 1.0f});
    set_row(&c->xf, 3, {0.0f, 0.0f, 0.0f, 1.0f});
    engine::Mat4 m;
    render::mat4_mul(&m, &c->xf_prev, &upright);
    c->xf_prev = m;
    render::mat4_mul(&m, &c->xf, &upright);
    for (int i = 0; i < 12; ++i) c->xf.m[i] = m.m[i];
    set_row(&c->xf_prev, 3, add(d, prev3));
    set_row(&c->xf, 3, add(d, now3));
    st(&c->_108, add(d, ld(c->_108)));
    st(&c->pos_prev, add(d, ld(c->pos_prev)));
    st(out, rv);
    return out;
}

// @gow1 0004c90c @gow1-inline 0004ca00  a landing test: three segments from p down to the body's front corners
// and its middle (as deep as the move from `from`, at least 3.2, plus the body's point height). Each must hit
// ground facing up along the actor's up row (cos > 0.1, written to *dot); p.y rises to the highest hit plus the
// point height, and the last hit is noted in the actor. 0: one of them missed (p untouched).
u32 creature_land_test(PhysActor* c, Vec4* p, Vec4 from, u32 mask, be<f32>* dot) {
    f32 py = p->y;
    const f32 px = p->x, pz = p->z;
    const f32 dy = py - f32(from.y);
    const f32 dx = px - f32(from.x);
    const f32 dz = pz - f32(from.z);
    f32 depth = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (!(depth > 3.2f)) depth = 3.2f;

    // the forward row flattened
    const engine::Mat4& xf = c->xf;
    const f32 f_x = xf.m[8], f_z = xf.m[10], f_w = xf.m[11];
    f32 fz = f_z, fx = f_x, fy = 0.0f;
    const f32 flen = std::sqrt(std::fmaf(f_z, f_z, std::fmaf(f_x, f_x, 0.0f)));
    if (flen != 0.0f) {
        const f32 inv = 1.0f / flen;
        fz = inv * f_z;
        fx = inv * f_x;
        fy = inv * 0.0f;
    }
    const f32 point_y = c->point.y;
    depth = depth + point_y;
    const f32 sx = -f32(c->size.x), sz = c->size.z;
    // half the body's depth forward, half its width sideways (row 0)
    const f32 hw = (sz * f_w) * 0.5f, hx = (sz * fx) * 0.5f, hy = (sz * fy) * 0.5f, hz = (sz * fz) * 0.5f;
    f32 s_w = (sx * f32(xf.m[3])) * 0.5f * 0.5f, s_x = (sx * f32(xf.m[0])) * 0.5f * 0.5f;
    f32 s_y = (sx * f32(xf.m[1])) * 0.5f * 0.5f, s_z = (sx * f32(xf.m[2])) * 0.5f * 0.5f;
    s_w = s_w + s_w, s_x = s_x + s_x, s_y = s_y + s_y, s_z = s_z + s_z;
    const f32 pw = p->w;
    const f32 zero = depth * 0.0f;   // the down vector's x / z / w parts
    Vec4 ends[3];
    ends[2].x = px - zero;
    ends[2].y = py - depth;
    ends[2].z = pz - zero;
    ends[2].w = pw - zero;
    ends[1].x = hx + (f32(ends[2].x) - s_x);
    ends[1].y = hy + (f32(ends[2].y) - s_y);
    ends[1].z = hz + (f32(ends[2].z) - s_z);
    ends[1].w = hw + (f32(ends[2].w) - s_w);
    ends[0].x = hx + (f32(ends[2].x) + s_x);
    ends[0].y = hy + (f32(ends[2].y) + s_y);
    ends[0].z = hz + (f32(ends[2].z) + s_z);
    ends[0].w = hw + (f32(ends[2].w) + s_w);

    body_query_setup(c, mask);
    const u32 level = g_00563984;
    gowc::engine::level_query_begin(gowc::ptr<gowc::engine::ObjClass>(level), Vec4{px, py, pz, pw}, 24.0f);
    u32 ok = 0;
    for (int i = 0; i < 3; ++i) {
        if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(level), *p, ends[i]) == 0) goto done;
        const f32 cos_up = std::fmaf(f32(g_coll_hit.normal.z), f32(xf.m[6]),
                                     std::fmaf(f32(g_coll_hit.normal.x), f32(xf.m[4]),
                                               f32(g_coll_hit.normal.y) * f32(xf.m[5])));
        if (!(cos_up > 0.1f)) goto done;
        const f32 top = point_y + f32(g_coll_hit.point.y);
        *dot = cos_up;
        if (top >= py) py = top;
    }
    p->w = pw;
    p->x = px;
    p->y = py;
    p->z = pz;
    c->_1fc = g_coll_hit.normal;
    c->_220 = u32(g_coll_hit.material);
    c->_22c = u32(g_coll_hit.group);
    // (with no group the code clears +0x238 / +0x23c first; both are then set from the hit either way)
    c->_23c = s32(u16(g_coll_hit.joint));
    c->_238 = addr_of(g_coll_hit.instance.get());
    actor_note_hit(c, &g_coll_hit);
    ok = 1;
done:
    gowc::engine::level_query_end(gowc::ptr<gowc::engine::ObjClass>(level));
    return ok;
}

}  // namespace gowc::rope
