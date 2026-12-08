// SuperMedo God of War Collection PC - decompiled GOW1: SCR_GrowTimer (0xe302c-0xe41a0): a young
// creature (the Cerberus pups) grows into its adult. The command spawns a timer command (run 0xe3d64) that waits
// "ChangeTime" + rng * "ChangeWindow" seconds, has the adult ("Adult Entity Name") ready (spawned inactive)
// and, from "FX Start Time" before the change, plays "FX Name" on the pup with its rate rising from
// "FX Start Mod" to 1; at zero the pup plays its "Transform Move" and 0xe41a0 does the change: the pup
// swells by "Adult Scale" as the move plays and near its end is replaced by a fresh adult.
// The timer ends (and kills the effect) when the pup's first child object (its handle at +0x64) is gone.
#include <cmath>
#include "gow1/foe/spawn_handler.h"
#include "gow1/foe/actor_util.h"
#include "gow1/foe/foe.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/util_rng.h"
#include "gow1/game/actor.h"
#include "gow1/game/c4_handle.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/effect_handle.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/vfs.h"
#include "gow1/engine/instance.h"
#include "gow1/game/combat_ctl.h"

extern "C" {
// not decompiled yet
extern gowc::bep<void> g_0053a6b4;                                 // the object handle table
extern gowc::bep<gowc::engine::C4Obj> g_00698640;                  // the class-4 object being run
extern gowc::bep<gowc::vfs::TweakTemplate> g_00535134;             // the AI1 template
extern gowc::bep<gowc::vfs::TweakTemplate> g_00561eb0;             // the GrowChar template (script_commands.cpp)
extern gowc::be<gowc::f32> g_0052b750;                             // the frame time

gowc::bep<gowc::mem::Pool> g_grow_timer_pool;                             // @gow1 00561eac the grow timers' pool
}

namespace gowc::game {
extern mem::Pool* g_balance_meter_pool;   // 0x561ea8 behaviours.cpp: the GrowChar instances' pool
u8* level_perm_or_innermost();           // 0x36de8 level_loader.cpp
}

namespace gowc::foe {

using engine::C4Obj;
using engine::ObjClass;
using engine::ObjHdr;
using engine::vcall;

namespace {
template <class T>
T& fld(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }

// the GrowChar template's fields
struct GrowChar {
    u8 _00[0x14];
    be<f32> change_time;     // 0x14 "ChangeTime" (10)
    be<f32> change_window;   // 0x18 "ChangeWindow" (5)
    be<f32> fx_start_mod;    // 0x1c "FX Start Mod" (0.25)
    be<f32> fx_start_time;   // 0x20 "FX Start Time" (2)
    be<f32> adult_scale;     // 0x24 "Adult Scale" (3)
    u8 transform_move;       // 0x28 "Transform Move"
    char adult_name[0x18];   // 0x29 "Adult Entity Name" ("GrowAdult")
    char fx_name[0x18];      // 0x41 "FX Name" ("goCerGrow")
};

// a grow timer's state (0x10 bytes, g_grow_timer_pool)
struct GrowState {
    be<f32> timer;           // 0x0 seconds to the change
    bep<GrowChar> tmpl;      // 0x4
    bep<ObjHdr> adult;       // 0x8 the adult, spawned inactive
    be<u32> effect;          // 0xc the effect's handle
};
static_assert(sizeof(GrowState) == 0x10);

// a handle's table entry {handle, instance, object}; null when the entry is another handle's (NB without
// the high-bit check of handle_obj)
u8* handle_entry(u32 h) {
    const u32 e = addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12;
    return u32(*ptr<be<u32>>(e)) == h ? ptr<u8>(e) : nullptr;
}
u8* entry_obj(u32 h) {
    u8* e = handle_entry(h);
    return e ? ptr<u8>(u32(fld<be<u32>>(e, 8))) : nullptr;
}

void push_level(ObjClass* level) {
    ObjClass* c = engine::obj_class_of(&level->hdr);
    c->vt->slot_40(c, &level->hdr);
}

// the adult let go of: activated first if it is not active (unless the running command is being torn
// down), then its definition released
void drop_adult(GrowState* s) {
    if (!s->adult) return;
    if (!(u32(fld<be<u16>>(reinterpret_cast<gowc::u8*>(gowc::engine::c4_obj_parent_level(reinterpret_cast<gowc::engine::ObjHdr*>(g_00698640.get()))), 8)) & 2)) {
        ObjHdr* a = s->adult;
        if (!(u16(a->state) & 4)) {
            ObjClass* c = engine::obj_class_of(a);
            c->vt->activate(c, a);
            a = s->adult;
        }
        engine::instance_def_release(a);
    }
    s->adult = nullptr;
}

// the effect of `s` stopped: rate 0, its bone-weight target freed
void stop_effect(GrowState* s) {
    if (u8* fx = entry_obj(s->effect)) {
        auto* h = reinterpret_cast<orb::EffectHandle*>(fx);
        fld<be<u32>>(fx, 4) = u32(fld<be<u32>>(fx, 4)) | 1;
        orb::effect_set_rate(h, 0.0f);
        mem::free_checked(orb::effect_target(h));
        orb::effect_set_target(h, nullptr);
    }
}

void grow_timer_run(C4Obj* o);
void grow_timer_release(C4Obj* o);
void grow_change(C4Obj* o);
}  // namespace

// @gow1 000e302c  the adult spawned (by "Adult Entity Name" in `level`, its AI1 template's +0x14 name) and
// deactivated until the change
void grow_spawn_adult(GrowState* s, u32 level) {
    game::LevelScriptObj* sp = spawn_handler_find(s->tmpl->adult_name, ptr<engine::ObjClass>(level));
    if (!sp) return;
    be<u16> params[8];
    spawn_handler_params(sp, params);
    u8* ai = reinterpret_cast<u8*>(vfs::template_instance(g_00535134.get(), s16(u16(params[0])), true));
    auto* a = static_cast<ObjHdr*>(engine::instance_from_name(ptr<char>(u32(fld<be<u32>>(ptr<u8>(u32(fld<be<u32>>(ai, 0x14))), 8)))));
    s->adult = a;
    if (!a) return;
    ObjClass* c = engine::obj_class_of(a);
    c->vt->deactivate(c, a);
}

// @gow1 000e30f8  a grow timer's state freed
void grow_state_free(void* p) { mem::pool_free(g_grow_timer_pool.get(), p); }

// @gow1 000e3128  a GrowChar template instance freed
void grow_char_free(void* p) { mem::pool_free(game::g_balance_meter_pool, p); }

// @gow1 000e31d4  the grow timers' pool destroyed
void grow_pool_destroy() {
    mem::pool_destroy(g_grow_timer_pool.get());
    g_grow_timer_pool = nullptr;
}

// @gow1 000e3210  the grow timers' pool made (on the permanent / innermost level's heap: 2 of 0x10, grows by 2)
void grow_pool_create() {
    if (g_grow_timer_pool) return;
    u8* lvl = game::level_perm_or_innermost();
    g_grow_timer_pool = mem::pool_create(fld<bep<mem::Heap>>(lvl, 0x74).get(), 0x10, 2, 2, 4);
}

// @gow1 000e3280  a grow timer's state
void* grow_state_alloc() {
    if (!g_grow_timer_pool) grow_pool_create();
    return mem::pool_alloc(g_grow_timer_pool.get());
}

// @gow1 000e32f0  (a command run) unless the handle at +0x64 is still alive, the object of +0x60 gets the
// message 0x405 (by the class-21 manager) and the command ends
void grow_tell_gone(C4Obj* o) {
    if (u8* e = handle_entry(fld<be<u32>>(o, 0x64)); e && fld<be<u32>>(e, 4)) return;
    if (u8* obj = handle_obj(fld<be<u32>>(o, 0x60))) {
        struct { be<u16> kind; u16 _02; be<u32> w[4]; } msg{};
        msg.kind = 0x405;
        engine::message_post(g_006cffd0[21], reinterpret_cast<engine::Actor*>(obj)->instance.get(), &msg);
    }
    o->state = u16(o->state) | 3;
}

// @gow1 000e33f4  SCR_GrowTimer: a timer command for the pup (its state: the GrowChar template of +0x68, the
// time to the change ChangeTime + rng * ChangeWindow), watching the pup's first child object; this command
// ends (NB the pup's handle is not checked)
void scr_grow_timer(C4Obj* o) {
    auto* pup = reinterpret_cast<engine::Actor*>(cmd_obj(o));
    const s32 ref = s32(fld<be<u32>>(o, 0x68));
    game::C4HandleDef def;
    game::c4_handle_def_init(&def, 0x1000, 0, 0, 0, reinterpret_cast<void*>(grow_timer_run), nullptr, nullptr, 0, 0);
    ObjClass* c4 = g_006cffd0[4];
    auto* h = static_cast<C4Obj*>(c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def)));
    if (def.buf) mem::free_checked(def.buf.get());
    ObjClass* hc = engine::obj_class_of(h);
    hc->vt->activate(hc, h);
    auto* t = reinterpret_cast<GrowChar*>(vfs::template_instance(g_00561eb0.get(), ref, true));
    auto* s = static_cast<GrowState*>(grow_state_alloc());
    s->tmpl = t;
    s->adult = nullptr;
    const f32 base = t->change_time;
    const f32 r = engine::rng_next(&engine::g_rng);
    s->effect = 0;
    s->timer = std::fmaf(r, s->tmpl->change_window, base);
    h->type_state = s;
    h->release = grow_timer_release;
    fld<be<u32>>(h, 0x60) = u32(fld<be<u32>>(o, 0x60));
    u8* ring = fld<bep<u8>>(pup->instance.get(), 0xf4).get();
    u32 child = 0;
    if (ring) {
        u8* first = fld<bep<u8>>(ring, 0).get();
        if (first != ring) child = fld<be<u32>>(first, 8);
    }
    o->delay = -1;
    fld<be<u32>>(h, 0x64) = child;
}

// The grow effect: the timer runs down; from "FX Start Time" on (with an "FX Name") the effect is made on
// the pup (joint -3, in the pup's level), its rate then rises from "FX Start Mod" to 1 as the timer ends.
// @gow1 000e3654
void grow_fx_step(GrowState* s, engine::Actor* pup) {
    const f32 t = f32(s->timer) - f32(g_0052b750);
    s->timer = t;
    const GrowChar* g = s->tmpl;
    if (!(t < f32(g->fx_start_time)) || g->fx_name[0] == 0) return;
    const u32 eh = s->effect;
    if (entry_obj(eh)) {
        f32 rate = 1.0f;
        if (!(t < 0.0f)) {
            const f32 k = g->fx_start_mod;
            rate = std::fmaf(1.0f - t / f32(g->fx_start_time), 1.0f - k, k);
        }
        orb::effect_set_rate(reinterpret_cast<orb::EffectHandle*>(entry_obj(eh)), rate);
        return;
    }
    engine::Instance* in = pup->instance;
    ObjClass* c1 = g_006cffd0[1];
    auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<ObjHdr*>(in)));
    push_level(fld<bep<ObjClass>>(lvl, 0x88).get());
    push_level(static_cast<ObjClass*>(c1->vt->slot_50(c1, reinterpret_cast<ObjHdr*>(in))));
    engine::Mat4 m{};
    m.m[0] = 1.0f;
    m.m[5] = 1.0f;
    m.m[10] = 1.0f;
    m.m[15] = 1.0f;
    orb::EffectHandle* fx = orb::effect_handle_alloc();
    orb::effect_construct_named(fx, s->tmpl->fx_name, m, in, -3);
    c1->vt->slot_44(c1);
    ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
    auto* fh = reinterpret_cast<u8*>(fx);
    if (s32(fld<be<u32>>(fh, 4)) < 0) return;
    void* w = mem::alloc(0xa0);
    orb::model_bone_weights(fld<bep<engine::Model>>(pup->instance.get(), 0xfc).get(), static_cast<orb::BoneWeights*>(w));
    orb::effect_set_target(fx, w);
    fld<be<u32>>(fh, 4) = u32(fld<be<u32>>(fh, 4)) & ~2u;
    s->effect = fld<be<u32>>(fh, 8);
}

namespace {

// @gow1 000e3d64  (C4Obj::run) while the watched child lives: the adult is spawned (in the pup's level),
// then the effect runs down the timer; at zero the pup's move ends and its "Transform Move" starts, the run
// becomes the change 0xe41a0. When the child is gone: the effect stops (rate 0, its target freed), the adult
// is dropped, the state freed and the command ends.
void grow_timer_run(C4Obj* o) {
    auto* pup = reinterpret_cast<engine::Actor*>(handle_obj(fld<be<u32>>(o, 0x60)));
    auto* s = static_cast<GrowState*>(o->type_state.get());
    if (u8* e = handle_entry(fld<be<u32>>(o, 0x64)); e && fld<be<u32>>(e, 4)) {
        if (!pup) return;
        if (s->adult) {
            grow_fx_step(s, pup);
            if (0.0f <= f32(s->timer)) return;
            u8* ctl = vcall<u8*>(pup, 12);
            game::combat_ctl_stop(reinterpret_cast<game::CombatCtl*>(ctl));
            game::combat_ctl_set_move(reinterpret_cast<game::CombatCtl*>(ctl), s16(s->tmpl->transform_move));
            o->run = grow_change;
            return;
        }
        ObjClass* c1 = g_006cffd0[1];
        u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<ObjHdr*>(pup->instance.get())));
        grow_spawn_adult(s, fld<be<u32>>(lvl, 0x88));
        return;
    }
    stop_effect(s);
    if (s) {
        s->effect = 0;
        drop_adult(s);
        grow_state_free(s);
    }
    o->type_state = nullptr;
    o->state = u16(o->state) | 3;
}

// @gow1 000e40ac  (C4Obj::release) the effect's handle forgotten, the adult dropped, the state freed
void grow_timer_release(C4Obj* o) {
    auto* s = static_cast<GrowState*>(o->type_state.get());
    if (!s) return;
    s->effect = 0;
    drop_adult(s);
    grow_state_free(s);
    o->type_state = nullptr;
}

// @gow1 000e41a0  (C4Obj::run) the change: while the pup's "Transform Move" plays (fraction f of its length)
// the pup's local matrix is scaled by 1 + f * "Adult Scale" (no clip: 1 + Adult Scale; f <= 0: 1). Past 0.95
// (or with no clip / at its end) the adult ("Adult Entity Name" in the pup's level, the pup's listener +0x7c
// as its second parameter) is spawned fresh at the pup's orthonormalised matrix: the effect stops, the pup
// goes (0x61994), the state is freed and the run becomes grow_tell_gone watching the adult's first child (no
// spawner / no adult: the command ends). The scaling is still written to the pup's matrix afterwards. When the
// watched child is gone the effect stops, the adult is dropped and the command ends.
void grow_change(C4Obj* o) {
    auto* pup = reinterpret_cast<engine::Actor*>(handle_obj(fld<be<u32>>(o, 0x60)));
    auto* s = static_cast<GrowState*>(o->type_state.get());
    u8* e = handle_entry(fld<be<u32>>(o, 0x64));
    if (!e || !fld<be<u32>>(e, 4)) {
        stop_effect(s);   // NB s is read before the null check
        if (s) {
            s->effect = 0;
            drop_adult(s);
            grow_state_free(s);
        }
        o->type_state = nullptr;
        o->state = u16(o->state) | 3;
        return;
    }
    if (!pup) return;
    u8* ctl = vcall<u8*>(pup, 12);
    bool spawn = true;
    f32 scale;
    if (!fld<be<u32>>(ctl, 0x4c)) {
        scale = f32(s->tmpl->adult_scale) + 1.0f;
    } else {
        u8* play = fld<bep<u8>>(ctl, 0x5c).get();
        u8* clip = fld<bep<u8>>(play, 0x3c).get();
        const f32 len = clip ? f32(fld<be<f32>>(clip, 0x1c)) : 0.0f;
        const f32 f = f32(fld<be<f32>>(play, 0xc)) / len;
        if (f <= 0.0f) {
            scale = std::fmaf(s->tmpl->adult_scale, 0.0f, 1.0f);
            spawn = false;
        } else if (f < 1.0f) {
            scale = std::fmaf(f, s->tmpl->adult_scale, 1.0f);
            spawn = f > 0.95f;
        } else {
            scale = f32(s->tmpl->adult_scale) + 1.0f;
        }
    }
    engine::Instance* in = pup->instance;
    engine::Mat4 m = in->local;
    if (spawn) {
        ObjClass* c1 = g_006cffd0[1];
        u8* lvl = static_cast<u8*>(c1->vt->slot_50(c1, reinterpret_cast<ObjHdr*>(in)));
        game::LevelScriptObj* sp = spawn_handler_find(s->tmpl->adult_name, ptr<engine::ObjClass>(fld<be<u32>>(lvl, 0x88)));
        bool spawned = false;
        if (sp) {
            be<u16> params[8];
            spawn_handler_params(sp, params);
            params[1] = u16(fld<be<u16>>(pup->listener.get(), 0x7c));
            stop_effect(s);
            foe::actor_sleep_tree(reinterpret_cast<engine::Actor*>(pup));
            if (s) {
                s->effect = 0;
                drop_adult(s);
                grow_state_free(s);
            }
            o->type_state = nullptr;
            engine::Mat4 at;
            engine::mat4_orthonormalize(&at, &m);
            if (u8* adult = reinterpret_cast<u8*>(spawn_handler_spawn(sp, params, &at))) {
                u8* ring = fld<bep<u8>>(adult, 0xf4).get();
                u32 child = 0;
                if (ring) {
                    u8* first = fld<bep<u8>>(ring, 0).get();
                    if (first != ring) child = fld<be<u32>>(first, 8);
                }
                fld<be<u32>>(o, 0x64) = child;
                o->run = grow_tell_gone;
                spawned = true;
            }
        }
        if (!spawned) o->state = u16(o->state) | 3;
    }
    for (int i = 0; i < 12; ++i) in->local.m[i] = f32(m.m[i]) * scale;
    in->local.m[12] = f32(m.m[12]);
    in->local.m[13] = f32(m.m[13]);
    in->local.m[14] = f32(m.m[14]);
    in->local.m[15] = f32(m.m[15]);
    engine::node_touch(in);
}

}  // namespace

}  // namespace gowc::foe
