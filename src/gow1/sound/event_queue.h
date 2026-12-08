// SuperMedo God of War Collection PC - decompiled GOW1: the sound-side event / callback queue
// (0x273488..): an lwmutex, a queue of bound callbacks, and a pool of SharedPtr slots the
// constructor pre-allocates. The live instance pointer is g_event_queue (0x810350).
#pragma once
#include "gowc/types.h"
#include "gow1/assets/signal.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3_api.h"
#include "sdk/ps3std/vector.h"

namespace gowc::sound {

// One queued callback: boost::function-like binder + two args + a serial stamp.
struct EventCallback {
    bep<void> object;    // 0x00
    be<u32> fn;          // 0x04 bit0 set => member pointer
    be<u32> extra;       // 0x08 added to object for the callee's `this`
    be<u32> arg0;        // 0x0c
    be<u32> arg1;        // 0x10
    be<u32> serial;      // 0x14 wait until queue.serial > this before invoke
};
GOWC_SIZE(EventCallback, 0x18);

// Stub vt blob at EventQueue+0x28 (same shape as component_stub_vt_construct).
struct EventStub {
    bep<void> vt;        // 0x00
    be<u32> word;        // 0x04 0xffffffff
};
GOWC_SIZE(EventStub, 8);

struct EventQueue {
    ps3::sys_lwmutex_t mutex;                          // 0x00
    ps3std::vector<EventCallback> callbacks;           // 0x18
    EventStub stub;                                    // 0x28
    ps3std::vector<render::SharedPtr<void>> holders;   // 0x30
    be<s32> inflight;                                  // 0x40 spin target while draining
    be<u32> serial;                                    // 0x44 generation for stamped callbacks
};
GOWC_OFFSET(EventQueue, callbacks, 0x18);
GOWC_OFFSET(EventQueue, stub, 0x28);
GOWC_OFFSET(EventQueue, holders, 0x30);
GOWC_OFFSET(EventQueue, inflight, 0x40);
GOWC_OFFSET(EventQueue, serial, 0x44);
GOWC_SIZE(EventQueue, 0x48);

// A 0x24 slot held in `holders`: bound signal SharedPtr + connection list + stub.
struct EventSlot {
    render::SharedPtr<void> signal;   // 0x00
    assets::ConnectionList connections;   // 0x08
    be<u32> _18;                      // 0x18 -1
    EventStub stub;                   // 0x1c
};
GOWC_SIZE(EventSlot, 0x24);

extern bep<EventQueue> g_event_queue;   // 0x810350
// boost::any::placeholder's table (event_queue.cpp; its clone is the pure virtual call)
extern const assets::AnyHolderVt g_any_placeholder_vt;   // 0x4d86d0

// Capability stubs used by the audio platform probe.
u32 event_queue_probe_version();                 // 0x2749a0 always 1
u32 event_queue_needs_upgrade();                 // 0x273488 1 when probe > 1 (never)

void event_callback_construct(EventCallback* c, u32 serial, const EventCallback* src, u32 arg0,
                              u32 arg1);         // 0x2734d4

struct EventBinder;
void event_callback_construct_now(EventCallback* c, const EventBinder* src, u32 arg0, u32 arg1);   // 0x2733b0
void event_queue_next_serial(EventQueue* q);     // 0x273420
void event_queue_nop();                          // 0x273480

void event_queue_drain(EventQueue* q);           // 0x27350c
void event_queue_flush(EventQueue* q);           // 0x2737bc bump serial, drain, wait inflight
void event_queue_destruct(EventQueue* q);        // 0x27381c / 0x2739c4
void event_queue_construct(EventQueue* q, u32 slot_count);  // 0x273b6c / 0x274138
// a bound function (boost::function-like: object, function word, this-offset)
struct EventBinder {
    bep<void> object;    // 0x00
    be<u32> fn;          // 0x04
    be<u32> extra;       // 0x08
};
void event_queue_post(EventQueue* q, const EventBinder* fn, u32 arg0, u32 arg1);      // 0x274700 stamped
void event_queue_post_now(EventQueue* q, const EventBinder* fn, u32 arg0, u32 arg1);  // 0x2747dc
u8 event_queue_slot_called(EventQueue* q, u32 arg);   // 0x274908 always 1 (the slots' bound function)
u8 event_queue_callbacks_empty_flag(EventQueue* q);  // 0x2749a8 always 0

void event_slot_construct(EventSlot* s, const assets::Slot* slot);  // 0x274ab0 / 0x274c78
// vector<T*>::push_back (Dinkumware _Insert_n(end(), 1, v)) out of line
void vector_ptr_push_back(ps3std::vector<bep<void>>* v, const bep<void>& value);   // 0x405cd0
void event_slot_destruct(EventSlot* s);                   // 0x2749d8 / 0x274a44

}  // namespace gowc::sound
