// SuperMedo God of War Collection PC - decompiled GOW1: the "Enemy1" behaviour, the HFSM every level
// enemy runs. It holds one EnemyAi (enemy_ai.cpp) and fifteen states:
//
//   root (0x8c)        what every state lets through (health meter, decision tree, damage, hits, home)
//   +- wait (0x98)     the AI's life (targets, hits, paths, timers); the AI thinks each tick (100)
//   |  +- intro (0xa8) the behaviour data's opening move plays
//   |  +- patrol (0xb4)    a foe told (0x3ed) or seen (1000) starts the fight
//   |  |  +- guard (0xbc)  kind 0: stands and thinks
//   |  |  +- wander (0xc4) kind 1
//   |  |  +- path (0xcc)   kinds 2 and 4: walks its "Site%d" path
//   |  +- fight (0xd4)     its word: the foe's handle
//   |     +- 0xe0          fighting (0x3eb: the foe lost)
//   |     +- 0xe8          searching (a timer)
//   |     +- 0xf4          closing in
//   +- 0xfc  asleep (0x3fa wakes it)
//   +- 0x104 hit / dying
//   +- 0x10c away (0x3b808 brings it back)
//   +- 0x114 dead, its brain told
//   +- 0x11c gone: after five ticks the instance is told it was used
//
// The behaviour data (0x10 bytes, HfsmDef::data): +0 the AI1 entry, +2 the "Site%d" number, +4 the creature's
// stance +0xa0, +6 the opening move (-1: none; also: the instance starts woken), +8 the patrol kind (0..5; 5
// tells the instance 0x407 and patrols as 0), +0xa a path point, +0xc the start health (-1: the tweak's),
// +0xe the creature mode.
#include <cmath>

#include "gow1/foe/actor_util.h"
#include "gow1/foe/enemy_ai.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/core/behavior_types.h"
#include "gow1/engine/touch_slots.h"
#include "gow1/game/actor.h"
#include "gow1/game/combat_ctl.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/script_entities.h"
#include "gow1/mem/heap.h"
#include "gow1/rope/creature.h"
#include "gow1/vfs/tweak_template.h"

namespace gowc::engine {
struct HfsmState;
}
namespace gowc::game {
struct HeroStatics;
extern HeroStatics g_hero_statics;   // 0x539c70 hero_viewport.cpp
}

namespace gowc::game { gowc::u8* group_random_member(gowc::u8* group, gowc::u32 team); }   // 0x2b564 (B)
extern "C" {
// not decompiled yet: the states
// the AI
extern gowc::bep<void> g_0053a6b4;                                // the object handle table (level_loader.cpp)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053533c;              // the DecisionTree template
}

namespace gowc::foe {

using engine::Behaviour;
using engine::BehaviourVt;
using engine::Hfsm;
using engine::HfsmChildState;
using engine::HfsmMsg;
using engine::HfsmState;
using engine::HfsmStateVt;

// the behaviour data (HfsmDef::data, 0x10 bytes)
struct Enemy1Data {
    be<s16> ai1_ref;      // 0x00 the AI1 tweak entry
    be<s16> site;         // 0x02 the "Site%d" number
    be<s16> stance_a0;    // 0x04
    be<s16> intro_move;   // 0x06 -1: none
    be<s16> kind;         // 0x08 the patrol kind (EnemyAi::_78)
    be<s16> point;        // 0x0a a path point
    be<s16> health;       // 0x0c -1: the tweak's
    u8 mode;              // 0x0e the creature mode
    u8 _0f;
};
GOWC_SIZE(Enemy1Data, 0x10);

struct Enemy1Root : HfsmState {   // 0x8c
    be<s32> intro_move;           // 0x90 the data's +6, -1 once played
    u8 intro_pending;             // 0x94 1 on entering
    u8 _95;
    be<s16> point;                // 0x96 the data's +0xa
};
struct Enemy1Wait : HfsmState {   // 0x98
    be<s32> timer;                // 0x9c the 2 s timer
    be<u32> _a0;                  // 0xa0 0
    bep<Enemy1Root> parent;       // 0xa4
};
struct Enemy1Intro : HfsmState {  // 0xa8
    u8 playing;                   // 0xac the opening move was found and plays
    u8 _ad[3];
    bep<Enemy1Wait> parent;       // 0xb0
};
struct Enemy1DataState : HfsmState {   // a state with one word of its own before its parent
    be<u32> data;
    bep<HfsmState> parent;
};

struct Enemy1 : Behaviour {
    EnemyAi ai;                   // 0x04
    Enemy1Root root;              // 0x8c
    Enemy1Wait wait;              // 0x98
    Enemy1Intro intro;            // 0xa8
    HfsmChildState patrol;        // 0xb4 (parent: wait)
    HfsmChildState guard;         // 0xbc (patrol)
    HfsmChildState wander;        // 0xc4 (patrol)
    HfsmChildState path;          // 0xcc (patrol)
    Enemy1DataState fight;        // 0xd4 (wait)
    HfsmChildState fight_e0;      // 0xe0 (fight)
    Enemy1DataState fight_e8;     // 0xe8 (fight)
    HfsmChildState fight_f4;      // 0xf4 (fight)
    HfsmChildState s_fc;          // 0xfc (root)
    HfsmChildState s_104;         // 0x104 (root)
    HfsmChildState s_10c;         // 0x10c (root)
    HfsmChildState s_114;         // 0x114 (root)
    Enemy1DataState s_11c;        // 0x11c (root)
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Enemy1, root, 0x8c);
GOWC_OFFSET(Enemy1, wait, 0x98);
GOWC_OFFSET(Enemy1, intro, 0xa8);
GOWC_OFFSET(Enemy1, patrol, 0xb4);
GOWC_OFFSET(Enemy1, fight, 0xd4);
GOWC_OFFSET(Enemy1, s_fc, 0xfc);
GOWC_OFFSET(Enemy1, s_11c, 0x11c);
#pragma clang diagnostic pop
GOWC_SIZE(Enemy1, 0x128);

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

Enemy1* self_of(Hfsm* h) { return static_cast<Enemy1*>(h->behaviour.get()); }

// the parent's exit (a state's parent link at `off`), unless the state is re-entered
void exit_parent(HfsmState* self, u32 off, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    if (next == self) return;
    HfsmState* parent = fld<bep<HfsmState>>(self, off).get();
    parent->vt->exit(parent, next, h, msg);
}
// a message the state does not take goes to its parent (the parent link at `off`)
HfsmState* to_parent(HfsmState* self, u32 off, Hfsm* h, HfsmMsg* msg) {
    HfsmState* parent = fld<bep<HfsmState>>(self, off).get();
    return parent->vt->handle(parent, h, msg);
}
// the instance a live handle names (null: stale)
engine::Instance* handle_instance(u32 h) {
    u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
    if (u32(fld<be<u32>>(e, 0)) != h) return nullptr;
    return ptr<engine::Instance>(u32(fld<be<u32>>(e, 4)));
}
void post(engine::Instance* in, u16 type) {
    engine::InstanceEvent m{};
    m.type = type;
    engine::message_post(g_006cffd0[0x15].get(), in, &m);
}
// leaves the current state for `next` (its exit runs)
void leave(Hfsm* h, HfsmState* next, HfsmMsg* msg) {
    HfsmState* cur = h->state.get();
    cur->vt->exit(cur, next, h, msg);
}
HfsmState* at(void* base, u32 off) { return &fld<HfsmState>(base, off); }
Enemy1Root* root_of(Enemy1Wait* w) { return w->parent.get(); }

// the object (an actor) a live handle of kind 0 names
u8* handle_obj(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
    if (u32(fld<be<u32>>(e, 0)) != h) return nullptr;
    return ptr<u8>(u32(fld<be<u32>>(e, 8)));
}

// the first object handle (kind 0) in an instance's +0xf4 list (0: none)
u32 first_handle(u8* inst) {
    u8* list = fld<bep<u8>>(inst, 0xf4).get();
    if (!list) return 0;
    for (u8* n = fld<bep<u8>>(list, 0).get(); n != list; n = fld<bep<u8>>(n, 0).get())
        if (!(u32(fld<be<u32>>(n, 8)) & 0xe0000000u)) return u32(fld<be<u32>>(n, 8));
    return 0;
}

// first contact (inlined in the patrol and 0xe8 states): 0x3f400, the target set again, then the first
// contact move queued (mode 4: the timed retaliate move, the playing move stopped first)
void first_contact(EnemyAi* a) {
    enemy_ai_first_contact(a);
    enemy_ai_set_target(a, u32(a->target));
    Ai1Tweaks* t = a->tweaks.get();
    if (s16(t->ai_mode) == kAiMode4) {
        const s16 m = t->timed_retaliate_move;
        if (m == -1) return;
        auto* ctl = engine::vcall<game::CombatCtl*>(a->creature.get(), 12);
        game::combat_ctl_stop(ctl);
        game::combat_ctl_set_move(ctl, m);
    } else {
        const s16 m = t->first_contact_move;
        if (m == -1) return;
        game::combat_ctl_set_move(engine::vcall<game::CombatCtl*>(a->creature.get(), 12), m);
    }
}

// the AI's g_hero_statics slot (32 of 0x14 bytes, id 0xffff: free) given up
void free_slot(EnemyAi* a) {
    if (a->slot > 0x1f) return;
    fld<be<u16>>(&game::g_hero_statics, a->slot * 0x14u) = 0xffff;
    a->slot = 0xff;
    a->_86 = 0;
}

}  // namespace

// @gow1 000df4d0 @gow2-twin 000fae14  the behaviour data of the HFSM's def
const Enemy1Data* enemy1_data(Hfsm* h) {
    return reinterpret_cast<const Enemy1Data*>(reinterpret_cast<const engine::HfsmDef*>(h->obj.def.get())->data.get());
}

// ---------------------------------------------------------------------------------------------------------
// the shared state slots

// enemy1_exit_none 0x36339c, enemy1_child_exit 0x3633a0 and enemy1_data_child_exit 0x363610 (and their GOW1/GOW2
// copies) moved to src/engine/game/hfsm_shared.cpp (GOW2's player states use them)
void enemy1_exit_none(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*);
void enemy1_child_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg);
void enemy1_data_child_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg);

// @gow1 003634b4  the fight state hands every message to its parent
HfsmState* enemy1_fight_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    HfsmState* parent = static_cast<Enemy1DataState*>(self)->parent.get();
    return parent->vt->handle(parent, h, msg);
}

// @gow1 00363840  the root: what every state lets through. 0x41f / 0x420 show / hide the health meter,
// 0x3fe swaps the decision tree, 0x403 / 0x404 set / clear flag 1, 0x3f0 kills (10000 damage), 0x40f
// damages by a, 0x3fb is a hit (move a, b) unless the creature is dead, its combat is over or it explodes
// ("SCR_ExplodeDeath"), 0x40e sends it home and 0x7a (deactivate) drops its target
HfsmState* enemy1_root_handle(HfsmState*, Hfsm* h, HfsmMsg* msg) {
    Enemy1* e = self_of(h);
    EnemyAi* a = &e->ai;
    switch (u16(msg->type)) {
    case 0x41f:
        a->flags = u32(a->flags) | 4;
        break;
    case 0x420:
        a->flags = u32(a->flags) & ~4u;
        enemy_ai_health_meter_off(a);
        break;
    case 0x3fe:
        a->dtree = reinterpret_cast<u8*>(vfs::template_instance(g_0053533c.get(), u16(u32(msg->a)), true)) + 0x14;
        break;
    case 0x403:
        a->flags = u32(a->flags) | 1;
        break;
    case 0x404:
        a->flags = u32(a->flags) & ~1u;
        break;
    case 0x3f0:
        enemy_ai_take_damage(a, 10000);
        break;
    case 0x3fb: {
        rope::Creature* c = a->creature.get();
        CombatCtl* ctl = engine::vcall<CombatCtl*>(c, 12);
        if (engine::vcall<s32>(c, 26)) break;   // slot 26: dead
        u8* td = fld<bep<u8>>(fld<bep<u8>>(c, 0x2fc).get(), 8).get();
        if (!(u32(fld<be<u32>>(td, 0x1c)) & 0x10)) {
            if (ctl->playing && f32(fld<be<f32>>(ctl->creature.get(), 0x164)) <= 0.0f) break;
            if (game::combat_move_has_script(reinterpret_cast<game::CombatCtl*>(ctl), "SCR_ExplodeDeath")) break;
        }
        enemy_ai_hit_move(a, s32(u32(msg->a)), s32(u32(msg->b)));
        break;
    }
    case 0x40f:
        enemy_ai_take_damage(a, s32(u32(msg->a)));
        break;
    case 0x40e:
        enemy_ai_snap_home(a);
        break;
    case 0x7a:
        enemy_ai_set_target(a, 0);
        break;
    }
    return nullptr;
}

// @gow1 003637d4  leaving the wait: the creature's +0x158 back to 1
void enemy1_wait_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    fld<be<f32>>(self_of(h)->ai.creature.get(), 0x158) = 1.0f;
    exit_parent(self, 0xc, next, h, msg);
}

// @gow1 00363748  leaving the opening: the instance's +0xf8 back to -1 when the enter held it at 0
void enemy1_intro_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    EnemyAi* a = &self_of(h)->ai;
    if (a->_82) {
        fld<be<s32>>(a->creature->instance.get(), 0xf8) = -1;
        a->_82 = 0;
    }
    exit_parent(self, 8, next, h, msg);
}

// @gow1 0036426c  guard (kind 0): each tick (100) the AI thinks
HfsmState* enemy1_guard_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    if (u16(msg->type) != 100) return to_parent(self, 4, h, msg);
    enemy_ai_think(&self_of(h)->ai);
    return nullptr;
}

// @gow1 00364190  wander (kind 1): 0x409 picks a new wander goal; the state is left and entered again
HfsmState* enemy1_wander_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    if (u16(msg->type) != 0x409) return to_parent(self, 4, h, msg);
    HfsmState* cur = h->state.get();
    cur->vt->exit(cur, self, h, msg);
    enemy_ai_wander(&self_of(h)->ai);
    return &fld<HfsmState>(static_cast<HfsmChildState*>(self)->parent.get(), 0x10);   // patrol +0x10: wander
}

// @gow1 00364658  the opening move: each tick, once it is no longer the move playing (or none plays and it
// was not found / the controller's +0x1c5 is -1) the instance gets 0x3f7; past 0.125 s of it the
// instance's +0xf8 hold ends
HfsmState* enemy1_intro_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* st = static_cast<Enemy1Intro*>(self);
    EnemyAi* a = &self_of(h)->ai;
    if (u16(msg->type) == 100) {
        CombatCtl* ctl = engine::vcall<CombatCtl*>(a->creature.get(), 12);
        u8* move = ctl->move.get();
        bool done;
        if (!move) {
            done = !st->playing || s8(fld<u8>(ctl, 0x1c5)) == -1;
            if (done && a->_82) {
                fld<be<s32>>(a->creature->instance.get(), 0xf8) = -1;
                a->_82 = 0;
            }
        } else {
            done = move != combat_move_by_id(ctl->combat_file.get(), s32(root_of(st->parent.get())->intro_move));
            if (!done && f32(fld<be<f32>>(ctl->eval.get(), 0xc)) > 0.125f && a->_82) {
                fld<be<s32>>(a->creature->instance.get(), 0xf8) = -1;
                a->_82 = 0;
            }
        }
        if (done) {
            post(h->obj.owner.get(), 0x3f7);
            return nullptr;
        }
    }
    return to_parent(self, 8, h, msg);
}

// @gow1 00364938  the path: 0x411 (the path's end) turns to wander, or to guard for a Static AI (mode 4);
// 0x409 sets the path up again from the data's point
HfsmState* enemy1_path_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    EnemyAi* a = &self_of(h)->ai;
    HfsmState* patrol = static_cast<HfsmChildState*>(self)->parent.get();
    if (u16(msg->type) == 0x411) {
        leave(h, self, msg);
        if (s16(a->tweaks->ai_mode) != kAiModeStatic) {
            enemy_ai_wander(a);
            return at(patrol, 0x10);   // wander
        }
        a->mode = 4;
        return at(patrol, 8);   // guard
    }
    if (u16(msg->type) != 0x409) return to_parent(self, 4, h, msg);
    leave(h, self, msg);
    enemy_ai_patrol_off(a, 1);
    s16 p = -1;
    if (u32(a->_1c) != 0 ||
        (p = s16(root_of(static_cast<Enemy1Wait*>(static_cast<HfsmChildState*>(patrol)->parent.get()))->point)) >= 0)
        enemy_ai_patrol_from(a, p);
    if (s16(a->_78) == 4) a->flags = u32(a->flags) | 1;
    return at(patrol, 0x18);   // the path again
}

// @gow1 00364014  0xe0: 0x3eb (the target lost) heads for where the target was and resumes, into 0xf4
// (unless "Don't Reaquire"); 0x3ee joins the group a
HfsmState* enemy1_e0_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    EnemyAi* a = &self_of(h)->ai;
    if (u16(msg->type) == 0x3eb) {
        if (!(u32(a->tweaks->flags) & 8)) {
            leave(h, self, msg);
            if (engine::Instance* in = handle_instance(u32(a->target)))
                enemy_ai_head_to(a, fld<engine::Vec4>(in, 0x50));
            enemy_ai_resume(a);
            return at(static_cast<HfsmChildState*>(self)->parent.get(), 0x20);   // fight +0x20: 0xf4
        }
    } else if (u16(msg->type) == 0x3ee) {
        enemy_ai_set_group(a, ptr<u8>(u32(msg->a)));
        return nullptr;
    }
    return to_parent(self, 4, h, msg);
}

// @gow1 003642e8  patrolling: 0x3ed (told of a foe) and 1000 (a foe seen, ignored with "Don't Reaquire")
// with handle d start a fight when the AI has a path, flag 1 is clear and the foe has a group link. Told:
// first contact (0x3f400), the first contact move (Static-4 AIs: the timed retaliate move, the move
// stopped first) and state 0xe0; seen: it heads for the seen point (b's record a, or the path point a when
// b is its own path) and resumes in 0xf4
HfsmState* enemy1_patrol_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    Enemy1* e = self_of(h);
    EnemyAi* a = &e->ai;
    const u16 type = u16(msg->type);
    if (type == 0x3ed || type == 1000) {
        u8* foe = handle_obj(u32(msg->d));
        const bool ignore = type == 1000 && (u32(a->tweaks->flags) & 8);
        if (a->site && !ignore && !(u32(a->flags) & 1) && foe &&
            engine::vcall<u8*>(reinterpret_cast<rope::Creature*>(foe), 15)) {
            leave(h, self, msg);
            u8* wait = reinterpret_cast<u8*>(static_cast<HfsmChildState*>(self)->parent.get());
            fld<be<u32>>(wait, 0x40) = u32(msg->d);   // the fight state's word: the foe
            enemy_ai_patrol_off(a, 0);
            enemy_ai_set_target(a, u32(fld<be<u32>>(wait, 0x40)));
            if (u16(msg->type) != 0x3ed) {
                if (PatrolSite* site = a->site.get()) {
                    if (u32(fld<be<u32>>(site->path.get(), 0x24)) == u32(msg->b)) {
                        a->_74 = u16(u32(msg->a));
                    } else {
                        const be<f32>* p = ptr<be<f32>>(u32(msg->b) + u32(msg->a) * 0x18);
                        enemy_ai_head_to(a, engine::Vec4{p[0], p[1], p[2], 1.0f});
                    }
                }
                enemy_ai_resume(a);
                return at(wait, 0x5c);   // 0xf4
            }
            first_contact(a);
            return at(wait, 0x48);   // 0xe0
        }
    }
    return to_parent(self, 4, h, msg);
}

// @gow1 00364b50  0x114: 0x405, or a tick on which the creature's slot 2 (asked with 2) answers 1, leaves
// for 0x11c (its count reset) after the creature's 0x61e34 / 0x61994
HfsmState* enemy1_114_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    EnemyAi* a = &self_of(h)->ai;
    const u16 type = u16(msg->type);
    if (type != 0x405 && !(type == 100 && engine::vcall<s32>(a->creature.get(), 2, 2u) == 1))
        return to_parent(self, 4, h, msg);
    leave(h, self, msg);
    u8* root = reinterpret_cast<u8*>(static_cast<HfsmChildState*>(self)->parent.get());
    fld<u8>(root, 0x94) = 0;   // 0x11c's count
    foe::actor_deactivate_c17_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
    foe::actor_sleep_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
    return at(root, 0x90);   // 0x11c
}

// @gow1 00365348  0xe8 (searching): its timer (0x74 with its index) ends the search: the instance gets
// 0x3f7 and the search move, if it plays, stops; 0x3ed / 0x3ea (a foe again) are first contact, into 0xe0
HfsmState* enemy1_e8_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* st = static_cast<Enemy1DataState*>(self);
    EnemyAi* a = &self_of(h)->ai;
    const u16 type = u16(msg->type);
    if (type == 0x74) {
        if (u32(st->data) != u32(msg->a)) return to_parent(self, 8, h, msg);
        const s16 m = a->tweaks->search_move;
        CombatCtl* ctl = engine::vcall<CombatCtl*>(a->creature.get(), 12);
        post(h->obj.owner.get(), 0x3f7);
        if (m != -1 && s32(ctl->move_id) == m) enemy_ai_stop_move(a);
        st->data = 0xffffffffu;
        return nullptr;
    }
    if (type != 0x3ed && type != 0x3ea) return to_parent(self, 8, h, msg);
    leave(h, self, msg);
    first_contact(a);
    return at(st->parent.get(), 0xc);   // fight +0xc: 0xe0
}

// @gow1 00364cd0  0x104 (dying): the AI thinks each tick until the death move (move flag 1, health 0) is past
// 99%; then, or on 0x412, the creature's brain is told (slot 16, its slot 4) and it is 0x114; 0x405 is 0x11c
HfsmState* enemy1_104_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    EnemyAi* a = &self_of(h)->ai;
    rope::Creature* c = a->creature.get();
    u8* root = reinterpret_cast<u8*>(static_cast<HfsmChildState*>(self)->parent.get());
    const u16 type = u16(msg->type);
    if (type == 100) {
        CombatCtl* ctl = engine::vcall<CombatCtl*>(c, 12);
        bool over = false;
        if (ctl->playing && f32(fld<be<f32>>(ctl->creature.get(), 0x164)) <= 0.0f &&
            (u16(fld<be<u16>>(ctl->move.get(), 0xe)) & 1)) {
            u8* clip = fld<bep<u8>>(ctl->eval.get(), 0x3c).get();
            const f32 len = clip ? f32(fld<be<f32>>(clip, 0x1c)) : 0.0f;
            const f32 t = f32(fld<be<f32>>(ctl->eval.get(), 0xc)) / len;
            over = t > 0.0f && (t >= 1.0f || t > 0.99f);
        }
        if (!over) {
            enemy_ai_think(a);
            return nullptr;
        }
    } else if (type == 0x405) {
        leave(h, self, msg);
        fld<u8>(root, 0x94) = 0;   // 0x11c's count
        foe::actor_deactivate_c17_tree(reinterpret_cast<engine::Actor*>(c));
        foe::actor_sleep_tree(reinterpret_cast<engine::Actor*>(c));
        return at(root, 0x90);   // 0x11c
    } else if (type != 0x412) {
        return to_parent(self, 4, h, msg);
    }
    leave(h, self, msg);
    foe::actor_deactivate_c17_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
    game::script_instance_end(a->creature->instance.get());
    rope::Creature* cc = a->creature.get();
    u8* brain = engine::vcall<u8*>(cc, 16);
    engine::vcall<void>(brain, 4, cc);
    return at(root, 0x88);   // 0x114
}

// @gow1 00364ff8  0xf4 (closing in): 0x3ea is first contact (into 0xe0); 0x409 tells the instance 0x3f7;
// 0x406 (the foe is gone) starts the search, 0xe8: a hunting AI (mode 0x88) waits its pause time with the
// search move queued, the others tell the instance 0x3f7
HfsmState* enemy1_f4_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    EnemyAi* a = &self_of(h)->ai;
    u8* fight = reinterpret_cast<u8*>(static_cast<HfsmChildState*>(self)->parent.get());
    switch (u16(msg->type)) {
    case 0x3ea:
        leave(h, self, msg);
        first_contact(a);
        return at(fight, 0xc);   // 0xe0
    case 0x409:
        post(h->obj.owner.get(), 0x3f7);
        return nullptr;
    case 0x406: {
        leave(h, self, msg);
        Ai1Tweaks* t = a->tweaks.get();
        const u16 pause = t->pause_time;
        const s16 m = t->search_move;
        be<u32>& timer = fld<be<u32>>(fight, 0x18);   // 0xe8's word
        if (s16(t->ai_mode) == kAiModeHunt) {
            a->mode = 0x88;
            timer = u32(engine::hfsm_timer_start(h, pause));
            if (m != -1) game::combat_ctl_set_move(engine::vcall<game::CombatCtl*>(a->creature.get(), 12), m);
        } else {
            post(h->obj.owner.get(), 0x3f7);
            timer = 0xffffffffu;
        }
        return at(fight, 0x14);   // 0xe8
    }
    default:
        return to_parent(self, 4, h, msg);
    }
}

HfsmState* enemy1_start(Enemy1* e, Hfsm* h);

// @gow1 003655e8  0x10c (away): each tick 0x3b808 is asked; once it answers the AI takes the creature's
// spawns over and starts again; 0x405 drops them, posts script event 0x416 and the HFSM is 0x11c
HfsmState* enemy1_10c_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    Enemy1* e = self_of(h);
    EnemyAi* a = &e->ai;
    u8* root = reinterpret_cast<u8*>(static_cast<HfsmChildState*>(self)->parent.get());
    if (u16(msg->type) == 100) {
        if (enemy_ai_away_tick(a)) {
            leave(h, self, msg);
            enemy_ai_release(a, 1);
            return enemy1_start(e, h);
        }
    } else if (u16(msg->type) == 0x405) {
        leave(h, self, msg);
        enemy_ai_release(a, 0);
        game::script_event_post(0x416, 0, 0, 0, a->creature->instance.get());
        fld<u8>(root, 0x94) = 0;   // 0x11c's count
        foe::actor_deactivate_c17_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
        foe::actor_sleep_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
        return at(root, 0x90);   // 0x11c
    }
    return to_parent(self, 4, h, msg);
}

// @gow1 00365d14  the wait state (the AI's normal life above patrol and fight): each tick the AI thinks; the
// rest of what it takes:
//   0x412 / 0x405  the creature is gone: out of its group; 0x114 (its brain told) / 0x11c
//   0x3ec          (with a path) patrol kind 2, start again
//   0x3f4 a        its target a is lost (and no move flagged 0x60 plays): a group member of the other team
//                  is the new target (Hunt..Static AIs; none: 0x40d90), start again
//   0x402 a        the patrol path "Site<a>", start again
//   0x40a a b      a hit (move a, b): out of its group, 0x104
//   0x3f1 d        (with a path, unless "Ignore Hits") hit by d's instance of the other team: that is the
//                  target (modes 3 and 4 get distracted first)
//   0x74 t         its timer t: the creature's +0x158 back to 1 (and with +0xa0 set: out of its group, 0x104)
//   0x414 ms       the creature's +0x158 at 0.01 for ms
//   0x3f7          no target, start again
//   0x3f9          0xfc (asleep) after one more think
//   0x407          (with a path) stands, no target, 0x10c
//   0x401 k p      no target, patrol kind k (kinds 2 / 4: from path point p), start again
HfsmState* enemy1_wait_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* st = static_cast<Enemy1Wait*>(self);
    Enemy1* e = self_of(h);
    EnemyAi* a = &e->ai;
    u8* root = reinterpret_cast<u8*>(st->parent.get());
    auto gone_to = [&](u32 off) {
        enemy_ai_set_group(a, nullptr);
        enemy_ai_gone(a);
        return at(root, off);
    };
    switch (u16(msg->type)) {
    case 100:
        enemy_ai_think(a);
        return nullptr;
    case 0x412: {
        leave(h, self, msg);
        enemy_ai_set_group(a, nullptr);
        enemy_ai_gone(a);
        foe::actor_deactivate_c17_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
        game::script_instance_end(a->creature->instance.get());
        rope::Creature* c = a->creature.get();
        engine::vcall<void>(engine::vcall<u8*>(c, 16), 4, c);
        return at(root, 0x88);   // 0x114
    }
    case 0x405:
        leave(h, self, msg);
        enemy_ai_set_group(a, nullptr);
        enemy_ai_gone(a);
        fld<u8>(root, 0x94) = 0;   // 0x11c's count
        foe::actor_deactivate_c17_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
        foe::actor_sleep_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
        return at(root, 0x90);   // 0x11c
    case 0x3ec:
        if (!a->site) break;
        leave(h, self, msg);
        a->_78 = 2;
        return enemy1_start(e, h);
    case 0x3f4: {
        if (u32(a->target) != u32(msg->a)) break;
        CombatCtl* ctl = engine::vcall<CombatCtl*>(a->creature.get(), 12);
        if (ctl->playing && (u16(fld<be<u16>>(ctl->move.get(), 0xe)) & 0x60)) break;
        leave(h, self, msg);
        u32 next = 0;
        u8* g = enemy_ai_group(a);
        const s16 mode = a->tweaks->ai_mode;
        if (mode != kAiMode3 && mode != kAiMode4) {
            u8* m = nullptr;
            if (g) {
                const u32 team = u32(fld<be<u32>>(a->creature->instance.get(), 0xec)) ^ 1u;
                m = gowc::game::group_random_member(g, team != 0 ? 1u : 2u);
            }
            if (m)
                next = first_handle(fld<bep<u8>>(m, 4).get());
            else
                enemy_ai_patrol_off(a, 1);
        }
        enemy_ai_set_target(a, next);
        return enemy1_start(e, h);
    }
    case 0x402:
        leave(h, self, msg);
        enemy_ai_set_site(a, s32(u32(msg->a)));
        return enemy1_start(e, h);
    case 0x40a:
        leave(h, self, msg);
        enemy_ai_hit_move(a, s32(u32(msg->a)), s32(u32(msg->b)));
        return gone_to(0x78);   // 0x104
    case 0x3f1: {
        if (!a->site) break;
        const u32 d = u32(msg->d);
        u8* in = reinterpret_cast<u8*>(handle_instance(d));
        if ((u32(a->tweaks->flags) & 0x200) || !in || u32(a->target) == d) return nullptr;
        const u32 ours = u32(fld<be<u32>>(a->creature->instance.get(), 0xec)) & 1;
        if ((u32(fld<be<u32>>(in, 0xec)) & 1) == ours) return nullptr;   // the same team
        const s16 mode = a->tweaks->ai_mode;
        if (mode == kAiMode3 || mode == kAiMode4) enemy_ai_family_timer(a);
        enemy_ai_set_target(a, first_handle(in));
        return nullptr;
    }
    case 0x74:
        if (u32(st->_a0)) {
            if (u32(st->timer) != u32(msg->a)) break;
            leave(h, self, msg);
            a->_40 = 0;
            fld<be<f32>>(a->creature.get(), 0x158) = 1.0f;
            return gone_to(0x78);   // 0x104
        }
        if (u32(st->timer) != u32(msg->a)) break;
        a->_40 = 0;
        fld<be<f32>>(a->creature.get(), 0x158) = 1.0f;
        return nullptr;
    case 0x414:
        fld<be<f32>>(a->creature.get(), 0x158) = 0.01f;
        st->timer = engine::hfsm_timer_start(h, s32(u32(msg->a)));
        return nullptr;
    case 0x3f7:
        leave(h, self, msg);
        enemy_ai_set_target(a, 0);
        return enemy1_start(e, h);
    case 0x3f9:
        leave(h, self, msg);
        foe::actor_deactivate_c17_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
        foe::actor_sleep_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
        enemy_ai_think(a);
        return at(root, 0x70);   // 0xfc
    case 0x407: {
        if (!a->site) break;
        leave(h, self, msg);
        rope::Creature* c = a->creature.get();
        fld<be<f32>>(c, 0x158) = 1.0f;
        u8* x = fld<bep<u8>>(fld<bep<u8>>(c->instance.get(), 0xfc).get(), 0x88).get();
        fld<be<f32>>(x, 0x3c) = 1.0f;
        enemy_ai_stand(a);
        enemy_ai_set_target(a, 0);
        return at(root, 0x80);   // 0x10c
    }
    case 0x401: {
        leave(h, self, msg);
        enemy_ai_set_target(a, 0);
        const u32 k = u32(msg->a);
        a->_78 = s16(k);
        a->_1c = 0;
        if ((k & 0xffff) == 2 || (k & 0xffff) == 4) fld<be<s16>>(root, 10) = s16(u32(msg->b));   // root.point
        return enemy1_start(e, h);
    }
    default:
        break;
    }
    return to_parent(self, 0xc, h, msg);
}

// @gow1 003659b0  0xfc (asleep): 0x3fa wakes the AI (it starts as on entering); 0x405 leaves the group, the
// creature goes and the HFSM is 0x11c
HfsmState* enemy1_fc_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    Enemy1* e = self_of(h);
    EnemyAi* a = &e->ai;
    u8* root = reinterpret_cast<u8*>(static_cast<HfsmChildState*>(self)->parent.get());
    if (u16(msg->type) == 0x3fa) {
        leave(h, self, msg);
        return enemy1_start(e, h);
    }
    if (u16(msg->type) == 0x405) {
        leave(h, self, msg);
        enemy_ai_set_group(a, nullptr);
        enemy_ai_gone(a);
        fld<u8>(root, 0x94) = 0;   // 0x11c's count
        foe::actor_deactivate_c17_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
        foe::actor_sleep_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
        return at(root, 0x90);   // 0x11c
    }
    return to_parent(self, 4, h, msg);
}

// @gow1 00363ed4  leaving the path: kind 4 (a one-way path) turns into 0 (Static AI) or 1 (wander), flag 1
// cleared
void enemy1_path_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    EnemyAi* a = &self_of(h)->ai;
    if (s16(a->_78) == 4) {
        a->_78 = s16(a->tweaks->ai_mode) == kAiModeStatic ? 0 : 1;
        a->flags = u32(a->flags) & ~1u;
    }
    exit_parent(self, 4, next, h, msg);
}

// @gow1 00363df0  leaving the fight: its slot freed, no target
void enemy1_fight_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    EnemyAi* a = &self_of(h)->ai;
    free_slot(a);
    enemy_ai_set_target(a, 0);
    exit_parent(self, 8, next, h, msg);
}

// @gow1 00363d38 @gow2-open 003a9a04  leaving 0xe8: its timer stopped
void enemy1_e8_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    auto* st = static_cast<Enemy1DataState*>(self);
    if (s32(u32(st->data)) != -1) engine::hfsm_timer_stop(h, s32(u32(st->data)));
    st->data = 0xffffffffu;
    exit_parent(self, 8, next, h, msg);
}

// @gow1 00363c9c  leaving 0xf4: its slot freed
void enemy1_f4_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    free_slot(&self_of(h)->ai);
    exit_parent(self, 4, next, h, msg);
}

// @gow1 00363be0  leaving 0xfc: the creature woken
void enemy1_fc_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    EnemyAi* a = &self_of(h)->ai;
    engine::actor_wake(a->creature.get());
    foe::actor_activate_c17_tree(reinterpret_cast<engine::Actor*>(a->creature.get()));
    exit_parent(self, 4, next, h, msg);
}

// @gow1 00363f80 @gow2-open 003aff00  0x11c: after five ticks the instance is told it was used
HfsmState* enemy1_11c_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    if (u16(msg->type) != 100) return to_parent(self, 8, h, msg);
    auto* st = static_cast<Enemy1DataState*>(self);
    u8& n = fld<u8>(st, 4);
    n = u8(n + 1);
    if (n > 4) game::hfsm_used_up(h);
    return nullptr;
}

static const HfsmStateVt k_enemy1_root_vt = {enemy1_root_handle, enemy1_exit_none};        // @gow1 004d2fa0
static const HfsmStateVt k_enemy1_wait_vt = {enemy1_wait_handle, enemy1_wait_exit};            // @gow1 004d2fb0
static const HfsmStateVt k_enemy1_intro_vt = {enemy1_intro_handle, enemy1_intro_exit};           // @gow1 004d2fc0
static const HfsmStateVt k_enemy1_patrol_vt = {enemy1_patrol_handle, enemy1_child_exit};    // @gow1 004d2fd0
static const HfsmStateVt k_enemy1_guard_vt = {enemy1_guard_handle, enemy1_child_exit};     // @gow1 004d2fe0
static const HfsmStateVt k_enemy1_wander_vt = {enemy1_wander_handle, enemy1_child_exit};    // @gow1 004d2ff0
static const HfsmStateVt k_enemy1_path_vt = {enemy1_path_handle, enemy1_path_exit};            // @gow1 004d3000
static const HfsmStateVt k_enemy1_fight_vt = {enemy1_fight_handle, enemy1_fight_exit};   // @gow1 004d3010
static const HfsmStateVt k_enemy1_e0_vt = {enemy1_e0_handle, enemy1_child_exit};        // @gow1 004d3020
static const HfsmStateVt k_enemy1_e8_vt = {enemy1_e8_handle, enemy1_e8_exit};              // @gow1 004d3030
static const HfsmStateVt k_enemy1_f4_vt = {enemy1_f4_handle, enemy1_f4_exit};              // @gow1 004d3040
static const HfsmStateVt k_enemy1_fc_vt = {enemy1_fc_handle, enemy1_fc_exit};              // @gow1 004d3050
static const HfsmStateVt k_enemy1_104_vt = {enemy1_104_handle, enemy1_child_exit};       // @gow1 004d3060
static const HfsmStateVt k_enemy1_10c_vt = {enemy1_10c_handle, enemy1_child_exit};       // @gow1 004d3070
static const HfsmStateVt k_enemy1_114_vt = {enemy1_114_handle, enemy1_child_exit};       // @gow1 004d3080
static const HfsmStateVt k_enemy1_11c_vt = {enemy1_11c_handle, enemy1_data_child_exit};  // @gow1 004d3090

// ---------------------------------------------------------------------------------------------------------
// the behaviour

HfsmState* enemy1_enter(Behaviour* b, Hfsm* h, HfsmMsg* msg);
void enemy1_destruct(Behaviour* b);
void enemy1_destroy(Behaviour* b);
static const BehaviourVt k_enemy1_behaviour_vt = {enemy1_destruct, enemy1_destroy, enemy1_enter};   // @gow1 004d2f68

// @gow1 00364844
void enemy1_destruct(Behaviour* b) {
    b->vt = &k_enemy1_behaviour_vt;
    enemy_ai_destruct(&static_cast<Enemy1*>(b)->ai);
    b->vt = &engine::g_behaviour_base_vt;
}

// @gow1 003648d8
void enemy1_destroy(Behaviour* b) {
    enemy1_destruct(b);
    mem::free(b);
}

// @gow1 000df5c0  Enemy1's behaviour-type create slot
void* enemy1_create(behavior::BehaviorType*) {
    auto* e = static_cast<Enemy1*>(mem::heap_alloc(mem::heap_current(), sizeof(Enemy1), 0x10));
    e->vt = &k_enemy1_behaviour_vt;
    enemy_ai_construct(&e->ai);
    e->root.vt = &k_enemy1_root_vt;
    e->wait.vt = &k_enemy1_wait_vt;
    e->wait.parent = &e->root;
    e->intro.vt = &k_enemy1_intro_vt;
    e->intro.parent = &e->wait;
    e->patrol.vt = &k_enemy1_patrol_vt;
    e->patrol.parent = &e->wait;
    e->guard.vt = &k_enemy1_guard_vt;
    e->guard.parent = &e->patrol;
    e->wander.vt = &k_enemy1_wander_vt;
    e->wander.parent = &e->patrol;
    e->path.vt = &k_enemy1_path_vt;
    e->path.parent = &e->patrol;
    e->fight.vt = &k_enemy1_fight_vt;
    e->fight.parent = &e->wait;
    e->fight_e0.vt = &k_enemy1_e0_vt;
    e->fight_e0.parent = &e->fight;
    e->fight_e8.vt = &k_enemy1_e8_vt;
    e->fight_e8.parent = &e->fight;
    e->fight_f4.vt = &k_enemy1_f4_vt;
    e->fight_f4.parent = &e->fight;
    e->s_fc.vt = &k_enemy1_fc_vt;
    e->s_fc.parent = &e->root;
    e->s_104.vt = &k_enemy1_104_vt;
    e->s_104.parent = &e->root;
    e->s_10c.vt = &k_enemy1_10c_vt;
    e->s_10c.parent = &e->root;
    e->s_114.vt = &k_enemy1_114_vt;
    e->s_114.parent = &e->root;
    e->s_11c.vt = &k_enemy1_11c_vt;
    e->s_11c.parent = &e->root;
    return e;
}

// @gow1-inline 000df7f4  (also 0x3659b0) the AI starts: the wait timer (2 s), then the opening move if one is
// pending and the combat file has it, else the first state of the patrol kind
HfsmState* enemy1_start(Enemy1* e, Hfsm* h) {
    EnemyAi* a = &e->ai;
    e->wait._a0 = 0;
    e->wait.timer = engine::hfsm_timer_start(h, 2000);
    Enemy1Root* root = e->wait.parent.get();
    if (root->intro_pending && s32(root->intro_move) != -1) {
        root->intro_pending = 0;
        CombatCtl* ctl = engine::vcall<CombatCtl*>(a->creature.get(), 12);
        Enemy1Root* r = e->intro.parent->parent.get();
        const bool found = game::combat_file_link(ctl->combat_file.get(), u16(s32(r->intro_move))) != nullptr;
        e->intro.playing = found;
        if (found) {
            game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(ctl), s16(s32(r->intro_move)));
            combat_play_queued(ctl);
            a->_40 = 1;
        }
        e->intro.parent->parent->intro_move = -1;
        return &e->intro;
    }
    if (s16(a->tweaks->ai_mode) == kAiModeIdle) return &e->wait;
    switch (s16(a->_78)) {
    case 0:
        a->mode = 4;
        return &e->guard;
    case 5:
        return &e->patrol;
    case 2:
    case 4: {
        s16 p = -1;
        if (u32(a->_1c) != 0 || (p = s16(static_cast<Enemy1Wait*>(e->patrol.parent.get())->parent->point)) >= 0)
            enemy_ai_patrol_from(a, p);
        if (s16(a->_78) == 4) a->flags = u32(a->flags) | 1;
        return &e->path;
    }
    case 1:
        enemy_ai_patrol_off(a, 0);
        enemy_ai_wander(a);
        return &e->wander;
    default:
        return &e->wait;
    }
}

// @gow1 000df7f4  the AI made from the behaviour data; the opening move (if the combat file has it) plays
// first, else the patrol kind picks the first state (a 2 s timer runs in the wait state)
HfsmState* enemy1_enter(Behaviour* b, Hfsm* h, HfsmMsg*) {
    auto* e = static_cast<Enemy1*>(b);
    EnemyAi* a = &e->ai;
    const Enemy1Data* d = enemy1_data(h);
    enemy_ai_init(a, &h->obj, s16(d->site), s16(d->ai1_ref), s16(d->stance_a0));
    a->_78 = s16(enemy1_data(h)->kind);
    rope::creature_set_mode(a->creature.get(), enemy1_data(h)->mode);
    const s16 intro = s16(enemy1_data(h)->intro_move);
    e->root.intro_move = intro;
    engine::Instance* owner = h->obj.owner.get();
    if (intro == -1) {
        fld<be<s32>>(owner, 0xf8) = -1;
    } else {
        engine::actor_wake(a->creature.get());
        fld<be<s32>>(owner, 0xf8) = 0;
        a->_82 = 1;
    }
    if (s16(enemy1_data(h)->health) >= 0)
        engine::actor_set_164(a->creature.get(), f32(s32(s16(enemy1_data(h)->health))));
    const s16 point = s16(enemy1_data(h)->point);
    e->root.intro_pending = 1;
    e->root.point = point;
    a->flags = u32(a->flags) & ~1u;
    if (s16(enemy1_data(h)->kind) == 5) {
        engine::InstanceEvent m{};
        m.type = 0x407;
        engine::message_post(g_006cffd0[0x15].get(), owner, &m);
        a->_78 = 0;
    }
    return enemy1_start(e, h);
}

// ---------------------------------------------------------------------------------------------------------
// the behaviour type's slots (its table 0x4d2f80 is game_behaviour_types.cpp's; the destructors' store of it
// before the base destructor's own is dead and left out)

// @gow1 00363718
void enemy1_type_destruct(behavior::BehaviorType* t) { behavior::destruct(t); }

// @gow1 0036488c
void enemy1_type_destroy(behavior::BehaviorType* t) {
    behavior::destruct(t);
    mem::pool_free(behavior::g_registry.factory_pool.get(), t);
}

// @gow1 00363318  (the Creator type's destroy; table 0x4d2f28)
void creator_type_destroy(behavior::BehaviorType* t) {
    behavior::destruct(t);
    mem::pool_free(behavior::g_registry.factory_pool.get(), t);
}

}  // namespace gowc::foe
