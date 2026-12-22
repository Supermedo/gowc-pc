// SuperMedo God of War Collection PC - decompiled GOW2: the brain-driven move (0x3a3010, called from creature_move_step2
// when the current move does not place the creature itself). GOW1 has this inline in rope::creature_update 0x886b4 (its
// "driven by the brain's inputs" branch, src/gow1/rope/bar_soldier.cpp); GOW2 moved it out and added the held / 0x16c 8
// / 0x1000 movers. The creature's brain inputs: +0x370 the move (w the stick's reach), +0x380 the face, +0x390 the aim.
#include "gow2/engine/pc_frames2.h"   // PC: per-frame shares at an unlocked frame rate
#include "engine/game/foot_ik.h"
#include <cstdio>
#include <cstdlib>
#include <bit>
#include <cmath>
#include <initializer_list>

#include "gowc/arena.h"
#include "gow1/core/trig.h"
#include "gow1/core/quat.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/name_hash.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow2/engine/coll2.h"
#include "gow1/foe/actor_util.h"

extern "C" {
extern gowc::be<gowc::u32> g_00577518;   // the object handle table (12-byte entries: +8 the handle, +0x10 the object)
extern gowc::be<gowc::u32> g_006b9ce8;   // the default level (GOW1 0x563984)
extern gowc::be<gowc::u32> g_00576758;   // set: no control turn on a camera change (follow_cam2.cpp)
extern gowc::be<gowc::s32> g_00577de8;
extern gowc::be<gowc::u32> g_0057683c;   // a material's flags word's offset
extern gowc::be<gowc::f32> g_005434a4;   // gravity (50)   // the game flow's state (GOW1 0x53b080)
extern gowc::be<gowc::f32> g_00577b74[4];   // the point the held creature is tied to (GOW1 g_tied_point)
// not decompiled yet (GOW2)
extern gowc::be<gowc::f32> g_005434b0;   // the ground's facing limit (0.5)
extern gowc::be<gowc::u32> g_00576838;   // a material's flags word's offset (the step's)
extern gowc::u8 g_0056bc90[0x30];        // a constants block (+0x28 the far distance, coll_far2)
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block (+0x324 +0x44..+0x4c the slide's lean tweaks)
}

namespace gowc::rope {
struct SkinnedRope;
s32 rope_anchor_add(SkinnedRope* r, f32 dist, f32 width);   // 0x131268 (gow1/rope/rope.cpp)
f32 rope_anchor_move(SkinnedRope* r, s32 n, f32 dist);     // 0x131500 (gow1/rope/rope.cpp)
void rope_set_anchor(SkinnedRope* r, u32 n, engine::Vec4 force);   // 0x13168c (gow2/game/rope2.cpp)
void rope_point_at(engine::Vec4* out, const SkinnedRope* r, f32 dist);   // 0x131334 (gow2/game/rope2.cpp)
f32 rope_closest(SkinnedRope* r, engine::Vec4 target, f32* dist_out);    // 0x1316d8 (gow2/game/rope2.cpp)
}

namespace gowc::game { void creature_fall_timer2(gowc::f32 rate, gowc::u8* c); }   // 0xa4b84 (creature_move2.cpp)
namespace gowc::game {
gowc::engine::Vec4* swim_steer_b177(gowc::engine::Vec4* out, gowc::u8* walker, gowc::u8* c, gowc::engine::Vec4 dir,
                                    gowc::engine::Vec4 aim, gowc::engine::Vec4 mv);   // 0xe251c (swim_steer_b177.cpp)
}
namespace gowc::game {
void creature_slide_start2(u8* c);   // 0xa5788 (below)
engine::Vec4* creature_move_to2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p, s32 snap, s32 set_state,
                                s32 ledge);   // 0xa03dc (creature_step2.cpp)
}
namespace gowc::engine {
struct PhysActor;
void message_post2(ObjClass* sys, void* instance, const void* msg);   // 0x2347b4 (post_office.cpp)
void* find_named2(const char* name, u8* level);                             // 0x23301c (named_find.cpp)
}
namespace gowc::foe {
void phys_actor_follow_joint(engine::PhysActor* a);                         // 0x68504 (src/engine/game/actor_fields.cpp)
}
namespace gowc::engine {
struct Actor;
Vec4* actor_point(Vec4* out, Actor* a, Vec4 off, f32 t);                    // 0x68684 (src/engine/game/actor_fields.cpp)
f32 ease_speed(f32 target, f32 cur, f32 up, f32 down, f32 min_speed);       // 0x67b44 (src/engine/game/actor_fields.cpp)
}
namespace gowc::foe {
engine::Vec4* vel_drag(f32 drag, f32 step, engine::Vec4* out, engine::Vec4 v);   // 0x6372c (actor_fields.cpp)
}
namespace gowc::game {
void hero_ledge_land2(u8* effects, u8* c);   // 0xdf224 the ledge landing (creature_fx2.cpp)
void creature_try_grab2(u8* c, engine::Vec4 d);   // 0xaa2c0 (creature_grab2.cpp)
engine::Vec4* creature_hold_move2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 push);   // 0xaa614 (creature_grab2.cpp)
engine::Vec4* creature_jump_ground_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p);   // 0xb192c (creature_jump2.cpp)
void creature_inst_set_xform2(u8* c, const f32* rows);                       // 0x3a2788 (creature_move2.cpp)
void creature_land2(u8* c, f32 rate, u32 how);                              // 0x99e68 (creature2.cpp)
void creature_stand2(u8* c);                                                // 0x9fa78 (creature2.cpp)
void creature_knock_down2(u8* c);                                           // 0x9f8c0 (creature2.cpp)
void stance_rate2(u8* s, f32 rate);                                         // 0xce364 (stance2.cpp)
u32 creature_body_test2(u8* c, engine::Vec4* p, u32 mask, s32 woken);       // 0x695e0 (creature_body2.cpp)
u32 creature_ground_probe2(u8* c, engine::Vec4* p, engine::Vec4 from, u32 mask, be<f32>* dot);   // 0x6c174 (creature2.cpp)
engine::Vec4* creature_tied_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 face);   // 0xa8384 (below)
engine::Vec4* creature_slide_move2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 aim,
                                   engine::Vec4 off);                       // 0xa4ea4 (below)
engine::Vec4* turn_flat2(f32 t, engine::Vec4* out, engine::Vec4 from, engine::Vec4 to, f32* turned);   // 0x67bf4 (below)
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);                   // 0xec2e0 (reactive2.cpp)
void creature_settle2(u8* c);                                               // 0x99ac8 (creature2.cpp)
engine::Vec4* creature_wall_catch2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p, engine::Vec4 d,
                                   s32 steer);                              // 0xaf0d8 (creature_wall2.cpp)
engine::Vec4* creature_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p);   // 0xa0dec (creature_step2.cpp)
void move_events2(u8* m);                                                   // 0xea0ec (move_events2.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);    // 0x1fc8c (script_frame2.cpp)
void actor_untie2(u8* a);                                                   // 0x6226c (creature2.cpp)
engine::Vec4* creature_carried_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d);   // 0xa9d5c below
engine::Mat4* grapple_point_matrix2(engine::Mat4* out, u32 pt);   // 0x10f45c (game_systems2.cpp)
void creature_tied_place2(f32 rate, u8* c, engine::Vec4 p);   // 0xa67d0 below

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
engine::Vec4 vec_at(u8* p) { return engine::Vec4{f32(f(p, 0)), f32(f(p, 4)), f32(f(p, 8)), f32(f(p, 0xc))}; }

// a timer at +off counted down by rate; true when it reached 0 this frame (or was already below)
bool count_down(u8* c, u32 off, f32 rate) {
    const f32 t = f32(f(c, off)) - rate;
    if (t < 0.0f) {
        f(c, off) = 0.0f;
        return true;
    }
    f(c, off) = t;
    return t == 0.0f;
}
}  // namespace

namespace {
// the move's velocities and timers cleared for a new movement state
void move_state_clear(u8* c) {
    f(c, 0x230) = 0.0f;
    f(c, 0x23c) = 0.0f;
    f(c, 0x234) = 0.0f;
    f(c, 0x238) = 0.0f;
    w(c, 0x254) = 0u;
    w(c, 0x260) = 0u;
    w(c, 0x270) = 0u;
    w(c, 0x26c) = 0u;
}
// the animation request (+0x3b0 +0xd2, its +0xd8 cleared) and the speed (+0x15c) from the template (+0x3ac) at `off`
void move_anim_set(u8* c, u16 anim, u32 off) {
    u8* a = p8(w(c, 0x3b0));
    at<be<u16>>(a, 0xd2) = anim;
    w(a, 0xd8) = 0u;
    f(c, 0x15c) = f32(f(p8(w(c, 0x3ac)), off));
}
}  // namespace

// @gow2 000a5788  (GOW1 creature_begin_slide) the creature starts sliding / swimming (state 0x40): the movement cleared, the falling / landing bits
// (+0x364 0x78 and 0x200, +0x368 0x100004 and 8, +0x16c 0x01000001) cleared; anim 0x11 when the fall speed (+0x2d8)
// is at most 16, else 0x10; the template's +0x160 speed
void creature_slide_start2(u8* c) {
    move_state_clear(c);
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x78u;
    w(c, 0x368) = u32(w(c, 0x368)) & ~8u;
    w(c, 0x16c) = u32(w(c, 0x16c)) & 0xfefffffeu;
    w(c, 0x368) = u32(w(c, 0x368)) & ~0x100004u;
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x200u;
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x40;
    move_anim_set(c, f32(f(c, 0x2d8)) <= 16.0f ? 0x11 : 0x10, 0x160);
}

// @gow2 00099d60  the creature landed (state 4): the movement and +0x33c cleared, +0x16c 0x01000000, +0x364 0x200 and
// +0x368 0x100005 cleared; anim 3 when the landing speed (+0x2d8) is within +-16, else 2, the template's +0x78
// speed. With +0x36c bit 4 the slide (0xa5788) instead
void creature_land2(u8* c) {
    move_state_clear(c);
    if (u32(w(c, 0x36c)) & 4) {
        creature_slide_start2(c);
        return;
    }
    w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x01000000u;
    f(c, 0x33c) = 0.0f;
    w(c, 0x368) = u32(w(c, 0x368)) & 0xffeffffau;
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x200u;
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 4;
    const f32 v = f(c, 0x2d8);
    move_anim_set(c, (v > -16.0f && v < 16.0f) ? 3 : 2, 0x78);
}

// @gow2 0006eeb0  (GOW1 creature_ride 0x4ddb4, src/gow1/rope/creature_walltest.cpp) the ride: what the creature stands
// on (+0x26c the instance, +0x270 its joint) carries it and turns `v` (a direction, w 0) with it. Nothing ridden: v as
// it is. Unless +0x168 has 0x40 the ridden instance is told 0x408 (with ours at +0x10). The joint's turn since the
// stored frame (+0x1e0, its rows transposed = its inverse) is made upright (yaw only); the offset on the joint
// (+0x220) goes through the turn, the transforms (+0x50 now, +0x90 last) turn and move with the joint, as do +0xd0
// and +0x110.
engine::Vec4* creature_ride2(engine::Vec4* out, u8* c, engine::Vec4 v) {
    const u32 on = w(c, 0x26c);
    if (on == 0) {
        *out = v;
        return out;
    }
    if (!(u32(w(c, 0x168)) & 0x40u)) {
        u8 msg[0x14] = {};
        at<be<u16>>(msg, 0) = 0x408;
        w(msg, 0x10) = w(c, 4);
        engine::message_post2(engine::class_by_type(0x13), p8(on), msg);
    }
    struct V4 {
        f32 x, y, z, w;
    };
    auto row_of = [](const engine::Mat4& m, int i) { return V4{m.m[i * 4], m.m[i * 4 + 1], m.m[i * 4 + 2], m.m[i * 4 + 3]}; };
    auto set_row = [](engine::Mat4* m, int i, V4 r) {
        m->m[i * 4] = r.x;
        m->m[i * 4 + 1] = r.y;
        m->m[i * 4 + 2] = r.z;
        m->m[i * 4 + 3] = r.w;
    };
    auto ld = [](u8* p) { return V4{f32(f(p, 0)), f32(f(p, 4)), f32(f(p, 8)), f32(f(p, 0xc))}; };
    auto st = [](u8* p, V4 a) {
        f(p, 0) = a.x;
        f(p, 4) = a.y;
        f(p, 8) = a.z;
        f(p, 0xc) = a.w;
    };
    auto mat_at = [](u8* p) {
        engine::Mat4 m;
        for (int i = 0; i < 16; ++i) m.m[i] = f32(f(p, 4 * i));
        return m;
    };
    auto mat_put = [](u8* p, const engine::Mat4& m, int n) {
        for (int i = 0; i < n; ++i) f(p, 4 * i) = m.m[i];
    };
    const u32 joint = w(c, 0x270);
    auto* model = ptr<engine::Model>(u32(w(p8(on), 0xfc)));
    if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
    engine::Mat4 jm = model->world_joints.get()[joint];
    const V4 jpos = row_of(jm, 3);
    set_row(&jm, 3, {0.0f, 0.0f, 0.0f, 1.0f});
    // the joint's turn since the stored frame: that frame transposed (its inverse rotation) * now
    engine::Mat4 inv;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) inv.m[i * 4 + j] = f32(f(c, 0x1e0 + 4 * (j * 4 + i)));
    engine::Mat4 turn;
    render::mat4_mul(&turn, &inv, &jm);
    auto unit3 = [](V4 a) {
        const f32 len = std::sqrt(std::fmaf(a.z, a.z, std::fmaf(a.x, a.x, a.y * a.y)));
        if (len != 0.0f) {
            const f32 k = 1.0f / len;
            a.z = a.z * k;
            a.x = a.x * k;
            a.y = a.y * k;
        }
        return a;
    };
    const V4 t0 = row_of(turn, 0), t1 = row_of(turn, 1), t2 = row_of(turn, 2), t3 = row_of(turn, 3);
    const V4 u0 = unit3(t0), u1 = unit3(t1), u2 = unit3(t2);
    // the upright turn: row 2 = unit(u0 x up), row 0 = unit(up x row 2), row 1 = up, row 3 the turn's
    const V4 b2 = unit3({u0.y * 0.0f - u0.z, std::fmaf(u0.z, 0.0f, -(u0.x * 0.0f)), u0.x - u0.y * 0.0f, 0.0f});
    const V4 b0 = unit3({b2.z - b2.y * 0.0f, std::fmaf(b2.x, 0.0f, -(b2.z * 0.0f)), b2.y * 0.0f - b2.x, 0.0f});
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
    st(c + 0x220, through(ld(c + 0x220)));
    V4 rv{f32(v.x), f32(v.y), f32(v.z), f32(v.w)};
    if (rv.w == 0.0f) rv = through(rv);

    const V4 off = ld(c + 0x220), now3 = ld(c + 0x80), prev3 = ld(c + 0xc0);
    const V4 d{jpos.x + off.x - now3.x, jpos.y + off.y - now3.y, jpos.z + off.z - now3.z, jpos.w + off.w - now3.w};
    auto add = [](V4 a, V4 b) { return V4{a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; };
    engine::Mat4 prev = mat_at(c + 0x90), cur = mat_at(c + 0x50), m;
    set_row(&prev, 3, {0.0f, 0.0f, 0.0f, 1.0f});
    set_row(&cur, 3, {0.0f, 0.0f, 0.0f, 1.0f});
    render::mat4_mul(&m, &prev, &upright);
    mat_put(c + 0x90, m, 16);
    render::mat4_mul(&m, &cur, &upright);
    mat_put(c + 0x50, m, 12);
    st(c + 0xc0, add(d, prev3));
    st(c + 0x80, add(d, now3));
    st(c + 0x110, add(d, ld(c + 0x110)));
    st(c + 0xd0, add(d, ld(c + 0xd0)));
    *out = engine::Vec4{rv.x, rv.y, rv.z, rv.w};
    return out;
}

// the rope search's state (0x577b84): +4 the rope held (the creature's slot 7 while +0x32c > 0), +8 the search point,
// +0x18 the handle of the rope found, +0x1c the distance along it
struct RopeSearch2 {
    be<f32> _00;
    be<u32> held;
    engine::Vec4 point;
    be<u32> found;
    be<f32> dist;
    engine::Vec4 up;   // +0x20 the climb's up (the rope's direction; GOW1 g_rope_climb.up)
};
extern "C" RopeSearch2 g_00577b84;

// @gow2 000ac4c8  (GOW1 rope_search_report 0x92efc, src/gow1/rope/creature_climb.cpp) the rope search's report:
// the touched object's owner must be a rope holder (+0xec 0xf0); its listed object handles (+0xf4) are searched for
// the one of the touched group (object +0x40 == contact +0x30). The held rope itself is skipped; otherwise the point
// nearest the search point on that rope (0x1316d8), under 24 away, is taken (stop).
s32 rope_search_report2() {
    CollHit2& h = coll_hit2();
    u8* inst = h.shape ? p8(u32(w(p8(u32(h.shape)), 0x18))) : nullptr;
    if (!inst || !(u32(w(inst, 0xec)) & 0xf0)) return engine::kCollContinue;
    RopeSearch2& g = g_00577b84;
    u8* head = p8(u32(w(inst, 0xf4)));
    u8* obj = nullptr;
    u32 handle = 0;
    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) {
        const u32 v = w(n, 8);
        if ((v & 0xe0000000u) != 0x20000000u) continue;
        u8* e = p8(u32(g_00577518) + (v & 0x1ff) * 12);
        u8* o = u32(w(e, 8)) == v ? p8(u32(w(e, 0x10))) : nullptr;
        const u32 grp = o ? u32(w(o, 0x40)) : 0u;   // (PS3: a stale handle reads address 0x40)
        if (grp != u32(h._30)) continue;
        handle = v;
        obj = o;
        if (addr_of(o) == u32(g.held)) return engine::kCollContinue;
        break;
    }
    if (!obj && u32(g.held) == 0) return engine::kCollContinue;
    f32 along = 0.0f;
    const f32 d = rope::rope_closest(reinterpret_cast<rope::SkinnedRope*>(obj), g.point, &along);
    if (!(d < 24.0f)) return engine::kCollContinue;   // (0x53acd8)
    g.dist = along;
    g.found = handle;
    return engine::kCollStop;
}

// @gow2 000ac3b4  (GOW1 creature_rope_grab 0x92de8, src/gow1/rope/creature_grab.cpp; GOW2's fields) takes hold of the
// rope `h` (a handle of kind 1, 0x577518's table) at `dist`: the handle at +0x310, an anchor (+0x31c) added the first
// time (its width +0x120 * 0.5 * 1.75 / 16), moved there (+0x314 the distance got); event 0x41b. NB the rope is not
// checked. Checked against the asm.
s32 creature_rope_grab2(u8* c, u32 h, f32 dist) {
    w(c, 0x310) = h;
    rope::SkinnedRope* r = nullptr;
    if ((h & 0xe0000000u) == 0x20000000u) {
        u8* e = p8(u32(g_00577518) + (h & 0x1ff) * 12 + 8);
        if (u32(w(e, 0)) == h) r = reinterpret_cast<rope::SkinnedRope*>(p8(u32(w(e, 8))));
    }
    if (s32(u32(w(c, 0x31c))) == -1)
        w(c, 0x31c) = u32(rope::rope_anchor_add(r, dist, f32(f(c, 0x120)) * 0.5f * 1.75f * 0.0625f));   // (0x53acac / cc / d0)
    f(c, 0x314) = rope::rope_anchor_move(r, s32(u32(w(c, 0x31c))), dist);
    script_event_post2(0x41b, 0, 0, 0, w(c, 4));
    return 1;
}

// @gow2 000ac694  (GOW1 creature_rope_catch 0x93640, src/gow1/rope/creature_climb.cpp) the rope catch by the moves'
// bits (the query's category), only in the air (+0x168 0x104c): a sphere of 32 at +0x124 up row 1 from the creature's
// position looks for a rope (rope_search_report2, skipping the one held while +0x32c > 0). A rope found and taken
// (0xac3b4, GOW1 creature_rope_grab) starts the climb (it was a not_decompiled stop, met at the
// Isle20 zip line): the search's +0 cleared, +0x364 bit 8 cleared, then by the rope's flags (+0x2a0): frozen (4)
// +0x16c kind 0x10; pinned (1) and held at the pin (2) kind 0x40, up when the rope's end (+0x58) is above its start;
// pinned only kind 0x20, up when the rope's flat direction at +0x314 (+0.25) faces row 2; a pinned rope also gets
// +0x368 0x400 when not up, +0x148 0.1, +0x14c 1 and +0x16c 0x80000 (kinds: +0x16c bits 0x17f0 cleared first). Then
// the hang (0xac078), +0x150 0.1, +0x154 1.111, +0x158 0, +0x16c 0x100000 and +0x364 0x8000. Checked against the asm
// (0xac834..0xacab8).
void creature_rope_hang2(u8* c);   // 0xac078 (creature2.cpp)
void creature_catch2(u8* c, u32 bits) {
    if (!(u32(w(c, 0x168)) & 0x104c)) return;
    RopeSearch2& g = g_00577b84;
    const f32 k = f(c, 0x124);
    g.point.y = std::fmaf(k, f(c, 0x64), f(c, 0x84));
    g.point.z = std::fmaf(k, f(c, 0x68), f(c, 0x88));
    g.point.x = std::fmaf(k, f(c, 0x60), f(c, 0x80));
    g.found = 0;
    g.point.w = std::fmaf(k, f(c, 0x6c), f(c, 0x8c));
    g.held = engine::vcall<u32>(c, 7);
    if (!(f32(f(c, 0x32c)) > 0.0f)) g.held = 0;
    CollQuery2& q = coll_query2();
    q._10[1] = u32(w(c, 4));
    q._20 = 0;
    q.report = rope_search_report2;   // (OPD 0x51d4c8 = 0xac4c8)
    q.mask = 0;
    q.flags = 0;
    q._10[0] = 0;
    q._10[2] = 0;
    q.data = 0;
    q._00 = bits;
    level_touch_spheres2(32.0f, u32(g_006b9ce8), g.point);
    if (u32(g.found) == 0 || creature_rope_grab2(c, u32(g.found), f32(g.dist)) == 0) return;
    u8* r = p8(engine::vcall<u32>(c, 7));   // the rope now held
    g._00 = 0.0f;   // (0x53aca4)
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x100u;
    const u32 rf = u32(w(r, 0x2a0));
    if (rf & 4) {   // frozen
        w(c, 0x16c) = (u32(w(c, 0x16c)) & 0xffffe80fu) | 0x10u;
    } else if (rf & 1) {   // pinned
        bool up;
        engine::Vec4 pa{}, pb{};
        if (rf & 2) {   // held at the pin
            w(c, 0x16c) = (u32(w(c, 0x16c)) & 0xffffe80fu) | 0x40u;
            rope::rope_point_at(&pa, reinterpret_cast<rope::SkinnedRope*>(r), f(r, 0x58));
            rope::rope_point_at(&pb, reinterpret_cast<rope::SkinnedRope*>(r), 0.0f);
            up = !(f32(pa.y) - f32(pb.y) <= 0.0f);
        } else {
            w(c, 0x16c) = (u32(w(c, 0x16c)) & 0xffffe80fu) | 0x20u;
            rope::rope_point_at(&pa, reinterpret_cast<rope::SkinnedRope*>(r), f32(f(c, 0x314)) + 0.25f);   // (0x53acc0)
            rope::rope_point_at(&pb, reinterpret_cast<rope::SkinnedRope*>(r), f(c, 0x314));
            f32 dx = f32(pa.x) - f32(pb.x), dz = f32(pa.z) - f32(pb.z), dy = 0.0f;
            const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                dz = dz * inv;
                dx = dx * inv;
                dy = inv * 0.0f;
            }
            up = !(std::fmaf(dz, f(c, 0x78), std::fmaf(dx, f(c, 0x70), dy * f32(f(c, 0x74)))) <= 0.0f);
        }
        if (up) w(c, 0x368) = u32(w(c, 0x368)) & ~0x400u;
        else w(c, 0x368) = u32(w(c, 0x368)) | 0x400u;
        f(c, 0x148) = 0.1f;   // (0x53ac90)
        f(c, 0x14c) = 1.0f;   // (0x53ac94)
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
    }
    creature_rope_hang2(c);
    f(c, 0x150) = 0.1f;
    w(c, 0x158) = 0u;
    f(c, 0x154) = std::bit_cast<f32>(0x3f8e38dau);   // 1.111 (0x53acb0)
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
    w(c, 0x364) = u32(w(c, 0x364)) | 0x8000u;
}

void actor_place_smooth2(f32 rate, u8* c, engine::Vec4 from, engine::Vec4 p, const engine::Mat4* X);   // 0x64b94 (below)

void creature_moves_none2(u8* c);   // 0xa4a50 (creature_move2.cpp)

// @gow2 000a5b20  (new in GOW2) the tie taken (+0x36c 0x200000 with command 0x4000): with a tie object (+0x3bc +4):
// +0x364 bits 0x78 and +0x368 bit 8 cleared, the moves stopped, +0x364 0x2000 cleared, +0x26c 0, the motion state
// 0x8000 (tied; the low half of +0x168 replaced), +0x270 -1, +0x368 0x40000 cleared; event 0x421 with the hash of
// the tie object's definition name (its +0 -> +0x1c -> +8), which the tie record keeps (+8, +0x14 cleared). Checked
// against the asm.
void creature_tie_start2(u8* c) {
    u8* t = p8(u32(w(c, 0x3bc)));
    u8* obj = p8(u32(w(t, 4)));
    if (!obj) return;
    w(c, 0x364) = u32(w(c, 0x364)) & 0xffffff87u;
    w(c, 0x368) = u32(w(c, 0x368)) & 0xfffffff7u;
    creature_moves_none2(c);
    w(c, 0x364) = u32(w(c, 0x364)) & 0xffffdfffu;
    w(c, 0x26c) = 0u;
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 0x8000u;
    w(c, 0x270) = 0xffffffffu;
    w(c, 0x368) = u32(w(c, 0x368)) & 0xfffbffffu;
    const u32 hash = engine::name_hash(reinterpret_cast<const char*>(p8(u32(w(p8(u32(w(obj, 0))), 0x1c)) + 8)), 0);
    script_event_post2(0x421, hash, 0, 0, w(c, 4));
    w(t, 8) = hash;
    w(t, 0x14) = 0u;
}

// @gow2 000a5f2c  (new in GOW2, the tied placement's helper) the point (+0x124 - 16) back from `a` along the unit
// direction a -> b (x y z; w by the raw difference), lowered by 16 - +0x134. Checked against the asm.
engine::Vec4* tied_point_back2(engine::Vec4* out, u8* c, engine::Vec4 a, engine::Vec4 b) {
    f32 dy = b.y - a.y, dx = b.x - a.x, dz = b.z - a.z;
    const f32 dw = b.w - a.w;
    if (const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))); len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv, dx = dx * inv, dy = dy * inv;
    }
    const f32 k = f32(f(c, 0x124)) - 16.0f;   // (0x53abc8)
    const f32 lift = 16.0f - f32(f(c, 0x134));
    out->w = a.w - dw * k;
    out->x = a.x - k * dx;
    out->z = a.z - k * dz;
    out->y = (a.y - k * dy) - lift;
    return out;
}

// @gow2 000a5ff0  (new in GOW2, its pair) `a` raised by 16 - +0x134, then (+0x124 - 16) on from there toward b (the
// unit direction in x y z; w by the raw difference). Checked against the asm.
engine::Vec4* tied_point_along2(engine::Vec4* out, u8* c, engine::Vec4 a, engine::Vec4 b) {
    const f32 lift = 16.0f - f32(f(c, 0x134));
    const f32 sx = a.x + 0.0f, sz = a.z + 0.0f, sy = lift + a.y, sw = a.w + 0.0f;
    f32 dx = b.x - sx, dz = b.z - sz, dy = b.y - sy;
    const f32 dw = b.w - sw;
    if (const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))); len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv, dx = dx * inv, dy = dy * inv;
    }
    const f32 k = f32(f(c, 0x124)) - 16.0f;
    out->w = std::fmaf(dw, k, sw);
    out->x = std::fmaf(k, dx, sx);
    out->z = std::fmaf(k, dz, sz);
    out->y = std::fmaf(k, dy, sy);
    return out;
}

// the centre point (+0x130) carried by the creature's transform (rows +0x50..+0x80; the products summed row 1, 0,
// 2, 3, fused), without the position offset
static engine::Vec4 tied_carried(u8* c) {
    const f32 lx = f(c, 0x130), ly = f(c, 0x134), lz = f(c, 0x138), lw = f(c, 0x13c);
    auto el = [&](u32 i) {
        return std::fmaf(lw, f(c, 0x80 + i),
                         std::fmaf(lz, f(c, 0x70 + i), std::fmaf(lx, f(c, 0x50 + i), ly * f32(f(c, 0x60 + i)))));
    };
    return engine::Vec4{el(0), el(4), el(8), el(0xc)};
}
// x y z made unit when not 0 (the length summed y, x, z)
static void tied_unit(f32& x, f32& y, f32& z) {
    const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;   // (0x53abb8)
        x = x * inv, y = y * inv, z = z * inv;
    }
}
static f32 tied_max0(f32 v) { return v < 0.0f ? 0.0f : v; }   // (NaN kept, as the PS3's blt)
static f32 tied_min(f32 a, f32 b) { return a < b ? a : b; }

// @gow2 000a5b0c  (new in GOW2) a pendulum's period: 2 pi * sqrt(len / g). Checked against the asm.
f32 pendulum_period2(f32 len, f32 g) { return std::sqrt(len / g) * 6.2831855f; }   // (0x53abb4)

// @gow2 000a5db0  (new in GOW2) the frame `m` turned about its row 1 to face across v: n = row 1 x v (`flip` set:
// from v x row 1, negated; else from row 1 x v, negated: the opposite way), made unit; when it is longer than 0.99
// (i.e. v not along row 1) row 2 = (n, -0) and row 0 = row 1 x n (w 0). Checked against the asm.
void frame_face_across2(u8* m, engine::Vec4 v, s32 flip) {
    const f32 r1x = f(m, 0x10), r1y = f(m, 0x14), r1z = f(m, 0x18);
    f32 nx, ny, nz;
    if (flip) {
        f32 ex = std::fmaf(v.y, r1z, -(v.z * r1y)), ey = std::fmaf(v.z, r1x, -(v.x * r1z)), ez = std::fmaf(v.x, r1y, -(v.y * r1x));
        tied_unit(ex, ey, ez);
        nx = -ex, ny = -ey, nz = -ez;
        if (std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny))) <= 0.99f) return;   // (0x53abc4)
    } else {
        f32 ex = std::fmaf(v.z, r1y, -(v.y * r1z)), ey = std::fmaf(v.x, r1z, -(v.z * r1x)), ez = std::fmaf(v.y, r1x, -(v.x * r1y));
        tied_unit(ex, ey, ez);
        nx = -ex, ny = -ey, nz = -ez;
        if (!(std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny))) > 0.99f)) return;
    }
    f(m, 0x20) = nx;
    w(m, 0xc) = 0u;
    f(m, 8) = std::fmaf(ny, r1x, -(nx * r1y));
    f(m, 0) = std::fmaf(nz, r1y, -(ny * r1z));
    f(m, 4) = std::fmaf(nx, r1z, -(nz * r1x));
    f(m, 0x2c) = -0.0f;   // (0x53abc0)
    f(m, 0x24) = ny;
    f(m, 0x28) = nz;
}
s32 grapple_point_side2(u32 pt, engine::Vec4 v, s32 mode);                      // 0x10f6a8 (game_systems2.cpp)
engine::Vec4* grapple_point_side_dir2(engine::Vec4* out, u32 pt, s32 side);       // 0x11050c (game_systems2.cpp)
void hit_volumes_clear2(u8* hv);                                                  // 0xe56a0 (creature2.cpp)

// @gow2 000a5c84  (new in GOW2) rows 0..2 of `out` from an up a and a forward b: row 2 = -a, row 1 = row 2 x b and
// row 0 = row 1 x row 2 (each made unit when not 0, w 0); row 3 is left alone. Checked against the asm.
engine::Mat4* frame_from_up2(engine::Mat4* out, engine::Vec4 a, engine::Vec4 b) {
    u8* m = reinterpret_cast<u8*>(out);
    const f32 r2x = -a.x, r2y = -a.y, r2z = -a.z;
    f(m, 0x20) = r2x, f(m, 0x28) = r2z, f(m, 0x24) = r2y, f(m, 0x2c) = -a.w;
    f32 y = std::fmaf(r2z, b.x, -(r2x * b.z));
    f32 x = std::fmaf(r2y, b.z, -(r2z * b.y));
    f32 z = std::fmaf(r2x, b.y, -(r2y * b.x));
    if (const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); len != 0.0f) {
        const f32 inv = 1.0f / len;
        z = z * inv, x = x * inv, y = y * inv;
    }
    f(m, 0x18) = z, f(m, 0x14) = y, f(m, 0x10) = x, f(m, 0x1c) = 0.0f;
    const f32 qy = std::fmaf(r2x, z, -(r2z * x));
    const f32 qx = std::fmaf(r2z, y, -(r2y * z));
    const f32 qz = std::fmaf(r2y, x, -(r2x * y));
    f32 ox = qx, oy = qy, oz = qz;
    if (const f32 len = std::sqrt(std::fmaf(qz, qz, std::fmaf(qx, qx, qy * qy))); len != 0.0f) {
        const f32 inv = 1.0f / len;
        oz = qz * inv, ox = qx * inv, oy = qy * inv;
    }
    f(m, 0) = ox, f(m, 4) = oy, f(m, 8) = oz, w(m, 0xc) = 0u;
    return out;
}

// @gow2 000a7684  (new in GOW2) the start of the swing / slide on a grapple point (the tie object +0x3bc, its point
// +4): the hang move 0x71 (+0x3b0 +0xd2, +0xd8 16, +0xa4 0). A = the point's position + the template's +0x20c * 16
// along its row 1, its up (the asm reads the matrix's +0x10..+0x1c, not row 2: with row 2 the anchor sat off the
// pole and the swing hit the wall in Bog80); H = the creature's hand (+0x130 through its transform, plus row 3);
// T = tied_point_along2(H, A).
// The rope length (tie +0xc, +0x10 0) is the point data's (+8) +0x20 * 16 (kind 2 as is, else kept in the template's
// +0x210 .. +0x214); B = A + length * the unit A -> T. Slot 13's object gets the lean (+0xfc 0x40000, +0xf4 -1, +0xf8
// -(asin(-dir.y) * 4 / pi - 1) kept in -1..1). By the point's kind (data +0):
//  - 1: the frame faces across -dir (frame_face_across2; flipped with +0x368 0x20000, which the data's +0xc sets: 1
//    clear, 2 set, 0 by the side (dir x row 2) . row 1 < 0), the tie's velocity +0x18 = length * the template's
//    +0x204 * -row 2;
//  - 2: rows 0 / 2 the point's sides 1 / 0, the length cut to (T - A) . row 2 (not above it), B = A + that * row 2, the
//    velocity -row 2 * data +0x2c * 16;
//  - else: the side facing the move most (grapple_point_side2 with the data's +4 mode) is row 2, the next row 0, the
//    velocity length * the template's +0x1fc along row 0 x (length * dir) made unit.
// Then the creature's velocity is cleared, +0x148..+0x158 = 0.04, 1.111, 0.01, 1.111, 0 (+0x16c 0x100000 / 0x80000);
// a carried object (slot 14 -> +4, its +4 -> +0x20 byte 1) gets +0x84 = (the frame from up / row 0, A) and +0x44 =
// (the frame from -dir / row 0, its +0x74 row), +0x1c 0x80000, +0x110 0.1, +0x10c 0.05. The hit volumes are cleared,
// and the result is tied_point_back2(B, A). Checked against the asm.
engine::Vec4* creature_tied_start2(engine::Vec4* out, u8* c) {
    u8* an = p8(w(c, 0x3b0));
    at<be<u16>>(an, 0xd2) = 0x71;
    f(an, 0xd8) = 16.0f;
    w(p8(w(c, 0x3b0)), 0xa4) = 0u;
    u8* tie = p8(w(c, 0x3bc));
    const u32 pt = w(tie, 4);
    const f32 reach = f32(f(p8(w(c, 0x3ac)), 0x20c)) * 16.0f;
    engine::Mat4 g1, g2;
    grapple_point_matrix2(&g1, pt);
    const engine::Vec4 pos = vec_at(reinterpret_cast<u8*>(&g1) + 0x30);
    grapple_point_matrix2(&g2, pt);
    const u8* g2r = reinterpret_cast<u8*>(&g2);
    // the hand: +0x130 through the transform, plus row 3
    const f32 lx = f(c, 0x130), ly = f(c, 0x134), lz = f(c, 0x138), lw = f(c, 0x13c);
    auto hand = [&](u32 k) {
        const f32 v = std::fmaf(lw, f(c, 0x80 + k),
                                std::fmaf(lz, f(c, 0x70 + k), std::fmaf(lx, f(c, 0x50 + k), ly * f32(f(c, 0x60 + k)))));
        return v + f32(f(c, 0x80 + k));
    };
    const engine::Vec4 h{hand(0), hand(4), hand(8), hand(0xc)};
    const engine::Vec4 a{std::fmaf(reach, f(const_cast<u8*>(g2r), 0x10), pos.x),
                         std::fmaf(reach, f(const_cast<u8*>(g2r), 0x14), pos.y),
                         std::fmaf(reach, f(const_cast<u8*>(g2r), 0x18), pos.z),
                         std::fmaf(reach, f(const_cast<u8*>(g2r), 0x1c), pos.w)};
    engine::Vec4 t;
    tied_point_along2(&t, c, h, a);
    u8* data = p8(w(p8(pt), 8));
    f32 len = f(data, 0x20);
    if (u32(w(data, 0)) != 2) {
        const f32 lo = f(p8(w(c, 0x3ac)), 0x210), hi = f(p8(w(c, 0x3ac)), 0x214);
        if (lo >= len) len = lo;
        if (!(len < hi)) len = hi;
    }
    const f32 ex = t.x - a.x, ey = t.y - a.y, ez = t.z - a.z, ew = t.w - a.w;
    f(tie, 0x10) = 0.0f;
    f(tie, 0xc) = len * 16.0f;
    f32 dx = ex, dy = ey, dz = ez;
    if (const f32 l = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))); l != 0.0f) {
        const f32 inv = 1.0f / l;
        dz = ez * inv, dx = ex * inv, dy = ey * inv;
    }
    const f32 L = f(tie, 0xc);
    const f32 kz = L * dz, kx = L * dx, ky = L * dy;
    engine::Vec4 b{a.x + kx, a.y + ky, a.z + kz, std::fmaf(ew, L, a.w)};
    // the lean
    f32 lean = math::asin_poly(-dy) * 4.0f / std::bit_cast<f32>(0x40490fdbu) - 1.0f;   // (0x53abd8 / 0x53abdc)
    f32 nl;
    if (lean <= -1.0f) nl = 1.0f;
    else if (lean < 1.0f) nl = -lean;
    else nl = -1.0f;
    {
        u8* o = p8(engine::vcall<u32>(c, 13));
        w(o, 0xfc) = 0x40000u;
        f(o, 0xf4) = -1.0f;
        f(o, 0xf8) = nl;
    }
    const u32 kind = w(data, 0);
    if (kind == 1) {
        const u32 sub = w(data, 0xc);
        if (sub == 1) {
            w(c, 0x368) = u32(w(c, 0x368)) & ~0x20000u;
        } else if (sub == 2) {
            w(c, 0x368) = u32(w(c, 0x368)) | 0x20000u;
        } else if (sub == 0) {
            const f32 r2x = f(c, 0x70), r2y = f(c, 0x74), r2z = f(c, 0x78);
            const f32 cy = std::fmaf(dz, r2x, -(dx * r2z));
            const f32 cx = std::fmaf(dy, r2z, -(dz * r2y));
            const f32 cz = std::fmaf(dx, r2y, -(dy * r2x));
            const f32 s = std::fmaf(cz, f(c, 0x68), std::fmaf(cx, f(c, 0x60), cy * f32(f(c, 0x64))));
            if (s < 0.0f) w(c, 0x368) = u32(w(c, 0x368)) | 0x20000u;
            else w(c, 0x368) = u32(w(c, 0x368)) & ~0x20000u;
        }
        const f32 k = L * f32(f(p8(w(c, 0x3ac)), 0x204));
        frame_face_across2(c + 0x50, engine::Vec4{-dx, -dy, -dz, -ew}, s32(u32(w(c, 0x368)) & 0x20000u));
        f(tie, 0x1c) = k * -f32(f(c, 0x74));
        f(tie, 0x20) = k * -f32(f(c, 0x78));
        f(tie, 0x24) = k * -f32(f(c, 0x7c));
        f(tie, 0x18) = k * -f32(f(c, 0x70));
    } else if (kind == 2) {
        engine::Vec4 s1, s0;
        grapple_point_side_dir2(&s1, pt, 1);
        f(c, 0x50) = s1.x, f(c, 0x54) = s1.y, f(c, 0x58) = s1.z, f(c, 0x5c) = s1.w;
        grapple_point_side_dir2(&s0, pt, 0);
        f(c, 0x70) = s0.x, f(c, 0x7c) = s0.w, f(c, 0x74) = s0.y, f(c, 0x78) = s0.z;
        f32 proj = std::fmaf(ez, f(c, 0x78), std::fmaf(ex, f(c, 0x70), ey * f32(f(c, 0x74))));
        if (proj >= f32(f(tie, 0xc))) proj = f(tie, 0xc);
        f(tie, 0xc) = proj;
        b = engine::Vec4{std::fmaf(proj, f(c, 0x70), a.x), std::fmaf(proj, f(c, 0x74), a.y),
                         std::fmaf(proj, f(c, 0x78), a.z), std::fmaf(proj, f(c, 0x7c), a.w)};
        const f32 sp = f(data, 0x2c);
        f(tie, 0x1c) = -f32(f(c, 0x74)) * sp * 16.0f;
        f(tie, 0x20) = -f32(f(c, 0x78)) * sp * 16.0f;
        f(tie, 0x18) = -f32(f(c, 0x70)) * sp * 16.0f;
        f(tie, 0x24) = -f32(f(c, 0x7c)) * sp * 16.0f;
    } else {
        const s32 side = grapple_point_side2(pt, engine::Vec4{dx, dy, dz, ew}, s32(u32(w(data, 4))));
        engine::Vec4 s1, s0;
        grapple_point_side_dir2(&s1, pt, (side + 1) & 3);
        f(c, 0x50) = s1.x, f(c, 0x54) = s1.y, f(c, 0x58) = s1.z, f(c, 0x5c) = s1.w;
        grapple_point_side_dir2(&s0, pt, side);
        f(c, 0x70) = s0.x, f(c, 0x7c) = s0.w, f(c, 0x74) = s0.y, f(c, 0x78) = s0.z;
        const f32 r0x = f(c, 0x50), r0y = f(c, 0x54), r0z = f(c, 0x58);
        f32 ny = std::fmaf(kx, r0z, -(kz * r0x));
        f32 nx = std::fmaf(kz, r0y, -(ky * r0z));
        f32 nz = std::fmaf(ky, r0x, -(kx * r0y));
        const f32 k = f32(f(tie, 0xc)) * f32(f(p8(w(c, 0x3ac)), 0x1fc));
        if (const f32 l = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny))); l != 0.0f) {
            const f32 inv = 1.0f / l;
            nz = nz * inv, nx = nx * inv, ny = ny * inv;
        }
        f(tie, 0x24) = k * 0.0f;
        f(tie, 0x18) = k * nx;
        f(tie, 0x1c) = k * ny;
        f(tie, 0x20) = k * nz;
    }
    // the creature's velocity, the blend, the flags
    f(c, 0xe0) = 0.0f, f(c, 0xec) = 0.0f, f(c, 0xe4) = 0.0f, f(c, 0xe8) = 0.0f;
    f(c, 0x150) = 0.01f;                                   // (0x53abe0)
    w(c, 0x158) = 0u;
    f(c, 0x154) = std::bit_cast<f32>(0x3f8e353fu);         // 1.111 (0x53abe4)
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
    f(c, 0x14c) = std::bit_cast<f32>(0x3f8e353fu);
    f(c, 0x148) = 0.04f;                                   // (0x53abe8)
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
    // a carried object follows: +0x84 the frame from up / row 0 at A, +0x44 the frame from -dir / row 0
    if (u8* o = p8(w(p8(engine::vcall<u32>(c, 14)), 4)); o && *(p8(w(o, 4)) + 0x20) == 1) {
        engine::Mat4 m;
        frame_from_up2(&m, engine::Vec4{0.0f, 1.0f, 0.0f, 0.0f}, vec_at(c + 0x50));
        const u8* mr = reinterpret_cast<u8*>(&m);
        engine::Mat4 g3, g4;
        grapple_point_matrix2(&g3, pt);
        const engine::Vec4 p3 = vec_at(reinterpret_cast<u8*>(&g3) + 0x30);
        grapple_point_matrix2(&g4, pt);
        u8* g4r = reinterpret_cast<u8*>(&g4);
        const f32 a3x = std::fmaf(reach, f(g4r, 0x10), p3.x), a3y = std::fmaf(reach, f(g4r, 0x14), p3.y);
        const f32 a3z = std::fmaf(reach, f(g4r, 0x18), p3.z), a3w = std::fmaf(reach, f(g4r, 0x1c), p3.w);
        f32 rows[16];
        for (int i = 0; i < 12; ++i) rows[i] = f(const_cast<u8*>(mr), i * 4);
        rows[12] = a3x, rows[13] = a3y, rows[14] = a3z, rows[15] = a3w;
        for (int i = 0; i < 16; ++i) f(o, 0x84 + i * 4) = rows[i];
        engine::Mat4 m2;
        frame_from_up2(&m2, engine::Vec4{-dx, -dy, -dz, -ew}, vec_at(c + 0x50));
        const u8* m2r = reinterpret_cast<u8*>(&m2);
        for (int i = 0; i < 12; ++i) rows[i] = f(const_cast<u8*>(m2r), i * 4);
        for (int i = 0; i < 4; ++i) rows[12 + i] = f(o, 0x74 + i * 4);
        for (int i = 0; i < 16; ++i) f(o, 0x44 + i * 4) = rows[i];
        w(o, 0x1c) = u32(w(o, 0x1c)) | 0x80000u;
        f(o, 0x110) = 0.1f;    // (0x53abcc)
        f(o, 0x10c) = 0.05f;   // (0x53abec)
    }
    hit_volumes_clear2(p8(w(c, 0x1c0)));
    return tied_point_back2(out, c, b, a);
}

// @gow2 0009dca0  (GOW1 creature_turn_around 0x852e8, GOW2 offsets) the creature turned round on the spot: +0x148 0.1,
// +0x14c 1.11111, +0x16c 0x80000; rows 2 and 0 negated, row 1 = row 0 x row 2 again (unit when not 0); the previous
// transform's row 2 (+0xb0) moved 0.1 along the new row 0; the lean +0x2d0 x and z negated. Checked against the asm.
void creature_turn_around2(u8* c) {
    f(c, 0x148) = 0.1f;
    f(c, 0x14c) = 1.11111f;
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
    for (u32 k = 0; k < 16; k += 4) f(c, 0x70 + k) = -f32(f(c, 0x70 + k));
    for (u32 k = 0; k < 16; k += 4) f(c, 0x50 + k) = -f32(f(c, 0x50 + k));
    const f32 ax = f(c, 0x50), ay = f(c, 0x54), az = f(c, 0x58);
    const f32 bx = f(c, 0x70), by = f(c, 0x74), bz = f(c, 0x78);
    f32 y = std::fmaf(bz, ax, -(az * bx));
    f32 x = std::fmaf(az, by, -(ay * bz));
    f32 z = std::fmaf(ay, bx, -(by * ax));
    if (const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); len != 0.0f) {
        const f32 inv = 1.0f / len;
        z = z * inv, x = x * inv, y = y * inv;
    }
    f(c, 0x60) = x, f(c, 0x68) = z, w(c, 0x6c) = 0u, f(c, 0x64) = y;
    for (u32 k = 0; k < 16; k += 4) f(c, 0xb0 + k) = std::fmaf(f32(f(c, 0x50 + k)), 0.1f, f32(f(c, 0xb0 + k)));
    f(c, 0x2d0) = -f32(f(c, 0x2d0));
    f(c, 0x2d8) = -f32(f(c, 0x2d8));
}

// @gow2 000a60b0  (new in GOW2) the let-go from a grapple point (the tie +0x3bc, its point +4, the point's data +8):
// A = the point + the template's +0x20c * 16 along its row 1 (up), T = tied_point_along2(b, A). It goes on only when the
// point is a kind 0 / 1 with +0x3a8 bit 0, a kind 2 with the tie's length (+0xc) at or below 0, or the point's
// instance lacks flag 4 (else the result is just b); then the facing d: kind 1 / 2 the creature's row 2, else the unit
// A - T across the ground (w the raw difference). The velocity V: kind 2 the tie's (+0x18); else the current speed
// (|tie +0x18|) kept between the two launches P = (0, +0x21c, 0) - d * +0x220 and Q = (0, +0x224, 0) - d * +0x228
// (all * 16, template), V on the line P -> Q by where it fell. The creature turns upright to face d (row 1 up, row 0
// = d x up, row 2 = up x row 0). With the data's +0x48 set the creature stays on (velocity and +0x2d0 cleared, its
// transform kept at tie +0x28, +0x148..+0x158 0.1 1.11 0.1 1.11 0, +0x16c 0x180000, +0x368 0x40000); else it lands
// (0x99d60; +0x344 1, +0x340 0, the same +0x148 block) and flies off with V (+0xe0; +0x2d0 V in its own frame, z
// negated). Then the data's named hit volume set (+0x30) starts at once, or without one the hang move 0x74 (0x75 when
// d is against the old row 2). The result is b. Checked against the asm.
engine::Vec4* creature_tied_release2(engine::Vec4* out, u8* c, engine::Vec4 /*a*/, engine::Vec4 b) {
    const f32 reach = f32(f(p8(w(c, 0x3ac)), 0x20c)) * 16.0f;
    u8* tie = p8(w(c, 0x3bc));
    const u32 pt = w(tie, 4);
    engine::Mat4 g1, g2;
    grapple_point_matrix2(&g1, pt);
    const engine::Vec4 pos = vec_at(reinterpret_cast<u8*>(&g1) + 0x30);
    grapple_point_matrix2(&g2, pt);
    u8* g2r = reinterpret_cast<u8*>(&g2);
    const f32 ax = std::fmaf(reach, f(g2r, 0x10), pos.x), ay = std::fmaf(reach, f(g2r, 0x14), pos.y);
    const f32 az = std::fmaf(reach, f(g2r, 0x18), pos.z), aw = std::fmaf(reach, f(g2r, 0x1c), pos.w);
    engine::Vec4 t;
    tied_point_along2(&t, c, b, engine::Vec4{ax, ay, az, aw});
    u8* data = p8(w(p8(pt), 8));
    const u32 kind = w(data, 0);
    const bool k2 = kind == 2;
    u32 go = 0;
    if (kind == 0 || kind == 1) go = u32(w(c, 0x3a8)) & 1;
    if (k2 && f32(f(tie, 0xc)) <= 0.0f) go = 1;
    if (!go && (u16(at<be<u16>>(p8(w(p8(pt), 0)), 4)) & 4)) {
        *out = b;
        return out;
    }
    f32 dx, dy, dz, dw;
    if (kind == 1 || k2) {
        dx = f(c, 0x70), dy = f(c, 0x74), dz = f(c, 0x78), dw = f(c, 0x7c);
    } else {
        f32 ex = ax - f32(t.x), ez = az - f32(t.z), ey = 0.0f;
        const f32 len = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, 0.0f)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            ez = ez * inv, ex = ex * inv, ey = inv * 0.0f;
        }
        dx = ex, dy = ey, dz = ez, dw = aw - f32(t.w);
    }
    f32 vx, vy, vz, vw;
    if (u32(w(data, 0)) == 2) {
        vx = f(tie, 0x18), vy = f(tie, 0x1c), vz = f(tie, 0x20), vw = f(tie, 0x24);
    } else {
        u8* tp = p8(w(c, 0x3ac));
        const f32 k1 = f(tp, 0x220), k2v = f(tp, 0x228);
        const f32 t18 = f(tie, 0x18), t1c = f(tie, 0x1c), t20 = f(tie, 0x20);
        const f32 sp2 = std::fmaf(t20, t20, std::fmaf(t18, t18, t1c * t1c));
        const f32 py = std::fmaf(f32(f(tp, 0x21c)), 16.0f, -((dy * k1) * 16.0f));
        const f32 qy = std::fmaf(f32(f(tp, 0x224)), 16.0f, -((dy * k2v) * 16.0f));
        const f32 px = 0.0f - (dx * k1) * 16.0f, qx = 0.0f - (dx * k2v) * 16.0f;
        const f32 pz = 0.0f - (dz * k1) * 16.0f, pw = 0.0f - (dw * k1) * 16.0f;
        const f32 qz = 0.0f - (dz * k2v) * 16.0f;
        f32 s = std::sqrt(sp2);
        const f32 lp = std::sqrt(std::fmaf(pz, pz, std::fmaf(px, px, py * py)));
        const f32 lq = std::sqrt(std::fmaf(qz, qz, std::fmaf(qx, qx, qy * qy)));
        if (!(lp < s)) s = lp;
        if (!(s < lq)) s = lq;
        const f32 u = (s - lp) / (lq - lp);
        const f32 qw = 0.0f - (dw * k2v) * 16.0f;
        vx = std::fmaf(u, qx - px, px);
        vz = std::fmaf(u, qz - pz, pz);
        vy = std::fmaf(u, qy - py, py);
        vw = std::fmaf(u, qw - pw, pw);
    }
    // upright, facing d
    const f32 o2x = f(c, 0x70), o2y = f(c, 0x74), o2z = f(c, 0x78);
    f(c, 0x60) = 0.0f, w(c, 0x6c) = 0u, f(c, 0x64) = 1.0f, f(c, 0x68) = 0.0f;
    const f32 ux = f(c, 0x60), uy = f(c, 0x64), uz = f(c, 0x68);
    const f32 cy = std::fmaf(dx, uz, -(dz * ux));
    const f32 cx = std::fmaf(dz, uy, -(dy * uz));
    const f32 cz = std::fmaf(dy, ux, -(dx * uy));
    f32 r0x = cx, r0y = cy, r0z = cz;
    if (const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy))); len != 0.0f) {
        const f32 inv = 1.0f / len;
        r0z = cz * inv, r0x = cx * inv, r0y = cy * inv;
    }
    f(c, 0x50) = r0x, f(c, 0x54) = r0y, f(c, 0x58) = r0z, w(c, 0x5c) = 0u;
    f(c, 0x70) = std::fmaf(uz, r0y, -(uy * r0z));
    w(c, 0x7c) = 0u;
    f(c, 0x74) = std::fmaf(ux, r0z, -(uz * r0x));
    f(c, 0x78) = std::fmaf(uy, r0x, -(ux * r0y));
    u8* set = nullptr;
    if (u8* nm = data + 0x30; nm[0] != 0)
        set = static_cast<u8*>(engine::find_named2(reinterpret_cast<const char*>(nm), nullptr));
    const u32 stay = w(p8(w(p8(pt), 8)), 0x48);
    if (stay) {
        for (u32 k = 0; k < 16; k += 4) f(c, 0xe0 + k) = 0.0f;
        for (u32 k = 0; k < 16; k += 4) f(c, 0x2d0 + k) = 0.0f;
        for (u32 k = 0; k < 64; k += 4) f(tie, 0x28 + k) = f32(f(c, 0x50 + k));
        w(c, 0x158) = 0u;
        f(c, 0x150) = 0.1f, f(c, 0x154) = 1.11f;
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
        f(c, 0x14c) = 1.11f, f(c, 0x148) = 0.1f;
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
        w(c, 0x368) = u32(w(c, 0x368)) | 0x40000u;
    } else {
        creature_land2(c);
        f(c, 0x344) = 1.0f;
        w(c, 0x340) = 0u;
        f(c, 0x150) = 0.1f, f(c, 0x154) = 1.11f;
        w(c, 0x158) = 0u;
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
        f(c, 0x14c) = 1.11f, f(c, 0x148) = 0.1f;
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
        for (u32 r = 0; r < 3; ++r) {
            const f32 v = std::fmaf(vz, f(c, 0x58 + r * 0x10),
                                    std::fmaf(vx, f(c, 0x50 + r * 0x10), vy * f32(f(c, 0x54 + r * 0x10))));
            f(c, 0x2d0 + r * 4) = r == 2 ? -v : v;
        }
        f(c, 0xe0) = vx, f(c, 0xec) = vw, f(c, 0xe4) = vy, f(c, 0xe8) = vz;
    }
    if (set) {
        hit_volumes_set2(-1.0f, p8(w(c, 0x1c0)), set, 1);
    } else {
        const f32 dot = std::fmaf(o2z, dz, std::fmaf(o2x, dx, o2y * dy));
        u8* an = p8(w(c, 0x3b0));
        f(an, 0xd8) = 16.0f;
        at<be<u16>>(an, 0xd2) = dot < 0.0f ? 0x75 : 0x74;
    }
    *out = b;
    return out;
}



// @gow2 000a8384  (new in GOW2; GOW1's creature_tied_step 0x90764 is a different, small thing) the step of a creature
// swinging / sliding on a grapple point (+0x168 0x8000; the tie +0x3bc, its point +4 and the point's data +8). `face`
// is the brain's face input (+0x380, w its reach).
//  - Kept on after a let-go (+0x368 0x40000): with +0x3a8 bit 0 it jumps off (+0x2d0 y / z = template +0xd8 * 16 /
//    +0xdc * -16, the velocity that through its frame; hit volumes cleared, landed, move 0x16, turned round), with
//    the animation's flag 0x10 it just drops (velocity and lean cleared, +0x16c 1, +0x320 0.25, landed); the result is
//    the hand (+0x130 through the transform).
//  - Else from the hand H (the first frame, tie +0x14 = 0: creature_tied_start2) and the anchor A (the point + the
//    template's +0x20c * 16 along its row 1, up), T = tied_point_along2(H, A). The rope length (tie +0xc): kind 2 points
//    slide (less data +0x2c * 16 per frame); else it changes by the face's y * reach * -template +0x1f4 * 16 when
//    data +0x1c is set, kept in template +0x210 .. +0x214 (* 16). Swinging (kind 0 / 1): a strong sideways face
//    (|x * reach| > 0.5) on a point with data +0x18 at blend 1 swaps the facing to the next side (by data +8 one or
//    two over; row 0 / row 2 the sides' directions); with +0x3a8 bit 0x10 the swing is pumped (kind 1: toward
//    template +0x200 times the period scale against -row 2; else across the rope by the angle to the anchor, within
//    -75..5 or -5..75 degrees, toward template +0x1f8); then gravity (sqrt(len / 160) * template +0x208 * 16) and
//    damping (0.04 along row 0, 0.017 across, per 60th) on the velocity (tie +0x18), the point moved by it.
//    The point is then pulled back on the rope (A - len * the unit A -> point), the velocity's part along the rope
//    removed (not on kind 2); kind 1 faces across the rope (frame_face_across2, +0x148 0.01 below speed 32).
//    Moves while hanging (not on the first frame, not kind 2): 0x73 lengthening / 0x72 shortening, 0x77 still; with
//    pumping, kind 1 move 0x7c, else 0x78..0x7b by where the swing goes, the clip's rate by the pendulum's period.
//  - The result: tied_point_back2 of the point; past template +0x218 seconds (or on kind 2) the let-go
//    creature_tied_release2 may take over. A carried object (slot 14) follows (+0xb4 A, +0xc4 -dir) or is dropped;
//    after the first frame the body test (0x695e0) / ground probe (0x6c174) end the swing (landing: knock down unless
//    a dot above 0.5 on ground without material flag 0x20, then stand) and the velocity loses the part into what
//    pushed it. tie +0x14 counts the time. Checked against the asm.
engine::Vec4* creature_tied_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 face) {
    u8* tie = p8(w(c, 0x3bc));
    const u32 pt = w(tie, 4);
    auto hand = [&]() {
        const f32 lx = f(c, 0x130), ly = f(c, 0x134), lz = f(c, 0x138), lw = f(c, 0x13c);
        auto k = [&](u32 o) {
            const f32 v = std::fmaf(lw, f(c, 0x80 + o),
                                    std::fmaf(lz, f(c, 0x70 + o), std::fmaf(lx, f(c, 0x50 + o), ly * f32(f(c, 0x60 + o)))));
            return v + f32(f(c, 0x80 + o));
        };
        return engine::Vec4{k(0), k(4), k(8), k(0xc)};
    };
    if (u32(w(c, 0x368)) & 0x40000) {
        if (u32(w(c, 0x3a8)) & 1) {
            u8* tp = p8(w(c, 0x3ac));
            const f32 x = f(c, 0x2d0);
            const f32 y = f32(f(tp, 0xd8)) * 16.0f;
            f(c, 0x2d4) = y;
            const f32 z = f32(f(p8(w(c, 0x3ac)), 0xdc)) * -16.0f;
            f(c, 0x2d8) = z;
            f32 v[4];
            for (u32 i = 0; i < 4; ++i)
                v[i] = std::fmaf(z, f(c, 0x70 + i * 4), std::fmaf(x, f(c, 0x50 + i * 4), y * f32(f(c, 0x60 + i * 4))));
            for (u32 i = 0; i < 4; ++i) f(c, 0xe0 + i * 4) = v[i];
            hit_volumes_clear2(p8(w(c, 0x1c0)));
            creature_land2(c);
            u8* an = p8(w(c, 0x3b0));
            w(an, 0xd8) = 0u;
            at<be<u16>>(an, 0xd2) = 0x16;
            creature_turn_around2(c);
        } else {
            u8* a = p8(w(p8(w(c, 0x1b0)), 8));
            if ((u32(w(a, 0x1c)) & ~u32(w(a, 0x24))) & 0x10) {
                for (u32 k = 0; k < 16; k += 4) f(c, 0x2d0 + k) = 0.0f;
                for (u32 k = 0; k < 16; k += 4) f(c, 0xe0 + k) = 0.0f;
                w(c, 0x16c) = u32(w(c, 0x16c)) | 1u;
                f(c, 0x320) = 0.25f;
                hit_volumes_clear2(p8(w(c, 0x1c0)));
                creature_land2(c);
            }
        }
        *out = hand();
        return out;
    }

    engine::Vec4 h;
    if (f32(f(tie, 0x14)) == 0.0f)
        creature_tied_start2(&h, c);
    else
        h = hand();
    const f32 reach = f32(f(p8(w(c, 0x3ac)), 0x20c)) * 16.0f;
    engine::Mat4 g1, g2;
    grapple_point_matrix2(&g1, pt);
    const engine::Vec4 gp = vec_at(reinterpret_cast<u8*>(&g1) + 0x30);
    grapple_point_matrix2(&g2, pt);
    u8* g2r = reinterpret_cast<u8*>(&g2);
    const f32 ax = std::fmaf(reach, f(g2r, 0x10), gp.x), ay = std::fmaf(reach, f(g2r, 0x14), gp.y);
    const f32 az = std::fmaf(reach, f(g2r, 0x18), gp.z), aw = std::fmaf(reach, f(g2r, 0x1c), gp.w);
    engine::Vec4 t;
    tied_point_along2(&t, c, h, engine::Vec4{ax, ay, az, aw});
    const f32 tx = t.x, ty = t.y, tz = t.z, tw = t.w;
    u8* data = p8(w(p8(pt), 8));
    f32 speed = 0.0f;   // the rope's length change per second
    if (w(data, 0x1c)) speed = -(f32(face.y) * f32(face.w)) * f32(f(p8(w(c, 0x3ac)), 0x1f4)) * 16.0f;
    u8* tp = p8(w(c, 0x3ac));
    const u32 kind = w(data, 0);
    const bool k1 = kind == 1;
    const f32 lmin = f32(f(tp, 0x210)) * 16.0f, lmax = f32(f(tp, 0x214)) * 16.0f;
    f32 px, py, pz, pw;   // the point this frame
    auto vel = [&](u32 i) -> be<f32>& { return f(tie, 0x18 + i * 4); };
    if (kind == 2) {
        f(tie, 0xc) = std::fmaf(rate * f32(f(data, 0x2c)), -16.0f, f(tie, 0xc));
        px = tx, py = ty, pz = tz, pw = tw;
    } else {
        if (u32(w(c, 0x3a8)) & 0x10) {
            // pumped: the push toward the swing
            const f32 ex = ax - tx, ey = ay - ty, ez = az - tz;
            f32 dx = ex, dy = ey, dz = ez;
            if (const f32 len = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))); len != 0.0f) {
                const f32 inv = 1.0f / len;
                dz = ez * inv, dx = ex * inv, dy = ey * inv;
            }
            f32 kx, ky, kz, kw, sp;
            if (k1) {
                const f32 per = std::sqrt(f32(f(tie, 0xc)) / 160.0f) * 160.0f;
                sp = std::fmaf(std::fmaf(per, f(tp, 0x200), -f32(f(tie, 0x10))), engine::pc_ease2(0.2f), f(tie, 0x10));
                kx = -f32(f(c, 0x70)) * sp, ky = -f32(f(c, 0x74)) * sp, kz = -f32(f(c, 0x78)) * sp;
                kw = -f32(f(c, 0x7c)) * sp;
            } else {
                const f32 r0x = f(c, 0x50), r0y = f(c, 0x54), r0z = f(c, 0x58);
                const f32 cy = std::fmaf(dz, r0x, -(dx * r0z));
                const f32 cz = std::fmaf(dx, r0y, -(dy * r0x));
                const f32 cx = std::fmaf(dy, r0z, -(dz * r0y));
                f32 nx = cx, ny = cy, nz = cz;
                if (const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy))); len != 0.0f) {
                    const f32 inv = 1.0f / len;
                    nz = cz * inv, nx = cx * inv, ny = cy * inv;
                }
                const f32 on2 = std::fmaf(dz, f(c, 0x78), std::fmaf(dx, f(c, 0x70), dy * f32(f(c, 0x74))));
                const f32 on1 = std::fmaf(dz, f(c, 0x68), std::fmaf(dx, f(c, 0x60), dy * f32(f(c, 0x64))));
                const f32 vx = vel(0), vy = vel(1), vz = vel(2);
                const f32 ang = math::atan2_xy(on2, on1) / 3.14159274f * 180.0f;
                const f32 wz = std::fmaf(dx, vz, -(dz * vx));
                const f32 wx = std::fmaf(dz, vy, -(dy * vz));
                const f32 wy = std::fmaf(dy, vx, -(dx * vy));
                const f32 s = std::fmaf(wy, f(c, 0x58), std::fmaf(wx, f(c, 0x50), wz * f32(f(c, 0x54))));
                f32 sgn = 0.0f;
                if (s > 0.0f) {
                    if (ang >= -75.0f && ang <= 5.0f) sgn = 1.0f;
                } else {
                    if (ang >= -5.0f && ang <= 75.0f) sgn = -1.0f;
                }
                const f32 per = std::sqrt(f32(f(tie, 0xc)) / 160.0f) * 160.0f;
                sp = std::fmaf(std::fmaf(sgn * per, f(p8(w(c, 0x3ac)), 0x1f8), -f32(f(tie, 0x10))), engine::pc_ease2(0.2f),
                               f(tie, 0x10));
                kw = sp * 0.0f, kx = nx * sp, ky = ny * sp, kz = nz * sp;
            }
            f(tie, 0x10) = sp;
            vel(0) = std::fmaf(rate, kx, vel(0));
            vel(1) = std::fmaf(rate, ky, vel(1));
            vel(2) = std::fmaf(rate, kz, vel(2));
            vel(3) = std::fmaf(rate, kw, vel(3));
        } else {
            f32 len = std::fmaf(speed, rate, f(tie, 0xc));
            if (!(lmin < len)) len = lmin;
            if (!(len < lmax)) len = lmax;
            f(tie, 0xc) = len;
            const f32 side = f32(face.x) * f32(face.w);
            if (w(data, 0x18) && f32(f(c, 0x148)) == 1.0f && std::fabs(side) > 0.5f) {
                // the facing swapped to another side of the point
                const s32 cur = grapple_point_side2(pt, vec_at(c + 0x70), 0);
                const s32 step = s32(u32(w(p8(w(p8(pt), 8)), 8))) != 0 ? 2 : 1;
                const s32 s = side < 0.0f ? (step + cur) & 3 : (cur - step) & 3;
                engine::Vec4 r0, r2;
                grapple_point_side_dir2(&r0, pt, (s + 1) & 3);
                f(c, 0x50) = r0.x, f(c, 0x54) = r0.y, f(c, 0x58) = r0.z, f(c, 0x5c) = r0.w;
                grapple_point_side_dir2(&r2, pt, s);
                f(c, 0x70) = r2.x, f(c, 0x7c) = r2.w, f(c, 0x74) = r2.y, f(c, 0x78) = r2.z;
                f(c, 0x148) = 0.1f;
                f(c, 0x14c) = std::bit_cast<f32>(0x3f8e353fu);   // 1.111 (0x53abe4)
                w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
                w(tie, 0x10) = 0u;
            }
        }
        // gravity and damping on the velocity, the point moved by it
        const f32 g = std::sqrt(f32(f(tie, 0xc)) / 160.0f) * f32(f(p8(w(c, 0x3ac)), 0x208)) * 16.0f;
        const f32 r60 = rate * 60.0f, z0 = rate * 0.0f;
        f32 vx = f32(vel(0)) - z0, vy = f32(vel(1)), vz = f32(vel(2)) - z0, vw = f32(vel(3)) - z0;
        vel(3) = vw, vel(0) = vx, vel(2) = vz;
        vy = vy - rate * g;
        vel(1) = vy;
        const f32 r0x = f(c, 0x50), r0y = f(c, 0x54), r0z = f(c, 0x58), r0w = f(c, 0x5c);
        const f32 dot = std::fmaf(r0z, vel(2), std::fmaf(r0x, vel(0), r0y * f32(vel(1))));
        const f32 lx = r0x * dot, ly = r0y * dot, lz = r0z * dot, lw = dot * r0w;
        const f32 qx = vx - lx, qy = vy - ly, qz = vz - lz, qw = vw - lw;
        const f32 nx = (lx - r60 * (lx * 0.04f)) + (qx - r60 * (qx * 0.017f));
        const f32 ny = (ly - r60 * (ly * 0.04f)) + (qy - r60 * (qy * 0.017f));
        const f32 nw = (lw - r60 * (lw * 0.04f)) + (qw - r60 * (qw * 0.017f));
        const f32 nz = (lz - r60 * (lz * 0.04f)) + (qz - r60 * (qz * 0.017f));
        vel(0) = nx, vel(1) = ny, vel(3) = nw, vel(2) = nz;
        px = std::fmaf(rate, nx, tx), py = std::fmaf(rate, ny, ty), pw = std::fmaf(rate, nw, tw);
        pz = std::fmaf(rate, nz, tz);
    }

    // back on the rope
    const f32 ex = ax - px, ey = ay - py, ez = az - pz, dw = aw - pw;
    f32 dx = ex, dy = ey, dz = ez;
    if (const f32 len = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))); len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = ez * inv, dx = ex * inv, dy = ey * inv;
    }
    const f32 rl = f(tie, 0xc);
    const f32 qw = aw - dw * rl, qx = ax - rl * dx, qy = ay - rl * dy, qz = az - rl * dz;
    if (u32(w(p8(w(p8(pt), 8)), 0)) != 2) {
        const f32 rv = std::fmaf(dz, vel(2), std::fmaf(dx, vel(0), dy * f32(vel(1))));
        vel(3) = f32(vel(3)) - dw * rv;
        vel(0) = f32(vel(0)) - dx * rv;
        vel(1) = f32(vel(1)) - dy * rv;
        vel(2) = f32(vel(2)) - dz * rv;
    }
    if (k1) {
        frame_face_across2(c + 0x50, engine::Vec4{dx, dy, dz, dw}, s32(u32(w(c, 0x368)) & 0x20000));
        const f32 v1 = vel(1), v0 = vel(0), v2 = vel(2);
        if (!(std::sqrt(std::fmaf(v2, v2, std::fmaf(v0, v0, v1 * v1))) >= 32.0f)) {
            f(c, 0x148) = 0.01f;
            f(c, 0x14c) = std::bit_cast<f32>(0x3f8e147bu);   // 1.11 (0x53abd0)
            w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
        }
    }
    // the hanging moves
    if (f32(f(tie, 0x14)) != 0.0f && u32(w(p8(w(p8(pt), 8)), 0)) != 2) {
        u8* an = p8(w(c, 0x3b0));
        auto set_move = [&](u16 m) {
            f(an, 0xd8) = 16.0f;
            at<be<u16>>(an, 0xd2) = m;
        };
        u32 pick = 1;
        bool tests = true;
        if (u16(at<be<u16>>(an, 0xd0)) == 0x71) {
            tests = false;
            pick = 0;
            if (u8* cl = p8(w(an, 0xac))) {
                f32 dur = 0.0f;
                if (u8* cd = p8(w(cl, 0x3c))) dur = f(cd, 0x14);
                if (f32(f(cl, 0xc)) / dur > 0.99f) tests = true;
            }
        }
        bool pump = false;
        if (tests) {
            if (speed > 0.0f && f32(f(tie, 0xc)) < lmax) {
                set_move(0x73);
                pick = 1;
                pump = (u32(w(c, 0x3a8)) & 0x10) != 0;
            } else if (!(speed >= 0.0f) && f32(f(tie, 0xc)) > lmin) {
                set_move(0x72);
                pick = 1;
                pump = (u32(w(c, 0x3a8)) & 0x10) != 0;
            } else {
                pick = 1;
                if (!(u32(w(c, 0x3a8)) & 0x10)) set_move(0x77);
                else pump = true;
            }
        } else {
            pump = (u32(w(c, 0x3a8)) & 0x10) != 0;
        }
        if (pump) {
            if (k1) {
                if (pick & 0xff) set_move(0x7c);
            } else {
                const f32 r0x = f(c, 0x50), r0y = f(c, 0x54), r0z = f(c, 0x58);
                const f32 cy = std::fmaf(dz, r0x, -(dx * r0z));
                const f32 cx = std::fmaf(dy, r0z, -(dz * r0y));
                const f32 cz = std::fmaf(dx, r0y, -(dy * r0x));
                f32 nx = cx, ny = cy, nz = cz;
                if (const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy))); len != 0.0f) {
                    const f32 inv = 1.0f / len;
                    nz = cz * inv, nx = cx * inv, ny = cy * inv;
                }
                const f32 sv = std::fmaf(nz, vel(2), std::fmaf(nx, vel(0), ny * f32(vel(1))));
                const f32 up = ny * sv;
                u32 q;
                if (sv > 0.0f) q = up > 0.0f ? 0u : 3u;
                else q = up > 0.0f ? 2u : 1u;
                if (u16(at<be<u16>>(an, 0xd0)) != 0x71 || q == 1) set_move(u16(q + 0x78));
                f32 dur = 0.0f;
                if (u8* cl = p8(w(an, 0xac)))
                    if (u8* cd = p8(w(cl, 0x3c))) dur = f(cd, 0x14);
                const f32 per = pendulum_period2(f32(f(tie, 0xc)) * 0.0625f, f(p8(w(c, 0x3ac)), 0x208));
                stance_rate2(an, dur / (per * 1.3f * 0.25f));
            }
        }
    }
    // the creature's point
    engine::Vec4 p2;
    tied_point_back2(&p2, c, engine::Vec4{qx, qy, qz, qw}, engine::Vec4{qx + dx, qy + dy, qz + dz, dw + qw});
    if (f32(f(tie, 0x14)) > f32(f(p8(w(c, 0x3ac)), 0x218)) || u32(w(p8(w(p8(pt), 8)), 0)) == 2) {
        engine::Vec4 r;
        creature_tied_release2(&r, c, d, p2);
        p2 = r;
    }
    if (u8* o = p8(w(p8(engine::vcall<u32>(c, 14)), 4)); o && *(p8(w(o, 4)) + 0x20) == 1) {
        if ((u32(w(c, 0x168)) & 0x8000) && !(u32(w(c, 0x368)) & 0x40000)) {
            w(o, 0x1c) = u32(w(o, 0x1c)) | 0x80000u;
            f(o, 0xc4) = -dx, f(o, 0xc8) = -dy, f(o, 0xcc) = -dz, f(o, 0xd0) = -dw;
            f(o, 0xc0) = aw, f(o, 0xb4) = ax, f(o, 0xb8) = ay, f(o, 0xbc) = az;
        } else {
            w(o, 0x1c) = u32(w(o, 0x1c)) | 4u;
            at<be<u16>>(o, 0x16) = 0;
        }
    }
    if (f32(f(tie, 0x14)) != 0.0f) {
        const f32 ox = p2.x, oy = p2.y, oz = p2.z, ow = p2.w;
        bool hit = creature_body_test2(c, &p2, 0x8020000u, 1) != 0;
        bool probe = false;
        if (!hit) {
            be<f32> gd = 0.0f;
            if (creature_ground_probe2(c, &p2, vec_at(c + 0x110), 0x8020000u, &gd) &&
                w(p8(w(p8(pt), 8)), 0x4c)) {
                probe = true;
                if (!(f32(gd) > f32(g_005434b0))) {
                    creature_knock_down2(c);
                } else if (!(u32(w(p8(u32(w(c, 0x254)) + u32(g_00576838)), 0)) & 0x20)) {
                    creature_stand2(c);
                } else {
                    creature_knock_down2(c);
                }
                w(c, 0x158) = 0u;
                f(c, 0x150) = 0.1f, f(c, 0x154) = std::bit_cast<f32>(0x3f8e353fu);
                w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
                f(c, 0x14c) = std::bit_cast<f32>(0x3f8e353fu), f(c, 0x148) = 0.1f;
                w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
            }
        } else if (w(p8(w(p8(pt), 8)), 0x4c)) {
            creature_land2(c, rate, 2);
        }
        (void)probe;
        // the velocity loses the part into what pushed the point
        const f32 my = f32(p2.y) - oy, mx = f32(p2.x) - ox, mz = f32(p2.z) - oz;
        const f32 len = std::sqrt(std::fmaf(mz, mz, std::fmaf(mx, mx, my * my)));
        if (len > 0.01f) {
            f32 nx = mx, ny = my, nz = mz;
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                nz = mz * inv, nx = mx * inv, ny = my * inv;
            }
            const f32 mw = f32(p2.w) - ow;
            const f32 rv = std::fmaf(nz, vel(2), std::fmaf(nx, vel(0), ny * f32(vel(1))));
            vel(3) = f32(vel(3)) - mw * rv;
            vel(0) = f32(vel(0)) - nx * rv;
            vel(1) = f32(vel(1)) - ny * rv;
            vel(2) = f32(vel(2)) - nz * rv;
        }
    }
    f(tie, 0x14) = f32(f(tie, 0x14)) + rate;
    *out = p2;
    return out;
}


// @gow2 000a4ea4  (new in GOW2) the +0x168 0x1000 move (a steered slide / run on a surface): the speed +0x2d8 eases
// (ease_speed; up / down by the template's +0xa8 / +0xac * 16 per second, at least +0xa4 * 16) toward the stick's push
// along -row 2 (d * reach . -row 2, times the template's +0x74 with +0x364 bit 2) * template +0xa0 * 16; the facing
// turns flat toward -d by template +0x9c per 60th (turn_flat2), row 1 up, row 0 = row 1 x row 2. The lean +0x348 /
// +0x3e4 (GBL_Global +0x324: +0x44 / +0x48 the turn's start / full angle in degrees, +0x4c the blend): a sharp turn
// leans by how far past the start it is (0.5 * that -/+ 0.5, kept in 1e-5 .. 1; it clears +0x368 0x80000 and sets
// +0x3e4 0.5 when that was set), else with 0x80000 (or once +0x3e4 is back at 0.5: -1) the lean follows -d.w (in
// -1..0), else it eases back to 0.5. The velocity: the lean / slide (+0x2d0 x, +0x2d4 0) through the frame plus the
// old vertical part, the speed along -row 2, plus the push +0xf0 (then cleared); +0x16c 0x06000000 cleared; gravity
// (template +0x98 * g * the animation rate * 16) down to template +0x38 * -16. The point: actor_point(off) at the
// animation rate; then the wall catch (+0x36c bit 0, not while +0x16c 0x8000), and the move to (+0x364 0x4000; snap
// without 0x20000) or the step (+ the jump's ground step with +0x36c 8, then the fall timer). Checked against the asm.
engine::Vec4* creature_slide_move2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 /*aim*/,
                                   engine::Vec4 off) {
    w(c, 0x2d4) = 0u;
    const f32 dx = d.x, dy = d.y, dz = d.z, dw = d.w;
    u8* tp = p8(w(c, 0x3ac));
    const f32 scale = (u32(w(c, 0x364)) & 2) ? f32(f(tp, 0x74)) : 1.0f;
    const f32 nx = -dx, ny = -dy, nz = -dz;
    const f32 push = std::fmaf(nz * dw, f(c, 0x78), std::fmaf(nx * dw, f(c, 0x70), (ny * dw) * f32(f(c, 0x74))));
    const f32 target = scale * push * (f32(f(tp, 0xa0)) * 16.0f);
    f(c, 0x2d8) = engine::ease_speed(target, f(c, 0x2d8), (f32(f(tp, 0xa8)) * 16.0f) * rate,
                                     rate * (f32(f(tp, 0xac)) * 16.0f), f32(f(tp, 0xa4)) * 16.0f);
    f32 turned = 0.0f;
    engine::Vec4 r2;
    turn_flat2(f32(f(tp, 0x9c)) * (rate * 60.0f), &r2, vec_at(c + 0x70), engine::Vec4{nx, ny, nz, 0.0f}, &turned);
    f(c, 0x70) = r2.x, f(c, 0x74) = r2.y, f(c, 0x78) = r2.z, f(c, 0x7c) = r2.w;
    f(c, 0x60) = 0.0f, f(c, 0x6c) = 0.0f, f(c, 0x64) = 1.0f, f(c, 0x68) = 0.0f;
    {
        const f32 x = f(c, 0x70), y = f(c, 0x74), z = f(c, 0x78);
        f32 ox = x, oy = y, oz = z;
        if (const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); len != 0.0f) {
            const f32 inv = 1.0f / len;
            oz = inv * z, ox = inv * x, oy = inv * y;
        }
        f(c, 0x70) = ox, f(c, 0x74) = oy, f(c, 0x78) = oz;
    }
    {
        const f32 r1x = f(c, 0x60), r1y = f(c, 0x64), r1z = f(c, 0x68);
        const f32 r2x = f(c, 0x70), r2y = f(c, 0x74), r2z = f(c, 0x78);
        const f32 y = std::fmaf(r1z, r2x, -(r1x * r2z));
        const f32 x = std::fmaf(r1y, r2z, -(r1z * r2y));
        const f32 z = std::fmaf(r1x, r2y, -(r1y * r2x));
        f32 ox = x, oy = y, oz = z;
        if (const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y))); len != 0.0f) {
            const f32 inv = 1.0f / len;
            oz = z * inv, ox = x * inv, oy = y * inv;
        }
        f(c, 0x50) = ox, f(c, 0x54) = oy, f(c, 0x58) = oz, w(c, 0x5c) = 0u;
    }
    // the lean
    u8* gbl = p8(u32(g_00576790) + 0x324);
    const f32 lim1 = f32(f(gbl, 0x44)) / 360.0f * 6.2831855f;
    const f32 blend = f(gbl, 0x4c);
    const f32 keep = 1.0f - blend;
    bool blend_to_v = true;
    f32 v = 0.0f;
    if (lim1 < std::fabs(turned)) {
        const f32 lim2 = f32(f(gbl, 0x48)) / 360.0f * 6.2831855f;
        const u32 fl = w(c, 0x368);
        if (fl & 0x80000) f(c, 0x3e4) = 0.5f;
        w(c, 0x368) = fl & ~0x80000u;
        if (lim1 < turned) f(c, 0x348) = std::fmaf((turned - lim1) / (lim2 - lim1), 0.5f, -0.5f);
        else f(c, 0x348) = std::fmaf((-turned - lim1) / (lim2 - lim1), 0.5f, 0.5f);
        v = f(c, 0x348);
        if (v <= 9.999999747378752e-06f) v = 9.999999747378752e-06f;
        else if (!(v < 1.0f)) v = 1.0f;
    } else {
        bool follow = false;
        if (u32(w(c, 0x368)) & 0x80000) {
            w(c, 0x368) = u32(w(c, 0x368)) | 0x80000u;
            follow = true;
        } else if (std::fabs(f32(f(c, 0x3e4)) - 0.5f) > 0.01f) {
            const f32 b = std::fmaf(blend, 0.5f, keep * f32(f(c, 0x3e4)));
            f(c, 0x3e4) = b;
            f(c, 0x348) = b;
            blend_to_v = false;
        } else {
            f(c, 0x3e4) = -1.0f;
            follow = true;
        }
        if (follow) {
            const f32 a = -dw;
            v = a <= -1.0f ? -1.0f : (a < 0.0f ? a : 0.0f);
        }
    }
    if (blend_to_v) {
        const f32 b = std::fmaf(v, blend, keep * f32(f(c, 0x3e4)));
        f(c, 0x3e4) = b;
        f(c, 0x348) = b;
    }
    // the velocity
    f32 sp = f(c, 0x2d8);
    if (sp < 0.0f) sp = 0.0f;
    f(c, 0x2d8) = sp;
    const f32 ly = f(c, 0x2d4), lx = f(c, 0x2d0);
    auto loc = [&](u32 k) { return std::fmaf(lx, f(c, 0x50 + k), ly * f32(f(c, 0x60 + k))); };
    const f32 vx = std::fmaf(-f32(f(c, 0x70)), sp, loc(0) + 0.0f);
    const f32 vy = std::fmaf(-f32(f(c, 0x74)), sp, loc(4) + f32(f(c, 0xe4)));
    const f32 vz = std::fmaf(-f32(f(c, 0x78)), sp, loc(8) + 0.0f);
    const f32 vw = std::fmaf(-f32(f(c, 0x7c)), sp, loc(0xc) + 0.0f);
    f(c, 0xe4) = vy + f32(f(c, 0xf4));
    f(c, 0xe0) = vx + f32(f(c, 0xf0));
    f(c, 0xec) = vw + f32(f(c, 0xfc));
    f(c, 0xe8) = vz + f32(f(c, 0xf8));
    for (u32 k = 0; k < 16; k += 4) f(c, 0xf0 + k) = 0.0f;
    w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x06000000u;
    const f32 arate = f(p8(w(c, 0x1c0)), 0x34);
    const f32 gy = rate * (arate * (f32(f(p8(w(c, 0x3ac)), 0x98)) * f32(g_005434a4)));
    f(c, 0xe4) = std::fmaf(gy, -16.0f, f(c, 0xe4));
    const f32 vmin = f32(f(p8(w(c, 0x3ac)), 0x38)) * -16.0f;
    if (!(f32(f(c, 0xe4)) >= vmin)) f(c, 0xe4) = vmin;
    engine::actor_point(out, reinterpret_cast<engine::Actor*>(c), off, rate * arate);
    w(c, 0x26c) = 0u;
    w(c, 0x270) = 0xffffffffu;
    engine::Vec4 t;
    if (!(u32(w(c, 0x16c)) & 0x8000) && (u32(w(c, 0x36c)) & 1)) {
        creature_wall_catch2(rate, &t, c, *out, d, 1);
        *out = t;
    }
    const u32 fl = w(c, 0x364);
    if (fl & 0x4000) {
        creature_move_to2(rate, &t, c, *out, s32(((fl ^ 0x20000u) >> 17) & 1), 0, 0);
        *out = t;
        return out;
    }
    creature_step2(rate, &t, c, *out);
    *out = t;
    if (u32(w(c, 0x36c)) & 8) {
        creature_jump_ground_step2(rate, &t, c, *out);
        *out = t;
    }
    creature_fall_timer2(rate, c);
    return out;
}

// @gow2 000a67d0  (new in GOW2) the tied creature placed (+0x168 0x8000). The tie (+0x3bc) holds a grapple point
// (+4), its last frame (+0x28..+0x64) and a reach (+0xc). The hold point h = the point's row 3 + 16 * the template's
// +0x20c along its row 1.
//  - +0x368 0x40000 (carried along): the point's frame with row 3 moved to tied_point_back2(h, h + row 1) becomes
//    the tie's frame; the creature's transform is carried by the change (transform * old tie frame^-1 * new frame)
//    and placed there (its centre point through the old transform + the new position; rows 0..2 the new rotation;
//    the position row set to 0 0 0 1 first).
//  - otherwise turned to d = h - tied_point_along2(p, h) (row 1 = d, unit; rows 0 / 2 crossed from d and whichever
//    of the rows 0 / 2 lies less along d) and kept within the reach of h: the position passed as `from` is the old
//    one, or, when tied_point_along2(centre point + the offset +0xd0, h) moved by p is farther than the reach, pulled
//    back onto the reach (or, with that point itself out of reach, clamped per component). Checked against the asm.
void creature_tied_place2(f32 rate, u8* c, engine::Vec4 p) {
    u8* t = p8(u32(w(c, 0x3bc)));
    const u32 pt = w(t, 4);
    const f32 k = f32(f(p8(u32(w(c, 0x3ac))), 0x20c)) * 16.0f;   // (0x53abc8)
    if (u32(w(c, 0x368)) & 0x40000) {
        engine::Mat4 inv, g1, g2, g3;
        const engine::Mat4 old_tie = *reinterpret_cast<const engine::Mat4*>(t + 0x28);
        render::mat4_inverse_affine(&inv, &old_tie);
        grapple_point_matrix2(&g1, pt);
        grapple_point_matrix2(&g2, pt);
        grapple_point_matrix2(&g3, pt);
        const engine::Vec4 a{std::fmaf(k, f32(g3.m[4]), f32(g2.m[12])), std::fmaf(k, f32(g3.m[5]), f32(g2.m[13])),
                             std::fmaf(k, f32(g3.m[6]), f32(g2.m[14])), std::fmaf(k, f32(g3.m[7]), f32(g2.m[15]))};
        const engine::Vec4 b{a.x + f32(g1.m[4]), a.y + f32(g1.m[5]), a.z + f32(g1.m[6]), a.w + f32(g1.m[7])};
        engine::Vec4 at;
        tied_point_back2(&at, c, a, b);
        g1.m[12] = at.x, g1.m[13] = at.y, g1.m[14] = at.z, g1.m[15] = at.w;
        *reinterpret_cast<engine::Mat4*>(t + 0x28) = g1;
        const engine::Mat4 cur = *reinterpret_cast<const engine::Mat4*>(c + 0x50);
        engine::Mat4 m, r;
        render::mat4_mul(&m, &cur, &inv);
        render::mat4_mul(&r, &m, &g1);
        const engine::Vec4 q0 = tied_carried(c);
        const engine::Vec4 q{q0.x + f32(r.m[12]), q0.y + f32(r.m[13]), q0.z + f32(r.m[14]), q0.w + f32(r.m[15])};
        const engine::Vec4 from = vec_at(c + 0x80);
        for (u32 i = 0; i < 12; ++i) f(c, 0x50 + 4 * i) = f32(r.m[i]);
        f(c, 0x80) = 0.0f, f(c, 0x84) = 0.0f, f(c, 0x88) = 0.0f, f(c, 0x8c) = 1.0f;   // (0x53abb8)
        r.m[12] = 0.0f, r.m[13] = 0.0f, r.m[14] = 0.0f, r.m[15] = 1.0f;
        actor_place_smooth2(rate, c, from, q, &r);
        return;
    }
    engine::Mat4 g4, g5;
    grapple_point_matrix2(&g4, pt);
    grapple_point_matrix2(&g5, pt);
    const engine::Vec4 h{std::fmaf(k, f32(g5.m[4]), f32(g4.m[12])), std::fmaf(k, f32(g5.m[5]), f32(g4.m[13])),
                         std::fmaf(k, f32(g5.m[6]), f32(g4.m[14])), std::fmaf(k, f32(g5.m[7]), f32(g4.m[15]))};
    engine::Vec4 a;
    tied_point_along2(&a, c, p, h);
    f32 dx = h.x - a.x, dy = h.y - a.y, dz = h.z - a.z;
    tied_unit(dx, dy, dz);
    const f32 r0x = f(c, 0x50), r0y = f(c, 0x54), r0z = f(c, 0x58);
    const f32 r2x = f(c, 0x70), r2y = f(c, 0x74), r2z = f(c, 0x78);
    const f32 dot0 = std::fmaf(r0z, dz, std::fmaf(r0x, dx, r0y * dy));
    const f32 dot2 = std::fmaf(r2z, dz, std::fmaf(r2x, dx, r2y * dy));
    f32 v0[3], v2[3];   // the placement's rows 0 and 2
    if (std::fabs(dot0) < std::fabs(dot2)) {
        // e = row 0 x d, g = d x e: row 0 = g, row 2 = e
        f32 ex = std::fmaf(r0y, dz, -(r0z * dy)), ey = std::fmaf(r0z, dx, -(r0x * dz)), ez = std::fmaf(r0x, dy, -(r0y * dx));
        tied_unit(ex, ey, ez);
        f32 gx = std::fmaf(ez, dy, -(ey * dz)), gy = std::fmaf(ex, dz, -(ez * dx)), gz = std::fmaf(ey, dx, -(ex * dy));
        tied_unit(gx, gy, gz);
        v2[0] = ex, v2[1] = ey, v2[2] = ez;
        v0[0] = gx, v0[1] = gy, v0[2] = gz;
    } else {
        // e = d x row 2, g = e x d: row 0 = e, row 2 = g
        f32 ex = std::fmaf(r2z, dy, -(r2y * dz)), ey = std::fmaf(r2x, dz, -(r2z * dx)), ez = std::fmaf(r2y, dx, -(r2x * dy));
        tied_unit(ex, ey, ez);
        f32 gx = std::fmaf(ey, dz, -(ez * dy)), gy = std::fmaf(ez, dx, -(ex * dz)), gz = std::fmaf(ex, dy, -(ey * dx));
        tied_unit(gx, gy, gz);
        v2[0] = gx, v2[1] = gy, v2[2] = gz;
        v0[0] = ex, v0[1] = ey, v0[2] = ez;
    }
    // the centre point (+ the offset +0xd0) brought toward h
    const engine::Vec4 q0 = tied_carried(c);
    const engine::Vec4 qb{q0.x + f32(f(c, 0xd0)), q0.y + f32(f(c, 0xd4)), q0.z + f32(f(c, 0xd8)), q0.w + f32(f(c, 0xdc))};
    engine::Vec4 tp;
    tied_point_along2(&tp, c, qb, h);
    const engine::Vec4 q = tied_carried(c);
    const engine::Vec4 r3 = vec_at(c + 0x80);
    const f32 reach = f(t, 0xc);
    const f32 ux = p.x - q.x, uy = p.y - q.y, uz = p.z - q.z;
    const f32 ax = ux - r3.x, ay = uy - r3.y, az = uz - r3.z;
    const f32 vx = (tp.x + ax) - h.x, vy = (tp.y + ay) - h.y, vz = (tp.z + az) - h.z;
    engine::Vec4 from = r3;
    f32 w3 = f(c, 0x130);   // (the PS3's row 3 of the rotation, all four words; only rows 0..2 are read)
    if (!(std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy))) <= reach)) {
        const f32 uw = p.w - q.w;
        const f32 aw = uw - r3.w;
        const f32 hx = tp.x - h.x, hy = tp.y - h.y, hz = tp.z - h.z;
        if (reach >= std::sqrt(std::fmaf(hz, hz, std::fmaf(hx, hx, hy * hy)))) {
            // onto the reach along v (its w by the raw difference)
            f32 nx = vx, ny = vy, nz = vz;
            tied_unit(nx, ny, nz);
            const f32 vw = (tp.w + aw) - h.w;
            from.x = ux - (std::fmaf(reach, nx, h.x) - tp.x);
            from.y = uy - (std::fmaf(reach, ny, h.y) - tp.y);
            from.z = uz - (std::fmaf(reach, nz, h.z) - tp.z);
            from.w = uw - (std::fmaf(vw, reach, h.w) - tp.w);
        } else {
            // out of reach: per component only the part (u - row 3) and (u - offset) share in sign
            const f32 bv[4] = {ux - f32(f(c, 0xd0)), uy - f32(f(c, 0xd4)), uz - f32(f(c, 0xd8)), uw - f32(f(c, 0xdc))};
            const f32 av[4] = {ax, ay, az, aw};
            f32 o[4];
            for (int i = 0; i < 4; ++i) {
                const f32 pos = tied_min(tied_max0(av[i]), tied_max0(bv[i]));
                const f32 neg = tied_min(tied_max0(-av[i]), tied_max0(-bv[i]));
                o[i] = pos - neg;
                if (i == 3) w3 = pos;
            }
            from.x = ux - o[0], from.y = uy - o[1], from.z = uz - o[2], from.w = uw - o[3];
        }
    }
    engine::Mat4 xf;
    const f32 rows[16] = {v0[0], v0[1], v0[2], 0.0f, dx, dy, dz, 0.0f, v2[0], v2[1], v2[2], 0.0f, w3, w3, w3, w3};
    for (int i = 0; i < 16; ++i) xf.m[i] = rows[i];
    actor_place_smooth2(rate, c, from, p, &xf);
}

// @gow2 000ac230  (GOW1 creature_rope_update 0x92c74, src/gow1/rope/creature_grab.cpp; GOW2: the held rope from
// slot 7, the distance +0x314, the anchor +0x31c) the hold kept on the rope: its anchor moved to the hold's distance
// (the distance it got kept), the rope updated (its slot 2). Checked against the asm.
void creature_rope_update2(u8* c) {
    auto* r = reinterpret_cast<rope::SkinnedRope*>(p8(engine::vcall<u32>(c, 7)));
    if (!r) return;
    f(c, 0x314) = rope::rope_anchor_move(r, s32(u32(w(c, 0x31c))), f32(f(c, 0x314)));
    engine::vcall<void>(r, 2);
}

// @gow2 000abb0c  (new in GOW2; the rope climb's hold, called from 0xacebc) with +0x16c 0x200000 the hold time
// (0x577b84 +0) counts up by rate. Only on the grab press (+0x3a8 bit 1) and not with +0x16c 0x40:
//  - holding (+0x16c 0x20): with 0x200000 only after 0.5 of hold time, the creature lets go (lands, how 2) when every
//    playing move (hit volumes +0x1c0 list) has its +0x6c -> +4 bit 8 (or none plays);
//  - else, with a rope (slot 7) and over 0.5 of hold time, the swing starts: the 0.1 / 1.11111 blend (+0x148 /
//    +0x14c), +0x16c 0x80000, the swing speeds (+0x2d4 / +0x2d8 = the template's +0x100 / +0x104 * 16). Of the rope's
//    side axes (its +0x18 row v, v x up; both signs: -v, -c, v, c; the rope tweaks' +0x3c byte: 0 all four, 1 the
//    even ones, else the odd ones) the one most along d (`a`'s xyz, negated when a.w is not 0) becomes row 2 and the
//    one before it row 0; the velocity = +0x2d4 * row 1 - +0x2d8 * row 2, and the rope's anchor (+0x31c) is pushed by
//    min(+0x314 / 4, 1) * -5 * the velocity. Then it is landed (0x99d60), +0x340 / +0x344 cleared, +0x16c bit 1 set,
//    +0x320 0.25, and the result is +0xc0 instead of b.
// The result is b otherwise. Checked against the asm.
engine::Vec4* creature_rope_hold2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 a, engine::Vec4 b) {
    RopeSearch2& g = g_00577b84;
    if (u32(w(c, 0x16c)) & 0x200000) g._00 = rate + f32(g._00);
    engine::Vec4 res = b;
    const u32 s = w(c, 0x16c);
    if ((u32(w(c, 0x3a8)) & 1) && !(s & 0x40)) {
        if (s & 0x20) {
            if (!(s & 0x200000) || f32(g._00) > 0.5f) {   // (0x53acac)
                u8* hv = p8(u32(w(c, 0x1c0)));
                u8* head = hv + 0xa8;
                u32 all = 8;
                for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0))))
                    all &= *(p8(u32(w(p8(u32(w(n, 8))), 0x6c))) + 4);
                if (all) creature_land2(c, rate, 2);
            }
        } else if (u8* r = p8(engine::vcall<u32>(c, 7)); r && f32(g._00) > 0.5f) {
            f(c, 0x148) = 0.1f;        // (0x53ac90)
            f(c, 0x14c) = 1.11111f;    // (0x53acb0)
            w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
            f(c, 0x2d4) = f32(f(p8(u32(w(c, 0x3ac))), 0x100)) * 16.0f;   // (0x53acb4)
            f(c, 0x2d8) = f32(f(p8(u32(w(c, 0x3ac))), 0x104)) * 16.0f;
            const engine::Vec4 v = vec_at(r + 0x18);
            // c = v x (0, 1, 0), as the PS3 forms it (the 0 products kept)
            const f32 cx = v.y * 0.0f - v.z;
            const f32 cy = std::fmaf(v.z, 0.0f, -(v.x * 0.0f));
            const f32 cz = v.x - v.y * 0.0f;
            const engine::Vec4 axes[4] = {{-v.x, -v.y, -v.z, -v.w}, {-cx, -cy, -cz, -0.0f}, v, {cx, cy, cz, 0.0f}};
            const u8 mode = *(p8(u32(w(r, 0x2b8))) + 0x3c);
            const s32 step = mode == 0 ? 1 : 2;
            const s32 first = (mode == 0 || mode == 1) ? 0 : 1;
            f32 dx = a.x, dy = a.y, dz = a.z;
            if (a.w != 0.0f) dx = -dx, dy = -dy, dz = -dz;
            s32 best = first;
            f32 most = -1.0f;   // (0x53acbc)
            for (s32 i = first; i <= 3; i += step) {
                const engine::Vec4& e = axes[i];
                const f32 dot = std::fmaf(dz, e.z, std::fmaf(dx, e.x, dy * e.y));
                if (!(most >= dot)) {
                    most = dot;
                    best = i;
                }
            }
            const engine::Vec4& r0 = axes[(best - 1) & 3];
            const engine::Vec4& r2 = axes[best];
            f(c, 0x50) = r0.x, f(c, 0x54) = r0.y, f(c, 0x58) = r0.z, f(c, 0x5c) = r0.w;
            f(c, 0x70) = r2.x, f(c, 0x7c) = r2.w, f(c, 0x74) = r2.y, f(c, 0x78) = r2.z;
            const f32 k4 = f(c, 0x2d4), k8 = f(c, 0x2d8);
            const f32 vx = std::fmaf(k4, f(c, 0x60), -f32(f(c, 0x70)) * k8);
            const f32 vy = std::fmaf(k4, f(c, 0x64), -f32(f(c, 0x74)) * k8);
            const f32 vz = std::fmaf(k4, f(c, 0x68), -f32(f(c, 0x78)) * k8);
            const f32 vw = std::fmaf(k4, f(c, 0x6c), -f32(f(c, 0x7c)) * k8);
            f(c, 0xe0) = vx, f(c, 0xe4) = vy, f(c, 0xe8) = vz, f(c, 0xec) = vw;
            f32 t = f32(f(c, 0x314)) * 0.25f;   // (0x53acc0)
            if (!(t <= 1.0f)) t = 1.0f;
            const engine::Vec4 push{t * (-vx * 5.0f), t * (-vy * 5.0f), t * (-vz * 5.0f), t * (-vw * 5.0f)};   // (0x53acc4)
            rope::rope_set_anchor(reinterpret_cast<rope::SkinnedRope*>(r), u32(s32(u32(w(c, 0x31c)))), push);
            creature_land2(c);
            w(c, 0x344) = 0u;
            w(c, 0x340) = 0u;
            w(c, 0x16c) = u32(w(c, 0x16c)) | 1u;
            f(c, 0x320) = 0.25f;
            res = vec_at(c + 0xc0);
        }
    }
    *out = res;
    return out;
}

void creature_drop_rope2(u8* c, u32 stand);   // 0xac2cc (creature2.cpp)
void creature_rope_hang2(u8* c);              // 0xac078 (creature2.cpp)
engine::Vec4* creature_rope_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 p);   // 0xab66c (creature_step2.cpp)

// @gow2 000acebc  (GOW1 creature_rope_climb 0x93e44, src/gow1/rope/creature_climb.cpp, reworked) the climb on a rope
// (each update with +0x168 0x400; d the wanted move, face the stick, push the moves' own displacement). No rope (slot
// 7): +0x364 0x8000 cleared, the result 0. +0x26c 0, +0x270 -1. The hold's distance (+0x314) moves along the rope (kept
// 0.25 .. its length - 0.25):
//  - held from both ends (+0x16c 0x40): +0x2d8 eased to the template's +0x120 * 16 (rate +0x124 * 16), +0x2d0 / +0x2d4 0;
//  - else (+0x2d0 cleared) on a rope held from below (+0x16c 0x20) by d against row 2 when the playing move (+0x1c0 ->
//    +0xb0) is none or has its +0x6c -> +5 bit 8 and d.w is over 0.25 (turning the creature round, +0x368 0x400 flipped,
//    when d points behind it; +0x2d8 by the template's +0x11c / +0x118), otherwise by the move's push against row 2 / 16;
//    with +0x16c 0x10 or +0x364 0x100 by the stick (+0x2d4: the template's +0xfc / +0xf8; +0x364 0x100, set by pushing up
//    hard with +0x36c 0x4000, runs it to +0x10c at +0x110 a second while held, back to 0 at +0x114, clearing the bit;
//    +0x368 0x100 = the stick was let go, no move); else it stays. The step is eased by how straight the rope runs (the
//    cosine to the fourth), the lower end 0.5 with +0x16c 0x10.
// Then the creature hangs from the hold (+0x124 below it, the result +0x134 up along row 1; the velocity the move over
// the rate unless +0x364 0x8000) and turns: along the rope with +0x16c 0x20 / 0x40 (+0x368 0x400 flips it); else, without
// +0x364 0x100, to the side around the rope nearest its row 2 (the tweaks' +0x3c byte as in creature_rope_hold2), stepped
// round by the stick's sideways push or, two-sided kinds, to the side most against d (each turn: +0x148 / +0x14c = 0.1 /
// 1.11111, +0x16c 0x80000) while +0x148 is 1 and +0x368 0x100 is clear. With the rope's +0x2b0 -> +4 bit 4 and above its
// end it hangs on (creature_rope_hang2, creature_rope_hold2, creature_rope_step2 by the velocity); else it lands (how 2,
// velocity 0). Out of +0x168 0x400 it lets go (creature_drop_rope2, +0x318 0, the turn marks). GOW1's swing is not here
// (GOW2 starts it in creature_rope_hold2). Checked against the asm.
engine::Vec4* creature_rope_climb2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 face, engine::Vec4 push) {
    u8* r = p8(engine::vcall<u32>(c, 7));
    if (!r) {
        w(c, 0x364) = u32(w(c, 0x364)) & ~0x8000u;
        *out = engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f};
        return out;
    }
    auto* rope = reinterpret_cast<rope::SkinnedRope*>(r);
    auto turn_mark = [c] {
        f(c, 0x148) = 0.1f;                                  // (0x53ac90)
        f(c, 0x14c) = std::bit_cast<f32>(0x3f8e38dau);       // (0x53acb0)
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x80000u;
    };
    auto norm3 = [](f32& x, f32& y, f32& z) {   // the PS3's order: y*y, then x, then z
        const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            z = z * inv, x = x * inv, y = y * inv;
        }
    };
    w(c, 0x26c) = 0u;
    w(c, 0x270) = 0xffffffffu;
    const f32 end = f32(f(r, 0x58)) - 0.25f;
    u8* tpl = p8(w(c, 0x3ac));

    if (u32(w(c, 0x16c)) & 0x40) {
        // held from both ends: slide by +0x2d8
        f(c, 0x2d0) = 0.0f;
        f(c, 0x2d4) = 0.0f;
        const f32 up = rate * (f32(f(tpl, 0x124)) * 16.0f);
        f(c, 0x2d8) = engine::ease_speed(f32(f(tpl, 0x120)) * 16.0f, f(c, 0x2d8), up, up, 0.0f);
        f32 dd = rate * (f32(f(c, 0x2d8)) * 0.0625f);
        if (!(u32(w(c, 0x368)) & 0x400)) dd = -dd;
        f32 v = dd + f32(f(c, 0x314));
        if (!(v > 0.25f)) v = 0.25f;
        if (!(v < end)) v = end;
        f(c, 0x314) = v;
    } else {
        const f32 old_y = f(c, 0x2d4);
        w(c, 0x2dc) = 0u, w(c, 0x2d0) = 0u, w(c, 0x2d8) = 0u, w(c, 0x2d4) = 0u;
        const u32 s = w(c, 0x16c);
        enum { kStick, kBelow, kStay } how;
        if (s & 0x20) how = kBelow;
        else if (s & 0x10) how = kStick;
        else if (u32(w(c, 0x364)) & 0x100) how = kStick;
        else how = kStay;

        if (how != kStay) {
            f32 delta;
            if (how == kBelow) {
                u8* mv = p8(w(p8(w(c, 0x1c0)), 0xb0));
                const bool flag8 = !mv || (*(p8(w(mv, 0x6c)) + 5) & 8);
                if (flag8 && !(d.w <= 0.25f)) {
                    f32 k = d.w * -std::fmaf(d.z, f(c, 0x78), std::fmaf(d.x, f(c, 0x70), d.y * f32(f(c, 0x74))));
                    if (k < 0.0f) {
                        // d points behind it: turn round
                        for (u32 i = 0; i < 4; ++i) {
                            f(c, 0x70 + i * 4) = -f32(f(c, 0x70 + i * 4));
                            f(c, 0x50 + i * 4) = -f32(f(c, 0x50 + i * 4));
                        }
                        const f32 r2x = f(c, 0x70), r2y = f(c, 0x74), r2z = f(c, 0x78);
                        const f32 r0x = f(c, 0x50), r0y = f(c, 0x54), r0z = f(c, 0x58);
                        f32 uy = std::fmaf(r2z, r0x, -(r2x * r0z));
                        f32 ux = std::fmaf(r2y, r0z, -(r2z * r0y));
                        f32 uz = std::fmaf(r2x, r0y, -(r2y * r0x));
                        norm3(ux, uy, uz);
                        f(c, 0x60) = ux, w(c, 0x6c) = 0u, f(c, 0x64) = uy, f(c, 0x68) = uz;
                        w(c, 0x368) = u32(w(c, 0x368)) ^ 0x400u;
                        k = -k;
                        turn_mark();
                    }
                    f(c, 0x2d8) = foe::snap_min_size(k * f32(f(tpl, 0x11c)) * 16.0f, f32(f(tpl, 0x118)) * 16.0f);
                    delta = rate * (f32(f(c, 0x2d8)) * 0.0625f);
                } else {
                    // the move's own push along row 2
                    delta = std::fmaf(push.z, f(c, 0x78), std::fmaf(push.x, f(c, 0x70), push.y * f32(f(c, 0x74)))) *
                            -0.0625f;   // (0x53acf4)
                }
                if (!(u32(w(c, 0x368)) & 0x400)) delta = -delta;
            } else {
                // the stick
                const f32 vert = -(face.y * face.w);
                if (std::fabs(vert) < 0.1f && !(std::fabs(face.w * face.x) >= 0.1f))
                    w(c, 0x368) = u32(w(c, 0x368)) & ~0x100u;
                delta = 0.0f;
                if (!(u32(w(c, 0x368)) & 0x100)) {
                    if ((u32(w(c, 0x36c)) & 0x4000) && !(u32(w(c, 0x364)) & 0x100) && !(vert <= 0.8f)) {
                        w(c, 0x364) = u32(w(c, 0x364)) | 0x100u;
                        w(c, 0x2d4) = 0u;
                    }
                    if (!(u32(w(c, 0x364)) & 0x100)) {
                        f(c, 0x2d4) = foe::snap_min_size(vert * f32(f(tpl, 0xfc)) * 16.0f, f32(f(tpl, 0xf8)) * 16.0f);
                    } else {
                        const f32 hi = f32(f(tpl, 0x10c)) * 16.0f;
                        f32 v;
                        if (vert > 0.8f) {   // (0x53ace4)
                            v = std::fmaf(rate, f32(f(tpl, 0x110)) * 16.0f, old_y);
                            if (v <= 0.0f) v = 0.0f;
                            if (!(v < hi)) v = hi;
                        } else {
                            v = std::fmaf(rate, f32(f(tpl, 0x114)) * -16.0f, old_y);
                            if (v <= 0.0f) v = 0.0f;
                            if (!(v < hi)) v = hi;
                            if (v == 0.0f) w(c, 0x364) = u32(w(c, 0x364)) & ~0x100u;
                        }
                        f(c, 0x2d4) = v;
                    }
                    delta = rate * (f32(f(c, 0x2d4)) * 0.0625f);
                }
            }
            // ease the hold along the rope by how straight it runs
            engine::Vec4 top, here, next;
            rope::rope_point_at(&top, rope, 0.0f);
            rope::rope_point_at(&here, rope, f(c, 0x314));
            const f32 lo = (u32(w(c, 0x16c)) & 0x10) ? 0.5f : 0.25f;
            f32 t = delta + f32(f(c, 0x314));
            const f32 hi = end - 0.01f;   // (0x53acec)
            if (!(lo < t)) t = lo;
            const f32 target = (t >= hi) ? hi : t;
            rope::rope_point_at(&next, rope, target);
            f32 ax = here.x - top.x, ay = here.y - top.y, az = here.z - top.z;
            norm3(ax, ay, az);
            f32 bx = next.x - here.x, by = next.y - here.y, bz = next.z - here.z;
            norm3(bx, by, bz);
            f32 k = std::fmaf(bz, az, std::fmaf(ax, bx, ay * by));
            k = k * k;
            k = k * k;
            const f32 dist = f(c, 0x314);
            f(c, 0x314) = std::fmaf(k, target - dist, dist);
        }
    }

    // hang from the hold
    creature_rope_update2(c);
    engine::Vec4 p;
    rope::rope_point_at(&p, rope, f(c, 0x314));
    const f32 sy = f(c, 0x124);
    const f32 qx = p.x - sy * f32(f(c, 0x60)), qy = p.y - sy * f32(f(c, 0x64));
    const f32 qz = p.z - sy * f32(f(c, 0x68)), qw = p.w - sy * f32(f(c, 0x6c));
    const f32 ly = f(c, 0x134);
    f32 rx, ry, rz, rw;
    if (u32(w(c, 0x364)) & 0x8000) {
        f(c, 0xe0) = 0.0f, f(c, 0xec) = 0.0f, f(c, 0xe4) = 0.0f, f(c, 0xe8) = 0.0f;
        rx = std::fmaf(ly, f(c, 0x60), qx);
        ry = std::fmaf(ly, f(c, 0x64), qy);
        rz = std::fmaf(ly, f(c, 0x68), qz);
        rw = std::fmaf(ly, f(c, 0x6c), qw);
    } else {
        const f32 inv = 1.0f / rate;
        f(c, 0xe0) = (qx - f32(f(c, 0x80))) * inv;
        f(c, 0xe4) = (qy - f32(f(c, 0x84))) * inv;
        f(c, 0xe8) = (qz - f32(f(c, 0x88))) * inv;
        f(c, 0xec) = (qw - f32(f(c, 0x8c))) * inv;
        rx = std::fmaf(ly, f(c, 0x60), f(c, 0x80));
        ry = std::fmaf(ly, f(c, 0x64), f(c, 0x84));
        rz = std::fmaf(ly, f(c, 0x68), f(c, 0x88));
        rw = std::fmaf(ly, f(c, 0x6c), f(c, 0x8c));
    }

    // turn
    const u32 st = w(c, 0x16c);
    if ((st & 0x20) || (st & 0x40)) {
        // along the rope
        engine::Vec4 a;
        rope::rope_point_at(&a, rope, f32(f(c, 0x314)) + 0.25f);
        f32 x = a.x - p.x, y = 0.0f, z = a.z - p.z, wv = a.w - p.w;
        if (const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, 0.0f))); len != 0.0f) {
            const f32 inv = 1.0f / len;
            z = z * inv, x = x * inv, y = inv * 0.0f;
        }
        if (u32(w(c, 0x368)) & 0x400) x = -x, y = -y, z = -z, wv = -wv;
        f(c, 0x70) = x, f(c, 0x7c) = wv, f(c, 0x78) = z, f(c, 0x74) = y;
        const f32 r1x = f(c, 0x60), r1y = f(c, 0x64), r1z = f(c, 0x68);
        f32 oy = std::fmaf(x, r1z, -(z * r1x));
        f32 ox = std::fmaf(z, r1y, -(y * r1z));
        f32 oz = std::fmaf(y, r1x, -(x * r1y));
        norm3(ox, oy, oz);
        f(c, 0x50) = ox, f(c, 0x54) = oy, w(c, 0x5c) = 0u, f(c, 0x58) = oz;
    } else if (!(u32(w(c, 0x364)) & 0x100)) {
        // to a side around the rope
        const engine::Vec4 v = vec_at(r + 0x18);
        const f32 cx = v.y * 0.0f - v.z;
        const f32 cy = std::fmaf(v.z, 0.0f, -(v.x * 0.0f));
        const f32 cz = v.x - v.y * 0.0f;
        const engine::Vec4 axes[4] = {{-v.x, -v.y, -v.z, -v.w}, {-cx, -cy, -cz, -0.0f}, v, {cx, cy, cz, 0.0f}};
        const u8 mode = *(p8(u32(w(r, 0x2b8))) + 0x3c);
        const s32 stride = mode == 0 ? 1 : 2;
        const s32 first = (mode == 0 || mode == 1) ? 0 : 1;
        const f32 r2x = f(c, 0x70), r2y = f(c, 0x74), r2z = f(c, 0x78);
        s32 best = first;
        f32 most = -1.0f;   // (0x53acbc)
        for (s32 i = first; i <= 3; i += stride) {
            const f32 dot = std::fmaf(r2z, axes[i].z, std::fmaf(r2x, axes[i].x, r2y * axes[i].y));
            if (!(most >= dot)) {
                most = dot;
                best = i;
            }
        }
        if (!(u32(w(c, 0x368)) & 0x100) && f32(f(c, 0x148)) == 1.0f) {
            if (stride == 2) {
                s32 to = first;
                f32 m2 = -1.0f;
                for (s32 i = first; i <= first + 2; i += 2) {
                    const f32 dot = std::fmaf(-d.z, axes[i].z, std::fmaf(-d.x, axes[i].x, -d.y * axes[i].y));
                    if (!(dot <= m2)) {
                        m2 = dot;
                        to = i;
                    }
                }
                if (best != to) {
                    best = to;
                    turn_mark();
                }
            } else {
                const f32 k = face.w * face.x;
                if (k > 0.5f || !(k >= -0.5f)) {   // (0x53acac / 0x53acf0)
                    best = (k < 0.0f ? best - stride : best + stride) & 3;
                    turn_mark();
                }
            }
        }
        const engine::Vec4& r0 = axes[(best - 1) & 3];
        const engine::Vec4& r2 = axes[best];
        f(c, 0x54) = r0.y, f(c, 0x50) = r0.x, f(c, 0x58) = r0.z, f(c, 0x5c) = r0.w;
        f(c, 0x70) = r2.x, f(c, 0x7c) = r2.w, f(c, 0x74) = r2.y, f(c, 0x78) = r2.z;
    }

    u8* sc = p8(u32(w(r, 0x2b0)));
    if ((u16(at<be<u16>>(sc, 4)) & 4) && !(f32(f(c, 0x314)) >= end)) {
        creature_rope_hang2(c);
        engine::Vec4 b, e;
        creature_rope_hold2(rate, &b, c, d, engine::Vec4{rx, ry, rz, rw});
        creature_rope_step2(rate, &e, c,
                            engine::Vec4{std::fmaf(rate, f(c, 0xe0), b.x), std::fmaf(rate, f(c, 0xe4), b.y),
                                         std::fmaf(rate, f(c, 0xe8), b.z), std::fmaf(rate, f(c, 0xec), b.w)});
        rx = e.x, ry = e.y, rz = e.z, rw = e.w;
    } else {
        w(c, 0xec) = 0u, w(c, 0xe0) = 0u, w(c, 0xe4) = 0u, w(c, 0xe8) = 0u;
        creature_land2(c, rate, 2);
    }
    if (!(u32(w(c, 0x168)) & 0x400)) {
        creature_drop_rope2(c, 0);
        w(c, 0x318) = 0u;
        turn_mark();
    }
    w(c, 0x364) = u32(w(c, 0x364)) & ~0x8000u;
    *out = engine::Vec4{rx, ry, rz, rw};
    return out;
}

// @gow2 000acabc  (GOW1 creature_rope_set_xform 0x93ae4, src/gow1/rope/creature_climb.cpp; GOW2: the held-from-below /
// frozen kinds are +0x16c bits 0x40 / 0x10 / 0x20, the rate passed on, the size.y lift through slot 13's object
// +0xdc) the creature placed on its rope at p: with one of those bits with its own transform; otherwise turned to the
// rope: row 1 the climb's up (0x577b84 +0x20, unit; .w kept), row 2 = row 0 x up and row 0 = up x row 2 (unit).
// (The PS3 passes row 3 as uy in all four words; actor_place_smooth2 reads rows 0..2 only.) Checked against the asm.
void creature_rope_place2(f32 rate, u8* c, engine::Vec4 p) {
    const u32 fl = w(c, 0x16c);
    if ((fl & 0x40) || (fl & 0x10) || (fl & 0x20)) {
        const engine::Mat4 xf = *reinterpret_cast<const engine::Mat4*>(c + 0x50);
        actor_place_smooth2(rate, c, vec_at(c + 0x80), p, &xf);
        return;
    }
    const RopeSearch2& g = g_00577b84;
    f32 ux = g.up.x, uy = g.up.y, uz = g.up.z;
    const f32 uw = g.up.w;
    if (const f32 len = std::sqrt(std::fmaf(uz, uz, std::fmaf(ux, ux, uy * uy))); len != 0.0f) {
        const f32 inv = 1.0f / len;
        uz = uz * inv, ux = ux * inv, uy = uy * inv;
    }
    const f32 m0 = f(c, 0x50), m1 = f(c, 0x54), m2 = f(c, 0x58);
    // A = row 0 x up
    f32 ay = std::fmaf(m2, ux, -(m0 * uz));
    f32 ax = std::fmaf(m1, uz, -(uy * m2));
    f32 az = std::fmaf(uy, m0, -(m1 * ux));
    if (const f32 len = std::sqrt(std::fmaf(az, az, std::fmaf(ax, ax, ay * ay))); len != 0.0f) {
        const f32 inv = 1.0f / len;
        az = az * inv, ax = ax * inv, ay = ay * inv;
    }
    // B = up x A
    f32 by = std::fmaf(uz, ax, -(az * ux));
    f32 bx = std::fmaf(uy, az, -(uz * ay));
    f32 bz = std::fmaf(ay, ux, -(uy * ax));
    if (const f32 len = std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, by * by))); len != 0.0f) {
        const f32 inv = 1.0f / len;
        bz = bz * inv, bx = bx * inv, by = by * inv;
    }
    f(p8(engine::vcall<u32>(c, 13)), 0xdc) = f32(f(c, 0x124));
    engine::Mat4 xf;
    const f32 rows[16] = {bx, by, bz, 0.0f, ux, uy, uz, uw, ax, ay, az, 0.0f, uy, uy, uy, uy};
    for (int i = 0; i < 16; ++i) xf.m[i] = rows[i];
    actor_place_smooth2(rate, c, vec_at(c + 0x80), p, &xf);
}

// @gow2 000b2064  (GOW1 creature_jump_face 0x98cc8, with GOW2's fields) the creature's transform from its jump: it
// looks along its forward row (-row 2 x / z / w * (+0x2d8 + 24)) with the height +0x2d4, or in the plunge (+0x364
// 0x2000) the y speed (falling, +0x168 without 0x100: * 0.4, not below -128), rolled by +0x348 * the template's
// +0x19c; slot 13's object lifted by half +0x124 (+0xdc), and the creature placed at p (eased from +0x80)
void creature_jump_face2(f32 rate, u8* c, engine::Vec4 p) {
    const f32 k = f32(f(c, 0x2d8)) + 24.0f;   // (0x53adf0)
    const f32 fw = f(c, 0x7c), fz = f(c, 0x78), fx = f(c, 0x70);
    f32 y;
    if (!(u32(w(c, 0x364)) & 0x2000)) {
        y = f(c, 0x2d4);
    } else if (u32(w(c, 0x168)) & 0x100) {
        y = f(c, 0xe4);
    } else {
        const f32 d = f32(f(c, 0xe4)) * 0.4f;   // (0x53ade8)
        y = d <= -128.0f ? -128.0f : d;         // (0x53adf4)
    }
    const engine::Vec4 eye{0.0f, 0.0f, 0.0f, 1.0f};
    const engine::Vec4 up{0.0f, 1.0f, 0.0f, 0.0f};
    const engine::Vec4 at{-fx * k, y, -fz * k, -fw * k};
    engine::Mat4 look, frame;
    engine::mat_look_at(&look, eye, at, up, f32(f(c, 0x348)) * f32(f(p8(w(c, 0x3ac)), 0x19c)), &frame);
    f(p8(engine::vcall<u32>(c, 13)), 0xdc) = f32(f(c, 0x124)) * 0.5f;   // (0x53addc)
    actor_place_smooth2(rate, c, vec_at(c + 0x80), p, &frame);
}

// @gow2 00099bec  the double jump started: +0x368 bit 2 set and bit 0 cleared, +0x16c 0x01000000 set; out of the
// plunge (+0x364 0x2000, then also +0x16c bit 0 cleared); the motion state 4 (in the air) with the stance 0x18 while
// +0x2d8 is inside (-16, 16), else 0x17; +0x15c the template's +0x78
void creature_double_jump2(u8* c) {
    w(c, 0x368) = u32(w(c, 0x368)) | 4u;
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x01000000u;
    const u32 m = w(c, 0x364);
    w(c, 0x368) = u32(w(c, 0x368)) & ~1u;
    if (m & 0x2000) {
        w(c, 0x364) = m & ~0x2000u;
        w(c, 0x16c) = u32(w(c, 0x16c)) & ~1u;
    }
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 4u;
    const f32 d = f(c, 0x2d8);
    const u16 st = (!(d <= -16.0f) && !(d >= 16.0f)) ? 0x18 : 0x17;   // (0x53a9e4 / 0x53a9dc)
    u8* ac = p8(w(c, 0x3b0));
    at<be<u16>>(ac, 0xd2) = st;
    w(ac, 0xd8) = 0u;
    f(c, 0x15c) = f(p8(w(c, 0x3ac)), 0x78);
}

// @gow2 000ae284  the creature let go of a wall onto its feet (motion 1, +0x15c 0): with +0x16c 0x200000 on a ground
// whose material (g_00576838) has flag 4, +0x16c = (+0x16c & 0xffffe80f) | 0x82 and the stance 0x36 (+0x368 0x1000) or
// 0x35; else the stance 0x37 and +0x368 0x10 off, 0x20 on. Then +0x364 0x4000, the settle +0x150 / +0x154 1 (+0x158 0),
// +0x16c 0x100000, the lean +0x2d0 and the velocity +0xe0 cleared. Checked against the asm.
void creature_wall_drop2(u8* c) {
    const u32 f16c = w(c, 0x16c);
    w(c, 0x15c) = 0u;
    w(c, 0x168) = (u32(w(c, 0x168)) & 0xffff0000u) | 1u;
    u8* ac = p8(u32(w(c, 0x3b0)));
    if ((f16c & 0x200000u) && (u32(w(p8(u32(w(c, 0x254)) + u32(g_00576838)), 0)) & 4u)) {
        w(c, 0x16c) = (f16c & 0xffffe80fu) | 0x82u;
        w(ac, 0xd8) = 0u;
        at<be<u16>>(ac, 0xd2) = (u32(w(c, 0x368)) & 0x1000u) ? 0x36 : 0x35;
    } else {
        w(ac, 0xd8) = 0u;
        at<be<u16>>(ac, 0xd2) = 0x37;
        w(c, 0x368) = (u32(w(c, 0x368)) & ~0x10u) | 0x20u;
    }
    w(c, 0x364) = u32(w(c, 0x364)) | 0x4000u;
    w(c, 0x158) = 0u;
    f(c, 0x154) = 1.0f;
    f(c, 0x150) = 1.0f;
    w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
    for (u32 i = 0; i < 4; ++i) f(c, 0x2d0 + 4 * i) = 0.0f;
    for (u32 i = 0; i < 4; ++i) f(c, 0xe0 + 4 * i) = 0.0f;
}

// @gow2 000aebdc  the jump command on a wall (+0x168 0x10 hanging / 0x20 climbing; from creature_jump_check2). Returns
// 1 when the wall move answers it itself, else 0 (most ways start the jump, 0x99d60, with the lean set first):
// - climbing without +0x16c 0x300: with +0x364 0x78 (a wall-run kind) the stance 0x25 / 0x26 / 0x27 / 0x28 (by bit 8 /
//   0x10 / 0x20 / 0x40), +0x340 / +0x344 0, +0x16c bit 0, +0x320 = g_0056bc90 +0x28, +0x364 0x4080 on and 0x78 off (1).
//   Else a side lean (|+0x2d0|) over half the template's +0xcc * 16: nothing (0). Pushing back (+0x2d8 < 0) off a wall
//   whose material (+0x258) lacks flag 0x80: lean z = template +0xdc * -16, +0x324 0.25, +0x368 0x10, turned round,
//   +0x340 / +0x344 0, +0x16c bit 0, +0x320 0.25, lean x 0 and y = template +0xd8 * 16, the jump (0). Not pushing back:
//   with +0x16c 0x400 the stance 0x4a (+0x364 0x4000, 1), else nothing (0);
// - otherwise the lean y = template +0x78 * 16; neither 0x10 nor 0x20 left: the jump (0). Climbing (0x20): with +0x16c
//   0x100 and lean z < 0 turned round first; +0x340 / +0x344 0 and the jump. Hanging (0x10): with +0x16c 0x08000000
//   that bit is dropped, the lean y 0, and a ground material (g_0057683c) with flag 0x2000 lets go (0xae284, 1); else
//   lean z >= 0: with +0x36c 0x10000 a ground lacking flag 0x400 (or none) lets go (1), one with it: lean y 0 (0);
//   without, +0x368 0x10, +0x324 5 and the lean z = 2 * 16 * 2 (row 1 . the flat back of row 2), clamped to 0..64,
//   the jump. Lean z < 0: a ground with flag 0x80: lean y 0 (0); else +0x368 0x10, +0x324 0.25, turned round, the jump.
// Checked against the asm.
s32 creature_wall_jump2(u8* c) {
    u8* tpl = p8(u32(w(c, 0x3ac)));
    u8* lean = c + 0x2d0;
    auto ground_flags = [&](u32 off) -> u32 {   // the material flags word of +off's material (g_0057683c), 0: none
        const u32 g = w(c, off);
        return g ? u32(w(p8(g + u32(g_0057683c)), 0)) : 0u;
    };
    const u32 f16c = w(c, 0x16c);
    if ((u32(w(c, 0x168)) & 0x20) && !(f16c & 0x300)) {
        const u32 m364 = w(c, 0x364);
        if (m364 & 0x78) {
            u8* ac = p8(u32(w(c, 0x3b0)));
            const u16 st = (m364 & 8) ? 0x25 : (m364 & 0x10) ? 0x26 : (m364 & 0x20) ? 0x27 : (m364 & 0x40) ? 0x28 : 0;
            if (st) {
                w(ac, 0xd8) = 0u;
                at<be<u16>>(ac, 0xd2) = st;
            }
            w(c, 0x344) = 0u;
            w(c, 0x340) = 0u;
            w(c, 0x16c) = u32(w(c, 0x16c)) | 1u;
            f(c, 0x320) = *reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28);
            w(c, 0x364) = (u32(w(c, 0x364)) | 0x4080u) & ~0x78u;
            return 1;
        }
        if (f32(f(tpl, 0xcc)) * 16.0f * 0.5f < std::fabs(f32(f(lean, 0)))) return 0;
        if (!(f32(f(lean, 8)) >= 0.0f)) {
            const u32 wall = w(c, 0x258);
            if (wall && (u32(w(p8(wall + u32(g_0057683c)), 0)) & 0x80)) return 0;
            f(lean, 8) = f32(f(tpl, 0xdc)) * -16.0f;
            f(c, 0x324) = 0.25f;
            w(c, 0x368) = u32(w(c, 0x368)) | 0x10u;
            creature_turn_around2(c);
            w(c, 0x340) = 0u;
            w(c, 0x344) = 0u;
            w(c, 0x16c) = u32(w(c, 0x16c)) | 1u;
            f(c, 0x320) = 0.25f;
            w(lean, 0) = 0u;
            f(lean, 4) = f32(f(p8(u32(w(c, 0x3ac))), 0xd8)) * 16.0f;
            creature_land2(c);
            return 0;
        }
        if (!(f16c & 0x400)) return 0;
        u8* ac = p8(u32(w(c, 0x3b0)));
        f(ac, 0xd8) = 0.0f;
        at<be<u16>>(ac, 0xd2) = 0x4a;
        w(c, 0x364) = u32(w(c, 0x364)) | 0x4000u;
        return 1;
    }
    f(lean, 4) = f32(f(tpl, 0x78)) * 16.0f;
    const u32 st = w(c, 0x168);
    if (st & 0x30) {
        if (!(st & 0x10)) {
            if ((u32(w(c, 0x16c)) & 0x100) && f32(f(lean, 8)) < 0.0f) creature_turn_around2(c);
            w(c, 0x344) = 0u;
            w(c, 0x340) = 0u;
        } else if (u32(w(c, 0x16c)) & 0x08000000u) {
            w(lean, 4) = 0u;
            w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x08000000u;
            if (ground_flags(0x254) & 0x2000) {
                creature_wall_drop2(c);
                return 1;
            }
            return 0;
        } else if (f32(f(lean, 8)) >= 0.0f) {
            if (u32(w(c, 0x36c)) & 0x10000) {
                if (!w(c, 0x254) || !(ground_flags(0x254) & 0x400)) {
                    creature_wall_drop2(c);
                    return 1;
                }
                f(lean, 4) = 0.0f;
                return 0;
            }
            w(c, 0x368) = u32(w(c, 0x368)) | 0x10u;
            f(c, 0x324) = 5.0f;
            u8* m = c + 0x50;
            f32 bx = -f32(f(m, 0x20)), bz = -f32(f(m, 0x28)), by = 0.0f;
            const f32 len = std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, 0.0f)));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                bz = bz * inv;
                bx = bx * inv;
                by = inv * 0.0f;
            }
            const f32 dot = std::fmaf(f32(f(m, 0x18)), bz, std::fmaf(f32(f(m, 0x10)), bx, f32(f(m, 0x14)) * by));
            const f32 z = (dot + dot) * 16.0f;
            if (z <= 0.0f) f(lean, 8) = 0.0f;
            else if (z < 32.0f) f(lean, 8) = z + z;
            else f(lean, 8) = 64.0f;   // (NaN too, as the asm)
        } else {
            if (ground_flags(0x254) & 0x80) {
                f(lean, 4) = 0.0f;
                return 0;
            }
            w(c, 0x368) = u32(w(c, 0x368)) | 0x10u;
            f(c, 0x324) = 0.25f;
            creature_turn_around2(c);
        }
    }
    creature_land2(c);
    return 0;
}

// @gow2 0009a1e8  (GOW1 creature_check_ledge 0x85450, src/gow1/rope/bar_soldier.cpp) the jump command (+0x3a8 bit 0)
// taken by the steer: a fast fall from a wall (+0x168 4) first lands it (how 3). Under water (+0x168 0x800) on a
// ground without flag 0x200 it stands (how 0) with the swim-up stance 0x6e (returns 1); on a wall (0x30) the wall
// jump (0xaebdc) answers. On the ground (1, 0x80, or just off it: 8 with +0x368 1 and under 0.1 s in the air +0x33c)
// with every move allowing it (record byte 4 flag 8) the jump starts: +0x2d4 = template +0x78 * 16 (0xdf224 for the
// player's 0x80 / 0x4000 jumps) and 0x99d60. In the air with +0x36c 0x100 and a fall speed between the template's
// +0x84 and +0x80 (* 16) the double jump: up at +0x7c * 16 (0x99bec), the time scale back to 1.
s32 creature_jump_check2(f32 rate, u8* c) {
    u8* tpl = p8(u32(w(c, 0x3ac)));
    if ((u32(w(c, 0x168)) & 4) && f32(f(c, 0xe4)) < f32(f(tpl, 0x88)) * 16.0f) creature_land2(c, rate, 3);
    if (!(u32(w(c, 0x3a8)) & 1)) return 0;
    const u32 st = w(c, 0x168);
    if (st & 0x800) {
        if (u32(w(p8(u32(w(c, 0x254))), u32(g_0057683c))) & 0x200) return 0;
        creature_land2(c, rate, 0);
        u8* anim = p8(u32(w(c, 0x3b0)));
        w(anim, 0xd8) = 0;
        at<be<u16>>(anim, 0xd2) = 0x6e;
        return 1;
    }
    if (st & 0x30) return creature_wall_jump2(c);
    bool ground = (st & 1) || (st & 0x80) ||
                  ((st & 8) && (u32(w(c, 0x368)) & 1) && f32(f(c, 0x33c)) < 0.1f);   // (0x53aa00)
    if (ground) {
        u8* head = p8(u32(w(c, 0x1c0))) + 0xa8;
        u8* n = p8(u32(w(head, 0)));
        if (n != head) {
            u8 ok = 8;
            for (; n != head; n = p8(u32(w(n, 0)))) ok &= p8(u32(w(p8(u32(w(n, 8))), 0x6c)))[4];
            if (ok == 0) ground = false;
        }
    }
    if (ground) {
        f(c, 0x2d4) = f32(f(tpl, 0x78)) * 16.0f;
        if ((u32(w(c, 0x16c)) & 0x200000) && ((u32(w(c, 0x168)) & 0x80) || (u32(w(c, 0x368)) & 0x4000)))
            hero_ledge_land2(p8(u32(w(c, 0x3c8))), c);
        creature_land2(c);
        return 0;
    }
    if ((u32(w(c, 0x36c)) & 0x100) && !(u32(w(c, 0x368)) & 4) && ((st & 4) || (st & 8))) {
        const f32 vy = f(c, 0xe4);
        if (vy < f32(f(tpl, 0x80)) * 16.0f && f32(f(tpl, 0x84)) * 16.0f < vy) {
            f(c, 0xe4) = 0.0f;
            const f32 k = f(tpl, 0x7c);
            const f32 t = (k * 0.0f) * 16.0f;
            f(c, 0xe4) = k * 16.0f + 0.0f;
            f(c, 0xec) = t + f32(f(c, 0xec));
            f(c, 0xe0) = t + f32(f(c, 0xe0));
            f(c, 0xe8) = t + f32(f(c, 0xe8));
            creature_double_jump2(c);
            u8* hv = p8(u32(w(c, 0x1c0)));
            f(hv, 0x34) = 1.0f;
            f(hv, 0x3c) = 0.0f;
            f(hv, 0x38) = 1.0f;
        }
    }
    return 0;
}

// @gow2 000b0a88  (GOW1 creature_wall_move 0x972ec, src/gow1/rope/creature_wall.cpp; GOW2's fields and wall frame) the
// steered move on a wall (+0x168 0x10 / 0x20 with a steering move; d the stick, w its reach; face y * w the climb's
// push on a slippery wall; off the point to move by). The lean +0x2d0 x / y restart at 0 (y kept as y0):
//  - hanging (+0x168 0x10), not +0x16c 0x400 / 0x08000000: x = +-the template's +0xc0 * 16 by the stick along row 0
//    (0 within 0.0001), +0x368 0x1000 set when x > 0, cleared when x < 0; `fwd` = the stick against row 2;
//  - else `fwd` = the stick along row 1 (up the wall), and
//    - on a ladder (+0x16c 0x400): the push `fwd` (with +0x16c 0x200000 on a material with flag 0x20: face y * w)
//      moves y: with +0x36c 0x2000 (not on a material with flag 0x40) a push below -the template's +0xe8 while
//      y0 < -16 starts the slide down (+0x364 0x100, y kept); sliding, y follows y0 by +0xf0 * -16 per rate
//      (pushing down) or +0xf4 * 16 (otherwise; it ends once y is over +0xe4 * -16), between +0xec * -16 and 0;
//      else y = +-the template's +0xe4 * 16;
//    - along a ledge (+0x16c 0x300): x = +-the template's +0xc4 * 16 by the push along row 0;
//    - on a wall: y = fwd * +0xd0 * 16 and x = the push along row 0 * +0xcc * 16, scaled to a length between the
//      template's +0xc8 * 16 and +0xd0 * 16 when over 0.1; x only without +0x364 0x20 / 0x40, y only without
//      +0x364 8 / 0x10.
// The lean z: with +0x16c 0x200 the template's +0xdc * 16 pushing back (fwd < 0), else 0; otherwise fwd * +0xdc * 16,
// or +0xdc * -16 pushing back. Velocity y is cleared; a jump (+0x36c 0x80, not +0x16c 0x8000, creature_jump_check2)
// takes over with the point moved plainly. Otherwise the velocity is x along row 0 plus y along row 1, the point
// moves at the animation rate (+0x1c0 +0x34), +0x26c / +0x270 = 0 / -1, and steps through creature_wall_catch2
// (+0x36c 1, not +0x16c 0x8000), then creature_move_to2 (+0x364 0x4000; snap unless +0x364 0x20000) or
// creature_jump_ground_step2 (+0x36c 8) and creature_step2 (then 0xa4b84 with +0x36c 0x40000). Checked against
// the asm.
engine::Vec4* creature_wall_move2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 face,
                                  engine::Vec4 off) {
    u8* tpl = p8(w(c, 0x3ac));
    auto t16 = [&](u32 o) { return f32(f(p8(w(c, 0x3ac)), o)) * 16.0f; };
    w(c, 0x2d0) = 0u;
    const f32 y0 = f(c, 0x2d4);
    w(c, 0x2d4) = 0u;
    // +-v by the sign of s (0 within 0.0001; a NaN gives -v)
    auto signed_by = [](f32 s, f32 v) {
        if (!(s >= -0.0001f)) return -v;   // (0x53ad1c)
        if (s > 0.0001f) return v;         // (0x53ad20)
        return 0.0f;
    };
    // the stick along row 0
    auto side = [&] { return d.w * std::fmaf(d.z, f(c, 0x58), std::fmaf(d.x, f(c, 0x50), d.y * f32(f(c, 0x54)))); };
    auto mat_flags = [c]() -> u32 {
        const u32 mat = w(c, 0x258);
        return mat ? u32(*ptr<be<u32>>(mat + u32(g_0057683c))) : 0u;
    };
    f32 fwd;
    if (u32(w(c, 0x168)) & 0x10) {
        fwd = d.w * std::fmaf(d.z, -f32(f(c, 0x78)), std::fmaf(d.y, -f32(f(c, 0x74)), -(f32(f(c, 0x70)) * d.x)));
        const u32 s = w(c, 0x16c);
        if (!(s & 0x400) && !(s & 0x08000000)) {
            const f32 x = signed_by(side(), f32(f(tpl, 0xc0)) * 16.0f);
            f(c, 0x2d0) = x;
            if (!(x <= 0.0f)) w(c, 0x368) = u32(w(c, 0x368)) | 0x1000u;
            else if (x < 0.0f) w(c, 0x368) = u32(w(c, 0x368)) & ~0x1000u;
        }
    } else {
        fwd = std::fmaf(d.z, f(c, 0x68), std::fmaf(d.x, f(c, 0x60), d.y * f32(f(c, 0x64)))) * d.w;
        const u32 s = w(c, 0x16c);
        if (s & 0x400) {
            // a ladder
            f32 push = fwd;
            if ((s & 0x200000) && (mat_flags() & 0x20)) push = face.y * face.w;
            if ((u32(w(c, 0x36c)) & 0x2000) && !(mat_flags() & 0x40) && !(u32(w(c, 0x364)) & 0x100)) {
                if (!(-f32(f(tpl, 0xe8)) <= push) && !(y0 >= -16.0f)) {   // (0x53ad78)
                    w(c, 0x364) = u32(w(c, 0x364)) | 0x100u;
                    f(c, 0x2d4) = y0;
                }
            }
            if (!(u32(w(c, 0x364)) & 0x100)) {
                f(c, 0x2d4) = signed_by(push, t16(0xe4));
            } else if (!(-f32(f(tpl, 0xe8)) <= push)) {
                const f32 lo = f32(f(tpl, 0xec)) * -16.0f;
                f32 y = std::fmaf(rate, f32(f(tpl, 0xf0)) * -16.0f, y0);
                if (lo >= y) y = lo;
                if (!(y < 0.0f)) y = 0.0f;
                f(c, 0x2d4) = y;
            } else {
                const f32 lo = f32(f(tpl, 0xec)) * -16.0f;
                f32 y = std::fmaf(rate, t16(0xf4), y0);
                if (lo >= y) y = lo;
                if (!(y < 0.0f)) y = 0.0f;
                if (!(f32(f(tpl, 0xe4)) * -16.0f >= y)) w(c, 0x364) = u32(w(c, 0x364)) & ~0x100u;
                f(c, 0x2d4) = y;
            }
        } else if (s & 0x300) {
            // along a ledge
            f(c, 0x2d0) = signed_by(side(), t16(0xc4));
        } else {
            // on a wall
            const f32 x = ((side() * f32(f(tpl, 0xcc))) * 16.0f);
            const f32 y = (fwd * f32(f(tpl, 0xd0))) * 16.0f;
            const f32 len = std::sqrt(std::fmaf(x, x, y * y) + 0.0f);
            f32 k = 1.0f;
            if (len > 0.1f) {   // (0x53ad34)
                f32 lo = t16(0xc8);
                const f32 hi = f32(f(tpl, 0xd0)) * 16.0f;
                if (len > lo) lo = len;
                k = (lo < hi ? lo : hi) / len;
            }
            const u32 fl = w(c, 0x364);
            if (!(fl & 0x20) && !(fl & 0x40)) f(c, 0x2d0) = k * x;
            const u32 fl2 = w(c, 0x364);
            if (!(fl2 & 8) && !(fl2 & 0x10)) f(c, 0x2d4) = k * y;
        }
    }
    // the lean z
    if (u32(w(c, 0x16c)) & 0x200) f(c, 0x2d8) = fwd < 0.0f ? t16(0xdc) : 0.0f;
    else f(c, 0x2d8) = fwd < 0.0f ? f32(f(tpl, 0xdc)) * -16.0f : (fwd * f32(f(tpl, 0xdc))) * 16.0f;
    w(c, 0xe4) = 0u;
    if (!(u32(w(c, 0x16c)) & 0x8000) && (u32(w(c, 0x36c)) & 0x80) && creature_jump_check2(rate, c) != 0) {
        engine::actor_point(out, reinterpret_cast<engine::Actor*>(c), off, rate);
        return out;
    }
    const f32 lx = f(c, 0x2d0), ly = f(c, 0x2d4);
    f(c, 0xe0) = std::fmaf(lx, f(c, 0x50), ly * f32(f(c, 0x60)));
    f(c, 0xe4) = std::fmaf(lx, f(c, 0x54), ly * f32(f(c, 0x64)));
    f(c, 0xe8) = std::fmaf(lx, f(c, 0x58), ly * f32(f(c, 0x68)));
    f(c, 0xec) = std::fmaf(lx, f(c, 0x5c), ly * f32(f(c, 0x6c)));
    engine::Vec4 p, t;
    engine::actor_point(&p, reinterpret_cast<engine::Actor*>(c), off, rate * f32(f(p8(w(c, 0x1c0)), 0x34)));
    w(c, 0x26c) = 0u;
    w(c, 0x270) = 0xffffffffu;
    if (!(u32(w(c, 0x16c)) & 0x8000) && (u32(w(c, 0x36c)) & 1)) {
        creature_wall_catch2(rate, &t, c, p, d, 1);
        p = t;
    }
    if (u32(w(c, 0x364)) & 0x4000) {
        creature_move_to2(rate, out, c, p, s32(!(u32(w(c, 0x364)) & 0x20000u)), 0, 0);
        return out;
    }
    if (u32(w(c, 0x36c)) & 8) {
        creature_jump_ground_step2(rate, &t, c, p);
        p = t;
    }
    creature_step2(rate, &t, c, p);
    if (u32(w(c, 0x36c)) & 0x40000) creature_fall_timer2(rate, c);
    *out = t;
    return out;
}

// @gow2 00064b94  (GOW1 actor_place_smooth 0x62734, src/gow1/foe/actor_xform.cpp; GOW2's actor layout, the blend from
// the time rate, `from` = the position row before the move, the lift from slot 13's object +0xdc) the actor placed at
// p (its centre point +0x130) with rotation X (rows 0..2), eased from where it was shown (+0x90..: rotation by
// +0x148 / +0x14c, position by +0x150 / +0x154; snaps when the rows are within 0.999 unless +0x16c 0x80000, or within
// 0.8 unless 0x100000). The shown transform, lowered by the lift along its up row, becomes the instance's (scaled by
// +0x160).
void actor_place_smooth2(f32 rate, u8* c, engine::Vec4 from, engine::Vec4 p, const engine::Mat4* X) {
    f32 blend = rate * 60.0f;
    if (!(blend > 0.0f)) blend = 0.0f;
    else if (blend >= 1.0f) blend = 1.0f;
    f(c, 0x100) = p.x - f32(f(c, 0x110));
    f(c, 0x104) = p.y - f32(f(c, 0x114));
    f(c, 0x108) = p.z - f32(f(c, 0x118));
    f(c, 0x10c) = p.w - f32(f(c, 0x11c));
    f(c, 0x110) = p.x, f(c, 0x11c) = p.w, f(c, 0x114) = p.y, f(c, 0x118) = p.z;

    // d = p less the centre point carried by the current transform
    const f32 cx = f(c, 0x130), cy = f(c, 0x134), cz = f(c, 0x138), cw = f(c, 0x13c);
    auto carried = [&](u32 i) {
        return std::fmaf(cw, f(c, 0x80 + i), std::fmaf(cz, f(c, 0x70 + i), std::fmaf(cx, f(c, 0x50 + i), cy * f32(f(c, 0x60 + i)))));
    };
    const f32 dw = p.w - carried(0xc), dx = p.x - carried(0), dy = p.y - carried(4), dz = p.z - carried(8);

    // rotation
    if (f32(f(c, 0x148)) == 1.0f) {
        for (u32 i = 0; i < 12; ++i) f(c, 0x90 + i * 4) = f32(X->m[i]);
    } else {
        be<f32> qx[4], qs[4], q[4];
        math::mat3_to_quat(qx, X->m);
        math::mat3_to_quat(qs, reinterpret_cast<const be<f32>*>(c + 0x90));
        math::quat_slerp(engine::pc_share2(f(c, 0x148), blend), 0.0f, q, qs, qx);   // (PC: blend * +0x148 at 60 FPS)
        f32 x = q[0], y = q[1], z = q[2], qw = q[3];
        const f32 len = std::sqrt(qw * qw + z * z + x * x + y * y);
        if (len != 0.0f) y = y / len, z = z / len, qw = qw / len, x = x / len;
        const f32 z2 = z + z, y2 = y + y, x2 = x + x;
        const f32 zz = z * z2, yy = y * y2, xx = x * x2;
        const f32 wz = qw * z2, xy = x * y2, wx = qw * x2, wy = qw * y2, xz = x * z2, yz = y * z2;
        f(c, 0x9c) = 0.0f;
        f(c, 0xa0) = xy - wz;
        f(c, 0x94) = wz + xy;
        f(c, 0x98) = xz - wy;
        f(c, 0x90) = 1.0f - (zz + yy);
        f(c, 0xa4) = 1.0f - (zz + xx);
        f(c, 0xa8) = yz + wx;
        f(c, 0xac) = 0.0f;
        f(c, 0xb0) = xz + wy;
        f(c, 0xbc) = 0.0f;
        f(c, 0xb4) = yz - wx;
        f(c, 0xb8) = 1.0f - (yy + xx);
        const f32 k = engine::pc_grow2(f(c, 0x14c), blend) * f32(f(c, 0x148));
        f(c, 0x148) = k;
        bool snap = k >= 1.0f;
        if (!snap && !(u32(w(c, 0x16c)) & 0x80000)) {
            auto dot = [&](u32 r) {
                return std::fmaf(f32(X->m[r * 4 + 2]), f(c, 0x98 + r * 0x10),
                                 std::fmaf(f32(X->m[r * 4]), f(c, 0x90 + r * 0x10), f32(X->m[r * 4 + 1]) * f32(f(c, 0x94 + r * 0x10))));
            };
            snap = !(dot(1) <= 0.999f) && !(dot(2) <= 0.999f) && !(dot(0) <= 0.999f);   // (0x53a1f8)
        }
        if (snap) f(c, 0x148) = 1.0f, f(c, 0x14c) = 1.0f;
    }

    // position (+0x80 the target row, +0xc0 the shown one)
    f32 sx, sy, sz, sw;
    if (f32(f(c, 0x150)) == 1.0f) {
        f(c, 0x8c) = dw, f(c, 0x80) = dx, f(c, 0x84) = dy, f(c, 0x88) = dz;
        sx = dx, sy = dy, sz = dz, sw = dw;
    } else {
        sx = f(c, 0xd0), sy = f(c, 0xd4), sz = f(c, 0xd8), sw = f(c, 0xdc);
        if (!(u32(w(c, 0x16c)) & 0x100000)) {
            // the shown position keeps its distance to the target as the target moves
            sy = (dy - from.y) + sy;
            sz = (dz - from.z) + sz;
            sw = (dw - from.w) + sw;
            sx = (dx - from.x) + sx;
        }
        f(c, 0x8c) = dw, f(c, 0x80) = dx, f(c, 0x88) = dz, f(c, 0x84) = dy;
        const f32 by = (u32(w(c, 0x158)) & 1) ? dy : sy;
        const f32 k = engine::pc_share2(f(c, 0x150), blend);   // (PC: blend * +0x150 at 60 FPS)
        sy = std::fmaf(dy - by, k, by);
        sz = std::fmaf(dz - sz, k, sz);
        sw = std::fmaf(dw - sw, k, sw);
        sx = std::fmaf(dx - sx, k, sx);
        const f32 kz = engine::pc_grow2(f(c, 0x154), blend) * f32(f(c, 0x150));
        f(c, 0x150) = kz;
        bool snap = kz >= 1.0f;
        if (!snap && !(u32(w(c, 0x16c)) & 0x100000)) {
            const f32 ey = sy - dy, ex = sx - dx, ez = sz - dz;
            snap = !(std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, ey * ey))) >= 0.8f);   // (0x53a1fc)
        }
        if (snap) f(c, 0x154) = 1.0f, f(c, 0x150) = 1.0f;
    }

    // the shown transform to the instance, lowered by the lift along its up row
    w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x180000u;
    f(c, 0xd0) = sx, f(c, 0xdc) = sw, f(c, 0xd4) = sy, f(c, 0xd8) = sz;
    f32 lift = 0.0f;
    if (engine::vcall<u8*>(c, 13)) lift = f(engine::vcall<u8*>(c, 13), 0xdc);
    sx = (sx + 0.0f) - lift * f32(f(c, 0xa0));
    sy = (lift + sy) - lift * f32(f(c, 0xa4));
    sz = (sz + 0.0f) - lift * f32(f(c, 0xa8));
    sw = (sw + 0.0f) - lift * f32(f(c, 0xac));
    f(c, 0xc0) = sx, f(c, 0xc4) = sy, f(c, 0xc8) = sz, f(c, 0xcc) = sw;
    const f32 s = f(c, 0x160);
    f32 rows[16];
    for (u32 i = 0; i < 12; ++i) rows[i] = s * f32(f(c, 0x90 + i * 4));
    rows[12] = sx, rows[13] = sy, rows[14] = sz, rows[15] = 1.0f;
    creature_inst_set_xform2(c, rows);
}

// @gow2 00067bf4  (GOW1 turn_flat 0x4742c, src/gow1/game/actor.cpp; GOW2 uses pi 0x40490fdb and keeps `from` as it is,
// *turned 0, when the angle between them is under 0.0001) the flat direction (x, z) turned from `from` towards `to` by
// the fraction t of the angle between them, the short way round; *turned (may be null) gets that whole angle
engine::Vec4* turn_flat2(f32 t, engine::Vec4* out, engine::Vec4 from, engine::Vec4 to, f32* turned) {
    const f32 pi = std::bit_cast<f32>(0x40490fdbu), two_pi = std::bit_cast<f32>(0x40c90fdbu);
    const f32 a_to = math::atan2_xy(to.z, to.x);
    const f32 a_from = math::atan2_xy(from.z, from.x);
    f32 d = a_to - a_from;
    if (d > pi) d = (a_to - two_pi) - a_from;
    else if (!(d >= -pi)) d = (a_to + two_pi) - a_from;
    if (std::fabs(f64(d)) < 0.0001) {   // (the double at 0x53a268)
        if (turned) *turned = 0.0f;
        *out = from;
        return out;
    }
    f32 r = std::fmaf(d, t, a_from);
    if (r > pi) r -= two_pi;
    else if (!(r >= -pi)) r += two_pi;
    const f32 co = math::sin_cos(r, 1);
    const f32 si = math::sin_cos(r, 0);
    if (turned) *turned = d;
    out->x = co;
    out->z = si;
    out->w = 0.0f;
    out->y = 0.0f;
    return out;
}

// @gow2 000a9d5c  a creature carried by another (+0x16c bit 8, the carrier +0x188): while the carrier still holds
// on (its +0x190 bit 0) the step goes to its own frame's point `height` (+0x134) up its row 1, moved by the carrier's
// +0x100 / +0x108 / +0x10c (x, z, w; y as it is), through the jump step when +0x36c bit 3 is set, then the ground
// step. Let go: the carrier untied, the velocity (+0xe0) cleared, the creature landed (how 2) and +0x32c 1; the step
// stays 0. +0x26c 0 and +0x270 -1 either way. `d` is not read.
engine::Vec4* creature_carried_step2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d) {
    (void)d;
    *out = engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f};   // TOC 0x53ac50
    w(c, 0x26c) = 0u;
    w(c, 0x270) = 0xffffffffu;
    u8* holder = p8(w(c, 0x188));
    if (!(u32(w(holder, 0x190)) & 1)) {
        actor_untie2(holder);
        for (u32 i = 0; i < 4; ++i) f(c, 0xe0 + 4 * i) = 0.0f;
        creature_land2(c, rate, 2);
        f(c, 0x32c) = 1.0f;   // TOC 0x53ac4c
        return out;
    }
    const f32 h = f(c, 0x134);
    const f32 x = std::fmaf(h, f(c, 0x60), f(c, 0x80));
    const f32 y = std::fmaf(h, f(c, 0x64), f(c, 0x84));
    const f32 z = std::fmaf(h, f(c, 0x68), f(c, 0x88));
    const f32 ww = std::fmaf(h, f(c, 0x6c), f(c, 0x8c));
    holder = p8(w(c, 0x188));
    engine::Vec4 p{x + f32(f(holder, 0x100)), y + 0.0f, z + f32(f(holder, 0x108)), ww + f32(f(holder, 0x10c))};
    *out = p;
    if (u32(w(c, 0x36c)) & 8) {
        engine::Vec4 t;
        creature_jump_ground_step2(rate, &t, c, p);
        *out = t;
    }
    engine::Vec4 t;
    creature_step2(rate, &t, c, *out);
    *out = t;
    return out;
}

// @gow2 000a1d94  (GOW1 creature_steer 0x868c4, src/gow1/rope/bar_soldier.cpp) the general mover: `d` the ridden input
// (w the stick's reach), `off` the root motion and ground push, `steer` the move's flags 0x18. Steered (and not on a
// slope, +0x168 2): the forward speed +0x2d8 eases by the speed table of slot 36 (or the template's +0x1b8.. while
// +0x16c 0x80, +0x1d0.. under water +0x168 0x800, the air's +0x40 / +0x8c with +0x340 ramping up by +0x344) and the
// forward row turns towards -d (or keeps its way: +0x364 0x78 in the air, the clip turn on the ground); the velocity is
// made from +0x2d0.. along the rows (the ground's +0x234 slows it) plus the push +0xf0 (used up). Not steered: on the
// ground the motion stops (air drag on the velocity), in the air a falling creature lands when slower than the
// template's +0x88. Gravity (50, 0x5434a4) then pulls unless the creature stands still (*still: no velocity across, no
// push, nothing ridden and a ground without flag 0x1000); the point from actor_point goes through the wall catch
// (0xaf0d8, +0x36c 1), the step (0xa0dec) or the plain move (0xa03dc while +0x364 0x4000).
engine::Vec4* creature_steer2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 aim, engine::Vec4 off,
                              s32 steer, be<u32>* still) {
    u8* tpl = p8(u32(w(c, 0x3ac)));
    u32 st = w(c, 0x168);
    if (((st & 1) && !(u32(w(c, 0x16c)) & 0x80)) || (st & 2) || (st & 0x30) || (st & 0x800)) f(c, 0x2d0) = 0.0f;
    f(c, 0x2d4) = 0.0f;   // always (0xa1eac: left out, a jump's +0x2d4 was added to +0xe4 every frame and
                          // the hero flew up for ever: the black scene from ~f5000 / in the Colossus fight)
    bool tail_only = false;
    if (steer != 0 && !(st & 2)) {
        bool driven = true;
        if (st & 0x40) {
            if (u32(w(c, 0x36c)) & 4) {
                if (tpl[0x15c] == 1) {
                    engine::Vec4 t;
                    game::swim_steer_b177(&t, p8(u32(w(c, 0x3b4))), c, d, aim, vec_at(c + 0x2d0));
                    f(c, 0x2dc) = t.w, f(c, 0x2d0) = t.x, f(c, 0x2d4) = t.y, f(c, 0x2d8) = t.z;
                }
                creature_slide_start2(c);
                driven = false;
                tail_only = true;
            } else {
                creature_land2(c, rate, 2);
            }
        }
        if (driven) {
            f32 tx = -d.x, ty = -d.y, tz = -d.z, tw = 0.0f;
            const f32 boost = (u32(w(c, 0x364)) & 2) ? f32(f(tpl, 0x74)) : 1.0f;
            f32 k = boost * (d.w > 1.0f ? 1.0f : f32(d.w));
            const be<f32>* pf = engine::vcall<be<f32>*>(c, 36);
            f32 turn, up, down, lo, top;
            u32 fl368;
            const u32 s2 = w(c, 0x16c);
            if (s2 & 0x80) {
                top = f32(f(tpl, 0x1bc)) * 16.0f;
                lo = f32(f(tpl, 0x1b8)) * 16.0f;
                turn = f(tpl, 0x1c8);
                down = rate * (f32(f(tpl, 0x1c4)) * 16.0f);
                up = rate * (f32(f(tpl, 0x1c0)) * 16.0f);
                fl368 = w(c, 0x368);
            } else if (st & 0x800) {
                lo = f32(f(tpl, 0x1d0)) * 16.0f;
                top = f32(f(tpl, 0x1d4)) * 16.0f;
                turn = f(tpl, 0x1e0);
                down = rate * (f32(f(tpl, 0x1dc)) * 16.0f);
                up = rate * (f32(f(tpl, 0x1d8)) * 16.0f);
                fl368 = w(c, 0x368);
            } else {
                if (!(st & 0x104c)) {
                    // on the ground
                    fl368 = w(c, 0x368);
                    turn = (fl368 & 0x80) ? 1.0f : f32(pf[4]);
                    down = rate * (f32(pf[3]) * 16.0f);
                    up = rate * (f32(pf[2]) * 16.0f);
                    if ((s2 & 0x200000) && (st & 1) && (fl368 & 0x20)) tx = f(c, 0x70), ty = f(c, 0x74), tz = f(c, 0x78);
                } else {
                    // in the air
                    if (!(u32(w(c, 0x364)) & 0x78)) {
                        const f32 rw = d.w;
                        k = boost * std::fmaf(tz * rw, f(c, 0x78), std::fmaf(tx * rw, f(c, 0x70), (ty * rw) * f32(f(c, 0x74))));
                    } else {
                        tx = f(c, 0x70), ty = f(c, 0x74), tz = f(c, 0x78), tw = f(c, 0x7c);
                        k = 1.0f;
                    }
                    const f32 ramp = f(c, 0x340);
                    const f32 rt = f(tpl, 0x8c);
                    if (f32(f(c, 0x344)) != 0.0f) {
                        const f32 v = ramp + rate / f32(f(c, 0x344));
                        f(c, 0x340) = v > 0.0f ? (v >= 1.0f ? 1.0f : v) : 0.0f;
                    }
                    turn = ramp * rt;
                    fl368 = w(c, 0x368);
                    up = rate * (f32(f(tpl, 0x40)) * 16.0f);
                    down = up;
                }
                lo = f32(pf[0]) * 16.0f;
                top = f32(pf[1]) * 16.0f;
            }
            const f32 target = top * k;
            if (!(fl368 & 8)) f(c, 0x2d8) = engine::ease_speed(target, f(c, 0x2d8), up, down, lo);
            if (!(u32(w(c, 0x168)) & 0x104c)) f(c, 0x2d8) = target <= top * 16.0f ? target : top * 16.0f;
            const f32 frames = rate * 60.0f;
            f32 turned = 0.0f;
            engine::Vec4 t;
            turn_flat2(turn * frames, &t, vec_at(c + 0x70), engine::Vec4{tx, ty, tz, tw}, &turned);
            // the rows: forward t, up (0, 1, 0), right = up x forward
            f(c, 0x60) = 0.0f, f(c, 0x6c) = 0.0f, f(c, 0x64) = 1.0f, f(c, 0x68) = 0.0f;
            f32 fx = t.x, fy = t.y, fz = t.z;
            {
                const f32 len = std::sqrt(fz * fz + fx * fx + fy * fy);
                if (len != 0.0f) {
                    const f32 inv = 1.0f / len;
                    fz = fz * inv, fx = fx * inv, fy = fy * inv;
                }
            }
            f(c, 0x78) = fz, f(c, 0x7c) = t.w, f(c, 0x70) = fx, f(c, 0x74) = fy;
            {
                const f32 r1x = f(c, 0x60), r1y = f(c, 0x64), r1z = f(c, 0x68);
                f32 ry = fx * r1z - fz * r1x;
                f32 rx = fz * r1y - fy * r1z;
                f32 rz = fy * r1x - fx * r1y;
                const f32 len = std::sqrt(rz * rz + rx * rx + ry * ry);
                if (len != 0.0f) {
                    const f32 inv = 1.0f / len;
                    rz = rz * inv, rx = rx * inv, ry = ry * inv;
                }
                f(c, 0x50) = rx, f(c, 0x54) = ry, f(c, 0x58) = rz, f(c, 0x5c) = 0.0f;
            }
            st = w(c, 0x168);
            if ((st & 1) && !(u32(w(c, 0x16c)) & 0x80)) {
                if (!(u32(w(c, 0x36c)) & 0x20000)) {
                    f(c, 0x348) = 0.0f;
                } else {
                    f32 k2 = turned + turned;
                    k2 = k2 > -1.0f ? (k2 >= 1.0f ? 1.0f : k2) : -1.0f;
                    const f32 cur = f(c, 0x348);
                    f(c, 0x348) = (k2 - cur) * (frames * f32(pf[4])) + cur;
                }
                st = w(c, 0x168);
            }
            if (!(st & 0x104c) && !(st & 0x40) && f32(f(c, 0x2d8)) < 0.0f) f(c, 0x2d8) = 0.0f;
            st = w(c, 0x168);
            if (!(st & 0x40) && !(u32(w(c, 0x16c)) & 0x8000) && (u32(w(c, 0x36c)) & 0x80) && creature_jump_check2(rate, c) != 0) {
                engine::actor_point(out, reinterpret_cast<engine::Actor*>(c), off, rate);
                return out;
            }
            // the velocity along the rows (the ground's +0x234 scales it)
            f32 k1 = 1.0f, k2 = -1.0f;
            if (u32(w(c, 0x254)) != 0) {
                if (u32(w(c, 0x168)) & 1) k1 = f(c, 0x234), k2 = -k1;
                else if (u32(w(c, 0x168)) & 0x800) k2 = f(c, 0x234), k1 = -k2;
            }
            const f32 mx = f(c, 0x2d0), my = f(c, 0x2d4), ms = f(c, 0x2d8);
            const f32 vy = k2 * (ms * f32(f(c, 0x74))) + (f32(f(c, 0xe4)) + (k1 * (mx * f32(f(c, 0x54))) + my * f32(f(c, 0x64))));
            const f32 vz = k2 * (ms * f32(f(c, 0x78))) + ((k1 * (mx * f32(f(c, 0x58))) + my * f32(f(c, 0x68))) + 0.0f);
            const f32 vx = k2 * (ms * f32(f(c, 0x70))) + ((k1 * (mx * f32(f(c, 0x50))) + my * f32(f(c, 0x60))) + 0.0f);
            const f32 vw = k2 * (ms * f32(f(c, 0x7c))) + ((k1 * (mx * f32(f(c, 0x5c))) + my * f32(f(c, 0x6c))) + 0.0f);
            f(c, 0xec) = f32(f(c, 0xfc)) + vw;
            f(c, 0xe8) = vz + f32(f(c, 0xf8));
            f(c, 0xe4) = vy + f32(f(c, 0xf4));
            f(c, 0xe0) = vx + f32(f(c, 0xf0));
            f(c, 0xf0) = 0.0f, f(c, 0xfc) = 0.0f, f(c, 0xf4) = 0.0f, f(c, 0xf8) = 0.0f;
            w(c, 0x16c) = u32(w(c, 0x16c)) & ~0x06000000u;
            st = w(c, 0x168);
            if (!(st & 0x104c)) {
                const f32 y = f(c, 0xe4);
                if ((st & 0x800) ? y < 0.0f : y > 0.0f) creature_land2(c, rate, 2);
            }
            tail_only = true;
        }
    }
    if (!tail_only) {
        st = w(c, 0x168);
        if (!(st & 0x104c)) {
            f(c, 0x2dc) = 0.0f, f(c, 0x2d0) = 0.0f, f(c, 0x2d4) = 0.0f, f(c, 0x2d8) = 0.0f;
            st = w(c, 0x168);
            if (!(st & 0x30)) {
                if (!(st & 2) || steer == 0) {
                    engine::Vec4 v;
                    foe::vel_drag(f(tpl, 0x20), rate, &v, vec_at(c + 0xe0));
                    f(c, 0xe0) = v.x, f(c, 0xec) = v.w, f(c, 0xe4) = v.y, f(c, 0xe8) = v.z;
                }
            } else {
                f(c, 0xe0) = 0.0f, f(c, 0xec) = 0.0f, f(c, 0xe4) = 0.0f, f(c, 0xe8) = 0.0f;
            }
        } else if ((st & 4) && f32(f(c, 0xe4)) < f32(f(tpl, 0x88)) * 16.0f) {
            creature_land2(c, rate, 3);
        }
    }

    // gravity, unless standing still
    const f32 ts = f(p8(u32(w(c, 0x1c0))), 0x34);
    st = w(c, 0x168);
    if (!(st & 0x40) && !(st & 0x30)) {
        if ((st & 1) || (st & 0x800)) {
            u32 s = 0;
            if (!(u32(w(c, 0x16c)) & 0x200000) && u32(w(c, 0x26c)) == 0 && f32(f(c, 0xe0)) == 0.0f &&
                f32(f(c, 0xe8)) == 0.0f && off.x == 0.0f && off.y == 0.0f && off.z == 0.0f) {
                s = 1;
                if (const u32 mat = w(c, 0x254)) s = ((u32(w(p8(mat), u32(g_0057683c))) ^ 0x1000u) >> 12) & 1;
            }
            *still = s;
        }
        if (u32(*still) == 0) {
            f32 g = g_005434a4;
            if (st & 0x1000) g = g * f32(f(tpl, 0x98));
            else if (st & 0x800) g = -g;
            const f32 y = (rate * (g * ts)) * -16.0f + f32(f(c, 0xe4));
            f(c, 0xe4) = y;
            const f32 fastest = f32(f(tpl, 0x38)) * -16.0f;
            if (y < fastest) f(c, 0xe4) = fastest;
        } else {
            f(c, 0xe4) = 0.0f;
        }
    }
    engine::Vec4 p;
    engine::actor_point(&p, reinterpret_cast<engine::Actor*>(c), off, ts * rate);
    if (u32(*still) == 0) {
        w(c, 0x26c) = 0;
        w(c, 0x270) = 0xffffffffu;
        if (!(u32(w(c, 0x16c)) & 0x8000) && (u32(w(c, 0x36c)) & 1)) {
            engine::Vec4 t;
            creature_wall_catch2(rate, &t, c, p, d, steer);
            p = t;
        }
        if (!(u32(w(c, 0x364)) & 0x4000)) {
            engine::Vec4 t;
            creature_step2(rate, &t, c, p);
            p = t;
            if (u32(w(c, 0x36c)) & 8) {
                creature_jump_ground_step2(rate, &t, c, p);
                p = t;
            }
            if (u32(w(c, 0x36c)) & 0x40000) creature_fall_timer2(rate, c);
        } else {
            engine::Vec4 t;
            game::creature_move_to2(rate, &t, c, p, s32(((u32(w(c, 0x364)) ^ 0x20000u) >> 17) & 1), 0, 0);
            p = t;
        }
    } else if (!(u32(w(c, 0x168)) & 1)) {
        creature_settle2(c);
    } else {
        creature_stand2(c);
    }
    *out = p;
    return out;
}

// @gow2 000a2d54  (GOW1 creature_walk 0x87674, src/gow1/rope/bar_soldier.cpp; GOW2 steers the ground velocity +0x2e0
// straight towards the target instead of turning it) the walk: the target velocity is d (x / z) times |reach| (at most
// 1) * the speed table's (slot 36) +0x20 * 16 (times the template's +0x74 with +0x364 2); +0x2e0 / +0x2e8 move towards
// it by the table's +0x18 (speeding up) or +0x1c (slowing down) * 16 per rate; +0x2d8 its length (0 under 0.001). The
// velocity is +0x2e0.. plus the push +0xf0 (used up). Standing still (no velocity across, no `off`, nothing ridden, a
// ground without flag 0x1000; not the player's +0x16c 0x200000) it keeps +0x110 and lands; otherwise gravity (50) pulls
// and the point from actor_point is stepped (0xa0dec, 0xb192c with +0x36c 8). The forward row turns towards -aim by the
// table's +0x10 per 1/60 s, the up row (0, 1, 0), the right row their cross product.
engine::Vec4* creature_walk2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 aim, engine::Vec4 off,
                             be<u32>* still) {
    u8* tpl = p8(u32(w(c, 0x3ac)));
    const f32 boost = (u32(w(c, 0x364)) & 2) ? f32(f(tpl, 0x74)) : 1.0f;
    const f32 reach = d.w > 1.0f ? 1.0f : f32(d.w);
    u8* pf = engine::vcall<u8*>(c, 36);
    const f32 vx = f(c, 0x2e0), vz = f(c, 0x2e8);
    const f32 turn = f(pf, 0x10);
    const f32 speed = boost * ((std::fabs(reach) * f32(f(pf, 0x20))) * 16.0f);
    f32 tx = speed * d.x, tz = speed * d.z;
    const f32 ex = tx - vx, ez = tz - vz;
    const f32 el = std::sqrt(ez * ez + ex * ex + 0.0f);
    f32 acc = std::sqrt(tz * tz + tx * tx + 0.0f) <= std::sqrt(vz * vz + vx * vx + 0.0f) ? f32(f(pf, 0x1c)) : f32(f(pf, 0x18));
    acc = rate * (acc * 16.0f);
    if (acc < el) {
        tz = vz + (ez * acc) / el;
        tx = vx + (ex * acc) / el;
    }
    f(c, 0x2e0) = tx;
    f(c, 0x2e8) = tz;
    f(c, 0x2ec) = 0.0f;
    f(c, 0x2d0) = 0.0f;
    f(c, 0x2d4) = 0.0f;
    const f32 s = std::sqrt(f32(f(c, 0x2e8)) * f32(f(c, 0x2e8)) + f32(f(c, 0x2e0)) * f32(f(c, 0x2e0)) +
                            f32(f(c, 0x2e4)) * f32(f(c, 0x2e4)));
    f(c, 0x2d8) = s;
    if (s < 0.001f) f(c, 0x2d8) = 0.0f;
    f(c, 0xe0) = f32(f(c, 0xf0)) + f32(f(c, 0x2e0));
    f(c, 0xe4) = f32(f(c, 0xf4)) + f32(f(c, 0x2e4));
    f(c, 0xe8) = f32(f(c, 0xf8)) + f32(f(c, 0x2e8));
    f(c, 0xec) = f32(f(c, 0xfc)) + f32(f(c, 0x2ec));
    f(c, 0xf0) = 0.0f, f(c, 0xfc) = 0.0f, f(c, 0xf4) = 0.0f, f(c, 0xf8) = 0.0f;
    const u32 s2 = w(c, 0x16c);
    w(c, 0x16c) = s2 & ~0x06000000u;
    const u32 mat = w(c, 0x254);
    if (!(s2 & 0x200000) && u32(w(c, 0x26c)) == 0 && f32(f(c, 0xe0)) == 0.0f && f32(f(c, 0xe8)) == 0.0f &&
        off.x == 0.0f && off.y == 0.0f && off.z == 0.0f &&
        (mat == 0 || !(u32(w(p8(mat), u32(g_0057683c))) & 0x1000))) {
        *still = 1;
        *out = vec_at(c + 0x110);
        f(c, 0xe4) = 0.0f;
    } else {
        *still = 0;
        const f32 y = (rate * f32(g_005434a4)) * -16.0f + f32(f(c, 0xe4));
        f(c, 0xe4) = y;
        if (y > 0.0f) creature_land2(c, rate, 2);
        engine::actor_point(out, reinterpret_cast<engine::Actor*>(c), off, rate * f32(f(p8(u32(w(c, 0x1c0))), 0x34)));
    }
    {
        engine::Vec4 t;
        turn_flat2(turn * (rate * 60.0f), &t, vec_at(c + 0x70), engine::Vec4{-aim.x, -aim.y, -aim.z, -aim.w}, nullptr);
        f(c, 0x70) = t.x, f(c, 0x74) = t.y, f(c, 0x78) = t.z, f(c, 0x7c) = t.w;
        f(c, 0x60) = 0.0f, f(c, 0x6c) = 0.0f, f(c, 0x64) = 1.0f, f(c, 0x68) = 0.0f;
        f32 fx = t.x, fy = t.y, fz = t.z;
        const f32 len = std::sqrt(fz * fz + fx * fx + fy * fy);
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            fz = inv * fz, fx = inv * fx, fy = inv * fy;
        }
        f(c, 0x78) = fz, f(c, 0x70) = fx, f(c, 0x74) = fy;
        const f32 r1x = f(c, 0x60), r1y = f(c, 0x64), r1z = f(c, 0x68);
        f32 ry = r1z * fx - r1x * fz;
        f32 rx = r1y * fz - r1z * fy;
        f32 rz = r1x * fy - r1y * fx;
        const f32 rl = std::sqrt(rz * rz + rx * rx + ry * ry);
        if (rl != 0.0f) {
            const f32 inv = 1.0f / rl;
            rz = rz * inv, rx = rx * inv, ry = ry * inv;
        }
        f(c, 0x50) = rx, f(c, 0x54) = ry, f(c, 0x58) = rz;
    }
    if (u32(*still) == 0) {
        w(c, 0x26c) = 0;
        w(c, 0x270) = 0xffffffffu;
        engine::Vec4 t;
        creature_step2(rate, &t, c, *out);
        *out = t;
        if (u32(w(c, 0x36c)) & 8) {
            creature_jump_ground_step2(rate, &t, c, *out);
            *out = t;
        }
    } else if (!(u32(w(c, 0x168)) & 1)) {
        creature_settle2(c);
    } else {
        creature_stand2(c);
    }
    return out;
}

// @gow2 0009c484  (GOW1 creature_plant_feet 0x82418, GOW2's offsets: the foot joints at +0x3d0, their weights at
// +0x3d4, a 0x24-byte query) the feet on the ground: for both foot joints a ray down through the joint two below
// (from 8 or its distance from `pos` above to as far below); a hit whose material is not flagged 2 eases the foot's
// weight by 0.1 towards 1 (a steep floor) or the step height's share (0.32 .. 1.6 off `pos`), and 0x2160f4 plants
// the joint on the floor with that weight (> 0.99: 1, < 0.01: 0)
void creature_plant_feet2(u8* c, engine::Vec4 pos) {
    CollQuery2& q = coll_query2();
    q._00 = ~(u32(w(c, 0x274)) | 0x1eb1ff7u);
    q.mask = (u32(w(c, 0x278)) & 0x4300000u) | 0x49030042u;
    q.report = nullptr;
    q.flags = 2;
    q._10[0] = 0;
    q._10[1] = w(c, 4);
    q._10[2] = 0;
    q.data = 0;
    q._20 = 0;
    level_query_begin2(u32(g_006b9ce8), pos, 32.0f);
    auto* m = ptr<engine::Model>(u32(w(p8(w(c, 4)), 0xfc)));
    const f32 ax = pos.x, ay = pos.y, az = pos.z;
    for (u32 i = 0; i < 2; ++i) {
        be<f32>& weight = f(c, 0x3d4 + 4 * i);
        const s32 j = s16(at<be<u16>>(c, 0x3d0 + 2 * i));
        if (j == -1) {
            weight = 0.0f;
            continue;
        }
        if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
        const be<f32>* jw = &m->world_joints.get()[j + 2].m[12];
        const f32 jx = jw[0], jy = jw[1], jz = jw[2], j3 = jw[3];
        const f32 dx = jx - ax, dz = jz - az;
        f32 r = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
        if (!(r >= 8.0f)) r = 8.0f;
        const engine::Vec4 from{jx, r + ay, jz, 1.0f};
        const engine::Vec4 to{jx, ay - r, jz, 1.0f};
        const CollHit2& h = coll_hit2();
        if (!level_hit_segment2(u32(g_006b9ce8), from, to) ||
            (*ptr<be<u32>>(u32(h.material) + u32(g_0057683c)) & 2)) {
            weight = 0.0f;
            continue;
        }
        const f32 ny = h.normal.y;
        const f32 dy = f32(h.point.y) - ay;
        f32 target = 1.0f;
        if (!(ny < 0.999f)) {
            const f32 t = (std::fabs(dy) - 0.32f) / 1.28f;
            if (t <= 0.0f) target = 0.0f;
            else if (t < 1.0f) target = t;
        }
        const f32 cur = weight;
        f32 wt = std::fmaf(target - cur, engine::pc_ease2(0.1f), cur);
        weight = wt;
        if (wt < 0.01f) {
            weight = 0.0f;
            continue;
        }
        if (!(wt <= 0.99f)) {
            wt = 1.0f;
            weight = 1.0f;
        } else if (!(wt > 0.0f)) {
            weight = 0.0f;
            continue;
        }
        foe::plant_joint(wt, m, j, engine::Vec4{jx, dy + jy, jz, j3},
                    engine::Vec4{h.normal.x, ny, h.normal.z, h.normal.w});
    }
    level_query_end2(u32(g_006b9ce8));
}

void creature_size_set2(u8* c);   // 0x99760 (creature2.cpp)

// @gow2 000b2870  (GOW1 creature_jump_move 0x98ed8, src/gow1/rope/creature_wall.cpp; GOW2 rework) the move in the
// jump's motion states (+0x168 0x80..0x200; `d` the stick: x / z, w its reach; `push` the point to move by). The body
// box is the jump's: size (s, s, s, 0) with s = +0x160 * the template's (+0x3ac) +0x28 * 16 (a changed size: the settle
// +0x150 / +0x154 = 0.1 / 1.111, +0x158 0, +0x16c 0x100000), point (0, +0x160 * +0x30 * 16, 0, 0), +0x140 = s - that,
// +0x144 = +0x160 * +0x34 * 16; the lean x +0x2d0 is 0. Without a steering move (the playing move's record byte 5 &
// 0x18) the velocity is only damped (0x6372c, the template's +0x20) and the lean z is its ground speed. With one the
// forward row turns towards -`d` by the template's +0x194 per 1/60 s (wrapped to -pi..pi; the frame upright), the lean
// z eases (at +0x18c / +0x190 * 16 per step, limit +0x180 * 16, not below 0) to |reach (at most 1) * boost (+0x74
// with +0x364 bit 1)| * v (+0x188 * 16 in motion 0x80, else +0x184 * 16), and the roll +0x348 eases by 0.15 per 1/60 s
// to the turn left * +0x194 (0 in the air with +0x364 0x800), within +-1.25664. Then:
// - in the air (0x200): with +0x364 0x1000 past the first second (+0x33c) the leap: w = +0x350 * 16 drives the lean y
//   to -w / w / 0 (+0x3a8 bit 6 / 5 / neither, eased at the rates * w / v), z = w - |y|, the velocity y along row 1
//   plus z back along row 2 cut to w; else with +0x364 0x800 the lean y eases to 0 and the velocity slows by 0.1 per
//   1/60 s, without it the lean y eases to -v / v / 0 and the velocity is the lean's, cut to the longer of v and z;
// - landing (0x100) with +0x364 0x2000 the lean y takes the velocity y; else it eases to 0 and, without +0x16c 0x8000
//   while slower than +0x184 * 16 + 16, the jump command is checked (0x9a1e8); in motion 4 the velocity is then the
//   lean's;
// - otherwise the velocity is z back along row 2 with velocity y kept, plus rate * the template's +0x198 * 16.
// The point `push` is moved (+0x26c / +0x270 = 0 / -1) and goes through the wall catch (+0x36c bit 0 without +0x16c
// 0x8000; a creature now on a wall (0x20) is pulled back along row 2 by (+0x128 - +0x160 * +0x24 * 32) / 2, gets its
// default box and the settle), the ground step 0xb192c (+0x36c 0x10) and the step 0xa0dec; out of the jump states the
// default box is put back. Checked against the asm.
engine::Vec4* creature_jump_move2(f32 rate, engine::Vec4* out, u8* c, engine::Vec4 d, engine::Vec4 push) {
    using engine::Vec4;
    u8* tpl = p8(w(c, 0x3ac));
    const f32 scale = f(c, 0x160);
    const f32 s = scale * (f32(f(tpl, 0x28)) * 16.0f);
    if (f32(f(c, 0x120)) != s) {
        w(c, 0x158) = 0;
        f(c, 0x150) = 0.1f;
        f(c, 0x154) = 1.111f;
        w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
    }
    const f32 lift = scale * (f32(f(tpl, 0x30)) * 16.0f);
    const f32 k34 = scale * (f32(f(tpl, 0x34)) * 16.0f);
    f(c, 0x124) = s;
    f(c, 0x128) = s;
    f(c, 0x120) = s;
    f(c, 0x12c) = 0.0f;
    f(c, 0x130) = 0.0f;
    f(c, 0x13c) = 0.0f;
    f(c, 0x138) = 0.0f;
    f(c, 0x134) = lift;
    f(c, 0x144) = k34;
    f(c, 0x140) = f32(f(c, 0x124)) - lift;
    u8* lean = c + 0x2d0;
    f(lean, 0) = 0.0f;
    u8* m = c + 0x50;
    s32 steer = 0x1f;
    if (const u32 mv = w(p8(w(c, 0x1c0)), 0xb0)) steer = p8(w(p8(mv), 0x6c))[5];
    if (!(steer & 0x18)) {
        Vec4 t;
        foe::vel_drag(f(tpl, 0x20), rate, &t, vec_at(c + 0xe0));
        f(c, 0xe0) = t.x;
        f(c, 0xe4) = t.y;
        f(c, 0xe8) = t.z;
        f(c, 0xec) = t.w;
        f(lean, 8) = std::sqrt(std::fmaf(f32(t.z), f32(t.z), std::fmaf(f32(t.x), f32(t.x), 0.0f)));
    } else {
        const f32 frames = rate * 60.0f;
        const f32 turn = f(tpl, 0x194);
        const f32 pi = std::bit_cast<f32>(0x40490fdbu), two_pi = std::bit_cast<f32>(0x40c90fdbu);
        const f32 want = math::atan2_xy(-f32(d.z), -f32(d.x));
        const f32 now = math::atan2_xy(f(m, 0x28), f(m, 0x20));
        f32 diff = want - now;
        f32 ang;
        if (!(diff <= pi) || diff >= -pi) {
            if (!(diff <= pi)) diff = (want - two_pi) - now;
            ang = std::fmaf(frames, diff * turn, now);
            if (!(ang <= pi)) ang = ang - two_pi;
            else if (!(ang >= -pi)) ang = ang + two_pi;
        } else {
            diff = (want + two_pi) - now;
            ang = std::fmaf(frames, diff * turn, now);
            if (ang > pi) ang = ang - two_pi;
            else if (!(ang >= -pi)) ang = ang + two_pi;
        }
        const f32 cs = math::sin_cos(ang, 1);
        const f32 sn = math::sin_cos(ang, 0);
        // the frame upright: row 2 (cs, 0, sn) normalized, row 1 (0, 1, 0), row 0 = row 1 x row 2 normalized
        f(m, 0x20) = cs;
        f(m, 0x28) = sn;
        f(m, 0x24) = 0.0f;
        f(m, 0x2c) = 0.0f;
        f(m, 0x10) = 0.0f;
        f(m, 0x1c) = 0.0f;
        f(m, 0x14) = 1.0f;
        f(m, 0x18) = 0.0f;
        {
            const f32 y = f(m, 0x24), x = f(m, 0x20), z = f(m, 0x28), ww = f(m, 0x2c);
            f32 nx = x, ny = y, nz = z;
            const f32 l = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
            if (l != 0.0f) {
                const f32 inv = 1.0f / l;
                nz = z * inv;
                nx = x * inv;
                ny = y * inv;
            }
            f(m, 0x28) = nz;
            f(m, 0x2c) = ww;
            f(m, 0x20) = nx;
            f(m, 0x24) = ny;
        }
        {
            const f32 fz = f(m, 0x28), ux = f(m, 0x10), fy = f(m, 0x24), fx = f(m, 0x20), uz = f(m, 0x18), uy = f(m, 0x14);
            const f32 yy = std::fmaf(fx, uz, -(fz * ux));
            const f32 xx = std::fmaf(fz, uy, -(fy * uz));
            const f32 zz = std::fmaf(fy, ux, -(fx * uy));
            f32 ox = xx, oy = yy, oz = zz;
            const f32 l = std::sqrt(std::fmaf(zz, zz, std::fmaf(xx, xx, yy * yy)));
            if (l != 0.0f) {
                const f32 inv = 1.0f / l;
                oz = zz * inv;
                ox = xx * inv;
                oy = yy * inv;
            }
            f(m, 0) = ox;
            f(m, 4) = oy;
            f(m, 8) = oz;
            w(m, 0xc) = 0;
        }
        const f32 down = rate * (f32(f(tpl, 0x190)) * 16.0f);
        const f32 up = rate * (f32(f(tpl, 0x18c)) * 16.0f);
        const f32 v = (u32(w(c, 0x168)) & 0x80) ? f32(f(tpl, 0x188)) * 16.0f : f32(f(tpl, 0x184)) * 16.0f;
        const f32 boost = (u32(w(c, 0x364)) & 2) ? f32(f(tpl, 0x74)) : 1.0f;
        f32 reach = d.w;
        if (reach > 1.0f) reach = 1.0f;
        f32 z = engine::ease_speed(v * std::fabs(reach * boost), f(lean, 8), up, down, f32(f(tpl, 0x180)) * 16.0f);
        if (z < 0.0f) z = 0.0f;
        f(lean, 8) = z;
        f32 roll = ((u32(w(c, 0x168)) & 0x200) && (u32(w(c, 0x364)) & 0x800)) ? 0.0f : -diff;
        roll = roll * turn;
        const f32 most = std::bit_cast<f32>(0x3fa0d97cu);   // 1.25664
        if (roll <= -most) roll = -most;
        else if (roll >= most) roll = most;
        const f32 r0 = f(c, 0x348);
        f(c, 0x348) = std::fmaf(frames, (roll - r0) * 0.15f, r0);
        // y along row 1 plus z back along row 2, into the velocity
        auto lean_vel = [&](f32 y, f32 zz) {
            f(c, 0xe0) = std::fmaf(y, f(m, 0x10), zz * -f32(f(m, 0x20)));
            f(c, 0xe4) = std::fmaf(y, f(m, 0x14), zz * -f32(f(m, 0x24)));
            f(c, 0xe8) = std::fmaf(y, f(m, 0x18), zz * -f32(f(m, 0x28)));
            f(c, 0xec) = std::fmaf(y, f(m, 0x1c), zz * -f32(f(m, 0x2c)));
        };
        auto cut = [&](f32 lim) {
            const f32 lx = f(lean, 0), ly = f(lean, 4), lz = f(lean, 8);
            const f32 len = std::sqrt(std::fmaf(lz, lz, std::fmaf(lx, lx, ly * ly)));
            if (!(lim >= len)) {
                const f32 k = lim / len;
                f(c, 0xec) = k * f32(f(c, 0xec));
                f(c, 0xe0) = k * f32(f(c, 0xe0));
                f(c, 0xe4) = k * f32(f(c, 0xe4));
                f(c, 0xe8) = k * f32(f(c, 0xe8));
            }
        };
        // the lean y's target in the air: -t / t / 0 by +0x3a8 bits 6 / 5
        auto air_target = [&](f32 t) {
            const u32 b = w(c, 0x3a8);
            return (b & 0x40) ? -t : (b & 0x20) ? t : 0.0f;
        };
        const u32 st = w(c, 0x168);
        if (st & 0x200) {
            if ((u32(w(c, 0x364)) & 0x1000) && f32(f(c, 0x33c)) >= 1.0f) {
                const f32 lw = f32(f(c, 0x350)) * 16.0f;
                const f32 target = air_target(lw);
                const f32 r = lw / v;
                const f32 y = engine::ease_speed(target, f(lean, 4), up * r, down * r, 0.0f);
                f(lean, 0xc) = 0.0f;
                const f32 zz = lw - std::fabs(y);
                f(lean, 0) = 0.0f;
                f(lean, 4) = y;
                f(lean, 8) = zz;
                lean_vel(y, zz);
                cut(lw);
            } else {
                const f32 target = (u32(w(c, 0x364)) & 0x800) ? 0.0f : air_target(v);
                const f32 y = engine::ease_speed(target, f(lean, 4), up, down, 0.0f);
                f(lean, 4) = y;
                if (!(u32(w(c, 0x364)) & 0x800)) {
                    const f32 lz = f(lean, 8);
                    lean_vel(y, lz);
                    f32 lim = lz;
                    if (!(v < lz)) lim = v;
                    cut(lim);
                } else {
                    const f32 k = std::fmaf(frames, -0.1f, 1.0f);
                    f(c, 0xec) = k * f32(f(c, 0xec));
                    f(c, 0xe0) = k * f32(f(c, 0xe0));
                    f(c, 0xe4) = k * f32(f(c, 0xe4));
                    f(c, 0xe8) = k * f32(f(c, 0xe8));
                }
            }
        } else {
            bool plain = true;
            if ((st & 0x100) && (u32(w(c, 0x364)) & 0x2000)) {
                f(lean, 4) = f(c, 0xe4);
            } else {
                f(lean, 4) = engine::ease_speed(0.0f, f(lean, 4), up, down, 0.0f);
                if (!(u32(w(c, 0x16c)) & 0x8000)) {
                    const f32 vx = f(c, 0xe0), vy = f(c, 0xe4), vz = f(c, 0xe8);
                    const f32 fast = std::fmaf(f32(f(tpl, 0x184)), 16.0f, 16.0f);
                    if (fast > std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)))) creature_jump_check2(rate, c);
                }
                if (u32(w(c, 0x168)) & 4) {
                    lean_vel(f(lean, 4), f(lean, 8));
                    plain = false;
                }
            }
            if (plain) {
                const f32 zz = f(lean, 8);
                const f32 g = std::fmaf(rate * f32(f(tpl, 0x198)), 16.0f, f32(f(c, 0xe4)));
                f(c, 0xe0) = std::fmaf(-f32(f(m, 0x20)), zz, 0.0f);
                f(c, 0xe8) = std::fmaf(-f32(f(m, 0x28)), zz, 0.0f);
                f(c, 0xec) = std::fmaf(-f32(f(m, 0x2c)), zz, 0.0f);
                f(c, 0xe4) = std::fmaf(-f32(f(m, 0x24)), zz, g);
            }
        }
    }
    w(c, 0x26c) = 0;
    w(c, 0x270) = 0xffffffffu;
    engine::actor_point(out, reinterpret_cast<engine::Actor*>(c), push, rate);
    if ((u32(w(c, 0x36c)) & 1) && !(u32(w(c, 0x16c)) & 0x8000)) {
        Vec4 t;
        creature_wall_catch2(rate, &t, c, *out, d, steer);
        *out = t;
        if (u32(w(c, 0x168)) & 0x20) {
            const f32 back = std::fmaf(scale, (f32(f(tpl, 0x24)) * 16.0f) * -2.0f, f(c, 0x128)) * 0.5f;
            *out = Vec4{f32(t.x) - back * f32(f(m, 0x20)), f32(t.y) - back * f32(f(m, 0x24)),
                        f32(t.z) - back * f32(f(m, 0x28)), f32(t.w) - back * f32(f(m, 0x2c))};
            creature_size_set2(c);
            w(c, 0x158) = 0;
            f(c, 0x150) = 0.1f;
            f(c, 0x154) = 1.111f;
            w(c, 0x16c) = u32(w(c, 0x16c)) | 0x100000u;
        }
    }
    if (u32(w(c, 0x36c)) & 0x10) {
        Vec4 t;
        creature_jump_ground_step2(rate, &t, c, *out);
        *out = t;
    }
    Vec4 t;
    creature_step2(rate, &t, c, *out);
    *out = t;
    if (!(u32(w(c, 0x168)) & 0x380)) creature_size_set2(c);
    return out;
}

// @gow2 003a3010  the brain-driven move (GOW1 rope::creature_update's driven branch). f1 the time rate, `push` the
// root motion (zeroed by the move's byte 5 flag 8, or with no move), `ground` the ground's push. The move input +0x370
// becomes the camera's back on a camera turn (0x576758) or while +0x330 counts down (unless the player stops it: clip
// flag 0x20 and a stick past 0.8 or command bit 1); timers +0x324 (+0x368 0x10), +0x320 (+0x16c 1), +0x32c, +0x338.
// After the ride (0x6eeb0) one mover runs: rope, tied (script event 0x422 when it ends), held, +0x16c 8, walk (standing,
// move flags 0x18 == 8, no keep-velocity move), jump, 0x1000, wall or steer; its point is then placed (movement under
// 0.001 on every axis, or a still creature's, is dropped) and the feet planted.
void creature_drive2(f32 rate, u8* c, engine::Vec4 push, engine::Vec4 ground) {
    u8* hv = p8(u32(w(c, 0x1c0)));
    u32 mflags = 0x1f;
    {
        const u32 mv = w(hv, 0xb0);
        bool zero = mv == 0;
        if (!zero) {
            mflags = p8(u32(w(p8(mv), 0x6c)))[5];
            zero = (mflags & 8) != 0;
        }
        if (zero) push = engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f};
    }
    f32 mx = f(c, 0x370), my = f(c, 0x374), mz = f(c, 0x378), mw = f(c, 0x37c);
    engine::Vec4 face = vec_at(c + 0x380);
    const engine::Vec4 aim = vec_at(c + 0x390);
    if (u32(g_00576758) != 0) {
        mx = -f32(f(c, 0x70)), my = -f32(f(c, 0x74)), mz = -f32(f(c, 0x78)), mw = 0.0f;
        face.w = 0.0f;
    }
    if (f32(f(c, 0x330)) > 0.0f) {
        u8* anim = p8(u32(w(c, 0x3b0)));
        const u32 clip = w(anim, 0x9c);
        if ((u32(w(c, 0x16c)) & 0x200000) && clip && (u16(at<be<u16>>(p8(clip), 0)) & 0x20) &&
            (mw > 0.8f || (u32(w(c, 0x3a8)) & 1))) {
            w(anim, 0xa4) = 0;
            f(c, 0x330) = 0.0f;
        } else {
            f32 t = f32(f(c, 0x330)) - rate;
            if (t < 0.0f) t = 0.0f;
            mx = -f32(f(c, 0x70)), my = -f32(f(c, 0x74)), mz = -f32(f(c, 0x78)), mw = 0.0f;
            face.w = 0.0f;
            f(c, 0x330) = t;
            w(c, 0x3a8) = u32(w(c, 0x3a8)) & 0xfffe1200u;
        }
    }
    if ((u32(w(c, 0x368)) & 0x10) && count_down(c, 0x324, rate)) w(c, 0x368) = u32(w(c, 0x368)) & ~0x10u;
    if ((u32(w(c, 0x16c)) & 1) && count_down(c, 0x320, rate)) w(c, 0x16c) = u32(w(c, 0x16c)) & ~1u;
    for (u32 off : {0x32cu, 0x338u}) {
        if (f32(f(c, off)) > 0.0f) {
            f32 t = f32(f(c, off)) - rate;
            if (t < 0.0f) t = 0.0f;
            f(c, off) = t;
        }
    }

    engine::Vec4 d;
    creature_ride2(&d, c, engine::Vec4{mx, my, mz, mw});
    u32 fl = w(c, 0x36c);
    if ((fl & 0x200000) && (u32(w(c, 0x3a8)) & 0x4000)) {
        creature_tie_start2(c);
        fl = w(c, 0x36c);
    }
    {
        const u32 s2 = w(c, 0x16c);
        const u32 bits = (fl >> 5) & 0xf0;
        if (!(u32(w(c, 0x168)) & 0x400) && !(s2 & 8) && !(s2 & 0x8000) && !(s2 & 0x400000) && bits) {
            creature_catch2(c, bits);
            fl = w(c, 0x36c);
        }
    }
    if ((fl & 0x8000) && !(u32(w(c, 0x16c)) & 4) && !(u32(w(c, 0x16c)) & 0x8000) && s32(g_00577de8) == 0xb)
        creature_try_grab2(c, d);

    const engine::Vec4 off{push.x + ground.x, push.y + ground.y, push.z + ground.z, push.w + ground.w};
    engine::Vec4 p{0.0f, 0.0f, 0.0f, 0.0f};
    be<u32> still = 0;
    if (u32(w(c, 0x168)) & 0x400) {
        creature_rope_climb2(rate, &p, c, d, face, push);
    } else if (u32(w(c, 0x168)) & 0x8000) {
        creature_tied_step2(rate, &p, c, d, face);
        if (!(u32(w(c, 0x168)) & 0x8000)) script_event_post2(0x422, w(p8(u32(w(c, 0x3bc))), 8), 0, 0, w(c, 4));
    } else if (u32(w(c, 0x16c)) & 4) {
        creature_hold_move2(rate, &p, c, d, ground);
    } else {
        w(c, 0x364) = u32(w(c, 0x364)) & ~0x400u;
        bool done = false;
        if (u32(w(c, 0x16c)) & 8) {
            creature_carried_step2(rate, &p, c, d);
            done = (u32(w(c, 0x16c)) & 8) != 0;
        }
        if (!done) {
            const u32 ext = (u32(w(c, 0x364)) & 1) ? (mflags >> 4) & 1 : 0;
            bool walked = false;
            if (((mflags & 0x18) == 8 || ext) && (u32(w(c, 0x168)) & 1)) {
                // the moves' events run once this frame, then their keep-velocity flag (as hv_keep_vel2 0x3a25b8)
                if (!(u32(w(p8(u32(w(hv, 0x30))), 0x168)) & 0x2000)) {
                    u8* head = hv + 0xa8;
                    for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0)))) {
                        u8* m = p8(u32(w(n, 8)));
                        const u32 frame = u32(render::g_video.frame);   // (0x822664)
                        if (u32(w(m, 0x50)) != frame) {
                            w(m, 0x50) = frame;
                            move_events2(m);
                        }
                    }
                }
                u32 keep = u32(w(p8(u32(w(hv, 0x44))), 0x5c)) & 0x8000000u;
                u8* head = hv + 0xa8;
                for (u8* n = p8(u32(w(head, 0))); n != head; n = p8(u32(w(n, 0))))
                    keep |= u32(w(p8(u32(w(n, 8))), 0x2b0)) & 0x8000000u;
                if (!keep && !(u32(w(c, 0x16c)) & 0x80)) {
                    creature_walk2(rate, &p, c, d, aim, off, &still);
                    walked = true;
                }
            }
            if (!walked) {
                const u32 st = w(c, 0x168);
                if (st & 0x380) creature_jump_move2(rate, &p, c, d, push);
                else if (st & 0x1000) creature_slide_move2(rate, &p, c, d, aim, off);
                else if ((st & 0x30) && (mflags & 0x18)) creature_wall_move2(rate, &p, c, d, face, off);
                else creature_steer2(rate, &p, c, d, aim, off, s32(mflags & 0x18), &still);
            }
        }
    }

    // the placement
    const u32 st = w(c, 0x168);
    if ((!(st & 0x380) && !(u32(w(c, 0x364)) & 0x2000)) || (u32(w(c, 0x16c)) & 4)) {
        if (st & 0x400) {
            creature_rope_place2(rate, c, p);
        } else if (st & 0x8000) {
            creature_tied_place2(rate, c, p);
        } else {
            const engine::Vec4 old = vec_at(c + 0x80);
            const engine::Mat4 xf = *reinterpret_cast<const engine::Mat4*>(c + 0x50);
            actor_place_smooth2(rate, c, old, p, &xf);
            const f32 eps = 0.001f;   // (0x53aae8)
            if (u32(still) || (std::fabs(f32(f(c, 0x80)) - old.x) < eps && std::fabs(f32(f(c, 0x84)) - old.y) < eps &&
                               std::fabs(f32(f(c, 0x88)) - old.z) < eps)) {
                f(c, 0x80) = old.x, f(c, 0x84) = old.y, f(c, 0x88) = old.z, f(c, 0x8c) = old.w;
            }
        }
    } else {
        creature_jump_face2(rate, c, p);
    }
    if ((u32(w(c, 0x16c)) & 4) && (u32(w(c, 0x190)) & 1)) {
        f(c, 0x100) = p.x - f32(g_00577b74[0]);
        f(c, 0x104) = p.y - f32(g_00577b74[1]);
        f(c, 0x108) = p.z - f32(g_00577b74[2]);
        f(c, 0x10c) = p.w - f32(g_00577b74[3]);
    }
    foe::phys_actor_follow_joint(reinterpret_cast<engine::PhysActor*>(c));
    const u32 st2 = w(c, 0x168), s2 = w(c, 0x16c);
    if (s32(w(c, 0x3d0)) != -1 && ((st2 & 1) || (st2 & 2)) && !(s2 & 0x800000) &&
        !((s2 & 4) && (u32(w(c, 0x190)) & 4)))
        creature_plant_feet2(c, engine::Vec4{p.x, f32(f(c, 0x84)), p.z, p.w});
}

}  // namespace gowc::game
