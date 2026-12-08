// SuperMedo God of War Collection PC - decompiled GOW2: the BehaviourVt tables of the beam
// totter (0x512320) and the Pegasus (0x512700), slots 0x00 / 0x04 / 0x08 as the PS3 tables hold them (read from the
// ELF): beam totter {0x3a75dc, 0x3a77c4, 0xf7be8}, Pegasus {0x3aed6c, 0x3af400, 0xf9cf8}. The enters are 
// (behaviour_enters_b178.cpp). Their behaviour types' create slots (0xf7b6c, 0xf9b48; range) set these
// tables. The PegasusEnemy's 0x512768 waits for its enter 0xfa2c8.
#include "gowc/types.h"
#include "gow1/game/hfsm.h"

extern "C" {
void behaviour_base_destruct2(gowc::engine::Behaviour* b);   // 0x3a75dc (vslots_hi2.cpp)
}

namespace gowc::game {
void behaviour_dtor_f7ab8_c6(u8* b);        // 0x3a77c4 (vslots_c6.cpp)
void breakable_dtor_12c6c4_c6(u8* b);       // 0x3aed6c (vslots_c6.cpp)
void pegasus_behaviour_delete_c13(u8* b);   // 0x3af400 (pegasus_hfsm_c13.cpp)
engine::HfsmState* beam_totter_enter_b178(engine::Behaviour* self, engine::Hfsm* h, engine::HfsmMsg*);   // 0xf7be8
engine::HfsmState* pegasus_enter_b178(engine::Behaviour* self, engine::Hfsm* h, engine::HfsmMsg*);       // 0xf9cf8

namespace {
void beam_totter_destroy(engine::Behaviour* b) { behaviour_dtor_f7ab8_c6(reinterpret_cast<u8*>(b)); }
void pegasus_dtor(engine::Behaviour* b) { breakable_dtor_12c6c4_c6(reinterpret_cast<u8*>(b)); }
void pegasus_delete(engine::Behaviour* b) { pegasus_behaviour_delete_c13(reinterpret_cast<u8*>(b)); }
}  // namespace

// @gow2 00512320
extern const engine::BehaviourVt k_beam_totter_vt_c14 = {behaviour_base_destruct2, beam_totter_destroy,
                                                         beam_totter_enter_b178};
// @gow2 00512700
extern const engine::BehaviourVt k_pegasus_behaviour_vt_c14 = {pegasus_dtor, pegasus_delete, pegasus_enter_b178};

}  // namespace gowc::game
