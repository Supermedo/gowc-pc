// SuperMedo God of War Collection PC - decompiled GOW1: the behaviour setup registry (unit 68).
// HFSM behaviour classes register a setup function by name from their static initializers.
#include "gow1/engine/name_hash.h"
#include "gow1/game/statics.h"

namespace gowc::game {

// @gow1 00563774 @gow2-twin 006b9ad8
BehaviourSetupRegistry g_behaviour_setups = {};

be<u32>& current_hfsm_word() { return g_behaviour_setups.current_hfsm; }   // (for engine/listeners.cpp)

// @gow1 0013bd54
void register_behaviour_setup(const char* name, BehaviourSetupFn* setup) {
    BehaviourSetupEntry& e = g_behaviour_setups.entries[s32(g_behaviour_setups.count)];
    e.name_hash = engine::name_hash(name, 0);
    e.setup = setup;
    g_behaviour_setups.count = s32(g_behaviour_setups.count) + 1;
}

}  // namespace gowc::game
