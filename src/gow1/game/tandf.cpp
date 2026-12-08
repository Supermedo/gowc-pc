// SuperMedo God of War Collection PC - decompiled GOW1: the TAndF ("turn and flourish") actor, a crank or
// wheel the player winds up (0x6dc00..0x6f3dc), and the IO_TAndF behaviour on its HFSM (0xe01dc, 0xe0104,
// 0x3678ac..0x368074).
// The actor (vtable 0x4d1d88) is like a chest (chest.cpp): its wind position (+0x1d0) runs 0..1 while the
// player turns it and becomes 2 when done (the flourish). Without "Use Sync Joint" the position drives its
// IO TandF Anim; with it the instance itself rises with the player's sync joint and falls back when let go.
// It posts event 0x3ff (percentage, speed * 100) like a chest and plays its loop / ratchet / flourish sounds
// on its two class 26 nodes.
#include "gow1/foe/actor_util.h"
#include "gow1/game/game_object.h"
#include "gow1/game/chest.h"
#include "gow1/core/behavior_types.h"
#include "gow1/core/trig.h"
#include "gow1/engine/anim_swap.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/model.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/listener.h"
#include "gow1/game/script_entities.h"
#include "gow1/rope/creature.h"

namespace gowc::engine {
void c26_obj_set_pitch(void* o, s32 v);   // 0x1aebd8 (foe/stance_speed.cpp) a class-26 sound's pitch
}
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"

#include <cmath>
#include <cstring>

namespace gowc::engine { be<f32>* vec4_set_up(be<f32>* v); }   // actor_root_b.cpp
extern "C" {
// not decompiled yet
extern gowc::be<gowc::f32> g_0052b750;   // the frame's scaled step
extern gowc::be<gowc::f32> g_00539bf8;   // the gravity scale
extern gowc::u8 g_0052bbc0[0x2c];        // +0x28: the "unset" height
}

namespace gowc::game {
extern be<u32> g_wad_info_prefilling;   // 0x561e54 behaviours.cpp
u32 saved_tandf_find(engine::Instance* in, u8* state, void* actor);   // 0xdc360 behaviours.cpp
u8* level_perm_or_innermost();
}  // namespace gowc::game



namespace gowc::engine {

extern const ActorFn k_grab_handles_vt[2];               // 0x4d1c78 actor.cpp
void* grab_handles_alloc(u32);                           // 0xd8d5c actor.cpp
void grab_handles_find(GrabHandles* h, Model* model);    // 0xd8b54 actor.cpp
void c26_obj_stop(struct C26Obj* o);                     // 0x1b04a0
void c26_obj_play(struct C26Obj* o, u32 sound);          // 0x1af2f0
struct PushPullData;
PushPullData* push_pull_data(Hfsm* h);                   // 0xe052c push_pull.cpp
u32 actor_slot_ret0(Actor*);                             // actor.cpp
void actor_slot_nop(Actor*);
f32 actor_slot_one(Actor*);
void actor_set_facing(Actor* a, Vec4 v);
f32 push_object_slot_zero(PushObject*);
f32 push_object_slot_two(PushObject*);
f32 push_object_slot_half(PushObject*);
void push_object_slot_vec_nop(PushObject*, Vec4);

// the TAndF template entry (0x170 bytes, tandf_init 0x6db64 in game_templates.cpp)
struct TandfTemplate {
    u8 _00[0x14];
    be<f32> acc;                  // 0x14 added to the speed each frame while turned
    be<f32> dec;                  // 0x18 taken off per second otherwise
    be<f32> max_windup;           // 0x1c
    be<f32> max_unwind;           // 0x20
    be<f32> tf_time;              // 0x24 the input pause after which it unwinds
    char grab_sound[0x18];        // 0x28
    char tandf_loop[0x18];        // 0x40
    char flourish_sound[0x18];    // 0x58
    char reset_sound[0x18];       // 0x70
    char pl_grab_anim[0x18];      // 0x88
    char pl_tandf_anim[0x18];     // 0xa0
    char pl_flourish_anim[0x18];  // 0xb8
    char io_tandf_anim[0x18];     // 0xd0
    char io_flourish_anim[0x18];  // 0xe8
    char io_idle_anim[0x18];      // 0x100
    be<f32> final_sync_y;         // 0x118 the height (/16) a sync-joint TAndF rises to
    be<s32> ratch_fcount;         // 0x11c forward ratchet clicks over the whole turn
    be<s32> ratch_bcount;         // 0x120 backward ones
    char ratch_fwd_sound[0x18];   // 0x124
    char ratch_back_sound[0x18];  // 0x13c
    be<u32> bits;                 // 0x154 1 Use Sync Joint, 2 Show R2
    be<f32> handle_y_range;       // 0x158
    be<f32> handle_xz_range;      // 0x15c
    be<f32> handle_angle;         // 0x160 degrees
    be<f32> handle_behind_range;  // 0x164
    be<f32> full_volume_y_vel;    // 0x168
    be<s16> max_volume_change;    // 0x16c per second
    u8 _16e[2];
};
GOWC_SIZE(TandfTemplate, 0x170);

// the sounds a frame asks for (+0x1d8)
enum : u32 {
    kTandfLooping = 0x008,   // the loop plays on body2
    kTandfGrab = 0x010,
    kTandfReset = 0x020,
    kTandfFlourish = 0x040,
    kTandfGrabbed = 0x080,   // the grab sound played (kept until let go)
    kTandfRatchFwd = 0x100,
    kTandfRatchBack = 0x200,
    kTandfLift = 0x400,      // a sync-joint TAndF reached the top (the hero's lift voice)
};
// +0x1e0
enum : u32 {
    kTandfHasIdle = 1,   // the IO Idle Anim exists
    kTandfHeld = 2,      // somebody turns it (its base height taken)
    kTandfDone = 4,      // flourished
};

struct Tandf : Actor {
    bep<TandfTemplate> tmpl;    // 0x1ac
    be<f32> speed;              // 0x1b0
    be<s32> percent;            // 0x1b4 last posted (event 0x3ff)
    be<s32> speed_percent;      // 0x1b8
    be<u32> event_arg;          // 0x1bc the IO_TAndF data's +4
    be<s32> current_anim;       // 0x1c0 0 turn, 1 flourish, 2 idle (-1 none)
    be<u32> event_instance;     // 0x1c4 the turning actor's instance
    bep<Obj> anim;              // 0x1c8 the model's animation player
    bep<GrabHandles> handles;   // 0x1cc
    be<f32> wind;               // 0x1d0 0..1 turned, 2 done (the saved state)
    be<f32> base_y;             // 0x1d4 the instance's height when first held (g_0052bbc0 +0x28: unset)
    be<u32> sounds;             // 0x1d8 kTandf*
    be<s32> volume;             // 0x1dc the loop's volume (0..0x400)
    be<u32> bits;               // 0x1e0 kTandfHasIdle...
    u8 always_on;               // 0x1e4 g_00539594 or a WadInfo prefill was running at construction
    u8 _1e5[3];
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Tandf, tmpl, 0x1ac);
GOWC_OFFSET(Tandf, wind, 0x1d0);
GOWC_OFFSET(Tandf, always_on, 0x1e4);
#pragma clang diagnostic pop
GOWC_SIZE(Tandf, 0x1e8);

namespace {
be<u32>& instance_kind_flags(Instance* in) { return *reinterpret_cast<be<u32>*>(&in->children[13]); }
be<f32>& anim_speed(Obj* anim) { return *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(anim) + 0x3c); }
u8* anim_record(Obj* anim) { return ptr<u8>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(anim) + 0x1c))); }
f32 unset_y() { return *reinterpret_cast<const be<f32>*>(g_0052bbc0 + 0x28); }   // FLT_MAX
C26Obj* sound_node(bep<Obj>& n) { return reinterpret_cast<C26Obj*>(n.get()); }
void play_named(bep<Obj>& node, const char* name) {
    if (void* s = find_named(name)) c26_obj_play(sound_node(node), addr_of(s));
}
// the turning actor's slot 11 (its grab state: +0xd6 the move, +0xe2 the sync joint)
u8* turner_state(Actor* turner) { return reinterpret_cast<u8* (*)(Actor*)>(turner->vt.get()[11])(turner); }
}  // namespace

// ---- the unit's pools

// @gow1 0006ded0
void tandf_free(void* p) { mem::pool_free(g_tandf_statics.pool.get(), p); }
// @gow1 0006e054  a TAndF entry back to its pool
void tandf_entry_free(void* p) { mem::pool_free(g_tandf_statics.tmpl_pool.get(), p); }
// @gow1 0006e100
void tandf_pool_destroy() {
    mem::pool_destroy(g_tandf_statics.pool.get());
    g_tandf_statics.pool = nullptr;
}
// @gow1 0006e13c  the pool (0x1f0-byte slots on the permanent level's heap), made once
void tandf_pool_create() {
    if (g_tandf_statics.pool) return;
    u8* level = game::level_perm_or_innermost();
    g_tandf_statics.pool = mem::pool_create(*reinterpret_cast<bep<mem::Heap>*>(level + 0x74), 0x1f0, 4, 4, 0x10);
}
// @gow1 0006e1ac  (the size argument is not used)
void* tandf_alloc(u32) {
    if (!g_tandf_statics.pool) tandf_pool_create();
    return mem::pool_alloc(g_tandf_statics.pool.get());
}

// ---- the actor

// @gow1 0006dc00  message 0x3f7: back to the start
void tandf_close(Tandf* a) {
    instance_kind_flags(a->instance.get()) = u32(instance_kind_flags(a->instance.get())) | 0x80200000u;
    a->wind = 0.0f;
    a->bits = u32(a->bits) & ~kTandfDone;
}

// @gow1 0006dc58  message 0x3f9 (nothing)
void tandf_msg_3f9(Tandf*) {}

// @gow1 0006dcbc  event 0x3ff (wind percentage, speed * 100) posted when either changed
void tandf_post_progress(f32 t, f32 len, f32 speed, Tandf* a) {
    const f32 scale = 100.0f;
    s32 pct = s32((t * scale) / len + 0.5f);
    if (pct <= 0) {
        pct = 0;
    } else if (pct > 99) {
        pct = t >= len ? 100 : 99;
    }
    const s32 sp = s32(speed * scale);
    if (s32(a->percent) == pct && s32(a->speed_percent) == sp) return;
    a->percent = pct;
    a->speed_percent = sp;
    if (Actor* l = a->link2.get()) a->event_instance = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(l) + 4));
    game::script_event_post(0x3ff, u32(pct), a->event_arg, u32(sp), ptr<Instance>(u32(a->event_instance)));
}

// @gow1 0006ddb8  the handle ranges from the template; whether it has an idle animation
void tandf_load_template(Tandf* a) {
    TandfTemplate* t = a->tmpl.get();
    GrabHandles* h = a->handles.get();
    const f32 y = t->handle_y_range;
    const f32 xz = t->handle_xz_range;
    const f32 s = math::sin_cos((f32(t->handle_angle) / 180.0f) * 3.141592f, 1);
    h->_34 = f32(a->tmpl->handle_behind_range);
    h->_30 = s;
    h->_28 = y;
    h->_2c = xz;
    if (Obj* anim = a->anim.get()) {
        if (anim_record_find_anim(anim_record(anim), name_hash(a->tmpl->io_idle_anim, 0), 0) != -1)
            a->bits = u32(a->bits) | kTandfHasIdle;
    }
    a->current_anim = -1;
}

// @gow1 0006de9c @gow2-open 0009a5d8 @gow2-open 000d5014 @gow2-open 000d5edc  slot 3
void tandf_reset(Tandf* a, u32) {
    actor_reset(a);
    tandf_load_template(a);
}

// @gow1 0006ea60  plays IO TandF Anim (0), IO Flourish Anim (1) or IO Idle Anim (2); nothing when missing
void tandf_play(Tandf* a, s32 which) {
    u8* rec = anim_record(a->anim.get());
    const char* name;
    if (which == 1) name = a->tmpl->io_flourish_anim;
    else if (which == 0) name = a->tmpl->io_tandf_anim;
    else if (which == 2) name = a->tmpl->io_idle_anim;
    else return;
    const s32 clip = anim_record_find_anim(rec, name_hash(name, 0), 0);
    if (clip == -1) return;
    anim_play_clip(a->anim.get(), u32(clip), nullptr, 0, 1, 0);
    a->current_anim = which;
}

// @gow1 0006e21c  a sync-joint TAndF follows the turning actor's sync joint (its height above the base);
// its vertical speed is what that took this frame
void tandf_follow_joint(Tandf* a) {
    Actor* turner = a->link2.get();
    u8* st = turner_state(turner);
    Instance* in = a->instance.get();
    const s32 j = *reinterpret_cast<be<s16>*>(st + 0xe2);
    Model* m = turner->instance->model.get();
    const f32 y = f32(a->base_y) + f32(m->local_joints.get()[j].m[13]);
    a->vel.y = (y - f32(in->local.m[13])) / f32(g_0052b750);
    in->local.m[13] = y;
    node_touch(in);
}

// @gow1 0006f0cc  a sync-joint TAndF without its turner: done, it rises to the top (gravity upwards, the
// flourish sound when it gets there); otherwise it is reset and falls back to its base (the reset sound)
void tandf_fall(Tandf* a) {
    const f32 dt = g_0052b750;
    Instance* in = a->instance.get();
    f32 px = in->local.m[12], py = in->local.m[13], pz = in->local.m[14], pw = in->local.m[15];
    if (f32(a->wind) == 2.0f) {
        const f32 top = std::fmaf(a->tmpl->final_sync_y, 16.0f, a->base_y);
        if (top <= py) return;
        const f32 vx = f32(a->vel.x) + 0.0f, vz = f32(a->vel.z) + 0.0f, vw = f32(a->vel.w) + 0.0f;
        const f32 vy = std::fmaf(f32(g_0052b750) * f32(g_00539bf8), 16.0f, a->vel.y);
        a->vel.x = vx;
        a->vel.z = vz;
        a->vel.w = vw;
        a->vel.y = vy;
        py = std::fmaf(dt, vy, py);
        if (top < py) {
            a->vel.y = 0.0f;
            a->sounds = u32(a->sounds) | kTandfFlourish;
            py = top;
        }
        pw = std::fmaf(dt, vw, pw);
        px = std::fmaf(dt, vx, px);
        pz = std::fmaf(dt, vz, pz);
    } else {
        a->speed = 0.0f;
        a->wind = 0.0f;
        if (py <= f32(a->base_y)) {
            a->vel.y = 0.0f;
            return;
        }
        const f32 vx = f32(a->vel.x) + 0.0f, vz = f32(a->vel.z) + 0.0f, vw = f32(a->vel.w) + 0.0f;
        const f32 vy = std::fmaf(f32(g_0052b750) * f32(g_00539bf8), -16.0f, a->vel.y);
        a->vel.x = vx;
        a->vel.z = vz;
        a->vel.w = vw;
        a->vel.y = vy;
        py = std::fmaf(dt, vy, py);
        pw = std::fmaf(dt, vw, pw);
        px = std::fmaf(dt, vx, px);
        pz = std::fmaf(dt, vz, pz);
        if (py < f32(a->base_y)) {
            a->vel.y = 0.0f;
            py = a->base_y;
            a->sounds = u32(a->sounds) | kTandfReset;
        }
    }
    in->local.m[12] = px;
    in->local.m[13] = py;
    in->local.m[14] = pz;
    in->local.m[15] = pw;
    node_touch(in);
}

namespace {
// the loop sound's pitch from a speed fraction (0..1 over -0x8000..0x7fff)
void loop_pitch(Tandf* a, f32 frac) { engine::c26_obj_set_pitch(a->body2.get(), s32(frac * 65535.0f) - 0x8000); }
// does a step from `prev` to `cur` cross a multiple of `step`?
bool crosses(f32 prev, f32 cur, f32 step) { return s32(cur / step) != s32(prev / step); }
}  // namespace

// @gow1 0006f3dc  slot 2, the frame: held, the speed builds up with the player's turning and the wind
// position moves on until it completes (the flourish); let go, it unwinds. The animation (or, with a sync
// joint, the height) follows, the loop sound's pitch and volume track the speed, and the ratchet clicks
// every 1 / count of the turn.
u32 tandf_update(Tandf* a, u32) {
    Instance* in = a->instance.get();
    const u32 old = a->sounds;
    a->sounds = old & kTandfGrabbed;
    if (f32(a->base_y) == unset_y()) {   // the first frame
        const f32 y = in->local.m[13];
        a->base_y = y;
        if (f32(a->wind) == 2.0f) {   // done in the saved state: straight to the end
            if (!(u32(a->tmpl->bits) & 1)) {
                tandf_play(a, 1);
                anim_speed(a->anim.get()) = 100.0f;
                anim_player_update(a->anim.get());
            } else {
                in->local.m[13] = std::fmaf(a->tmpl->final_sync_y, 16.0f, y);
                node_touch(in);
            }
            a->bits = u32(a->bits) | kTandfDone;
            instance_kind_flags(in) = u32(instance_kind_flags(in)) & ~0x200000u;
        }
    }
    const bool free = s32(a->_17c) == -1;
    if (!free) {
        if (!(u32(a->bits) & kTandfHeld)) {
            a->bits = u32(a->bits) | kTandfHeld;
            a->base_y = f32(in->local.m[13]);
        }
    } else if (u32(a->bits) & kTandfHeld) {
        a->bits = u32(a->bits) & ~kTandfHeld;
    }

    TandfTemplate* t = a->tmpl.get();
    const f32 dt = g_0052b750;
    f32 prev;   // the wind position (or the height above the base) before this frame
    bool turning;
    if (!(u32(t->bits) & 1)) {
        prev = a->wind;
        if (!(u32(a->bits) & kTandfHasIdle)) {
            turning = !free;
        } else if (!free) {
            if (f32(a->wind) < 2.0f) {
                if (*reinterpret_cast<be<s16>*>(turner_state(a->link2.get()) + 0xd6) != 0x60) {
                    anim_speed(a->anim.get()) = 1.0f;   // not turning yet: the idle keeps playing
                    return 0;
                }
                if (s32(a->current_anim) != 0) tandf_play(a, 0);
                anim_speed(a->anim.get()) = 0.0f;
                t = a->tmpl.get();
            }
            turning = true;
        } else {
            if (f32(a->wind) == 0.0f) {
                if (s32(a->current_anim) != 2) tandf_play(a, 2);
                anim_speed(a->anim.get()) = 1.0f;
                return 0;
            }
            turning = false;
        }
    } else {
        prev = f32(in->local.m[13]) - f32(a->base_y);
        turning = !free;
    }
    if (turning && 2.0f <= f32(a->wind)) turning = false;

    if (turning) {
        if (!(u32(a->sounds) & kTandfGrabbed)) a->sounds = u32(a->sounds) | kTandfGrab;
        f32 sp = a->speed;
        const f32 w0 = a->wind;
        const f32 w = std::fmaf(sp * dt, 0.25f, w0);
        a->wind = w;
        if (!(w >= 1.0f)) {
            const f32 input = rope::g_grab_search._28;   // 0x53aef4 (s74: was an unwritten stub)
            if (input <= 0.0f) {
                sp = sp + f32(t->acc);
                if (f32(t->max_windup) <= sp) sp = t->max_windup;
                a->speed = sp;
            } else if (f32(t->tf_time) < input) {
                sp = sp - f32(t->dec) * dt;
                if (sp <= -f32(t->max_unwind)) sp = -f32(t->max_unwind);
                a->speed = sp;
            }
            if (sp < 0.0f && w <= 0.0f) {
                if (0.0f < w0) a->sounds = u32(a->sounds) | kTandfReset;
                a->wind = 0.0f;
                a->speed = 0.0f;
            }
        } else {
            a->wind = 2.0f;
            if (!(u32(t->bits) & 1)) {
                a->sounds = u32(a->sounds) | kTandfFlourish;
                if (a->anim) {
                    tandf_play(a, 1);
                    t = a->tmpl.get();
                }
            } else {
                a->sounds = u32(a->sounds) | kTandfLift;
            }
        }
        if (u32(t->bits) & 1) tandf_follow_joint(a);
    } else {
        a->sounds = u32(a->sounds) & ~kTandfGrabbed;
        if (!(u32(t->bits) & 1)) {
            const f32 w = a->wind;
            if (0.0f < w && w < 2.0f) {
                f32 sp = a->speed;
                if (0.0f <= sp) sp = 0.0f;
                a->speed = sp;
                const f32 nw = std::fmaf(sp * dt, 0.25f, w);
                a->wind = nw;
                f32 s2 = sp - f32(t->dec) * dt;
                if (s2 <= -f32(t->max_unwind)) s2 = -f32(t->max_unwind);
                a->speed = s2;
                if (nw <= 0.0f) {
                    a->wind = 0.0f;
                    a->speed = 0.0f;
                }
            }
        } else {
            tandf_fall(a);
        }
    }

    if (!(u32(a->bits) & kTandfDone)) tandf_post_progress(a->wind, 1.0f, a->speed, a);
    t = a->tmpl.get();
    if (!(u32(t->bits) & 1)) {
        // the animation follows the wind position; the loop plays while it is not at the start
        if (Obj* anim = a->anim.get()) {
            bool looping = false;
            if (f32(a->wind) == 2.0f) {
                if (!(u32(a->bits) & kTandfDone)) anim_speed(anim) = 1.0f;
            } else {
                const f32 at = anim_player_length(anim) * f32(a->wind);
                anim_player_seek(a->anim.get(), at);
                anim_speed(a->anim.get()) = 0.0f;
                Obj* an = a->anim.get();
                if (!(u16(an->state) & kObjStateActive)) {
                    ObjClass* m = obj_class_of(an);
                    m->vt->activate(m, an);
                }
                if (0.0f < at) {
                    if (!(old & kTandfLooping)) play_named(a->body2, a->tmpl->tandf_loop);
                    const f32 un = a->tmpl->max_unwind;
                    f32 mx = a->tmpl->max_windup;
                    if (mx <= un) mx = un;
                    loop_pitch(a, std::fabs(f32(a->speed)) / mx);
                    a->sounds = u32(a->sounds) | kTandfLooping;
                    looping = true;
                }
            }
            if (!looping && (old & kTandfLooping)) c26_obj_stop(sound_node(a->body2));
        }
        t = a->tmpl.get();
        const f32 w = a->wind;
        if (f32(a->speed) < 0.0f) {
            if (s32(t->ratch_bcount) != 0 && crosses(prev, w, 1.0f / f32(s32(t->ratch_bcount))))
                a->sounds = u32(a->sounds) | kTandfRatchBack;
        } else if (s32(t->ratch_fcount) != 0) {
            const f32 step = 1.0f / f32(s32(t->ratch_fcount));
            if (crosses(prev, w, step) || (prev == 0.0f && w != 0.0f)) a->sounds = u32(a->sounds) | kTandfRatchFwd;
        }
    } else {
        // the loop's pitch and volume follow the vertical speed
        const f32 vy = a->vel.y;
        if (vy == 0.0f) {
            if (old & kTandfLooping) c26_obj_stop(sound_node(a->body2));
        } else {
            if (!(old & kTandfLooping)) play_named(a->body2, t->tandf_loop);
            const f32 av = std::fabs(vy);
            loop_pitch(a, av / 160.0f);
            s32 vol = s32((av / (f32(a->tmpl->full_volume_y_vel) * 16.0f)) * 1024.0f);
            if (vol > 0x400) vol = 0x400;
            const s32 cur = a->volume;
            const s32 step = s32(f32(s32(s16(a->tmpl->max_volume_change))) * dt);
            if (step < vol - cur) vol = cur + step;
            else if (vol - cur < -step) vol = cur - step;
            c26_obj_set_flags(a->body2.get(), u32(vol));
            a->volume = vol;
            a->sounds = u32(a->sounds) | kTandfLooping;
        }
        if (Obj* anim = a->anim.get()) anim_speed(anim) = 0.0f;
        t = a->tmpl.get();
        const f32 dy = f32(in->local.m[13]) - f32(a->base_y);
        if (f32(a->vel.y) < 0.0f) {
            if (s32(t->ratch_bcount) != 0 &&
                crosses(prev, dy, (f32(t->final_sync_y) * 16.0f) / f32(s32(t->ratch_bcount))))
                a->sounds = u32(a->sounds) | kTandfRatchBack;
        } else if (s32(t->ratch_fcount) != 0) {
            const f32 step = (f32(t->final_sync_y) * 16.0f) / f32(s32(t->ratch_fcount));
            if (crosses(prev, dy, step) || (prev == 0.0f && f32(a->wind) != 0.0f))
                a->sounds = u32(a->sounds) | kTandfRatchFwd;
        }
    }

    if (u32(a->sounds) == 0) return 0;
    t = a->tmpl.get();
    if (u32(a->sounds) & kTandfGrab) {
        play_named(a->body, t->grab_sound);
        a->sounds = u32(a->sounds) | kTandfGrabbed;
    }
    const u32 f = a->sounds;
    if (f & kTandfFlourish) play_named(a->body, a->tmpl->flourish_sound);
    if (f & kTandfReset) play_named(a->body, a->tmpl->reset_sound);
    if (f & kTandfRatchFwd) play_named(a->body, a->tmpl->ratch_fwd_sound);
    if (f & kTandfRatchBack) play_named(a->body, a->tmpl->ratch_back_sound);
    if (f & kTandfLift) play_named(a->body, "SND_HERO_LIFTVOC");
    return 0;
}

// @gow1 0006eb68  (re)starts a TAndF actor on entry `t`: the level's saved wind position (unless it is
// always on), its basis from the instance, grab handles, reset, the turn (or idle) animation, its sounds
void tandf_init(Tandf* a, TandfTemplate* t, u32 arg) {
    Instance* in = a->instance.get();
    in->_f8 = -1;
    actor_bind_model(a);
    a->tmpl = t;
    Model* model = in->model.get();
    a->anim = model->anim.get();
    u8 saved[4] = {};
    u32 have_saved = 0;
    if (!a->always_on) have_saved = game::saved_tandf_find(in, saved, a);
    instance_kind_flags(in) = u32(instance_kind_flags(in)) | 0x80200000u;
    const Mat4 m = in->local;
    for (int r = 0; r < 4; ++r) {
        a->basis[r].x = m.m[r * 4 + 0];
        a->basis[r].y = m.m[r * 4 + 1];
        a->basis[r].z = m.m[r * 4 + 2];
        a->basis[r].w = m.m[r * 4 + 3];
    }
    if (Obj* c39 = a->c39.get()) *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(c39) + 0x130) = 4.0f;
    if (!a->handles) {
        auto* h = static_cast<GrabHandles*>(grab_handles_alloc(0x38));
        h->vt = k_grab_handles_vt;
        a->handles = h;
    }
    grab_handles_find(a->handles.get(), model);
    a->bits = 0;
    reinterpret_cast<void (*)(Actor*, u32)>(a->vt.get()[3])(a, 0);
    if (a->anim) {
        if (!(u32(a->bits) & kTandfHasIdle)) {
            tandf_play(a, 0);
            anim_speed(a->anim.get()) = 0.0f;
        } else {
            tandf_play(a, 2);
            anim_speed(a->anim.get()) = 1.0f;
        }
    }
    a->event_arg = arg;
    a->volume = 0;
    a->percent = 0;
    a->event_instance = 0;
    a->sounds = 0;
    if (!a->body2) a->body2 = actor_make_body(in, static_cast<Node*>(a->body.get()));
    c26_obj_set_follow(a->body, 3);
    c26_obj_set_follow(a->body2, 3);
    a->wind = 0.0f;
    a->speed = 0.0f;
    *reinterpret_cast<be<u32>*>(&a->base_y) = u32(*reinterpret_cast<const be<u32>*>(g_0052bbc0 + 0x28));
    a->state = (u32(a->state) & 0xfffff800u) | 1;
    if (have_saved) std::memcpy(&a->wind, saved, 4);
}

// @gow1 00355e98  slot 14
GrabHandles* tandf_handles(Tandf* a) { return a->handles; }

void tandf_destruct(Tandf* a);
void tandf_delete(Tandf* a);

#define AF(f) reinterpret_cast<ActorFn>(f)
const ActorFn k_tandf_vt[31] = {   // @gow1 004d1d88
    AF(tandf_destruct), AF(tandf_delete), AF(tandf_update), AF(tandf_reset), AF(::gowc::engine::vec4_set_up), AF(actor_place),
    AF(actor_slot_ret0), AF(actor_slot_nop), AF(foe::actor_hurt), AF(actor_set_facing), AF(actor_slot_ret0),
    AF(actor_slot_ret0), AF(actor_slot_ret0), AF(actor_slot_ret0), AF(tandf_handles), AF(actor_slot_ret0),
    AF(actor_slot_ret0), AF(actor_slot_nop), AF(actor_slot_nop), AF(actor_slot_nop), AF(actor_slot_ret0),
    AF(push_object_slot_vec_nop), AF(push_object_slot_zero), AF(push_object_slot_two),
    AF(push_object_slot_half), AF(actor_slot_one), AF(actor_slot_ret0), AF(actor_slot_ret0), AF(actor_slot_ret0),
    AF(foe::actor_aim_point), AF(actor_slot_ret0),
};
#undef AF

// @gow1 0006df74 @gow1 0006dfe4  slot 0
void tandf_destruct(Tandf* a) {
    GrabHandles* h = a->handles.get();
    a->vt = k_tandf_vt;
    if (h) reinterpret_cast<void (*)(GrabHandles*)>(h->vt.get()[1])(h);
    engine::actor_destruct_body(a);
}
// @gow1 0006df00  slot 1
void tandf_delete(Tandf* a) {
    tandf_destruct(a);
    tandf_free(a);
}

// @gow1 0006ef94 @gow1 0006f030
void tandf_construct(Tandf* a, Obj* owner, TandfTemplate* t, u32 arg) {
    actor_construct(a, owner);
    a->vt = k_tandf_vt;
    a->always_on = (u32(game::g_script_entity_lists._f8) != 0 || u32(game::g_wad_info_prefilling) != 0) ? 1 : 0;
    a->handles = nullptr;
    tandf_init(a, t, arg);
}

// =========================================================================================================
// IO_TAndF: the behaviour on a TAndF actor's HFSM (the IO_CSM shape, chest.cpp)

struct IoTandfData {
    be<s32> entry;    // 0x00 TAndF template entry
    be<u32> arg;      // 0x04 the actor's event arg
};

struct IoTandf : Behaviour {
    BehaviourListener<Tandf> listener;   // 0x04
    HfsmState root;                      // 0x10
    HfsmChildState idle;                 // 0x14 the first state
    HfsmChildState used;                 // 0x1c
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(IoTandf, listener, 0x04);
GOWC_OFFSET(IoTandf, root, 0x10);
GOWC_OFFSET(IoTandf, used, 0x1c);
#pragma clang diagnostic pop
GOWC_SIZE(IoTandf, 0x24);

namespace {
IoTandf* io_tandf_of_root(HfsmState* root) { return reinterpret_cast<IoTandf*>(reinterpret_cast<u8*>(root) - 0x10); }

// the actor made (first time) or restarted from the HFSM's data, tied to the listener
void io_tandf_start(IoTandf* b, Hfsm* h) {
    auto* data = reinterpret_cast<IoTandfData*>(push_pull_data(h));
    const u32 arg = data->arg;
    if (Tandf* a = b->listener.object.get()) {
        tandf_init(a, reinterpret_cast<TandfTemplate*>(vfs::template_instance(g_tandf_statics.tmpl.get(), u16(s32(data->entry)), true)), arg);
    } else {
        auto* t = reinterpret_cast<TandfTemplate*>(vfs::template_instance(g_tandf_statics.tmpl.get(), u16(s32(data->entry)), true));
        auto* n = static_cast<Tandf*>(tandf_alloc(0x1e8));
        tandf_construct(n, &h->obj, t, arg);
        b->listener.object = n;
    }
    Tandf* a = b->listener.object.get();
    b->listener.target = a;
    if (a) *reinterpret_cast<bep<void>*>(reinterpret_cast<u8*>(a) + 0x19c) = &b->listener;
}
}  // namespace

// @gow1 00367ab4  idle: 100 runs the actor's frame, 0x3f7 resets it, 0x40c / 0x3f1 (used) go to `used`,
// 0x7c restarts it
HfsmState* io_tandf_idle_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* b = static_cast<IoTandf*>(h->behaviour.get());
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    const u16 type = msg->type;
    if (type == 100) {
        Tandf* a = b->listener.target.get();
        reinterpret_cast<u32 (*)(Tandf*, u32)>(a->vt.get()[2])(a, 1);
        return nullptr;
    }
    if (type == 0x3f7) {
        tandf_close(b->listener.object.get());
        return nullptr;
    }
    if (type == 0x3f9) {
        tandf_msg_3f9(b->listener.object.get());
        return nullptr;
    }
    if (type == 0x40c || type == 0x3f1) {
        HfsmState* cur = h->state.get();
        cur->vt->exit(cur, self, h, msg);
        game::hfsm_used_up(h);
        return &io_tandf_of_root(parent)->used;
    }
    if (type == 0x7c) {
        HfsmState* cur = h->state.get();
        cur->vt->exit(cur, self, h, msg);
        io_tandf_start(b, h);
        return &io_tandf_of_root(parent)->idle;
    }
    return parent->vt->handle(parent, h, msg);
}

// @gow1 00367e08  used: only 0x7c (restart) is its own
HfsmState* io_tandf_used_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* b = static_cast<IoTandf*>(h->behaviour.get());
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    if (u16(msg->type) != 0x7c) return parent->vt->handle(parent, h, msg);
    HfsmState* cur = h->state.get();
    cur->vt->exit(cur, self, h, msg);
    io_tandf_start(b, h);
    return &io_tandf_of_root(parent)->idle;
}

// @gow1 000e01dc
HfsmState* io_tandf_enter(Behaviour* bb, Hfsm* h, HfsmMsg*) {
    auto* b = static_cast<IoTandf*>(bb);
    io_tandf_start(b, h);
    return &b->idle;
}

// the listener (vtable 0x4d31d0): dropping it deletes the actor it drives (+4)
void io_tandf_listener_destruct(BehaviourListener<Tandf>* l);
void io_tandf_listener_delete(BehaviourListener<Tandf>* l);
// @gow1 003678ac
s32 io_tandf_listener_slot_7(BehaviourListener<Tandf>*) { return 0; }

#define LF(f) reinterpret_cast<ListenerFn>(f)
static const ListenerFn k_io_tandf_listener_vt[8] = {   // @gow1 004d31d0
    LF(io_tandf_listener_destruct), LF(io_tandf_listener_delete), LF(listener_slot_2), LF(listener_slot_3),
    LF(listener_slot_4), LF(listener_slot_5), LF(listener_slot_6), LF(io_tandf_listener_slot_7),
};
#undef LF

namespace {
void delete_owned(Tandf* a) {
    if (a) reinterpret_cast<void (*)(Tandf*)>(a->vt.get()[1])(a);
}
}  // namespace

// @gow1 003679fc
void io_tandf_listener_destruct(BehaviourListener<Tandf>* l) {
    Tandf* a = l->target.get();
    l->vt = k_io_tandf_listener_vt;
    delete_owned(a);
    l->vt = k_listener_base_vt;
}
// @gow1 00367d84
void io_tandf_listener_delete(BehaviourListener<Tandf>* l) {
    io_tandf_listener_destruct(l);
    mem::free_checked(l);
}

HfsmState* hfsm_state_handle_none(HfsmState*, Hfsm*, HfsmMsg*);                 // hero_break.cpp
void hfsm_state_exit_none(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*);
void hfsm_child_state_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg);

static const HfsmStateVt k_io_tandf_root_vt = {hfsm_state_handle_none, hfsm_state_exit_none};       // @gow1 004d31f8
static const HfsmStateVt k_io_tandf_idle_vt = {io_tandf_idle_handle, hfsm_child_state_exit};       // @gow1 004d3208
static const HfsmStateVt k_io_tandf_used_vt = {io_tandf_used_handle, hfsm_child_state_exit};       // @gow1 004d3218

void io_tandf_destruct(Behaviour* bb);
void io_tandf_destroy(Behaviour* bb);

static const BehaviourVt k_io_tandf_vt = {io_tandf_destruct, io_tandf_destroy, io_tandf_enter};   // @gow1 004d3198

// @gow1 00368074  slot 0
void io_tandf_destruct(Behaviour* bb) {
    auto* b = static_cast<IoTandf*>(bb);
    b->vt = &k_io_tandf_vt;
    b->listener.vt = k_io_tandf_listener_vt;
    delete_owned(b->listener.target.get());   // (+8: the target, as on the PS3)
    b->listener.vt = k_listener_base_vt;
    b->vt = &g_behaviour_base_vt;
}
// @gow1 00367fd4  slot 1
void io_tandf_destroy(Behaviour* bb) {
    io_tandf_destruct(bb);
    mem::free(bb);
}

// @gow1 000e0104  IO_TAndF's behaviour-type create slot
void* io_tandf_create(behavior::BehaviorType*) {
    auto* o = static_cast<IoTandf*>(mem::heap_alloc(mem::heap_current(), sizeof(IoTandf), 0x10));
    o->vt = &k_io_tandf_vt;
    o->listener.vt = k_listener_base_vt;   // the base constructor's table, replaced right away
    o->listener.target = nullptr;
    o->listener.vt = k_io_tandf_listener_vt;
    o->listener.object = nullptr;
    o->root.vt = &k_io_tandf_root_vt;
    o->idle.parent = &o->root;
    o->idle.vt = &k_io_tandf_idle_vt;
    o->used.parent = &o->root;
    o->used.vt = &k_io_tandf_used_vt;
    return o;
}

}  // namespace gowc::engine
