// SuperMedo God of War Collection PC - decompiled GOW1: the enemy AI's fight steering (the "Patrol"
// unit's 0x3c898, 0x3d7c8, 0x3e220 and 0x44418-0x4498c, layout in foe/enemy_ai.h).
//
// In a fight (mode 0x10, enemy_ai_think) the AI steers each think by enemy_ai_fight_step (0x4498c): towards
// the foe, or, when the foe's group link has a grid (its +8: 11 x 11 cells of 32 units around the grid's
// matrix, two 128-bit masks of cells not to stand in at +0x54 / +0x64) and the creature is on it, to the
// grid cell the AI holds (grid_cell, 0xff: none). Enemies with "Has Second Radius" (AI1 flag 0x100) share
// the room in the foe's fight square: the group link's +0x10 counts the sizes of the ones inside (their own
// link's +0x1a bit 2 clear), 0x3c898 moves them in and out of it. While it holds a cell the AI counts the
// ms it stands in it (_72) and since its last action (_76); once either passes the AI1 tweak times or the
// foe comes within the "Prox Radius" it acts (0x3dd2c) and may take another cell.
#include <cmath>

#include "gow1/foe/enemy_ai_util.h"
#include "gow1/foe/decision_tree.h"
#include "gow1/foe/fight_grid.h"
#include "gow1/game/player.h"
#include "gow1/engine/model.h"
#include "gow1/engine/util_rng.h"
#include "gow1/render/video.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/game/player_aim_b.h"

extern "C" {
extern gowc::bep<gowc::vfs::TweakTemplate> g_005622cc;   // the BlockMod template (script_commands.cpp)
extern gowc::be<gowc::u32> g_player_obj;   // the player object (player.cpp): +4 its listener
extern gowc::u8 g_00505050[];   // the difficulty (globgame_vars.cpp)
extern gowc::u8 g_00539c04[];   // per difficulty, 12 bytes: +8 the scale of action pauses
}

namespace gowc::game {
// the hero's hit counts (game/player_moves_b.cpp, in effects_misc.cpp's player stats state)
u32 player_move_hits(void* stats, s16 move);      // 0x71cd0 hits of a move lately (6 slots)
u32 player_context_hits(void* stats, s16 ctx);    // 0x71d18 hits in a context lately (4 slots)
void player_context_hit(void* stats, s16 ctx);    // 0x71c10 a context hit counted (kept 60 s)
struct GroupLink;
struct CombatCtl;
void combat_ctl_set_move(CombatCtl* c, s16 move);   // 0xcae14 combat_ctl.cpp
struct WatchedXform;
struct PlayerStatsState;
extern PlayerStatsState g_player_stats_state;   // 0x53ad70 effects_misc.cpp
void watched_xform_construct(WatchedXform* w);     // 0xd97b8 player.cpp
bool group_link_fits(const GroupLink* l, s32 n);   // 0xd7b1c creature_group_link.cpp
s32 game_var0();                                   // 0x3999c player.cpp
}

namespace gowc::foe {

using namespace ai_util;

namespace {

// a creature's size in a fight square (its soldier template's +0x244)
u16 square_size(Creature* c) { return u16(fld<be<u16>>(tdata(c), 0x244)); }

// the foe's combat controller has run its move's events this frame
void events_once(CombatCtl* k) {
    if (s32(k->stamp) != s32(render::g_video.frame)) {
        k->stamp = render::g_video.frame;
        combat_events_update(k);
    }
}

// the frame's step in ms
s32 step_ms() { return s32(step() * 1000.0f); }

// the fight grid a group link holds (+8)
game::WatchedXform* xf(u8* g) { return reinterpret_cast<game::WatchedXform*>(g); }

// the grid's matrix (at +4)
f32 gm(u8* g, u32 i) { return fld<be<f32>>(g, 4 + i * 4); }

// a cell in one of the grid's masks (+0x54, +0x64); none for a negative cell (the PPU's shift of 63)
bool cell_bit(u8* g, u32 off, s32 cell) {
    const s32 q = cell / 32, r = cell - q * 32;
    if (r < 0) return false;
    return (u32(fld<be<u32>>(g, off + u32(q * 4))) >> r) & 1u;
}

// the middle of a cell: rows (cell / 11 - 5) x 32 along matrix row 0, columns (cell % 11 - 5) x 32 along row 2
Vec4 cell_point(u8* g, s32 cell) {
    const s32 q = cell / 11;
    const f32 row = f32(q - 5) * 32.0f;
    const f32 col = f32(cell - q * 11 - 5) * 32.0f;
    const f32 y = std::fmaf(row, gm(g, 1), gm(g, 13));
    const f32 x = std::fmaf(row, gm(g, 0), gm(g, 12));
    const f32 z = std::fmaf(row, gm(g, 2), gm(g, 14));
    return Vec4{std::fmaf(col, gm(g, 8), x), std::fmaf(col, gm(g, 9), y), std::fmaf(col, gm(g, 10), z), 0.0f};
}

// `pos` stands in the cell around `p`: not above it (row 1) and within 16 along rows 0 and 2
bool in_cell(u8* g, Vec4 p, Vec4 pos) {
    const f32 dy = p.y - pos.y, dx = p.x - pos.x, dz = p.z - pos.z;
    const f32 up = std::fmaf(dz, gm(g, 6), std::fmaf(dx, gm(g, 4), dy * gm(g, 5)));
    if (!(up <= 0.0f)) return false;
    const f32 a = std::fmaf(dz, gm(g, 2), std::fmaf(dx, gm(g, 0), dy * gm(g, 1)));
    if (!(a <= 16.0f && a >= -16.0f)) return false;
    const f32 b = std::fmaf(dz, gm(g, 10), std::fmaf(dx, gm(g, 8), dy * gm(g, 9)));
    return b <= 16.0f && b >= -16.0f;
}

}  // namespace

// @gow1 0003c898  the fight square ("Has Second Radius", AI modes hunt / 3 / 4): an enemy outside it (its
// link's +0x1a bit 2) comes in within 1.1 x the second fight radius when the foe is not hit-proof (combat
// flag 2), the game is not paused for a script (game var 0), it plays no kind-2 move and the foe's square
// has room for it; one inside leaves it beyond 1.5 x the radius, or at once when one of those stops holding
void enemy_ai_fight_square(f32 dist, EnemyAi* a, u8* foe) {
    Ai1Tweaks* tw = a->tweaks.get();
    if (!(u32(tw->flags) & 0x100)) return;
    const s16 mode = tw->ai_mode;
    Creature* c = a->creature.get();
    if (mode != kAiModeHunt && mode != kAiMode3 && mode != kAiMode4) return;
    auto* fc = reinterpret_cast<Creature*>(foe);
    if (group_of(c)[0x1a] & 4) {
        if (f32(u16(tw->second_fight_radius)) * 16.0f * 1.1f <= dist) return;
        CombatCtl* own = ctl_of(c);
        if (own->playing && fld<u8>(own->move.get(), 0x13) == 2) return;
        CombatCtl* fk = ctl_of(fc);
        if (!fk) return;
        if (fk->playing) events_once(fk);
        if (u32(fk->flags) & 2) return;
        if (game::game_var0()) return;
        u8* tl = group_of(fc);
        u8* ol = group_of(c);
        const u16 n = square_size(c);
        if (!game::group_link_fits(reinterpret_cast<game::GroupLink*>(tl), s16(n))) return;
        fld<be<u16>>(tl, 0x10) = u16(u16(fld<be<u16>>(tl, 0x10)) + n);
        ol[0x1a] = u8(ol[0x1a] & ~4u);
        return;
    }
    CombatCtl* fk = ctl_of(fc);
    const u16 r = tw->second_fight_radius;
    CombatCtl* own = ctl_of(c);
    const u32 busy = own->playing ? u32(fld<u8>(own->move.get(), 0x13) == 2) : 0u;
    u32 stop = 0;
    if (fk) {
        if (fk->playing) events_once(fk);
        if ((u32(fk->flags) & 2) || game::game_var0()) stop = 1;
    }
    if ((f32(r) * 16.0f * 1.5f < dist) | stop | busy) {
        u8* tl = group_of(fc);
        u8* ol = group_of(c);
        a->grid_cell = 0xff;
        ol[0x1a] = ol[0x1a] | 4;
        const u16 n = square_size(c);
        auto& count = fld<be<u16>>(tl, 0x10);
        count = u16(count) < n ? u16(0) : u16(u16(count) - n);
    }
}

// @gow1 0003ce3c  "Has Grid" (AI1 flag 0x400): the fight grid of the creature's group link (+8, a
// game::WatchedXform made on first use) placed around it each think, unless it dangles or flies (state
// 0x4c): on the joint it stands on (+0x238's model, joint +0x23c; none: 0), upright at its position, or for
// a climber / swimmer along the wall normal (+0x20c, as row 1) with the centre raised to its middle
void enemy_ai_grid_place(EnemyAi* a) {
    if (!(u32(a->tweaks->flags) & 0x400)) return;
    u8* l = group_of(a->creature.get());
    if (!l) return;
    u8* grid = fld<bep<u8>>(l, 8).get();
    if (!grid) {
        grid = static_cast<u8*>(grid_alloc(0x78));
        game::watched_xform_construct(reinterpret_cast<game::WatchedXform*>(grid));
        fld<bep<u8>>(l, 8) = grid;
    }
    Creature* c = a->creature.get();
    if (state_of(c) & 0x4c) return;
    alignas(16) Mat4 jl;
    const Mat4* joint = nullptr;
    if (u8* n = fld<bep<u8>>(c, 0x238).get()) {
        if (auto* m = fld<bep<engine::Model>>(n, 0xfc).get()) {
            const s32 j = fld<be<s32>>(c, 0x23c);
            if (u64(m->stamp) != u64(engine::g_xform_stamp)) engine::model_update(m, engine::g_xform_stamp);
            jl = m->world_joints.get()[j];
            joint = &jl;
        }
    }
    Mat4 b;
    const u32 st = state_of(c);
    u8* in = reinterpret_cast<u8*>(c->instance.get());
    if ((st & 0x20) || (st & 0x10)) {
        const f32 nx = fld<be<f32>>(c, 0x20c), ny = fld<be<f32>>(c, 0x210);
        const f32 nz = fld<be<f32>>(c, 0x214), nw = fld<be<f32>>(c, 0x218);
        const f32 x0 = nx * 0.0f, y0 = ny * 0.0f;
        const f32 x = f32(fld<be<f32>>(in, 0x50)) + 0.0f, y = fld<be<f32>>(in, 0x54);
        const f32 z = f32(fld<be<f32>>(in, 0x58)) + 0.0f, w = f32(fld<be<f32>>(in, 0x5c)) + 0.0f;
        const f32 h = height_of(c);
        b = Mat4{{y0 - nz, std::fmaf(nz, 0.0f, -x0), nx - y0, 0.0f,   //
                  nx, ny, nz, nw,                                    //
                  0.0f, 1.0f, 0.0f, 0.0f,                            //
                  x, std::fmaf(h, 8.0f, y), z, w}};
    } else {
        b = Mat4{{1.0f, 0.0f, 0.0f, 0.0f,   //
                  0.0f, 1.0f, 0.0f, 0.0f,   //
                  0.0f, 0.0f, 1.0f, 0.0f,   //
                  fld<be<f32>>(in, 0x50), fld<be<f32>>(in, 0x54), fld<be<f32>>(in, 0x58), fld<be<f32>>(in, 0x5c)}};
    }
    grid_place(xf(grid), joint, b);
}

// @gow1 0003d7c8  the target (a live handle) is beyond the "Safe Zone Radius" (x16) from the creature
s32 enemy_ai_target_far(EnemyAi* a) {
    Instance* t = handle_instance(a->target);
    if (!t) return 0;
    const Vec4 tp = cur_pos(t);
    const Vec4 p = cur_pos(a->creature->instance.get());
    const f32 dy = tp.y - p.y, dx = tp.x - p.x, dz = tp.z - p.z;
    const f32 r = f32(a->tweaks->safe_zone_radius) * 16.0f;
    return std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)) > r * r ? 1 : 0;
}

// @gow1 0003aea0  free to act: the action pause (_74) is over and the creature plays no move, or one that
// can be broken off (move flag 0x100), or whose sphere (its width x16 around its position) is off screen
s32 enemy_ai_can_act(EnemyAi* a) {
    Creature* c = a->creature.get();
    u8* in = reinterpret_cast<u8*>(c->instance.get());
    const f32 x = fld<be<f32>>(in, 0x50), z = fld<be<f32>>(in, 0x58), y = fld<be<f32>>(in, 0x54);
    const f32 w = width_of(c);
    if (u16(a->_74)) return 0;
    CombatCtl* k = ctl_of(c);
    if (!k->playing || (u16(fld<be<u16>>(k->move.get(), 0xe)) & 0x100)) return 1;
    const s32 r = game::sphere_in_view(Vec4{x, y, z, w * 16.0f});
    return ((r >> 31) - ((r >> 31) ^ r)) >> 31;   // 1 when r > 0, -1 when r < 0
}

// @gow1 0003dd2c  the action: with a live target of its team that is an object (kind 0), free to act and
// a decision tree, the tree picks (_28, 0x13b78); with a group and a pick, the creature alive (+0x164),
// the pick's actions by the distance to the target and the room left in the target's fight counts
// (group link +0x12 / +0x16 and +0x14 / +0x18; none while it is locked (+0x1a bits 0-1) or a script holds
// the game; outside the square the first only for Idle AIs) give the action (_38): it takes its share of
// those counts, starts its move (+0xc, -1: none) and sets the action pause (_74: its +0x16 ms scaled by
// the difficulty). 1: it acted
s32 enemy_ai_act(EnemyAi* a) {
    const u32 h = a->target;
    if (u32(fld<be<u32>>(handle_entry(h), 0)) != h) return 0;
    auto* tin = ptr<u8>(u32(fld<be<u32>>(handle_entry(h), 4)));
    if (!tin) return 0;
    if (!enemy_ai_can_act(a)) return 0;
    if (!a->dtree) return 0;
    if (ctl_of(a->creature.get())->playing) return 0;
    if (!(u32(fld<be<u32>>(tin, 0xec)) & u32(a->team))) return 0;
    u8* obj = handle_obj(h);
    if (!obj) return 0;
    Creature* c = a->creature.get();
    u8* ol = group_of(c);
    u8* tl = group_of(reinterpret_cast<Creature*>(obj));
    if (!ol) {
        a->dt_choice = dtree_pick(a->dtree.get(), a, obj);
        return 0;
    }
    u8* grp = fld<bep<u8>>(ol, 0xc).get();
    a->dt_choice = dtree_pick(a->dtree.get(), a, obj);
    if (!grp || !a->dt_choice) return 0;
    if (!(f32(fld<be<f32>>(c, 0x164)) > 0.0f)) return 0;
    const Vec4 p = cur_pos(c->instance.get());
    const Vec4 t = cur_pos(reinterpret_cast<Instance*>(tin));
    const f32 dy = p.y - t.y, dx = p.x - t.x, dz = p.z - t.z;
    const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    // the room left in a count (cur) below its most (max)
    auto room = [tl](u32 cur, u32 max) -> u16 {
        if (tl[0x1a] & 3) return 0;
        if (game::game_var0()) return 0;
        if (!(u16(fld<be<u16>>(tl, max)) > u16(fld<be<u16>>(tl, cur)))) return 0;
        u16 most = 0;
        if (!(tl[0x1a] & 3) && !game::game_var0()) most = fld<be<u16>>(tl, max);
        return u16(most - u16(fld<be<u16>>(tl, cur)));
    };
    u16 r12 = room(0x12, 0x16);
    const u16 r14 = room(0x14, 0x18);
    if ((ol[0x1a] & 4) && s16(a->tweaks->ai_mode) != kAiModeIdle) r12 = 0;
    u8* pick = dt_choice_step(dist, a->dt_choice.get(), a->dtree.get(), 0, r12, r14);
    a->_38 = pick;
    if (!pick) return 0;
    fld<be<u16>>(tl, 0x12) = u16(u16(fld<be<u16>>(pick, 0x12)) + u16(fld<be<u16>>(tl, 0x12)));
    fld<be<u16>>(tl, 0x14) = u16(u16(fld<be<u16>>(a->_38.get(), 0x14)) + u16(fld<be<u16>>(tl, 0x14)));
    if (s16(fld<be<u16>>(a->_38.get(), 0xc)) >= 0)
        game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(ctl_of(c)),
                                  s16(fld<be<u16>>(a->_38.get(), 0xc)));
    const s32 diff = s16(*reinterpret_cast<const be<u16>*>(g_00505050));
    const f32 sc = *reinterpret_cast<const be<f32>*>(g_00539c04 + diff * 12 + 8);
    a->_74 = u16(s64(f32(u16(fld<be<u16>>(a->_38.get(), 0x16))) * sc));
    return 1;
}

// @gow1 0003e220  the clocks of the grid cell the AI holds (`len`: the distance to the foe): with no cell it
// takes one near where it stands. Standing in it, both clocks run (_72 inside, _76 since its last action);
// off it only _76, and a cell that became masked (or, inside the square with the target near, any time
// spent inside) moves the hold to the cell it stands in. Once _72 passes the "Inside Square Time", _76 the
// "Force Action Time" or the foe comes within the "Prox Radius" (not climbing, not swimming on a wall) it
// acts (0x3dd2c; outside the square only beyond 0.75 x the second radius). Inside the square with the
// target too far: having acted it lets go of the cell; else after the wait (the "Pass Force
// Act Time" once outside) it takes a new one.
void enemy_ai_grid_clock(f32 radius, f32 len, EnemyAi* a, u8* grid, Vec4 pos) {
    Creature* c = a->creature.get();
    const u8 lb = group_of(c)[0x1a];
    if (a->grid_cell == 0xff) {
        a->grid_cell = u8(grid_free_cell(radius, xf(grid), grid_cell_of(xf(grid), pos)));
        a->_76 = 0;
        a->_72 = 0;
        return;
    }
    const u32 far = lb & 4;
    const s32 out = enemy_ai_target_far(a);
    const u8 cell = a->grid_cell;
    if (in_cell(grid, cell_point(grid, cell), pos)) {
        a->_76 = u16(step_ms() + u16(a->_76));
        a->_72 = u16(step_ms() + u16(a->_72));
    } else {
        a->_76 = u16(step_ms() + u16(a->_76));
        bool moved;
        if ((far | u32(out)) == 0 && u16(a->_72) != 0) moved = true;
        else moved = cell_bit(grid, 0x54, cell) || cell_bit(grid, 0x64, cell);
        if (moved) a->grid_cell = u8(grid_cell_of(xf(grid), pos));
        a->_72 = 0;
    }
    const Ai1Tweaks* tw = a->tweaks.get();
    const u16 wait = (group_of(c)[0x1a] & 4) ? u16(tw->pass_force_act_time) : u16(tw->force_action_time);
    if (!(u16(a->_72) > u16(tw->inside_square_time) || u16(a->_76) > u16(tw->force_action_time) ||
          f32(tw->prox_radius) * 16.0f >= len))
        return;
    const u32 st = state_of(c);
    if (st & 0x10) return;
    if ((st & 0x20) && (u32(fld<be<u32>>(c, 0x2c0)) & 0x300)) return;
    s32 acted = 0;
    if (!far) {
        acted = enemy_ai_act(a);
    } else if (f32(u16(tw->second_fight_radius)) * 16.0f * 0.75f <= len) {
        enemy_ai_act(a);
    }
    if (!out || far) return;
    if (acted) {
        a->_76 = 0;
        a->_72 = 0;
        fld<be<u32>>(c, 0x2c0) = u32(fld<be<u32>>(c, 0x2c0)) & ~1u;
        a->grid_cell = 0xff;
        return;
    }
    if (u16(a->_76) >= wait) {
        a->_76 = 0;
        a->_72 = 0;
        a->grid_cell = u8(grid_free_cell(radius, xf(grid), grid_cell_of(xf(grid), pos)));
    }
}

// @gow1 00044418  the path walk towards the patrol path point nearest `p`
s32 enemy_ai_toward_site(EnemyAi* a, Vec4* move, Vec4* look, Vec4 p) {
    return enemy_ai_path_step(a, move, look, site_nearest(0.0f, a->site.get(), p));
}

// @gow1 000444ac  the steering to the grid cell the AI holds: none, or standing in a masked cell (it lets go):
// the path walk to the foe (pos + move); else towards the cell, by way of the next cell on the grid's way
// (the arrival kept slow unless that is the held cell); standing in it, or the cell off the patrol site:
// no move. Standing on the way's last cell the AI takes the hold anew there.
void enemy_ai_grid_step(f32 radius, EnemyAi* a, u8* grid, Vec4* move, Vec4* look, Vec4 pos) {
    PatrolSite* site = a->site.get();
    if (a->grid_cell == 0xff) {
        enemy_ai_toward_site(a, move, look, Vec4{move->x + pos.x, pos.y + move->y, pos.z + move->z,
                                                 pos.w + move->w});
        return;
    }
    const s32 cell = grid_cell_of(xf(grid), pos);
    if (cell_bit(grid, 0x54, cell) || cell_bit(grid, 0x64, cell)) {
        a->_72 = 0;
        a->grid_cell = 0xff;
        enemy_ai_toward_site(a, move, look, Vec4{move->x + pos.x, pos.y + move->y, pos.z + move->z,
                                                 pos.w + move->w});
        return;
    }
    s32 target = cell;
    s32 brake = 1;
    if (cell != s32(a->grid_cell)) {
        if (cell == -1) {
            target = a->grid_cell;
        } else {
            const u32 r = u32(grid_path_next(xf(grid), cell, a->grid_cell));
            target = s32(r & 0xff);
            brake = u8(r ^ a->grid_cell) == 0 ? 1 : 0;
            if (cell == target) {
                a->_72 = 0;
                a->grid_cell = u8(grid_free_cell(radius, xf(grid), grid_cell_of(xf(grid), pos)));
            }
        }
    }
    const Vec4 p = cell_point(grid, target);
    if (!in_cell(grid, p, pos)) {
        const f32 dy = f32(site->center[1]) - p.y;
        const f32 dx = f32(site->center[0]) - p.x;
        const f32 dz = f32(site->center[2]) - p.z;
        if (f32(site->radius) > std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)))) {
            enemy_ai_steer_to(a, Vec4{p.x, p.y, p.z, 8.0f}, move, look, brake);
            return;
        }
    }
    *move = Vec4{0.0f, 0.0f, 0.0f, 0.0f};
}

// @gow1 0004498c  mode 0x10, the fight: towards the foe (a creature). Its fight square first (0x3c898), the
// distraction clock; holding a wire or under the surface: that steering. Else (climbers and swimmers aim at
// their middle, others not flying are tied to the ground) on the foe's grid (within 176 of its centre along
// rows 0 and 2) the grid cell's clocks and steering, off it the path walk to the foe; the creature faces it.
void enemy_ai_fight_step(EnemyAi* a, u8* foe) {
    Creature* c = a->creature.get();
    Vec4 pos = cur_pos(c->instance.get());
    Instance* fin = fld<bep<Instance>>(foe, 4).get();
    const Vec4 fp = cur_pos(fin);
    Vec4 d{fp.x - pos.x, fp.y - pos.y, fp.z - pos.z, fp.w - pos.w};
    f32 len = std::sqrt(std::fmaf(d.z, d.z, std::fmaf(d.x, d.x, d.y * d.y)));
    if (len == 0.0f) len = 0.0001f;
    Vec4 look{0.0f, 0.0f, 0.0f, 1.0f};
    Vec4 dir{d.x / len, d.y / len, d.z / len, d.w / len};
    enemy_ai_fight_square(len, a, foe);
    enemy_ai_distract_tick(a);
    u32 st = state_of(c);
    if ((st & 0x400) || ((st & 0x20) && (st & 0x400000))) {
        enemy_ai_steer_surface(a, &d, &look, fp, pos);
        enemy_ai_steer(a, d, look, d);
        return;
    }
    const Ai1Tweaks* tw = a->tweaks.get();
    const u16 rr = (group_of(c)[0x1a] & 4) ? u16(tw->second_fight_radius) : u16(tw->fight_radius);
    const f32 radius = f32(rr) * 16.0f;
    st = state_of(c);
    if (st & 0x30) {
        const f32 h = height_of(c);
        pos.w = pos.w + 0.0f;
        pos.y = std::fmaf(h, 8.0f, pos.y);
        pos.x = pos.x + 0.0f;
        pos.z = pos.z + 0.0f;
        const Vec4 f2 = cur_pos(fin);
        d = Vec4{f2.x - pos.x, f2.y - pos.y, f2.z - pos.z, f2.w - pos.w};
        const f32 l2 = std::sqrt(std::fmaf(d.z, d.z, std::fmaf(d.x, d.x, d.y * d.y)));
        dir = d;
        if (l2 != 0.0f) {
            const f32 inv = 1.0f / l2;
            dir.z = inv * d.z;
            dir.x = d.x * inv;
            dir.y = inv * d.y;
        }
    } else if (!(st & 0x40)) {
        fld<be<u32>>(c, 0x2c0) = u32(fld<be<u32>>(c, 0x2c0)) | 1u;
    }
    if (u8* grid = fld<bep<u8>>(group_of(reinterpret_cast<Creature*>(foe)), 8).get()) {
        const f32 ry = gm(grid, 13) - pos.y, rx = gm(grid, 12) - pos.x, rz = gm(grid, 14) - pos.z;
        const f32 u = std::fmaf(rz, gm(grid, 2), std::fmaf(rx, gm(grid, 0), ry * gm(grid, 1)));
        bool on = false;
        if (u <= 176.0f && u >= -176.0f) {
            const f32 v = std::fmaf(rz, gm(grid, 10), std::fmaf(rx, gm(grid, 8), ry * gm(grid, 9)));
            on = v <= 176.0f && v >= -176.0f;
        }
        if (on) {
            enemy_ai_grid_clock(radius, len, a, grid, pos);
            enemy_ai_grid_step(radius, a, grid, &d, &look, pos);
        } else {
            enemy_ai_toward_site(a, &d, &look, Vec4{pos.x + d.x, pos.y + d.y, pos.z + d.z, pos.w + d.w});
        }
    }
    enemy_ai_steer(a, d, look, dir);
}

// @gow1 0003bf1c  (slot 7, the brain's slot 0) a hit coming from `who` (an instance) with `move` and `ctx`
// (-1: none): may the creature block it? Against the hero with a "Block Modifier Tweaks" entry (a BlockMod:
// per move and per context a count of recent hits) it blocks for sure once the hero's count of that move
// (then context) reaches its "Limit", else above its "Min" with a chance growing from "Min Block" percent
// to 100 at the limit; a context hit that does not lead to a block is counted. Else (and when those fail) in
// a group, with "Block" percent luck. Blocking queues the decision tree's pick's move (the pick made
// against `who`'s object when none is held). 1: it blocks
s32 enemy_ai_block(EnemyAi* a, u32 who, s16 move, s16 ctx) {
    u8* w = ptr<u8>(who);
    auto* stats = &game::g_player_stats_state;
    auto pick = [a, w] {
        if (!a->dt_choice && a->dtree) a->dt_choice = dtree_pick(a->dtree.get(), a, handle_obj(first_handle(w)));
    };
    // the pick's move queued (1: done)
    auto block = [a] {
        CombatCtl* k = ctl_of(a->creature.get());
        u8* mv = a->dt_choice ? dt_choice_link(a->dt_choice.get()) : nullptr;
        if (!k || !mv) return false;
        game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(k), s16(fld<be<u16>>(mv, 0xc)));
        return true;
    };
    // the chance from `mb` percent (the count just above `mn`) to 100 (at `lim`)
    auto lucky = [](f32 mb, s32 cnt, s32 mn, s32 lim) {
        const f32 r = engine::rng_next(&engine::g_rng) * 100.0f;
        return std::fmaf(100.0f - mb, f32(cnt - mn) / f32(lim - mn), mb) >= r;
    };
    const s16 bmref = a->tweaks->block_mod;
    if (bmref != -1 && u32(fld<be<u32>>(fld<bep<u8>>(ptr<u8>(u32(g_player_obj)), 4).get(), 4)) == who) {
        // a BlockMod (game/script_commands.cpp): +0x14 move_min_block[10], +0x3c context_min_block[2],
        // +0x44 move[10], +0x58 context[2], +0x5c move_min[10], +0x66 context_min[2], +0x68 move_limit[10],
        // +0x72 context_limit[2]
        u8* bm = reinterpret_cast<u8*>(vfs::template_instance(g_005622cc.get(), u16(bmref), true));
        if (u16(move) != 0xffff) {
            for (u32 i = 0; i < 10; ++i) {
                if (u16(move) != u16(fld<be<u16>>(bm, 0x44 + 2 * i))) continue;
                const s32 lim = bm[0x68 + i], mn = bm[0x5c + i];
                const s32 cnt = s32(game::player_move_hits(stats, move));
                pick();
                if (!(lim > cnt) && block()) return 1;
                if (cnt > mn && lucky(fld<be<f32>>(bm, 0x14 + 4 * i), cnt, mn, lim) && block()) return 1;
                break;
            }
        }
        if (u16(ctx) != 0xffff) {
            s32 k = -1;
            if (u16(ctx) == u16(fld<be<u16>>(bm, 0x58))) k = 0;
            else if (u16(ctx) == u16(fld<be<u16>>(bm, 0x5a))) k = 1;
            if (k >= 0) {
                const s32 mn = bm[0x66 + k], lim = bm[0x72 + k];
                const s32 cnt = s32(game::player_context_hits(stats, ctx));
                pick();
                if (!(lim > cnt) && block()) return 1;
                if (!(cnt < mn) && lucky(fld<be<f32>>(bm, 0x3c + 4 * k), cnt, mn, lim) && block()) return 1;
            }
            game::player_context_hit(stats, ctx);
        }
    }
    if (!a->dtree) return 0;
    u8* g = enemy_ai_group(a);
    a->dt_choice = dtree_pick(a->dtree.get(), a, handle_obj(first_handle(w)));
    if (!g || !a->dt_choice) return 0;
    if (!(engine::rng_next(&engine::g_rng) * 100.0f <= f32(a->block))) return 0;
    CombatCtl* k = ctl_of(a->creature.get());
    u8* mv = dt_choice_link(a->dt_choice.get());
    if (!k || !mv) return 0;
    game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(k), s16(fld<be<u16>>(mv, 0xc)));
    return 1;
}

// @gow1 0003b808  state 0x10c (away, e.g. held by a spawned object): each tick. With a spawned object
// (+0x31c) the object shakes more and more (up to 1.6 units across, x and z) towards the "Auto Smash Time"
// (ms counted in _3c; the creature updates in mode 4); 1 once that has passed. Else the creature updates
// (mode 1); 1 when it is dead or no longer plays its soldier's move +0x270
s32 enemy_ai_away_tick(EnemyAi* a) {
    Creature* c = a->creature.get();
    CombatCtl* k = ctl_of(c);
    engine::Node* sp = c->spawned.get();
    if (!sp) {
        vcall<u32>(a->creature.get(), 2, 1u);
        if (!(f32(fld<be<f32>>(a->creature.get(), 0x164)) > 0.0f)) return 1;
        return (u32(u16(fld<be<u16>>(tdata(c), 0x270))) ^ u32(s32(k->move_id))) != 0 ? 1 : 0;
    }
    const u32 limit = a->tweaks->auto_smash_time;
    f32 t = f32(u32(a->_3c)) / f32(limit);
    const f32 dx = engine::rng_next(&engine::g_rng) - 0.5f;
    const f32 dz = engine::rng_next(&engine::g_rng) - 0.5f;
    t = (t * 16.0f) * 0.1f;
    const f32 x = sp->local.m[12], y = sp->local.m[13], z = sp->local.m[14], w = sp->local.m[15];
    sp->local.m[15] = t * 0.0f + w;
    sp->local.m[12] = std::fmaf(dx, t, x);
    sp->local.m[13] = t * 0.0f + y;
    sp->local.m[14] = std::fmaf(dz, t, z);
    engine::node_touch(sp);
    a->_3c = s32(s32(a->_3c) + s32(s64(step() * 1000.0f)));
    vcall<u32>(a->creature.get(), 2, 4u);
    return limit < u32(a->_3c) ? 1 : 0;
}

}  // namespace gowc::foe
