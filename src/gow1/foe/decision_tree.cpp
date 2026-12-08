// SuperMedo God of War Collection PC - decompiled GOW1: the AI decision trees at work (see
// foe/decision_tree.h): the 28 condition functions the trees ask (0x13548-0x14bb0, their table is game
// g_ai_functions 0x535150, filled by game/ai_scripts.cpp), the tree walk (0x13850 / 0x13b78) and the two
// weighted picks inside a choice (0xb7594 / 0xb7628).
//
// A condition gets the AI, its foe (a creature: +4 its instance) and the test node's argument byte. The
// kind in its table entry says how the walk compares the answer with the node's value: 0 as floats (the
// function returns the float's bits), 1 / 2 equal or not, 3 as signed integers. Distances are in the PS2
// units of 16 (x 1/16), angles in degrees.
#include <bit>
#include <cmath>

#include "gow1/foe/spawn_handler.h"
#include "gow1/foe/decision_tree.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/foe/enemy_ai.h"
#include "gow1/core/trig.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/game/actor.h"
#include "gow1/game/decision_tree.h"
#include "gow1/render/video.h"
#include "gow1/rope/creature.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/game/player_aim_b.h"

// not decompiled yet
extern "C" {
extern gowc::bep<gowc::vfs::TweakTemplate> g_005624b4;              // the Spawn template (script_commands.cpp)
extern gowc::be<gowc::u32> g_player_obj;                            // the player object (player.cpp)
extern gowc::u8 g_00505050[];                                       // the difficulty (game_vars.cpp)
extern gowc::u8 g_00539c04[];                                       // per difficulty, 12 bytes: +8 the scale of action pauses
extern gowc::be<gowc::f32> g_0052b750;                              // the frame's scaled step (seconds)
}

namespace gowc::game {
struct AiFunctionTable;
extern AiFunctionTable g_ai_functions;   // 0x535150 ai_scripts.cpp
}

namespace gowc::foe {

namespace {
using engine::Actor;
using engine::Instance;

constexpr f32 kUnit = 0.0625f;                                  // 1/16
constexpr f32 kDegrees = std::bit_cast<f32>(0x42652ee4u);       // 57.2958 (180 / pi)

Actor* actor(void* p) { return static_cast<Actor*>(p); }
Instance* inst_of(void* a) { return actor(a)->instance.get(); }
Instance* self_inst(EnemyAi* a) { return inst_of(a->creature.get()); }
f32 L(const Instance* in, u32 i) { return in->local.m[i]; }   // the local matrix (rows 0..3: m[0..15])
u32 bits(f32 f) { return std::bit_cast<u32>(f); }
CombatCtl* ctl_of(void* c) { return engine::vcall<CombatCtl*>(c, 12); }   // slot 12: the combat controller

// 0x13618 (no table entry): an actor's motion kind from its state (+0x160): 0x20 -> 1, 4 -> 2, 0x400 -> 3, 0
u32 motion_kind(Actor* c) {
    const u32 s = c->state;
    if (s & 0x20) return 1;
    if (s & 4) return 2;
    return (s & 0x400) ? 3 : 0;
}

// 0x136c8 (no table entry): an actor's +0x164 / +0x168 (a level and its maximum)
f32 meter(Actor* c) { return f32(c->_164) / f32(c->_168); }

// the angle (degrees, signed by the side row 0 points to) of direction d from the basis' -row 2
f32 signed_angle(const Instance* b, f32 dx, f32 dy, f32 dz) {
    f32 nx = dx, ny = dy, nz = dz;
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        nz = dz * inv;
        nx = dx * inv;
        ny = dy * inv;
    }
    const f32 c = std::fmaf(-L(b, 10), nz, std::fmaf(-L(b, 9), ny, -(L(b, 8) * nx)));
    const f32 ac = math::acos_poly(c);
    const f32 side = std::fmaf(nz, L(b, 2), std::fmaf(nx, L(b, 0), ny * L(b, 1)));
    if (side < 0.0f) return -kDegrees * ac;
    return kDegrees * ac;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------
// the condition functions

// @gow1 00013548  how far the foe is along the AI's -row 2 (ahead), /16
u32 ai_foe_ahead(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    const f32 dx = L(f, 12) - L(s, 12), dy = L(f, 13) - L(s, 13), dz = L(f, 14) - L(s, 14);
    return bits(std::fmaf(dz, -L(s, 10), std::fmaf(dy, -L(s, 9), -(L(s, 8) * dx))) * kUnit);
}

// @gow1 000135b0  how far the foe is along the AI's -row 0 (to the side), /16
u32 ai_foe_side(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    const f32 dx = L(f, 12) - L(s, 12), dy = L(f, 13) - L(s, 13), dz = L(f, 14) - L(s, 14);
    return bits(std::fmaf(dz, -L(s, 2), std::fmaf(dy, -L(s, 1), -(L(s, 0) * dx))) * kUnit);
}

// @gow1 0001365c @gow1-inline 00013618  the foe's motion kind (state 0x20: 1, 4: 2, 0x400: 3, else 0)
u32 ai_foe_motion(EnemyAi*, u8* foe, u32) { return motion_kind(actor(foe)); }

// @gow1 00013664  the foe is above the AI (along its row 1)
u32 ai_foe_above(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    const f32 dy = L(f, 13) - L(s, 13), dx = L(f, 12) - L(s, 12), dz = L(f, 14) - L(s, 14);
    return std::fmaf(dz, L(s, 6), std::fmaf(dx, L(s, 4), dy * L(s, 5))) > 0.0f ? 1 : 0;
}

// @gow1 000136e4 @gow1-inline 000136c8  the foe's meter (+0x164 / +0x168)
u32 ai_foe_meter(EnemyAi*, u8* foe, u32) { return bits(meter(actor(foe))); }

// @gow1 000136ec  the foe plays a move whose kind byte (+0x13) is 1
u32 ai_foe_move_kind1(EnemyAi*, u8* foe, u32) {
    CombatCtl* c = ctl_of(foe);
    if (!c->playing) return 0;
    return s8(c->move.get()[0x13]) == 1 ? 1 : 0;
}

// @gow1 00013760  the foe's slot-25 time scale is below 0.01 (it is all but frozen)
u32 ai_foe_still(EnemyAi*, u8* foe, u32) {
    return engine::vcall<f32>(foe, 25) < std::bit_cast<f32>(0x3c23d70au) ? 1 : 0;
}

// @gow1 000137b8  the foe plays a move
u32 ai_foe_attacking(EnemyAi*, u8* foe, u32) { return ctl_of(foe)->playing ? 1 : 0; }

// @gow1 00013810  the player object's +0x66
u32 ai_player_half66(EnemyAi*, u8*, u32) { return *ptr<be<u16>>(u32(g_player_obj) + 0x66); }

// @gow1 00013f30  the AI is on screen: a sphere of its width x 16 at its position is in the hero view
u32 ai_self_room(EnemyAi* a, u8*, u32) {
    rope::Creature* c = a->creature.get();
    const Instance* in = c->instance.get();
    const f32 x = L(in, 12), z = L(in, 14), y = L(in, 13);
    const f32 w = engine::vcall<f32>(c, 24);
    return u32(game::sphere_in_view(engine::Vec4{x, y, z, w * 16.0f}));
}

// @gow1 00013fc8  the AI's state bits 0x4c (4, 8, 0x40)
u32 ai_self_state(EnemyAi* a, u8*, u32) { return u32(a->creature->state) & 0x4c; }

// @gow1 00013fdc  the AI's meter (+0x164 / +0x168)
u32 ai_self_meter(EnemyAi* a, u8*, u32) { return bits(meter(a->creature.get())); }

// @gow1 00013fe4 @gow1 00014034  asks the AI creature for its group link (slot 15) and answers 0 (two copies)
u32 ai_group_poke(EnemyAi* a, u8*, u32) {
    engine::vcall<u8*>(a->creature.get(), 15);
    return 0;
}

// @gow1 0001402c  the AI's motion kind
u32 ai_self_motion(EnemyAi* a, u8*, u32) { return motion_kind(a->creature.get()); }

// @gow1 0001407c  the distance to the foe, /16
u32 ai_foe_distance(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    const f32 dy = L(s, 13) - L(f, 13), dx = L(s, 12) - L(f, 12), dz = L(s, 14) - L(f, 14);
    return bits(std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))) * kUnit);
}

// @gow1 000140d4  the foe's height over the AI (along its row 1), /16
u32 ai_foe_height(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    const f32 dy = L(f, 13) - L(s, 13), dx = L(f, 12) - L(s, 12), dz = L(f, 14) - L(s, 14);
    return bits(std::fmaf(dz, L(s, 6), std::fmaf(dx, L(s, 4), dy * L(s, 5))) * kUnit);
}

// @gow1 00014430  the AI is in a group (slot 15) whose +0x1a has no bit 2
u32 ai_group_free(EnemyAi* a, u8*, u32) {
    if (!a || !a->creature) return 0;
    if (!engine::vcall<u8*>(a->creature.get(), 15)) return 0;
    const u8* g = engine::vcall<u8*>(a->creature.get(), 15);
    return (g[0x1a] & 4) ? 0 : 1;
}

// @gow1 000144f4  the foe is in front of the AI (along its -row 2)
u32 ai_foe_in_front(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    const f32 dy = L(f, 13) - L(s, 13), dx = L(f, 12) - L(s, 12), dz = L(f, 14) - L(s, 14);
    return std::fmaf(dz, L(s, 10), std::fmaf(dx, L(s, 8), dy * L(s, 9))) < 0.0f ? 1 : 0;
}

// @gow1 00014558  the foe is on the AI's -row 0 side
u32 ai_foe_on_side(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    const f32 dy = L(f, 13) - L(s, 13), dx = L(f, 12) - L(s, 12), dz = L(f, 14) - L(s, 14);
    return std::fmaf(dz, L(s, 2), std::fmaf(dx, L(s, 0), dy * L(s, 1))) < 0.0f ? 1 : 0;
}

// @gow1 000145bc  the Spawn tweak `arg` names a spawner in the AI's level whose next spawn is ready
u32 ai_spawner_ready(EnemyAi* a, u8*, u32 arg) {
    auto* t = reinterpret_cast<u8*>(vfs::template_instance(g_005624b4.get(), u16(arg), true));
    if (t[0x18] == 0) return 0;
    engine::ObjClass* c1 = g_006cffd0[1];
    auto* level = static_cast<u8*>(c1->vt->slot_50(c1, a->creature->instance.get()));
    game::LevelScriptObj* sp = spawn_handler_find(reinterpret_cast<const char*>(t + 0x18), ptr<engine::ObjClass>(*reinterpret_cast<be<u32>*>(level + 0x88)));
    if (!sp) return 0;
    return u32(spawn_handler_ready(sp));
}

// @gow1 0001469c @gow1-inline 00014708  the foe stands on the AI: above it and within 8 units (128) along its rows 0 and 2
u32 ai_foe_on_top(EnemyAi* a, u8* foe, u32) {
    if (!ai_foe_above(a, foe, 0)) return 0;
    const f32 side = std::bit_cast<f32>(ai_foe_side(a, foe, 0));
    if (std::fabs(side) >= 8.0f) return 0;
    const f32 ahead = std::bit_cast<f32>(ai_foe_ahead(a, foe, 0));
    return std::fabs(ahead) >= 8.0f ? 0 : 1;
}

// @gow1 00014770  the player object's +0x88
u32 ai_player_word88(EnemyAi*, u8*, u32) { return *ptr<be<u32>>(u32(g_player_obj) + 0x88); }

// @gow1 00014780  the move the foe plays (its index), -1: none
u32 ai_foe_move_id(EnemyAi*, u8* foe, u32) {
    CombatCtl* c = ctl_of(foe);
    if (!c || !c->playing) return u32(-1);
    return u32(s32(c->move_id));
}

// @gow1 000147fc  the distance to the foe across (x and z only), /16
u32 ai_foe_flat_distance(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    const f32 dx = L(f, 12) - L(s, 12), dz = L(f, 14) - L(s, 14);
    return bits(std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, 0.0f))) * kUnit);
}

// @gow1 00014848  the foe's bearing from the AI: degrees off its -row 2, negative on its -row 0 side
u32 ai_foe_bearing(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    return bits(signed_angle(s, L(f, 12) - L(s, 12), L(f, 13) - L(s, 13), L(f, 14) - L(s, 14)));
}

// @gow1 00014990  the foe's elevation seen from the AI: degrees between the way to it and the level (world
// x / z; 0 straight across, 90 straight up or down)
u32 ai_foe_azimuth(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    const f32 dx = L(f, 12) - L(s, 12), dz = L(f, 14) - L(s, 14), dy = L(f, 13) - L(s, 13);
    f32 xx = dx * dx;
    f32 zz = dz * dz;
    f32 hx = dx, hz = dz;
    const f32 len = std::sqrt(std::fmaf(dy, dy, xx) + zz);
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        hz = dz * inv;
        hx = dx * inv;
        zz = hz * hz;
        xx = hx * hx;
    }
    // the cosine: (hx, 0, hz) against itself made unit
    f32 c = (xx + 0.0f) + zz;
    const f32 flat = std::sqrt(c);
    if (flat != 0.0f) {
        const f32 inv = 1.0f / flat;
        const f32 ux = hx * inv, uy = inv * 0.0f, uz = hz * inv;
        c = std::fmaf(hz, uz, std::fmaf(uy, 0.0f, hx * ux));
    }
    return bits(math::acos_poly(c) * kDegrees);
}

// @gow1 00014a6c  the AI's bearing from the foe: degrees off the foe's -row 2, negative on its -row 0 side
u32 ai_self_bearing_from_foe(EnemyAi* a, u8* foe, u32) {
    const Instance* s = self_inst(a);
    const Instance* f = inst_of(foe);
    return bits(signed_angle(f, L(s, 12) - L(f, 12), L(s, 13) - L(f, 13), L(s, 14) - L(f, 14)));
}

// ---------------------------------------------------------------------------------------------------------
// the walk

namespace {
// a table entry (g_ai_functions, 16 bytes): +4 the function, +0xc u16 its kind
u8* ai_function_entry(u32 i) { return reinterpret_cast<u8*>(&game::g_ai_functions) + i * 16; }

// a node's fields: kind 1 (leaf) +0xc the choice; kind 0 (test) +0xc / +0xe the ring index to go on to when
// the test holds / fails, +0x10 the function, +0x12 its argument, +0x13 the comparison, +0x14 the value
u16 h(const u8* n, u32 off) { return *reinterpret_cast<const be<u16>*>(n + off); }
u32 w(const u8* n, u32 off) { return *reinterpret_cast<const be<u32>*>(n + off); }

bool test_holds(u16 kind, u8 op, u32 r, u32 v) {
    if (kind > 2) {
        if (kind != 3 || op > 5) return true;
        const s32 x = s32(r), y = s32(v);
        switch (op) {
        case 0: return x == y;
        case 1: return x != y;
        case 2: return x < y;
        case 3: return x <= y;
        case 4: return x > y;
        default: return x >= y;
        }
    }
    if (kind >= 1) {
        if (op == 0) return r == v;
        if (op == 1) return r != v;
        return true;
    }
    const f32 x = std::bit_cast<f32>(r), y = std::bit_cast<f32>(v);
    switch (op) {
    case 2: return x < y;
    case 3: return x <= y;
    case 4: return x > y;
    case 5: return x >= y;
    default: return true;
    }
}
}  // namespace

// @gow1 00013850  from `node` down to a leaf: a test node asks its function and goes on to the node at the
// ring index it names (counted from the first; the ring's head when it runs out); 0 for an unknown kind
u8* dtree_walk(u8* tree, u8* node, EnemyAi* a, u8* foe) {
    for (;;) {
        const u8 kind = node[8];
        if (kind == 1) return ptr<u8>(w(node, 0xc));
        if (kind != 0) return nullptr;
        const u8* e = ai_function_entry(h(node, 0x10));
        const u16 hb = h(node, 0x12);
        const u32 v = w(node, 0x14);
        auto* fn = ptr<AiCondition>(w(e, 4));
        const u32 r = fn(a, foe, (hb >> 8) & 0xff);
        const u16 fkind = h(e, 0xc);
        const u16 idx = test_holds(fkind, u8(hb), r, v) ? h(node, 0xc) : h(node, 0xe);
        u8* head = tree + 4;
        u8* n = ptr<u8>(w(tree, 4));
        if (n != head && idx != 0) {
            for (u32 k = idx;;) {
                n = ptr<u8>(w(n, 0));
                if (n == head || --k == 0) break;
            }
        }
        node = n;
    }
}

// @gow1 00013b78  the tree's choice for the AI against `foe` (0: an empty tree)
u8* dtree_pick(u8* tree, EnemyAi* a, u8* foe) {
    u8* first = ptr<u8>(w(tree, 4));
    if (first == tree + 4) return nullptr;
    return dtree_walk(tree, first, a, foe);
}

// ---------------------------------------------------------------------------------------------------------
// the picks inside a choice (game::DtScript)

// @gow1 000b7594  a link of the choice (+0x1c ring) at random, each by its weight (+8) out of 100; 0 when
// the weights add up to less than the roll
u8* dt_choice_link(u8* choice) {
    f32 x = engine::rng_next(&engine::g_rng) * 100.0f;
    u8* head = choice + 0x1c;
    for (u8* l = ptr<u8>(w(choice, 0x1c)); l != head; l = ptr<u8>(w(l, 0))) {
        const f32 wt = *reinterpret_cast<be<f32>*>(l + 8);
        if (x <= wt) return l;
        x -= wt;
    }
    return nullptr;
}

namespace {
// a step (DtStep) fits: the distance strictly inside its window (+0xe min, +0x10 max, in hundredths of 16),
// room_a / room_b at least +0x12 / +0x14, and either no pause (+0x18 ms x the difficulty's scale) or the
// tree's pause over; `pause` gets the step's pause (seconds)
bool step_fits(const u8* st, f32 dist, u16 room_a, u16 room_b, const u8* tree, const be<f32>* scale, f32* pause) {
    if ((f32(h(st, 0x10)) / 100.0f) * 16.0f <= dist) return false;
    if ((f32(h(st, 0xe)) / 100.0f) * 16.0f >= dist) return false;
    if (room_a < h(st, 0x12)) return false;
    if (room_b < h(st, 0x14)) return false;
    *pause = (f32(h(st, 0x18)) * 0.001f) * f32(*scale);
    if (!(*pause <= 0.0f) && w(tree, 0xc) != 0) return false;
    return true;
}
}  // namespace

// @gow1 000b7628  a step of the choice (+0x14 ring) at random among those that fit (step_fits), each by its
// weight (+8); the step's pause starts the tree's (+0xc, a video frame: until then no step with a pause
// fits). 0: none.
u8* dt_choice_step(f32 dist, u8* choice, u8* tree, u32, u16 room_a, u16 room_b) {
    be<u32>& until = *reinterpret_cast<be<u32>*>(tree + 0xc);
    if (u32(until) <= u32(render::g_video.frame)) until = 0u;
    const s32 diff = s16(*reinterpret_cast<const be<u16>*>(g_00505050));
    const auto* scale = reinterpret_cast<const be<f32>*>(g_00539c04 + diff * 12 + 8);
    u8* head = choice + 0x14;
    f32 total = 0.0f;
    f32 pause;
    for (u8* s = ptr<u8>(w(choice, 0x14)); s != head; s = ptr<u8>(w(s, 0)))
        if (step_fits(s, dist, room_a, room_b, tree, scale, &pause)) total += f32(*reinterpret_cast<be<f32>*>(s + 8));
    f32 x = total * engine::rng_next(&engine::g_rng);
    for (u8* s = ptr<u8>(w(choice, 0x14)); s != head; s = ptr<u8>(w(s, 0))) {
        if (!step_fits(s, dist, room_a, room_b, tree, scale, &pause)) continue;
        const f32 wt = *reinterpret_cast<be<f32>*>(s + 8);
        if (x < wt) {
            until = u32(render::g_video.frame) + u32(s64(pause / f32(g_0052b750)));
            return s;
        }
        x -= wt;
    }
    return nullptr;
}

}  // namespace gowc::foe
