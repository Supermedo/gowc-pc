// SuperMedo God of War Collection PC - decompiled GOW1: BalanceGeom, the HFSM behaviour of
// totter beams. Its one state keeps a class 26 sound body on the owner (SND_BEAM_TOTTER_LP, looping while the
// beam tilts) and tilts the owner about its x axis: on message 0x64 by its own data[1] times the local
// matrix's m[9] (settling back), on message 0x408 by where the object of the message's instance stands along
// the beam (the beam's x row; its weight, virtual slot 0x58, over data[0]).
#include <cmath>

#include "gow1/core/behavior_types.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/game/actor.h"
#include "gow1/game/hfsm.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"

extern "C" gowc::bep<void> g_0053a6b4;   // the object handle table (level_loader.cpp)

namespace gowc::engine {

struct C26Obj;
void c26_obj_play(C26Obj* o, u32 sound);   // 0x1af2f0 level_sets.cpp
void c26_obj_stop(C26Obj* o);              // 0x1b04a0 level_sets.cpp
HfsmState* hfsm_state_handle_none(HfsmState*, Hfsm*, HfsmMsg*);   // hero_break.cpp
void hfsm_state_exit_none(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*);

// @gow1 001b0444  whether a sound of the body's ring (+0x74, links at the sounds' +0x10) already plays the
// sound `sound` names (its +4)
u8 c26_obj_playing(C26Obj* o, u32 sound) {
    u8* head = reinterpret_cast<u8*>(o) + 0x74;
    const u32 id = *ptr<be<u32>>(sound + 4);
    for (u8* n = ptr<u8>(*reinterpret_cast<be<u32>*>(head)); n != head; n = ptr<u8>(*reinterpret_cast<be<u32>*>(n))) {
        u8* s = n ? n - 0x10 : nullptr;
        if (u32(*reinterpret_cast<be<u32>*>(s + 0x1c)) == id) return 1;
    }
    return 0;
}

namespace {

// the state (its parent at +0xc, after its own two words)
struct BalanceState : HfsmState {
    bep<Node> body;           // 0x04 the sound body (0: no sound found)
    be<u32> sound;            // 0x08 SND_BEAM_TOTTER_LP
    bep<HfsmState> parent;    // 0x0c
};
GOWC_SIZE(BalanceState, 0x10);

struct BalanceGeom : Behaviour {
    be<u32> _04;              // 0x04 (not set)
    HfsmState root;           // 0x08
    BalanceState tilt;        // 0x0c the only state
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(BalanceGeom, root, 0x08);
GOWC_OFFSET(BalanceGeom, tilt, 0x0c);
#pragma clang diagnostic pop
GOWC_SIZE(BalanceGeom, 0x1c);

// the def's data: [0] the weight scale, [1] the settling rate
const be<f32>* balance_data(Hfsm* h) {
    auto* def = reinterpret_cast<const HfsmDef*>(h->obj.def.get());
    return reinterpret_cast<const be<f32>*>(def->data.get());
}

ObjClass* mgr(u32 i) { return g_006cffd0[i].get(); }

// the loop sound on while the tilt is over 0.01, off below it
void balance_sound(BalanceState* st, f32 angle) {
    if (Node* b = st->body.get()) {
        auto* o = reinterpret_cast<C26Obj*>(b);
        if (c26_obj_playing(o, st->sound) == 0 && std::fabs(angle) > 0.01f) {
            c26_obj_play(o, st->sound);
            return;
        }
    }
    if (Node* b = st->body.get()) {
        auto* o = reinterpret_cast<C26Obj*>(b);
        if (c26_obj_playing(o, st->sound) != 0 && std::fabs(angle) < 0.01f) c26_obj_stop(o);
    }
}

// the owner's local matrix turned by `angle` about x (applied first)
void balance_tilt(Instance* owner, const Mat4& local, f32 angle) {
    Mat4 r, t;
    mat_from_angles(angle, 0.0f, 0.0f, &r);
    render::mat4_mul(&t, &r, &local);
    owner->local = t;
    node_touch(owner);
}

// a node's current matrix: its world one (rebuilt when stale) when it follows a joint, else its local one
const Mat4& cur_matrix(Node* n) {
    if (s16(n->joint) == -1) return n->local;
    auto* w = static_cast<WorldNode*>(n);
    if (u64(w->stamp) != u64(g_xform_stamp)) node_update_world(w, g_xform_stamp);
    return w->world;
}

// @gow1 00361df8  the state's handle: 0x64 settles, 0x408 tilts under the message's instance; the rest goes
// to the root
HfsmState* balance_tilt_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    auto* st = static_cast<BalanceState*>(self);
    const u16 type = msg->type;
    if (type == 0x408) {
        const be<f32>* data = balance_data(h);
        Instance* owner = h->obj.owner.get();
        const f32 scale = data[0];
        const Mat4& p = cur_matrix(owner);
        const f32 px = p.m[12], py = p.m[13], pz = p.m[14];
        auto* in = reinterpret_cast<Instance*>(ptr<u8>(u32(msg->d)));
        const Mat4 local = owner->local;
        // the first handle of kind 0 on the instance's list (+0xf4; the handle at a link's +8)
        u32 handle = 0;
        if (u8* list = ptr<u8>(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(in) + 0xf4))) {
            for (u8* n = ptr<u8>(*reinterpret_cast<be<u32>*>(list)); n != list; n = ptr<u8>(*reinterpret_cast<be<u32>*>(n))) {
                const u32 v = *reinterpret_cast<be<u32>*>(n + 8);
                if ((v & 0xe0000000u) == 0) {
                    handle = v;
                    break;
                }
            }
        }
        f32 angle = 0.0f;
        if ((handle & 0xe0000000u) == 0) {
            u8* e = ptr<u8>(addr_of(g_0053a6b4.get()) + 8 + (handle & 0x1ff) * 12);
            if (u32(*reinterpret_cast<be<u32>*>(e)) == handle) {
                if (void* obj = ptr<void>(u32(*reinterpret_cast<be<u32>*>(e + 8)))) {
                    const Mat4 q = cur_matrix(in);
                    const f32 dz = f32(q.m[14]) - pz;
                    const f32 dy = f32(q.m[13]) - py;
                    const f32 dx = f32(q.m[12]) - px;
                    const f32 weight = vcall<f32>(obj, 0x58 / 4) / scale;
                    const f32 along = std::fmaf(dz, local.m[10], std::fmaf(dx, local.m[8], dy * f32(local.m[9])));
                    angle = std::fmaf(along, weight, 0.0f) * 0.001f;
                }
            }
        }
        balance_sound(st, angle);
        balance_tilt(owner, local, angle);
        return nullptr;
    }
    if (type == 0x64) {
        const be<f32>* data = balance_data(h);
        Instance* owner = h->obj.owner.get();
        const Mat4 local = owner->local;
        const f32 angle = f32(data[1]) * f32(local.m[9]) * 0.001f;
        balance_sound(st, angle);
        balance_tilt(owner, local, angle);
        return nullptr;
    }
    HfsmState* parent = st->parent.get();
    return parent->vt->handle(parent, h, msg);
}

// @gow1 00361c10  the state's exit: the sound body taken off the owner and destroyed (deactivated first);
// unless re-entered, the root exits too
void balance_tilt_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    auto* st = static_cast<BalanceState*>(self);
    if (Node* b = st->body.get()) {
        if (u16(b->state) & kObjStateActive) {
            ObjClass* m = obj_class_of(b);
            m->vt->deactivate(m, b);
            b = st->body.get();
        }
        instance_remove_child(h->obj.owner.get(), b);
        Node* b2 = st->body.get();
        ObjClass* m = obj_class_of(b2);
        m->vt->destroy(m, b2);
    }
    if (self == next) return;
    HfsmState* parent = st->parent.get();
    parent->vt->exit(parent, next, h, msg);
}

// @gow1 00361b54 @gow2-twin 003af81c  the root's exit: nothing
void balance_root_exit(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*) {}

const HfsmStateVt k_balance_root_vt = {hfsm_state_handle_none, balance_root_exit};   // @gow1 004d2e58
const HfsmStateVt k_balance_tilt_vt = {balance_tilt_handle, balance_tilt_exit};     // @gow1 004d2e68

// @gow1 000def70  the first state: the sound found in the owner's level; with one, a sound body (8, 30,
// kind 1) made on the owner
HfsmState* balance_geom_enter(Behaviour* b, Hfsm* h, HfsmMsg*) {
    BalanceState* st = &static_cast<BalanceGeom*>(b)->tilt;
    Instance* owner = h->obj.owner.get();
    ObjClass* c = mgr(1);
    u8* level = static_cast<u8*>(c->vt->slot_50(c, owner));
    const u32 sound = level_find(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(level + 0x88))), "SND_BEAM_TOTTER_LP");
    st->sound = sound;
    if (!sound) {
        st->body = nullptr;
        return st;
    }
    st->body = actor_make_body(owner, nullptr);
    return st;
}

const BehaviourVt k_balance_geom_behaviour_vt = {behaviour_destruct, behaviour_destroy,
                                                 balance_geom_enter};   // @gow1 004d2e08

}  // namespace

// @gow1 000df130  BalanceGeom's behaviour-type create slot
void* balance_geom_create(behavior::BehaviorType*) {
    auto* o = static_cast<BalanceGeom*>(mem::heap_alloc(mem::heap_current(), sizeof(BalanceGeom), 0x10));
    o->vt = &k_balance_geom_behaviour_vt;
    o->root.vt = &k_balance_root_vt;
    o->tilt.parent = &o->root;
    o->tilt.vt = &k_balance_tilt_vt;
    return o;
}

}  // namespace gowc::engine
