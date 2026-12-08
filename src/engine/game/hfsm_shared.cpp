// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the HFSM pieces both games share (moved from
// src/gow1/game/hfsm_object.cpp; GOW2's HFSM objects are in src/gow2/engine/hfsm_level2.cpp).
#include "gow1/game/hfsm.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

// @gow1 0013a798 @gow1 0013a898 @gow2 0022cfb4 @gow2 0022d088
void hfsm_def_destruct(HfsmDef* d) {
    if (d->data) mem::free(d->data.get());
}

// @gow1 0013a5ac @gow2 0022ce80
u32 hfsm_slot_0c(Hfsm*) { return 0; }

// @gow1 0013a5b4 @gow2 0022ce88
void hfsm_slot_10(Hfsm*) {}

// @gow1 003809a0 @gow2 00412088
void hfsm_on_finish(Hfsm*) {}

// @gow1 00141214 @gow2 002337d0 @gow2 00233a68  class 21: watch an instance (empty in this build; moved from
// src/gow1/game/hfsm_object.cpp: GOW2's wind handle uses it as its release)
void message_system_watch(ObjClass*, Instance*) {}

}  // namespace gowc::engine

namespace gowc::foe {
using engine::Hfsm;
using engine::HfsmChildState;
using engine::HfsmMsg;
using engine::HfsmState;

namespace {
struct DataChildState : HfsmState {   // GOW1 enemy1.cpp Enemy1DataState: a word of its own before the parent
    be<u32> data;
    bep<HfsmState> parent;
};
}  // namespace

// The state slots shared by many states (moved from src/gow1/foe/enemy1.cpp)
// @gow1 0036339c @gow2 003ad708 @gow2 003add70 @gow2 003ae598 @gow2 003b1aec  the root's exit
void enemy1_exit_none(HfsmState*, HfsmState*, Hfsm*, HfsmMsg*) {}

// @gow1 003633a0 @gow1 00362518 @gow2 003a9760 @gow2 003af820 @gow2 003af87c @gow2 003af8d8 @gow2 003af934 @gow2 003b298c @gow2 003b29e8 @gow2 003a738c @gow2 003a8254 @gow2 003a82b0 @gow2 003a830c @gow2 003a8368 @gow2 003a83c4 @gow2 003a8d34 @gow2 003a8d90 @gow2 003a8e34 @gow2 003a8e90 @gow2 003a8eec @gow2 003a8f48 @gow2 003a8fa4 @gow2 003b31ac @gow2 003b3208 @gow2 003b3264 @gow2 003b32c0 @gow2 003b4060 @gow1 00362574 @gow1 003625d0 @gow1 0036262c @gow1 00362688 @gow1 003630b4 @gow1 003678c8 @gow1 00367924 @gow1 00368e04 @gow1 00368e60 @gow1 00369664 @gow1 003633fc @gow1 00363458 @gow1 003634fc @gow1 00363558 @gow1 003635b4 @gow1 00363b84 @gow2 003ad714 @gow2 003ad770 @gow2 003add7c @gow2 003addd8 @gow2 003ae5a4 @gow2 003ae600
// a child state's exit: unless it is re-entered, the parent exits too
void enemy1_child_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    if (next == self) return;
    HfsmState* parent = static_cast<HfsmChildState*>(self)->parent.get();
    parent->vt->exit(parent, next, h, msg);
}

// @gow1 00363610 @gow2 003af990 @gow2 003b1af0 @gow2 003a9000 @gow2 003b331c  the same for a state with a word of its own (parent at +8)
void enemy1_data_child_exit(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg) {
    if (next == self) return;
    HfsmState* parent = reinterpret_cast<DataChildState*>(self)->parent.get();
    parent->vt->exit(parent, next, h, msg);
}

}  // namespace gowc::foe

namespace gowc::game {
// @gow1 003683d0 @gow2 003b1e5c  the player's idle state: message 0x3f1 is swallowed, the rest goes up (the state's
// parent, the move state, is at +8; moved from src/gow1/game/player.cpp)
engine::HfsmState* player_idle_handle(engine::HfsmState* self, engine::Hfsm* h, engine::HfsmMsg* msg) {
    if (u32(msg->type) == 0x3f1) return nullptr;
    engine::HfsmState* parent = ptr<engine::HfsmState>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(self) + 8)));
    return parent->vt->handle(parent, h, msg);
}
}  // namespace gowc::game
