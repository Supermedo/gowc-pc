// SuperMedo God of War Collection PC - decompiled GOW1: SCR_Teleport and SCR_RegenHealthBar (0xe12bc-0xe262c,
// ). The regen bar: after the template's "No Regen Time" the command's creature heals by "Regen Speed"
// a second (with the "Regen Sound" playing, its pitch following the health, and the "Regen Effect" played
// through SCR_PlayEffect) up to "Health Max Pct" of its maximum, its enemy meter glowing while it does; then
// the "End Effect" plays and the command ends.
//
// The command's words: +0x60 the creature's handle, +0x68 the RegenBar template reference, +0x6c the sound
// object (class 26), +0x4c the effect command (SCR_PlayEffect's handle object).
#include <cmath>
#include <cstdio>
#include "gow1/foe/foe.h"
#include "gow1/foe/combat_ctl.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/game/actor.h"
#include "gow1/game/c4_handle.h"
#include "gow1/game/game_object.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/vfs.h"

extern "C" {
// not decompiled yet
extern gowc::be<gowc::u32> g_0053b080;      // the game flow state (0xb: playing)
extern gowc::be<gowc::f32> g_0052b750;      // the frame time

gowc::bep<gowc::vfs::TweakTemplate> g_regen_bar_template;   // @gow1 00561e8c the RegenBar template
gowc::be<gowc::f32> g_regen_bar_waited;                   // @gow1 00561e90 the time since the regen bar began
}

namespace gowc::game {
extern mem::Pool* g_archer_shoot_pool;   // 0x561e88 behaviours.cpp: really the RegenBar instances' pool
}
namespace gowc::engine {
struct C26Obj;
void c26_obj_stop(C26Obj* o);                     // 0x1b04a0 level_sets.cpp
void c26_obj_play(C26Obj* o, u32 sound);          // 0x1af2f0 level_sets.cpp
void actor_set_164(Actor* a, f32 v);              // 0x5f8bc
}

namespace gowc::foe {

using engine::Actor;
using engine::C4Obj;
using engine::ObjClass;
using engine::ObjHdr;
using engine::vcall;

namespace {
template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// the RegenBar template's fields
struct RegenBar {
    u8 _00[0x14];
    be<f32> speed;          // 0x14 "Regen Speed" (health a second)
    be<f32> wait;           // 0x18 "No Regen Time"
    be<f32> max_pct;        // 0x1c "Health Max Pct"
    be<u32> sound;          // 0x20 "Regen Sound" (a name hash)
    be<s16> effect;         // 0x24 "Regen Effect" (a PlayFX reference, -1: none)
    be<s16> end_effect;     // 0x26 "End Effect"
};

RegenBar* tmpl_of(C4Obj* o) {
    return reinterpret_cast<RegenBar*>(vfs::template_instance(g_regen_bar_template.get(), s32(fld<be<u32>>(o, 0x68)), true));
}

game::Game* game_obj() { return ptr<game::Game>(gowc::addr_of(gowc::game::g_game_statics.game.get())); }

// the creature's enemy meter (its listener's +0x20 record, +0x97)
s32 meter_index(Actor* a) {
    u8* rec = fld<bep<u8>>(a->listener.get(), 0x20).get();
    return s8(rec[0x97]);
}

// the type state (the effect command) told to end
void end_effect(C4Obj* o) {
    if (auto* t = static_cast<ObjHdr*>(o->type_state.get())) {
        t->state = u16(t->state) | 3;
        o->type_state = nullptr;
    }
}

// a SCR_PlayEffect command for `fx` on the creature (in the creature's level, pushed when it is not the
// current one); 0: SCR_PlayEffect is not registered
C4Obj* play_effect(C4Obj* o, Actor* a, s16 fx) {
    void* cb = engine::find_named("SCR_PlayEffect");
    if (!cb) return nullptr;
    ObjClass* c1 = g_006cffd0[1];
    u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<ObjHdr*>(a->instance.get())));
    auto* level = fld<bep<ObjClass>>(lvl, 0x88).get();
    ObjClass* world = engine::world_class();
    const bool push = world->vt->slot_48(world) != addr_of(level);
    if (push) {
        ObjClass* lc = engine::obj_class_of(&level->hdr);
        lc->vt->slot_40(lc, &level->hdr);
    }
    game::C4HandleDef def;
    game::c4_handle_def_init(&def, 0x1000, 0, 0, 0, cb, nullptr, nullptr, 0, 0);
    ObjClass* c4 = g_006cffd0[4];
    auto* h = static_cast<C4Obj*>(c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def)));
    if (def.buf) mem::free_checked(def.buf.get());
    fld<be<u32>>(h, 0x60) = u32(fld<be<u32>>(o, 0x60));
    fld<be<u32>>(h, 0x64) = 0;
    fld<be<u32>>(h, 0x68) = u32(s32(fx));
    ObjClass* hc = engine::obj_class_of(h);
    hc->vt->activate(hc, h);
    if (push) world->vt->slot_44(world);
    return h;
}

void regen_bar_run(C4Obj* o);
void regen_bar_heal(C4Obj* o);
void regen_bar_release(C4Obj* o);
}  // namespace

// The HUD's enemy meter `i` raised (or pulsed when it is up) and its state set to `v` (Game::vars 5..7
// EnemyState_Value1..3, 137..139 EnemyState_Event1..3, +0x1590 the meters shown). Only meters 0..2 have an
// event; any other index uses meter 3's words (NB its "shown" word is past the three).
void enemy_meter_set(game::Game* g, s32 i, u32 v) {
    be<u32>& shown = fld<be<u32>>(g, 0x1590 + 4 * i);
    constexpr u32 kValue = 5, kEvent = 137;
    if (u32(shown) == 1) {
        if (i >= 0 && i <= 2) {
            g->vars[kEvent + i] = 2;
            game::game_prompts_redraw(g);
        }
    } else {
        g->vars[kEvent + (i == 0 ? 0 : i == 1 ? 1 : 2)] = 1;
        shown = 1;
        game::game_prompts_redraw(g);
    }
    g->vars[kValue + (i == 0 ? 0 : i == 1 ? 1 : 2)] = v;
}

// @gow1 000e12bc  a RegenBar template instance freed
void regen_bar_free(void* p) { mem::pool_free(game::g_archer_shoot_pool, p); }

// @gow1 000e12ec  a RegenBar template instance (0x28 bytes; the pool made on first use)
void* regen_bar_alloc() {
    if (!game::g_archer_shoot_pool) game::g_archer_shoot_pool = vfs::pool_for(0x28);
    return mem::pool_alloc(game::g_archer_shoot_pool);
}

namespace {

// @gow1 000e1368  (C4Obj::release) the regen ends: the creature's move ends (unless one still waits); the
// sound stopped and destroyed; a creature below its regen maximum is raised to it and its meter shows 2;
// the effect command ends
void regen_bar_release(C4Obj* o) {
    auto* a = reinterpret_cast<Actor*>(cmd_obj(o));
    if (a) {
        RegenBar* t = tmpl_of(o);
        auto* snd = ptr<ObjHdr>(u32(fld<be<u32>>(o, 0x6c)));
        u8* ctl = vcall<u8*>(a, 12);
        foe::combat_cmd_remove(foe::combat_ctl(ctl), o);
        if (foe::combat_cmd_find_like(foe::combat_ctl(ctl), o, 6) != 0) {
            o->type_state = nullptr;
            return;
        }
        if (snd) {
            engine::c26_obj_stop(reinterpret_cast<engine::C26Obj*>(snd));
            ObjClass* c = engine::obj_class_of(snd);
            c->vt->deactivate(c, snd);
            c = engine::obj_class_of(snd);
            c->vt->destroy(c, snd);
        }
        const f32 top = f32(a->_168) * f32(t->max_pct);
        if (f32(a->_164) < top) {
            engine::actor_set_164(a, top);
            const s32 i = meter_index(a);
            if (s32(g_0053b080) == 0xb) enemy_meter_set(game_obj(), i, 2);
        }
    }
    end_effect(o);
}

// @gow1 000e1c80  (C4Obj::run) waiting out "No Regen Time"; then the regen begins: the sound (class 26) made
// and "Regen Sound" played, the meter glows (1), the "Regen Effect" started, the heal 0xe2194 runs
void regen_bar_run(C4Obj* o) {
    RegenBar* t = tmpl_of(o);
    const f32 waited = g_regen_bar_waited;
    if (f32(t->wait) > waited) {
        g_regen_bar_waited = waited + f32(g_0052b750);
        return;
    }
    auto* a = reinterpret_cast<Actor*>(cmd_obj(o));   // NB not checked below
    engine::C26Def def;
    engine::c26_def_init_empty(&def);
    ObjClass* dc = g_006cffd0[engine::obj_class(def.id)];
    ObjHdr* snd = dc->vt->create(dc, &def);
    ObjClass* sc = engine::obj_class_of(snd);
    sc->vt->activate(sc, snd);
    if (u32 name = t->sound) {
        if (void* s = engine::find_hashed(name)) engine::c26_obj_play(reinterpret_cast<engine::C26Obj*>(snd), addr_of(s));
    }
    const s32 i = meter_index(a);
    if (s32(g_0053b080) == 0xb) enemy_meter_set(game_obj(), i, 1);
    if (s16(t->effect) > -1) {
        if (C4Obj* fx = play_effect(o, a, t->effect)) o->type_state = fx;
    }
    fld<be<u32>>(o, 0x6c) = addr_of(snd);
    o->run = regen_bar_heal;
}

// @gow1 000e2194  (C4Obj::run) the heal: +0x164 grows by "Regen Speed" a second, the sound's pitch follows
// health / maximum (* 32767 - 32768); at the maximum the meter shows 2, the sound stops, the effect command
// ends, the "End Effect" plays and the command ends (delay -1)
void regen_bar_heal(C4Obj* o) {
    auto* a = reinterpret_cast<Actor*>(cmd_obj(o));   // NB not checked
    RegenBar* t = tmpl_of(o);
    void* snd = ptr<void>(u32(fld<be<u32>>(o, 0x6c)));
    engine::actor_set_164(a, std::fmaf(t->speed, f32(g_0052b750), a->_164));
    const f32 frac = f32(a->_164) / (f32(a->_168) * f32(t->max_pct));
    engine::c26_obj_set_pitch(snd, s32(std::fmaf(frac, 32767.0f, -32768.0f)));
    if (f32(a->_164) < f32(a->_168) * f32(t->max_pct)) return;
    const s32 i = meter_index(a);
    if (s32(g_0053b080) == 0xb) enemy_meter_set(game_obj(), i, 2);
    engine::c26_obj_stop(static_cast<engine::C26Obj*>(snd));
    end_effect(o);
    if (s16(t->end_effect) > -1) {
        if (C4Obj* fx = play_effect(o, a, t->end_effect)) o->type_state = fx;
    }
    o->delay = -1;
}

}  // namespace

// @gow1 000e16c0  SCR_Teleport: the command's object moved to a random point of the nav mesh "Site<n>" (n the
// data word +0x6a), its transform's other rows kept (NB the handle is not checked)
void scr_teleport(C4Obj* o) {
    auto* a = reinterpret_cast<Actor*>(cmd_obj(o));
    char name[16];
    std::snprintf(name, sizeof name, "Site%d", int(u16(fld<be<u16>>(o, 0x6a))));
    const u32 mesh = addr_of(engine::waypoint_find(name));
    const u32 n = fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(ptr<u8>(mesh), 0x20))), 0x2c);
    const s32 tri = engine::rng_below(&engine::g_rng, n);
    engine::Vec4 p;
    engine::waypoint_point(&p, ptr<u8>(mesh), u16(tri));
    a->xf.m[12] = f32(p.x);
    a->xf.m[13] = f32(p.y);
    a->xf.m[14] = f32(p.z);
    a->xf.m[15] = 1.0f;
    o->delay = -1;
}

// @gow1 000e18b8  SCR_RegenHealthBar: the creature's move waits on the command; a command already waiting
// (kind 6) hands its state over (release, sound, effect, run, and its end), else the wait starts (0xe1c80)
void scr_regen_health_bar(C4Obj* o) {
    auto* a = reinterpret_cast<Actor*>(cmd_obj(o));
    u8* ctl = vcall<u8*>(a, 12);
    foe::combat_cmd_add(foe::combat_ctl(ctl), o);
    if (auto* other = (foe::combat_cmd_find_like(foe::combat_ctl(ctl), o, 6))) {
        o->release = other->release;
        fld<be<u32>>(o, 0x6c) = u32(fld<be<u32>>(other, 0x6c));
        o->type_state = other->type_state;
        o->run = other->run;
        if (s16(other->delay) == -1) o->delay = -1;
    } else {
        g_regen_bar_waited = 0.0f;
        o->run = regen_bar_run;
        o->release = regen_bar_release;
    }
}

}  // namespace gowc::foe
