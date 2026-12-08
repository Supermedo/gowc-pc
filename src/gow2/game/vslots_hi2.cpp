// SuperMedo God of War Collection PC - decompiled GOW2: small virtual slots in the high part of the code (0x3a1000..)
// that the GOW2 tables in chest2.cpp, io_misc2.cpp, player2.cpp, camera_scripts.cpp, tmove2.cpp, script_types.cpp,
// class_manager.cpp and render_server.cpp name: the behaviour base's destructors, the physical actors' constant
// slots, and three script runs that hand their state (+0x50) to the type's frame.
#include "gowc/types.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/object.h"
#include "gow1/game/hfsm.h"
#include "engine/mem/heap.h"

using namespace gowc;
using engine::Behaviour;
using engine::BehaviourVt;

namespace gowc::engine {
extern const BehaviourVt k_behaviour_base_vt2;   // 0x5122c8 (chest2.cpp)
}
namespace gowc::game {
void hermes_beam_frame_c10(u32 state, engine::C4Obj* o);   // 0x113360 SCR_HermesBeam (scripts_c10.cpp)
void camera_shake_frame2(u32 state, engine::C4Obj* o);   // 0x100b24 (camera_scripts.cpp)
struct MirrorState;
void mirror_update(MirrorState* m);   // 0x236c44 (src/engine/game/mirror_source.cpp; the object is passed too, unread)
}

extern "C" {

// @gow2 003a73e8 @gow2 003a73f4 @gow2 003a75dc @gow2 003ad7cc @gow2 003b41f4 @gow2 004122ac  the behaviour base's destructor: only the table goes back to the base's
void behaviour_base_destruct2(Behaviour* b) { b->vt = &engine::k_behaviour_base_vt2; }

// @gow2 003a7588  the behaviour base's deleting destructor
void behaviour_base_destroy2(Behaviour* b) {
    b->vt = &engine::k_behaviour_base_vt2;
    mem::free(b);
}

}  // extern "C"

// The gow2 build's bodies of two GOW1 names that shared GOW1 code compiled for gow2 calls; they
// were link stubs that stop (src/gow2/gen/link_stubs.cpp). Both are reached through DefaultHFSM (default_hfsm_b.cpp,
// whose create slot GOW2 uses: hfsm_types2.cpp):
// - its behaviour table 0x515330 slot 1 is 0x4122b8 (the shared game::behaviour_base_destroy): the base table
//   0x5122c8 put back, then mem_free, the same as 0x3a7588 above (the shared copy calls engine::behaviour_destroy);
// - its root state's table 0x515ea8 slot 0 is 0x25bc68 (li r3,0; blr): no next state.
namespace gowc::engine {
void behaviour_destroy(Behaviour* b) { behaviour_base_destroy2(b); }
HfsmState* hfsm_state_handle_none(HfsmState*, Hfsm*, HfsmMsg*) { return nullptr; }
}  // namespace gowc::engine

extern "C" {

// @gow2 003a1058  a physical actor's slot 0x21: the word at +0x290 (goIO's sub-object)
u32 phys_actor_sub_290_2(const u8* a) { return *reinterpret_cast<const be<u32>*>(a + 0x290); }

// @gow2 003a10b0  slot 0x1f: byte 2 of the +0x290 sub-object
u32 phys_actor_sub_290_b2_2(const u8* a) {
    const u32 s = *reinterpret_cast<const be<u32>*>(a + 0x290);
    return reinterpret_cast<const u8*>(uintptr_t(s))[2];
}

// @gow2 003a1098 @gow2 003a1170  slot 0x17: 0.0
float phys_actor_f_zero2(const u8*) { return 0.0f; }
// @gow2 003a10a0 @gow2 003a1178  slot 0x18: 2.0
float phys_actor_f_two2(const u8*) { return 2.0f; }
// @gow2 003a10a8 @gow2 003a1180  slot 0x19: 0.5
float phys_actor_f_half2(const u8*) { return 0.5f; }

// @gow2 003a1188  the chest's slot 0x16 (a set-time taking a vector by value): does nothing (the PS3 code only
// spills the vector's GPR pair to its home slots)
void phys_actor_set_time_none2(u8*, float) {}

// @gow2 003a6b08  the effect systems' slot 7: clears the word at +0x14
void effects_slot7_clear2(u8* e) { *reinterpret_cast<be<u32>*>(e + 0x14) = 0; }

// @gow2 003b45ec @gow2 003b4598  SCR_CameraShake's run (0x3b4598: the same code, the run its first run sets): the type's frame on the state at +0x50
void scr_camera_shake_run2(engine::C4Obj* o) {
    game::camera_shake_frame2(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(o) + 0x50), o);
}
// @gow2 003b4594  SCR_CameraSway's run: nothing
void scr_camera_sway_run2(engine::C4Obj*) {}
// @gow2 003b5f3c @gow2 003b5f30  SCR_HermesBeam's run (0x3b5f30: the same code, the run its first run sets)
void scr_hermes_beam_run2(engine::C4Obj* o) {
    game::hermes_beam_frame_c10(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(o) + 0x50), o);
}
// @gow2 00418d48 @gow2 00418d3c  SCR_Mirror's run after its first (0x418d3c: the same code, the run GOW2's first run sets)
void scr_mirror_run2(engine::C4Obj* o) {
    game::mirror_update(ptr<game::MirrorState>(u32(*reinterpret_cast<const be<u32>*>(reinterpret_cast<const u8*>(o) + 0x50))));
}

// @gow2 002baae0  the default level's slot 0x38: 0
u32 level_slot_38_zero2(engine::ObjClass*) { return 0; }
// @gow2 004238f4  the render server class's slot 0x50: 0
void* render_class_slot_50_zero2(engine::ObjClass*, engine::ObjHdr*) { return nullptr; }
}
