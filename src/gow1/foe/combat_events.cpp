// SuperMedo God of War Collection PC - decompiled GOW1: the move events of a creature's combat controller
// (the "CombatFile" unit 0xca234-0xd906c, layout in foe/combat_ctl.h). Every frame a move plays,
// 0xcfbb4 walks the move's event list: an event whose window (start..end of the move, 0..65535) holds the
// move's current point, whose condition holds, which wins its percent roll and whose difficulty is reached
// runs its action (fire an arrow, give orbs, play a sound, shake the camera, slow time, set controller flags,
// ...). Events that are not repeatable are remembered in the controller's `fired` mask until the move changes.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include "gow1/foe/combat_ctl.h"
#include "gow1/foe/spawn_handler.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/util_rng.h"
#include "gow1/game/actor.h"
#include "gow1/game/camera_target.h"
#include "gow1/game/hero_camera.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/arrow.h"
#include "gow1/orb/health_orb.h"
#include "gow1/render/screen_fade.h"
#include "gow1/render/video.h"
#include "gow1/rope/creature.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/game/script_entities.h"

extern "C" {
extern gowc::bep<void> g_0053a6b4;                                 // the object handle table
extern gowc::be<gowc::u32> g_player_obj;                           // the player object (player.cpp)
extern gowc::u8 g_0053aaa4[];                                      // the player's state (+0x7d: the difficulty)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b638;             // the Translate template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b614;             // the ArrowEmitter template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b63c;             // the OrbEmitter template
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a6a0;             // the TimeWarpBlur template
extern gowc::be<gowc::u32> g_hero_cam;                             // the hero camera (hero_camera.cpp)
extern gowc::be<gowc::f32> g_0052b750;                             // the frame's scaled step
extern gowc::be<gowc::f32> g_0050e86c;                             // the combat reach (0.5, in 16-unit steps)
// not decompiled yet
}

namespace gowc::engine {
struct C26Obj;
void c26_obj_play(C26Obj* o, u32 sound);              // 0x1af2f0 level_sets.cpp
void actor_show_circle(Actor* a, u32 on);             // 0x6112c actor.cpp
}
namespace gowc::game {
void camera_shake_start(u8* camera, s32 ref);         // 0x510e4 force_feedback.cpp
void rumble_start(s32 ref, u32 keep);                 // 0xb57f8 force_feedback.cpp
struct PlayerCtl; void player_rage_add(PlayerCtl* p, f32 v);   // 0x72168 player.cpp
struct TimeScale;
extern TimeScale g_time_scale;                        // 0x560a1c game_start.cpp: scale, timer, +8 a fade amount
}

namespace gowc::foe {

using engine::Actor;
using engine::Instance;
using engine::Mat4;
using engine::Vec4;
using engine::vcall;

namespace {

template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// the handle table entry of h (null: a stale or special handle): +0 the handle, +4 its instance, +8 its object
u8* handle_entry(u32 h) {
    if (h & 0xe0000000u) return nullptr;
    u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
    return u32(fld<be<u32>>(e, 0)) == h ? e : nullptr;
}

// a half-float field (no infinities: the exponent is rebased by 2^112)
f32 half(u16 h) {
    const u32 bits = (u32(h) << 16 & 0x80000000u) | (u32(h) << 13 & 0x0fffe000u);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}

// the mask bit of event i as the PPC's sld/srd give it (shift by the low 7 bits; 64 and up: none)
u64 event_bit(u32 i) {
    const u32 s = i & 0x7f;
    return s < 64 ? u64(1) << s : 0;
}

u8* player() { return ptr<u8>(u32(g_player_obj)); }
s32 frame_now() { return s32(render::g_video.frame); }

be<f32>& time_scale_field(u32 off) { return fld<be<f32>>(&game::g_time_scale, off); }

// the event at index i of the move's table
const CombatEvent* move_event(u8* move, u32 i) {
    u8* entry = move + u16(fld<be<u16>>(move, 0x0a)) + i * 4;
    return reinterpret_cast<const CombatEvent*>(entry + u16(fld<be<u16>>(entry, 0)));
}

// the combat controller of an actor (its vtable slot 12)
CombatCtl* combat_ctl_of(void* a) { return vcall<CombatCtl*>(a, 12); }

// the squared length of an object's +0x50 vector is within the reach (0.5 * 16 by default)
bool within_reach(u8* o) {
    const f32 y = fld<be<f32>>(o, 0x54), x = fld<be<f32>>(o, 0x50), z = fld<be<f32>>(o, 0x58);
    const f32 r = f32(g_0050e86c) * 16.0f;
    const f32 d = std::fmaf(z, z, std::fmaf(x, x, y * y));
    return !(d > r * r);
}

}  // namespace

// @gow1 000caf1c  the creature this controller is tied to (its handle +0x84), when that creature's own
// controller is tied back to the first live object of our instance's +0xf4 list (null otherwise)
Actor* combat_tied_creature(CombatCtl* c) {
    u8* e = handle_entry(c->tie);
    if (!e) return nullptr;
    auto* other = ptr<Actor>(u32(fld<be<u32>>(e, 8)));
    if (!other) return nullptr;
    CombatCtl* oc = combat_ctl_of(other);
    u32 first = 0;
    auto* head = ptr<engine::ObjLink>(u32(fld<be<u32>>(c->creature->instance.get(), 0xf4)));
    if (head) {
        for (engine::ObjLink* l = head->next.get(); l != head; l = l->next.get()) {
            const u32 v = fld<be<u32>>(l, 8);
            if (!(v & 0xe0000000u)) {
                first = v;
                break;
            }
        }
    }
    return first == u32(oc->tie) ? other : nullptr;
}

// @gow1 000c9a8c  one of the held objects came from event e
u32 combat_holds_event(CombatCtl* c, const CombatEvent* e) {
    engine::ObjLink* head = &c->held;
    for (engine::ObjLink* l = head->next.get(); l != head; l = l->next.get()) {
        u8* obj = ptr<u8>(u32(fld<be<u32>>(l, 8)));
        if (u32(fld<be<u32>>(obj, 0x64)) == addr_of(e)) return 1;
    }
    return 0;
}

// moved to src/engine/game/actor_fields.cpp (shared with GOW2): actor_add_164 0x5f8f0

// @gow1 00060020  the sound `hash` on the actor's body: from its level frame, else the global table
void actor_play_sound(Actor* a, u32 hash) {
    u32 s = engine::level_find_hash(static_cast<u8*>(a->frame.get()), hash);
    if (s == 0) s = addr_of(engine::c24_hashed_find_or_make(hash));
    if (s != 0) engine::c26_obj_play(reinterpret_cast<engine::C26Obj*>(a->body.get()), s);
}

// @gow1 00071a88  the player was hit: its streak cleared, its hit count up
void player_hit_count(void* p) {
    fld<be<u32>>(p, 0x6c) = 0;
    fld<be<s32>>(p, 0x64) = s32(fld<be<s32>>(p, 0x64)) + 1;
}

namespace {

// event 1: an arrow from the creature's ArrowEmitter entry `param` at its target (handle +0x80): an actor is
// aimed at half its height (and led by its velocity); anything else at its model's first part joint
void fire_arrow(CombatCtl* c, s32 param) {
    Actor* cr = c->creature;
    const u32 h = c->target;
    Actor* tgt = nullptr;
    f32 ax, ay, az, aw;   // the aim offset
    f32 lx = 0.0f, ly = 0.0f, lz = 0.0f, lw = 0.0f;   // the lead
    Instance* ti = nullptr;
    if (!(h & 0xe0000000u)) {
        u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
        if (u32(fld<be<u32>>(e, 0)) == h) tgt = ptr<Actor>(u32(fld<be<u32>>(e, 8)));
    }
    if (tgt) {
        const f32 ht = vcall<f32>(tgt, 23);
        ti = tgt->instance;
        const f32 zero = ht * 0.0f;
        ay = ht * 0.5f * 16.0f;
        ax = az = aw = zero * 0.5f * 16.0f;
        lx = tgt->vel.x;
        ly = tgt->vel.y;
        lz = tgt->vel.z;
        lw = tgt->vel.w;
    } else {
        // the creature's own forward (instance row 2, negated) unless the handle names an instance
        Instance* own = cr->instance;
        ax = -f32(own->local.m[8]);
        ay = -f32(own->local.m[9]);
        az = -f32(own->local.m[10]);
        aw = -f32(own->local.m[11]);
        u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
        if (u32(fld<be<u32>>(e, 0)) == h && u32(fld<be<u32>>(e, 4)) != 0) {
            ti = ptr<Instance>(u32(fld<be<u32>>(e, 4)));
            const u32 link = addr_of(ti->children[engine::child_slot(15)].get());
            u8* mo = link ? ptr<u8>(link - 0x14) : nullptr;    // NB not checked (the PS3 reads near 0)
            engine::Model* m = ti->model;
            const s32 j = s32(fld<be<s32>>(ptr<u8>(u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(mo, 0xe8))), 0))), 0x34));
            Mat4 w;
            if (u64(m->stamp) == u64(engine::g_xform_stamp)) w = m->world_joints.get()[j];
            else engine::model_joint_world(&w, m, j);
            ax = f32(w.m[12]) - f32(ti->local.m[12]);
            ay = f32(w.m[13]) - f32(ti->local.m[13]);
            az = f32(w.m[14]) - f32(ti->local.m[14]);
            aw = f32(w.m[15]) - f32(ti->local.m[15]);
        }
    }
    auto* em = reinterpret_cast<orb::ArrowEmitterTemplate*>(vfs::template_instance(g_0053b614.get(), u16(param), true));
    u8* lv = vcall<u8*>(g_006cffd0[1].get(), 20, cr->instance.get());
    auto* level = fld<bep<engine::ObjClass>>(lv, 0x88).get();
    orb::arrow_emitter_fire(em, level, cr->instance, ti, Vec4{ax, ay, az, aw}, Vec4{lx, ly, lz, lw}, -1);
}

// event 2: the creature's OrbEmitter entry `param` from half its height above it to its position
void give_orbs(CombatCtl* c, s32 param) {
    Actor* cr = c->creature;
    u32 no_weapon = 0;
    if (const u32 ent = addr_of(game::script_instance_handler(cr->instance)))
        no_weapon = u32(spawn_handler_count_reached(ptr<game::LevelScriptObj>(ent)));
    auto* em = reinterpret_cast<orb::OrbEmitterTemplate*>(vfs::template_instance(g_0053b63c.get(), u16(param), true));
    Instance* in = cr->instance;
    const f32 py = in->local.m[13], pw = in->local.m[15], pz = in->local.m[14], px = in->local.m[12];
    const f32 ht = vcall<f32>(cr, 23);
    const f32 zero = ht * 0.0f;
    const Vec4 at{px + zero, std::fmaf(ht, 8.0f, py), pz + zero, pw + zero};
    Instance* now = cr->instance;
    const Vec4 to{now->local.m[12], now->local.m[13], now->local.m[14], now->local.m[15]};
    orb::orb_emitter_spawn(em, in, at, to, no_weapon);
}

// a hit of `amount` on the controller's creature (events 10 and 48); a negative amount heals (+0x164)
void hit_self(CombatCtl* c, f32 amount) {
    if (!(amount >= 0.0f)) {
        actor_add_164(-amount, c->creature);
        return;
    }
    gowc::foe::combat_hit(gowc::foe::combat_ctl(c), amount, -1, -1, -1, Vec4{0.0f, 0.0f, 0.0f, 0.0f}, 0, 7);
}

}  // namespace

// @gow1 000cfbb4  the move's events at the move's current point (see the file comment)
void combat_events_update(CombatCtl* c) {
    u8* ev = c->eval;
    u8* clip = fld<bep<u8>>(ev, 0x3c).get();
    const f32 len = clip ? f32(fld<be<f32>>(clip, 0x1c)) : 0.0f;
    f32 t = f32(fld<be<f32>>(ev, 0xc)) / len;
    if (!(t > 0.0f)) t = 0.0f;
    else if (!(t < 1.0f)) t = 1.0f;

    // held objects whose event window has passed are let go
    engine::ObjLink* head = &c->held;
    for (engine::ObjLink* l = head->next.get(); l != head;) {
        engine::ObjLink* next = l->next.get();
        u8* obj = ptr<u8>(u32(fld<be<u32>>(l, 8)));
        auto* oe = ptr<const CombatEvent>(u32(fld<be<u32>>(obj, 0x64)));
        const bool keep = f32(u16(oe->start)) / 65535.0f <= t && f32(u16(oe->end)) / 65535.0f >= t;
        if (!keep) {
            auto& f = fld<be<u16>>(obj, 4);
            f = u16(f | 3);
            engine::ObjLink* prev = l->prev.get();
            prev->next = l->next;
            engine::ObjLink* n = l->next.get();
            l->next = nullptr;
            n->prev = prev;
            l->prev = nullptr;
            mem::pool_free(mem::g_heaps.pool_12.get(), l);
        }
        l = next;
    }

    Actor* tied = combat_tied_creature(c);
    if (tied && (u32(c->flags) & 4)) {
        CombatCtl* oc = combat_ctl_of(tied);
        oc->flags = u32(oc->flags) & ~0x4000u;
    }
    u8* move = c->move;
    c->flags = (u32(c->flags) & 0x5400u) | u32(fld<be<u32>>(c->combat_file.get(), 0x30));
    c->_1b0 = 0;
    c->event = nullptr;
    u8* pl = player();
    const u32 count = move[0x16];
    bool fade_set = false;     // event 11 gave a fade amount
    bool spawned = false;      // event 23 ran

    for (u32 i = 0; i < count; ++i) {
        const u64 mask = c->fired;
        {   // TEMP s68: every move event once (move, index, action) per creature mode
            static const bool lg = std::getenv("GOWC_HITLOG") != nullptr;
            static std::set<u64> seen;
            if (lg) {
                const CombatEvent* e0 = move_event(move, i);
                const s32 md = s16(vcall<u32>(c->creature->listener.get(), 3));
                const u64 key = (u64(u32(md) & 0xffff) << 40) | (u64(u32(s32(c->move_id)) & 0xffff) << 24) | (u64(i) << 16) | u64(u8(e0->action));
                if (seen.insert(key).second)
                    std::fprintf(stderr, "s68evt mode %d move %d i %u act %d cond %d flags %x win %u..%u param %d chance %d diff %d\n",
                                 md, s32(c->move_id), i, s32(e0->action), s32(e0->condition), u32(e0->flags),
                                 u32(u16(e0->start)), u32(u16(e0->end)), s32(s16(e0->param)), s32(e0->chance), s32(e0->difficulty));
            }
        }
        if (mask & event_bit(i)) continue;
        const CombatEvent* e = move_event(move, i);
        if (!(f32(u16(e->start)) / 65535.0f <= t)) continue;
        if (!(f32(u16(e->end)) / 65535.0f >= t)) continue;

        // the condition (mark: the event runs once per move)
        bool mark = false;
        switch (e->condition) {
        case 0:   // always
            mark = true;
            break;
        case 1:   // the stamp +0xa4 was last frame (every frame it holds)
            if (s32(c->_a4) + 1 != frame_now()) continue;
            break;
        case 2:   // the same, once
            if (s32(c->_a4) + 1 != frame_now()) continue;
            mark = true;
            break;
        case 3:   // the stamp +0xa0 was last frame
            if (s32(c->_a0) + 1 != frame_now()) continue;
            break;
        case 4: { // +0xa4 last frame and the record `slot` names the player's creature
            if (s32(c->_a4) + 1 != frame_now()) continue;
            const u32 h = *ptr<be<u32>>(addr_of(c) + 0xa4 + u32(s32(c->slot) * 8));
            u32 obj = 0;
            if (u8* he = handle_entry(h)) obj = fld<be<u32>>(he, 8);
            if (u32(fld<be<u32>>(pl, 4)) != obj) continue;   // NB the player is not checked
            break;
        }
        case 5:   // the stamp +0xa8 was last frame
            if (s32(c->_a8) + 1 != frame_now()) continue;
            break;
        case 6:   // the creature is out of +0x164 (once)
            if (f32(c->creature->_164) > 0.0f) continue;
            mark = true;
            break;
        default:
            break;
        }
        if (mark) c->fired = mask | event_bit(i);

        // the roll and the difficulty
        const s8 chance = e->chance;
        if (chance < s8(engine::rng_below(&engine::g_rng, 100))) continue;
        if (s32(g_0053aaa4[0x7d]) < s32(e->difficulty)) continue;
        s16 param = e->param;
        if (e->flags & 1) {
            auto* tr = static_cast<orb::TranslateTemplate*>(vfs::template_instance(g_0053b638.get(), u16(param), true));
            const s32 k = s16(vcall<u32>(c->creature->listener.get(), 4));
            param = orb::translate_template(tr, k);
        }
        if (param == -1) continue;
        if (e->flags & 2) {
            // only while the creature's foe (slot 13: +0xc and +0x40 objects) is within reach
            if (u8* f = vcall<u8*>(c->creature.get(), 13)) {
                if (u8* a = ptr<u8>(u32(fld<be<u32>>(f, 0xc)))) {
                    if (!within_reach(a)) continue;
                }
                if (u8* b = ptr<u8>(u32(fld<be<u32>>(f, 0x40)))) {
                    if (!within_reach(b)) continue;
                }
            }
        }
        if (e->action > 48) continue;
        Actor* cr = c->creature;
        auto* crc = reinterpret_cast<rope::Creature*>(cr);
        const u64 bit = event_bit(i);
        auto rearm = [&] { c->fired = u64(c->fired) & ~bit; };
        auto set_flags = [&](u32 f) {
            c->flags = u32(c->flags) | f;
            rearm();
        };
        auto mark_tied = [&] {
            // flags 4: the tied creature's controller gets 0x4000
            if (tied) {
                CombatCtl* oc = combat_ctl_of(tied);
                oc->flags = u32(oc->flags) | 0x4000u;
            }
            rearm();
        };
        switch (e->action) {
        case 0:
        case 39:
            break;
        case 1:
            fire_arrow(c, param);
            break;
        case 2:
            give_orbs(c, param);
            break;
        case 3:
            actor_play_sound(cr, e->hash);
            break;
        case 4: {
            engine::InstanceEvent m{};
            m.type = 0x3fe;
            m.a = u32(s32(param));
            engine::message_post(g_006cffd0[21].get(), cr->instance.get(), &m);
            break;
        }
        case 5:
            if (pl) game::camera_shake_start(ptr<u8>(u32(g_hero_cam)), param);
            break;
        case 6:
            if (pl) game::rumble_start(param, 0);
            break;
        case 7:
            time_scale_field(4) = half(e->arg_b);   // the slow-down's timer
            time_scale_field(0) = half(e->arg_a);   // and its scale
            break;
        case 8:
            combat_event_script(c, e->hash, e, param);
            break;
        case 9:
            c->flags = u32(c->flags) | 2;
            rearm();
            if (u8* o = vcall<u8*>(cr, 15)) o[0x1a] |= 1;
            break;
        case 10:
            hit_self(c, half(e->arg_a));
            break;
        case 11:
            if (pl) {
                fade_set = true;
                time_scale_field(8) = half(e->arg_a);
                rearm();
            }
            break;
        case 12:
            set_flags(0x40);
            break;
        case 13:
            creature_joint_fx_hash(cr, e->hash, -1);
            break;
        case 14:
            c->_30 = half(e->arg_a);
            c->_34 = half(e->arg_b);
            break;
        case 15:
            set_flags(1);
            break;
        case 16: {
            u8* tw = reinterpret_cast<u8*>(vfs::template_instance(g_0053a6a0.get(), u16(param), true));
            render::fade_start(reinterpret_cast<const render::FadeKeys*>(tw + 0x14));
            break;
        }
        case 17:
            set_flags(8);
            break;
        case 18:
            set_flags(0x10);
            break;
        case 19:
            c->flags = u32(c->flags) | 4;
            mark_tied();
            break;
        case 20:
            c->_1b0 = param;
            rearm();
            break;
        case 21:
            if (pl) game::player_rage_add(reinterpret_cast<game::PlayerCtl*>(pl), half(e->arg_a));
            break;
        case 22:
            c->flags = u32(c->flags) | 0x24;
            mark_tied();
            break;
        case 23:
            rearm();
            spawned = true;
            combat_event_camera(c, e);
            break;
        case 24:
            c->event = e;
            rearm();
            break;
        case 25:
            if (pl) player_hit_count(pl);
            break;
        case 26:
            engine::actor_show_circle(cr, 0);
            break;
        case 27:
            engine::actor_show_circle(cr, 1);
            break;
        case 28:
            if (pl) fld<be<u32>>(pl, 0xc) = u32(fld<be<u32>>(pl, 0xc)) | 4;
            rearm();
            break;
        case 29: {
            const s32 k = c->slot;
            if (k <= 0) break;
            u8* he = handle_entry(*ptr<be<u32>>(addr_of(c) + 0xa4 + u32(k * 8)));
            if (!he) break;
            if (Actor* o = ptr<Actor>(u32(fld<be<u32>>(he, 8)))) actor_play_sound(o, e->hash);
            break;
        }
        case 30:
            set_flags(0x80);
            break;
        case 31: {
            // the creature's maximum health (an integer, low 16 bits), its health set again
            const s32 v = s32(half(e->arg_a));
            const f32 h = crc->health;
            crc->health_max = f32(u16(u32(v)));
            rope::creature_set_health(h, crc);
            break;
        }
        case 32:
            crc->aim_to = half(e->arg_a);
            rearm();
            break;
        case 33:
            if (half(e->arg_b) <= f32(c->_1b4)) {
                c->flags = u32(c->flags) | 0x400;
            } else {
                c->flags = (u32(c->flags) | 0x100) & ~0x400u;
                rearm();
            }
            break;
        case 34:
            if (half(e->arg_a) > 0.0f) crc->flags = u32(crc->flags) | 0x04000000u;
            else crc->flags = u32(crc->flags) & ~0x04000000u;
            break;
        case 35:
            fld<be<f32>>(cr->listener.get(), 0x60) = half(e->arg_a);
            break;
        case 36:
            fld<be<f32>>(cr->listener.get(), 0x64) = half(e->arg_a) > 0.0f ? 1.0f : 0.0f;
            break;
        case 37:
            rope::creature_rope_let_go(crc, 1);
            break;
        case 38:
            set_flags(0x200);
            break;
        case 40:
            // a sound effect (SCR_Sound) unless one from this event is still held
            if (combat_holds_event(c, e) == 0) combat_event_script(c, engine::name_hash("SCR_Sound", 0), e, param);
            rearm();
            break;
        case 41:
            creature_joint_fx_hash(cr, e->hash, 0);
            break;
        case 42:
        case 43:
        case 44:
            creature_joint_fx_hash(cr, e->hash, e->action - 41);
            break;
        case 45:
        case 46:
        case 47:
            creature_material_sound(cr, e->hash, e->action - 41);
            break;
        case 48:
            hit_self(c, f32(s32(param)));
            break;
        }
    }

    if (c->held_def && !spawned) {
        engine::instance_def_release(c->held_def.get());
        game::cam_focus_set(&game::g_cam_focus, nullptr);
        c->held_def = nullptr;
    }
    if (fade_set && !spawned) game::hero_cam_set_fade(time_scale_field(8));
    if (u32(c->flags) & 0x100) c->_1b4 = f32(c->_1b4) + f32(g_0052b750);
    else c->_1b4 = 0.0f;
}

}  // namespace gowc::foe
