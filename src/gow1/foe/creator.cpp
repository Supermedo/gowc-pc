// SuperMedo God of War Collection PC - decompiled GOW1: the "Creator" behaviour. A level object
// that fires its ArrowEmitter entry (the behaviour data's word) when it is told 0x3fc: the arrows leave the
// owner instance along its forward row (row 2 of its world matrix), with no target and no lead. Everything
// else goes to the root state, which takes nothing.
//
// Layout (0x14 bytes, made by 0xdf46c): +0 the behaviour vtable 0x4d2f10, +4 not set, +8 the root state
// (0x4d2f48), +0xc the one child state (0x4d2f58) whose parent is the root. The type's slots are in
// game_behaviour_types.cpp (k_creator_vt 0x4d2f28); its destroy 0x363318 is in enemy1.cpp.
#include "gow1/core/behavior_types.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "gow1/mem/heap.h"
#include "gow1/orb/arrow.h"
#include "gow1/vfs/tweak_template.h"

extern "C" {
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053b614;   // the ArrowEmitter template (game_templates.cpp)
}

namespace gowc::engine {
HfsmState* hero_break_enter(Behaviour* b, Hfsm*, HfsmMsg*);                      // 0xdf384 hero_break.cpp
HfsmState* hfsm_state_handle_none(HfsmState*, Hfsm*, HfsmMsg*);                   // 0x3669d4 hero_break.cpp
void hfsm_child_state_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg);   // 0x3669dc
}

namespace gowc::foe {

using engine::Behaviour;
using engine::BehaviourVt;
using engine::Hfsm;
using engine::HfsmChildState;
using engine::HfsmMsg;
using engine::HfsmState;
using engine::HfsmStateVt;

struct Creator : Behaviour {
    be<u32> _04;              // 0x04 not set by the constructor
    HfsmState root;           // 0x08
    HfsmChildState fire;      // 0x0c the first state (hero_break_enter returns +0xc)
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Creator, root, 0x08);
GOWC_OFFSET(Creator, fire, 0x0c);
#pragma clang diagnostic pop
GOWC_SIZE(Creator, 0x14);

// @gow1 0036330c  the behaviour's destructor: back to the base vtable
void creator_destruct(Behaviour* b) { b->vt = &engine::g_behaviour_base_vt; }

// @gow1 00363364
void creator_destroy(Behaviour* b) {
    b->vt = &engine::g_behaviour_base_vt;
    mem::free(b);
}

// @gow1 003630a8  the root's exit
static void creator_root_exit(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*) {}

// @gow1 00363168  0x3fc fires the ArrowEmitter entry (none when it is negative) from the owner along its
// forward row; anything else goes to the root
HfsmState* creator_fire_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    if (u16(msg->type) != 0x3fc) {
        HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
        return parent->vt->handle(parent, h, msg);
    }
    const auto* def = reinterpret_cast<const engine::HfsmDef*>(h->obj.def.get());
    const s32 entry = *reinterpret_cast<const be<s32>*>(def->data.get());
    if (entry < 0) return nullptr;
    auto* em = static_cast<orb::ArrowEmitterTemplate*>(vfs::template_instance(g_0053b614.get(), u16(entry), true));
    engine::ObjClass* cls = g_006cffd0[1].get();
    auto* lv = static_cast<u8*>(cls->vt->slot_50(cls, reinterpret_cast<engine::ObjHdr*>(h->obj.owner.get())));
    auto* level = reinterpret_cast<bep<engine::ObjClass>*>(lv + 0x88)->get();
    engine::Instance* from = h->obj.owner.get();
    const engine::Mat4* xf = &from->local;
    if (s16(from->joint) != -1) {
        if (u64(from->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(from, engine::g_xform_stamp);
        xf = &from->world;
    }
    const engine::Vec4 aim{f32(xf->m[8]), f32(xf->m[9]), f32(xf->m[10]), f32(xf->m[11])};
    orb::arrow_emitter_fire(em, level, from, nullptr, aim, engine::Vec4{0.0f, 0.0f, 0.0f, 0.0f}, -1);
    return nullptr;
}

static const BehaviourVt k_creator_behaviour_vt = {creator_destruct, creator_destroy,
                                                   engine::hero_break_enter};                      // @gow1 004d2f10
static const HfsmStateVt k_creator_root_vt = {engine::hfsm_state_handle_none, creator_root_exit};   // @gow1 004d2f48
static const HfsmStateVt k_creator_fire_vt = {creator_fire_handle, engine::hfsm_child_state_exit};  // @gow1 004d2f58

// @gow1 000df46c  the Creator type's create slot
void* creator_create(behavior::BehaviorType*) {
    auto* c = static_cast<Creator*>(mem::heap_alloc(mem::heap_current(), sizeof(Creator), 0x10));
    c->root.vt = &k_creator_root_vt;
    c->vt = &k_creator_behaviour_vt;
    c->fire.parent = &c->root;
    c->fire.vt = &k_creator_fire_vt;
    return c;
}

// @gow1 00363138  the Creator type's destructor
void creator_type_destruct(behavior::BehaviorType* t) { behavior::destruct(t); }

}  // namespace gowc::foe
