// SuperMedo God of War Collection PC - decompiled GOW1: the push object's frame (PushObject vtable slot 2,
// 0x6a984) and the physics it runs (the class itself is A's game/actor.h / actor.cpp).
//
// A push object (the "PushPull" behaviour's block, crate, lever or wheel) runs one of nine kinds (the Push
// template entry's +0x14): 0 / 7 / 8 a free body that is pushed, falls and slides (this file's physics),
// 1..4 an animation the push winds forwards or back (0x6b100), 5 / 6 a wheel (0x6d950).
//
// Fields of the Push template entry (PushObject::tmpl) used here: +0x12 its id (kind 8 bodies 0x1bf..0x1c4
// have extra collision probes), +0x20 the floating depth (0..1, of the box height), +0x24 the top speed
// (/16), +0x5c the slide sound, +0x74 the bump sound, +0x8c the landing sound.
//
// PushObject +0x280 (u16) sound bits: 1 the slide sound plays, 2 a bump this frame, 4 a landing this frame;
// the frame keeps only 0x540 of it.
#include "gow1/game/actor.h"
#include "gow1/game/player.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/coll_query.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/core/trig.h"
#include "gow1/game/script_entities.h"
#include "gow1/foe/actor_util.h"
#include "gow1/rope/creature.h"
#include "gow1/vfs/tweak_template.h"
#include "sdk/libc.h"

#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>

extern "C" {
extern gowc::be<gowc::f32> g_0052b750;       // the frame's scaled step
extern gowc::be<gowc::f32> g_00539bf8;       // the gravity scale
extern gowc::be<gowc::u32> g_00539c34;       // a float: the steepest ground a body rests on (cos)
extern gowc::be<gowc::u32> g_00539c3c;       // the collision material's flags field offset
extern gowc::be<gowc::u32> g_00539c60;       // the collision material's "SheetFX" field offset
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b180;   // the MFX template (game_templates.cpp)
extern gowc::be<gowc::u32> g_00563984;       // the default level (its collision)
extern gowc::be<gowc::u32> g_player_obj;     // the player object (+4 its creature)
}

namespace gowc::game {
struct PlayerStatsTweaks;
extern PlayerStatsTweaks g_player_stats_tweaks;   // 0x53a710 effects_misc.cpp (+0x50 the fall hurt height)
struct CombatFileStatics;
extern CombatFileStatics g_combat_files;         // 0x560a48 behaviours.cpp: +0 the watched grids' count, +4 the grids
}

namespace gowc::engine {
struct C26Obj;
void c26_obj_stop(C26Obj* o);                // 0x1b04a0 level_sets.cpp
void c26_obj_set_pitch(void* o, s32 v);      // 0x1aebd8 foe/stance_speed.cpp
void c26_obj_play(C26Obj* o, u32 sound);     // 0x1af2f0 level_sets.cpp
void actor_set_state(Actor* a, u32 s);       // 0x667c8 actor.cpp (state 1)
void phys_actor_stop(PhysActor* a);          // 0x66788 actor.cpp
Vec4* actor_point(Vec4* out, Actor* a, Vec4 off, f32 t);   // 0x46fb8 actor.cpp
void actor_set_xform(Actor* a, const Mat4* m);              // 0x60db4 actor.cpp
}

namespace gowc::game {
s32 saved_push_find(engine::Instance* in, u8* state, void* push);   // 0xdc6f4 behaviours.cpp
}

namespace gowc::engine {

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

const u8* tmpl_of(PushObject* o) { return reinterpret_cast<const u8*>(o->tmpl.get()); }
f32 tmpl_f(PushObject* o, u32 off) { return *reinterpret_cast<const be<f32>*>(tmpl_of(o) + off); }
f32 as_f32(u32 bits) { return std::bit_cast<f32>(bits); }

ObjClass* level() { return ptr<ObjClass>(u32(g_00563984)); }

// the instance's flags word (+0xec)
be<u32>& inst_flags(PushObject* o) { return fld<be<u32>>(o->instance.get(), 0xec); }

// vtable slot 25: the push speed scale (1 for push objects)
f32 push_speed_scale(PushObject* o) { return reinterpret_cast<f32 (*)(Actor*)>(o->vt.get()[25])(o); }

// the move this frame scales the step by (0.25 + 0.75 of slot 25) x _158
f32 push_step(PushObject* o) {
    const f32 step = g_0052b750;
    const f32 k = push_speed_scale(o);
    return step * (std::fma(k, 0.25f, 0.75f) * f32(o->_158));
}

// the collision query of the box probes: walls only, the body push-out report
void query_walls(PushObject* o, u32 mask) {
    CollQuery& q = g_coll_query;
    q._00 = ~(u32(o->_240) | 0x6b1ff3u);
    q.mask = mask | (u32(o->_244) & 0x4300000u) | 0x10042u;
    q.report = rope::body_report_wall;
    q._10[1] = addr_of(o->instance.get());
    q._10[5] = 0;
    q.flags = 2;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = 0;
}

// the impact marks (+0x13c .. +0x14c, state bit 30) a bump or a fall into water sets
void mark_impact(PushObject* o, u32 v14c) {
    o->_13c.z = 0.1f;
    o->_13c.w = 1.0f;
    fld<be<u32>>(o, 0x14c) = v14c;
    o->state = u32(o->state) | 0x40000000u;
}

}  // namespace

// @gow1 000667dc  motion state 2 (sliding)
void push_state_slide(PhysActor* a) { a->state = (u32(a->state) & 0xfffff800u) | 2; }
// @gow1 000667f0  motion state 0x80 (floating)
void push_state_float(PhysActor* a) { a->state = (u32(a->state) & 0xfffff800u) | 0x80; }
// @gow1 00066804  motion state 0x100 (sinking)
void push_state_sink(PhysActor* a) { a->state = (u32(a->state) & 0xfffff800u) | 0x100; }

// While tied (the actor it rides, link2, has tie bit 1) the position follows: point.y up the transform's row
// 1 from row 3, plus the other's +0xf8 move (its y ignored); the velocity is dropped. Else 0.
// @gow1 00066818
Vec4* push_object_ride_pos(Vec4* out, PushObject* o) {
    out->x = 0.0f;
    out->y = 0.0f;
    out->z = 0.0f;
    out->w = 0.0f;
    if (!(u32(o->link2->_180) & 1)) return out;
    const f32 py = o->point.y;
    const f32 y = std::fma(py, f32(o->xf.m[5]), f32(o->xf.m[13]));
    const f32 z = std::fma(py, f32(o->xf.m[6]), f32(o->xf.m[14]));
    const f32 x = std::fma(py, f32(o->xf.m[4]), f32(o->xf.m[12]));
    const f32 w = std::fma(py, f32(o->xf.m[7]), f32(o->xf.m[15]));
    out->y = y;
    out->z = z;
    out->x = x;
    out->w = w;
    Actor* other = o->link2;
    out->y = y + 0.0f;
    out->x = x + f32(other->_0f8.x);
    out->w = w + f32(other->_0f8.w);
    out->z = z + f32(other->_0f8.z);
    o->vel.x = 0.0f;
    o->vel.w = 0.0f;
    o->vel.y = 0.0f;
    o->vel.z = 0.0f;
    return out;
}

// The push object's sounds after a move to `to`: moving on the ground (state 1 / 2) more than 0.01 starts the
// slide sound on body2 (unless it already played, prev bit 1) and pitches it by the speed against the top
// speed; else it stops. A new bump (bit 2, not in prev) plays the bump sound, a landing (bit 4) the landing
// sound on body (bit 4 then cleared).
// @gow1 000668dc
void push_object_sounds(PushObject* o, u32 prev, Vec4 to) {
    const u32 st = o->state;
    u16 bits;
    if ((st & 1) || (st & 2)) {
        const f32 dx = f32(o->_0f8.x) - f32(to.x);
        const f32 dy = f32(o->_0f8.y) - f32(to.y);
        const f32 dz = f32(o->_0f8.z) - f32(to.z);
        const f32 d = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
        if (d > 0.01f) {
            if (!(prev & 1)) {
                if (void* s = find_named(reinterpret_cast<const char*>(tmpl_of(o) + 0x5c)))
                    c26_obj_play(reinterpret_cast<C26Obj*>(o->body2.get()), addr_of(s));
            }
            const f32 top = tmpl_f(o, 0x24) * 16.0f;
            const f32 v = ((d / f32(g_0052b750)) / top) * 65535.0f * 0.25f;
            c26_obj_set_pitch(o->body2.get(), s32(v) - 0x8000);
            bits = u16(u16(o->_280) | 1);
            o->_280 = bits;
        } else if (!(prev & 1)) {
            bits = o->_280;
        } else {
            c26_obj_stop(reinterpret_cast<C26Obj*>(o->body2.get()));
            bits = o->_280;
        }
    } else {
        c26_obj_stop(reinterpret_cast<C26Obj*>(o->body2.get()));
        bits = o->_280;
    }
    if ((bits & 2) && !(prev & 2)) {
        if (void* s = find_named(reinterpret_cast<const char*>(tmpl_of(o) + 0x74)))
            c26_obj_play(reinterpret_cast<C26Obj*>(o->body.get()), addr_of(s));
        bits = o->_280;
    }
    if (bits & 4) {
        if (void* s = find_named(reinterpret_cast<const char*>(tmpl_of(o) + 0x8c)))
            c26_obj_play(reinterpret_cast<C26Obj*>(o->body.get()), addr_of(s));
        o->_280 = u16(u16(o->_280) & ~4u);
    }
}

// Every class 30 value (types 0..10) of the instance named "scrape..." gets v.
// @gow1 00066b00
void push_object_set_scrape(f32 v, PushObject* o) {
    for (void* link = o->instance->children[child_slot(30)].get(); link;
         link = *static_cast<bep<void>*>(link)) {
        // (the PS3 takes a link of 0x14 as no object; the list never holds one)
        u8* c = static_cast<u8*>(link) - 0x1c;
        if (((u32(fld<be<u32>>(c, 8)) >> 16) & 0xfff) > 10) continue;
        const u8* def = fld<bep<u8>>(c, 0xa8).get();
        const char* name = reinterpret_cast<const char*>(fld<bep<u8>>(const_cast<u8*>(def), 0x1c).get() + 0x28);
        if (sdk::strnicmp(name, "scrape", 6) != 0) continue;
        fld<be<f32>>(c, 0xb4) = v;
    }
}

// The "scrape" values follow the slide speed (0..1 of the top speed) while moving on the ground.
// @gow1 00066be0
void push_object_scrape(PushObject* o, Vec4 to) {
    f32 v = 0.0f;
    const u32 st = o->state;
    if ((st & 1) || (st & 2)) {
        const f32 dx = f32(o->_0f8.x) - f32(to.x);
        const f32 dy = f32(o->_0f8.y) - f32(to.y);
        const f32 dz = f32(o->_0f8.z) - f32(to.z);
        const f32 d = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, dy * dy)));
        if (d > 0.01f) {
            v = (d / f32(g_0052b750)) / (tmpl_f(o, 0x24) * 16.0f);
            if (v <= 0.0f) {
                push_object_set_scrape(0.0f, o);
                return;
            }
            if (v >= 1.0f) v = 1.0f;
        }
    }
    push_object_set_scrape(v, o);
}

// A floating body (state 0x80) that finds ground under p: above half its height over the water line (+0x21c)
// it is on the ground (state 1), else it stays where it was.
// @gow1 00066ca0
Vec4* push_object_float_ground(Vec4* out, PushObject* o, Vec4 p) {
    if (u32(o->state) & 0x80) {
        const Vec4 keep = p;
        be<f32> dot[10];
        if (rope::creature_ground_test(o, &p, o->_108, 0x8020000, dot) != 0) {
            const f32 line = std::fma(f32(o->size.y), -0.5f, as_f32(u32(o->_21c)));
            if (f32(p.y) > line) actor_set_state(o, 1);
            else p = keep;
        }
    }
    out->y = p.y;
    out->x = p.x;
    out->z = p.z;
    out->w = p.w;
    return out;
}

// Water under the box (the floating depth of the Push entry): a resting body that falls into it sinks
// (0x100, splash); a floating one stays afloat while there is water, else stops; a rising one floats
// (splash), else it sinks.
// @gow1 00066de4
void push_object_water(PushObject* o, Vec4* p) {
    const u32 moving = u32(o->state) & 0x380;
    const f32 k = 1.0f - tmpl_f(o, 0x20);
    const f32 h = std::fma(k, f32(o->size.y), -f32(o->point.y));
    if (moving == 0) {
        if (f32(o->vel.y) <= 0.0f && rope::creature_water_test(o, p, o->_108, h, 0, 0) != 0) {
            push_state_sink(o);
            mark_impact(o, moving);
        }
        return;
    }
    if ((u32(o->state) & 0x80) && k < 1.0f) {
        if (rope::creature_water_test(o, p, o->_108, h, 0, 1) != 0) push_state_float(o);
        else phys_actor_stop(o);
        return;
    }
    if (f32(o->vel.y) > 0.0f && rope::creature_water_test(o, p, o->_108, h, 0, 1) != 0) {
        push_state_float(o);
        mark_impact(o, 0);
        return;
    }
    push_state_sink(o);
}

// The box's side walls around p: rays from p along -row 0 x size.x / 2 (A) and -row 2 x size.z / 2 (B) and
// their sums, then four more from p lifted by the box height (row 1 x +0x138). Result bits: 2 B - A, 4 -A - B,
// 8 A - B, 0x10 A + B, 0x20 B, 0x40 -A, 0x80 -B, 0x100 A.
// @gow1 000677b0
u32 push_object_walls(PushObject* o, Vec4* p, u32 mask) {
    const be<f32>* m = o->xf.m;
    const f32 sx = -f32(o->size.x);
    const f32 sz = o->size.z;
    const f32 h = o->_138;
    const f32 ax = (sx * f32(m[0])) * 0.5f, ay = (sx * f32(m[1])) * 0.5f;
    const f32 az = (sx * f32(m[2])) * 0.5f, aw = (sx * f32(m[3])) * 0.5f;
    const f32 bx = (-f32(m[8]) * sz) * 0.5f, by = (-f32(m[9]) * sz) * 0.5f;
    const f32 bz = (-f32(m[10]) * sz) * 0.5f, bw = (-f32(m[11]) * sz) * 0.5f;
    const Vec4 up{h * f32(m[4]), h * f32(m[5]), h * f32(m[6]), h * f32(m[7])};
    const Vec4 centre{std::fma(h * f32(m[4]), 0.5f, f32(p->x)), std::fma(h * f32(m[5]), 0.5f, f32(p->y)),
                      std::fma(h * f32(m[6]), 0.5f, f32(p->z)), std::fma(h * f32(m[7]), 0.5f, f32(p->w))};
    const Vec4 A{ax, ay, az, aw};
    const Vec4 nA{-ax, -ay, -az, -aw};
    const Vec4 B{bx, by, bz, bw};
    const Vec4 nB{-bx, -by, -bz, -bw};
    const Vec4 BmA{bx + -ax, by + -ay, bz + -az, bw + -aw};
    const Vec4 BpA{bx + ax, by + ay, bz + az, bw + aw};
    const Vec4 AmB{ax - bx, ay - by, az - bz, aw - bw};
    const Vec4 nAmB{-ax - bx, -ay - by, -az - bz, -aw - bw};
    query_walls(o, mask);
    level_query_begin(level(), centre, 48.0f);
    u32 r = rope::body_ray(o, p, B) != 0 ? 0x20 : 0;
    if (rope::body_ray(o, p, BmA)) r |= 2;
    if (rope::body_ray(o, p, nA)) r |= 0x40;
    if (rope::body_ray(o, p, BpA)) r |= 0x10;
    if (rope::body_ray(o, p, A)) r |= 0x100;
    if (rope::body_ray(o, p, nAmB)) r |= 4;
    if (rope::body_ray(o, p, AmB)) r |= 8;
    if (rope::body_ray(o, p, nB)) r |= 0x80;
    Vec4 top{f32(up.x) + f32(p->x), f32(up.y) + f32(p->y), f32(up.z) + f32(p->z), f32(up.w) + f32(p->w)};
    if (rope::body_ray(o, &top, BpA)) r |= 0x10;
    if (rope::body_ray(o, &top, BmA)) r |= 2;
    if (rope::body_ray(o, &top, AmB)) r |= 8;
    if (rope::body_ray(o, &top, nAmB)) r |= 4;
    level_query_end(level());
    p->y = f32(top.y) - f32(up.y);
    p->z = f32(top.z) - f32(up.z);
    p->w = f32(top.w) - f32(up.w);
    p->x = f32(top.x) - f32(up.x);
    return r;
}

// One probe of the kind 8 bodies: from the point at = (along row 0, up, along -row 2) x 16 off p, eight rays
// of reach (row 0 x r.x, -row 2 x r.z, x 16) and their sums. Bits: 2 F - R, 4 -R - F, 8 R - F, 0x10 F + R,
// 0x20 F, 0x40 -R, 0x80 -F, 0x100 R; p follows the probe point.
// @gow1 000691ec
u32 push_object_probe(PushObject* o, Vec4* p, Vec4 at, Vec4 r, u32 mask) {
    const be<f32>* m = o->xf.m;
    const f32 a0 = at.x, a1 = at.y, a2 = at.z;
    const f32 offx = std::fma(-f32(m[8]) * a2, 16.0f, std::fma(a0 * f32(m[0]), 16.0f, 0.0f));
    const f32 offw = std::fma(-f32(m[11]) * a2, 16.0f, std::fma(a0 * f32(m[3]), 16.0f, 0.0f));
    const f32 offy = std::fma(-f32(m[9]) * a2, 16.0f, std::fma(a0 * f32(m[1]), 16.0f, a1 * 16.0f));
    const f32 offz = std::fma(-f32(m[10]) * a2, 16.0f, std::fma(a0 * f32(m[2]), 16.0f, 0.0f));
    const f32 rx = r.x, rz = r.z;
    const Vec4 R{(rx * f32(m[0])) * 16.0f, (rx * f32(m[1])) * 16.0f, (rx * f32(m[2])) * 16.0f, (rx * f32(m[3])) * 16.0f};
    const Vec4 F{(-f32(m[8]) * rz) * 16.0f, (-f32(m[9]) * rz) * 16.0f, (-f32(m[10]) * rz) * 16.0f,
                 (-f32(m[11]) * rz) * 16.0f};
    const f32 Rx = R.x, Ry = R.y, Rz = R.z, Rw = R.w, Fx = F.x, Fy = F.y, Fz = F.z, Fw = F.w;
    Vec4 c{offx + f32(p->x), offy + f32(p->y), offz + f32(p->z), offw + f32(p->w)};
    query_walls(o, mask);
    level_query_begin(level(), c, 32.0f);
    u32 bits = rope::body_ray(o, &c, Vec4{Fx + -Rx, Fy + -Ry, Fz + -Rz, Fw + -Rw}) != 0 ? 2 : 0;
    if (rope::body_ray(o, &c, Vec4{Fx + Rx, Fy + Ry, Fz + Rz, Fw + Rw})) bits |= 0x10;
    if (rope::body_ray(o, &c, Vec4{-Rx - Fx, -Ry - Fy, -Rz - Fz, -Rw - Fw})) bits |= 4;
    if (rope::body_ray(o, &c, Vec4{Rx - Fx, Ry - Fy, Rz - Fz, Rw - Fw})) bits |= 8;
    if (rope::body_ray(o, &c, F)) bits |= 0x20;
    if (rope::body_ray(o, &c, R)) bits |= 0x100;
    if (rope::body_ray(o, &c, Vec4{-Fx, -Fy, -Fz, -Fw})) bits |= 0x80;
    if (rope::body_ray(o, &c, Vec4{-Rx, -Ry, -Rz, -Rw})) bits |= 0x40;
    level_query_end(level());
    p->y = f32(c.y) - offy;
    p->z = f32(c.z) - offz;
    p->w = f32(c.w) - offw;
    p->x = f32(c.x) - offx;
    return bits;
}

// The velocity of a free body this frame and where it goes (actor_point with the push `drive` added):
// on the ground (state 1) without a push and at rest, or riding nothing (+0x238), it stays put (*still
// set: no physics this frame unless bit 2 of +0x282 asks for it). Else gravity (x16) pulls it, capped at
// -800 while falling (0x4c), the speed at the top speed on the ground; a body over its top speed (+0x282 bit
// 2) loses the instance flag 0x800 until it is back under it. In water (0x380) the drag is 0.5 and a sinking
// body (0x100) drifts up or down by the floating depth's sign, slowed below -1.6 x gravity.
// @gow1 000696c8 @gow1-inline 00069830
Vec4* push_object_velocity(Vec4* out, PushObject* o, be<u32>* still, Vec4 drive) {
    const f32 t = push_step(o);
    Vec4& v = o->vel;
    Vec4 tmp;
    if (!(u32(o->state) & 0x380)) {
        foe::vel_drag(1.0f, t, &tmp, v);
        v = tmp;
        if (u32(o->state) & 1) {
            if (o->_238 != 0) {
                *still = 0;
            } else if (f32(drive.x) == 0.0f && f32(drive.y) == 0.0f && f32(drive.z) == 0.0f && f32(drive.w) == 0.0f &&
                       f32(v.x) == 0.0f && f32(v.z) == 0.0f) {
                *still = ((u32(o->_282) ^ 2) >> 1) & 1;
            } else {
                *still = 0;
            }
        }
        if (*still == 0) {
            const f32 x = f32(v.x) + 0.0f;
            const f32 z = f32(v.z) + 0.0f;
            const f32 w = f32(v.w) + 0.0f;
            const f32 g = t * f32(g_00539bf8);
            const f32 y = std::fma(g, -16.0f, f32(v.y));
            v.x = x;
            v.z = z;
            v.w = w;
            v.y = y;
            if (u32(o->state) & 0x4c) {
                if (y < -800.0f) v.y = -800.0f;
            } else {
                const f32 vy = v.y, vx = v.x, vz = v.z;
                const f32 speed = std::sqrt(std::fma(vz, vz, std::fma(vx, vx, vy * vy)));
                const f32 top = tmpl_f(o, 0x24) * 16.0f;
                if (!(o->_282 & 2)) {
                    if (top <= speed) {
                        const f32 s = top / speed;
                        v.w = s * w;
                        v.x = s * x;
                        v.y = s * y;
                        v.z = s * z;
                    }
                } else if (speed < top) {
                    o->_282 = u8(o->_282 & ~2u);
                    inst_flags(o) = u32(inst_flags(o)) | 0x800u;
                } else {
                    inst_flags(o) = u32(inst_flags(o)) & ~0x800u;
                }
            }
        }
    } else {
        foe::vel_drag(0.5f, t, &tmp, v);
        v = tmp;
        if (u32(o->state) & 0x100) {
            const f32 dir = tmpl_f(o, 0x20) > 0.0f ? 0.025f : -0.025f;
            const f32 x = f32(tmp.x), y = f32(tmp.y), z = f32(tmp.z), w = f32(tmp.w);
            const f32 grav = g_00539bf8;
            v.w = w + 0.0f;
            v.x = x + 0.0f;
            v.z = z + 0.0f;
            v.y = std::fma((t * grav) * 16.0f, dir, y);
            const f32 g2 = g_00539bf8;
            const f32 vy = v.y;
            if (vy < (g2 * 0.1f) * -16.0f) v.y = vy - ((t * g2) * 16.0f) * -4.0f;
        }
    }
    actor_point(out, o, drive, t);
    return out;
}

// the PS3 message 0x40f (a push object hit or landed) posted to the behaviours (class 21)
struct PushHitMsg {
    be<u16> id;      // 0x00 0x40f
    u8 _02[2];
    be<s32> amount;  // 0x04
    be<u32> _08;     // 0x08
    be<u32> _0c;     // 0x0c
    be<u32> _10;     // 0x10
};

namespace {
void post_hit(PushObject* o, s32 amount, u32 b) {
    PushHitMsg m{};
    m.id = 0x40f;
    m.amount = amount;
    m._08 = b;
    m._0c = 0;
    m._10 = 0;
    message_post(g_006cffd0[0x15].get(), o->instance.get(), &m);
}

// the extra probes of the kind 8 bodies by their Push entry id: (at, reach) in units of 16
struct Probe { f32 ax, ay, az, rx, rz; };
u32 probe_all(PushObject* o, Vec4* p, const Probe* list, u32 n) {
    u32 r = 0;
    for (u32 i = 0; i < n; ++i) {
        const Probe& q = list[i];
        r |= push_object_probe(o, p, Vec4{q.ax, q.ay, q.az, 0.0f}, Vec4{q.rx, 0.0f, q.rz, 0.0f}, 0x8020000);
    }
    return r;
}
}  // namespace

// The free body's move to p: pushed out of other bodies and walls (kind 8 bodies 0x1bf..0x1c4 probe their own
// shapes instead), the velocity loses what pushes into the wall (a hard bump, < -8, sets sound bit 2), then
// in water the float test, else the ceiling (rising) or the ground: a fall that lands plays the landing (bit 4)
// and hurts the hero standing on it (message 0x40f by the fall speed / 16 when over the PlayerStats limit,
// else over 3 for anyone); a flat enough, non-slippery ground under a slow body puts it to rest (state 1), else
// it slides (2). Last the segment from the previous position to p must be free (up to 4 tries pulled back
// 0.05 off the wall; then the previous position).
// @gow1 00069afc
Vec4* push_object_move(Vec4* out, PushObject* o, Vec4 p) {
    static const Probe k1bf[] = {{0, 1, 0, 1, 1}};
    static const Probe k1c0[] = {{0, 1, 0, 1, 1}, {0, 3, 0, 1, 1}};
    static const Probe k1c1[] = {{0, 1, 0, 1, 1}, {1, 3, 0, 2, 1}, {2, 5, 0, 1, 1}, {1, 7, 0, 2, 1}};
    static const Probe k1c2[] = {{0, 1, 0, 1, 1}, {0, 3, 0, 1, 1}, {0, 5, 0, 1, 1}, {0, 7, 0, 1, 1}};
    static const Probe k1c3[] = {{0, 1, 0, 1, 1}, {0, 3, 0, 1, 1}, {0, 5, 0, 1, 1}, {0, 7, 1, 1, 2}};
    static const Probe k1c4[] = {{0, 1, 0, 1, 1}, {0, 3, 0, 1, 1}, {0, 5, 0, 3, 1}};
    const u32 mask = (u32(o->_244) & 0x4300000u) | 0x2030002u;
    for (u32 tries = 0;; ++tries) {
        u32 hit = rope::body_push_test(o, &p);
        const f32 x0 = p.x, z0 = p.z, w0 = p.w;
        if (s16(u16(o->kind)) == 8) {
            switch (u16(u16(*reinterpret_cast<const be<u16>*>(tmpl_of(o) + 0x12)) - 0x1bf)) {
            case 0: hit |= probe_all(o, &p, k1bf, 1); break;
            case 1: hit |= probe_all(o, &p, k1c0, 2); break;
            case 2: hit |= probe_all(o, &p, k1c1, 4); break;
            case 3: hit |= probe_all(o, &p, k1c2, 4); break;
            case 4: hit |= probe_all(o, &p, k1c3, 4); break;
            case 5: hit |= probe_all(o, &p, k1c4, 3); break;
            default: break;
            }
        } else {
            hit |= push_object_walls(o, &p, 0x8020000);
        }
        if (hit != 0) {
            const f32 dx = f32(p.x) - x0;
            const f32 dz = f32(p.z) - z0;
            const f32 dw = f32(p.w);
            const f32 len = std::sqrt(std::fma(dz, dz, std::fma(dx, dx, 0.0f)));
            f32 nx, ny, nz;
            if (len == 0.0f) {
                nx = dx;
                ny = 0.0f;
                nz = dz;
            } else {
                const f32 inv = 1.0f / len;
                ny = inv * 0.0f;
                nz = dz * inv;
                nx = dx * inv;
            }
            const f32 dot = std::fma(nz, f32(o->vel.z), std::fma(nx, f32(o->vel.x), ny * f32(o->vel.y)));
            if (dot < 0.0f) {
                const f32 a = std::fabs(dot);
                const f32 vx = std::fma(nx, a, f32(o->vel.x));
                const f32 vy = std::fma(ny, a, f32(o->vel.y));
                const f32 vz = std::fma(nz, a, f32(o->vel.z));
                const f32 vw = std::fma(dw - w0, a, f32(o->vel.w));
                o->vel.x = vx;
                o->vel.y = vy;
                o->vel.z = vz;
                o->vel.w = vw;
            }
            if (dot < -8.0f) o->_280 = u16(u16(o->_280) | 2);
            if (f32(o->_13c.z) == 1.0f) mark_impact(o, 0);
        }
        if (u32(o->state) & 0x380) {
            Vec4 q;
            push_object_float_ground(&q, o, p);
            p = q;
        } else if (!(f32(o->vel.y) <= 0.0f)) {
            be<f32> dot[10];
            rope::creature_ceiling_test(o, &p, o->_108, 0x8020000, dot);
        } else {
            const f32 vx = o->vel.x, vy = o->vel.y, vz = o->vel.z, vw = o->vel.w;
            const f32 py0 = p.y;
            be<f32> dot[10];
            const s32 gt = rope::creature_ground_test(o, &p, o->_108, 0x8020000, dot);
            if (gt == 0) {
                if (!(u32(o->state) & 0x380)) phys_actor_stop(o);
            } else {
                bool rest_check = true;
                if (u32(o->state) & 0x4c) {
                    if (f32(p.y) < py0) {
                        p.y = py0;
                        o->vel.w = vw;
                        o->vel.x = vx;
                        o->vel.y = vy;
                        o->vel.z = vz;
                        rest_check = false;
                    } else if (!(o->_282 & 1)) {
                        const f32 fall = vy * -0.0625f;
                        o->_280 = u16(u16(o->_280) | 4);
                        u8* hero = fld<bep<u8>>(ptr<u8>(u32(g_player_obj)), 4).get();
                        const bool on_it = u32(fld<be<u32>>(hero, 0x31c)) == addr_of(o->instance.get());
                        // standing on it: the PlayerStats limit; else anything over 3
                        const f32 limit = on_it ? f32(fld<be<f32>>(&game::g_player_stats_tweaks, 0x50)) : 3.0f;
                        if (fall > limit) post_hit(o, s32(fall), 1);
                    }
                }
                if (rest_check) {
                    const u32 mat = u32(o->_220) + u32(g_00539c3c);
                    if (f32(dot[0]) > as_f32(u32(g_00539c34)) && !(u32(*ptr<be<u32>>(mat)) & 0x40020u) &&
                        std::sqrt(std::fma(vz, vz, std::fma(vx, vx, 0.0f))) < 1.6f) {
                        o->vel.z = vz;
                        o->vel.x = vx;
                        actor_set_state(o, 1);
                    } else {
                        push_state_slide(o);
                    }
                }
            }
        }
        CollQuery& q = g_coll_query;
        q._00 = 0xff94e00cu;
        q.flags = 2;
        q._10[1] = addr_of(o->instance.get());
        q._10[5] = 0;
        q.mask = mask;
        q.report = rope::body_report_mark;
        q._10[0] = 0;
        q._10[2] = 0;
        q._10[3] = 0;
        q._10[4] = 0;
        if (level_hit_segment(level(), o->_108, p) == 0) break;
        const CollHit& h = g_coll_hit;
        p.y = std::fma(f32(h.normal.y), 0.05f, f32(h.point.y));
        p.z = std::fma(f32(h.normal.z), 0.05f, f32(h.point.z));
        p.w = std::fma(f32(h.normal.w), 0.05f, f32(h.point.w));
        p.x = std::fma(f32(h.normal.x), 0.05f, f32(h.point.x));
        if (tries == 3) {
            p = o->_108;
            break;
        }
    }
    *out = p;
    return out;
}

namespace {
be<f32>& last_time(PushObject* o) { return fld<be<f32>>(o, 0x258); }        // the clip time last frame
be<f32>& anim_speed(PushObject* o) { return fld<be<f32>>(o->anim.get(), 0x3c); }
u32 tmpl_u(PushObject* o, u32 off) { return *reinterpret_cast<const be<u32>*>(tmpl_of(o) + off); }

void anim_ensure_active(Obj* a) {
    if (u16(a->state) & kObjStateActive) return;
    ObjClass* m = obj_class_of(a);
    m->vt->activate(m, a);
}

void play_named(PushObject* o, u32 off) {
    if (void* s = find_named(reinterpret_cast<const char*>(tmpl_of(o) + off)))
        c26_obj_play(reinterpret_cast<C26Obj*>(o->body.get()), addr_of(s));
}

// the speed eases back to rest by the template's +0x2c per step
void wind_decay(PushObject* o) {
    const f32 step = g_0052b750;
    const f32 sp = o->_250;
    f32 v;
    if (sp > 0.0f) {
        v = sp - tmpl_f(o, 0x2c) * step;
        if (v < 0.0f) v = 0.0f;
    } else {
        v = std::fma(tmpl_f(o, 0x2c), step, sp);
        if (v > 0.0f) v = 0.0f;
    }
    o->_250 = v;
}

// pushed (+0x28 a step, at most +0x34) the way the tie leans
void wind_push(PushObject* o, f32 dir) {
    const f32 step = g_0052b750;
    const f32 top = tmpl_f(o, 0x34);
    f32 sp;
    if (dir > 0.0f) {
        sp = std::fma(tmpl_f(o, 0x28), step, f32(o->_250));
        if (sp >= top) sp = top;
    } else {
        sp = o->_250 - tmpl_f(o, 0x28) * step;
        if (sp <= -top) sp = -top;
    }
    o->_250 = sp;
}

// running back by itself (+0x30 a step, at most +0x38)
void wind_return(PushObject* o, f32 dir) {
    const f32 step = g_0052b750;
    const f32 top = tmpl_f(o, 0x38);
    f32 sp;
    if (dir > 0.0f) {
        sp = std::fma(tmpl_f(o, 0x30), step, f32(o->_250));
        if (sp >= top) sp = top;
    } else {
        sp = o->_250 - tmpl_f(o, 0x30) * step;
        if (sp <= -top) sp = -top;
    }
    o->_250 = sp;
}
}  // namespace

// The progress script event (0x3ff) when the wound percentage or the speed (both *100) changed: the clip
// time `t` of `len` as 0..100 (100 only at the end), with the PushPull data's arg and the tied actor's instance.
// @gow1 0006735c
void push_object_progress(f32 t, f32 len, f32 speed, PushObject* o) {
    s32 pct = s32((t * 100.0f) / len + 0.5f);
    if (pct <= 0) pct = 0;
    else if (pct > 99) pct = t >= len ? 100 : 99;
    const s32 spd = s32(speed * 100.0f);
    if (s32(u32(o->_264)) == pct && fld<be<s32>>(o, 0x268) == spd) return;
    o->_264 = u32(pct);
    fld<be<s32>>(o, 0x268) = spd;
    if (Actor* l = o->link2.get()) o->_270 = addr_of(l->instance.get());
    game::script_event_post(0x3ff, u32(pct), u32(s32(o->arg)), u32(spd), ptr<Instance>(u32(o->_270)));
}

// How far the tied actor's (flat) motion runs along the forward row of the model joint `joint` (against
// it when the tie is the other side, +0x180 < 0): > 0 winds forwards.
// @gow1 00068200
f32 push_object_joint_dot(PushObject* o, s32 joint) {
    Model* m = o->instance->model.get();
    if (u64(m->stamp) != u64(g_xform_stamp)) model_update(m, g_xform_stamp);
    const Mat4& j = m->world_joints.get()[joint];
    f32 rx = j.m[8], ry = j.m[9], rz = j.m[10];
    if (s32(o->_180) < 0) {
        rx = -rx;
        ry = -ry;
        rz = -rz;
    }
    const Vec4& v = o->link2->vel;
    const f32 x = v.x, z = v.z;
    const f32 len = std::sqrt(std::fma(z, z, std::fma(x, x, 0.0f)));
    f32 nx = x, nz = z, ny = 0.0f;
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        nz = z * inv;
        nx = x * inv;
        ny = inv * 0.0f;
    }
    return std::fma(nz, rz, std::fma(nx, rx, ny * ry));
}

// The first frame after a load: the saved state (game::saved_push_find) puts the push object back. Kinds
// 1 / 2 at the clip's end (unless saved at the start, then their instance flag 0x1000 goes) or start, 3 / 4
// at the saved time with the saved notch, 5 / 6 at the end (flags 0x30000 off) when saved there; free bodies
// (0, 8) at the saved position turned by the saved yaw (s16, pi at 32767).
// @gow1 00068d38
void push_object_first_frame(PushObject* o) {
    Instance* in = o->instance;
    alignas(4) u8 rec[16];
    if (!game::saved_push_find(in, rec, o)) return;
    const f32 f0 = *reinterpret_cast<const be<f32>*>(rec + 0);
    const f32 f1 = *reinterpret_cast<const be<f32>*>(rec + 4);
    const f32 f2 = *reinterpret_cast<const be<f32>*>(rec + 8);
    const s16 yaw = *reinterpret_cast<const be<s16>*>(rec + 0xc);
    const u16 kind = o->kind;
    if (kind > 8) return;
    switch (kind) {
    case 1:
    case 2:
        if (f0 == 0.0f) {
            inst_flags(o) = u32(inst_flags(o)) & ~0x1000u;
            anim_player_seek(o->anim, o->clip_length);
        } else {
            anim_player_seek(o->anim, 0.0f);
        }
        anim_speed(o) = 0.0f;
        anim_player_update(o->anim);
        break;
    case 3:
    case 4:
        o->_260 = f1;
        anim_player_seek(o->anim, f0);
        anim_speed(o) = 0.0f;
        anim_player_update(o->anim);
        break;
    case 5:
    case 6:
        if (f0 != 0.0f) return;
        inst_flags(o) = u32(inst_flags(o)) & ~0x30000u;
        anim_player_seek(o->anim, o->clip_length);
        anim_speed(o) = 0.0f;
        anim_player_update(o->anim);
        break;
    case 7:
        break;
    default: {   // 0, 8
        o->_108 = Vec4{f0, f1, f2, 1.0f};
        const f32 a = (f32(yaw) * 3.14159274f) / 32767.0f;
        const f32 c = math::sin_cos(a, 1);
        const f32 s = math::sin_cos(a, 0);
        const f32 py = o->point.y;
        const f32 p0 = py * 0.0f;
        const Mat4 xf{{c, 0.0f, -s, 0.0f,  0.0f, 1.0f, 0.0f, 0.0f,  s, 0.0f, c, 0.0f,
                       f0 - p0, f1 - py, f2 - p0, 1.0f - p0}};
        o->xf = xf;
        o->xf_prev = xf;
        in->local = xf;
        node_touch(in);
        for (int r = 0; r < 4; ++r)
            o->basis[r] = Vec4{in->local.m[r * 4], in->local.m[r * 4 + 1], in->local.m[r * 4 + 2],
                               in->local.m[r * 4 + 3]};
        actor_set_xform(o, &o->xf);
        break;
    }
    }
}

// Kind 5 / 6 (a wheel): run while untied (flags 0x30000 set: once started, the clip runs at -4 speed back);
// tied it runs forward at 1. At the end of the clip forwards it stops (flags off); back at the start it stops
// and sets the instance's 0x80010000 (kind 5) / 0x80020000 (kind 6). The progress event follows.
// @gow1 0006d950
void push_object_wheel(PushObject* o) {
    const s32 tie = o->_17c;
    const f32 t = anim_player_time(o->anim);
    if (tie == -1 || o->_250 == -4.0f) {
        if ((u32(inst_flags(o)) & 0x30000) && t > 0.0f) {
            inst_flags(o) = u32(inst_flags(o)) & ~0x30000u;
            o->_250 = -4.0f;
        }
    } else {
        o->_250 = 1.0f;
        anim_ensure_active(o->anim);
    }
    bool forward;
    if (o->clip_length <= t) {
        if (o->_250 > 0.0f) {
            inst_flags(o) = u32(inst_flags(o)) & ~0x30000u;
            o->_250 = 0.0f;
            forward = true;
        } else {
            forward = !(o->_250 < 0.0f);
        }
    } else {
        forward = o->_250 >= 0.0f;
    }
    if (forward) {
        anim_speed(o) = o->_250;
        push_object_progress(t, o->clip_length, o->_250, o);
        return;
    }
    if (t == 0.0f) {
        o->_250 = 0.0f;
        const s16 kind = s16(u16(o->kind));
        if (kind == 5) inst_flags(o) = u32(inst_flags(o)) | 0x80010000u;
        else if (kind == 6) inst_flags(o) = u32(inst_flags(o)) | 0x80020000u;
        push_object_progress(t, o->clip_length, o->_250, o);
    }
    anim_speed(o) = o->_250;
}

namespace {
// Kinds 1 (mode 0) / 2 (mode 3): wound forward by a tie leaning the joint's way while the instance has
// 0x1000 (else run back by itself while +0x282 bit 8, or straight to the start with template +0x104 bit 2);
// at the end it stops (mode 3: held just short of the end, telling the tied actor (+0x2c0 0x20000), until
// +0x282 bit 2) and, unless template +0x104 bit 1, clears 0x1000.
void wind_crank(PushObject* o, s32 tie, f32& t, u32 mode) {
    const f32 step = g_0052b750;
    if (u32(inst_flags(o)) & 0x1000) {
        if (tie == -1) {
            if (t > 0.0f) {
                wind_return(o, -1.0f);
            } else {
                if (last_time(o) > 0.0f) o->_280 = u16(o->_280 | 0x80);
                o->_250 = 0.0f;
            }
        } else if (o->clip_length > t) {
            if (push_object_joint_dot(o, tie) > 0.0f) {
                wind_push(o, 1.0f);
            } else if (t > 0.0f) {
                f32 sp = o->_250 - tmpl_f(o, 0x2c) * step;
                if (sp <= 0.0f) sp = 0.0f;
                if (!(sp < tmpl_f(o, 0x34))) sp = tmpl_f(o, 0x34);
                o->_250 = sp;
            } else {
                o->_250 = 0.0f;
            }
        } else if (mode == 3) {
            t = o->clip_length - 0.01f;
            o->_250 = 0.0f;
            be<u32>& f = fld<be<u32>>(o->link2.get(), 0x2c0);
            f = u32(f) | 0x20000;
        }
        if (t >= o->clip_length) {
            if (mode == 3 && !(o->_282 & 2)) {
                t = o->clip_length - 0.01f;
                return;
            }
            o->_282 = u8(o->_282 & ~2u);
            if (!(tmpl_u(o, 0x104) & 1)) {
                inst_flags(o) = u32(inst_flags(o)) & ~0x1000u;
                o->_250 = 0.0f;
                o->_280 = u16(o->_280 | 0x80);
            }
        }
        return;
    }
    if (!(o->_282 & 8)) return;
    if (!(tmpl_u(o, 0x104) & 2)) {
        if (t > 0.0f) {
            wind_return(o, -1.0f);
            return;
        }
    } else {
        anim_player_seek(o->anim, 0.0f);
        t = 0.0f;
    }
    o->_282 = u8(o->_282 & ~8u);
    o->_250 = 0.0f;
    inst_flags(o) = u32(inst_flags(o)) | 0x80001000u;
}

// Kind 3 (mode 1): wound either way by the tie; untied with +0x282 bit 8 it runs to the notch +0x260
// (bit 4: upwards) and stops there; held at both ends while the clip doesn't loop. Template +0x104 0:
// reaching either end rings +0x280 0x80.
void wind_both(PushObject* o, s32 tie, f32 t) {
    if (tmpl_u(o, 0x104) == 0) {
        if (t == 0.0f) {
            if (last_time(o) > 0.0f) o->_280 = u16(o->_280 | 0x80);
        } else if (t == o->clip_length && last_time(o) < o->clip_length) {
            o->_280 = u16(o->_280 | 0x80);
        }
    }
    if (tie != -1) {
        o->_282 = u8(o->_282 & ~8u);
        const f32 d = push_object_joint_dot(o, tie);
        if (d > 0.0f) wind_push(o, 1.0f);
        else if (d < 0.0f) wind_push(o, -1.0f);
        else wind_decay(o);
    } else if (o->_282 & 8) {
        const bool up = o->_282 & 4;
        if (up ? o->_260 <= t : o->_260 >= t) {
            o->_250 = 0.0f;
            o->_282 = u8(o->_282 & ~8u);
        } else {
            wind_return(o, up ? 1.0f : -1.0f);
        }
    } else {
        wind_decay(o);
    }
    if (anim_player_flags(o->anim) & 1) return;
    if (o->clip_length <= t) {
        if (o->_250 > 0.0f) o->_250 = 0.0f;
    } else if (t <= 0.0f) {
        if (o->_250 < 0.0f) o->_250 = 0.0f;
    }
}

// Kind 4 (mode 2): a dial with notches at 0, 1/4, 1/2, 3/4 (template +0x3c the catch width). Tied: wound
// forwards (back too with template +0x104 bit 4; either clears +0x280 0x500) and the nearest notch is
// picked into +0x260 (+0x282 bit 4: it lies upwards). Untied: it runs to that notch and snaps onto it
// (+0x280 0x700 unless 0x400 already).
void wind_notched(PushObject* o, s32 tie, f32& t) {
    const f32 clip = o->clip_length;
    const f32 r = t / clip;
    if (tie == -1) {
        f32 at = o->_260;
        bool snap = false;
        if (at <= -1.0f) {
            at = r;
            snap = true;
        } else if (std::fabs(at - r) <= 0.0001f) {
            snap = true;
        } else if ((at == 0.0f && r > 0.5f) || r < at) {
            if (o->_282 & 4) wind_return(o, 1.0f);
            else snap = true;
        } else {
            if (o->_282 & 4) snap = true;
            else wind_return(o, -1.0f);
        }
        if (snap) {
            if (!(o->_280 & 0x400)) o->_280 = u16(o->_280 | 0x700);
            t = at * clip;
            o->_250 = 0.0f;
            anim_player_seek(o->anim, t);
        }
    } else {
        const f32 d = push_object_joint_dot(o, tie);
        if (d > 0.0f) {
            o->_280 = u16(o->_280 & 0xfaff);
            wind_push(o, 1.0f);
        } else if ((tmpl_u(o, 0x104) & 4) && d < 0.0f) {
            o->_280 = u16(o->_280 & 0xfaff);
            wind_push(o, -1.0f);
        } else {
            wind_decay(o);
        }
        const f32 w = tmpl_f(o, 0x3c);
        f32 at = -1.0f;
        if (r < w || !(1.0f - w >= r)) at = 0.0f;
        static constexpr f32 kNotch[3] = {0.25f, 0.5f, 0.75f};
        for (f32 n : kNotch)
            if (w + n > r && n - w < r) at = n;
        o->_260 = at;
        if (at > -1.0f) {
            if ((at == 0.0f && r > 0.5f) || at > r) o->_282 = u8(o->_282 | 4);
            else o->_282 = u8(o->_282 & ~4u);
        }
    }
    if (o->_250 == 0.0f && !(o->_280 & 0x100)) o->_280 = u16(o->_280 | 0x180);
}
}  // namespace

// Kinds 1..4: the clip the push winds (see the wind_ helpers by mode), then the speed into the animation,
// the progress event and the sounds: template +0xa4 (forwards) / +0xbc (back) at each of +0x54 / +0x58
// steps through the clip, +0xd4 for +0x280 0x80 and +0xec for 0x200.
// @gow1 0006b100
void push_object_wind(PushObject* o, u32 prev, u32 mode) {
    (void)prev;
    const s32 tie = o->_17c;
    f32 t = anim_player_time(o->anim);
    anim_ensure_active(o->anim);
    switch (mode) {
    case 0:
    case 3:
        wind_crank(o, tie, t, mode);
        break;
    case 1:
        wind_both(o, tie, t);
        break;
    case 2:
        wind_notched(o, tie, t);
        break;
    default:
        break;
    }
    const f32 sp = o->_250;
    o->vel = Vec4{0.0f, sp, 0.0f, 0.0f};
    anim_speed(o) = o->_250;
    push_object_progress(t, o->clip_length, o->_250, o);
    const bool fwd = o->_250 >= 0.0f;
    const s32 n = s32(tmpl_u(o, fwd ? 0x54 : 0x58));
    if (n != 0) {
        const f32 each = o->clip_length / f32(n);
        const f32 last = last_time(o);
        const s32 a = s32(last / each), b = s32(t / each);
        if (a != b || (fwd && last == 0.0f && t != 0.0f)) play_named(o, fwd ? 0xa4 : 0xbc);
    }
    if (o->_280 & 0x80) play_named(o, 0xd4);
    if (o->_280 & 0x200) play_named(o, 0xec);
    last_time(o) = t;
}

// PushObject vtable slot 2: the frame. The watched fight grids mark it; a first frame (+0x282 bit 0, unless it
// was made during a prefill) places it; then by kind the wound animation (1..4), the wheel (5, 6) or the free
// body: carried along while tied (0x8000), else its velocity (driven by the ground material's SheetFX speed
// while on the ground) and, unless at rest, the move with water and pushes (a push into another body posts
// 0x40f with 1000); the sounds and scrape values, then the transform eases to the new place (a resting
// body keeps its position row) and the attach joint follows.
// @gow1 0006a984
u32 push_object_frame(PushObject* o) {
    const u16 prev = o->_280;
    o->_280 = u16(prev & 0x540);
    const u8* files = reinterpret_cast<const u8*>(&game::g_combat_files);
    for (u8 i = 0; i < files[0]; ++i) {
        const u32 w = *reinterpret_cast<const be<u32>*>(files + 4 + 4 * i);
        game::actor_grid_mark(o, ptr<game::WatchedXform>(w));
    }
    if ((o->_282 & 1) && o->always_on == 0) push_object_first_frame(o);
    switch (s16(u16(o->kind))) {
    case 1:
        if (o->anim) push_object_wind(o, prev, 0);
        break;
    case 2:
        if (o->anim) push_object_wind(o, prev, 3);
        break;
    case 3:
        if (o->anim) push_object_wind(o, prev, 1);
        break;
    case 4:
        if (o->anim) push_object_wind(o, prev, 2);
        break;
    case 5:
    case 6:
        if (o->anim) push_object_wheel(o);
        break;
    case 0:
    case 7:
    case 8: {
        Vec4 ride;
        rope::creature_ride(&ride, o, Vec4{0.0f, 0.0f, 0.0f, 0.0f});
        Vec4 to{};
        if (u32(o->state) & 0x8000) {
            push_object_ride_pos(&to, o);
            o->_282 = u8(o->_282 | 2);
        }
        be<u32> still = 0;
        f32 dx = 0.0f, dz = 0.0f;
        u32 st = o->state;
        if (((st & 1) || (st & 2)) && o->_220 != 0) {
            const f32 step = g_0052b750;
            const f32 k = push_speed_scale(o);
            const f32 s = step * (std::fma(k, 0.25f, 0.75f) * f32(o->_158));
            const u32 ref = *ptr<be<u32>>(u32(o->_220) + u32(g_00539c60));
            const u8* fx = reinterpret_cast<const u8*>(vfs::template_instance(g_0053b180.get(), u16(ref), true));
            dz = s * (f32(*reinterpret_cast<const be<f32>*>(fx + 0x40)) * 16.0f);
            dx = s * (f32(*reinterpret_cast<const be<f32>*>(fx + 0x3c)) * 16.0f);
            st = o->state;
        }
        if (!(st & 0x8000)) {
            Vec4 v;
            push_object_velocity(&v, o, &still, Vec4{dx, 0.0f, dz, 0.0f});
            to = v;
        }
        if (still == 0) {
            o->_238 = 0;
            o->_23c = -1;
            if (u32(o->link._04) & 1) push_object_water(o, &to);
            Vec4 moved;
            push_object_move(&moved, o, to);
            to = moved;
            if (rope::g_body_push.flag != 0) {
                post_hit(o, 1000, 0);
                rope::g_body_push.flag = 0;
            }
        }
        push_object_sounds(o, prev, Vec4{dx, 0.0f, dz, 0.0f});
        push_object_scrape(o, Vec4{dx, 0.0f, dz, 0.0f});
        if (still == 0) {
            foe::actor_place_smooth(0.0f, o, to, o->xf);
        } else {
            const f32 x = o->xf.m[12], y = o->xf.m[13], z = o->xf.m[14], w = o->xf.m[15];
            foe::actor_place_smooth(0.0f, o, to, o->xf);
            o->xf.m[12] = x;
            o->xf.m[15] = w;
            o->xf.m[13] = y;
            o->xf.m[14] = z;
        }
        foe::phys_actor_follow_joint(o);
        break;
    }
    default:
        break;
    }
    o->_282 = u8(o->_282 & ~1u);
    return 0;
}

}  // namespace gowc::engine
