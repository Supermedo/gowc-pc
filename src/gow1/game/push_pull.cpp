// SuperMedo God of War Collection PC - decompiled GOW1: the "PushPull" behaviour (create 0xe061c, enter
// 0xe06f4) and the pool its push object comes from (0x6724c / 0x672ec).
// On entering, a PushPull makes (or re-initialises) a 0x284-byte push object from the "Push" tweak template
// entry named by its data and links it to its listener.
#include "gow1/core/behavior_types.h"
#include "gow1/core/trig.h"
#include "gow1/game/actor.h"
#include "gow1/game/hfsm.h"
#include "gow1/game/listener.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"


extern "C" {
// not decompiled yet

extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a70c;   // the Push template (game_systems.cpp)
}
namespace {
// the listener's slot 7 and the root state's handle: nothing (the PS3 shares one "return 0" body)
void* push_pull_none() { return nullptr; }
}


namespace gowc::game {
u32 hfsm_used_up(engine::Hfsm* h);   // 0x207b4 script_spawn.cpp
u8* level_perm_or_innermost();   // 0x36de8 level_loader.cpp
}

namespace gowc::foe {
// the shared child-state exit (foe/enemy1.cpp; 0x368e04 and 0x368e60 are copies)
void enemy1_child_exit(engine::HfsmState* self, engine::HfsmState* next, engine::Hfsm* h, engine::HfsmMsg* msg);
}

namespace gowc::engine {

// the push object unit's statics: the state block 0x67050 hands out (a function-local static, its guard
// byte first) and the push object pool
struct PushStatics {
    u8 guard;                    // 0x00 (0x53a6b8)
    u8 _01[7];
    be<f32> state_pos[3];        // 0x08 (0x53a6c0) kinds 0/8: the position; 3/4: anim time, +0x260; else
                                 //      [0] 1 when it is done
    be<s16> state_angle;         // 0x14 kinds 0/8: its heading (-32767..32767 for -pi..pi)
    u8 _16[2];
    bep<mem::Pool> pool;         // 0x18 (0x53a6d0)
};
GOWC_OFFSET(PushStatics, pool, 0x18);
GOWC_SIZE(PushStatics, 0x1c);
PushStatics g_push_statics;   // @gow1 0053a6b8

namespace {
bep<mem::Pool>& push_pool() { return g_push_statics.pool; }
}  // namespace

// @gow1 00067050  a push object's state for its level's saved state (14 bytes): by its kind, its position
// and heading, its animation time, or whether it is done
const u8* push_object_state(PushObject* p) {
    PushStatics& s = g_push_statics;
    if (s.guard == 0) s.guard = 1;
    s.state_pos[0] = 0.0f;
    s.state_angle = 0;
    s.state_pos[2] = 0.0f;
    s.state_pos[1] = 0.0f;
    const u8* out = reinterpret_cast<const u8*>(s.state_pos);
    const auto ifl = [p](u32 bit) {
        return (u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(p->instance.get()) + 0xec)) & bit) != 0;
    };
    switch (u16(p->kind)) {
    case 0:
    case 8: {
        s.state_pos[0] = f32(p->_108.x);
        s.state_pos[1] = f32(p->_108.y);
        s.state_pos[2] = f32(p->_108.z);
        const f32 a = math::atan2_xy(-f32(p->instance->local.m[2]), f32(p->instance->local.m[0]));
        s.state_angle = s16(s32((a * 32767.0f) / 3.14159274f));
        break;
    }
    case 1:
    case 2:
        if ((p->_282 & 8) || ifl(0x1000)) s.state_pos[0] = 1.0f;
        break;
    case 3:
    case 4:
        s.state_pos[0] = anim_player_time(p->anim.get());
        s.state_pos[1] = f32(p->_260);
        break;
    case 5:
        if (f32(p->_250) < 0.0f || ifl(0x10000)) s.state_pos[0] = 1.0f;
        break;
    case 6:
        if (f32(p->_250) < 0.0f || ifl(0x20000)) s.state_pos[0] = 1.0f;
        break;
    default:
        break;
    }
    return out;
}

// @gow1 00067210  the push object pool destroyed
void push_pool_destroy() {
    mem::pool_destroy(push_pool().get());
    push_pool() = nullptr;
}

// @gow1 0006724c  the push object pool (0x290-byte slots on the permanent level's heap), made once
void push_pool_create() {
    if (push_pool()) return;
    u8* level = game::level_perm_or_innermost();
    push_pool() = mem::pool_create(*reinterpret_cast<bep<mem::Heap>*>(level + 0x74), 0x290, 4, 4, 0x10);
}

// @gow1 000672bc
void push_free(PushObject* p) { mem::pool_free(push_pool().get(), p); }

// @gow1 000672ec  (the size argument is not used)
PushObject* push_alloc(u32) {
    if (!push_pool()) push_pool_create();
    return static_cast<PushObject*>(mem::pool_alloc(push_pool().get()));
}

// a PushPull's per-instance data (8 bytes)
struct PushPullData {
    be<s32> entry;    // 0x00 Push template entry
    be<s32> _04;      // 0x04 passed on to the push object
};

// push_pull_data (0xe052c and its copies) moved to src/engine/game/listener_base.cpp
PushPullData* push_pull_data(Hfsm* h);

// the PushPull's listener (base vtable 0x4d13f0, then 0x4d32e8); the push object points back at it (+0x19c)
struct PushPullListener {
    bep<const ListenerFn> vt;     // 0x00
    bep<PushObject> target;       // 0x04 the push object, once entered
    bep<PushObject> object;       // 0x08 the push object this behaviour owns
};

struct PushPull : Behaviour {
    PushPullListener listener;    // 0x04
    HfsmState root;               // 0x10
    HfsmChildState idle;          // 0x14 the first state
    HfsmChildState pushing;       // 0x1c
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(PushPull, listener, 0x04);
GOWC_OFFSET(PushPull, root, 0x10);
GOWC_OFFSET(PushPull, pushing, 0x1c);
#pragma clang diagnostic pop
GOWC_SIZE(PushPull, 0x24);

using VFn = void (*)();
// ---- the listener base (listener.h): moved to src/engine/game/listener_base.cpp

// ---- PushPull's listener, behaviour and states

namespace {
// the push object's slot 1 (its delete)
void push_object_delete(PushObject* o) { vcall<void>(o, 1); }
}  // namespace

// @gow1 00368f38  the listener's destructor: the push object it points at (+4) deleted
void push_pull_listener_destruct(PushPullListener* l) {
    // (the PS3 first stores its own table 0x4d32e8 again)
    if (PushObject* o = l->target.get()) push_object_delete(o);
    l->vt = k_listener_base_vt;
}

// @gow1 003692d8  the same, then freed
void push_pull_listener_delete(PushPullListener* l) {
    if (PushObject* o = l->target.get()) push_object_delete(o);
    l->vt = k_listener_base_vt;
    mem::free_checked(l);
}

// @gow1 00368df8  the root state's exit: nothing
void push_pull_root_exit(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*) {}

PushObject* push_pull_make_object(PushPull* pp, Hfsm* h);

// @gow1 00368ff0  idle: 0x64 (a frame) runs the push object's frame (its slot 2, with 1); 0x3f7 sets its
// progress (the message's +4 as a percentage, 0x67458); 0x3f9 its stop (0x668d8: nothing); 0x40c / 0x3f1
// leave for "pushing" (the HFSM's instance told it is used up); 0x7c makes the push object again and
// re-enters idle; anything else goes to the root
HfsmState* push_pull_idle_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* pp = static_cast<PushPull*>(h->behaviour.get());
    PushPullListener& l = pp->listener;
    const u16 what = u16(*reinterpret_cast<const be<u16>*>(msg));
    switch (what) {
    case 0x64:
        vcall<void>(l.target.get(), 2, 1u, msg);
        return nullptr;
    case 0x3f7:
        push_object_set_progress(l.object.get(), f32(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(msg) + 4))) / 100.0f);
        return nullptr;
    case 0x3f9:
        push_object_stop(l.object.get());
        return nullptr;
    case 0x40c:
    case 0x3f1: {
        HfsmState* cur = h->state.get();
        cur->vt->exit(cur, self, h, msg);
        game::hfsm_used_up(h);
        return reinterpret_cast<HfsmState*>(reinterpret_cast<u8*>(static_cast<HfsmChildState*>(self)->parent.get()) + 0xc);
    }
    case 0x7c: {
        HfsmState* cur = h->state.get();
        cur->vt->exit(cur, self, h, msg);
        push_pull_make_object(pp, h);
        return reinterpret_cast<HfsmState*>(reinterpret_cast<u8*>(static_cast<HfsmChildState*>(self)->parent.get()) + 4);
    }
    default: {
        HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
        return parent->vt->handle(parent, h, msg);
    }
    }
}

// @gow1 0036935c  pushing: 0x7c makes the push object again and goes back to idle; anything else to the root
HfsmState* push_pull_pushing_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* pp = static_cast<PushPull*>(h->behaviour.get());
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    if (u16(*reinterpret_cast<const be<u16>*>(msg)) != 0x7c) return parent->vt->handle(parent, h, msg);
    HfsmState* cur = h->state.get();
    cur->vt->exit(cur, self, h, msg);
    push_pull_make_object(pp, h);
    return reinterpret_cast<HfsmState*>(reinterpret_cast<u8*>(parent) + 4);
}

#define LF(f) reinterpret_cast<ListenerFn>(f)
// k_listener_base_vt (0x4d13f0) moved to src/engine/game/listener_base.cpp
static const VFn k_push_pull_listener_vt[] = {reinterpret_cast<VFn>(push_pull_listener_destruct), reinterpret_cast<VFn>(push_pull_listener_delete), LF(listener_slot_2), LF(listener_slot_3),
                                              LF(listener_slot_4), LF(listener_slot_5), LF(listener_slot_6),
                                              reinterpret_cast<void (*)()>(push_pull_none)};   // @gow1 004d32e8
#undef LF
static const HfsmStateVt k_push_pull_root_vt = {   // @gow1 004d3310
    reinterpret_cast<HfsmState* (*)(HfsmState*, Hfsm*, HfsmMsg*)>(push_pull_none),
    push_pull_root_exit};
static const HfsmStateVt k_push_pull_idle_vt = {   // @gow1 004d3320
    push_pull_idle_handle,
    foe::enemy1_child_exit};
static const HfsmStateVt k_push_pull_pushing_vt = {   // @gow1 004d3330
    push_pull_pushing_handle,
    foe::enemy1_child_exit};

// the push object made from the PushPull's data (its "Push" template entry): a new one the first time, else
// the old one initialised again; the listener points at it and it back at the listener (+0x19c). (Inlined
// in the enter and both states' 0x7c.)
PushObject* push_pull_make_object(PushPull* pp, Hfsm* h) {
    PushPullData* data = push_pull_data(h);
    const s32 entry = data->entry;
    const s32 extra = data->_04;
    if (PushObject* o = pp->listener.object.get()) {
        vfs::TemplateInstance* t = vfs::template_instance(g_0053a70c.get(), u16(entry), true);
        push_object_init(o, t, extra);
    } else {
        vfs::TemplateInstance* t = vfs::template_instance(g_0053a70c.get(), u16(entry), true);
        PushObject* n = push_alloc(0x284);
        push_object_construct(n, &h->obj, t, extra);
        pp->listener.object = n;
    }
    PushObject* o = pp->listener.object.get();
    pp->listener.target = o;
    if (o) *reinterpret_cast<bep<PushPullListener>*>(reinterpret_cast<u8*>(o) + 0x19c) = &pp->listener;
    return o;
}

// @gow1 000e06f4  makes the push object on first entry (else re-initialises it), then starts idle
HfsmState* push_pull_enter(Behaviour* b, Hfsm* h, HfsmMsg*) {
    auto* pp = static_cast<PushPull*>(b);
    push_pull_make_object(pp, h);
    return &pp->idle;
}

// @gow1 003695c8  the behaviour's destructor: its listener's (the push object deleted), then the base's
void push_pull_destruct(Behaviour* b) {
    auto* pp = static_cast<PushPull*>(b);
    if (PushObject* o = pp->listener.target.get()) push_object_delete(o);
    pp->listener.vt = k_listener_base_vt;
    pp->vt = &g_behaviour_base_vt;
}

// @gow1 00369528  the same, then freed
void push_pull_destroy(Behaviour* b) {
    push_pull_destruct(b);
    mem::free(b);
}

static const BehaviourVt k_push_pull_vt = {   // @gow1 004d32b0
    push_pull_destruct, push_pull_destroy,
    push_pull_enter};

// @gow1 000e061c  PushPull's behaviour-type create slot
void* push_pull_create(behavior::BehaviorType*) {
    auto* o = static_cast<PushPull*>(mem::heap_alloc(mem::heap_current(), sizeof(PushPull), 0x10));
    o->vt = &k_push_pull_vt;
    o->listener.vt = k_listener_base_vt;   // the base constructor's table, replaced right away
    o->listener.target = nullptr;
    o->listener.vt = k_push_pull_listener_vt;
    o->listener.object = nullptr;
    o->root.vt = &k_push_pull_root_vt;
    o->idle.parent = &o->root;
    o->idle.vt = &k_push_pull_idle_vt;
    o->pushing.parent = &o->root;
    o->pushing.vt = &k_push_pull_pushing_vt;
    return o;
}

}  // namespace gowc::engine
