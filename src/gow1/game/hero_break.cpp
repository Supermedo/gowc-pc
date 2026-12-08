// SuperMedo God of War Collection PC - decompiled GOW1: the HFSM behaviour base class and the "HeroBreak"
// behaviour (0x361be0.., 0x366a38..0x366c20, create 0xdfcc4).
// HeroBreak has a root state and two children: it starts in `follow`; message 0x3f1 moves it to
// `broken`, messages 0x3f7 / 0x7c bring it back to `follow`.
#include "sdk/cxxrt.h"
#include "gow1//core/behavior_types.h"
#include "gow1/game/hfsm.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {
HfsmState* hero_break_follow_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg);   // 0x366c20 hero_break_b.cpp

// ---- the behaviour base class (0x4d2e40)

// @gow1 00361d64 @gow1 00361d70 @gow1 00366c14  (HeroBreak's own dtor is the same one line)
void behaviour_destruct(Behaviour* b) { b->vt = &g_behaviour_base_vt; }

// @gow1 00361be0 @gow2-twin 003a7588 @gow1 00366b98  (HeroBreak's own destroy is identical)
void behaviour_destroy(Behaviour* b) {
    b->vt = &g_behaviour_base_vt;
    mem::free(b);
}

const BehaviourVt g_behaviour_base_vt = {   // @gow1 004d2e40
    behaviour_destruct, behaviour_destroy,
    reinterpret_cast<HfsmState* (*)(Behaviour*, Hfsm*, HfsmMsg*)>(gowc::sdk::pure_virtual_called),
};

// ---- generic state slots

// @gow1 003669d4 @gow1 00367070
HfsmState* hfsm_state_handle_none(HfsmState*, Hfsm*, HfsmMsg*) { return nullptr; }
// @gow1 003669d0 @gow1 00368104 @gow1 0036706c
void hfsm_state_exit_none(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*) {}

// a child state's exit: unless it is re-entered, the parent exits too
// @gow1 003669dc @gow1 00366a38 @gow1 00367078 @gow1 003670d4
void hfsm_child_state_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    if (next == self) return;
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    parent->vt->exit(parent, next, h, msg);
}

// ---- HeroBreak

struct HeroBreak : Behaviour {
    be<u32> _04;                  // 0x04 not set by the constructor
    HfsmState root;               // 0x08
    HfsmChildState follow;        // 0x0c the first state
    HfsmChildState broken;        // 0x14
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(HeroBreak, root, 0x08);
GOWC_OFFSET(HeroBreak, follow, 0x0c);
GOWC_OFFSET(HeroBreak, broken, 0x14);
#pragma clang diagnostic pop
GOWC_SIZE(HeroBreak, 0x1c);

static HeroBreak* hero_break_of_root(HfsmState* root) {
    return reinterpret_cast<HeroBreak*>(reinterpret_cast<u8*>(root) - 8);
}

// @gow1 00366ac8  broken: 0x3f7 / 0x7c leave the current state for `follow`, the rest goes to the root
HfsmState* hero_break_broken_handle(HfsmState* self, Hfsm* h, HfsmMsg* msg) {
    const u16 type = msg->type;
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    if (type == 0x3f7 || type == 0x7c) {
        HfsmState* cur = h->state.get();
        cur->vt->exit(cur, self, h, msg);
        return &hero_break_of_root(parent)->follow;
    }
    return parent->vt->handle(parent, h, msg);
}

static const HfsmStateVt k_hero_break_root_vt = {hfsm_state_handle_none, hfsm_state_exit_none};     // @gow1 004d30d8
static const HfsmStateVt k_hero_break_follow_vt = {hero_break_follow_handle, hfsm_child_state_exit};             // @gow1 004d30e8
static const HfsmStateVt k_hero_break_broken_vt = {hero_break_broken_handle, hfsm_child_state_exit}; // @gow1 004d30f8

// @gow1 000dfbdc @gow1 000df384 @gow2-twin 000f76dc @gow2-twin 000f8d1c
HfsmState* hero_break_enter(Behaviour* b, Hfsm*, HfsmMsg*) { return &static_cast<HeroBreak*>(b)->follow; }

static const BehaviourVt k_hero_break_vt = {behaviour_destruct, behaviour_destroy, hero_break_enter};   // @gow1 004d30a0

// @gow1 000dfcc4  HeroBreak's behaviour-type create slot
void* hero_break_create(behavior::BehaviorType*) {
    auto* o = static_cast<HeroBreak*>(mem::heap_alloc(mem::heap_current(), sizeof(HeroBreak), 0x10));
    o->root.vt = &k_hero_break_root_vt;
    o->vt = &k_hero_break_vt;
    o->follow.vt = &k_hero_break_follow_vt;
    o->follow.parent = &o->root;
    o->broken.parent = &o->root;
    o->broken.vt = &k_hero_break_broken_vt;
    return o;
}

}  // namespace gowc::engine
