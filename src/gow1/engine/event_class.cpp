// SuperMedo God of War Collection PC - decompiled GOW1: the event manager (class 16, table 0x4d6578 over the
// class manager base). Its objects are channels (a ring buffer of queued events and 32 callbacks by event
// kind; pool g_00699538) and events (id, state, kind; pool g_0069953c). Updating a channel calls each queued
// event's callback in order.
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::bep<gowc::mem::Pool> g_00699538;   // channels (0xa4 bytes)
extern gowc::bep<gowc::mem::Pool> g_0069953c;   // events (0x14 bytes)
}

namespace gowc::engine {

void child_slot_assign(u32 cls);   // 0x15d558

struct Event {
    be<u32> id;     // 0x00
    be<u16> state;  // 0x04
    u8 _06[2];
    be<u32> kind;   // 0x08 the channel's callback index
};

struct EventChannel {
    be<u32> id;                          // 0x00
    be<u16> state;                       // 0x04
    u8 _06[2];
    be<u32> _08;                         // 0x08
    be<u32> _0c;                         // 0x0c
    ObjLink ring;                        // 0x10 (empty: points at itself)
    bep<bep<Event>> queue;               // 0x18
    u8 capacity;                         // 0x1c a power of 2
    u8 head;                             // 0x1d 0xff: empty
    u8 tail;                             // 0x1e
    u8 owns_queue;                       // 0x1f
    be<u32> _20;                         // 0x20
    bfn<void(Event*)> callbacks[0x20];   // 0x24
};
GOWC_SIZE(EventChannel, 0xa4);

struct EventClass : ObjClass {
    be<u32> next_serial;   // 0x30
};
GOWC_SIZE(EventClass, 0x34);

namespace {

bool is_event(u32 id) { return ((id >> 16) & 0xfff) == 0; }

// @gow1 00392d54
void event_class_dtor(ObjClass*) {}
// @gow1 00392d04
void event_class_destroy_self(ObjClass* c) { mem::free_checked(c); }

// @gow1 00390684  runs the queued events, oldest first
void event_class_update(ObjClass*, ObjHdr* o) {
    auto* ch = reinterpret_cast<EventChannel*>(o);
    while (ch->head != 0xff) {
        Event* e = ch->queue.get()[ch->head].get();
        ch->callbacks[u32(e->kind)](e);
        ch->head = u8((ch->head + 1) & (ch->capacity - 1));
        if (ch->head == ch->tail) {
            ch->head = 0xff;
            ch->tail = 0;
        }
    }
}

// @gow1 00390c40  the definition handed to construct: events get the next serial number
void* event_class_make(ObjClass* c, ObjHdr*, const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    auto* out = static_cast<be<u32>*>(mem::alloc(8));
    const u32 id = d[0];
    if (is_event(id)) {
        auto* ec = reinterpret_cast<EventClass*>(c);
        out[1] = u32(ec->next_serial);
        ec->next_serial = u32(ec->next_serial) + 1;
    } else {
        out[1] = u32(d[1]);
    }
    out[0] = id;
    return out;
}

// @gow1 0039099c
ObjHdr* event_class_alloc(ObjClass*, const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    if (is_event(d[0])) {
        auto* e = static_cast<Event*>(mem::pool_alloc(g_0069953c.get()));
        e->state = 0x20;
        e->id = (u32(d[0]) & 0x0fffffff) | 0x40000000;
        e->kind = u32(d[1]);
        return reinterpret_cast<ObjHdr*>(e);
    }
    auto* ch = static_cast<EventChannel*>(mem::pool_alloc(g_00699538.get()));
    ch->id = (u32(d[0]) & 0x0fffffff) | 0x40000000;
    ch->state = 0x20;
    ch->_0c = 0;
    ch->_08 = 0;
    ch->ring.prev = &ch->ring;
    ch->ring.next = &ch->ring;
    const u32 n = d[1];
    ch->owns_queue = 1;
    ch->tail = 0;
    ch->queue = static_cast<bep<Event>*>(mem::alloc((n & 0x3fffffff) << 2));
    ch->capacity = u8(n);
    ch->head = 0xff;
    for (auto& cb : ch->callbacks) cb = nullptr;
    return reinterpret_cast<ObjHdr*>(ch);
}

// @gow1 00390b00
void event_class_free(ObjClass*, ObjHdr* o) {
    if (is_event(o->id)) {
        mem::pool_free(g_0069953c.get(), o);
        return;
    }
    auto* ch = reinterpret_cast<EventChannel*>(o);
    if (ch->owns_queue && ch->queue) mem::free_checked(ch->queue.get());
    ObjLink* ring = &ch->ring;
    for (ObjLink* l = ring->next.get(); l != ring;) {
        ObjLink* next = l->next.get();
        mem::pool_free(mem::g_heaps.pool_12.get(), l);
        l = next;
    }
    ring->prev = ring;
    ring->next = ring;
    mem::pool_free(g_00699538.get(), ch);
}

ObjClassVt make_vt() {
    ObjClassVt vt = g_obj_class_vt;
    vt.dtor = event_class_dtor;
    vt.destroy_self = event_class_destroy_self;
    vt.update = event_class_update;
    vt.slot_28 = reinterpret_cast<decltype(vt.slot_28)>(event_class_make);   // (self, o, def)
    vt.alloc = event_class_alloc;
    vt.free = event_class_free;
    return vt;
}

}  // namespace

const ObjClassVt g_event_class_vt = make_vt();   // @gow1 004d6578

// @gow1 001bce14  (class 16, inlined in 0x1bbf84)
ObjHdr* event_class_alloc_manager(const ObjDef* def) {
    auto* d = reinterpret_cast<const be<u32>*>(def);
    auto* c = static_cast<EventClass*>(mem::alloc(sizeof(EventClass)));
    c->hdr.id = (u32(d[0]) & 0x0fff0000) | (u32(d[0]) & 0xffff) | 0x40000000;
    c->hdr.state = 0x20;
    c->hdr.prev = nullptr;
    c->hdr.next = nullptr;
    c->hdr.guard = 0xdeadbeef;
    c->max_active = u32(d[3]);
    c->_1c = u32(d[2]);
    c->_20 = -1;
    c->active = nullptr;
    c->active_tail = nullptr;
    c->active_count = 0;
    c->hdr.guard = u32(d[4]);
    c->vt = &g_event_class_vt;
    c->next_serial = 0;
    g_00699538 = mem::pool_create(mem::heap_current(), 0xa4, c->_1c, 0, 8);
    g_0069953c = mem::pool_create(mem::heap_current(), 0x14, 0x20, 0, 8);
    child_slot_assign(0x10);
    return &c->hdr;
}

}  // namespace gowc::engine
