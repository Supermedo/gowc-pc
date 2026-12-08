// SuperMedo God of War Collection PC - decompiled GOW1: the class 21 system (vtable 0x4d4810), the game's
// message post office. It keeps
//   - 16 touch slots: a sphere (around an instance, or in its frame) whose touching instances are tracked
//     each frame; instances entering / leaving are told with message 0x77 (engine/touch_slots.cpp)
//   - 256 timers: an instance gets message 0x74 when its timer runs out
//   - 256 handlers: an instance's objects that want its messages forwarded (Handler21Vt::fire)
//   - 512 queued messages, delivered to their instances at the end of the update.
// The class's own slots are in system_class.cpp; the slots / timers / handler add are in
// touch_slots.cpp.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/system_class.h"
#include "gowc/game.h"

namespace gowc::engine {

struct Instance;

struct Handler21;
struct Handler21Vt {
    void (*fire)(Handler21* self, void* msg);
};
struct Handler21 {
    bep<const Handler21Vt> vt;   // 0x00
    be<u32> id;                  // 0x04 the instance it is for
    bep<u8> owner;               // 0x08 the object that made it (its +0x44 points back at the handler)
};
GOWC_SIZE(Handler21, 0x0c);

struct Timed21 {
    be<u32> id;      // 0 = free; else the instance told when the timer runs out
    be<f32> timer;   // seconds left
};
GOWC_SIZE(Timed21, 0x08);

// touch slot flags (Slot21::flags)
enum : u8 {
    kTouchLocal = 0x1,      // `pos` is in the instance's frame (its matrix at +0x20)
    kTouchLeave = 0x2,      // tell leaving instances (and not entering ones)
    kTouchKeep = 0x4,       // stay running after a leave / enter was told
    kTouchRunning = 0x8,    // the slot is in use
};

// a touch slot (0x20 bytes): run each frame while kTouchRunning is set
struct Slot21 {
    be<f32> pos[3];              // 0x00
    be<f32> radius;              // 0x0c 160 when started
    bep<Instance> instance;      // 0x10 the instance it belongs to (its messages go there; it is not reported)
    bep<HeapArray> inside;       // 0x14 the instances inside (bit 31: seen this frame), made on the first one
    be<u32> mask;                // 0x18 the query mask; instances whose +0xec word has a bit outside it are not counted
    u8 flags;                    // 0x1c kTouch*
    u8 _1d[3];
};
GOWC_SIZE(Slot21, 0x20);

// a message queued for an instance, delivered at the end of the update (0x18 bytes)
struct Queued21 {
    bep<Instance> target;        // 0x00
    u8 msg[0x14];                // 0x04
};
GOWC_SIZE(Queued21, 0x18);

// GOW2's (0x3834 bytes) has no touch slots and no handlers: the timers at 0x2c, the queue at 0x82c
struct System21 : System {
#if GOWC_GAME == 1
    Slot21 slots[16];            // 0x2c
#endif
    Timed21 timed[256];          // 0x22c (GOW2 0x2c)
#if GOWC_GAME == 1
    Handler21 handlers[256];     // 0xa2c
#endif
    Queued21 queue[512];         // 0x162c (GOW2 0x82c)
#if GOWC_GAME == 1
    be<u16> slots_running;       // 0x462c
    be<u16> timed_count;         // 0x462e
    be<u16> _4630;               // handlers in use
    be<u16> queued;              // 0x4632
#else
    be<u16> timed_count;         // 0x382c
    be<u16> queued;              // 0x382e
#endif
    be<u32> paused;              // 0x4634 (GOW2 0x3830)
};
GOWC_SIZE(System21, GOWC_PICK(0x4638, 0x3834));
GOWC_OFFSET(System21, queue, GOWC_PICK(0x162c, 0x82c));
GOWC_OFFSET(System21, paused, GOWC_PICK(0x4634, 0x3830));

void system21_dtor(ObjClass* c);           // system_base.cpp
void system21_destroy_self(ObjClass* c);
void system21_pause_all(ObjClass* c);
void system21_resume_all(ObjClass* c);
// the queued messages delivered, and the listeners' calls (src/engine/engine/listeners.cpp)
void system21_deliver(System21* s);
void level_listeners_call(ObjClass* lvl, void* msg);
void levels_listeners_call(ObjClass* c, void* msg);
struct LevelSet;
void set_listeners_call(LevelSet* set, void* msg);

}  // namespace gowc::engine
