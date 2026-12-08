// SuperMedo God of War Collection PC - decompiled GOW1: class 23, the HFSMs (hierarchical state machines).
// A level record (hfsm_record.cpp) makes an HfsmDef; the class allocates one 0x38-byte Hfsm per def
// (hfsm_object.cpp). The Hfsm owns a behaviour object made by the behaviour registry (core/behavior_types)
// and runs that behaviour's current state on the messages it receives.
#pragma once
#include "gow1/engine/object.h"

namespace gowc::engine {

// what a class 23 level record makes (0x13af1c)
struct HfsmDef {
    be<u32> id;       // 0x00 payload id (ObjDef::id)
    bep<u8> data;     // 0x04 per-type bytes (heap), or 0
    s8 type;          // 0x08 behaviour registry index
    u8 owned;         // 0x09 nonzero: the Hfsm frees this def when it dies (0 from the record loader)
    be<u16> flags;    // 0x0a payload +0x1c
    be<u32> kind;     // 0x0c 1 (the class only allocates for kind 1)
};
GOWC_SIZE(HfsmDef, 0x10);
// a def the game makes (0x13b8c8): owned, the type found by name, data copied (when the type has any)
void hfsm_def_init(HfsmDef* d, const char* name, const void* data, u16 flags);

// a message handed to an HFSM (always built on the stack)
struct HfsmMsg {
    be<u16> type;     // 0x00 0x66 start, 0x67 finish, 0x7a deactivate, 0 exit
    u8 _02[2];
    be<u32> a;        // 0x04
    be<u32> b;        // 0x08
    be<u32> c;        // 0x0c
    be<u32> d;        // 0x10
};
GOWC_SIZE(HfsmMsg, 0x14);

// A behaviour object (made by behavior::create) and its states. States are small objects inside the
// behaviour; a child state passes what it does not handle to its parent.
struct Hfsm;
struct HfsmState;
struct HfsmStateVt {
    HfsmState* (*handle)(HfsmState* self, Hfsm* h, HfsmMsg* msg);              // 0x00 next state, or 0
    void (*exit)(HfsmState* self, HfsmState* next, Hfsm* h, HfsmMsg* msg);     // 0x04
};
struct HfsmState {
    bep<const HfsmStateVt> vt;    // 0x00
};
struct HfsmChildState : HfsmState {
    bep<HfsmState> parent;        // 0x04
};
GOWC_SIZE(HfsmChildState, 8);

struct Behaviour;
struct BehaviourVt {
    void (*dtor)(Behaviour* self);                                  // 0x00
    void (*destroy)(Behaviour* self);                               // 0x04 dtor + mem::free
    HfsmState* (*enter)(Behaviour* self, Hfsm* h, HfsmMsg* msg);    // 0x08 the first state
};
struct Behaviour {
    bep<const BehaviourVt> vt;    // 0x00
};
extern const BehaviourVt g_behaviour_base_vt;   // 0x4d2e40 (enter is pure virtual)
void behaviour_destruct(Behaviour* b);           // 0x361d64
void behaviour_destroy(Behaviour* b);            // 0x361be0

struct Hfsm;
// PS3 vtable layout (0x4d44b8; the abstract base 0x4d44e8 has the same slots 0/1/8)
struct HfsmVt {
    void (*dtor)(Hfsm* self);                       // 0x00
    void (*destroy)(Hfsm* self);                    // 0x04 dtor + free
    void (*handle)(Hfsm* self, HfsmMsg* msg);       // 0x08 run the current state on a message
    u32 (*slot_0c)(Hfsm* self);                     // 0x0c
    void (*slot_10)(Hfsm* self);                    // 0x10
    void (*update)(Hfsm* self);                     // 0x14 make the behaviour / enter its first state
    void (*on_finish)(Hfsm* self);                  // 0x18
    void (*reset)(Hfsm* self, u32 restart);         // 0x1c
    void (*finish)(Hfsm* self);                     // 0x20 once: message 0x67, on_finish
};

struct Hfsm {
    bep<const HfsmVt> vt;                         // 0x00
    Obj obj;                                      // 0x04 the class sees +4; owner +0x1c, def +0x20
    bfn<void(Hfsm*, HfsmMsg*)> fallback;          // 0x24 called with messages the state did not take
    be<u32> _28;                                  // 0x28
    be<u32> finished;                             // 0x2c finish ran
    bep<Behaviour> behaviour;                     // 0x30 from behavior::create(def->type)
    bep<HfsmState> state;                         // 0x34 the behaviour's current state object
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Hfsm, obj, 0x04);
GOWC_OFFSET(Hfsm, fallback, 0x24);
GOWC_OFFSET(Hfsm, state, 0x34);
#pragma clang diagnostic pop
GOWC_SIZE(Hfsm, 0x38);

inline Hfsm* hfsm_of(ObjHdr* o) { return o ? reinterpret_cast<Hfsm*>(reinterpret_cast<u8*>(o) - 4) : nullptr; }

// class 23 object slots (table 0x4d4590, world_class.cpp)
void hfsm_class_update_all(ObjClass* c);                              // 0x13bea0
ObjHdr* hfsm_class_alloc(ObjClass* c, const ObjDef* def);             // 0x13bdcc
void hfsm_class_free(ObjClass* c, ObjHdr* o);                         // 0x13bc14
bool hfsm_class_can_free(ObjClass* c, ObjHdr* o);                     // 0x13c01c
bool hfsm_class_can_deactivate(ObjClass* c, ObjHdr* o);               // 0x13c074

}  // namespace gowc::engine
