// SuperMedo God of War Collection PC - decompiled GOW2: slots of the AI actor base (table
// 0x511bf8; +0x38 thunks in thunks_c15.cpp move `this` back and come here) and its speed/turn block
// set-up (0x8877c). Checked against the asm.
#include <cmath>
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {
void enemy_ai_base_destruct2(u8* a);   // 0x479a0 (enemy1_2.cpp)
}

namespace gowc::game {
void ai_charge_return2(u8* o);        // 0x81bd4 (vslots_b173.cpp)
void held_target_drop_if2(u32 o);     // 0x818ac (vslots_b173.cpp)
void hit_volumes_destruct2(u8* hv);   // 0xe5a24 (creature2.cpp)
void hit_volumes_free2(u8* hv);       // 0xe42c8 (creature2.cpp)
void actor_destruct2(u8* a);          // 0x67208 (creature2.cpp)
void actor_reset2(u8* a);             // 0x6733c (creature2.cpp)
void ai_speeds_plain_b178(u8* a);     // 0x816ac (ai_steps_b178.cpp)
f32 float_28_14_b173(const u8* p);    // 0x88540 (vslots_b173.cpp)

namespace {
be<u32>& w(u8* base, u32 off) { return *reinterpret_cast<be<u32>*>(base + off); }
be<f32>& f(u8* base, u32 off) { return *reinterpret_cast<be<f32>*>(base + off); }
u8* p8(u32 a) { return ptr<u8>(a); }

// a self-relative pointer: the word at p, added to p (0 when the word is 0)
u32 rel(u8* p) {
    const u32 v = w(p, 0);
    return v ? v + addr_of(p) : 0u;
}
}  // namespace

// @gow2 000815d4  (slot of 0x511bf8 / 0x512b5c) a record's self-relative pointer by kind: 0 +4, 1 +8, 2 +0xc,
// 3 +0x10, 4 +0x18, 5 +0x14; 0 for any other kind
u32 ai_actor_rec_ptr_b180(u8*, u8* rec, u32 kind) {
    static const u8 kOff[6] = {4, 8, 0xc, 0x10, 0x18, 0x14};
    if (kind > 5) return 0;
    return rel(rec + kOff[kind]);
}

// @gow2 000819a8  (slot of 0x511bf8 / 0x512b60) the list's entries (count list[4] + 1, as an s8), from the last to
// the first: each picks an entry of the table at the actor's +0x40 +0x1c (the word >> 12, self-relative), handed to
// the actor's slot 7 with n; the first non-zero answer is returned (0 when none)
u32 ai_actor_try_list_b180(u8* a, u8* list, s32 n) {
    u8* t8 = p8(w(a, 0x40)) + 0x1c;
    u32 table = 0;
    if (const s32 v = s32(u32(w(t8, 0)))) table = u32((v >> 12) + s32(addr_of(t8)));
    const s32 count = s8(u8(list[4] + 1));
    u32 r = 0;
    for (s32 i = count - 1, left = count; left != 0; --i) {
        --left;
        u8* e = p8(table + u32(s32(s8(list[s8(i)]))) * 4u);
        const u32 arg = rel(e);
        r = engine::vcall<u32>(a, 7, arg, n);
        if (r != 0) break;
    }
    return r;
}

// @gow2 0008877c  the speed/turn block (o = actor +0x568; its actor at +0x20): +0x30 1, +0x3c 1600, +0x38 / +0x40 /
// +0x44 720, +0x24 / +0x28 the actor's +0x5e0 record's +0x10 / +0xc (self-relative), +0x2c that +0x28 record's +0x14
// (0x88540), +0x10..+0x1c 0
void ai_turn_block_init_b180(u8* o) {
    u8* a = p8(w(o, 0x20));
    f(o, 0x30) = 1.0f;
    f(o, 0x3c) = 1600.0f;
    f(o, 0x44) = 720.0f;
    f(o, 0x38) = 720.0f;
    f(o, 0x40) = 720.0f;
    w(o, 0x24) = rel(p8(w(a, 0x5e0)) + 0x10);
    w(o, 0x28) = rel(p8(w(a, 0x5e0)) + 0xc);
    f(o, 0x2c) = float_28_14_b173(o);
    f(o, 0x10) = 0.0f;
    f(o, 0x1c) = 0.0f;
    f(o, 0x14) = 0.0f;
    f(o, 0x18) = 0.0f;
}

// @gow2 00081d2c  (slot of 0x511bf8 / 0x512b64) the actor reset: no order (+0x5f0), the turn block (+0x568), the
// move request (+0x5bc) cleared, the physics actor (+0x38) back to its basis, the plain speeds, the charge given
// back; a new random wait (+0x5e8 = rec +0x20 + rnd * rec +0x24 of the +0x5e0 record), +0x5e4 0; with a body
// (+0x1e0) and the actor's +0x16c bit 0x200000, its +0xc0 flags: bit 3 set in the first word, cleared in the second
void ai_actor_reset_b180(u8* o, u8*) {
    w(o, 0x5f0) = 0u;
    ai_turn_block_init_b180(o + 0x568);
    u8* m = o + 0x5bc;
    w(m, 0xc) = 0u;
    w(m, 0x14) = 0u;
    w(m, 0x10) = 0u;
    w(m, 0) = 0u;
    w(m, 4) = 0u;
    w(m, 8) = 0u;
    w(m, 0x18) = 0u;
    actor_reset2(o + 0x38);
    ai_speeds_plain_b178(o);
    ai_charge_return2(o);
    const f32 base = f(p8(w(o, 0x5e0)), 0x20);
    const f32 r = engine::rng_next(&engine::g_rng);
    const u32 body = w(o, 0x1e0);
    w(o, 0x5e4) = 0u;
    f(o, 0x5e8) = r * f32(f(p8(w(o, 0x5e0)), 0x24)) + base;
    if (body != 0 && (u32(w(o + 0x38, 0x16c)) & 0x200000u)) {
        u8* fl = p8(body + 0xc0);
        auto& d0 = *reinterpret_cast<be<u64>*>(fl);
        auto& d1 = *reinterpret_cast<be<u64>*>(fl + 8);
        const u64 lo = u64(d1) & ~u64(8);
        d0 = u64(d0) | 8u;
        d1 = lo;
    }
}

// @gow2 00082574  (slot of 0x511bf8, the deleting destructor; 0x3a1d08 from +0x38) the destructor body
// (0x826d0 = 0x81f68's code, written out again here by the PS3 compiler), then the memory freed
void ai_actor_base_destruct2(u8* o);   // 0x81f68 = 0x826d0 (vslots_b173.cpp)
void ai_actor_delete_b180(u8* o) {
    ai_actor_base_destruct2(o);
    mem::free(o);
}

}  // namespace gowc::game

namespace gowc::game {
u8* owner_plane_flipped2(u8* out, const u8* o);   // 0x8859c (vslots_b173.cpp)

// @gow2 00082208  the per-axis stopping speed toward `to` (v the current velocity; turn block +0x568: k +0x38,
// a +0x3c, b +0x44): zero when `to` is the actor's own point (+0xb8); else with p = the turn block's plane
// (0x8859c), r = b / a and t = b * r - 0.5 * a * r * r, each axis whose offset d is at most t gets
// (d - (k * p - v) * r) / (r * r), the others a; w 0
engine::Vec4* ai_stop_speed_b180(engine::Vec4* out, u8* a, engine::Vec4 to, engine::Vec4 v) {
    const f32 dy = f32(to.y) - f32(f(a, 0xbc));
    const f32 dx = f32(to.x) - f32(f(a, 0xb8));
    const f32 dz = f32(to.z) - f32(f(a, 0xc0));
    if (std::sqrt(dy * dy + dx * dx + dz * dz) <= 0.0f) {
        out->w = 0.0f;
        out->x = 0.0f;
        out->y = 0.0f;
        out->z = 0.0f;
        return out;
    }
    u8* tb = a + 0x568;
    alignas(16) u8 pb[16];
    owner_plane_flipped2(pb, tb);
    const f32 px = f(pb, 0), py = f(pb, 4), pz = f(pb, 8);
    const f32 acc = f(tb, 0x3c), top = f(tb, 0x44), k = f(tb, 0x38);
    const f32 r = top / acc;
    const f32 t = top * r + r * (r * (acc * -0.5f));
    f32 ox = acc, oy = acc, oz = acc;
    if (!(dx > t)) ox = (dx - (k * px - f32(v.x)) * r) / (r * r);
    if (!(dy > t)) oy = (dy - (k * py - f32(v.y)) * r) / (r * r);
    if (!(dz > t)) oz = (dz - (k * pz - f32(v.z)) * r) / (r * r);
    out->z = oz;
    out->y = oy;
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(out) + 0xc) = 0u;
    out->x = ox;
    return out;
}

}  // namespace gowc::game

#include "gow2/engine/coll2.h"
extern "C" { extern gowc::be<gowc::u32> g_006b9ce8; }   // the default collision level

namespace gowc::game {
u8* owner_vec_b8_2(u8* out, const u8* o);   // 0x8874c (vslots_b173.cpp)

// @gow2 000823d8  the actor's step blocked: a segment (category 0x80000000, mask 0xa00000, flags 2; the actor's body
// +4 and its +4 the ones to skip; no report) from its point (+0xb8) to point + k * plane (turn block +0x568: k +0x38,
// the plane 0x8859c) through the default level; on a hit, out = (1 - t) * the contact's normal, else 0
engine::Vec4* ai_step_blocked_b180(engine::Vec4* out, u8* a) {
    const u32 body = w(a, 4);
    u8* tb = a + 0x568;
    w(reinterpret_cast<u8*>(out), 0xc) = 0u;
    w(reinterpret_cast<u8*>(out), 0) = 0u;
    w(reinterpret_cast<u8*>(out), 4) = 0u;
    w(reinterpret_cast<u8*>(out), 8) = 0u;
    CollQuery2& q = coll_query2();
    q._00 = 0x80000000u;
    q.mask = 0x00a00000u;
    q.data = body;
    q.flags = 2u;
    q._10[1] = u32(w(p8(body), 4));
    q._10[2] = 0u;
    q._20 = addr_of(out);
    q.report = nullptr;
    q._10[0] = 0u;
    alignas(16) u8 from_b[16], base_b[16], pl_b[16];
    owner_vec_b8_2(from_b, tb);
    owner_vec_b8_2(base_b, tb);
    owner_plane_flipped2(pl_b, tb);
    const f32 k = f(tb, 0x38);
    engine::Vec4 to;
    to.x = k * f32(f(pl_b, 0)) + f32(f(base_b, 0));
    to.w = k * f32(f(pl_b, 0xc)) + f32(f(base_b, 0xc));
    to.y = k * f32(f(pl_b, 4)) + f32(f(base_b, 4));
    to.z = k * f32(f(pl_b, 8)) + f32(f(base_b, 8));
    engine::Vec4 from;
    from.x = f(from_b, 0);
    from.y = f(from_b, 4);
    from.z = f(from_b, 8);
    from.w = f(from_b, 0xc);
    if (level_hit_segment2(u32(g_006b9ce8), from, to)) {
        const CollHit2& h = coll_hit2();
        const f32 s = 1.0f - f32(h.t);
        out->x = s * f32(h.normal.x);
        out->y = s * f32(h.normal.y);
        out->z = s * f32(h.normal.z);
        out->w = s * f32(h.normal.w);
    }
    return out;
}

}  // namespace gowc::game

#include <cstring>

namespace gowc::game {

// @gow2 00088510  the turn block's speed (+0x38) slowed: by min(speed * x, +0x3c) * y
void ai_speed_brake_b180(u8* tb, f32 x, f32 y) {
    const f32 s = f(tb, 0x38);
    const f32 want = s * x;
    f32 m = f(tb, 0x3c);
    if (!(want >= m)) m = want;
    f(tb, 0x38) = s - m * y;
}

// @gow2 0008860c  a velocity against the turn block's plane (0x8859c): going into it (d = plane . v < 0), the speed
// is slowed (0x88510 with -d / speed and dt) and the plane's part taken out (out = v - d * plane, all four); else out
// is v (@lib gow2 0036b3a4 memmove)
engine::Vec4* ai_velocity_clip_b180(engine::Vec4* out, u8* tb, f32 dt, const engine::Vec4* v) {
    alignas(16) u8 pb[16];
    owner_plane_flipped2(pb, tb);
    const f32 d = f32(f(pb, 8)) * f32(v->z) + (f32(f(pb, 0)) * f32(v->x) + f32(f(pb, 4)) * f32(v->y));
    if (!(d < 0.0f)) {
        std::memmove(out, v, 0x10);
        return out;
    }
    ai_speed_brake_b180(tb, -d / f32(f(tb, 0x38)), dt);
    owner_plane_flipped2(pb, tb);
    out->y = f32(v->y) - d * f32(f(pb, 4));
    out->x = f32(v->x) - d * f32(f(pb, 0));
    out->z = f32(v->z) - d * f32(f(pb, 8));
    out->w = f32(v->w) - d * f32(f(pb, 0xc));
    return out;
}

}  // namespace gowc::game

namespace gowc::game {

// @gow2 00088938  the owner's (+0x20) basis row 1 (+0x98) set to v scaled by its +0x198 (w = scale * 0); the PS3
// copies the whole basis (+0x88..+0xc4) out and back, the other rows unchanged
void ai_owner_up_set_b180(u8* tb, const engine::Vec4* v) {
    u8* a = p8(w(tb, 0x20));
    const f32 s = f(a, 0x198);
    f(a, 0x98 + 0xc) = s * 0.0f;
    f(a, 0x98) = s * f32(v->x);
    f(a, 0x98 + 4) = s * f32(v->y);
    f(a, 0x98 + 8) = s * f32(v->z);
}

}  // namespace gowc::game

namespace gowc::game {

// @gow2 00088a88  the owner's (+0x20) place (+0xb8) set to (v, 1); the PS3 copies its basis out and back unchanged
void ai_owner_place_set_b180(u8* tb, const engine::Vec4* v) {
    u8* a = p8(w(tb, 0x20));
    f(a, 0xb8 + 0xc) = 1.0f;
    f(a, 0xb8) = f32(v->x);
    f(a, 0xb8 + 4) = f32(v->y);
    f(a, 0xb8 + 8) = f32(v->z);
}

}  // namespace gowc::game

namespace gowc::game {

// @gow2 00088ba4  the owner's (+0x20) basis turned to face v (s = its +0x198): row 2 (+0xa8) = -s * v (w s * -0),
// row 0 = s * unit(row 1 x row 2), row 1 = s * unit(row 2 x row 0) (w s * 0; a zero length is left unscaled); the
// place (+0xb8) is copied back unchanged
void ai_owner_face_b180(u8* tb, const engine::Vec4* v) {
    u8* a = p8(w(tb, 0x20));
    const f32 s = f(a, 0x198);
    const f32 bz = s * -f32(v->z), bx = s * -f32(v->x), by = s * -f32(v->y);
    const f32 w0 = s * 0.0f;
    const f32 ux = f(a, 0x98), uy = f(a, 0x9c), uz = f(a, 0xa0);
    f32 ry = bx * uz - bz * ux;
    f32 rz = by * ux - bx * uy;
    f32 rx = bz * uy - by * uz;
    const f32 l1 = std::sqrt(rz * rz + (rx * rx + ry * ry));
    if (l1 != 0.0f) {
        const f32 k = 1.0f / l1;
        rz *= k;
        rx *= k;
        ry *= k;
    }
    const f32 r2 = s * rz, r0 = s * rx, r1 = s * ry;
    f32 qy = bz * r0 - bx * r2;
    f32 qz = bx * r1 - by * r0;
    f32 qx = by * r2 - bz * r1;
    const f32 l2 = std::sqrt(qz * qz + (qx * qx + qy * qy));
    if (l2 != 0.0f) {
        const f32 k = 1.0f / l2;
        qz *= k;
        qx *= k;
        qy *= k;
    }
    f(a, 0x88) = r0;
    f(a, 0x8c) = r1;
    f(a, 0x90) = r2;
    f(a, 0x94) = w0;
    f(a, 0xa4) = w0;
    f(a, 0x98) = s * qx;
    f(a, 0x9c) = s * qy;
    f(a, 0xa0) = s * qz;
    f(a, 0xb4) = s * -0.0f;
    f(a, 0xa8) = bx;
    f(a, 0xac) = by;
    f(a, 0xb0) = bz;
}

}  // namespace gowc::game

namespace gowc::game {

// @gow2 00088d24  the owner stood upright (row 1 = (0, 1, 0), 0x88938) and, moving (speed +0x38 > 0), turned to face
// its velocity v / speed (0x88ba4)
void ai_owner_orient_b180(u8* tb, const engine::Vec4* v) {
    engine::Vec4 up;
    up.y = 1.0f;
    up.x = 0.0f;
    up.z = 0.0f;
    up.w = 0.0f;
    ai_owner_up_set_b180(tb, &up);
    const f32 sp = f(tb, 0x38);
    if (!(sp > 0.0f)) return;
    engine::Vec4 d;
    d.x = f32(v->x) / sp;
    d.z = f32(v->z) / sp;
    d.w = f32(v->w) / sp;
    d.y = f32(v->y) / sp;
    ai_owner_face_b180(tb, &d);
}

}  // namespace gowc::game

namespace gowc::game {

// @gow2 00088dc8  the turn block's step (tb = actor +0x568, its owner at +0x20): the push `acc` clipped on the plane
// (0x8860c) and capped at +0x3c; the velocity v = speed (+0x38) * plane + dt * push / mass (+0x30), brought up to at
// least the owner's +0x5e0 record's +8 * 16, then capped at +0x44; +0x38 = |v|; the owner's body (+0x38) velocity
// (+0xe0) = v + the impulse (+0x10, then cleared); the owner placed at its point + off + dt * that velocity
// (0x88a88) and turned along v (0x88d24)
void ai_turn_step_b180(u8* tb, f32 dt, engine::Vec4 acc, engine::Vec4 off) {
    engine::Vec4 c;
    ai_velocity_clip_b180(&c, tb, dt, &acc);
    f32 cx = c.x, cy = c.y, cz = c.z, cw = c.w;
    {
        const f32 lim = f(tb, 0x3c);
        const f32 l2 = cz * cz + (cx * cx + cy * cy);
        if (!(lim * lim >= l2)) {
            const f32 k = lim / std::sqrt(l2);
            cw = cw * k;
            cx = cx * k;
            cy = cy * k;
            cz = cz * k;
        }
    }
    const f32 mass = f(tb, 0x30);
    alignas(16) u8 pb[16];
    owner_plane_flipped2(pb, tb);
    const f32 sp = f(tb, 0x38);
    u8* a = p8(w(tb, 0x20));
    f32 vx = sp * f32(f(pb, 0)) + dt * (cx / mass);
    f32 vw = sp * f32(f(pb, 0xc)) + dt * (cw / mass);
    f32 vz = sp * f32(f(pb, 8)) + dt * (cz / mass);
    f32 vy = sp * f32(f(pb, 4)) + dt * (cy / mass);
    {
        const f32 lo = f32(f(p8(w(a, 0x5e0)), 8)) * 16.0f;
        const f32 l2 = vz * vz + (vx * vx + vy * vy);
        if (!(lo * lo <= l2)) {
            const f32 k = lo / std::sqrt(l2);
            vw *= k;
            vx *= k;
            vy *= k;
            vz *= k;
        }
    }
    {
        const f32 hi = f(tb, 0x44);
        const f32 l2 = vz * vz + (vx * vx + vy * vy);
        if (!(hi * hi >= l2)) {
            const f32 k = hi / std::sqrt(l2);
            vw *= k;
            vx *= k;
            vy *= k;
            vz *= k;
        }
    }
    f(tb, 0x38) = std::sqrt(vz * vz + (vx * vx + vy * vy));
    const u32 body = a ? addr_of(a) + 0x38 : 0u;   // (the PS3 writes through 0 + 0xe0 with no owner)
    u8* e = p8(body + 0xe0);
    f(e, 8) = vz + f32(f(tb, 0x18));
    f(e, 4) = vy + f32(f(tb, 0x14));
    f(e, 0xc) = vw + f32(f(tb, 0x1c));
    f(e, 0) = vx + f32(f(tb, 0x10));
    f(tb, 0x10) = 0.0f;
    f(tb, 0x1c) = 0.0f;
    f(tb, 0x14) = 0.0f;
    f(tb, 0x18) = 0.0f;
    alignas(16) u8 pos[16];
    owner_vec_b8_2(pos, tb);
    engine::Vec4 np;
    np.w = 1.0f;
    np.x = dt * f32(f(e, 0)) + (f32(off.x) + f32(f(pos, 0)));
    np.y = dt * f32(f(e, 4)) + (f32(off.y) + f32(f(pos, 4)));
    np.z = dt * f32(f(e, 8)) + (f32(off.z) + f32(f(pos, 8)));
    ai_owner_place_set_b180(tb, &np);
    engine::Vec4 v;
    v.x = vx;
    v.y = vy;
    v.z = vz;
    v.w = vw;
    ai_owner_orient_b180(tb, &v);
}

}  // namespace gowc::game

extern "C" { extern gowc::be<gowc::u32> g_00577518; }   // the object handle table

namespace gowc::game {
namespace {
// a node's world matrix: +0x70 (rebuilt when stale) when it follows a joint, else its local one (+0x20)
const u8* node_world_b180(u8* n) {
    if (s16(u16(*reinterpret_cast<be<u16>*>(n + 0x60))) == -1) return n + 0x20;
    if (u64(*reinterpret_cast<be<u64>*>(n + 0x68)) != u64(engine::g_xform_stamp))
        engine::node_update_world(reinterpret_cast<engine::WorldNode*>(n), engine::g_xform_stamp);
    return n + 0x70;
}
}  // namespace

// @gow2 00082820  (a sphere query's report, its slot in the TOC used by 0x837b8) the actors' push apart: the hit
// shape's owner instance (+0x18) names, by the first entry of its +0xf4 list whose handle has no top bits, an object
// (handle table 0x577518, +8); when the two places (the owner's and the query's actor's body +4, world row 3) are
// closer than their radii (+0x120 each), the query's out vector (+0x20) gets (mine - theirs) / -|mine - theirs|^2
// added (w too) and the answer is 0; else 11 (go on)
s32 ai_push_apart_report_b180() {
    const CollHit2& hit = coll_hit2();
    const u32 shape = hit.shape;
    u8* in = p8(shape ? u32(w(p8(shape), 0x18)) : 0u);
    const CollQuery2& q = coll_query2();
    u8* out = p8(q._20);
    u8* me = p8(q.data);
    u32 h = 0;
    if (const u32 head = w(in, 0xf4)) {
        for (u32 n = w(p8(head), 0); n != head; n = w(p8(n), 0)) {
            if ((u32(w(p8(n), 8)) & 0xe0000000u) == 0) {
                h = w(p8(n), 8);
                break;
            }
        }
    }
    if (h & 0xe0000000u) return engine::kCollContinue;
    const u32 slot = u32(g_00577518) + 8 + (h & 0x1ff) * 12;
    if (u32(w(p8(slot), 0)) != h) return engine::kCollContinue;
    u8* other = p8(w(p8(slot), 8));
    if (!other) return engine::kCollContinue;
    const u8* m1 = node_world_b180(in);
    const f32 x1 = f(const_cast<u8*>(m1), 0x30), w1 = f(const_cast<u8*>(m1), 0x3c), z1 = f(const_cast<u8*>(m1), 0x38),
              y1 = f(const_cast<u8*>(m1), 0x34);
    u8* m2 = const_cast<u8*>(node_world_b180(p8(w(me, 4))));
    const f32 r = f32(f(other, 0x120)) + f32(f(me, 0x120));
    const f32 x2 = f(m2, 0x30), y2 = f(m2, 0x34), z2 = f(m2, 0x38);
    const f32 dist = std::sqrt((z2 - z1) * (z2 - z1) + ((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1)));
    if (r <= dist) return engine::kCollContinue;
    const f32 dy = y1 - y2, dx = x1 - x2, dz = z1 - z2;
    const f32 l2 = dz * dz + (dx * dx + dy * dy);
    if (l2 <= 0.0f) return 0;
    const f32 n = -l2;
    const f32 dw = w1 - f32(f(m2, 0x3c));
    f(out, 4) = dy / n + f32(f(out, 4));
    f(out, 0xc) = dw / n + f32(f(out, 0xc));
    f(out, 0) = dx / n + f32(f(out, 0));
    f(out, 8) = dz / n + f32(f(out, 8));
    return 0;
}

}  // namespace gowc::game

namespace gowc::game {

// @gow2 000837b8  the push away from other actors near o: a sphere query (category 3, the report 0x82820, the body
// +0x38 as the data, its +4 to skip) at the body's place (+0x80) + (o +0x15c / 2) * its row 1 (+0x60), h = (o +0x158 + o +0x15c)
// / 2, radius h * 12, through the default level; the summed push divided by the number of contacts, x/y/z made unit
// length (unless zero); 0 with no contacts
engine::Vec4* ai_push_apart_b180(engine::Vec4* out, u8* o) {
    const f32 half = f32(f(o, 0x15c)) * 0.5f;
    const f32 h = f32(f(o, 0x158)) * 0.5f + half;
    out->x = 0.0f;
    out->y = 0.0f;
    out->z = 0.0f;
    out->w = 0.0f;
    u8* body = o + 0x38;
    CollQuery2& q = coll_query2();
    q._00 = 3u;
    q.report = ai_push_apart_report_b180;
    q._10[1] = u32(w(o, 0x3c));
    q._10[2] = 0u;
    q._20 = addr_of(out);
    q.mask = 0u;
    q.flags = 0u;
    q._10[0] = 0u;
    q.data = addr_of(body);
    engine::Vec4 c;
    c.x = half * f32(f(body, 0x60)) + f32(f(body, 0x80));
    c.y = half * f32(f(body, 0x64)) + f32(f(body, 0x84));
    c.z = half * f32(f(body, 0x68)) + f32(f(body, 0x88));
    c.w = half * f32(f(body, 0x6c)) + f32(f(body, 0x8c));
    const s32 n = level_touch_bounds2(h * 12.0f, u32(g_006b9ce8), c);
    if (n == 0) return out;
    const f32 fn = f32(f64(u64(u32(n))));
    f32 x = f32(out->x) / fn, z = f32(out->z) / fn, wv = f32(out->w) / fn, y = f32(out->y) / fn;
    const f32 len = std::sqrt(z * z + (x * x + y * y));
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        z *= k;
        x *= k;
        y *= k;
    }
    out->x = x;
    out->y = y;
    out->z = z;
    out->w = wv;
    return out;
}

}  // namespace gowc::game

extern "C" {
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block
extern gowc::be<gowc::u16> g_005434a0;   // the difficulty (an index into its rows)
}
namespace gowc::engine {
f32 obj_time_rate2(ObjHdr* o, s32 group);       // 0x24be88 (class3_track2.cpp)
void* find_named_hash2(u32 hash, u8* level);    // 0x232f44 (named_find.cpp)
}

namespace gowc::game {
f32 hv_take_hit2(f32 dmg, u8* hv, u32 r4, u32 attacker, s32 move, s32 cls, u32 want, engine::Vec4 push, u32 team,
                 u32 flags);   // 0xeeeac (combat_contact2.cpp)
void ai_move_request2(f32 speed, u8* out, u8* actor, engine::Vec4 to, u32 tag, s32 exact);   // 0x81510 (ai_actor_init_b179.cpp)

// @gow2 00083944  a timed blow (st: +0 / +8 / +0xc the push offsets, +0x10 the damage, +0x14 the wait, +0x18 the
// target's name hash) from the actor o: with hit volumes (body +0x1c0) and the wait run out (it counts down by the
// body's time rate; a damage of 0 only counts down), the hit volumes take damage +0x10 * the difficulty row's +4
// (GBL_Global +0xc4, rows of 0x38) pushed along o's facing (its instance's row 2 + the offsets, x/z unit length)
// * 6 * 16 * rate * slot 15, from no attacker, at the named target (flags 0xe when its +0x2b has 0x10, else 8);
// the wait set to 1. Then the move request (+0) cleared to a stop (0x81510)
void ai_timed_blow_b180(u8* st, u8* o) {
    u8* body = o + 0x38;
    u8* hv = p8(w(body, 0x1c0));
    if (hv) {
        const f32 rate = engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(body, 4))), 0);
        f32 dmg = f(st, 0x10);
        bool fire = false;
        if (dmg != 0.0f) {
            if (f32(f(st, 0x14)) == 0.0f) {
                if (dmg < 0.0f) dmg = 0.0f;
                fire = true;
            }
        }
        if (!fire) {
            f32 left = f32(f(st, 0x14)) - rate;
            if (left < 0.0f) left = 0.0f;
            f(st, 0x14) = left;
        } else {
            const u8* m = node_world_b180(p8(w(o, 0x3c)));
            const f32 fx = f32(f(st, 0)) + f32(f(const_cast<u8*>(m), 0x20));
            const f32 fz = f32(f(const_cast<u8*>(m), 0x28)) + f32(f(st, 8));
            const f32 fw = f(const_cast<u8*>(m), 0x2c);
            const f32 ow = f(st, 0xc);
            const f32 len = std::sqrt(fz * fz + (fx * fx + 0.0f));
            f32 nx = fx, nz = fz, ny = 0.0f;
            if (len != 0.0f) {
                const f32 k = 1.0f / len;
                nx = fx * k;
                nz = fz * k;
                ny = ((k * 0.0f) * 6.0f) * 16.0f;
            }
            const f32 s = engine::vcall<f32>(o, 15);
            u32 want = 0, flags = 8;
            if (const u32 hash = w(st, 0x18)) {
                if (u8* t = static_cast<u8*>(engine::find_named_hash2(hash, nullptr))) {
                    want = addr_of(t);
                    flags = (t[0x2b] & 0x10) ? 0xeu : 8u;
                }
            }
            const u32 g = u32(g_00576790) + 0xc4;
            u32 rows = 0;
            if (const s32 v = s32(u32(w(p8(g), 0)))) rows = u32((v >> 12) + s32(g));
            const u8* row = p8(rows + u32(s32(s16(u16(g_005434a0)))) * 0x38u);
            const f32 amount = dmg * f32(f(const_cast<u8*>(row), 4));
            engine::Vec4 push;
            push.x = ((rate * ((nx * 6.0f) * 16.0f))) * s;
            push.y = (rate * ny) * s;
            push.z = ((rate * ((nz * 6.0f) * 16.0f))) * s;
            push.w = (rate * (((fw + ow) * 6.0f) * 16.0f)) * s;
            hv_take_hit2(amount, hv, addr_of(o), 0, -1, -1, want, push, 0, flags);
            f(st, 0x14) = 1.0f;
        }
    }
    engine::Vec4 zero;
    zero.x = 0.0f;
    zero.y = 0.0f;
    zero.z = 0.0f;
    zero.w = 0.0f;
    ai_move_request2(0.0f, st, o, zero, 0, 0);
}

}  // namespace gowc::game
