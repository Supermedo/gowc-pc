// SuperMedo God of War Collection PC - decompiled GOW1: the "DefaultHFSM" behaviour: a
// behaviour whose only state never moves on (the type's create slot, world_class.cpp's k_default_hfsm_vt).
#include "gow1/core/behavior_types.h"
#include "gow1/game/hfsm.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {
HfsmState* hfsm_state_handle_none(HfsmState*, Hfsm*, HfsmMsg*);   // hero_break.cpp (0x165f3c is its copy)
void behaviour_destruct_copy(Behaviour* b);                        // twins_b.cpp 0x380be4
}  // namespace gowc::engine
namespace gowc::game {
void behaviour_base_destroy(engine::Behaviour* b);                 // behaviour_types_b.cpp 0x380c3c
}  // namespace gowc::game

namespace gowc::engine {

namespace {

struct DefaultHfsm : Behaviour {
    HfsmState root;   // 0x04
};
GOWC_SIZE(DefaultHfsm, 8);

// @gow1 00388e98  the root state's exit: nothing
void default_hfsm_root_exit(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*) {}

const HfsmStateVt k_default_hfsm_root_vt = {hfsm_state_handle_none, default_hfsm_root_exit};   // @gow1 004d50f0 @gow2 00515ea8

// @gow1 003809f8 @gow2 004120e0 @gow1 0041e11c @gow2 0046d054 @gow1 00426b00 @gow2 00475a38  the first state: the root
HfsmState* default_hfsm_enter(Behaviour* b, Hfsm*, HfsmMsg*) { return &static_cast<DefaultHfsm*>(b)->root; }

const BehaviourVt k_default_hfsm_behaviour_vt = {behaviour_destruct_copy, game::behaviour_base_destroy,
                                                 default_hfsm_enter};   // @gow1 004d4690 @gow2 00515330

}  // namespace

// @gow1 00380a14 @gow2 0041210c  DefaultHFSM's behaviour-type create slot
void* default_hfsm_create(behavior::BehaviorType*) {
    auto* o = static_cast<DefaultHfsm*>(mem::heap_alloc(mem::heap_current(), sizeof(DefaultHfsm), 0x10));
    o->vt = &k_default_hfsm_behaviour_vt;
    o->root.vt = &k_default_hfsm_root_vt;
    return o;
}

}  // namespace gowc::engine

