// SuperMedo God of War Collection PC - decompiled GOW1: the behaviour listener (base vtable 0x4d13f0, slots
// 0x34ecf4..0x34eddc). A behaviour that drives an actor (PushPull, IO_CSM, the player controller) embeds one;
// the actor points back at it (+0x19c) and asks it through these slots.
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

using ListenerFn = void (*)();   // vtable slots (types differ per slot; cast at the call)

// what slot 6 hands back (by value)
struct ListenerParams {
    be<u32> _00;    // 0x00 0
    be<f32> _04;    // 0x04 0.5
    be<u32> _08;    // 0x08 0
    be<f32> _0c;    // 0x0c 1
};
GOWC_SIZE(ListenerParams, 0x10);

// the listener most behaviours embed: the actor they drive (+4) and the actor they own (+8)
template <class T>
struct BehaviourListener {
    bep<const ListenerFn> vt;    // 0x00
    bep<T> target;               // 0x04 the actor, once entered
    bep<T> object;               // 0x08 the actor this behaviour owns
};

void listener_base_destruct(void* self);                              // 0x34eddc
void listener_base_delete(void* self);                                // 0x34edac
f32 listener_slot_2(void* self);                                      // 0x34ecf4 1
s32 listener_slot_3(void* self);                                      // 0x34ecfc 0
s32 listener_slot_4(void* self);                                      // 0x34ed04 0
s32 listener_slot_5(void* self);                                      // 0x34ed0c -1
ListenerParams* listener_slot_6(ListenerParams* out, void* self);     // 0x34ed14
extern const ListenerFn k_listener_base_vt[7];                       // 0x4d13f0

}  // namespace gowc::engine
