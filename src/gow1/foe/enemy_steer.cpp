// SuperMedo God of War Collection PC - decompiled GOW1: the enemy AI's steering and path walk (the
// "Patrol" unit's head 0x39c0c-0x3a7c4 and 0x40140-0x4426c, layout in foe/enemy_ai.h).
//
// Each think the AI hands its creature a steering record (the creature's slot 10 object, written by
// enemy_ai_steer 0x4049c): where to move (xyz a unit direction, w the speed 0..1) and where to look. The
// path walk (0x43a70) finds the patrol path point the creature is on, asks the path search
// (foe/enemy_path.cpp) for the way to the point it heads for, and steers towards the next point of that way
// with the steering of its kind of movement: on the ground, climbing / swimming (0x42130), flying, holding on
// to a rope (0x4377c). The AI's offset (_0c.._18, scaled by the goal's radius) nudges the goal aside; it
// shrinks while the creature makes progress and is shaken at random when it gets stuck (0x39c0c).
#include <cmath>

#include "gow1/engine/pc_frames.h"
#include "gow1/foe/enemy_ai_util.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/util_rng.h"
#include "gow1/rope/rope.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::be<gowc::f32> g_0052b74c;   // the frame time (seconds)
extern gowc::be<gowc::u32> g_00539c3c;   // the offset of "bitfield0" in a collision material (level_queue.cpp)
// not decompiled yet
}

namespace gowc::foe {

using namespace ai_util;

// the path search (enemy_path.cpp)
void enemy_path_find(f32 width, PatrolSite* s, u16 from, u16 to, be<u16>* out);   // 0x466f8

namespace {
// a unit copy of (x, y, z) (unchanged when it has no length): len = sqrt(z*z + (x*x + y*y))
struct V3 {
    f32 x, y, z;
};
}  // namespace

// ---------------------------------------------------------------------------------------------------------
// the head

// @gow1 00039c0c  "Get Stuck" (AI1 flag 0x80): 1 when the creature has not come closer to `goal` by a quarter
// of its template's step (+0xf0, x16 per second) for more than Frames Till Lost thinks in a row (not while
// a move plays, nor while it climbs / swims tied to something (+0x2c0 0x300) or its state has 0xc / 0x10).
// Otherwise the distance is kept (_48) and the goal offset shrinks (x0.55).
s32 enemy_ai_stuck(EnemyAi* a, Vec4 pos, Vec4 goal) {
    Creature* c = a->creature.get();
    const f32 dy = f32(goal.y) - f32(pos.y), dx = f32(goal.x) - f32(pos.x), dz = f32(goal.z) - f32(pos.z);
    const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (!(u32(a->tweaks->flags) & 0x80)) return 0;
    const f32 least = f32(fld<be<f32>>(tdata(c), 0xf0)) * step() * 16.0f * 0.25f;
    bool reset = true;
    if (least > f32(a->_48) - d && !ctl_of(c)->playing) {
        const u32 st = state_of(c);
        if (!(st & 0xc) && !(st & 0x10) && !((st & 0x20) && (u32(c->flags) & 0x300))) {
            if (a->_83 > a->tweaks->frames_till_lost) return 1;
            a->_83 = u8(a->_83 + 1);
            reset = false;
        }
    }
    if (reset) a->_83 = 0;
    a->_48 = d;
    const f32 keep = engine::pc_decay(0.55f);   // (PC: 0.55 a 60 Hz frame)
    a->_10 = f32(a->_10) * keep;
    a->_14 = f32(a->_14) * keep;
    a->_18 = f32(a->_18) * keep;
    a->_0c = f32(a->_0c) * keep;
    return 0;
}

// @gow1 00039ef4  a jump wanted: counts the thinks (_80, 0 starts at 1); once count x the frame time passes
// `after` (seconds) the steering record gets its jump bit (+0x30 bit 0) and the count starts over
void enemy_ai_jump_after(f32 after, EnemyAi* a) {
    const u8 n = a->_80;
    if (n == 0) {
        a->_80 = 1;
        return;
    }
    const u8 n1 = u8(n + 1);
    a->_80 = n1;
    if (!(f32(n1) * f32(g_0052b74c) > after)) return;
    u8* o = vcall<u8*>(a->creature.get(), 10);
    fld<be<u32>>(o, 0x30) = u32(fld<be<u32>>(o, 0x30)) | 1u;
    a->_80 = 0;
}

// @gow1 00039fc8  the steering of a creature tied to the ground (+0x2c0 bit 0, state bit 0): move along `dir`
// (unit when `dist` > 0); with `brake` it stops within the template's stop distance (+0x174, x16 per second),
// stands still (w 0) inside `near` and slows down inside its slow distance (+0x178; the speed then lowers
// the creature's turn damping unless "No Turn Damp Cancel")
void enemy_ai_steer_tied(f32 dist, f32 near, EnemyAi* a, Vec4 dir, Vec4* move, Vec4*, s32 brake) {
    u8* td = tdata(a->creature.get());
    *move = dir;
    if (dist > 0.0f) {
        const f32 r = 1.0f / dist;
        move->w = r * f32(dir.w);
        move->x = r * f32(dir.x);
        move->y = r * f32(dir.y);
        move->z = r * f32(dir.z);
    }
    if (brake) {
        if (step() * f32(fld<be<f32>>(td, 0x174)) * 16.0f > dist) {
            move->w = 0.0f;
            move->x = 0.0f;
            move->y = 0.0f;
            move->z = 0.0f;
            return;
        }
        if (dist < near) {
            move->w = 0.0f;
            return;
        }
        const f32 slow = step() * f32(fld<be<f32>>(td, 0x178)) * 16.0f;
        if (!(dist >= slow)) {
            if (!(u32(a->tweaks->flags) & 0x1000))
                a->creature->flags = u32(a->creature->flags) | 0x20000000u;
            move->w = dist / slow;
            return;
        }
    }
    move->w = 1.0f;
}

// @gow1 0003a0d4 @gow2-twin 000450a4 @gow2-twin 0002e05c @gow2-twin 0002e060 @gow2-twin 0002f7a8  (empty)
void enemy_ai_nop_3a0d4() {}

// @gow1 0003a0d8  the hit move the AI waits for (mode 0x400, _3c) is over: no move plays, another one does,
// or its clip is past 99% (a clip time <= 0 counts as not over)
s32 enemy_ai_hit_wait_done(EnemyAi* a) {
    Creature* c = a->creature.get();
    if (!ctl_of(c)->playing) return 1;
    if (s32(ctl_of(c)->move_id) != s32(a->_3c)) return 1;
    CombatCtl* ctl = ctl_of(c);
    u8* ev = ctl->eval.get();
    f32 len = 0.0f;
    if (u32 clip = fld<be<u32>>(ev, 0x3c)) len = *ptr<be<f32>>(clip + 0x1c);
    const f32 t = f32(fld<be<f32>>(ev, 0xc)) / len;
    if (!(t > 0.0f)) return 0;
    if (t >= 1.0f) return 1;
    return t > 0.99f;
}

// @gow1 0003a2fc  the creature can get at `foe` (creature +0x2c4 abilities: 1 Climb, 8 Fly, 0x10 Balance): a
// climbing / swimming foe or one on a wire (0x400) needs Climb or Fly, one on a beam (0x80 / 0x100) needs
// Balance. A Static AI gets at anything.
s32 enemy_ai_can_reach(EnemyAi* a, u8* foe) {
    if (s16(a->tweaks->ai_mode) == kAiModeStatic) return 1;
    const u32 f = fld<be<u32>>(foe, 0x160);
    Creature* c = a->creature.get();
    auto able = [c] { return (u32(c->flags2) & 1) || (u32(c->flags2) & 8); };
    if (((f & 0x20) || (f & 0x10)) && !able()) return 0;
    if ((f & 0x400) && !able()) return 0;
    if ((f & 0x80) || (f & 0x100)) return (u32(c->flags2) >> 4) & 1;
    return 1;
}

// @gow1 0003a3dc  a collision report: a material with bitfield0 bit 16 sets the word the query's _10[4]
// points to and is passed over
s32 enemy_ai_report_soft() {
    const u32 mat = engine::g_coll_hit.material;
    if (mat && (u32(*ptr<be<u32>>(mat + u32(g_00539c3c))) & 0x10000)) {
        *ptr<be<u32>>(u32(engine::g_coll_query._10[4])) = 1u;
        return engine::kCollContinue;
    }
    return 0;
}

// @gow1 0003a7c4  the goal: the point it heads for (_6a) plus its goal offset (w: the point's)
Vec4* enemy_ai_goal_point(Vec4* out, EnemyAi* a) {
    Vec4 p;
    engine::waypoint_point(&p, a->site->path.get(), a->_6a);
    const f32 gz = a->goal[2], gx = a->goal[0];
    out->y = f32(a->goal[1]) + f32(p.y);
    out->z = gz + f32(p.z);
    out->x = gx + f32(p.x);
    out->w = f32(p.w) + 0.0f;
    return out;
}

// @gow1 0003ac98  a free path slot of g_hero_statics (32 lists of 10 points, 0xffff: free) gets the way from
// `from` to `to`; its number (0xff: none free)
s32 enemy_ai_path_slot(EnemyAi* a, u16 from, u16 to) {
    for (s32 i = 0; i < 32; i++) {
        auto* slot = reinterpret_cast<be<u16>*>(statics() + i * 0x14);
        if (u16(slot[0]) != 0xffff) continue;
        PatrolSite* s = a->site.get();
        enemy_path_find(width_of(a->creature.get()), s, from, to, slot);
        return i;
    }
    return 0xff;
}

// ---------------------------------------------------------------------------------------------------------
// steering

// @gow1 00040140  towards `t` from the creature (pos: its position, raised to its middle (height x8) when it
// climbs or swims): raw = t - pos; dir = the same flattened onto the ground (y 0), or for a climber / swimmer
// onto the plane of its instance (less the part along its row 2); dist = |dir| (xyz)
void enemy_ai_toward(EnemyAi* a, Vec4 t, f32* dist, Vec4* raw, Vec4* dir, Vec4* pos) {
    Creature* c = a->creature.get();
    Instance* in = c->instance.get();
    *pos = cur_pos(in);
    const f32 tx = t.x, ty = t.y, tz = t.z, tw = t.w;
    if ((state_of(c) & 0x20) || (state_of(c) & 0x10)) {
        const f32 h = height_of(c);
        pos->w = f32(pos->w) + 0.0f;
        pos->y = std::fmaf(h, 8.0f, f32(pos->y));
        pos->x = f32(pos->x) + 0.0f;
        pos->z = f32(pos->z) + 0.0f;
    }
    const Vec4 d{tx - f32(pos->x), ty - f32(pos->y), tz - f32(pos->z), tw - f32(pos->w)};
    *dir = d;
    *raw = d;
    const u32 st = state_of(c);
    f32 x = dir->x, y = dir->y, z = dir->z;
    if ((st & 0x20) || (st & 0x10)) {
        const Mat4& m = cur_matrix(in);
        f32 nx = m.m[8], ny = m.m[9], nz = m.m[10];
        const f32 nw = m.m[11];
        const f32 len = std::sqrt(std::fmaf(nz, nz, std::fmaf(nx, nx, ny * ny)));
        if (len != 0.0f) {
            const f32 r = 1.0f / len;
            nz = r * nz;
            nx = nx * r;
            ny = r * ny;
        }
        const f32 along = std::fmaf(nz, f32(dir->z), std::fmaf(nx, f32(dir->x), ny * f32(dir->y)));
        x = f32(dir->x) - nx * along;
        y = f32(dir->y) - ny * along;
        z = f32(dir->z) - nz * along;
        const f32 w = f32(dir->w) - along * nw;
        dir->x = x;
        dir->y = y;
        dir->z = z;
        dir->w = w;
    } else if (!(st & 0x40)) {
        y = 0.0f;
        dir->y = 0.0f;
    }
    *dist = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
}

// @gow1 00042130  the steering of a climber / swimmer: along the plane of its instance (rows 0 and 1), the
// part of `dir` on row 0 and the part on row 1 turned onto row 2 (its forward); slower near the goal with
// `brake`, stopped inside `near` or the template's stop distance (+0x108). Tied to a wall side (+0x2c0
// 0x100 / 0x200) it rather jumps after the Anticipate Jump Time, sideways; a swimmer at the surface
// (state 0x400000) stops and looks up or down after `dir`.
void enemy_ai_steer_climb(f32 dist, f32 near, EnemyAi* a, Vec4 dir, Vec4* move, Vec4* look, s32 brake) {
    Creature* c = a->creature.get();
    u8* td = tdata(c);
    const Mat4& m = cur_matrix(c->instance.get());
    // row 1 (up), row 0 (right), row 2 (forward), each made unit
    f32 ux = m.m[4], uy = m.m[5], uz = m.m[6];
    {
        const f32 len = std::sqrt(std::fmaf(uz, uz, std::fmaf(ux, ux, uy * uy)));
        if (len != 0.0f) {
            const f32 r = 1.0f / len;
            uz = uz * r;
            ux = ux * r;
            uy = uy * r;
        }
    }
    f32 rx = m.m[0], ry = m.m[1], rz = m.m[2];
    {
        const f32 len = std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, ry * ry)));
        if (len != 0.0f) {
            const f32 r = 1.0f / len;
            rz = r * rz;
            rx = rx * r;
            ry = ry * r;
        }
    }
    f32 fx = m.m[8], fy = m.m[9], fz = m.m[10];
    {
        const f32 len = std::sqrt(std::fmaf(fz, fz, std::fmaf(fx, fx, fy * fy)));
        if (len != 0.0f) {
            const f32 r = 1.0f / len;
            fz = r * fz;
            fx = r * fx;
            fy = r * fy;
        }
    }
    const f32 dx = dir.x, dy = dir.y, dz = dir.z;
    bool stop = brake && !(dist >= near);
    if (!stop && step() * f32(fld<be<f32>>(td, 0x108)) * 16.0f > dist) stop = true;
    if (stop) {
        move->w = 0.0f;
        move->x = 0.0f;
        move->y = 0.0f;
        move->z = 0.0f;
    } else {
        f32 speed = fld<be<f32>>(td, 0x110);
        const f32 sp2 = fld<be<f32>>(td, 0x10c);
        if (!(sp2 >= speed)) speed = sp2;
        f32 w = 1.0f;
        if (brake) {
            const f32 slow = speed * 16.0f * step();
            if (slow > dist) w = dist / slow;
        }
        const f32 on_r = std::fmaf(dz, rz, std::fmaf(rx, dx, ry * dy));
        const f32 on_u = -std::fmaf(dz, uz, std::fmaf(ux, dx, uy * dy));
        f32 vy = std::fmaf(fy, on_u, ry * on_r);
        f32 vx = std::fmaf(fx, on_u, rx * on_r);
        f32 vz = std::fmaf(fz, on_u, on_r * rz);
        const f32 len = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
        if (len != 0.0f) {
            move->w = w;
            const f32 r = 1.0f / len;
            vz = vz * r;
            vx = vx * r;
            vy = vy * r;
            move->z = vz;
            move->x = vx;
            move->y = vy;
        } else {
            move->x = vx;
            move->y = vy;
            move->z = vz;
            move->w = w;
        }
    }
    if (u32(c->flags) & 0x300) {
        enemy_ai_jump_after(f32(u16(a->tweaks->anticipate_jump_time)) * 0.001f, a);
        const u32 fl = c->flags;
        if (fl & 0x100) {
            move->w = 1.0f;
            move->x = -rx;
            move->y = -ry;
            move->z = -rz;
        } else if (fl & 0x200) {
            move->x = rx;
            move->w = 1.0f;
            move->y = ry;
            move->z = rz;
        }
        return;
    }
    if (!(state_of(c) & 0x400000)) return;
    if (dy > 0.0f) {
        move->y = 0.0f;
        move->w = 1.0f;
        move->x = 0.0f;
        move->z = 1.0f;
        look->w = 1.0f;
        look->y = 1.0f;
    } else {
        move->y = 0.0f;
        move->w = 1.0f;
        move->x = 0.0f;
        move->z = -1.0f;
        look->w = 1.0f;
        look->y = -1.0f;
    }
    look->z = 0.0f;
    look->x = 0.0f;
}

// @gow1 000425b8  steering towards `p` (its w: the radius the goal offset is scaled by and the arrival
// distance): 1 when within it. The kind of movement picks the steering: tied to the ground (0x39fc8),
// climbing / swimming (0x42130), flying (at Flight Height x16 above `p`, slowing near it with `brake`),
// dangling (state 0x4c: straight at it), on a wire (state 0x400: on a rope it looks along it, else it
// heads along the flat direction and jumps down steep drops), or walking (Wander / Chase Speed percent,
// slowing near the goal with `brake`; on a steep climb it jumps when facing it). Last the speed is scaled by
// the Toward / Away multiplier (percent) after whether it moves towards where it was heading.
s32 enemy_ai_steer_to(EnemyAi* a, Vec4 p, Vec4* move, Vec4* look, s32 brake) {
    Creature* c = a->creature.get();
    Instance* in = c->instance.get();
    const f32 px = p.x, py = p.y, pz = p.z, pw = p.w;
    f32 near = pw;
    const Vec4 t{std::fmaf(pw, f32(a->_0c), px), std::fmaf(pw, f32(a->_10), py), std::fmaf(pw, f32(a->_14), pz),
                 std::fmaf(pw, f32(a->_18), pw)};
    f32 dist;
    Vec4 raw, dir, pos;
    enemy_ai_toward(a, t, &dist, &raw, &dir, &pos);
    look->x = 0.0f;
    look->y = 0.0f;
    look->z = 0.0f;
    look->w = 0.0f;
    // n: the flat direction (unit), or the instance's -row 2 (its local matrix) when there is none
    f32 nx, ny, nz;
    if (dist == 0.0f) {
        nz = -f32(in->local.m[10]);
        nx = -f32(in->local.m[8]);
        ny = -f32(in->local.m[9]);
    } else {
        const f32 r = 1.0f / dist;
        nz = r * f32(dir.z);
        nx = r * f32(dir.x);
        ny = r * f32(dir.y);
    }
    // u: the raw direction (unit)
    const f32 raw_y = raw.y;
    f32 ux = raw.x, uy = raw_y, uz = raw.z;
    {
        const f32 len = std::sqrt(std::fmaf(uz, uz, std::fmaf(ux, ux, uy * uy)));
        if (len != 0.0f) {
            const f32 r = 1.0f / len;
            uz = uz * r;
            ux = ux * r;
            uy = raw_y * r;
        }
    }
    s32 brake2 = brake;
    if ((state_of(c) & 1) && std::fabs(raw_y) > 8.0f) {
        near = 8.0f;
        brake2 = 1;
    }
    s32 arrived = dist < near;
    const u32 st = state_of(c);
    if ((u32(a->creature->flags) & 1) && (state_of(c) & 1)) {
        enemy_ai_steer_tied(dist, near, a, dir, move, look, brake);
    } else if (st & 0x20) {
        enemy_ai_steer_climb(dist, near, a, dir, move, look, brake);
    } else if (st & 0x40) {
        // flying
        const f32 sp = fld<be<f32>>(tdata(c), 0x1b4);
        f32 w = 1.0f;
        if (brake2 && arrived) {
            arrived = 1;
            w = 0.0f;
        } else if (brake2) {
            const f32 slow = sp * step() * 16.0f * 10.0f;
            if (!(dist >= slow)) {
                w = dist / slow;
                if (!(w >= 0.001f)) arrived = 1;
            }
        }
        f32 vx = (px + 0.0f) - f32(pos.x);
        f32 vz = (pz + 0.0f) - f32(pos.z);
        f32 vy = std::fmaf(f32(a->tweaks->flight_height), 16.0f, py) - f32(pos.y);
        const f32 len = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
        if (len != 0.0f) {
            const f32 r = 1.0f / len;
            vz = vz * r;
            vx = vx * r;
            vy = vy * r;
        }
        move->x = vx;
        move->y = vy;
        move->z = vz;
        move->w = w;
    } else if (st & 0x4c) {
        arrived = 0;
        move->x = ux;
        move->y = uy;
        move->z = uz;
        move->w = 1.0f;
    } else if (st & 0x400) {
        if ((st & 0x20000) || (st & 0x40000)) {
            // on a wire: along it; a drop of more than 16 that it faces makes it jump
            move->w = 1.0f;
            move->x = nx;
            move->y = ny;
            move->z = nz;
            if (!(raw_y >= -16.0f) && !(uy >= -0.707f)) {
                enemy_ai_jump_after(0.0f, a);
            } else if (!(dist >= 16.0f)) {
                arrived = 1;
            }
        } else if (auto* rope = vcall<u8*>(c, 6)) {
            // on a rope (slot 6): the move becomes the look, it stands; below the goal it looks along the rope
            // unless it faces away from it, and jumps off when more than 16 from the rope's base
            *look = *move;
            fld<be<u32>>(move, 0xc) = 0u;
            fld<be<u32>>(move, 0x0) = 0u;
            fld<be<u32>>(move, 0x4) = 0u;
            fld<be<u32>>(move, 0x8) = 0u;
            if (f32(pos.y) > py) {
                const Vec4 rp = cur_pos(fld<bep<engine::Node>>(rope, 4).get());
                const f32 ex = f32(rp.x) - px, ez = f32(rp.z) - pz;
                const f32 off = std::sqrt(std::fmaf(ez, ez, std::fmaf(ex, ex, 0.0f)));
                const f32 lz = look->z, ly = look->y, lx = look->x;
                const Mat4& im = cur_matrix(in);
                const f32 facing = std::fmaf(lz, f32(im.m[10]), std::fmaf(lx, f32(im.m[8]), ly * f32(im.m[9])));
                if (!(facing > 0.707f)) {
                    look->w = 1.0f;
                    fld<be<u32>>(look, 0x8) = 0u;
                    look->x = 1.0f;
                    fld<be<u32>>(look, 0x4) = 0u;
                } else if (off > 16.0f) {
                    enemy_ai_jump_after(0.0f, a);
                }
            }
        }
    } else if (st & 0x10) {
        // climbing (not on a wall it is tied to): up its row 2, or down it with a jump when the goal is more
        // than 8 above
        const Mat4 m = cur_matrix(in);
        const f32 raw_y2 = raw.y;
        f32 x = m.m[8], y = m.m[9], z = m.m[10];
        const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        if (raw_y2 > 8.0f) {
            if (len != 0.0f) {
                const f32 r = 1.0f / len;
                z = r * z;
                x = r * x;
                y = r * y;
            }
            move->w = 1.0f;
            move->x = -x;
            move->y = -y;
            move->z = -z;
            enemy_ai_jump_after(2.0f, a);
        } else {
            if (len != 0.0f) {
                const f32 r = 1.0f / len;
                z = r * z;
                x = r * x;
                y = r * y;
            }
            move->x = x;
            move->y = y;
            move->z = z;
            move->w = 1.0f;
        }
    } else {
        // walking
        const f32 pct = (u16(a->mode) & 0x22) ? f32(a->tweaks->wander_speed) : f32(a->tweaks->chase_speed);
        f32 w = pct * 0.01f;
        if (dist > 0.0f) {
            // (the caller's move is scaled here, then overwritten below)
            const f32 r = 1.0f / dist;
            move->w = r * f32(move->w);
            move->x = r * f32(move->x);
            move->y = r * f32(move->y);
            move->z = r * f32(move->z);
        }
        const f32 sp = fld<be<f32>>(tdata(c), 0xec);
        if (brake2) {
            if (!(near <= dist)) {
                w = 0.0f;
                arrived = 1;
            } else {
                const f32 slow = w * sp * step() * 16.0f * 10.0f;
                if (dist < slow) {
                    if (!(u32(a->tweaks->flags) & 0x1000))
                        a->creature->flags = u32(a->creature->flags) | 0x20000000u;
                    w = w * (dist / slow);
                }
                if (!(w >= 0.001f)) {
                    w = 0.0f;
                    arrived = 1;
                }
            }
        }
        move->w = w;
        move->x = nx;
        move->y = ny;
        move->z = nz;
        if (raw_y > 8.0f && uy > 0.707f) {
            const Mat4& m = cur_matrix(in);
            f32 bx = -f32(m.m[8]), by = -f32(m.m[9]), bz = -f32(m.m[10]);
            const f32 len = std::sqrt(std::fmaf(bz, bz, std::fmaf(bx, bx, by * by)));
            if (len != 0.0f) {
                const f32 r = 1.0f / len;
                bz = bz * r;
                bx = bx * r;
                by = by * r;
            }
            if (std::fmaf(bz, nz, std::fmaf(bx, nx, by * ny)) > 0.75f) enemy_ai_jump_after(0.0f, a);
        }
    }
    if (!(state_of(c) & 0x20)) {
        const f32 dot = std::fmaf(nz, f32(move->z), std::fmaf(nx, f32(move->x), ny * f32(move->y)));
        const u8 mult = dot > 0.0f ? a->tweaks->toward_mult : a->tweaks->away_mult;
        move->w = f32(move->w) * (f32(mult) / 100.0f);
    }
    return arrived;
}

// @gow1 0004377c  the steering of a swimmer under the surface (state 0x20 with 0x400000): off a wire
// (state 0x400) it just stands looking up or down at the goal; on one it steers to the path point nearest
// the goal, unless its rope anchor cannot move that way (one step at the template's +0x158 speed: then it
// stands); then the idle step (0x3dd2c)
void enemy_ai_steer_surface(EnemyAi* a, Vec4* move, Vec4* look, Vec4 goal, Vec4 pos) {
    Creature* c = a->creature.get();
    const u32 st = state_of(c);
    if (!(st & 0x400)) {
        if (!(st & 0x400000)) return;
        const f32 d = f32(goal.y) - f32(pos.y);
        look->w = 0.0f;
        look->x = 0.0f;
        look->y = 0.0f;
        look->z = 0.0f;
        if (d >= 0.0f) {
            move->w = 0.0f;
            move->x = 0.0f;
            move->y = 0.0f;
            move->z = 1.0f;
        } else {
            move->z = -1.0f;
            move->w = 0.0f;
            move->x = 0.0f;
            move->y = 0.0f;
        }
        move->w = 1.0f;
        return;
    }
    const u16 pt = site_nearest(0.0f, a->site.get(), goal);
    Vec4 q;
    engine::waypoint_point(&q, a->site->path.get(), pt);
    const f32 sp = f32(fld<be<f32>>(tdata(c), 0x158)) * step() * 16.0f;
    const f32 dx = f32(q.x) - f32(pos.x), dz = f32(q.z) - f32(pos.z);
    enemy_ai_steer_to(a, q, move, look, 1);
    auto* rope = vcall<rope::SkinnedRope*>(c, 6);
    f32 vx = dx, vy = 0.0f, vz = dz;
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f)));
    if (len != 0.0f) {
        const f32 r = 1.0f / len;
        vz = dz * r;
        vx = dx * r;
        vy = r * 0.0f;
    }
    const Vec4 delta{vx * sp, vy * sp, vz * sp, sp * (f32(q.w) - f32(pos.w))};
    if (!rope::rope_anchor_can_move(rope, s32(c->rope_anchor), delta)) {
        fld<be<u32>>(look, 0xc) = 0u;
        fld<be<u32>>(move, 0xc) = 0u;
    }
    enemy_ai_act(a);
}

// @gow1 00043a70  a step of the path walk to path point `target`: from the point the creature is on, the way
// there from the path search (its next point when the creature is within that point's width, else the
// point it is on); then the steering (with `brake` on the last stretch). Getting stuck shakes the goal
// offset at random (+-0.0125 each axis, kept within length 1). 1: at `target`.
s32 enemy_ai_path_step(EnemyAi* a, Vec4* move, Vec4* look, u16 target) {
    Creature* c = a->creature.get();
    PatrolSite* s = a->site.get();
    Instance* in = c->instance.get();
    Vec4 pos = cur_pos(in);
    if ((state_of(c) & 0x20) || (state_of(c) & 0x10)) {
        const f32 h = height_of(c);
        pos.y = std::fmaf(h, 8.0f, f32(pos.y));
        pos.w = f32(pos.w) + 0.0f;
        pos.x = f32(pos.x) + 0.0f;
        pos.z = f32(pos.z) + 0.0f;
    }
    const u16 on = site_nearest(width_of(c), s, pos);
    u16 use = on;
    Vec4 p = site_point(s, on);
    f32 dist;
    Vec4 goal;
    enemy_ai_toward(a, p, &dist, &goal, move, &pos);
    bool direct = true;
    if (on != target) {
        const s32 slot = enemy_ai_path_slot(a, on, target);
        a->slot = u8(slot);
        // (slot is never 0xff in practice: each walk frees its slot before returning)
        auto* way = reinterpret_cast<be<u16>*>(statics() + slot * 0x14);
        if (u16(way[0]) != 0xffff) {
            const f32 py = pos.y, pz = pos.z, px = pos.x;
            const u16 n1 = way[1];
            const Vec4 q = site_point(s, n1);
            const f32 dy = f32(q.y) - py, dx = f32(q.x) - px, dz = f32(q.z) - pz;
            if (site_width(s, n1) * 16.0f > std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))))
                use = reinterpret_cast<be<u16>*>(statics() + a->slot * 0x14)[1];
            const u16 n = reinterpret_cast<be<u16>*>(statics() + a->slot * 0x14)[1];
            goal = site_point(s, n);
            goal.w = site_width(s, reinterpret_cast<be<u16>*>(statics() + a->slot * 0x14)[1]) * 16.0f;
            direct = false;
        }
    }
    bool refetch = direct;
    if (!direct && (state_of(c) & 0x400)) refetch = f32(site_point(s, use).y) - f32(goal.y) > 8.0f;
    if (refetch) {
        goal = site_point(s, use);
        goal.w = site_width(s, use) * 16.0f;
    }
    if (enemy_ai_stuck(a, pos, goal)) {
        const f32 r1 = engine::rng_next(&engine::g_rng);
        const f32 r2 = engine::rng_next(&engine::g_rng);
        const f32 r3 = engine::rng_next(&engine::g_rng);
        a->_18 = f32(a->_18) + 0.0f;
        a->_14 = std::fmaf(0.5f - r3, 0.025f, f32(a->_14));
        a->_0c = std::fmaf(0.5f - r1, 0.025f, f32(a->_0c));
        a->_10 = std::fmaf(0.5f - r2, 0.025f, f32(a->_10));
        const f32 y = a->_10, x = a->_0c, z = a->_14;
        const f32 sq = std::fmaf(z, z, std::fmaf(x, x, y * y));
        if (sq > 1.0f) {
            const f32 len = std::sqrt(sq);
            if (len != 0.0f) {
                const f32 r = 1.0f / len;
                a->_14 = r * z;
                a->_0c = r * x;
                a->_10 = r * y;
            }
        }
    }
    s32 r;
    if ((state_of(c) & 0x20) && (state_of(c) & 0x400000)) {
        enemy_ai_steer_surface(a, move, look, goal, cur_pos(c->instance.get()));
        r = 0;
    } else {
        r = enemy_ai_steer_to(a, goal, move, look, use == target);
    }
    if (a->slot <= 0x1f) {
        reinterpret_cast<be<u16>*>(statics() + a->slot * 0x14)[0] = 0xffff;
        a->_86 = 0;
        a->slot = 0xff;
    }
    return r ? use == target : 0;
}

}  // namespace gowc::foe

namespace gowc::foe {

void enemy_ai_post_411(EnemyAi* a);                        // 0x3a9b8 enemy_ai.cpp
void enemy_ai_go_point(EnemyAi* a, u16 point, u16 next);   // 0x40b88 enemy_ai.cpp
u16 enemy_path_next(f32 width, PatrolSite* s, u16 from, u16 to);   // 0x46830 enemy_path.cpp

namespace {
// a "Patrol%d" path's point i: its "Radius" field (the field is looked up by name each time; without one
// the offset is -1)
f32 patrol_radius(u8* path, u32 i) {
    u8* hdr = fld<bep<u8>>(path, 0x20).get();
    const u32 recs = fld<be<u32>>(path, 0x30);
    const s32 nfields = fld<be<s32>>(hdr, 0x40);
    const u32 rec_size = fld<be<u32>>(hdr, 0x4c);
    s32 off = -1;
    u8* f = fld<bep<u8>>(path, 0x34).get();
    for (s32 k = 0; k != nfields; k++, f += 0x4c) {
        if (sdk::stricmp("Radius", reinterpret_cast<const char*>(f)) == 0) {
            off = fld<be<s32>>(f, 0x3c);
            break;
        }
    }
    return *ptr<be<f32>>(recs + u32(off) + rec_size * i);
}

// the steering record (the creature's slot 10 object): move, look, and the move's direction as the facing
void write_steering(Creature* c, const Vec4& move, const Vec4& look) {
    auto* o = vcall<be<f32>*>(c, 10);
    o[3] = f32(move.w);
    o[0] = f32(move.x);
    o[1] = f32(move.y);
    o[2] = f32(move.z);
    o[6] = f32(look.z);
    o[7] = f32(look.w);
    o[4] = f32(look.x);
    o[5] = f32(look.y);
    o[8] = f32(move.x);
    o[11] = 0.0f;
    o[9] = f32(move.y);
    o[10] = f32(move.z);
}
}  // namespace

// @gow1 000434cc  mode 0x40, the path walk: towards the point it heads for (_6a, plus the goal offset),
// braking at it; there it takes the next point of the way to _6c (0x46830), or at _6c the walk ends
void enemy_ai_walk_path(EnemyAi* a) {
    Creature* c = a->creature.get();
    PatrolSite* s = a->site.get();
    const Vec4 pos = cur_pos(c->instance.get());
    Vec4 g;
    enemy_ai_goal_point(&g, a);
    enemy_ai_stuck(a, pos, g);
    Vec4 move, look;
    const f32 r = site_width(s, a->_6a) * 16.0f;
    if (enemy_ai_steer_to(a, Vec4{g.x, g.y, g.z, r}, &move, &look, 1)) {
        const u16 at = a->_6a, to = a->_6c;
        if (to == at)
            enemy_ai_patrol_off(a, 0);
        else
            enemy_ai_go_point(a, enemy_path_next(width_of(a->creature.get()), s, at, to), 0xffff);
    }
    write_steering(c, move, look);
}

// @gow1 00042fc8  mode 0x20, the patrol: towards the "Patrol%d" point _68 (plus the goal offset); within
// its radius (x16) it picks one of the point's links at random (the goal offset cleared; a point without
// links tells the instance 0x411) and goes on towards that
void enemy_ai_patrol_step(EnemyAi* a) {
    Creature* c = a->creature.get();
    const Vec4 pos = cur_pos(c->instance.get());
    u8* path = ptr<u8>(u32(a->_1c));
    if (!(fld<be<s32>>(fld<bep<u8>>(path, 0x20).get(), 0x2c) > s32(u16(a->_68)))) return;
    Vec4 p;
    engine::waypoint_point(&p, path, a->_68);
    Vec4 g{f32(a->goal[0]) + f32(p.x), f32(a->goal[1]) + f32(p.y), f32(a->goal[2]) + f32(p.z), f32(p.w) + 0.0f};
    Vec4 move{0.0f, 0.0f, 0.0f, 0.0f}, look{0.0f, 0.0f, 0.0f, 0.0f};
    enemy_ai_stuck(a, pos, g);
    auto toward = [&] {
        move.x = f32(g.x) - f32(pos.x);
        move.y = f32(g.y) - f32(pos.y);
        move.z = f32(g.z) - f32(pos.z);
        move.w = f32(g.w) - f32(pos.w);
    };
    toward();
    {
        const f32 dy = move.y, dx = move.x, dz = move.z;
        const f32 d = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        u8* pp = ptr<u8>(u32(a->_1c));
        if (patrol_radius(pp, u16(a->_68)) * 16.0f > d) {
            u8* rec = ptr<u8>(u32(fld<be<u32>>(pp, 0x24)) + u32(u16(a->_68)) * 0x18);
            const s32 n1 = s16(fld<be<u16>>(rec, 0xc));
            const s32 n2 = s16(fld<be<u16>>(rec, 0x10));
            const s32 first1 = s16(fld<be<u16>>(rec, 0x12)), first2 = s16(fld<be<u16>>(rec, 0x16));
            u8* links = ptr<u8>(u32(fld<be<u32>>(pp, 0x2c)));
            if (n1 + n2 <= 0) {
                enemy_ai_post_411(a);
            } else {
                const s32 r = engine::rng_below(&engine::g_rng, u32(n1 + n2));
                const s32 idx = n1 > r ? r + first1 : r - n1 + first2;
                const u16 next = fld<be<u16>>(links, u32(idx) * 4);
                a->goal[0] = 0.0f;
                a->_68 = next;
                a->goal[2] = 0.0f;
                a->goal[1] = 0.0f;
            }
            engine::waypoint_point(&p, ptr<u8>(u32(a->_1c)), a->_68);
            g = Vec4{f32(a->goal[0]) + f32(p.x), f32(a->goal[1]) + f32(p.y), f32(a->goal[2]) + f32(p.z),
                     f32(p.w) + 0.0f};
            toward();
        }
    }
    const f32 r = patrol_radius(ptr<u8>(u32(a->_1c)), u16(a->_68)) * 16.0f;
    enemy_ai_steer_to(a, Vec4{g.x, g.y, g.z, r}, &move, &look, 0);
    write_steering(c, move, look);
}

}  // namespace gowc::foe
