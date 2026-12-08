// SuperMedo God of War Collection PC - decompiled GOW1: the enemy AI, part 1 (the "Patrol" unit
// 0x39c0c-0x3f400, layout in foe/enemy_ai.h): construction, the creature it makes, its patrol path, its
// target and team, and the small helpers its states use.
//
// The patrol paths ("Site%d") are shared: g_hero_statics keeps up to 32 {uses, PatrolSite*} pairs (+0x280),
// a PatrolSite is made the first time a path is asked for and freed with its last user.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1/foe/actor_util.h"
#include "gow1/foe/enemy_ai.h"
#include "gow1/foe/decision_tree.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/util_rng.h"
#include "gow1/engine/collision.h"
#include "gow1/game/actor.h"
#include "gow1/game/listener.h"
#include "gow1/game/player.h"
#include "gow1/engine/coll_query.h"
#include "gow1/game/combat_ctl.h"
#include "gow1/game/game_object.h"
#include "gow1/game/statics.h"
#include "gow1/game/combat_ctl.h"
#include "gow1/game/creature_group_link.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/rope/creature.h"
#include "gow1/rope/bmi.h"
#include "gow1/vfs/tweak_template.h"
#include "sdk/libc.h"
#include "gow1/game/player_aim_b.h"

extern "C" {
extern gowc::bep<void> g_0053a6b4;                       // the object handle table (level_loader.cpp)
extern gowc::be<gowc::u32> g_player_obj;                 // the player object (player.cpp): +4 its listener
extern gowc::u8 g_0053aaa4[];                            // the player's state (+0x7d: the difficulty)
extern gowc::u8 g_00505050[];                            // the difficulty (globgame_vars.cpp)
extern gowc::u8 g_00539c04[];                            // per difficulty, 12 bytes: +4 the scale of hits
extern gowc::bep<gowc::engine::ObjClass> g_00563984;     // the collision world
extern gowc::be<gowc::f32> g_0052b750;                   // the frame's scaled step (seconds)
extern gowc::bep<gowc::vfs::TweakTemplate> g_00535134;   // the AI1 template (game_templates.cpp)

// not decompiled yet
extern gowc::be<gowc::s32> g_0053b080;                                          // the game flow state (0xb: playing)
}

namespace gowc::game {
void trophy_foe_done(const char* name);   // 0xfe388 trophy_watch.cpp
u8* group_near(engine::Vec4 p);   // 0x2bce8 game_systems.cpp: the creature group at a point
struct HeroStatics;
extern HeroStatics g_hero_statics;   // 0x539c70 hero_viewport.cpp
bool group_link_fits(const GroupLink* l, s32 n);   // 0xd7b1c creature_group_link.cpp
}

namespace gowc::rope {
struct PlayerSoldier;
void* creature_alloc();                                                        // 0x81618
void creature_construct(Creature* s, engine::Obj* owner, vfs::TemplateInstance* t, u8* brain, u32 woken);   // 0x84abc
void* player_soldier_alloc();                                                  // 0x8bd7c
void player_soldier_construct(PlayerSoldier* s, engine::Obj* owner, vfs::TemplateInstance* t, u8* brain,
                              u32 woken);                                      // 0x8bf64
void creature_set_scale(f32 sc, f32 shadow, Creature* s, u32 flags2);          // 0x83ff8
void creature_set_template(Creature* s, vfs::TemplateInstance* t);             // 0x80bb4
void creature_apply_template(Creature* s);                                     // 0x83cc0
void creature_free_308(Creature* s);                                           // 0x80aa4
void creature_kill(Creature* s);                                               // 0x816f8
void creature_set_mode(Creature* s, u8 m);                                     // 0x81754
void creature_drop_spawned(Creature* s);                                       // 0x81270
}

namespace gowc::game {
s32 game_var0();                                  // 0x3999c player.cpp
struct PlayerStatsTweaks;
extern PlayerStatsTweaks g_player_stats_tweaks;   // 0x53a710 effects_misc.cpp
}

namespace gowc::engine {
void actor_set_xform(Actor* a, const Mat4* m);
void actor_set_alpha(Actor* a, f32 alpha);       // 0x607b8 actor.cpp   // 0x60db4 actor.cpp
}

namespace gowc::foe {

using engine::Instance;
using engine::Mat4;
using engine::Vec4;
using engine::vcall;
using rope::Creature;

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

u8* statics() { return reinterpret_cast<u8*>(&game::g_hero_statics); }

// the patrol path cache in g_hero_statics (+0x280 count, +0x284 {uses, site} pairs, +0x384 the frame of the
// last change)
be<s32>& site_count() { return fld<be<s32>>(statics(), 0x280); }
be<s32>* site_entry(s32 i) { return &fld<be<s32>>(statics(), 0x284 + 8 * i); }   // [0] uses, [1] the site
PatrolSite* entry_site(be<s32>* e) { return ptr<PatrolSite>(u32(e[1])); }

// the object handle table: the entry a handle's index names
u8* handle_entry(u32 h) { return ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12); }
// the instance a live handle names (null: stale)
Instance* handle_instance(u32 h) {
    u8* e = handle_entry(h);
    if (u32(fld<be<u32>>(e, 0)) != h) return nullptr;
    return ptr<Instance>(u32(fld<be<u32>>(e, 4)));
}
// the object (an actor) a live handle of kind 0 names
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = handle_entry(h);
    if (u32(fld<be<u32>>(e, 0)) != h) return nullptr;
    return ptr<u8>(u32(fld<be<u32>>(e, 8)));
}

// a node's current matrix: its world matrix (rebuilt when stale) when it follows a joint, else its local one
const Mat4& cur_matrix(engine::Node* n) {
    if (s16(n->joint) == -1) return n->local;
    auto* wn = static_cast<engine::WorldNode*>(n);
    if (u64(wn->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(wn, engine::g_xform_stamp);
    return wn->world;
}

// the first object handle (kind 0) in an instance's +0xf4 list (0: none)
u32 first_handle(u8* inst) {
    u8* list = fld<bep<u8>>(inst, 0xf4).get();
    if (!list) return 0;
    for (u8* n = fld<bep<u8>>(list, 0).get(); n != list; n = fld<bep<u8>>(n, 0).get())
        if (!(u32(fld<be<u32>>(n, 8)) & 0xe0000000u)) return u32(fld<be<u32>>(n, 8));
    return 0;
}

CombatCtl* ctl_of(Creature* c) { return vcall<CombatCtl*>(c, 12); }   // slot 12: the combat controller
u8* group_of(Creature* c) { return vcall<u8*>(c, 15); }              // slot 15: the group link (+0x308)
f32 width_of(Creature* c) { return vcall<f32>(c, 24); }              // slot 24: the width
u8* tdata(Creature* c) { return fld<bep<u8>>(c->tmpl.get(), 8).get(); }   // the soldier template's data

void post(Instance* in, const engine::InstanceEvent& m) {
    engine::message_post(g_006cffd0[0x15].get(), in, &m);
}
engine::InstanceEvent event(u16 type) {
    engine::InstanceEvent m{};
    m.type = type;
    return m;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------
// the 0x90-byte pool of the unit (0x53a004)

bep<mem::Pool> g_ai_pool_90;   // @gow1 0053a004

// @gow1 0003a794
void ai_pool_90_free(void* p) { mem::pool_free(g_ai_pool_90.get(), p); }

// @gow1 0003afc8
void ai_pool_90_destroy() {
    mem::pool_destroy(g_ai_pool_90.get());
    g_ai_pool_90 = nullptr;
}

u8* level_perm_or_innermost_();
// @gow1 0003b004
void ai_pool_90_create() {
    if (g_ai_pool_90) return;
    u8* level = level_perm_or_innermost_();
    g_ai_pool_90 = mem::pool_create(fld<bep<mem::Heap>>(level, 0x74).get(), 0x90, 0x20, 8, 0x10);
}

// @gow1 0003b074  (the size argument is not used)
void* ai_pool_90_alloc() {
    if (!g_ai_pool_90) ai_pool_90_create();
    return mem::pool_alloc(g_ai_pool_90.get());
}

}  // namespace gowc::foe

namespace gowc::game {
u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp
}
gowc::u8* gowc::foe::level_perm_or_innermost_() { return game::level_perm_or_innermost(); }

namespace gowc::foe {

// ---------------------------------------------------------------------------------------------------------
// the patrol path cache

// @gow1 00045c98  the path point nearest p among those at least `width` wide (0xffff: none). A point whose
// box (its width * 16 on each axis) holds p is preferred; once one is found only boxed points can replace it.
// (Quirk kept: before any boxed point is found, a boxed point farther away than the best one still replaces
// it.)
u16 site_nearest(f32 width, PatrolSite* s, Vec4 p) {
    u8* path = s->path.get();
    const u32 n = u16(fld<be<u16>>(fld<bep<u8>>(path, 0x20).get(), 0x2e));
    if (n == 0) return 0xffff;
    f32 best = 1.0e32f;
    s32 found = -1;
    bool boxed = false;
    for (u32 i = 0; i < n; i = u16(i + 1)) {
        Vec4 v;
        engine::waypoint_point(&v, s->path.get(), u16(i));
        u8* pp = s->path.get();
        const f32 w = fld<be<f32>>(ptr<u8>(u32(fld<be<u32>>(pp, 0x30)) + u32(s32(s->width_field)) +
                                           i * u32(fld<be<u32>>(fld<bep<u8>>(pp, 0x20).get(), 0x4c))), 0);
        if (w < width) continue;
        const f32 dy = v.y - p.y, dx = v.x - p.x, dz = v.z - p.z;
        const f32 half = w * 16.0f;
        const f32 d = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
        const bool in_box = half > std::fabs(dx) && half > std::fabs(dy) && half > std::fabs(dz);
        if (d < best && !boxed) {
            best = d;
            found = s32(i);
            if (in_box) boxed = true;
        } else if (in_box && (d < best || !boxed)) {
            best = d;
            found = s32(i);
        }
    }
    return u16(found);
}

// @gow1 0003a5b4  one more user of `s` (a new entry when it is not cached)
void site_use(PatrolSite* s) {
    const s32 n = site_count();
    for (s32 i = 0; i < n; i++) {
        be<s32>* e = site_entry(i);
        if (entry_site(e) == s) {
            e[0] = s32(e[0]) + 1;
            return;
        }
    }
    be<s32>* e = site_entry(n);
    e[1] = s32(addr_of(s));
    e[0] = 1;
    site_count() = n + 1;
    fld<be<s32>>(statics(), 0x384) = render::g_video._00;
}

// @gow1 0003a650  the cached site of a path object (null: none)
PatrolSite* site_find(u8* path) {
    const s32 n = site_count();
    for (s32 i = 0; i < n; i++) {
        PatrolSite* s = entry_site(site_entry(i));
        if (s->path.get() == path) return s;
    }
    return nullptr;
}

// @gow1 0003ab94  one user less: the last one takes the entry out and frees the site
void site_release(PatrolSite* s) {
    const s32 n = site_count();
    if (n <= 0) return;
    s32 i = 0;
    while (entry_site(site_entry(i)) != s) {
        if (++i == n) return;
    }
    be<s32>* e = site_entry(i);
    const s32 uses = s32(e[0]) - 1;
    e[0] = uses;
    if (uses < 1) {
        std::memmove(e, e + 2, u32(n - i) * 8);
        site_count() = n - 1;
        fld<be<s32>>(statics(), 0x384) = render::g_video._00;
        if (s) {
            patrol_site_destruct(s);
            mem::free_checked(s);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// construction

extern const engine::ListenerFn k_enemy_ai_vt[];         // 0x4d13b0
void enemy_ai_drop_pick(EnemyAi* a);                        // 0x3a430 (below)
extern const engine::ListenerFn k_enemy_ai_brain_vt[];   // 0x4d13dc

// @gow1 0003bbc4 @gow1 0003bdd8  (C1 / C2) the listener base first, then the AI's tables; joins the AI list
// (g_hero_statics +0x38c)
void enemy_ai_construct(EnemyAi* a) {
    a->vt = engine::k_listener_base_vt;
    a->vt = k_enemy_ai_vt;
    a->brain_vt = k_enemy_ai_brain_vt;
    a->_0c = 0.0f;
    a->_18 = 0.0f;
    a->_10 = 0.0f;
    a->_14 = 0.0f;
    a->flags = 0;
    a->creature = nullptr;
    a->_81 = 1;
    a->_4c = 1.0f;
    a->mode = 4;
    a->_40 = 2;
    a->_5c = 0.0f;
    a->_48 = 1.0e30f;
    a->_7f = 0;
    a->_82 = 0;
    a->dt_choice = nullptr;
    a->_1c = 0;
    a->tweaks = nullptr;
    a->dtree = nullptr;
    a->_38 = nullptr;
    a->_68 = 0;
    a->_6a = 0;
    a->_6c = 0;
    a->_74 = 0;
    a->_72 = 0;
    a->grid_cell = 0xff;
    a->_3c = -1;
    a->slot = 0xff;
    a->_83 = 0;
    a->_80 = 0;
    a->site = nullptr;
    a->target = 0;
    const u8 r = u8(engine::rng_below(&engine::g_rng, 10));
    a->team = 0;
    a->_70 = 0;
    a->_7e = r;
    auto* node = static_cast<game::ListHead*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    auto* head = reinterpret_cast<game::ListHead*>(statics() + 0x38c);
    fld<be<u32>>(node, 4) = 0;
    fld<be<u32>>(node, 8) = addr_of(a);
    game::ListHead* last = head->prev.get();
    node->next = head;
    head->prev = node;
    node->prev = last;
    last->next = node;
}

// ---------------------------------------------------------------------------------------------------------
// small helpers

// @gow1 00039dc8  the group the creature belongs to (0: none)
u8* enemy_ai_group(EnemyAi* a) {
    if (Creature* c = a->creature.get()) {
        if (u8* g = group_of(c)) return fld<bep<u8>>(g, 0xc).get();
    }
    return nullptr;
}

// @gow1 0003a854  stops the creature's move unless it is the stand move (the template's +0x270)
void enemy_ai_stop_move(EnemyAi* a) {
    Creature* c = a->creature.get();
    CombatCtl* ctl = ctl_of(c);
    if (ctl && ctl->playing && u32(s32(ctl->move_id)) != u32(u16(fld<be<u16>>(tdata(c), 0x270))))
        game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(ctl));
}

// @gow1 0003a8dc  plays the World Idle Move (unless it already plays)
void enemy_ai_world_idle(EnemyAi* a) {
    const s16 move = a->tweaks->world_idle_move;
    if (move == -1) return;
    CombatCtl* ctl = ctl_of(a->creature.get());
    if (!ctl->playing) {
        game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(ctl), s16(move));
        combat_play_queued(ctl);
        return;
    }
    if (s32(ctl->move_id) != s32(move)) {
        game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(ctl));
        game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(ctl), s16(move));
        combat_play_queued(ctl);
    }
}

// @gow1 0003a9b8  the creature's instance gets message 0x411
void enemy_ai_post_411(EnemyAi* a) { post(a->creature->instance.get(), event(0x411)); }

// @gow1 0003aa0c  modes 3 / 4: the Family Distract Time runs out -> message 0x3f4 (the target), unless the
// playing move holds it (move flags 0x60: one more frame)
void enemy_ai_distract_tick(EnemyAi* a) {
    const s16 mode = a->tweaks->ai_mode;
    if (mode != 3 && mode != 4) return;
    const f32 t = a->_5c;
    if (!(t > 0.0f)) return;
    const f32 left = t - f32(g_0052b750);
    a->_5c = left;
    if (!(left <= 0.0f)) return;
    CombatCtl* ctl = ctl_of(a->creature.get());
    if (ctl->playing && (u16(fld<be<u16>>(ctl->move.get(), 0xe)) & 0x60)) {
        a->_5c = f32(g_0052b750);
        return;
    }
    engine::InstanceEvent e = event(0x3f4);
    e.a = a->target;
    post(a->creature->instance.get(), e);
}

// @gow1 0003ab28  the creature drops what it spawned (keep: takes it over); without keep the soldier
// template's use ends too
void enemy_ai_release(EnemyAi* a, u32 keep) {
    if (Creature* c = a->creature.get()) rope::creature_release_spawned(c, keep);
    if (keep == 0) game::trophy_foe_done(reinterpret_cast<const char*>(fld<bep<u8>>(a->tweaks->soldier.get(), 8).get()));
}

// @gow1 0003ada8  the creature joins group g (if it has a group link)
void enemy_ai_set_group(EnemyAi* a, u8* g) {
    if (u8* l = group_of(a->creature.get())) game::group_link_set(reinterpret_cast<game::GroupLink*>(l), g);
}

// @gow1 0003ae14
void enemy_ai_reroll(EnemyAi* a) { a->_7e = u8(engine::rng_below(&engine::g_rng, 0x14)); }

// @gow1 0003ae50  wander: a random point of the path
void enemy_ai_wander(EnemyAi* a) {
    a->mode = 2;
    const u16 n = fld<be<u16>>(fld<bep<u8>>(a->site->path.get(), 0x20).get(), 0x2e);
    a->_68 = u16(engine::rng_below(&engine::g_rng, n));
}

// @gow1 0003b0e4  a hit move (stop: the playing one first); the AI then waits for it (mode bit 0x400)
void enemy_ai_hit_move(EnemyAi* a, s32 move, s32 stop) {
    CombatCtl* ctl = ctl_of(a->creature.get());
    if (stop) game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(ctl));
    game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(ctl), s16(move));
    a->_7f = 0;
    a->mode = u16(a->mode) | 0x400;
    a->_3c = move;
}

// @gow1 0003b198  damage straight to the creature's combat controller
void enemy_ai_take_damage(EnemyAi* a, s32 amount) {
    CombatCtl* ctl = ctl_of(a->creature.get());
    combat_hit(ctl, f32(amount), -1, -1, -1, Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 0, 7);
}

// @gow1 0003b2cc
void enemy_ai_family_timer(EnemyAi* a) { a->_5c = a->tweaks->family_distract_time; }

// @gow1 0003b37c  (a collision query's report: the hit actor's instance gets message 1000 from the AI
// the query was made for)
s32 enemy_ai_report_1000() {
    auto* a = ptr<EnemyAi>(u32(fld<be<u32>>(&engine::g_coll_query, 0x20)));
    engine::InstanceEvent m = event(0x3e8);
    m.a = u16(a->_70);
    m.b = fld<be<u32>>(a->site->path.get(), 0x24);
    m.c = 0;
    m.d = a->target;
    engine::message_post(g_006cffd0[0x15].get(), ptr<Instance>(u32(fld<be<u32>>(&engine::g_coll_hit, 0x24))), &m);
    return 0;
}

// @gow1 0003b3f4  the creature dies: its spawned object becomes it (killed), or the instance is told 0x407
void enemy_ai_die(EnemyAi* a) {
    Creature* c = a->creature.get();
    engine::Node* sp = rope::creature_spawn_object(c);
    foe::actor_sleep_tree(reinterpret_cast<engine::Actor*>(c));
    a->_3c = 0;
    if (sp) {
        foe::actor_ctl_clear_400(reinterpret_cast<engine::Actor*>(c));
        rope::creature_kill(c);
        return;
    }
    post(c->instance.get(), event(0x407));
}

// @gow1 0003b4c0  the creature is gone (mode 0x200): its grid helper (Has Grid) goes, then the +0x308 link
void enemy_ai_gone(EnemyAi* a) {
    a->mode = 0x200;
    if (u32(a->tweaks->flags) & 0x400) {
        u8* l = group_of(a->creature.get());
        if (u8* w = fld<bep<u8>>(l, 8).get()) vcall<void>(w, 1);
    }
    rope::creature_free_308(a->creature.get());
    game::trophy_foe_done(reinterpret_cast<const char*>(fld<bep<u8>>(a->tweaks->soldier.get(), 8).get()));
}

// @gow1 0003b5b8  back to the path point it left (mode bit 8)
void enemy_ai_resume(EnemyAi* a) {
    a->creature->flags = u32(a->creature->flags) & ~1u;
    a->_68 = u16(a->_70);
    a->mode = u16(a->mode) | 8;
}

// @gow1 0003b5e0  the creature stops and plays its stand move
void enemy_ai_stand(EnemyAi* a) {
    Creature* c = a->creature.get();
    CombatCtl* ctl = ctl_of(c);
    const u16 stand = fld<be<u16>>(tdata(c), 0x270);
    foe::actor_ctl_clear_400(reinterpret_cast<engine::Actor*>(c));
    a->_3c = 0;
    if (ctl->playing) {
        if (u32(s32(ctl->move_id)) != u32(stand)) {
            game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(ctl));
            game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(ctl), s16(stand));
            combat_play_queued(ctl);
        }
        return;
    }
    game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(ctl), s16(stand));
}

// @gow1 0003bb54  heads for the path point nearest p
void enemy_ai_head_to(EnemyAi* a, Vec4 p) {
    a->_70 = site_nearest(0.0f, a->site.get(), p);
}

// @gow1 0003c6f0  message 0x40e: back to where it was placed (its basis), the move stopped
void enemy_ai_snap_home(EnemyAi* a) {
    Creature* c = a->creature.get();
    Mat4 m;
    std::memcpy(&m, c->basis, sizeof m);
    Instance* in = c->instance.get();
    enemy_ai_stop_move(a);
    std::memcpy(&in->local, &m, sizeof m);
    engine::node_touch(in);
    engine::actor_set_xform(c, &m);
}

// ---------------------------------------------------------------------------------------------------------
// the patrol path

// @gow1 0003d950  the "Site%d" path: shared (cached) or made (its centre and radius from its points), then the
// point nearest the creature
void enemy_ai_set_site(EnemyAi* a, s32 site) {
    char name[16];
    std::sprintf(name, "Site%d", site);
    u8* path = static_cast<u8*>(engine::waypoint_find(name));
    if (a->site) site_release(a->site.get());
    a->site_num = s16(site);
    a->site = site_find(path);
    if (!a->site) {
        auto* s = static_cast<PatrolSite*>(mem::alloc(sizeof(PatrolSite)));
        a->site = s;
        if (s) {
            s->path = path;
            s->radius = 0.0f;
            // the per-point "Radius" field of the path's records
            u8* hdr = fld<bep<u8>>(path, 0x20).get();
            const s32 nf = fld<be<s32>>(hdr, 0x40);
            s32 field = -1;
            u8* f = fld<bep<u8>>(path, 0x34).get();
            for (s32 i = 0; i < nf; i++, f += 0x4c) {
                if (sdk::stricmp("Radius", reinterpret_cast<const char*>(f)) == 0) {
                    field = fld<be<s32>>(f, 0x3c);
                    break;
                }
            }
            s->width_field = field;
            // the centre of the points' box
            f32 cx = 0.0f, cy = 0.0f, cz = 0.0f;
            u8* p = s->path.get();
            const u32 np = u16(fld<be<u16>>(fld<bep<u8>>(p, 0x20).get(), 0x2e));
            if (s32(np) > 0) {
                f32 x0 = 1.0e30f, y0 = 1.0e30f, z0 = 1.0e30f;
                f32 x1 = -1.0e30f, y1 = -1.0e30f, z1 = -1.0e30f;
                for (u32 i = 0; s32(i) < s32(u16(fld<be<u16>>(fld<bep<u8>>(s->path.get(), 0x20).get(), 0x2e))); i++) {
                    Vec4 v;
                    engine::waypoint_point(&v, s->path.get(), u16(i));
                    if (x0 > v.x) x0 = v.x;
                    if (x1 < v.x) x1 = v.x;
                    if (y0 > v.y) y0 = v.y;
                    if (y1 < v.y) y1 = v.y;
                    if (z0 > v.z) z0 = v.z;
                    if (z1 < v.z) z1 = v.z;
                }
                cx = std::fmaf(x1 - x0, 0.5f, x0);
                cy = std::fmaf(y1 - y0, 0.5f, y0);
                cz = std::fmaf(z1 - z0, 0.5f, z0);
            }
            // the point farthest from it
            u32 far = 0;
            for (u32 i = 0; s32(i) < s32(u16(fld<be<u16>>(fld<bep<u8>>(s->path.get(), 0x20).get(), 0x2e))); i++) {
                Vec4 v;
                engine::waypoint_point(&v, s->path.get(), u16(i));
                const f32 dy = v.y - cy, dx = v.x - cx, dz = v.z - cz;
                const f32 d = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
                if (f32(s->radius) < d) {
                    far = i;
                    s->radius = d;
                }
            }
            s->center[0] = cx;
            s->center[1] = cy;
            s->center[2] = cz;
            // the radius: that distance plus the point's own width (16 units per width step)
            u8* pp = s->path.get();
            u8* rec = ptr<u8>(u32(fld<be<u32>>(pp, 0x30)) + u32(s32(s->width_field)) +
                              far * u32(fld<be<u32>>(fld<bep<u8>>(pp, 0x20).get(), 0x4c)));
            s->radius = std::fmaf(f32(fld<be<f32>>(rec, 0)), 16.0f, std::sqrt(f32(s->radius)));
        }
    }
    site_use(a->site.get());
    Creature* c = a->creature.get();
    const Mat4& m = cur_matrix(c->instance.get());
    const Vec4 pos{m.m[12], m.m[13], m.m[14], m.m[15]};
    a->_6c = site_nearest(width_of(c), a->site.get(), pos);
}

// ---------------------------------------------------------------------------------------------------------
// team and target

// @gow1 0003edfc  the instance's team bit (1: GoodGuy, else 2) and the foes' bit; the template's abilities,
// the soldier template, the health and the decision tree applied to the creature
void enemy_ai_set_team(EnemyAi* a) {
    Ai1Tweaks* t = a->tweaks.get();
    Creature* c = a->creature.get();
    Instance* in = c->instance.get();
    be<u32>& tf = fld<be<u32>>(in, 0xec);
    if (u32(t->flags) & 1) {
        if (!(u32(tf) & 1)) {
            a->team = 2;
            tf = u32(tf) & ~3u;
            tf = 1u | (u32(tf));
            enemy_ai_set_target(a, 0);
        }
    } else if (!(u32(tf) & 2)) {
        a->team = 1;
        tf = u32(tf) & ~3u;
        tf = 2u | (u32(tf));
        enemy_ai_set_target(a, 0);
    }
    c->flags2 = t->abilities;
    rope::creature_set_template(c, t->soldier.get());
    if (u32(t->abilities) & 8) c->state = (u32(c->state) & 0xfffff800u) | 0x1000040u;
    f32 hp = f32(s32(t->max_hit_points));
    if (hp <= f32(s32(t->hit_points))) hp = f32(s32(t->hit_points));
    if (f32(c->_168) != hp) c->_168 = hp;
    a->dtree = t->dtree;
    rope::creature_apply_template(c);
}

// @gow1 0003ef60  makes the creature for AI1 entry ai1_ref on the HFSM's owner (at its position), puts it on
// path `site` (-1: none), scales it (ScaleCenter +- ScaleRange / 2, percent) and applies the template
void enemy_ai_init(EnemyAi* a, engine::Obj* owner, s32 site, s32 ai1_ref, s16 stance_a0) {
    Instance* home = owner->owner.get();
    const Mat4& hm = cur_matrix(home);
    const Vec4 pos{hm.m[12], hm.m[13], hm.m[14], hm.m[15]};
    auto* t = reinterpret_cast<Ai1Tweaks*>(vfs::template_instance(g_00535134.get(), u16(ai1_ref), true));
    a->tweaks = t;
    if (std::getenv("GOWC_HITLOG"))   // TEMP s71: which AI1 entry a creature gets and its listener id
        std::fprintf(stderr, "s71ai ref %d id %d level %d pos %.1f %.1f %.1f\n", ai1_ref, s32(s16(t->id)), s32(s16(t->level)),
                     f32(pos.x), f32(pos.y), f32(pos.z));
    a->projectile_block = t->projectile_block;
    a->block = t->block;
    vfs::TemplateInstance* sold = t->soldier.get();
    const s16 kind = fld<be<s16>>(fld<bep<u8>>(sold, 8).get(), 0x80);
    Creature* c = nullptr;
    if (kind == 1) {
        u8* brain = game::ai_brain_alloc(0x30);
        game::ai_brain_construct(brain);
        auto* b = static_cast<rope::Bmi*>(rope::bmi_alloc());
        rope::bmi_construct(b, owner, sold, brain);
        c = b;
    } else if (kind == 2) {
        u8* brain = game::ai_brain_alloc(0x30);
        game::ai_brain_construct(brain);
        auto* p = static_cast<rope::PlayerSoldier*>(rope::player_soldier_alloc());
        // (the PS3 passes whatever r7 held as `woken`)
        rope::player_soldier_construct(p, owner, sold, brain, 0);
        c = reinterpret_cast<Creature*>(p);
    } else if (kind == 0) {
        u8* brain = game::ai_brain_alloc(0x30);
        game::ai_brain_construct(brain);
        c = static_cast<Creature*>(rope::creature_alloc());
        rope::creature_construct(c, owner, sold, brain, 0);
    }
    const u32 underwater = u32(a->tweaks->flags) & 0x10;
    fld<bep<void>>(ctl_of(c), 0x38) = &a->brain_vt;
    a->creature = c;
    c->listener = a;
    if (site == -1) {
        a->_6c = u16(site);
    } else {
        enemy_ai_set_site(a, site);
        enemy_ai_reroll(a);
        Creature* cc = a->creature.get();
        PatrolSite* s = a->site.get();
        a->_6c = site_nearest(width_of(cc), s, pos);
    }
    Ai1Tweaks* tw = a->tweaks.get();
    const f32 center = f32(tw->scale_center) / 100.0f;
    const f32 range = f32(tw->scale_range) / 100.0f;
    const f32 r = engine::rng_next(&engine::g_rng);
    rope::creature_set_scale(std::fmaf(range, 0.5f - r, center), 4.0f, c, 0);
    f32 hp = f32(s32(a->tweaks->max_hit_points));
    const f32 hp0 = f32(s32(a->tweaks->hit_points));
    if (!(hp > hp0)) hp = hp0;
    c->_168 = hp;
    vcall<void>(c, 3, underwater ? 2u : 1u);   // slot 3: reset
    engine::actor_set_164(c, f32(s32(a->tweaks->hit_points)));
    fld<be<u16>>(vcall<u8*>(c, 11), 0xa0) = u16(stance_a0);   // slot 11: the stance
    fld<be<u32>>(c, 0x244) = 0xa00000;
    fld<be<s32>>(home, 0xf8) = 0;
    if (u32(a->tweaks->flags) & 0x100) {
        u8* l = group_of(c);
        l[0x1a] = l[0x1a] | 4;
    }
    enemy_ai_set_team(a);
    if (u32(a->tweaks->flags) & 0x40) a->flags = u32(a->flags) | 4;
}

// @gow1 0003e7c8  the AI fights what handle h names (0: nothing). With "Has Second Radius" in a hunting mode
// (0, 3, 4) it books a place in the target's group link (+0x10 the booked size) when the target is within
// 1.1 x the second fight radius; the creature's combat controller gets the handle too (+0x80), message 0x3ed
// (d: the target's first object handle) goes to the creature's instance, and it joins the target's group (or
// its own / the one where it stands, which the target then takes over).
void enemy_ai_set_target(EnemyAi* a, u32 h) {
    if (s16(a->tweaks->ai_mode) == kAiModeNone) return;
    Creature* c = a->creature.get();
    u8* tobj = handle_obj(h);
    u8* link = group_of(c);
    if (!link) return;
    auto hunting = [a] {
        const s16 m = s16(a->tweaks->ai_mode);
        return m == kAiModeHunt || m == kAiMode3 || m == kAiMode4;
    };
    auto set_handle = [a, c, h] {
        a->target = h;
        fld<be<u32>>(ctl_of(c), 0x80) = h;
    };
    auto own_size = [c] { return u16(fld<be<u16>>(fld<bep<u8>>(fld<bep<u8>>(c, 0x2fc).get(), 8).get(), 0x244)); };
    const u32 old = u32(a->target);
    if (old == h) {
        set_handle();
        if (!tobj) goto none;
    } else {
        if (s16(a->tweaks->ai_mode) != kAiModeIdle) a->dtree = a->tweaks->dtree;
        if (u8* oobj = handle_obj(old)) {
            if (u8* ol = group_of(reinterpret_cast<Creature*>(oobj))) {
                if ((u32(a->tweaks->flags) & 0x100) && !(link[0x1a] & 4) && hunting()) {
                    be<u16>& booked = fld<be<u16>>(ol, 0x10);
                    const u16 n = own_size();
                    booked = u16(booked) < n ? u16(0) : u16(u16(booked) - n);
                    link[0x1a] = link[0x1a] | 4;
                }
                enemy_ai_drop_pick(a);
            }
        }
        if (!tobj) {
            set_handle();
        none:
            a->mode = u16(u16(a->mode) & ~0x1fu);
            enemy_ai_set_group(a, nullptr);
            fld<be<u32>>(a->creature.get(), 0x2c0) = u32(fld<be<u32>>(a->creature.get(), 0x2c0)) & ~1u;
            return;
        }
        if (hunting()) {
            u8* tl = group_of(reinterpret_cast<Creature*>(tobj));
            // the target instance's first object handle (its +0xf4 list)
            u32 first = 0;
            u8* tin = fld<bep<u8>>(tobj, 4).get();
            if (u8* list = fld<bep<u8>>(tin, 0xf4).get()) {
                for (u8* n = fld<bep<u8>>(list, 0).get(); n != list; n = fld<bep<u8>>(n, 0).get()) {
                    if (!(u32(fld<be<u32>>(n, 8)) & 0xe0000000u)) {
                        first = u32(fld<be<u32>>(n, 8));
                        break;
                    }
                }
            }
            u8* in = reinterpret_cast<u8*>(c->instance.get());
            const f32 dy = f32(fld<be<f32>>(tin, 0x54)) - f32(fld<be<f32>>(in, 0x54));
            const f32 dx = f32(fld<be<f32>>(tin, 0x50)) - f32(fld<be<f32>>(in, 0x50));
            const f32 dz = f32(fld<be<f32>>(tin, 0x58)) - f32(fld<be<f32>>(in, 0x58));
            const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            engine::InstanceEvent m = event(0x3ed);
            m.d = first;
            post(c->instance.get(), m);
            if (u32(a->tweaks->flags) & 0x100) {
                const f32 r = f32(u16(a->tweaks->second_fight_radius)) * 16.0f * 1.1f;
                if (r > dist && game::group_link_fits(reinterpret_cast<game::GroupLink*>(tl), own_size())) {
                    link[0x1a] = u8(link[0x1a] & ~7u);
                    fld<be<u16>>(tl, 0x10) = u16(u16(fld<be<u16>>(tl, 0x10)) + own_size());
                } else {
                    a->grid_cell = 0xff;
                    link[0x1a] = link[0x1a] | 4;
                }
            }
        }
        set_handle();
    }
    ctl_of(c);   // (asked again, not used)
    {
        u8* tl = group_of(reinterpret_cast<Creature*>(tobj));
        a->mode = 0x10;
        u8* g = fld<bep<u8>>(tl, 0xc).get();
        if (!g) {
            g = enemy_ai_group(a);
            if (!g) {
                const Mat4& mm = cur_matrix(a->creature->instance.get());
                g = game::group_near(Vec4{mm.m[12], mm.m[13], mm.m[14], mm.m[15]});
            }
            game::group_link_set(reinterpret_cast<game::GroupLink*>(tl), g);
        }
        enemy_ai_set_group(a, g);
    }
}

// ---------------------------------------------------------------------------------------------------------
// patrols and contact

// @gow1 0003d1bc  the goal: `dir` turned about y by a random angle within +-5 degrees (the first argument is
// not used; the rotation is done on the basis up x dir, dir x that, dir)
void enemy_ai_goal_near(f32, EnemyAi* a, Vec4 dir) {
    const f32 dx = dir.x, dy = dir.y, dz = dir.z, dw = dir.w;
    const f32 ang = engine::rng_next(&engine::g_rng) - 0.5f;
    Mat4 m{};
    // row 0: (0,1,0) x dir, or (1,0,0) x dir when dir is nearly vertical
    f32 r0x = dz - dy * 0.0f, r0y = dx * 0.0f - dz * 0.0f, r0z = dy * 0.0f - dx;
    if (std::fmaf(r0z, r0z, std::fmaf(r0x, r0x, r0y * r0y)) < 0.5f) {
        r0x = dz * 0.0f - dy * 0.0f;
        r0z = dy - dx * 0.0f;
        r0y = dx * 0.0f - dz;
    }
    m.m[0] = r0x, m.m[1] = r0y, m.m[2] = r0z, m.m[3] = 0.0f;
    m.m[4] = std::fmaf(r0z, dy, -(r0y * dz));
    m.m[5] = std::fmaf(dz, r0x, -(r0z * dx));
    m.m[6] = std::fmaf(r0y, dx, -(dy * r0x));
    m.m[7] = 0.0f;
    m.m[8] = dx, m.m[9] = dy, m.m[10] = dz, m.m[11] = dw;
    engine::mat_rotate_y(&m, ang * 0.174533f);
    a->goal[0] = f32(m.m[8]);
    a->goal[2] = f32(m.m[10]);
    a->goal[1] = f32(m.m[9]);
}

// @gow1 000405f0  a random goal offset `radius` long: any direction for a flyer (creature +0x160 bit 0x40),
// in the plane of the instance's x and y rows for swimmers / climbers (0x20 / 0x10), else in its x-z plane
void enemy_ai_goal_random(f32 radius, EnemyAi* a) {
    Creature* c = a->creature.get();
    const Mat4& m = cur_matrix(c->instance.get());
    const f32 m0 = m.m[0], m1 = m.m[1], m2 = m.m[2], m4 = m.m[4], m5 = m.m[5], m6 = m.m[6];
    const f32 m8 = m.m[8], m9 = m.m[9], m10 = m.m[10];
    const f32 r1 = engine::rng_next(&engine::g_rng);
    const f32 r2 = engine::rng_next(&engine::g_rng);
    const f32 r3 = engine::rng_next(&engine::g_rng);
    const u32 fl = fld<be<u32>>(c, 0x160);
    const f32 a3 = (r3 + r3) - 1.0f, a1 = (r1 + r1) - 1.0f, a2 = (r2 + r2) - 1.0f;
    f32 gx, gy, gz;
    if (fl & 0x40) {
        f32 x = a1, y = a2, z = a3;
        const f32 len = std::sqrt(z * z + (x * x + y * y));
        if (len != 0.0f) {
            const f32 r = 1.0f / len;
            z = z * r, x = x * r, y = y * r;
        }
        gx = radius * x, gz = radius * z, gy = radius * y;
    } else if (!(fl & 0x20) && !(fl & 0x10)) {
        f32 y = std::fmaf(a1, m1, a3 * m9), x = std::fmaf(a1, m0, a3 * m8), z = std::fmaf(a1, m2, a3 * m10);
        const f32 len = std::sqrt(z * z + (x * x + y * y));
        if (len != 0.0f) {
            const f32 r = 1.0f / len;
            z = z * r, x = x * r, y = y * r;
        }
        gx = radius * x, gz = radius * z, gy = radius * y;
    } else {
        const f32 y = std::fmaf(a1, m1, a2 * m5), x = std::fmaf(a1, m0, a2 * m4), z = std::fmaf(a1, m2, a2 * m6);
        const f32 len = std::sqrt(z * z + (x * x + y * y));
        if (len == 0.0f) {
            gx = radius * x, gz = radius * z, gy = radius * y;
        } else {
            const f32 r = 1.0f / len;
            gz = radius * (z * r), gx = radius * (x * r), gy = radius * (y * r);
        }
    }
    a->goal[2] = gz;
    a->goal[0] = gx;
    a->goal[1] = gy;
}

// @gow1 00040b88  heads for path point `point` (its width x16 as the radius): from point `next` along the
// segment's direction (0x3d1bc), or at random around it (0x405f0) when `next` is off the path; a point off
// the path clears the goal. The last distance (_48) is reset.
void enemy_ai_go_point(EnemyAi* a, u16 point, u16 next) {
    PatrolSite* s = a->site.get();
    u8* path = s->path.get();
    u8* hdr = fld<bep<u8>>(path, 0x20).get();
    const s32 n = u16(fld<be<u16>>(hdr, 0x2e));
    auto width = [&](u32 i) {
        return f32(*ptr<be<f32>>(u32(fld<be<u32>>(path, 0x30)) + u32(s32(s->width_field)) +
                                 i * u32(fld<be<u32>>(hdr, 0x4c))));
    };
    if (s32(next) < n) {
        if (s32(point) < n) {
            const f32 w = width(point);
            Vec4 pn, pp;
            engine::waypoint_point(&pn, path, next);
            engine::waypoint_point(&pp, a->site->path.get(), point);
            f32 dy = f32(pn.y) - f32(pp.y), dx = f32(pn.x) - f32(pp.x), dz = f32(pn.z) - f32(pp.z);
            const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            if (len != 0.0f) {
                const f32 r = 1.0f / len;
                dz = dz * r, dx = dx * r, dy = dy * r;
            }
            enemy_ai_goal_near(w * 16.0f, a, Vec4{dx, dy, dz, f32(pn.w) - f32(pp.w)});
            a->_6a = point;
            a->_48 = 1.0e30f;
            return;
        }
    } else if (s32(point) < n) {
        enemy_ai_goal_random(width(point) * 16.0f, a);
        a->_6a = point;
        a->_48 = 1.0e30f;
        return;
    }
    a->_48 = 1.0e30f;
    a->goal[2] = 0.0f;
    a->goal[0] = 0.0f;
    a->goal[1] = 0.0f;
    a->_6a = point;
}

// @gow1 0003f62c  culling: past the AI1 cull radius (x16) from the hero an enemy with a class 15 child (and
// not _40 1) fades out, its creature's slot 17 core runs once and the instance is told 0x3f7 (_40 2: not
// told); 1 skips the think. Closer in, it fades in over 160 units and, if culled, is woken again.
s32 enemy_ai_cull(EnemyAi* a) {
    Creature* c = a->creature.get();
    u8* in = reinterpret_cast<u8*>(c->instance.get());
    if (!u32(fld<be<u32>>(in, 0xb8 + 4 * engine::child_slot(15))) || s32(a->_40) == 1) return 0;
    const Mat4& hm = cur_matrix(fld<bep<engine::Node>>(fld<bep<u8>>(ptr<u8>(u32(g_player_obj)), 4).get(), 4).get());
    const f32 dy = f32(hm.m[13]) - f32(fld<be<f32>>(in, 0x54));
    const f32 dx = f32(hm.m[12]) - f32(fld<be<f32>>(in, 0x50));
    const f32 dz = f32(hm.m[14]) - f32(fld<be<f32>>(in, 0x58));
    const f32 cull = f32(a->tweaks->cull_radius) * 16.0f;
    const f32 dist = std::sqrt(dz * dz + dx * dx + dy * dy);
    if (cull <= dist) {
        engine::actor_set_alpha(c, 0.0f);
        s32 v;
        if (!a->_81) {
            foe::actor_sleep_tree(reinterpret_cast<engine::Actor*>(c));
            if (s32(a->_40) == 2) {
                a->_81 = 0;
                v = 2;
            } else {
                post(c->instance.get(), event(0x3f7));
                v = a->_40;
                a->_81 = 1;
            }
        } else {
            v = a->_40;
        }
        return v != 2;
    }
    f32 alpha = 0.0f;
    const f32 t = (cull - dist) / 160.0f;
    if (0.0f < t) {
        alpha = t;
        if (1.0f <= t) alpha = 1.0f;
    }
    engine::actor_set_alpha(c, alpha);
    if (a->_81) {
        a->_81 = 0;
        if (!a->_82) engine::actor_wake(c);
    }
    return 0;
}

// @gow1 00040d90  the path walk off (mode 0x40 cleared); with `resume` and a patrol path it goes on instead
// from the path point nearest the creature
void enemy_ai_patrol_off(EnemyAi* a, u32 resume) {
    if (resume) {
        if (PatrolSite* s = a->site.get()) {
            Creature* c = a->creature.get();
            a->mode = u16(u16(a->mode) | 0x40);
            const Vec4 p = fld<Vec4>(c->instance.get(), 0x50);
            enemy_ai_go_point(a, site_nearest(width_of(c), s, p), 0xffff);
            return;
        }
    }
    a->mode = u16(u16(a->mode) & ~0x40u);
}

// @gow1 0004090c  the "Patrol<num>" path (num -1: the one it has): mode 0x20 (0x40 kept, the rest cleared),
// the path point nearest the creature (_68), the patrol radius from that point's "Radius" field (x16), and
// the site path point nearest it (_6c). (Quirk kept: without a "Radius" field the offset is -1.)
void enemy_ai_patrol_from(EnemyAi* a, s16 num) {
    a->mode = u16((u16(a->mode) & 0x40) | 0x20);
    if (num != -1) {
        a->patrol_num = num;
        char name[40];
        std::snprintf(name, sizeof(name), "Patrol%d", s32(num));
        a->_1c = addr_of(static_cast<u8*>(engine::waypoint_find(name)));
    }
    u8* path = ptr<u8>(u32(a->_1c));
    Creature* c = a->creature.get();
    u8* in = reinterpret_cast<u8*>(c->instance.get());
    const f32 x = fld<be<f32>>(in, 0x50), y = fld<be<f32>>(in, 0x54), z = fld<be<f32>>(in, 0x58);
    u8* hdr = fld<bep<u8>>(path, 0x20).get();
    const s32 n = s32(u32(fld<be<u32>>(hdr, 0x2c)));
    a->_68 = 0xffff;
    f32 best = 1.0e32f;
    for (s32 i = 0; i < n; ++i) {
        const be<f32>* q = ptr<be<f32>>(u32(fld<be<u32>>(path, 0x24)) + u32(i) * 0x18);
        const f32 dy = y - f32(q[1]), dx = x - f32(q[0]), dz = z - f32(q[2]);
        const f32 d = dz * dz + dx * dx + dy * dy;
        if (d < best) {
            a->_68 = u16(i);
            best = d;
        }
    }
    const u16 pt = a->_68;
    const u32 recs = u32(fld<be<u32>>(path, 0x30));
    const u32 nfields = u32(fld<be<u32>>(hdr, 0x40));
    const u32 rec_size = u32(fld<be<u32>>(hdr, 0x4c));
    s32 off = -1;
    u8* f = fld<bep<u8>>(path, 0x34).get();
    for (u32 i = 0; i < nfields; ++i, f += 0x4c) {
        if (sdk::stricmp("Radius", reinterpret_cast<const char*>(f)) == 0) {
            off = s32(u32(fld<be<u32>>(f, 0x3c)));
            break;
        }
    }
    enemy_ai_goal_random(f32(*ptr<be<f32>>(recs + u32(off) + rec_size * pt)) * 16.0f, a);
    const be<f32>* q = ptr<be<f32>>(u32(fld<be<u32>>(ptr<u8>(u32(a->_1c)), 0x24)) + u32(a->_68) * 0x18);
    PatrolSite* s = a->site.get();
    a->_6c = site_nearest(width_of(c), s, Vec4{q[0], q[1], q[2], 1.0f});
    a->_80 = 0;
}

// @gow1 0003f400  first contact with the target: the site path point nearest it (_70), then every actor of
// the AI's foe team within its alert radius (x16) is told 1000 (0x3b37c: "seen", with the AI's target)
void enemy_ai_first_contact(EnemyAi* a) {
    Instance* tin = handle_instance(u32(a->target));
    if (!tin || !a->site) return;
    const Mat4& tm = cur_matrix(tin);
    const Vec4 tp{tm.m[12], tm.m[13], tm.m[14], tm.m[15]};
    Creature* c = a->creature.get();
    Instance* ci = c->instance.get();
    const f32 r = a->tweaks->alert_radius;
    engine::CollQuery& q = engine::g_coll_query;
    q.mask = 0;
    fld<be<u32>>(&q, 0x24) = 0;
    q._00 = 2 - ((u32(a->team) & 1) ^ 1);
    q.flags = 0;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q.report = enemy_ai_report_1000;
    fld<be<u32>>(&q, 0x20) = addr_of(a);
    fld<be<u32>>(&q, 0x14) = addr_of(ci);
    a->_70 = site_nearest(width_of(c), a->site.get(), tp);
    const Mat4& cm = cur_matrix(ci);
    engine::level_touch_bounds(g_00563984.get(), Vec4{cm.m[12], cm.m[13], cm.m[14], cm.m[15]}, r * 16.0f);
}

// @gow1 0003b2dc  (slot 2) the damage the AI deals: the tweak's multiplier x the difficulty's hit scale x the
// player level's (Game +0x1c4) scale; with the player in god mode (its +0xc bit 2) also x the difficulty's
// (player stats tweaks)
f32 enemy_ai_damage_mult(EnemyAi* a) {
    const u8* pst = reinterpret_cast<const u8*>(&game::g_player_stats_tweaks);
    const s32 diff = s16(*reinterpret_cast<const be<u16>*>(g_00505050));
    const u32 lvl = fld<be<u32>>(ptr<u8>(gowc::addr_of(gowc::game::g_game_statics.game.get())), 0x1c4);
    const f32 m = (f32(a->tweaks->damage_mult) * f32(*reinterpret_cast<const be<f32>*>(g_00539c04 + diff * 12 + 4))) *
                  f32(*reinterpret_cast<const be<f32>*>(pst + lvl * 32 + 0x200 + 8));
    if (!(u32(fld<be<u32>>(ptr<u8>(u32(g_player_obj)), 0xc)) & 2)) return m;
    return m * f32(*reinterpret_cast<const be<f32>*>(pst + g_0053aaa4[0x7d] * 72u + 0x90 + 8));
}

// @gow1 0003b6dc  (slot 8, the brain's slot 1) a projectile coming: the decision tree picks against the hero;
// in a group, with "Projectile Block" percent luck, the pick's move is queued (1: blocked)
s32 enemy_ai_projectile_block(EnemyAi* a) {
    if (!a->dtree) return 0;
    u8* g = enemy_ai_group(a);
    u8* hero = fld<bep<u8>>(ptr<u8>(u32(g_player_obj)), 4).get();
    u8* pick = dtree_pick(a->dtree.get(), a, hero);
    a->dt_choice = pick;
    if (!g || !pick) return 0;
    if (!(engine::rng_next(&engine::g_rng) * 100.0f <= f32(a->projectile_block))) return 0;
    CombatCtl* ctl = ctl_of(a->creature.get());
    u8* mv = dt_choice_link(a->dt_choice.get());
    if (!ctl || !mv) return 0;
    game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(ctl), s16(fld<be<s16>>(mv, 0xc)));
    return 1;
}

// ---------------------------------------------------------------------------------------------------------
// the AI unit's head

// @gow1 00039e44  mode 4 (standing): the steering moves and faces against the creature's +0x68 vector, looks
// at nothing (look w 1)
void enemy_ai_steer_stand(EnemyAi* a) {
    Creature* c = a->creature.get();
    auto* p = vcall<be<f32>*>(c, 10);
    const f32 x = fld<be<f32>>(c, 0x68), y = fld<be<f32>>(c, 0x6c), z = fld<be<f32>>(c, 0x70);
    p[2] = -z;
    p[3] = 0.0f;
    p[0] = -x;
    p[1] = -y;
    p[7] = 1.0f;
    p[4] = 0.0f;
    p[5] = 0.0f;
    p[6] = 0.0f;
    p[11] = 0.0f;
    p[8] = -x;
    p[9] = -y;
    p[10] = -z;
}

// @gow1 0003a200  the creature can fight `foe` (creature +0x160 bits: 0x10 climbing, 0x20 swimming, 0x40
// flying, 0x80 / 0x100 / 0x400 reach classes); an Idle AI can fight anything
s32 enemy_ai_can_fight(EnemyAi* a, u8* foe) {
    if (s16(a->tweaks->ai_mode) == kAiModeIdle) return 1;
    const u32 f = fld<be<u32>>(foe, 0x160);
    const u32 cf = fld<be<u32>>(a->creature.get(), 0x160);
    if ((!(f & 0x20) && !(f & 0x10)) || (cf & 0x20) || (cf & 0x40)) {
        if (!(f & 0x400)) {
            if (cf & 0x400) return 0;
        } else if (!(cf & 0x400) && !(cf & 0x40)) {
            return 0;
        }
        if (!(cf & 0x20) || (f & 0x20)) {
            if (((f & 0x80) || (f & 0x100)) && !(cf & 0x80)) return (cf >> 8) & 1;
            return 1;
        }
    }
    return 0;
}

// @gow1 0003a430  the decision picked (_38) is given back: its two counts come off the foe's group link
// (+0x12 / +0x14, floored at 0) and its +0x16 time, x the difficulty's scale, becomes the wait (_74)
void enemy_ai_drop_pick(EnemyAi* a) {
    u8* d = a->_38.get();
    if (!d) return;
    u8* foe = handle_obj(u32(a->target));   // (the original does not check for none)
    u8* l = vcall<u8*>(reinterpret_cast<Creature*>(foe), 15);
    auto take = [&](u32 off) {
        be<u16>& v = fld<be<u16>>(l, off);
        const u16 n = fld<be<u16>>(d, off);
        v = u16(v) < n ? u16(0) : u16(u16(v) - n);
    };
    take(0x12);
    take(0x14);
    const u16 t = fld<be<u16>>(d, 0x16);
    const s32 diff = s16(*reinterpret_cast<const be<u16>*>(g_00505050));
    fld<be<u32>>(a, 0x38) = 0u;
    a->_74 = u16(s16(f32(t) * f32(*reinterpret_cast<const be<f32>*>(g_00539c04 + diff * 12 + 8))));
}

// ---------------------------------------------------------------------------------------------------------
// the think

// (enemy_ai_steer 0x4049c moved to src/engine/foe/enemy_ai_steer.cpp: GOW2 0x4a324 is the same
// code with the creature's steering record in vtable slot 12)

// @gow1 00044360  mode 2 (wandering): a step along the wander path; arrived, a new wander goal
void enemy_ai_wander_step(EnemyAi* a) {
    Vec4 move, look;
    if (enemy_ai_path_step(a, &move, &look, a->_68)) enemy_ai_wander(a);
    enemy_ai_steer(a, move, look, move);
}

// @gow1 0004426c  mode 0x18 of a Hunt AI: a step along the path; arrived, the instance is told 0x406
void enemy_ai_hunt_step(EnemyAi* a) {
    Instance* in = a->creature->instance.get();
    Vec4 move, look;
    if (enemy_ai_path_step(a, &move, &look, a->_68)) post(in, event(0x406));
    enemy_ai_steer(a, move, look, move);
}

// @gow1 00041f94  sight, each think: an Idle AI without a foe tells its instance 0x3ed with the hero's handle;
// the others look at the foe (a foe whose group link has an object and that it can fight: 0x41758)
void enemy_ai_sight(EnemyAi* a, u8* foe, u16 mode) {
    if (s16(a->tweaks->ai_mode) == kAiModeIdle) {
        if (foe) return;
        engine::InstanceEvent m = event(0x3ed);
        m.d = first_handle(fld<bep<u8>>(fld<bep<u8>>(ptr<u8>(u32(g_player_obj)), 4).get(), 4).get());
        post(a->creature->instance.get(), m);
        return;
    }
    if (foe) {
        u8* l = vcall<u8*>(reinterpret_cast<Creature*>(foe), 15);
        if (fld<be<u32>>(l, 8) != 0u && enemy_ai_can_fight(a, foe)) {
            enemy_ai_look_grid(a, foe, mode);
            return;
        }
    }
    enemy_ai_look(a, foe, mode);
}

namespace {
// the enemy's health meter (Ai1Tweaks::health_meter_idx): shown while the hero lives (and Game +0x15ac is 0),
// its value the creature's health in percent; the Game words +0x22c.. are 1 / 0 when it appears / goes and 2
// when the value changed (each change redraws the prompts)
void health_meter_update(EnemyAi* a, Creature* c) {
    s32 pct = s32(f32(fld<be<f32>>(c, 0x164)) / f32(fld<be<f32>>(c, 0x168)) * 100.0f + 0.99999899f);
    if (pct > 100) pct = 100;
    auto* g = ptr<game::Game>(gowc::addr_of(gowc::game::g_game_statics.game.get()));
    const s32 i = a->tweaks->health_meter_idx;
    u32 want = 0;
    if (u32(fld<be<u32>>(g, 0x15ac)) == 0)
        want = f32(fld<be<f32>>(fld<bep<u8>>(ptr<u8>(u32(g_player_obj)), 4).get(), 0x164)) > 0.0f;
    be<u32>& shown = fld<be<u32>>(g, 0x1584 + 4 * i);
    be<u32>& state = g->vars[i == 0 ? 134 : i == 1 ? 135 : 136];   // 0x22c / 0x230 / 0x234
    be<u32>& value = g->vars[i == 0 ? 2 : i == 1 ? 3 : 4];         // 0x1c / 0x20 / 0x24
    if (u32(shown) != want) {
        state = want != 0;
        shown = want;
        game::game_prompts_redraw(g);
    } else if (want && (i == 0 || i == 1 || i == 2) && s32(u32(value)) != pct) {
        state = 2;
        game::game_prompts_redraw(g);
    }
    value = u32(pct);
}
}  // namespace

// @gow1 0004503c  the AI thinks (a tick): the health meter, a move stopped where the creature no longer
// fits, the target (Idle AIs take the hero), then the mode's step: 0x400 (a hit) waits, 2 wanders, 0x40 walks
// the path, 4 stands, 0x20 patrols, 0x10 fights (0x18: a Hunt AI's step, the others tell the instance 0x406);
// an Idle AI then faces where its instance looks; the stand move ends the creature's spawn hold
void enemy_ai_think(EnemyAi* a) {
    Creature* c = a->creature.get();
    group_of(c);
    CombatCtl* ctl = ctl_of(c);
    Instance* in = c->instance.get();
    fld<be<u32>>(c, 0x2c0) = u32(fld<be<u32>>(c, 0x2c0)) & ~0x20000000u;
    u8* cin = reinterpret_cast<u8*>(a->creature->instance.get());
    const f32 x = fld<be<f32>>(cin, 0x50), y = fld<be<f32>>(cin, 0x54), z = fld<be<f32>>(cin, 0x58);
    const f32 w = width_of(a->creature.get());
    if (u32(fld<be<u32>>(c, 0x160)) & 0x08000000u) post(in, event(0x405));
    enemy_ai_grid_place(a);
    if (u16(a->_74)) {
        const s32 v = s32(u16(a->_74)) - s32(f32(g_0052b750) * 1000.0f);
        a->_74 = u16(v < 0 ? 0 : v);
    }
    if ((u32(a->flags) & 4) && s32(g_0053b080) == 0xb && game::game_var0() == 0) health_meter_update(a, c);
    if (ctl->playing && !(u16(fld<be<u16>>(ctl->move.get(), 0xe)) & 0x100) && !game::sphere_in_view(Vec4{x, y, z, w * 16.0f}))
        game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(ctl));
    if (enemy_ai_cull(a)) return;
    u8* foe = handle_obj(u32(a->target));
    if (u32(a->tweaks->stamp) == u32(render::g_video.frame)) enemy_ai_set_team(a);
    if (game::game_var0() == 0) a->flags = u32(a->flags) & ~2u;
    if (s16(a->tweaks->ai_mode) == kAiModeIdle && !foe) {   // an Idle AI watches the hero
        foe = fld<bep<u8>>(ptr<u8>(u32(g_player_obj)), 4).get();
        enemy_ai_set_target(a, first_handle(fld<bep<u8>>(foe, 4).get()));
    }
    if (game::game_var0() != 0) {   // (a cut scene) the creature's slot 10 object loses its bits 3..12
        u8* o = vcall<u8*>(c, 10);
        fld<be<u32>>(o, 0x30) = u32(fld<be<u32>>(o, 0x30)) & 0xffffe008u;
        if (!(u32(a->flags) & 2)) {
            a->flags = u32(a->flags) | 2;
            enemy_ai_world_idle(a);
        }
    } else {
        u16 m = a->mode;
        const s16 ai = a->tweaks->ai_mode;
        if ((m & 0x600) == 0x400) {
            if (a->_7f <= 2)
                a->_7f = u8(a->_7f + 1);
            else if (enemy_ai_hit_wait_done(a))
                a->mode = u16(u16(a->mode) & ~0x400u);
        } else if (a->site || ai == kAiModeIdle || ai == kAiModeNone) {
            if (s16(a->tweaks->ai_mode) != kAiModeNone && !(m & 0x40)) {
                enemy_ai_sight(a, foe, m);
                m = a->mode;
            }
            if (m & 2) {
                enemy_ai_wander_step(a);
            } else if (m & 0x40) {
                enemy_ai_walk_path(a);
            } else if (m & 4) {
                enemy_ai_steer_stand(a);
            } else if (m & 0x20) {
                enemy_ai_patrol_step(a);
            } else if (m & 0x280) {
            } else if (!(m & 0x10)) {
                if (m == 0) a->mode = 4;
            } else if (m & 8) {
                if (s16(a->tweaks->ai_mode) == kAiModeHunt)
                    enemy_ai_hunt_step(a);
                else
                    post(in, event(0x406));
            } else if (!ctl->playing) {
                enemy_ai_drop_pick(a);
                const s16 ai2 = a->tweaks->ai_mode;
                if (ai2 == kAiModeHunt || ai2 == kAiMode3 || ai2 == kAiMode4)
                    enemy_ai_fight_step(a, foe);
                else
                    enemy_ai_act(a);
            } else {
                const Mat4& am = cur_matrix(a->creature->instance.get());
                const f32 ax = am.m[12], ay = am.m[13], az = am.m[14];
                const Mat4& fm = cur_matrix(fld<bep<engine::Node>>(foe, 4).get());
                const f32 dy = f32(fm.m[13]) - ay, dx = f32(fm.m[12]) - ax, dz = f32(fm.m[14]) - az;
                enemy_ai_fight_square(std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy))), a, foe);
                const u32 f = ctl->playing ? u32(fld<u8>(ctl->move.get(), 0x12))
                                           : u32(u16(fld<be<u16>>(ctl->combat_file.get(), 0x34)));
                const s16 ai2 = a->tweaks->ai_mode;
                if ((f & 8) && (ai2 == kAiModeHunt || ai2 == kAiMode3 || ai2 == kAiMode4)) enemy_ai_fight_step(a, foe);
            }
        }
    }
    if (s16(a->tweaks->ai_mode) == kAiModeIdle) {   // faces along its instance's -z
        const Mat4& im = cur_matrix(in);
        f32 dx = -f32(im.m[8]), dy = -f32(im.m[9]), dz = -f32(im.m[10]);
        const f32 dw = -f32(im.m[11]);
        const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
        if (len != 0.0f) {
            const f32 r = 1.0f / len;
            dz = dz * r, dx = dx * r, dy = dy * r;
        }
        const Vec4 d{dx, dy, dz, dw};
        enemy_ai_steer(a, d, Vec4{0.0f, 0.0f, 0.0f, 0.0f}, d);
    }
    const u16 stand = u16(fld<be<u16>>(tdata(c), 0x270));
    if (s32(ctl_of(c)->move_id) == s32(stand)) {
        enemy_ai_release(a, 1);
        game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(ctl_of(c)));
    }
    vcall<void>(c, 2, 1u);
    u8* o = vcall<u8*>(c, 10);
    fld<be<u32>>(o, 0x30) = u32(fld<be<u32>>(o, 0x30)) & 0xffffe008u;
}

// ---------------------------------------------------------------------------------------------------------
// destruction

namespace {
// the destructor body (0x3fe60 and 0x3fb6c are two copies)
void destruct_body(EnemyAi* a) {
    a->vt = k_enemy_ai_vt;
    a->brain_vt = k_enemy_ai_brain_vt;
    rope::creature_drop_spawned(a->creature.get());
    // off the AI list (g_hero_statics +0x38c; the original goes on with a null node when it is not there)
    auto* head = reinterpret_cast<game::ListHead*>(statics() + 0x38c);
    game::ListHead* n = head->next.get();
    while (n != head && u32(fld<be<u32>>(n, 8)) != addr_of(a)) n = n->next.get();
    game::ListHead* prev = n->prev.get();
    prev->next = n->next;
    game::ListHead* next = n->next.get();
    n->next = nullptr;
    next->prev = prev;
    n->prev = nullptr;
    mem::pool_free(mem::g_heaps.pool_12.get(), n);
    // "Has Grid": the group link's object goes first; then the creature (slot 1: destroy)
    Creature* c = a->creature.get();
    if ((u32(a->tweaks->flags) & 0x400) && c && group_of(c)) {
        if (u8* o = fld<bep<u8>>(group_of(c), 8).get()) vcall<void>(o, 1);
    }
    if (Creature* cc = a->creature.get()) vcall<void>(cc, 1);
    site_release(a->site.get());
    if (a->tweaks && (u32(a->flags) & 4)) enemy_ai_health_meter_off(a);
    a->vt = engine::k_listener_base_vt;
}
}  // namespace

// @gow1-inline 0003fe60  its health meter (Ai1Tweaks::health_meter_idx 0..2) taken down: the game's
// meter words (0x22c.., 0x1584.., 0x1c..) cleared and the prompts redrawn when it was shown
void enemy_ai_health_meter_off(EnemyAi* a) {
    auto* g = ptr<game::Game>(gowc::addr_of(gowc::game::g_game_statics.game.get()));
    const s32 i = a->tweaks->health_meter_idx;
    be<u32>& shown = fld<be<u32>>(g, 0x1584 + 4 * i);
    if (u32(shown)) {
        g->vars[i == 0 ? 134 : i == 1 ? 135 : 136] = 0;   // 0x22c / 0x230 / 0x234
        shown = 0;
        game::game_prompts_redraw(g);
    }
    g->vars[i == 0 ? 2 : i == 1 ? 3 : 4] = 0;   // 0x1c / 0x20 / 0x24
}

// @gow1 0003fe60  (slot 0) leaves the AI list, destroys the creature (and with "Has Grid" its group link's
// object), lets go of the patrol path and takes its health meter down
void enemy_ai_destruct(EnemyAi* a) { destruct_body(a); }

// @gow1 0003f88c  a third copy of the destructor body (no direct callers; it writes the 0x4d13b0 table too)
void enemy_ai_destruct_copy(EnemyAi* a) { destruct_body(a); }

// @gow1 0003fb6c  (slot 1) the same, then back to the 0x90 pool
void enemy_ai_destroy(EnemyAi* a) {
    destruct_body(a);
    ai_pool_90_free(a);
}

// ---------------------------------------------------------------------------------------------------------
// the listener slots the AI overrides (its id, level, circle thresholds and circle shape from the tweaks)

// @gow1 0034ed3c
s32 enemy_ai_id(EnemyAi* a) { return s16(a->tweaks->id); }
// @gow1 0034ed4c
s32 enemy_ai_level(EnemyAi* a) { return s16(a->tweaks->level); }
// @gow1 0034ed5c
s32 enemy_ai_circle_threshold(EnemyAi* a, s32 i) { return s16(a->tweaks->circle_threshold[i]); }
// @gow1 0034ed7c  {circle offset x, y, z, circle scale}
engine::ListenerParams* enemy_ai_circle(engine::ListenerParams* out, EnemyAi* a) {
    Ai1Tweaks* t = a->tweaks.get();
    auto* o = reinterpret_cast<be<f32>*>(out);
    o[3] = f32(t->circle_scale);
    o[0] = f32(t->circle_offset[0]);
    o[1] = f32(t->circle_offset[1]);
    o[2] = f32(t->circle_offset[2]);
    return out;
}

// @gow1 0034ede8  (the brain's view: this - 8)
s32 enemy_ai_brain_slot_1(u8* brain) { return enemy_ai_projectile_block(reinterpret_cast<EnemyAi*>(brain - 8)); }
// @gow1 0034edf0
s32 enemy_ai_brain_slot_0(u8* brain, u32 who, s16 move, s16 hit) {
    return enemy_ai_block(reinterpret_cast<EnemyAi*>(brain - 8), who, move, hit);
}

#define LF(f) reinterpret_cast<engine::ListenerFn>(f)
const engine::ListenerFn k_enemy_ai_vt[] = {   // @gow1 004d13b0
    LF(enemy_ai_destruct), LF(enemy_ai_destroy), LF(enemy_ai_damage_mult), LF(enemy_ai_id), LF(enemy_ai_level),
    LF(enemy_ai_circle_threshold), LF(enemy_ai_circle), LF(enemy_ai_block), LF(enemy_ai_projectile_block),
};
// the brain base at +8 (its offset -8 and a null RTTI word precede it in the image: 0x4d13d4)
const engine::ListenerFn k_enemy_ai_brain_vt[] = {   // @gow1 004d13dc
    LF(enemy_ai_brain_slot_0), LF(enemy_ai_brain_slot_1),
};
#undef LF

}  // namespace gowc::foe
