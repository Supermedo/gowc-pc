// SuperMedo God of War Collection PC - decompiled GOW1: the enemy AI's sight (the "Patrol" unit's
// 0x3bd08, 0x3d320 and 0x40e7c, layout in foe/enemy_ai.h).
//
// Every tenth think (_7e) an AI without a live target looks around: the objects of its foe team whose bounds
// touch the sphere of its "Visual Radius" (x16) around its eyes (its position raised by 12 x its height) are
// listed (up to five, 0x3bd08), then tried last first (0x3d320): within the "Visual Degree" cone ahead of it
// (not needed when climbing or swimming), a creature it can get at and nothing solid on the line of sight
// ("Omnipotent" AIs see through walls). A seen foe it may fight becomes its target (message 0x3ed to its
// instance); behind something soft (a material with bitfield0 bit 16: bushes, water) it only heads there
// and tells the foe it was seen (message 1000), unless it "Ignore AI Block". An AI with a target checks
// the way to it instead (a sphere swept from its eyes to the target's head).
#include <cmath>

#include "gow1/foe/enemy_ai_util.h"
#include "gow1/foe/decision_tree.h"
#include "gow1/foe/fight_grid.h"
#include "gow1/game/player.h"
#include "gow1/core/trig.h"
#include "gow1/engine/coll_query.h"
#include "gow1/engine/collision.h"
#include "gow1/render/view.h"

namespace gowc::game { gowc::u16 script_entity_id_of(void* inst); }   // 0x20bf0 (B)
extern "C" {
extern gowc::bep<gowc::engine::ObjClass> g_00563984;   // the collision world
// not decompiled yet
}

namespace gowc::foe {

using namespace ai_util;

namespace {

// what a look around gathers (on the stack of 0x40e7c; the collision query's _10[4] points at it)
// (native pointers: the PS3 layout is back 0x00, a 0x10, eyes 0x14, seen 0x18, last 0x2c)
struct SightScan {
    f32 back[4];        // the eyes' row 2 negated (unit): ahead
    EnemyAi* a;
    const Mat4* eyes;   // the creature's matrix, row 3 at its eyes
    u32 seen[5];        // object handles touched
    s32 last;           // the last one (-1: none)
};

// the collision query for a line of sight: soft materials only flag `soft` (enemy_ai_report_soft)
void query_soft(Instance* skip, be<u32>* soft) {
    engine::CollQuery& q = engine::g_coll_query;
    q._00 = 0x80000000u;
    q.mask = 0xa00000u;
    q.flags = 2;
    q._10[5] = 0;
    q.report = enemy_ai_report_soft;
    q._10[1] = addr_of(skip);
    q._10[4] = addr_of(soft);
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
}

}  // namespace

// @gow1 0003bd08  the look-around's touch report: an object of the AI's foe team (instance +0xec) is listed
// by its first object handle (the first five)
s32 enemy_ai_report_seen() {
    auto* s = ptr<SightScan>(u32(engine::g_coll_query._10[4]));
    auto* in = ptr<u8>(u32(fld<be<u32>>(&engine::g_coll_hit, 0x24)));
    if (!(u32(s->a->team) & u32(fld<be<u32>>(in, 0xec)))) return 0;
    const u32 h = first_handle(in);
    if (s->last < 4) {
        ++s->last;
        s->seen[s->last] = h;
    }
    return 0;
}

// @gow1 0003d320  a listed object `h` seen? Its head (+16) within the cone (cos of half the visual degree:
// `cos_half`) unless the creature climbs or swims; a creature it can get at; the line from the eyes clear
// (Omnipotent: anyway). Seen, it is told 0x3ed (the AI's target); seen through something soft (and the AI
// does not "Ignore AI Block") the AI heads to it and it is told 1000 instead
s32 enemy_ai_sight_check(f32 cos_half, SightScan* s, u32 h) {
    Instance* in = handle_instance(h);
    if (!in) return 0;
    u8* ib = reinterpret_cast<u8*>(in);
    const f32 ty = f32(fld<be<f32>>(ib, 0x54)) + 16.0f;
    const f32 tx = f32(fld<be<f32>>(ib, 0x50)) + 0.0f;
    const f32 tz = f32(fld<be<f32>>(ib, 0x58)) + 0.0f;
    f32 tw = fld<be<f32>>(ib, 0x5c);
    const Mat4& e = *s->eyes;
    const u32 st = state_of(s->a->creature.get());
    const f32 dy = ty - e.m[13], dx = tx - e.m[12], dz = tz - e.m[14];
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (!(st & 0x20) && !(st & 0x10)) {
        const f32 inv = 1.0f / len;
        const f32 dot = std::fmaf(dz * inv, s->back[2], std::fmaf(dx * inv, s->back[0], (dy * inv) * s->back[1]));
        if (!(dot > cos_half)) return 0;
    }
    if (h & 0xe0000000u) return 0;
    u8* obj = handle_obj(h);
    if (!obj) return 0;
    if (!group_of(reinterpret_cast<Creature*>(obj))) return 0;
    EnemyAi* a = s->a;
    be<u32> soft;
    soft = 0;
    if (!enemy_ai_can_reach(a, obj)) return 0;
    query_soft(a->creature->instance.get(), &soft);
    tw = tw + 0.0f;
    if (engine::level_hit_segment(g_00563984.get(), Vec4{e.m[12], e.m[13], e.m[14], e.m[15]},
                                  Vec4{tx, ty, tz, tw}) &&
        !(u32(a->tweaks->flags) & 0x800))
        return 0;
    if (!u32(soft) || (u32(a->tweaks->flags) & 2)) {
        engine::InstanceEvent m = event(0x3ed);
        m.d = first_handle(ib);
        post(a->creature->instance.get(), m);
        return 1;
    }
    enemy_ai_head_to(a, Vec4{tx, ty, tz, tw});
    engine::InstanceEvent m = event(1000);
    m.a = u16(a->_70);
    m.b = fld<be<u32>>(a->site->path.get(), 0x24);
    m.c = 0;
    m.d = first_handle(ib);
    post(a->creature->instance.get(), m);
    return 1;
}

// @gow1 00040e7c  the look around (every tenth think; `mode` the think's: bits 0x88 when it is not
// hunting). With a live target object: a sphere (1.6 wide, 8 for climbers / swimmers) swept from the eyes to
// the target's head (15.2 x its height up); not hunting, a blocked or unfightable target loses it (0x3eb to
// the instance, the move it plays stopped unless that is an attack, a hit move or the AI is Static) and the
// AI heads for the target's last position; hunting, an unblocked fightable target is announced (0x3ea)
// unless seen through something soft. Without one: the look-around (0x3bd08 / 0x3d320); AI mode 3 only
// looks at script entities of kind 0x3c
void enemy_ai_look(EnemyAi* a, u8*, u16 mode) {
    if (a->_7e % 10 != 0) {
        a->_7e = u8(a->_7e + 1);
        return;
    }
    SightScan s;
    s.last = -1;
    const f32 vis = a->tweaks->visual_radius;
    Mat4 m = cur_matrix(a->creature->instance.get());
    {
        const f32 x = m.m[12], y = m.m[13], z = m.m[14], w = m.m[15];
        const f32 h = height_of(a->creature.get());
        m.m[12] = x + 0.0f;
        m.m[13] = std::fmaf(h, 12.0f, y);
        m.m[14] = z + 0.0f;
        m.m[15] = w + 0.0f;
    }
    s.a = a;
    s.eyes = &m;
    const f32 rx = m.m[8], ry = m.m[9], rz = m.m[10], rw = m.m[11];
    const f32 len = std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, ry * ry)));
    if (len == 0.0f) {
        s.back[0] = -rx;
        s.back[1] = -ry;
        s.back[2] = -rz;
    } else {
        const f32 inv = 1.0f / len;
        s.back[2] = -(rz * inv);
        s.back[1] = -(ry * inv);
        s.back[0] = -(rx * inv);
    }
    s.back[3] = -rw;
    const u32 th = a->target;
    u8* tobj = nullptr;
    if (!(th & 0xe0000000u)) tobj = handle_obj(th);
    if (tobj) {
        be<u32> soft;
        soft = 0;
        query_soft(a->creature->instance.get(), &soft);
        u8* ti = fld<bep<u8>>(tobj, 4).get();
        const f32 fx = fld<be<f32>>(ti, 0x50), fz = fld<be<f32>>(ti, 0x58), fy = fld<be<f32>>(ti, 0x54);
        const f32 oh = height_of(reinterpret_cast<Creature*>(tobj));
        const u32 st = state_of(a->creature.get());
        const u32 tf = a->tweaks->flags;
        const u32 ignore_block = tf & 2;
        const f32 r = ((st & 0x20) || (st & 0x10)) ? 8.0f : 1.6f;
        s32 hit = 0;
        if (!(tf & 0x800)) {
            const f32 ex = m.m[12], ey = m.m[13], ez = m.m[14];
            hit = engine::level_hit_swept_sphere(
                g_00563984.get(), Vec4{ex, ey, ez, r},
                Vec4{(fx + 0.0f) - ex, std::fmaf(oh, 15.2f, fy) - ey, (fz + 0.0f) - ez, 0.0f});
        }
        // the AI heads where its target stands
        auto head_to_target = [a] {
            if (Instance* t = handle_instance(a->target)) {
                u8* tb = reinterpret_cast<u8*>(t);
                enemy_ai_head_to(a, Vec4{fld<be<f32>>(tb, 0x50), fld<be<f32>>(tb, 0x54), fld<be<f32>>(tb, 0x58),
                                         fld<be<f32>>(tb, 0x5c)});
            }
        };
        if (!(mode & 0x88)) {
            const s32 fit = enemy_ai_can_fight(a, tobj);
            if (!fit || hit || (u32(soft) && !ignore_block)) {
                CombatCtl* k = ctl_of(a->creature.get());
                post(a->creature->instance.get(), event(0x3eb));
                if (k->playing && fld<u8>(k->move.get(), 0x13) == 0 &&
                    !(u16(fld<be<u16>>(k->move.get(), 0xe)) & 0x60) && s16(a->tweaks->ai_mode) != kAiModeStatic)
                    enemy_ai_stop_move(a);
                if (hit) goto look;
            }
            head_to_target();
        } else if (!hit) {
            if (enemy_ai_can_fight(a, tobj)) {
                if (!ignore_block && u32(soft)) head_to_target();
                else post(a->creature->instance.get(), event(0x3ea));
            }
            head_to_target();
        }
    } else if (s16(a->tweaks->ai_mode) != kAiMode4 && u32(a->team)) {
        engine::CollQuery& q = engine::g_coll_query;
        q.report = enemy_ai_report_seen;
        q._10[5] = 0;
        q.mask = 0;
        q.flags = 0;
        q._10[0] = 0;
        q._10[2] = 0;
        q._10[3] = 0;
        q._00 = a->team;
        q._10[1] = addr_of(a->creature->instance.get());
        q._10[4] = addr_of(&s);
        engine::level_touch_bounds(g_00563984.get(), Vec4{m.m[12], m.m[13], m.m[14], m.m[15]}, vis * 16.0f);
    }
look:
    {
        const f32 cos_half = math::sin_cos(f32(a->tweaks->visual_degree) / 360.0f * 0x1.921fb0p+2f, 1);
        for (; s.last >= 0; --s.last) {
            const u32 h = s.seen[s.last];
            Instance* in = handle_instance(h);
            if (!in) continue;
            if (s16(a->tweaks->ai_mode) == kAiMode3 && gowc::game::script_entity_id_of(in) != 0x3c) continue;
            if (enemy_ai_sight_check(cos_half, &s, h)) break;
        }
    }
    a->_7e = u8(a->_7e + 1);
}

namespace {
// the fight grid's matrix (at +4) and masks (+0x54 / +0x64, as in enemy_attack.cpp)
f32 gm(u8* g, u32 i) { return fld<be<f32>>(g, 4 + i * 4); }
bool cell_masked(u8* g, s32 cell) {
    const s32 q = cell / 32, r = cell - q * 32;
    if (r < 0) return false;
    return ((u32(fld<be<u32>>(g, 0x54 + u32(q * 4))) >> r) & 1u) || ((u32(fld<be<u32>>(g, 0x64 + u32(q * 4))) >> r) & 1u);
}
// p within 176 of the grid's centre along its rows 0 and 2
bool on_grid(u8* g, Vec4 p) {
    const f32 dy = gm(g, 13) - p.y, dx = gm(g, 12) - p.x, dz = gm(g, 14) - p.z;
    const f32 u = std::fmaf(dz, gm(g, 2), std::fmaf(dx, gm(g, 0), dy * gm(g, 1)));
    if (!(u <= 176.0f && u >= -176.0f)) return false;
    const f32 v = std::fmaf(dz, gm(g, 10), std::fmaf(dx, gm(g, 8), dy * gm(g, 9)));
    return v <= 176.0f && v >= -176.0f;
}
}  // namespace

// @gow1 00041758  the look while it has a fightable foe (AI modes hunt / 3 / 4; Static only looks around,
// others nothing), on the foe's fight grid (its group link +8). In a fight (no 0x88 mode bits) it keeps
// quiet while it stands on a free cell (or the target is near and it stands on the grid), else looks.
// Otherwise (bit 0x08 / 0x80), with a clear line between the aim points (nothing soft on it: the flag word
// is not set first on the PS3, here 0), the patrol point _68 and the creature both on the grid and a free
// cell: when the grid has a way from its cell to the foe's the foe is announced (0x3ea), else it heads
// where the target stands
void enemy_ai_look_grid(EnemyAi* a, u8* foe, u16 mode) {
    const s16 m = a->tweaks->ai_mode;
    if (m != kAiModeHunt && m != kAiMode3 && m != kAiMode4) {
        if (m == kAiModeStatic) enemy_ai_look(a, foe, mode);
        return;
    }
    auto* fc = reinterpret_cast<Creature*>(foe);
    u8* grid = fld<bep<u8>>(group_of(fc), 8).get();
    const Vec4 pos = cur_pos(a->creature->instance.get());
    if (!(mode & 0x88)) {
        if (!enemy_ai_can_fight(a, foe)) goto look;
        if (enemy_ai_target_far(a) && !on_grid(grid, pos)) goto look;
        if (cell_masked(grid, grid_cell_of(reinterpret_cast<game::WatchedXform*>(grid), pos))) goto look;
        return;
    }
    {
        be<u32> soft;
        soft = 0;   // (left unset on the PS3)
        engine::CollQuery& q = engine::g_coll_query;
        q._00 = 0x80000000u;
        q._10[1] = addr_of(a->creature->instance.get());
        q._10[5] = 0;
        q.mask = 0xa00000u;
        q.flags = 0;
        q._10[0] = 0;
        q._10[2] = 0;
        q._10[3] = 0;
        q.report = enemy_ai_report_soft;
        q._10[4] = addr_of(&soft);
        const Vec4 ea = aim_point(a->creature.get());
        const Vec4 eb = aim_point(foe);
        engine::level_hit_segment(g_00563984.get(), ea, eb);
        if ((mode & 0x80) || u32(soft) || !enemy_ai_can_fight(a, foe)) goto look;
        Vec4 wp;
        engine::waypoint_point(&wp, a->site->path.get(), u16(a->_68));
        if (!on_grid(grid, wp)) goto look;
        if (!on_grid(grid, pos)) return;
        if (!enemy_ai_can_fight(a, foe)) return;
        if (cell_masked(grid, grid_cell_of(reinterpret_cast<game::WatchedXform*>(grid), pos))) return;
        const s32 from = grid_cell_of(reinterpret_cast<game::WatchedXform*>(grid), pos);
        const s32 to = grid_cell_of(reinterpret_cast<game::WatchedXform*>(grid), cur_pos(fc->instance.get()));
        if (grid_path_next(reinterpret_cast<game::WatchedXform*>(grid), from, to) != -1) {
            post(a->creature->instance.get(), event(0x3ea));
            return;
        }
        if (Instance* t = handle_instance(a->target)) {
            u8* tb = reinterpret_cast<u8*>(t);
            enemy_ai_head_to(a, Vec4{fld<be<f32>>(tb, 0x50), fld<be<f32>>(tb, 0x54), fld<be<f32>>(tb, 0x58),
                                     fld<be<f32>>(tb, 0x5c)});
        }
        return;
    }
look:
    enemy_ai_look(a, foe, mode);
}

// ---------------------------------------------------------------------------------------------------------
// a debug marker over a point

namespace {
bool s_viewport_found = false;   // 0x53a008
void* s_viewport = nullptr;      // 0x53a010 "The_Viewport"
}  // namespace

// @gow1 0003ccdc  (no direct callers) marks a point on screen: the point raised by height + 32, projected
// through "The_Viewport" and, when it is in front (depth <= -1), drawn there
void enemy_ai_debug_mark(f32 height, Vec4 p) {
    if (!s_viewport_found) {
        s_viewport = engine::find_named("The_Viewport");
        s_viewport_found = true;
    }
    Vec4 q{f32(p.x) + 0.0f, (height + 32.0f) + f32(p.y), f32(p.z) + 0.0f, f32(p.w) + 0.0f};
    Vec4 screen;
    render::view_to_camera(&screen, static_cast<render::View*>(s_viewport), q);
    if (!(f32(screen.z) <= -1.0f)) return;
    Vec4 drawn;
    render::view_project(&drawn, static_cast<render::View*>(s_viewport), screen);
}

}  // namespace gowc::foe
