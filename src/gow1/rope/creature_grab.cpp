// SuperMedo God of War Collection PC - decompiled GOW1: the creature's grab search (0x90310-0x92efc):
// a sphere around the creature's chest asks the level for an object it can grab (a ledge, a handle, another
// creature's grab joint; the report 0x91e64 keeps the best one in g_grab_search) and the creature takes hold
// of it by the object's kind (its instance's +0xec flags). Also the hold of a creature tied to another
// (0x90764 / 0x90984), the move of one holding on (0x90ec0) and of one hanging on a rope (0x925b4-0x92de8).
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "gow1/game/game_object.h"
#include "gow1/rope/creature.h"
#include "gow1/rope/rope.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/model.h"
#include "gow1/game/combat_ctl.h"
#include "gow1/game/script_entities.h"
#include "gow1/engine/coll_query.h"

extern "C" {
// not decompiled yet
extern gowc::be<gowc::u32> g_00563984;          // the default level
extern gowc::bep<void> g_0053a6b4;              // the object handle table
extern gowc::be<gowc::f32> g_00539c34;          // the steepest ground a landing keeps its feet on
extern gowc::be<gowc::u32> g_00539c3c;          // the ground material flags' base
extern gowc::be<gowc::f32> g_0052b750;          // the frame's scaled step
extern gowc::be<gowc::f32> g_00539bf8;          // the gravity scale
}

namespace gowc::engine {
void actor_untie(Actor* a);                     // 0x5faac actor.cpp
}
namespace gowc::game {
void creature_ai_state_rename_all(u8* ai, u32 id, const char* name);   // 0x12798 creature_ai_b.cpp
}

namespace gowc::rope {

using engine::Vec4;

GrabSearch g_grab_search;   // @gow1 0053aecc
Vec4 g_tied_point;          // @gow1 0053af30

namespace {
template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// the object of a handle (null: stale or not an object handle)
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12;
    if (u32(*ptr<be<u32>>(e)) != h) return nullptr;
    return ptr<u8>(u32(*ptr<be<u32>>(e + 8)));
}

// the creature's rope (vtable slot 6; null: none)
SkinnedRope* held_rope(Creature* c) { return engine::vcall<SkinnedRope*>(c, 6); }

// the template entry's data
u8* tdata(const Creature* c) { return ptr<u8>(u32(fld<be<u32>>(c->tmpl.get(), 8))); }
f32 tfloat(const Creature* c, u32 off) { return fld<be<f32>>(tdata(c), off); }

// how far the stance's clip has played (time / length; the length 0 without a clip)
f32 clip_progress(const Creature* c) {
    u8* clip = fld<bep<u8>>(c->stance.get(), 0xc4).get();
    f32 len = 0.0f;
    if (u8* a = fld<bep<u8>>(clip, 0x3c).get()) len = fld<be<f32>>(a, 0x1c);
    return f32(fld<be<f32>>(clip, 0xc)) / len;
}

// the stance's move code (+0xd6)
u16 stance_move(const Creature* c) { return fld<be<u16>>(c->stance.get(), 0xd6); }
}  // namespace

// @gow1 00060318  the creature `c` ties itself to `obj` (state bit 0x4000, the tie's kind at +0x180; obj gets
// bit 0x8000, the kind, the joint and c as its second link). For the player (state bit 31) the scripts hear
// event 0x418 with what was taken hold of (by the kind's low byte), and a hold that has a button gets its
// HUD icon in slot 2: a ledge whose data says so (kind 2) 13, a handle with its bit 2 (kind 0x10) 11.
void actor_tie(void* c, void* obj, s32 joint, u32 kind) {
    fld<bep<void>>(c, 0x174) = obj;
    fld<be<u32>>(c, 0x180) = kind;
    fld<be<u32>>(c, 0x160) = u32(fld<be<u32>>(c, 0x160)) | 0x4000;
    if (!obj) return;
    fld<be<u32>>(obj, 0x180) = kind;
    fld<be<s32>>(obj, 0x17c) = joint;
    fld<be<u32>>(obj, 0x160) = u32(fld<be<u32>>(obj, 0x160)) | 0x8000;
    fld<bep<void>>(obj, 0x178) = c;
    if (s32(fld<be<u32>>(c, 0x160)) >= 0) return;
    auto* in = fld<bep<engine::Instance>>(c, 4).get();
    u8* l = static_cast<u8*>(fld<bep<void>>(c, 0x174).get());
    u32 what = 0;
    s32 icon = -1;
    switch (static_cast<u8*>(c)[0x183]) {
    case 1:
    case 4:
    case 8:
        what = fld<be<u32>>(l, 0x26c);
        break;
    case 2:
        what = fld<be<u32>>(l, 0x26c);
        if (u32(fld<be<u32>>(fld<bep<u8>>(l, 0x248).get(), 0x104)) & 8) icon = 0xd;
        break;
    case 0x10:
        what = fld<be<u32>>(l, 0x1bc);
        if (u32(fld<be<u32>>(fld<bep<u8>>(l, 0x1ac).get(), 0x154)) & 2) icon = 0xb;
        break;
    case 0x20:
    case 0x40:
        game::script_event_post(0x418, fld<be<u32>>(l, 0x1b8), 0, 0, in);
        return;
    default:
        break;
    }
    game::script_event_post(0x418, what, 0, 0, in);
    if (icon != -1) game::prompt_set(2, icon);
}

// @gow1 00090310  (empty)
void creature_grab_nop_a() {}

// @gow1 0009075c  (empty)
void creature_grab_nop_b() {}

// The search: the centre is the transform's position raised by half the height (size.y along row 1) and
// moved half the depth (size.z) forward; a sphere of 32 there, the report keeping the best grab. Returns the
// object found (0: none).
// @gow1 00090314
u32 creature_grab_search(Creature* c) {
    GrabSearch& g = g_grab_search;
    g.hit = 0;
    g.found = 0;
    const be<f32>* m = c->xf.m;
    const f32 sy = c->size.y, sz = c->size.z;
    g.center.x = std::fmaf(sy * f32(m[4]), 0.5f, m[12]) - sz * f32(m[8]) * 0.5f;
    g.center.y = std::fmaf(sy * f32(m[5]), 0.5f, m[13]) - sz * f32(m[9]) * 0.5f;
    g.center.z = std::fmaf(sy * f32(m[6]), 0.5f, m[14]) - sz * f32(m[10]) * 0.5f;
    g.center.w = std::fmaf(sy * f32(m[7]), 0.5f, m[15]) - sz * f32(m[11]) * 0.5f;
    g.facing = Vec4{-f32(m[8]), -f32(m[9]), -f32(m[10]), -f32(m[11])};
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0x00631800u;
    q.mask = 0;
    q.report = creature_grab_report;
    q._10[5] = 0;
    q._10[1] = addr_of(c->instance.get());
    q.flags = 0;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    gowc::engine::level_touch_bounds(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), g.center, 32.0f);
    return g.found;
}

// Takes hold of `obj` (flags bit 17 off): by its instance's +0xec kind 0x800 (1), 0x1000 (2, or 0x80000002
// with `alt`), 0x200000 (0x10, the clip slots 0x5f..0x61 from the object's +0x1ac data, g_grab_search._28
// cleared), 0x400000 (0x20, or 0x40 with state bit 9; slots 0x62 / 0x63), 0x10000 (4), 0x20000 (8, +0x2a4
// cleared); then the hold (+0x310) gets the normal (`n` flattened onto x / z, unit, w kept) and the point
// `p`.
// @gow1 0009048c
void creature_grab_take(Creature* c, u8* obj, Vec4 n, Vec4 p, s32 joint, s32 alt) {
    const u32 kind = fld<be<u32>>(fld<bep<u8>>(obj, 4).get(), 0xec);
    c->flags = u32(c->flags) & ~0x20000u;
    const f32 nx = n.x, nz = n.z, nw = n.w;
    if (kind & 0x800) {
        actor_tie(c, obj, joint, 1);
    } else if (kind & 0x1000) {
        actor_tie(c, obj, joint, alt == 0 ? 2u : 0x80000002u);
    } else if (kind & 0x200000) {
        actor_tie(c, obj, joint, 0x10);
        game::creature_ai_state_rename_all(fld<bep<u8>>(c->stance.get(), 0x9c).get(), 0x5f, reinterpret_cast<const char*>(fld<bep<u8>>(obj, 0x1ac).get() + 0x88));
        game::creature_ai_state_rename_all(fld<bep<u8>>(c->stance.get(), 0x9c).get(), 0x60, reinterpret_cast<const char*>(fld<bep<u8>>(obj, 0x1ac).get() + 0xa0));
        game::creature_ai_state_rename_all(fld<bep<u8>>(c->stance.get(), 0x9c).get(), 0x61, reinterpret_cast<const char*>(fld<bep<u8>>(obj, 0x1ac).get() + 0xb8));
        g_grab_search._28 = 0;
    } else if (kind & 0x400000) {
        actor_tie(c, obj, joint, u32(c->state) & 0x200 ? 0x40u : 0x20u);
        game::creature_ai_state_rename_all(fld<bep<u8>>(c->stance.get(), 0x9c).get(), 0x62, reinterpret_cast<const char*>(fld<bep<u8>>(obj, 0x1ac).get() + 0x14));
        game::creature_ai_state_rename_all(fld<bep<u8>>(c->stance.get(), 0x9c).get(), 0x63, reinterpret_cast<const char*>(fld<bep<u8>>(obj, 0x1ac).get() + 0x2c));
    } else if (kind & 0x10000) {
        actor_tie(c, obj, joint, 4);
    } else if (kind & 0x20000) {
        actor_tie(c, obj, joint, 8);
        c->_2a4 = 0.0f;
    }
    f32 x = nx, y = 0.0f, z = nz;
    const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, 0.0f)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        z = inv * nz;
        x = inv * nx;
        y = inv * 0.0f;
    }
    u8* hold = c->_310;
    *reinterpret_cast<Vec4*>(hold + 4) = Vec4{x, y, z, nw};
    *reinterpret_cast<Vec4*>(c->_310.get() + 0x14) = p;
}

// The grab search's report (0x91e64): the shape's owner (the hit instance) holds the object through its first
// object handle child; an object standing or landed (state bit 0 / 1) offers its grab joints (vtable slot
// 14: a count at +0x24, up to 8 joints from +4, the reach's height +0x28, radius +0x2c, facing +0x30 and
// depth +0x34, all but the facing * 16) or, with none, the four sides of its box (size x / z, 16 up). A
// joint (visible; its world matrix) within the height of the centre, the centre in front of the joint moved
// `depth` back along its row 2, the joint within the radius across, its row 2 against the creature's facing
// (below -facing) and the creature on the side the moved joint faces; a side within 20 of the centre, its
// normal against the facing (below -0.5). The first that fits stops the query.
// @gow1 00091e64
s32 creature_grab_report() {
    GrabSearch& g = g_grab_search;
    const u32 hit = addr_of(engine::g_coll_hit.instance.get());
    if (!hit) return engine::kCollContinue;
    u8* in = ptr<u8>(hit);
    u32 h = 0;
    if (u8* ring = fld<bep<u8>>(in, 0xf4).get()) {
        for (u8* l = fld<bep<u8>>(ring, 0).get(); l != ring; l = fld<bep<u8>>(l, 0).get()) {
            if (!(u32(fld<be<u32>>(l, 8)) & 0xe0000000u)) {
                h = fld<be<u32>>(l, 8);
                break;
            }
        }
    }
    u8* obj = handle_obj(h);
    if (!obj) return engine::kCollContinue;
    auto* a = reinterpret_cast<engine::Actor*>(obj);
    if (!(u32(a->state) & 1) && !(u32(a->state) & 2)) return engine::kCollContinue;
    const f32 cx = g.center.x, cy = g.center.y, cz = g.center.z;
    const f32 fx = g.facing.x, fy = g.facing.y, fz = g.facing.z;
    u8* list = engine::vcall<u8*>(obj, 14);
    const s32 n = list ? s32(fld<be<s32>>(list, 0x24)) : 0;
    if (n != 0) {
        if (n <= 0) return engine::kCollContinue;
        auto* model = fld<bep<engine::Model>>(in, 0xfc).get();
        for (s32 i = 0; i < n; ++i) {
            const s32 j = fld<be<s32>>(list, 4 + 4 * u32(i));
            if (j == -1) continue;
            if (!((1u << (u32(j) & 31)) & u32(model->joint_visible[u32(j) >> 5]))) continue;
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            const engine::Mat4 jm = model->world_joints.get()[j];
            const f32 r2x = jm.m[8], r2y = jm.m[9], r2z = jm.m[10], r2w = jm.m[11];
            const f32 px = jm.m[12], py = jm.m[13], pz = jm.m[14], pw = jm.m[15];
            if (f32(fld<be<f32>>(list, 0x28)) * 16.0f <= std::fabs(py - cy)) continue;
            const f32 depth = fld<be<f32>>(list, 0x34);
            const f32 bx = px - (r2x * depth) * 16.0f;
            const f32 by = py - (r2y * depth) * 16.0f;
            const f32 bz = pz - (r2z * depth) * 16.0f;
            if (std::fmaf(r2z, cz - bz, std::fmaf(r2x, cx - bx, r2y * (cy - by))) <= 0.0f) continue;
            const f32 ax = px - cx, az = pz - cz;
            if (f32(fld<be<f32>>(list, 0x2c)) * 16.0f <= std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, 0.0f))))
                continue;
            f32 dx = bx - cx, dy = 0.0f, dz = bz - cz;
            const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                dz = dz * inv;
                dx = dx * inv;
                dy = inv * 0.0f;
            }
            if (std::fmaf(fz, r2z, std::fmaf(r2x, fx, r2y * fy)) >= -f32(fld<be<f32>>(list, 0x30))) continue;
            if (std::fmaf(dz, fz, std::fmaf(dx, fx, dy * fy)) <= 0.0f) continue;
            g.hit = hit;
            g.found = addr_of(obj);
            g.index = u32(i);
            g.joint = j;
            g.point = Vec4{px, py, pz, pw};
            g.normal = Vec4{r2x, r2y, r2z, r2w};
            return engine::kCollStop;
        }
        return engine::kCollContinue;
    }
    // the box's four sides: their points (local) and outward normals
    const be<f32>* m = a->xf.m;
    const f32 sx = a->size.x, sz = a->size.z;
    const Vec4 pts[4] = {{0.0f, 16.0f, sz * -0.5f, 1.0f},
                         {sx * 0.5f, 16.0f, 0.0f, 1.0f},
                         {0.0f, 16.0f, sz * 0.5f, 1.0f},
                         {sx * -0.5f, 16.0f, 0.0f, 1.0f}};
    const Vec4 nrm[4] = {{-f32(m[8]), -f32(m[9]), -f32(m[10]), -f32(m[11])},
                         {m[0], m[1], m[2], m[3]},
                         {m[8], m[9], m[10], m[11]},
                         {-f32(m[0]), -f32(m[1]), -f32(m[2]), -f32(m[3])}};
    for (int i = 0; i < 4; ++i) {
        const f32 x = pts[i].x, y = pts[i].y, z = pts[i].z, w = pts[i].w;
        const f32 wx = std::fmaf(m[12], w, std::fmaf(m[8], z, std::fmaf(m[0], x, f32(m[4]) * y)));
        const f32 wy = std::fmaf(w, m[13], std::fmaf(z, m[9], std::fmaf(m[1], x, y * f32(m[5]))));
        const f32 wz = std::fmaf(w, m[14], std::fmaf(z, m[10], std::fmaf(x, m[2], y * f32(m[6]))));
        const f32 ww = std::fmaf(w, m[15], std::fmaf(z, m[11], std::fmaf(x, m[3], y * f32(m[7]))));
        const f32 ex = wx - cx, ey = wy - cy, ez = wz - cz;
        if (std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))) >= 20.0f) continue;
        const Vec4& nv = nrm[i];
        if (!(std::fmaf(f32(nv.z), fz, std::fmaf(f32(nv.x), fx, f32(nv.y) * fy)) < -0.5f)) continue;
        g.hit = hit;
        g.found = addr_of(obj);
        g._4c = pts[i];
        g.normal = nv;
        g.joint = -1;
        g.point = Vec4{wx, wy, wz, ww};
        return engine::kCollStop;
    }
    return engine::kCollContinue;
}

namespace {
// The checks of a creature holding on (state bit 14) that end the hold (true: untie). The other actor must
// stand or have landed (state bit 0 / 1), the creature stand or be on a ledge (bit 0 / 9) with no clip
// playing and bit 19 clear. Then by the tie (+0x180):
//   bit 1 on an object of kind 0x1000: with flags bit 17 the hold waits for move 0x54 (then the bit goes
//     and the other's +0x282 gets bit 1); without it, and +0x2f8 bit 8, the creature is pulled along: +0x248
//     z = its speed since +0x108 (0 below 1.6 a frame or with +0x2f8 bit 7; capped at the template's +0xec
//     * 16, negative going forward), the other checks skipped (a speed of 160 or more falls through);
//   bit 0: with +0x2f8 bit 8 and bit 10 the throw is wound up (the timer, flags bit 17); with flags bit 17
//     the other is thrown: event 0x41d, its motion state 2, its velocity pushed back along the creature's
//     row 2 by the template's +0x194 .. +0x1a0 (by its slot 28) mixed by timer / +0x1ac, times 16; +0x2f8
//     bit 0 and flags bit 17 cleared;
//   bit 4: g_grab_search._28 counts; move 0x60 with +0x2f8 bit 12 resets it and keeps the hold; move 0x61
//     ends it when its clip is done (the other's kind bit 21 cleared); else (+0x2f8 bit 8 keeps it) the
//     hold is kept while the creature faces away from the other's joint (dot with `d` at most 0.5) on
//     kind 0x200000;
//   bits 5 / 6: move 0x62 waits for the other's +0x1ac data +0xb4 bit 0 (and +0x2f8 bit 8 clear); other
//     moves for the clip to end (the other's kind bit 22 cleared);
//   bit 2: move 0x5d with its clip done; bit 3: move 0x5e with its clip done ends it (otherwise kept).
// `ox` / `oy` / `oz` are the point the creature is put at this frame.
bool hold_ends(Creature* c, f32 dt, Vec4 d, f32 ox, f32 oy, f32 oz) {
    engine::Actor* l = c->link.get();
    if (!l) return true;
    const u32 ls = l->state;
    if (!(ls & 1) && !(ls & 2)) return true;
    const u32 st = c->state;
    if (!(st & 1) && !(st & 0x200)) return true;
    if (fld<be<u32>>(c->anim_ctl.get(), 0x4c) != 0) return true;
    if (st & 0x80000) return true;
    u32 tie = c->_180;
    const be<f32>* m = c->xf.m;
    if ((tie & 2) && (u32(fld<be<u32>>(l->instance.get(), 0xec)) & 0x1000)) {
        const u32 fl = c->flags;
        if (fl & 0x20000) {
            if (stance_move(c) != 0x54) return false;
            c->flags = fl & ~0x20000u;
            fld<u8>(l, 0x282) = u8(fld<u8>(l, 0x282) | 2);
            tie = c->_180;
        } else if (u32(c->_2f8) & 0x100) {
            bool pulled = true;
            f32 v = 0.0f;
            if (!(u32(c->_2f8) & 0x80)) {
                const f32 ey = oy - f32(c->_108.y), ex = ox - f32(c->_108.x), ez = oz - f32(c->_108.z);
                const f32 s = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))) / dt;
                if (s >= 160.0f) {
                    pulled = false;
                } else if (!(s < 1.6f)) {
                    v = s;
                    const f32 cap = tfloat(c, 0xec) * 16.0f;
                    if (!(cap > v)) v = cap;
                    if (std::fmaf(ez, m[10], std::fmaf(ex, m[8], ey * f32(m[9]))) > 0.0f) v = -v;
                }
            }
            if (pulled) {
                c->_248.z = v;
                c->_248.w = 0.0f;
                c->_248.x = 0.0f;
                c->_248.y = 0.0f;
                return false;
            }
        }
    }
    if (tie & 1) {
        const u32 e = c->_2f8;
        bool thrown;
        if (e & 0x100) {
            if (e & 0x400) {
                c->flags = u32(c->flags) | 0x20000;
                c->timer = dt + f32(c->timer);
                return false;
            }
            if (!(u32(c->flags) & 0x20000)) return false;
            thrown = true;
        } else {
            thrown = (u32(c->flags) & 0x20000) != 0;
        }
        if (thrown) {
            game::script_event_post(0x41d, 0, 0, 0, c->instance.get());
            engine::Actor* o = c->link.get();
            o->state = (u32(o->state) & 0xfffff800u) | 2;
            f32 t = f32(c->timer) / tfloat(c, 0x1ac);
            if (!(t > 0.0f)) t = 0.0f;
            else if (!(t < 1.0f)) t = 1.0f;
            const u32 i = engine::vcall<u32>(o, 28);
            const f32 lo = tfloat(c, 0x194 + 4 * i);
            const f32 s = std::fmaf(t, tfloat(c, 0x1a0 + 4 * i) - lo, lo);
            const f32 r2x = m[8], r2y = m[9], r2z = m[10], r2w = m[11];
            engine::Vec4& v = c->link->vel;
            const f32 vx = v.x, vy = v.y, vz = v.z, vw = v.w;
            v.x = vx - (s * r2x) * 16.0f;
            v.y = vy - (s * r2y) * 16.0f;
            v.z = vz - (s * r2z) * 16.0f;
            v.w = vw - (s * r2w) * 16.0f;
            c->_2f8 = u32(c->_2f8) & ~1u;
            c->flags = u32(c->flags) & ~0x20000u;
            tie = c->_180;
        }
    }
    if (tie & 0x10) {
        g_grab_search._28 = dt + f32(g_grab_search._28);
        const s16 mv = s16(stance_move(c));
        bool facing = true;
        if (mv == 0x60) {
            if (u32(c->_2f8) & 0x1000) {
                g_grab_search._28 = 0.0f;
                return false;
            }
            // NB move 0x60 goes straight to the facing test (+0x2f8 bit 8 is not looked at)
        } else if (mv == 0x61) {
            if (clip_progress(c) < 1.0f) return false;
            u8* in = reinterpret_cast<u8*>(c->link->instance.get());
            fld<be<u32>>(in, 0xec) = u32(fld<be<u32>>(in, 0xec)) & ~0x200000u;
            tie = c->_180;
            facing = false;
        } else if (u32(c->_2f8) & 0x100) {
            return false;
        }
        if (facing) {
            engine::Actor* o = c->link.get();
            u8* in = reinterpret_cast<u8*>(o->instance.get());
            const s32 joint = o->_17c;
            auto* model = fld<bep<engine::Model>>(in, 0xfc).get();
            if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
            const engine::Mat4 jm = model->world_joints.get()[joint];
            const f32 dot = std::fmaf(f32(d.z), jm.m[10], std::fmaf(f32(d.x), jm.m[8], f32(d.y) * f32(jm.m[9])));
            if (dot <= 0.5f && (u32(fld<be<u32>>(in, 0xec)) & 0x200000)) return false;
            tie = c->_180;
        }
    }
    if (tie & 0x60) {
        if (stance_move(c) == 0x62) {
            if (!(u32(fld<be<u32>>(fld<bep<u8>>(c->link.get(), 0x1ac).get(), 0xb4)) & 1)) return false;
            if (u32(c->_2f8) & 0x100) return false;
        } else {
            if (clip_progress(c) < 1.0f) return false;
            u8* in = reinterpret_cast<u8*>(c->link->instance.get());
            fld<be<u32>>(in, 0xec) = u32(fld<be<u32>>(in, 0xec)) & ~0x400000u;
            tie = c->_180;
        }
    }
    if (tie & 4) {
        if (stance_move(c) != 0x5d) return false;
        if (clip_progress(c) < 1.0f) return false;
    }
    if (!(tie & 8)) return true;
    if (stance_move(c) != 0x5e) return false;
    return clip_progress(c) >= 1.0f;
}
}  // namespace

// The move of a creature holding on to another actor (state bit 14; `d` the wanted direction scaled by .w,
// `push` an extra offset): the creature faces the hold, its row 2 the other's joint (link +0x17c, flattened)
// or the hold's normal against the other's transform (-1: the hold +4, point +0x14 through link +0x48), row
// 1 straight up, and is put at the hold point down half its height and back half its depth (with the tie
// not 0x48, at its own height: a standing tie more than 32 off unties), point.y up (g_tied_point). Tie bit
// 0 / 1 (not flags bit 17): +0x248 x / z = `d` across / along the creature, times the template's +0x188
// (by the other's slot 28) * 16, kept between +0x17c * 16 and that. The velocity is +0x248 through the
// rows (* +0x1fc.y when +0x220 is set; y keeps the old velocity and falls), and with no tie bit 1..6 the
// point moves by it and `push`. Then hold_ends may untie, and the point goes through 0x98674 (flags2 bit 4)
// and creature_step.
// @gow1 00090ec0
Vec4* creature_hold_move(Vec4* out, Creature* c, Vec4 d, Vec4 push) {
    const f32 dx = d.x, dy = d.y, dz = d.z, dw = d.w;
    const f32 qx = push.x, qy = push.y, qz = push.z, qw = push.w;
    const f32 step = g_0052b750;
    const f32 dt = step * (std::fmaf(engine::vcall<f32>(c, 25), 0.25f, 0.75f) * f32(c->_158));
    c->_23c = -1;
    c->_238 = 0;
    c->_248.y = 0.0f;
    engine::Actor* l = c->link.get();
    const s32 joint = l->_17c;
    f32 nx, ny, nz, nw, px, py, pz, pw;
    if (joint == -1) {
        u8* hold = c->_310.get();
        const be<f32>* lm = l->xf.m;
        const f32 hx = fld<be<f32>>(hold, 0x14), hy = fld<be<f32>>(hold, 0x18);
        const f32 hz = fld<be<f32>>(hold, 0x1c), hw = fld<be<f32>>(hold, 0x20);
        px = std::fmaf(hw, lm[12], std::fmaf(hz, lm[8], std::fmaf(hx, lm[0], hy * f32(lm[4]))));
        py = std::fmaf(hw, lm[13], std::fmaf(hz, lm[9], std::fmaf(hx, lm[1], hy * f32(lm[5]))));
        pz = std::fmaf(hw, lm[14], std::fmaf(hz, lm[10], std::fmaf(hx, lm[2], hy * f32(lm[6]))));
        pw = std::fmaf(hw, lm[15], std::fmaf(hz, lm[11], std::fmaf(hx, lm[3], hy * f32(lm[7]))));
        nx = -f32(fld<be<f32>>(hold, 4));
        ny = -f32(fld<be<f32>>(hold, 8));
        nz = -f32(fld<be<f32>>(hold, 0xc));
        nw = -f32(fld<be<f32>>(hold, 0x10));
    } else {
        auto* model = fld<bep<engine::Model>>(l->instance.get(), 0xfc).get();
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
    be<f32>* m = c->xf.m;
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
        const f32 cy = std::fmaf(m[6], m[8], -(f32(m[4]) * f32(m[10])));
        const f32 cx = std::fmaf(m[5], m[10], -(f32(m[6]) * f32(m[9])));
        const f32 cz = std::fmaf(m[4], m[9], -(f32(m[5]) * f32(m[8])));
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
    c->_248 = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
    u32 tie = c->_180;
    if (((tie & 1) || (tie & 2)) && !(u32(c->flags) & 0x20000)) {
        const f32 sx = dw * dx, sy = dw * dy, sz = dw * dz;
        const f32 across = std::fmaf(sz, m[2], std::fmaf(sx, m[0], sy * f32(m[1])));
        const f32 along = -std::fmaf(sz, m[10], std::fmaf(sx, m[8], sy * f32(m[9])));
        f32 ax = 0.0f, az = 0.0f;
        if (across != 0.0f || along != 0.0f) {
            const f32 lo = tfloat(c, 0x17c + 4 * engine::vcall<u32>(c->link.get(), 28));
            const f32 hi = tfloat(c, 0x188 + 4 * engine::vcall<u32>(c->link.get(), 28)) * 16.0f;
            ax = across * hi;
            az = along * hi;
            const f32 len = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, 0.0f)));
            // the length kept between lo * 16 and hi
            bool scale;
            f32 to;
            if (!(hi >= len)) {
                scale = true;
                to = hi;
            } else {
                to = lo * 16.0f;
                scale = !(to <= len);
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
        c->_248.x = ax;
        c->_248.z = az;
        tie = c->_180;
    }
    // the hold point down half the height (row 1) and back half the depth (row 2); the original keeps the
    // rows read before a possible untie for these, and reads row 1 again after it for the point.y step
    const f32 sy = c->size.y, sz = c->size.z;
    const f32 r2x = m[8], r2y = m[9], r2z = m[10], r2w = m[11];
    const f32 s1x = m[4], s1z = m[6], s1w = m[7];
    f32 r1x = m[4], r1y = m[5], r1z = m[6], r1w = m[7];
    f32 y = py - std::fmaf(sy * r1y, 0.5f, -((sz * r2y) * 0.5f));
    if (!(tie & 0x48)) {
        const f32 cur = m[13];
        if ((tie & 1) && std::fabs(cur - y) > 32.0f) {
            engine::actor_untie(c);
            r1x = m[4];
            r1y = m[5];
            r1z = m[6];
            r1w = m[7];
        }
        y = cur;
    }
    const f32 h = c->point.y;
    const f32 oy = std::fmaf(h, r1y, y);
    const f32 ox = std::fmaf(h, r1x, px - std::fmaf(sy * s1x, 0.5f, -((sz * r2x) * 0.5f)));
    const f32 ow = std::fmaf(h, r1w, pw - std::fmaf(sy * s1w, 0.5f, -((sz * r2w) * 0.5f)));
    const f32 oz = std::fmaf(h, r1z, pz - std::fmaf(sy * s1z, 0.5f, -((sz * r2z) * 0.5f)));
    g_tied_point = Vec4{ox, oy, oz, ow};
    *out = Vec4{ox, oy, oz, ow};
    // the velocity: +0x248 through the rows (x along row 0, y row 1, z against row 2)
    f32 k = 1.0f;
    const f32 vy0 = c->vel.y;
    if (u32(c->_220) != 0) k = c->_1fc.y;
    const f32 ax = c->_248.x, ay = c->_248.y, az = c->_248.z;
    const f32 ty = vy0 + std::fmaf(k, ax * f32(m[1]), ay * f32(m[5]));
    const f32 tz = std::fmaf(k, ax * f32(m[2]), ay * f32(m[6])) + 0.0f;
    const f32 tx = std::fmaf(k, ax * f32(m[0]), ay * f32(m[4])) + 0.0f;
    const f32 tw = std::fmaf(k, ax * f32(m[3]), ay * f32(m[7])) + 0.0f;
    f32 vy = std::fmaf(k, -f32(m[9]) * az, ty);
    f32 vz = std::fmaf(k, -f32(m[10]) * az, tz);
    f32 vx = std::fmaf(k, -f32(m[8]) * az, tx);
    f32 vw = std::fmaf(k, -f32(m[11]) * az, tw);
    c->vel.y = vy;
    c->vel.z = vz;
    vz = vz + 0.0f;   // (the original adds a zero offset twice; -0 becomes +0)
    c->vel.x = vx;
    vx = vx + 0.0f;
    c->vel.w = vw;
    vw = vw + 0.0f;
    c->vel.z = vz;
    c->vel.x = vx;
    c->vel.w = vw;
    vy = std::fmaf(dt * f32(g_00539bf8), -16.0f, vy);
    c->vel.y = vy;
    if (!(u32(c->_180) & 0x7e)) {
        out->w = f32(out->w) + std::fmaf(dt, vw, qw);
        out->z = f32(out->z) + std::fmaf(dt, vz, qz);
        out->x = f32(out->x) + std::fmaf(dt, vx, qx);
        out->y = f32(out->y) + std::fmaf(dt, vy, qy);
    }
    if ((u32(c->state) & 0x4000) && hold_ends(c, dt, d, ox, oy, oz)) engine::actor_untie(c);
    Vec4 t;
    if (u32(c->flags2) & 0x10) {
        creature_jump_ground_step(&t, c, *out);
        *out = t;
    }
    creature_step(&t, c, *out);
    *out = t;
    return out;
}

// The step of a creature tied to another (link2) with state bit 15: while the other's tie holds (+0x180
// bit 0) the point `point.y` up its row 1, moved by the other's +0xf8 offset (x / z / w; y + 0), through
// 0x98674 (flags2 bit 4) and creature_step; else the tie is undone, the velocity cleared, the creature
// stands (2) and +0x290 = 1 (the result is zero then).
// @gow1 00090764
Vec4* creature_tied_step(Vec4* out, Creature* c, Vec4 d) {
    (void)d;
    *out = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
    c->_238 = 0;
    c->_23c = -1;
    engine::Actor* l = c->link2.get();
    if (!(u32(l->_180) & 1)) {
        engine::actor_untie(l);
        c->vel = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
        creature_stand(c, 2);
        c->_290 = 1.0f;
        return out;
    }
    const be<f32>* m = c->xf.m;
    const f32 h = c->point.y;
    const f32 y = std::fmaf(h, m[5], m[13]);
    const f32 z = std::fmaf(h, m[6], m[14]);
    const f32 x = std::fmaf(h, m[4], m[12]);
    const f32 w = std::fmaf(h, m[7], m[15]);
    l = c->link2.get();
    const Vec4 p{x + f32(l->_0f8.x), y + 0.0f, z + f32(l->_0f8.z), w + f32(l->_0f8.w)};
    *out = p;
    Vec4 t;
    if (u32(c->flags2) & 0x10) {
        creature_jump_ground_step(&t, c, p);
        *out = t;
    }
    creature_step(&t, c, *out);
    *out = t;
    return out;
}

// The tie's stance move (+0xd8 of the stance) by the tie (+0x180) and the lean (+0x248 x / z):
// bit 0: 0x53 when flags bit 17, else 0x4e still, 0x4f / 0x50 sideways (by the sign of x), 0x51 / 0x52
// along (by z); bit 1: 0x53 when flags bit 17, else 0x56 still, forward / back by the tied one's +0x248
// +0x108 kind (0, 1, 2; the tie's bit 31 swaps 1 and 2): 0x57 / 0x59 / 0x5b and 0x58 / 0x5a / 0x5c (other
// kinds 0); bit 4: 0x5f, or 0x61 with the sprite flash off once the tied one's +0x1d0 reaches 1; bit 5 0x62,
// bit 2 0x5d, else 2 moving, 0 still.
// @gow1 00090984
void creature_tie_move(Creature* c) {
    const u32 tie = c->_180;
    u16 code;
    if (tie & 1) {
        if (u32(c->flags) & 0x20000) {
            code = 0x53;
        } else {
            const f32 x = c->_248.x, z = c->_248.z;
            if (x == 0.0f && z == 0.0f) {
                code = 0x4e;
            } else if (x == 0.0f ? std::fabs(x) > std::fabs(z) : !(std::fabs(x) <= std::fabs(z))) {
                code = x < 0.0f ? 0x4f : 0x50;
            } else {
                code = z > 0.0f ? 0x51 : 0x52;
            }
        }
    } else if (tie & 2) {
        if (u32(c->flags) & 0x20000) {
            code = 0x53;
        } else {
            const f32 z = c->_248.z;
            if (z == 0.0f) {
                code = 0x56;
            } else {
                const s16 kind = fld<be<s16>>(fld<bep<u8>>(c->link.get(), 0x248).get(), 0x108);
                const bool swap = s32(tie) < 0;
                if (!(z <= 0.0f)) {
                    if (kind == 1) code = swap ? 0x5b : 0x59;
                    else if (kind == 2) code = swap ? 0x59 : 0x5b;
                    else code = kind == 0 ? 0x57 : 0;
                } else {
                    if (kind == 1) code = swap ? 0x5c : 0x5a;
                    else if (kind == 2) code = swap ? 0x5a : 0x5c;
                    else code = kind == 0 ? 0x58 : 0;
                }
            }
        }
    } else if (tie & 0x10) {
        if (!(f32(fld<be<f32>>(c->link.get(), 0x1d0)) < 1.0f)) {
            game::prompt_set(2, -1);
            fld<be<u16>>(c->stance.get(), 0xd8) = 0x61;
            return;
        }
        code = 0x5f;
    } else if (tie & 0x20) {
        code = 0x62;
    } else if (tie & 4) {
        code = 0x5d;
    } else {
        code = f32(c->_248.z) != 0.0f ? 2 : 0;
    }
    fld<be<u16>>(c->stance.get(), 0xd8) = code;
}

// The grab try (each update): a creature not grabbing (state bit 14 clear), able to (+0x2f8 bit 7),
// standing or on a ledge (state bit 0 / 9), with no clip playing and state bit 19 clear searches; a grab
// found with a clear line from its chest (half the height up row 1) to 3.2 out along the grab's normal (on
// a ledge only objects of kind 0x420000) is taken: against the normal, at the search's +0x4c, its joint,
// alt = the joint's index is even; +0x13c = (0.1, 1.11111, 0.1, 1.11111), state bits 29 / 30, the timer 0.
// @gow1 00090bc0
void creature_try_grab(Creature* c, Vec4 d) {
    (void)d;
    const u32 st = c->state;
    if (st & 0x4000) return;
    if (!(u32(c->_2f8) & 0x80)) return;
    if (!(st & 1) && !(st & 0x200)) return;
    if (fld<be<u32>>(c->anim_ctl.get(), 0x4c) != 0) return;
    if (st & 0x80000) return;
    creature_grab_search(c);
    GrabSearch& g = g_grab_search;
    if (!g.found) return;
    const be<f32>* m = c->xf.m;
    const f32 sy = c->size.y;
    const Vec4 from{std::fmaf(sy * f32(m[4]), 0.5f, m[12]), std::fmaf(sy * f32(m[5]), 0.5f, m[13]),
                    std::fmaf(sy * f32(m[6]), 0.5f, m[14]), std::fmaf(sy * f32(m[7]), 0.5f, m[15])};
    const Vec4 to{std::fmaf(g.normal.x, 3.2f, g.point.x), std::fmaf(g.normal.y, 3.2f, g.point.y),
                  std::fmaf(g.normal.z, 3.2f, g.point.z), std::fmaf(g.normal.w, 3.2f, g.point.w)};
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0xff94e00cu;
    q._10[5] = 0;
    q.report = nullptr;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q.mask = (u32(c->_244) & 0x4300000u) | 0x9030042u;
    q.flags = 2;
    q._10[1] = addr_of(c->instance.get());
    q._10[4] = 0;
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), from, to) != 0) return;
    u8* obj = ptr<u8>(u32(g.found));
    if ((u32(c->state) & 0x200) && !(u32(fld<be<u32>>(fld<bep<u8>>(obj, 4).get(), 0xec)) & 0x420000u)) return;
    creature_grab_take(c, obj, Vec4{-f32(g.normal.x), -f32(g.normal.y), -f32(g.normal.z), -f32(g.normal.w)},
                       g._4c, g.joint, s32((u32(g.index) + 1) & 1));
    c->_13c.x = 0.1f;
    c->_13c.y = std::bit_cast<f32>(0x3f8e38dau);
    c->state = u32(c->state) | 0x20000000u;
    fld<be<u32>>(c, 0x14c) = 0;
    c->_13c.z = 0.1f;
    c->_13c.w = std::bit_cast<f32>(0x3f8e38dau);
    c->state = u32(c->state) | 0x40000000u;
    c->timer = 0.0f;
}

// Moves a creature on a rope (state bit 10) towards `p`: the body against the world (0x482ec; mask
// 0x8020000, or 0x8000000 with flags bits 8 / 9); with no contact, rising (+0xdc > 0) 0x48d90, else 0x49370:
// a landing knocks it down on ground too steep (or material bit 5), else it lands. A contact (or a 0x48d90
// stop) catches it: +0x13c z / w = 0.1 / 1, +0x14c 0, the velocity cleared, state bit 30; its rope, when not
// pinned / held / frozen, gets the hold pinned (at the point +0x138 up row 1) and is simulated; else it
// stands (2). Then a segment test from +0x108 to the point: a hit keeps it at +0x108, the velocity cleared,
// and stands it (2).
// @gow1 000925b4
Vec4* creature_rope_move_to(Vec4* out, Creature* c, Vec4 p) {
    const u32 mask = (u32(c->flags) & 0x300) ? 0x08000000u : 0x08020000u;
    const u32 hit = creature_body_test(c, &p, mask, s32(u32(c->state) & 0x80000000u));
    if (u32(c->state) & 0x400) {
        bool caught = hit != 0;
        be<f32> tmp;
        if (!caught) {
            const Vec4 from{c->_108.x, c->_108.y, c->_108.z, c->_108.w};
            if (!(f32(c->vel.y) <= 0.0f)) {
                caught = creature_ceiling_test(c, &p, from, 0x8020000, &tmp) != 0;
            } else if (creature_ground_test(c, &p, from, 0x8020000, &tmp) != 0) {
                if (f32(tmp) <= f32(g_00539c34) ||
                    (u32(*ptr<be<u32>>(u32(c->_220) + u32(g_00539c3c))) & 0x20))
                    creature_knock_down(c);
                else
                    creature_land_plain(c);
            }
        }
        if (caught) {
            fld<be<u32>>(c, 0x14c) = 0;
            c->_13c.z = 0.1f;
            c->_13c.w = 1.0f;
            c->vel = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
            c->state = u32(c->state) | 0x40000000u;
            SkinnedRope* r = held_rope(c);
            const u32 rf = r ? u32(r->flags) : 0;
            if (r && !(rf & 1) && !(rf & 4) && !(rf & 2)) {
                const be<f32>* m = c->xf.m;
                const f32 h = c->_138;
                const Vec4 at{std::fmaf(h, m[4], p.x), std::fmaf(h, m[5], p.y), std::fmaf(h, m[6], p.z),
                              std::fmaf(h, m[7], p.w)};
                c->rope_dist = rope_pin(r, c->rope_dist, at);
                rope_simulate(r);
                r->flags = u32(r->flags) & ~1u;
            } else {
                creature_stand(c, 2);
            }
        }
    }
    engine::CollQuery& q = engine::g_coll_query;
    q.report = body_report_mark;
    q._10[1] = addr_of(c->instance.get());
    q.mask = mask | (u32(c->_244) & 0x4300000u) | 0x2030002u;
    q._10[5] = 0;
    q._00 = 0xff94e00cu;
    q.flags = 2;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
    if (gowc::engine::level_hit_segment(gowc::ptr<gowc::engine::ObjClass>(u32(g_00563984)), Vec4{c->_108.x, c->_108.y, c->_108.z, c->_108.w}, p) != 0) {
        p = Vec4{c->_108.x, c->_108.y, c->_108.z, c->_108.w};
        c->vel = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
        creature_stand(c, 2);
    }
    *out = p;
    return out;
}

// The rope stance move: flags bits 8 / 9 cleared, state 0x400 (bits 0..10 and 12 cleared), +0x150 = the
// template's +0x138. Grabbing (state bit 17): unless the clip playing holds (its +0 bit 7) the control's
// move ends and the move is 0x45 still / 0x46 moving. Else the move ends and: 0x47 (state bit 18); swinging
// (state bit 16): 0x44 (flags bit 15), 0x3d forward, 0x3c back (flags bit 14 cleared), 0x3b still; else
// 0x44 (flags bit 15), forward 0x3d / back 0x3c (both clearing flags bit 14) or, still, by the climb's step
// g_rope_climb.step: 0x3f + n (n >= 0), 0x3b (-1), 0x43 (-2), else 0x3e; the step is set to -3 (0x3e) while the
// 0x3e clip is short of its end.
// @gow1 00092a40
void creature_rope_move(Creature* c) {
    c->flags = u32(c->flags) & ~0x300u;
    c->state = (u32(c->state) & 0xffffe800u) | 0x400;
    c->_150 = f32(*reinterpret_cast<const be<f32>*>(fld<bep<u8>>(c->tmpl.get(), 8).get() + 0x138));
    u16 code;
    if (u32(c->state) & 0x20000) {
        u8* ac = c->anim_ctl.get();
        if (u8* clip = ptr<u8>(u32(fld<be<u32>>(ac, 0x4c)))) {
            if (u32(fld<be<u32>>(clip, 0)) & 0x80) return;
        }
        game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(ac));
        code = f32(c->_248.z) == 0.0f ? 0x45 : 0x46;
        fld<be<u16>>(c->stance.get(), 0xd8) = code;
        return;
    }
    game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(c->anim_ctl.get()));
    const u32 s = c->state;
    const f32 x = c->_248.y;
    if (s & 0x40000) {
        code = 0x47;
    } else if (u32(c->flags) & 0x8000) {
        code = 0x44;
    } else if (s & 0x10000) {
        if (!(x <= 0.0f)) {
            code = 0x3d;
        } else if (x < 0.0f) {
            c->flags = u32(c->flags) & ~0x4000u;
            code = 0x3c;
        } else {
            code = 0x3b;
        }
    } else if (!(x <= 0.0f)) {
        c->flags = u32(c->flags) & ~0x4000u;
        code = 0x3d;
    } else if (x < 0.0f) {
        c->flags = u32(c->flags) & ~0x4000u;
        code = 0x3c;
    } else {
        u8* st = c->stance.get();
        bool by_step = true;
        if (u16(fld<be<u16>>(st, 0xd6)) == 0x3e) {
            u8* e = fld<bep<u8>>(st, 0xc4).get();
            f32 len = 0.0f;
            if (u8* src = fld<bep<u8>>(e, 0x3c).get()) len = fld<be<f32>>(src, 0x1c);
            if (!(f32(fld<be<f32>>(e, 0xc)) / len >= 1.0f)) {
                g_rope_climb.step = -3;
                code = 0x3e;
                by_step = false;
            }
        }
        if (by_step) {
            const s32 v = g_rope_climb.step;
            if (v >= 0) code = u16(v + 0x3f);
            else if (v == -1) code = 0x3b;
            else if (v == -2) code = 0x43;
            else code = 0x3e;
        }
    }
    fld<be<u16>>(c->stance.get(), 0xd8) = code;
}

// @gow1 00092c74  the hold kept on the rope: its anchor moved to the hold's distance (the distance it got
// kept), the rope updated (its slot 2)
void creature_rope_update(Creature* c) {
    SkinnedRope* r = held_rope(c);
    if (!r) return;
    c->rope_dist = rope_anchor_move(r, c->rope_anchor, c->rope_dist);
    engine::vcall<void>(r, 2);
}

// @gow1 00092d10  the rope let go: its anchor removed; +0x290 = 1, +0x280 / the distance 0, no anchor;
// event 0x41c; `fall` sets state 8
void creature_rope_let_go(Creature* c, u32 fall) {
    if (SkinnedRope* r = held_rope(c)) {
        if (s32(c->rope_anchor) != -1) rope_anchor_remove(r, c->rope_anchor);
    }
    c->_290 = 1.0f;
    c->_280 = 0;
    c->rope_anchor = -1;
    c->rope_dist = 0.0f;
    game::script_event_post(0x41c, 0, 0, 0, c->instance.get());
    if (fall) c->state = (u32(c->state) & 0xfffff800u) | 8;
}

// @gow1 00092de8  takes hold of the rope `h` (a handle of kind 1) at `dist`: an anchor added the first time
// (its width the creature's width * 0.5 * 1.75 / 16), moved there; event 0x41b. NB the rope is not checked.
// The width is size.x (+0x118), not the height: with the height every creature on a rope took about twice
// its room, so Kratos stopped short of the enemies hanging there and they stayed out of reach of their own
// attacks (issue #21).
u32 creature_rope_grab(Creature* c, u32 h, f32 dist) {
    c->_278 = h;
    SkinnedRope* r = nullptr;
    if ((h & 0xe0000000u) == 0x20000000u) {
        const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12;
        if (u32(*ptr<be<u32>>(e)) == h) r = ptr<SkinnedRope>(u32(*ptr<be<u32>>(e + 8)));
    }
    if (s32(c->rope_anchor) == -1)
        c->rope_anchor = rope_anchor_add(r, dist, f32(c->size.x) * 0.5f * 1.75f * 0.0625f);
    c->rope_dist = rope_anchor_move(r, c->rope_anchor, dist);
    game::script_event_post(0x41b, 0, 0, 0, c->instance.get());
    return 1;
}

// @gow1 00092ef4 @gow2-twin 00135258 @gow2-twin 0013525c @gow2-twin 00135260 @gow2-twin 00135264  (empty)
void creature_grab_nop_c() {}

}  // namespace gowc::rope
