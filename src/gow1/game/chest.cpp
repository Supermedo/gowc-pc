// SuperMedo God of War Collection PC - decompiled GOW1: chests (see chest.h) and the "IO_CSM" behaviour.
#include "gow1/foe/actor_util.h"
#include "gow1/game/game_object.h"
#include "gow1/game/chest.h"
#include "gow1/core/behavior_types.h"
#include "gow1/core/trig.h"
#include "gow1/engine/anim_swap.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/listener.h"
#include "gow1/game/player.h"
#include "gow1/game/script_entities.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/health_orb.h"
#include "gow1/platform/trophy.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/foe/combat_ctl.h"

namespace gowc::engine { be<f32>* vec4_set_up(be<f32>* v); }   // actor_root_b.cpp
extern "C" {
// not decompiled yet
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step
extern gowc::be<gowc::u32> g_player_obj;   // the player object (+4 its creature)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b63c;   // the OrbEmitter template (game_templates.cpp)
extern gowc::bep<void> g_00563984;       // the collision level the handlers go to
}

#include "gow1/game/player_aim_b.h"
namespace gowc::game {
void player_stat_give(PlayerCtl* p, s32 stat, u32 arg);   // 0x74994 player_frame.cpp (the chest's pickup)
u8* level_perm_or_innermost();                    // 0x36de8 level_loader.cpp
f32 player_health_full(PlayerCtl* p);             // 0x72118 player.cpp
extern be<u32> g_wad_info_prefilling;             // 0x561e54 behaviours.cpp
// the level's saved chest found or added; true (and its saved state byte) when it has been saved
u32 saved_chest_find(engine::Instance* in, u8* state, engine::Chest* c);   // 0xdc528 behaviours.cpp
}  // namespace gowc::game

namespace gowc::engine {

struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);              // 0xe052c push_pull.cpp
u32 actor_slot_ret0(Actor*);                        // actor.cpp
void actor_slot_nop(Actor*);
f32 actor_slot_one(Actor*);
void actor_set_facing(Actor* a, Vec4 v);
f32 push_object_slot_zero(PushObject*);
f32 push_object_slot_two(PushObject*);
f32 push_object_slot_half(PushObject*);
void push_object_slot_vec_nop(PushObject*, Vec4);
extern const ActorFn k_grab_handles_vt[2];         // 0x4d1c78 actor.cpp
void* grab_handles_alloc(u32);                     // 0xd8d5c actor.cpp
void grab_handles_find(GrabHandles* h, Model* model);   // 0xd8b54 actor.cpp

ChestStatics g_chest_statics;   // @gow1 0053a6d8

namespace {
Chest* chest_of(const Actor* a) { return static_cast<Chest*>(const_cast<Actor*>(a)); }
be<u32>& instance_kind_flags(Instance* in) { return *reinterpret_cast<be<u32>*>(&in->children[13]); }
be<f32>& anim_speed(Obj* anim) { return *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(anim) + 0x3c); }
u8* anim_record(Obj* anim) { return ptr<u8>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(anim) + 0x1c))); }
s32 find_anim(Chest* c, const char* name) {
    return anim_record_find_anim(anim_record(c->anim.get()), name_hash(name, 0), 0);
}
u32 player() { return u32(g_player_obj); }
s32 pickup_stat(Chest* c) { return s16(c->tmpl->pickup); }
}  // namespace

// ---- the unit's statics

// @gow1 0006bc88
static mem::Pool* chest_no_pool() { return nullptr; }

// @gow1 0006bd00  a chest's state for its level's saved state (one byte: open)
const u8* chest_state(Chest* c) {
    if (g_chest_statics.state_guard == 0) g_chest_statics.state_guard = 1;
    g_chest_statics.state = u8((u32(c->flags) >> 1) & 1);
    return &g_chest_statics.state;
}

// ---- the chest's lights and orbs

// @gow1 0006bd94  the orbs of OrbEmitter entry `entry`, from the chest's position to itself
void chest_give_orbs(Chest* c, s32 entry) {
    auto* em = vfs::template_instance(g_0053b63c.get(), u16(entry), true);
    if (!em) return;
    Instance* in = c->instance.get();
    const Vec4 at{in->local.m[12], in->local.m[13], in->local.m[14], in->local.m[15]};
    orb::orb_emitter_spawn(reinterpret_cast<orb::OrbEmitterTemplate*>(em), in, at, at, 0);
}

namespace {
struct ChestLight {
    bep<const char> joint;
    be<s32> kind;
};
}  // namespace

// the lid joints lit per kind (1 plain, 2 health, 3 magic, 4 power)
const ChestLight k_chest_lights[7] = {   // @gow1 004d03bc
    {"magic", 3}, {"magic2", 3}, {"health", 2}, {"health2", 2}, {"power", 4}, {"power2", 4}, {"plain", 1},
};

// @gow1 0006be34  the joints of `kind` shown, the others hidden (joint flags of the model)
void chest_show_kind(Chest* c, s32 kind) {
    Model* m = c->instance->model.get();
    for (const ChestLight& l : k_chest_lights) {
        const s32 j = model_find_joint(m, name_hash(l.joint.get(), 0));
        const s32 v = l.kind;
        if (j < 0) continue;
        if (!m->joint_flags) model_alloc_joint_flags(m);
        // 1 when v == kind (the PS3's branch-free |v ^ kind| - 1 sign test)
        const s32 x = v ^ kind;
        const s32 sign = x >> 31;
        m->joint_flags.get()[j] = u32((sign ^ x) - sign - 1) >> 31;
    }
}

// @gow1 0006bf1c  the kind the chest shows this frame: Raiden chests cycle through the kinds they have
// orbs for; a full pickup shows kind 4, a fully upgraded player kind 3
void chest_pick_kind(Chest* c) {
    CsmTemplate* t = c->tmpl.get();
    const s16 type = t->chest_type;
    s32 kind;
    if (type == 5) {
        if (s32(c->_17c) >= 0) {
            kind = c->kind;
        } else {
            c->timer = f32(c->timer) - f32(g_0052b750);
            if (f32(c->timer) >= 0.0f) {
                kind = c->kind;
            } else {
                c->timer = f32(t->raiden_cycle_time);
                kind = c->kind;
                for (s32 i = 0;; ++i) {
                    const s32 r = (kind - 1) % 3;
                    kind = r + 2;
                    c->kind = kind;
                    if (s32(t->orb_templates[r % 3]) >= 0) break;
                    if (i == 2) break;
                }
            }
        }
    } else if (type == 0 || (u32(c->flags) & kChestUpgraded)) {
        kind = c->kind;
    } else {
        if (!(u32(c->flags) & kChestFull) && u16(u16(t->pickup) - 10) <= 1) {
            if (player_stat_get(ptr<game::PlayerCtl>(player()), u32(pickup_stat(c))) >= player_stat_max(ptr<game::PlayerCtl>(player()), u32(pickup_stat(c)))) {
                c->kind = 4;
                c->flags = u32(c->flags) | kChestFull;
            }
        }
        kind = c->kind;
        if (kind == 4) {
            if (game::player_all_upgraded(ptr<game::PlayerCtl>(player()))) {
                kind = 3;
                c->kind = 3;
                c->flags = u32(c->flags) | kChestUpgraded;
            } else {
                kind = c->kind;
            }
        }
    }
    if (s32(c->shown_kind) != kind) {
        c->shown_kind = kind;
        if (kind != 0) chest_show_kind(c, kind);
    }
}

// @gow1 0006c694  the chest hit by an attacker (combat contact on an instance flagged 0x400000): unless the
// attacker has no combat control or owns the chest's instance (+0xb0), a hit of its playing move on the
// chest's first kind-0 handle (0 when none) is noted and counted, and the lid opens at full speed
// (kChestForceOpen). Always 0xb.
u32 chest_attacked(Chest* c, u8* attacker, s32 kind) {
    auto* ctl = vcall<foe::CombatCtl*>(attacker, 12);
    Instance* in = c->instance.get();
    if (!ctl) return 0xb;
    if (u32(in->_b0) == u32(*reinterpret_cast<be<u32>*>(attacker + 4))) return 0xb;
    u32 victim = 0;
    if (auto* head = static_cast<u8*>(in->_f4.get())) {
        for (u32 n = u32(*reinterpret_cast<be<u32>*>(head)); n != addr_of(head); n = u32(*ptr<be<u32>>(n))) {
            const u32 h = u32(*ptr<be<u32>>(n + 8));
            if ((h & 0xe0000000u) == 0) {
                victim = h;
                break;
            }
        }
    }
    const foe::CombatHitEvent* e = foe::combat_hit_event(ctl, victim, kind);
    if (!e) return 0xb;
    foe::combat_note_hit(ctl, victim, e);
    foe::combat_count_hit(ctl);
    c->speed = 1.0f;
    c->flags = u32(c->flags) | kChestForceOpen;
    return 0xb;
}

// @gow1 0006c134  event 0x3ff (open percentage, speed * 100) posted when either changed
void chest_post_progress(f32 t, f32 len, f32 speed, Chest* c) {
    const f32 scale = 100.0f;
    s32 pct = s32((t * scale) / len + 0.5f);
    if (pct <= 0) {
        pct = 0;
    } else if (pct > 99) {
        pct = t >= len ? 100 : 99;
    }
    const s32 sp = s32(speed * scale);
    if (s32(c->percent) == pct && s32(c->speed_percent) == sp) return;
    c->percent = pct;
    c->speed_percent = sp;
    if (Actor* l = c->link2.get()) c->event_instance = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(l) + 4));
    game::script_event_post(0x3ff, u32(pct), c->event_arg, u32(sp), ptr<Instance>(u32(c->event_instance)));
}

// @gow1 0006c230  the handle ranges from the template; whether the lid has an idle animation
void chest_load_template(Chest* c) {
    CsmTemplate* t = c->tmpl.get();
    GrabHandles* h = c->handles.get();
    const f32 y = t->handle_y_range;
    const f32 xz = t->handle_xz_range;
    const f32 a = math::sin_cos((f32(t->handle_angle) / 180.0f) * 3.141592f, 1);
    h->_34 = f32(c->tmpl->handle_behind_range);
    h->_30 = a;
    h->_28 = y;
    h->_2c = xz;
    if (c->anim && find_anim(c, c->tmpl->io_idle_anim) != -1) c->flags = u32(c->flags) | kChestHasIdle;
    c->current_anim = -1;
}

// @gow1 0006c314 @gow2-open 000781a8 @gow2-open 000792f4  slot 3
void chest_reset(Chest* c, u32) {
    actor_reset(c);
    chest_load_template(c);
}

// @gow1 0006c348
void chest_free(void* p) { mem::pool_free(g_chest_statics.pool.get(), p); }

// @gow1 0006c3ec @gow1 0006c45c  slot 0
void chest_destruct(Chest* c);
// @gow1 0006c378  slot 1
void chest_delete(Chest* c);

// @gow1 0006c4cc  a CSM entry back to its pool
void csm_entry_free(void* p) { mem::pool_free(g_chest_statics.tmpl_pool.get(), p); }

// @gow1 0006c578
void chest_pool_destroy() {
    mem::pool_destroy(g_chest_statics.pool.get());
    g_chest_statics.pool = nullptr;
}

// @gow1 0006c5b4  the chest pool (0x1f0-byte slots on the permanent level's heap), made once
void chest_pool_create() {
    if (g_chest_statics.pool) return;
    u8* level = game::level_perm_or_innermost();
    g_chest_statics.pool = mem::pool_create(*reinterpret_cast<bep<mem::Heap>*>(level + 0x74), 0x1f0, 4, 4, 0x10);
}

// @gow1 0006c624  (the size argument is not used)
void* chest_alloc(u32) {
    if (!g_chest_statics.pool) chest_pool_create();
    return mem::pool_alloc(g_chest_statics.pool.get());
}

// @gow1 0006cc80  the lid plays IO Anim1 (0), IO Anim2 (1) or IO Idle Anim (2); nothing when it has none
// @gow1-inline 0006cc90
void chest_play(Chest* c, s32 which) {
    u8* rec = anim_record(c->anim.get());
    s32 clip;
    if (which == 1) {
        clip = anim_record_find_anim(rec, name_hash(c->tmpl->io_anim2, 0), 0);
    } else if (which == 0) {
        clip = anim_record_find_anim(rec, name_hash(c->tmpl->io_anim1, 0), 0);
    } else if (which == 2) {
        clip = anim_record_find_anim(rec, name_hash(c->tmpl->io_idle_anim, 0), 0);
    } else {
        clip = 0;   // (any other value plays clip 0)
        anim_play_clip(c->anim.get(), u32(clip), nullptr, 0, 1, 0);
        c->current_anim = which;
        return;
    }
    if (clip == -1) return;
    anim_play_clip(c->anim.get(), u32(clip), nullptr, 0, 1, 0);
    c->current_anim = which;
}

// @gow1 0006cd70  slot 2, the chest's frame: the lid opens while the player works it, then (opened) the orbs,
// the pickup and the open-percentage events
u32 chest_update(Chest* c, u32) {
    Instance* in = c->instance.get();
    const u32 f0 = c->flags;
    if (f0 & kChestFirstFrame) {
        c->flags = f0 & ~kChestFirstFrame;
        if (f0 & kChestOpen) {   // open in the saved state: straight to the end of IO Anim2
            instance_kind_flags(in) = u32(instance_kind_flags(in)) & ~0x400000u;
            chest_play(c, find_anim(c, c->tmpl->io_anim2) == -1 ? 0 : 1);
            anim_speed(c->anim.get()) = 100.0f;
            anim_player_update(c->anim.get());
            chest_pick_kind(c);
            return 0;
        }
    }
    f32 t = anim_player_time(c->anim.get());
    f32 len = anim_player_length(c->anim.get());
    if (u32(c->flags) & kChestOpen) {
        if (!(t >= len) && !(u32(c->flags) & kChestForceOpen)) return 0;
        instance_kind_flags(in) = u32(instance_kind_flags(in)) & ~0x400000u;
        f32 timer;
        bool tick = true;
        if (f32(c->speed) > 0.0f) {
            if (s16(c->tmpl->pickup) > 0) c->speed = -f32(c->tmpl->pickup_delay);
            timer = -0.5f;
            c->timer = timer;
        } else {
            timer = c->timer;
            tick = !(timer >= 0.0f);
        }
        if (tick) {
            c->timer = timer + f32(g_0052b750);
            if (f32(c->timer) >= 0.0f) {
                chest_show_kind(c, 1);
                c->shown_kind = 1;
            }
        }
        u32 f = c->flags;
        if (!(f & kChestGiving)) return 0;
        if (!(f32(c->speed) < 0.0f)) return 0;
        c->speed = f32(c->speed) + f32(g_0052b750);
        if (!(f32(c->speed) >= 0.0f)) return 0;
        if (!(f & (kChestFull | kChestUpgraded)) && pickup_stat(c) > 0) {
            if (player_stat_get(ptr<game::PlayerCtl>(player()), u32(pickup_stat(c))) < player_stat_max(ptr<game::PlayerCtl>(player()), u32(pickup_stat(c))))
                game::player_stat_give(ptr<game::PlayerCtl>(player()), pickup_stat(c), c->event_arg);
            f = c->flags;
        }
        c->flags = f & ~kChestGiving;
        return 0;
    }

    chest_pick_kind(c);
    s32 cur;
    if (s32(c->_17c) == -1) {   // nobody works it: the lid falls back
        if (t > 0.0f) {
            if (s32(c->current_anim) != 0) goto keep_playing;
            instance_kind_flags(in) = u32(instance_kind_flags(in)) & ~0x400000u;
            c->speed = -4.0f;
        }
        cur = c->current_anim;
    } else {
        if ((u32(c->flags) & kChestHasIdle) && s32(c->current_anim) == 2) chest_play(c, 0);
        cur = c->current_anim;
        c->speed = 1.0f;
    }
    if (cur == 0 && ((t >= len && f32(c->speed) > 0.0f) || (u32(c->flags) & kChestForceOpen))) {
        // opened: IO Anim2, the orbs, the pickup to come
        chest_play(c, 1);
        c->flags = u32(c->flags) | kChestOpen;
        anim_speed(c->anim.get()) = 1.0f;
        const u32 f = c->flags;
        s32 entry;
        bool give = true;
        CsmTemplate* tm = c->tmpl.get();
        if (f & kChestUpgraded) {
            entry = 0xf;
        } else if (f & kChestFull) {
            entry = 7;
        } else if (s16(tm->pickup) > 0 &&
                   player_stat_get(ptr<game::PlayerCtl>(player()), u32(pickup_stat(c))) >= player_stat_max(ptr<game::PlayerCtl>(player()), u32(pickup_stat(c)))) {
            entry = 7;
        } else {
            tm = c->tmpl.get();
            s32 i = 0;
            if (u16(u16(tm->chest_type) - 2) <= 3) i = (s32(c->kind) - 2) % 3;
            entry = tm->orb_templates[i];   // (a kind below 2 reads before the table, as on the PS3)
            give = entry >= 0;
        }
        if (give) chest_give_orbs(c, entry);
        if (s32(c->kind) == 2) {
            u8* pl = ptr<u8>(player());
            const f32 health = *ptr<be<f32>>(u32(*reinterpret_cast<be<u32>*>(pl + 4)) + 0x164);
            if (health >= game::player_health_full(reinterpret_cast<game::PlayerCtl*>(pl))) platform::trophy_unlock(0x12);
        }
        c->flags = u32(c->flags) | kChestGiving;
        chest_post_progress(1.01f, 1.0f, 1.0f, c);
        return 0;
    }
keep_playing: {
    const f32 speed = c->speed;
    if (speed < 0.0f) {
        f32 out = speed;
        if (t == 0.0f) {   // back at the start: closed again
            instance_kind_flags(in) = u32(instance_kind_flags(in)) | 0x80400000u;
            chest_post_progress(t, len, c->speed, c);
            if (u32(c->flags) & kChestHasIdle) {
                chest_play(c, 2);
                out = 1.0f;
            } else {
                out = 0.0f;
            }
            c->speed = out;
        }
        anim_speed(c->anim.get()) = out;
        return 0;
    }
    anim_speed(c->anim.get()) = speed;
    chest_post_progress(t, len, c->speed, c);
    return 0;
}
}

// @gow1 0006d378  closed: the Breakable ones get the actor collision handler, the instance is lit and
// pickable again, the lid on its idle (or IO Anim1 stopped)
void chest_close(Chest* c) {
    if (u32(c->tmpl->bits) & 2) {
        CollHandler h{};
        h.flags = 0x303;
        h.callback = bfn<s32()>::to_addr(foe::combat_collision_report);
        h.object = ptr<u8>(addr_of(c->instance.get()));
        h._20 = addr_of(c);
        coll_handler_set(g_00563984.get(), &h);
    }
    Instance* in = c->instance.get();
    instance_kind_flags(in) = u32(instance_kind_flags(in)) | 0x80400000u;
    const f32 speed = (u32(c->flags) & kChestHasIdle) ? 1.0f : 0.0f;
    chest_play(c, (u32(c->flags) & kChestHasIdle) ? 2 : 0);
    anim_speed(c->anim.get()) = speed;
    c->speed = speed;
    c->event_instance = 0;
    c->timer = 0.0f;
    c->flags = u32(c->flags) & ~(kChestOpen | kChestGiving | kChestForceOpen);
    c->percent = 0;
    c->speed_percent = 0;
}

// @gow1 0006d4cc  (re)starts a chest on CSM entry `t`: its basis from the instance, grab handles, reset,
// closed; opened at once when `arg` has bit 0x8000 or the level's saved state says so
void chest_init(Chest* c, CsmTemplate* t, u32 arg) {
    Instance* in = c->instance.get();
    in->_f8 = -1;
    actor_bind_model(c);
    c->tmpl = t;
    Model* model = in->model.get();
    Obj* anim = model->anim.get();
    c->anim = anim;
    if (!(u16(anim->state) & kObjStateActive)) {
        ObjClass* m = obj_class_of(anim);
        m->vt->activate(m, anim);
    }
    const Mat4 m = in->local;
    for (int r = 0; r < 4; ++r) {
        c->basis[r].x = m.m[r * 4 + 0];
        c->basis[r].y = m.m[r * 4 + 1];
        c->basis[r].z = m.m[r * 4 + 2];
        c->basis[r].w = m.m[r * 4 + 3];
    }
    if (Obj* c39 = c->c39.get()) *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(c39) + 0x130) = 4.0f;
    if (!c->handles) {
        auto* h = static_cast<GrabHandles*>(grab_handles_alloc(0x38));
        h->vt = k_grab_handles_vt;
        c->handles = h;
    }
    grab_handles_find(c->handles.get(), model);
    c->flags = kChestFirstFrame;
    reinterpret_cast<void (*)(Actor*, u32)>(c->vt.get()[3])(c, 0);
    c->timer = 0.0f;
    c->event_arg = arg & 0x7fff;
    c->event_instance = 0;
    c->speed = 0.0f;
    c->percent = 0;
    c->speed_percent = 0;
    c->shown_kind = -1;
    c->kind = s16(c->tmpl->chest_type);
    chest_close(c);
    bool open = (arg & 0x8000) != 0;
    if (!open && !c->always_on) {
        u8 saved = 0;
        open = game::saved_chest_find(in, &saved, c) != 0 && saved != 0;
    }
    if (open) c->flags = u32(c->flags) | kChestOpen;
    c->state = (u32(c->state) & 0xfffff800u) | 1;
}

// @gow1 003557b0  slot 14
GrabHandles* chest_handles(Chest* c) { return c->handles; }

#define AF(f) reinterpret_cast<ActorFn>(f)
const ActorFn k_chest_vt[31] = {   // @gow1 004d1c88
    AF(chest_destruct), AF(chest_delete), AF(chest_update), AF(chest_reset), AF(::gowc::engine::vec4_set_up), AF(actor_place),
    AF(actor_slot_ret0), AF(actor_slot_nop), AF(foe::actor_hurt), AF(actor_set_facing), AF(actor_slot_ret0),
    AF(actor_slot_ret0), AF(actor_slot_ret0), AF(actor_slot_ret0), AF(chest_handles), AF(actor_slot_ret0),
    AF(actor_slot_ret0), AF(actor_slot_nop), AF(actor_slot_nop), AF(actor_slot_nop), AF(actor_slot_ret0),
    AF(push_object_slot_vec_nop), AF(push_object_slot_zero), AF(push_object_slot_two),
    AF(push_object_slot_half), AF(actor_slot_one), AF(actor_slot_ret0), AF(actor_slot_ret0), AF(actor_slot_ret0),
    AF(foe::actor_aim_point), AF(actor_slot_ret0),
};
#undef AF

void chest_destruct(Chest* c) {
    GrabHandles* h = c->handles.get();
    c->vt = k_chest_vt;
    if (h) reinterpret_cast<void (*)(GrabHandles*)>(h->vt.get()[1])(h);
    engine::actor_destruct_body(c);
}
void chest_delete(Chest* c) {
    chest_destruct(c);
    chest_free(c);
}

// @gow1 0006d818 @gow1 0006d8b4
void chest_construct(Chest* c, Obj* owner, CsmTemplate* t, u32 arg) {
    actor_construct(c, owner);
    c->vt = k_chest_vt;
    c->always_on = (u32(game::g_script_entity_lists._f8) != 0 || u32(game::g_wad_info_prefilling) != 0) ? 1 : 0;
    c->handles = nullptr;
    chest_init(c, t, arg);
}

// =========================================================================================================
// IO_CSM: the behaviour on a chest's HFSM

struct IoCsmData {
    be<s32> entry;    // 0x00 CSM template entry
    be<u32> arg;      // 0x04 the chest's event arg (bit 0x8000: open)
};

struct IoCsm : Behaviour {
    BehaviourListener<Chest> listener;   // 0x04
    HfsmState root;                      // 0x10
    HfsmChildState closed;               // 0x14 the first state
    HfsmChildState opened;               // 0x1c
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(IoCsm, listener, 0x04);
GOWC_OFFSET(IoCsm, root, 0x10);
GOWC_OFFSET(IoCsm, opened, 0x1c);
#pragma clang diagnostic pop
GOWC_SIZE(IoCsm, 0x24);

namespace {
IoCsm* io_csm_of_root(HfsmState* root) { return reinterpret_cast<IoCsm*>(reinterpret_cast<u8*>(root) - 0x10); }

// the chest made (first time) or restarted from the HFSM's data, tied to the listener
void io_csm_start(IoCsm* b, Hfsm* h) {
    auto* data = reinterpret_cast<IoCsmData*>(push_pull_data(h));
    const u32 arg = data->arg;
    auto* t = reinterpret_cast<CsmTemplate*>(vfs::template_instance(g_chest_statics.tmpl.get(), u16(s32(data->entry)), true));
    if (Chest* c = b->listener.object.get()) {
        chest_init(c, t, arg);
    } else {
        auto* n = static_cast<Chest*>(chest_alloc(0x1e4));
        chest_construct(n, &h->obj, t, arg);
        b->listener.object = n;
    }
    Chest* c = b->listener.object.get();
    b->listener.target = c;
    if (c) *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(c) + 0x19c) = &b->listener;
}
}  // namespace

// @gow1 0006bd30  message 0x3f9 (nothing for chests)
void chest_msg_3f9(Chest*) {}

// @gow1 00367264  closed: 100 runs the chest's frame, 0x3f7 closes it, 0x40c / 0x3f1 (used) go to `opened`,
// 0x7c restarts it
HfsmState* io_csm_closed_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* b = static_cast<IoCsm*>(h->behaviour.get());
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    const u16 type = msg->type;
    if (type == 100) {
        Chest* c = b->listener.target.get();
        reinterpret_cast<u32 (*)(Chest*, u32)>(c->vt.get()[2])(c, 1);
        return nullptr;
    }
    if (type == 0x3f7) {
        chest_close(b->listener.object.get());
        return nullptr;
    }
    if (type == 0x3f9) {
        chest_msg_3f9(b->listener.object.get());
        return nullptr;
    }
    if (type == 0x40c || type == 0x3f1) {
        HfsmState* cur = h->state.get();
        cur->vt->exit(cur, self, h, msg);
        game::hfsm_used_up(h);
        return &io_csm_of_root(parent)->opened;
    }
    if (type == 0x7c) {
        HfsmState* cur = h->state.get();
        cur->vt->exit(cur, self, h, msg);
        io_csm_start(b, h);
        return &io_csm_of_root(parent)->closed;
    }
    return parent->vt->handle(parent, h, msg);
}

// @gow1 003675b8  opened: only 0x7c (restart) is its own
HfsmState* io_csm_opened_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* b = static_cast<IoCsm*>(h->behaviour.get());
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    if (u16(msg->type) != 0x7c) return parent->vt->handle(parent, h, msg);
    HfsmState* cur = h->state.get();
    cur->vt->exit(cur, self, h, msg);
    io_csm_start(b, h);
    return &io_csm_of_root(parent)->closed;
}

// @gow1 000dff04
HfsmState* io_csm_enter(Behaviour* bb, Hfsm* h, HfsmMsg*) {
    auto* b = static_cast<IoCsm*>(bb);
    io_csm_start(b, h);
    return &b->closed;
}

// the listener (vtable 0x4d3140): dropping it deletes the chest it drives (+4)
// @gow1 003671ac @gow2 003ae65c @gow2 003b2a44 @gow2 003ade34
void io_csm_listener_destruct(BehaviourListener<Chest>* l);
// @gow1 00367534 @gow2 003ae6c8 @gow2 003b2ab0 @gow2 003adea0
void io_csm_listener_delete(BehaviourListener<Chest>* l);
// @gow1 0036705c
s32 io_csm_listener_slot_7(BehaviourListener<Chest>*) { return 0; }

#define LF(f) reinterpret_cast<ListenerFn>(f)
static const ListenerFn k_io_csm_listener_vt[8] = {   // @gow1 004d3140
    LF(io_csm_listener_destruct), LF(io_csm_listener_delete), LF(listener_slot_2), LF(listener_slot_3),
    LF(listener_slot_4), LF(listener_slot_5), LF(listener_slot_6), LF(io_csm_listener_slot_7),
};
#undef LF

namespace {
void delete_owned(Chest* c) {
    if (c) reinterpret_cast<void (*)(Chest*)>(c->vt.get()[1])(c);
}
}  // namespace

void io_csm_listener_destruct(BehaviourListener<Chest>* l) {
    Chest* c = l->target.get();
    l->vt = k_io_csm_listener_vt;
    delete_owned(c);
    l->vt = k_listener_base_vt;
}
void io_csm_listener_delete(BehaviourListener<Chest>* l) {
    io_csm_listener_destruct(l);
    mem::free_checked(l);
}

HfsmState* hfsm_state_handle_none(HfsmState*, Hfsm*, HfsmMsg*);                 // hero_break.cpp
void hfsm_state_exit_none(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*);
void hfsm_child_state_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg);

static const HfsmStateVt k_io_csm_root_vt = {hfsm_state_handle_none, hfsm_state_exit_none};       // @gow1 004d3168
static const HfsmStateVt k_io_csm_closed_vt = {io_csm_closed_handle, hfsm_child_state_exit};      // @gow1 004d3178
static const HfsmStateVt k_io_csm_opened_vt = {io_csm_opened_handle, hfsm_child_state_exit};      // @gow1 004d3188

// @gow1 00367824 @gow2 003aecd8 @gow2 003b3118 @gow2 003ae4b0  slot 0
void io_csm_destruct(Behaviour* bb);
// @gow1 00367784  slot 1
void io_csm_destroy(Behaviour* bb);

static const BehaviourVt k_io_csm_vt = {io_csm_destruct, io_csm_destroy, io_csm_enter};   // @gow1 004d3108

void io_csm_destruct(Behaviour* bb) {
    auto* b = static_cast<IoCsm*>(bb);
    b->vt = &k_io_csm_vt;
    b->listener.vt = k_io_csm_listener_vt;
    delete_owned(b->listener.target.get());   // (+8: the target, as on the PS3)
    b->listener.vt = k_listener_base_vt;
    b->vt = &g_behaviour_base_vt;
}
void io_csm_destroy(Behaviour* bb) {
    io_csm_destruct(bb);
    mem::free(bb);
}

// @gow1 000dfe2c  IO_CSM's behaviour-type create slot
void* io_csm_create(behavior::BehaviorType*) {
    auto* o = static_cast<IoCsm*>(mem::heap_alloc(mem::heap_current(), sizeof(IoCsm), 0x10));
    o->vt = &k_io_csm_vt;
    o->listener.vt = k_listener_base_vt;   // the base constructor's table, replaced right away
    o->listener.target = nullptr;
    o->listener.vt = k_io_csm_listener_vt;
    o->listener.object = nullptr;
    o->root.vt = &k_io_csm_root_vt;
    o->closed.parent = &o->root;
    o->closed.vt = &k_io_csm_closed_vt;
    o->opened.parent = &o->root;
    o->opened.vt = &k_io_csm_opened_vt;
    return o;
}

}  // namespace gowc::engine

namespace gowc::game {
// @gow1 0006bd34 @gow1 0006bd84 @gow2-open 0010fa98 @gow2-open 0011079c @gow2-open 0011cdf8 @gow2-open 0011e36c
void chest_static_init() { engine::g_chest_statics.tmpl_pool = engine::chest_no_pool(); }
}  // namespace gowc::game
