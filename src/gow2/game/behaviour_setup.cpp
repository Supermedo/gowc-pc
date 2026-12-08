// SuperMedo God of War Collection PC - decompiled GOW2: the behaviour setup registry (GOW1:
// src/gow1/game/behaviour_setup.cpp). HFSM behaviour units register a setup function by name from their static
// initializers. GOW2's registry (0x6b9ad8) has one more word than GOW1's: +4 holds the default HFSM type (its
// vtable 0x515310, set by the unit's own initializer), so the count is at +8 and the entries start at +0xc.
#include "gowc/types.h"
#include "gow1/engine/name_hash.h"
#include "gow1/game/statics.h"
#include "gow2/engine/dyna_desc.h"

extern "C" {
extern gowc::u8 g_006b9ad8[0x20c];   // the registry: +0 current HFSM, +4 default type, +8 count, +0xc entries
}

namespace gowc::behavior {
struct BehaviorTypeVt2;
extern const BehaviorTypeVt2 g_default_hfsm_type_vt2;   // src/gow2/game/hfsm_types2.cpp
}  // namespace gowc::behavior

namespace gowc::game {

using gow2::word;

// the current HFSM (+0 of the registry; GOW1 g_behaviour_setups.current_hfsm)
be<u32>& current_hfsm_word() { return word(g_006b9ad8, 0); }

// @gow2 0022e23c
void behaviour_setup_register(const char* name, BehaviourSetupFn* setup) {
    const s32 n = s32(u32(word(g_006b9ad8, 8)));
    auto* e = reinterpret_cast<BehaviourSetupEntry*>(g_006b9ad8 + 0xc) + n;
    e->name_hash = engine::name_hash(name, 0);
    e->setup = setup;
    word(g_006b9ad8, 8) = u32(n + 1);
}

// the default HFSM type object at +4 gets its vtable
// @gow2 0022e0c4
static void behaviour_setup_init_and_destruction(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    word(g_006b9ad8, 4) = gow2::addr(&behavior::g_default_hfsm_type_vt2);   // (0x515310)
}
// @gow2 0022e0ec
void behaviour_setup_static_init() { behaviour_setup_init_and_destruction(1, 0xffff); }

}  // namespace gowc::game
