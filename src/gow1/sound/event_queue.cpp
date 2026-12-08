// SuperMedo God of War Collection PC - decompiled GOW1: sound event / callback queue (see event_queue.h).
#include "gow1/sound/event_queue.h"

#include <cstdlib>
#include <cstring>

#include "gow1/assets/signal.h"
#include "gow1/assets/std_error.h"
#include "gow1/mem/heap.h"
#include "gow1/component/type_reader.h"
#include "gow1/render/dinkum_vector.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3std/alloc.h"
#include "sdk/ps3std/exception.h"

namespace gowc::component {
void component_lwmutex_create(ps3::sys_lwmutex_t* m);
void component_lwmutex_destroy(ps3::sys_lwmutex_t* m);
void component_lwmutex_lock(ps3::sys_lwmutex_t* m);
void component_lwmutex_unlock(ps3::sys_lwmutex_t* m);
// the stub is the component unit's 8-byte {vtable 0x4d9c20, -1} object (component/sync_stamp.cpp)
struct FileDevice;
void file_device_construct(FileDevice* self);   // 0x2f25d8
void file_device_destruct(FileDevice* self);    // 0x2f25f8
void file_device_nop(FileDevice* self);         // 0x2f2604 (called with no object)
u32 file_device_slot_10(FileDevice* self);      // 0x2f260c -> 0
}  // namespace gowc::component

namespace gowc::sound {

bep<EventQueue> g_event_queue;   // @gow1 00810350 @gow2 00839bd8

namespace {

// boost::bind(&EventQueue::member, queue, _1) as the slot keeps it: a GCC member pointer {function word
// (bit 0 set: vtable offset + 1), this adjustment} and the object
struct MemberBind {
    be<u32> fn;       // 0x00
    be<u32> adj;      // 0x04
    bep<void> obj;    // 0x08
};
GOWC_SIZE(MemberBind, 0x0c);
void member_slot_construct(assets::Slot* out, const MemberBind* f);
void member_slot_destruct(assets::Slot* s);

void stub_construct(EventStub* s) { component::file_device_construct(reinterpret_cast<component::FileDevice*>(s)); }
void stub_set(EventStub* s) { component::file_device_destruct(reinterpret_cast<component::FileDevice*>(s)); }

void release_holder(render::SharedPtr<void>& sp) {
    if (render::SharedCount* pn = sp.pn.get()) render::shared_release(pn);
    sp.px = nullptr;
    sp.pn = nullptr;
}

void clear_holders(EventQueue* q) {
    for (auto* p = q->holders.begin_ptr(); p != q->holders.end_ptr(); ++p) release_holder(*p);
    if (auto* p = q->holders.first.get()) mem::free_checked(p);
    q->holders.first = nullptr;
    q->holders.last = nullptr;
    q->holders.end = nullptr;
}

void clear_callbacks_raw(EventQueue* q) {
    if (EventCallback* p = q->callbacks.first.get()) mem::free_checked(p);
    q->callbacks.first = nullptr;
    q->callbacks.last = nullptr;
    q->callbacks.end = nullptr;
}

// Wait until the queue's generation has passed the callback's stamp.
// @gow1 00273430 @gow2 00327748
void wait_serial(EventQueue* q, const EventCallback* c) {
    while (u32(q->serial) <= u32(c->serial)) {
    }
}

void invoke_callback(const EventCallback& c) {
    auto* self = reinterpret_cast<u8*>(c.object.get()) + u32(c.extra);
    const u32 fnw = u32(c.fn);
    using Fn = void (*)(void*, u32, u32);
    if (fnw & 1u) {
        auto* vt = *reinterpret_cast<u8**>(self);
        auto* slot = reinterpret_cast<Fn*>(vt + (fnw - 1u));
        (*slot)(self, u32(c.arg0), u32(c.arg1));
    } else if (fnw) {
        reinterpret_cast<Fn>(uintptr_t(fnw))(self, u32(c.arg0), u32(c.arg1));
    }
}

// SharedCount for an EventSlot (vt 0x4d8660): dispose runs event_slot_destruct.
// @gow1 004046c0 @gow2 004663f4 @gow1 00404704 @gow2 00466438
void slot_count_dtor(render::SharedCount* c) { c->vt = &render::g_shared_count_base_vt; }
// @gow1 004046cc @gow2 00466400  (unreferenced: the pointer back)
void* slot_count_self(void* p) { return p; }
// @gow1 00404710 @gow2 00466444 @gow1 004046d4 @gow2 00466408
void slot_count_destroy_self(render::SharedCount* c) {
    slot_count_dtor(c);
    mem::free_checked(c);
}
// @gow1 004047b8 @gow2 004664ec
void slot_count_dispose(render::SharedCount* c) {
    auto* slot = static_cast<EventSlot*>(static_cast<render::SharedCountPtr*>(c)->px.get());
    if (slot) {
        event_slot_destruct(slot);
        mem::free_checked(slot);
    }
}
// (the table holds render_base_destroy 0x3ae190)
void slot_count_destroy(render::SharedCount* c) {
    if (c) c->vt->destroy_self(c);
}
// @gow1 004046b8 @gow2 004663ec
void* slot_count_get_deleter(render::SharedCount*) { return nullptr; }
const render::SharedCountVt g_event_slot_count_vt = {   // @gow1 004d8660 @gow2 00518568
    slot_count_dtor, slot_count_destroy_self, slot_count_dispose, slot_count_destroy,
    slot_count_get_deleter,
};

// the holders as the PS3 vector sees them: shared_ptr elements whose copies count
using Holder = component::CountedPtr<void>;
using HolderVector = ps3std::vector<Holder>;

// @gow1 00404c38 @gow2 00466968  vector<shared_ptr<EventSlot>>::insert(where, val): *out = the new element
void holders_insert(render::SharedPtr<void>** out, ps3std::vector<render::SharedPtr<void>>* v,
                    render::SharedPtr<void>* where, const render::SharedPtr<void>* val) {
    auto* hv = reinterpret_cast<HolderVector*>(v);
    const u32 off = hv->size() == 0 ? 0 : u32(reinterpret_cast<Holder*>(where) - hv->first.get());
    render::dinkum::insert_n(hv, reinterpret_cast<Holder*>(where), 1, *reinterpret_cast<const Holder*>(val),
                             assets::vector_xlen);
    *out = reinterpret_cast<render::SharedPtr<void>*>(hv->first.get() + off);
}

// @gow1 00405708 @gow2 00467438  vector<EventCallback>::push_back (Dinkumware's insert(end(), val))
void callbacks_push_back(ps3std::vector<EventCallback>* v, const EventCallback* c) { v->push_back(*c); }

void holders_push(EventQueue* q, render::SharedPtr<void>& sp) {
    auto& v = q->holders;
    if (v.first.get() && v.last.get() != v.end.get()) {
        auto* dst = v.last.get();
        dst->px = sp.px;
        dst->pn = sp.pn;
        if (render::SharedCount* pn = sp.pn.get()) render::shared_add_ref(pn);
        v.last = v.last.get() + 1;
        return;
    }
    render::SharedPtr<void>* it;
    holders_insert(&it, &v, v.last.get(), &sp);
}

void holders_reserve(EventQueue* q, u32 count) {
    if (count == 0) return;
    if (count >= 0x20000000u) {
        assets::vector_xlen();   // (0x404808, the vector at q+0x30 too long)
        return;
    }
    auto& v = q->holders;
    if (v.capacity() >= count) return;
    auto* buf = ps3std::allocate<render::SharedPtr<void>>(count);
    const u32 n = v.size();
    auto* src = v.begin_ptr();
    for (u32 i = 0; i < n; ++i) {
        buf[i].px = src[i].px;
        buf[i].pn = src[i].pn;
        if (render::SharedCount* pn = src[i].pn.get()) render::shared_add_ref(pn);
    }
    if (v.first.get()) {
        for (u32 i = 0; i < n; ++i) {
            if (render::SharedCount* pn = src[i].pn.get()) render::shared_release(pn);
        }
        mem::free_checked(v.first.get());
    }
    v.first = buf;
    v.last = buf + n;
    v.end = buf + count;
}

}  // namespace

// @gow1 002749a0 @gow2 00328cb8
u32 event_queue_probe_version() { return 1; }

// @gow1 00273488 @gow2 003277a0
u32 event_queue_needs_upgrade() {
    return event_queue_probe_version() > 1 ? 1u : 0u;
}

// @gow1 002734d4 @gow2 003277ec @gow1 002733e8 @gow2 00327700
void event_callback_construct(EventCallback* c, u32 serial, const EventCallback* src, u32 arg0,
                              u32 arg1) {
    c->object = nullptr;
    c->fn = 0;
    c->extra = 0;
    c->object = src->object;
    c->fn = src->fn;
    c->extra = src->extra;
    c->serial = serial;
    c->arg0 = arg0;
    c->arg1 = arg1;
}

// @gow1 002733b0 @gow2 003276c8 @gow1 00273448 @gow2 00327760  the same for an unstamped callback (serial 0)
void event_callback_construct_now(EventCallback* c, const EventBinder* src, u32 arg0, u32 arg1) {
    c->fn = 0;
    c->extra = 0;
    c->object = nullptr;
    c->fn = src->fn;
    c->extra = src->extra;
    c->object = src->object;
    c->serial = 0;
    c->arg0 = arg0;
    c->arg1 = arg1;
}

// @gow1 00273420 @gow2 00327738  the next generation (no lock)
void event_queue_next_serial(EventQueue* q) { q->serial = u32(q->serial) + 1; }

// @gow1 00273480 @gow2 00327798  (an empty member, no callers)
void event_queue_nop() {}

// Pop and invoke every queued callback (under the mutex for the pop only).
// @gow1 0027350c @gow2 00327824
void event_queue_drain(EventQueue* q) {
    for (;;) {
        EventCallback cur{};
        bool have = false;
        if (q) component::component_lwmutex_lock(&q->mutex);
        EventCallback* begin = q->callbacks.begin_ptr();
        EventCallback* end = q->callbacks.end_ptr();
        // (end - begin) + 0x17 > 0x2e  => at least one 0x18-byte element
        if (begin && u32(reinterpret_cast<u8*>(end) - reinterpret_cast<u8*>(begin)) + 0x17u > 0x2eu) {
            have = true;
            cur = *begin;
            EventCallback* dst = begin;
            for (EventCallback* src = begin + 1; src != end; ++src, ++dst) *dst = *src;
            q->callbacks.last = q->callbacks.last.get() - 1;
        }
        if (q) component::component_lwmutex_unlock(&q->mutex);
        if (!have) return;
        if (u32(cur.serial) != 0) wait_serial(q, &cur);
        invoke_callback(cur);
    }
}

// @gow1 002737bc @gow2 00327ad4
void event_queue_flush(EventQueue* q) {
    q->serial = u32(q->serial) + 1;
    event_queue_drain(q);
    while (s32(q->inflight) > 0) {
    }
    q->serial = 1;
}

// @gow1 0027381c @gow2 00327b34 @gow1 002739c4 @gow2 00327cdc
void event_queue_destruct(EventQueue* q) {
    g_event_queue = nullptr;
    clear_holders(q);
    stub_set(&q->stub);
    clear_callbacks_raw(q);
    component::component_lwmutex_destroy(&q->mutex);
}

// @gow1 00273b6c @gow2 00327e84 @gow1 00274138 @gow2 00328450
void event_queue_construct(EventQueue* q, u32 slot_count) {
    component::component_lwmutex_create(&q->mutex);
    q->callbacks.construct();
    stub_construct(&q->stub);
    g_event_queue = q;
    q->holders.construct();
    q->serial = 1;
    q->inflight = 0;
    holders_reserve(q, slot_count);

    for (u32 i = 0; i < slot_count; ++i) {
        // slot(boost::bind(&event_queue_slot_called, q, _1))
        MemberBind bind;
        bind.fn = bfn<u8(EventQueue*, u32)>::to_addr(&event_queue_slot_called);
        bind.adj = 0;
        bind.obj = q;
        assets::Slot key;
        member_slot_construct(&key, &bind);

        auto* slot = static_cast<EventSlot*>(mem::alloc(sizeof(EventSlot)));
        event_slot_construct(slot, &key);

        render::SharedCountPtr* pn = render::shared_count_new(slot, &g_event_slot_count_vt);
        render::SharedPtr<void> sp;
        sp.px = slot;
        sp.pn = pn;
        member_slot_destruct(&key);
        holders_push(q, sp);
        render::shared_release(pn);
    }
}

// @gow1 00274700 @gow2 00328a18  a callback queued under the lock, stamped with the queue's generation (drain waits for the
// next one before calling it)
void event_queue_post(EventQueue* q, const EventBinder* fn, u32 arg0, u32 arg1) {
    if (q) component::component_lwmutex_lock(&q->mutex);
    EventCallback c;
    c.object = fn->object;
    c.fn = fn->fn;
    c.extra = fn->extra;
    c.arg0 = arg0;
    c.arg1 = arg1;
    c.serial = q->serial;
    callbacks_push_back(&q->callbacks, &c);
    component::file_device_nop(reinterpret_cast<component::FileDevice*>(&q->stub));
    if (q) component::component_lwmutex_unlock(&q->mutex);
}

// @gow1 002747dc @gow2 00328af4  the same without the stamp (called as soon as drained)
void event_queue_post_now(EventQueue* q, const EventBinder* fn, u32 arg0, u32 arg1) {
    if (q) component::component_lwmutex_lock(&q->mutex);
    EventCallback c;
    c.object = fn->object;
    c.fn = fn->fn;
    c.extra = fn->extra;
    c.arg0 = arg0;
    c.arg1 = arg1;
    c.serial = 0;
    callbacks_push_back(&q->callbacks, &c);
    component::file_device_nop(reinterpret_cast<component::FileDevice*>(&q->stub));
    if (q) component::component_lwmutex_unlock(&q->mutex);
}

// @gow1 00274908 @gow2 00328c20  the function every event slot's signal is connected to (bound to the queue): it gathers the
// slot's stub and the queue's stub into a local vector, frees it and answers true
u8 event_queue_slot_called(EventQueue* q, u32 arg) {
    ps3std::vector<bep<void>> stubs;
    stubs.construct();
    vector_ptr_push_back(&stubs, bep<void>(ptr<u8>(arg + 0x1c)));
    vector_ptr_push_back(&stubs, bep<void>(&q->stub));
    if (void* p = stubs.first.get()) mem::free_checked(p);
    return 1;
}

// @gow1 002749a8 @gow2 00328cc0
u8 event_queue_callbacks_empty_flag(EventQueue* q) {
    (void)q;
    return u8(component::file_device_slot_10(nullptr));
}

// ---- the slot's signal: boost::signal<void(), ..., int, std::less<int>> made with an empty comparator and an
// empty tracked object (the types' tables 0x4d86a8 / 0x4d86b8 over 0x4d86d0)

// boost::any::placeholder and the holder of an empty object (8 bytes: the table, its byte)
// @gow1 004063cc @gow2 004680b8
void any_placeholder_dtor(assets::AnyHolder* h);
// @gow1 0040639c @gow2 00468088
void any_placeholder_destroy(assets::AnyHolder* h);
// @gow1 00341a70  (a pure virtual call)
assets::AnyHolder* any_placeholder_clone(const assets::AnyHolder*) { std::abort(); }
const assets::AnyHolderVt g_any_placeholder_vt = {any_placeholder_dtor, any_placeholder_destroy,
                                                  any_placeholder_clone};   // @gow1 004d86d0 @gow2 005185c0
void any_placeholder_dtor(assets::AnyHolder* h) { h->vt = &g_any_placeholder_vt; }
void any_placeholder_destroy(assets::AnyHolder* h) {
    h->vt = &g_any_placeholder_vt;
    mem::free_checked(h);
}

namespace {
// a boost::function's table: the manager, then the invoker
struct GroupCompareVt : assets::FunctionManagerVt {
    s32 (*invoke)(const void* functor, const assets::StoredGroup* a, const assets::StoredGroup* b);   // 0x04
};

// @gow1 004062c8 @gow2 00467fd8  the empty comparator's manager: clone copies its byte, destroy does nothing, the type
// queries answer null
void group_compare_manage(const void* in, void* out, s32 op) {
    if (op == 0) {
        *static_cast<u8*>(out) = *static_cast<const u8*>(in);
    } else if (op != 1) {
        *static_cast<be<u32>*>(out) = 0;
    }
}

// @gow1 004062f8 @gow2 00468008  group_bridge_compare<std::less<int>>: the front group (kind 1) before all others, the back
// group (2) after all, the grouped ones by their int
s32 group_compare_invoke(const void*, const assets::StoredGroup* a, const assets::StoredGroup* b) {
    const s32 ka = a->kind, kb = b->kind;
    if (ka == 1) return kb != 1;
    if (ka == 2) return 0;
    if (kb == 1) return 0;
    if (kb == 2) return 1;
    return *static_cast<const be<s32>*>(a->group.px.get()) < *static_cast<const be<s32>*>(b->group.px.get());
}

const GroupCompareVt g_group_compare_vt = {{group_compare_manage}, group_compare_invoke};   // @gow1 004d86a8 @gow2 00518598


struct EmptyHolder : assets::AnyHolder {
    u8 value;
    u8 _05[3];
};
GOWC_SIZE(EmptyHolder, 8);
assets::AnyHolder* empty_holder_clone(const assets::AnyHolder* h);
// @gow1 004063d8 @gow2 004680c4
void empty_holder_dtor(assets::AnyHolder* h) { h->vt = &g_any_placeholder_vt; }
// @gow1 00406944 @gow2 00468630
void empty_holder_destroy(assets::AnyHolder* h) {
    h->vt = &g_any_placeholder_vt;
    mem::free_checked(h);
}
const assets::AnyHolderVt g_empty_holder_vt = {empty_holder_dtor, empty_holder_destroy,
                                               empty_holder_clone};   // @gow1 004d86b8 @gow2 005185a8
// @gow1 004063e4 @gow2 004680d0
assets::AnyHolder* empty_holder_clone(const assets::AnyHolder*) {
    auto* h = static_cast<EmptyHolder*>(mem::alloc(8));
    h->vt = &g_empty_holder_vt;
    return h;
}

// @gow1 004045a0 @gow2 004662d4  boost::function's has_empty_target for the comparator: never
u8 group_compare_is_empty(const void*) { return 0; }

// ---- the slot every event slot's signal is connected to: function1<bool, u32> holding a MemberBind

// @gow1 004045a8 @gow2 004662dc  boost::optional<EventCallback>'s safe-bool member (drain only tests its address)
u8 optional_is_initialized(const u8* opt) { return *opt; }

// @gow1 004045b0 @gow2 004662e4  the bind's manager: clone copies the 12 bytes, destroy does nothing, the type queries
// answer null
void member_bind_manage(const void* in, void* out, s32 op) {
    if (op == 0) {
        const auto* src = static_cast<const MemberBind*>(in);
        auto* dst = static_cast<MemberBind*>(out);
        dst->fn = src->fn;
        dst->adj = src->adj;
        dst->obj = src->obj;
    } else if (op != 1) {
        *static_cast<be<u32>*>(out) = 0;
    }
}

// @gow1 004045f0 @gow2 00466324  the bind's invoker: (obj + adj)->*fn(a1), through the vtable when the word's bit 0 is set
u8 member_bind_invoke(const void* functor, u32 a1) {
    const auto* b = static_cast<const MemberBind*>(functor);
    u8* self = static_cast<u8*>(b->obj.get()) + u32(b->adj);
    using Fn = u8 (*)(void* self, u32 a1);
    u32 fnw = b->fn;
    if (fnw & 1u) {
        u8* vt = ptr<u8>(*reinterpret_cast<be<u32>*>(self));
        fnw = *reinterpret_cast<be<u32>*>(vt + (fnw - 1u));
    }
    return reinterpret_cast<Fn>(std::uintptr_t(fnw))(self, a1);
}

struct MemberBindVt : assets::FunctionManagerVt {
    u8 (*invoke)(const void* functor, u32 a1);   // 0x04
};
const MemberBindVt g_member_bind_vt = {{member_bind_manage}, member_bind_invoke};   // @gow1 004d8630 @gow2 00518538

// sp_counted_impl_p<slot_base::data_t> (vtable 0x4d8640)
// @gow1 00404740 @gow2 00466474  dispose: delete the slot data (its watch connection, then the bound-object vector)
void slot_data_count_dispose(render::SharedCount* c) {
    auto* d = static_cast<assets::SlotData*>(static_cast<render::SharedCountPtr*>(c)->px.get());
    if (!d) return;
    assets::signal_connection_destruct(&d->watch);
    auto* objs = reinterpret_cast<ps3std::vector<bep<void>>*>(d->bound_objects);
    if (void* p = objs->first.get()) mem::free_checked(p);
    objs->first = nullptr;
    objs->last = nullptr;
    objs->end = nullptr;
    mem::free_checked(d);
}
// (the table's dtor / deleting dtor are 0x404704 / 0x4046d4, byte-identical to the event slot count's; its
// get_deleter 0x4046b0 answers null like 0x4046b8)
const render::SharedCountVt g_slot_data_count_vt = {   // @gow1 004d8640 @gow2 00518548
    slot_count_dtor, slot_count_destroy_self, slot_data_count_dispose, slot_count_destroy,
    slot_count_get_deleter,
};

// @gow1 004054f8 @gow2 00467228  slot<function1<bool, u32>>::slot(f): the function (empty unless f has a target), new
// slot data held by a fresh count, then create_connection
void member_slot_construct(assets::Slot* out, const MemberBind* f) {
    out->data.pn = nullptr;
    out->data.px = nullptr;
    MemberBind copy = *f;
    out->manager = nullptr;
    if (!group_compare_is_empty(&copy)) {
        auto* dst = reinterpret_cast<MemberBind*>(out->functor);
        dst->fn = copy.fn;
        dst->adj = copy.adj;
        out->manager = &g_member_bind_vt;
        dst->obj = copy.obj;
    } else {
        out->manager = nullptr;
    }
    auto* d = static_cast<assets::SlotData*>(mem::alloc(0x1c));
    d->watch.flag0 = 0;
    std::memset(d->bound_objects + 4, 0, 0xc);
    d->watch.px = nullptr;
    d->watch.pn = nullptr;
    auto* pn = static_cast<render::SharedCountPtr*>(mem::alloc(0x10));
    pn->vt = &render::g_shared_count_base_vt;
    pn->vt = &g_slot_data_count_vt;
    render::SharedCount* old = out->data.pn.get();
    pn->px = d;
    pn->weak_count = 1;
    out->data.pn = pn;
    out->data.px = d;
    pn->use_count = 1;
    if (old) render::shared_release(old);
    assets::slot_create_connection(out);
}

// ~slot (inlined in event_queue_construct): the function destroyed, then the data's count released
void member_slot_destruct(assets::Slot* s) {
    if (const assets::FunctionManagerVt* m = s->manager.get()) {
        if (m->manage) m->manage(s->functor, s->functor, 1);
        s->manager = nullptr;
    }
    if (render::SharedCount* pn = s->data.pn.get()) render::shared_release(pn);
}
}  // namespace

// @gow1 00405cd0 @gow2 00467a00  vector<T*>::push_back(v) (the _Insert_n(end(), 1, v) copy for 4-byte elements)
void vector_ptr_push_back(ps3std::vector<bep<void>>* v, const bep<void>& value) { v->push_back(value); }

// @gow1 00274ab0 @gow2 00328dc8 @gow1 00274c78 @gow2 00328f90  the slot's signal (a bound shared signal with the empty comparator and an
// empty tracked object), its connection list (an empty ring), the stub, then `bind_arg` connected (the
// connection handle dropped at once)
void event_slot_construct(EventSlot* s, const assets::Slot* bind_arg) {
    u8 comparator = u8(addr_of(s));   // std::less<int> (its byte is whatever the register held)
    assets::SignalFunction compare;
    compare.manager = nullptr;
    if (!group_compare_is_empty(&comparator)) {
        compare.functor[0] = comparator;
        compare.manager = &g_group_compare_vt;
    }
    assets::Any tracked;
    auto* h = static_cast<EmptyHolder*>(mem::alloc(8));
    h->vt = &g_empty_holder_vt;
    tracked.content = h;
    assets::signal_make_bound_shared(reinterpret_cast<render::SharedPtr<assets::BoundSignal>*>(&s->signal),
                                     &compare, &tracked);
    if (assets::AnyHolder* c = tracked.content.get()) c->vt->destroy(c);
    if (const assets::FunctionManagerVt* m = compare.manager.get()) {
        m->manage(compare.functor, compare.functor, 1);
        compare.manager = nullptr;
    }
    auto* head = static_cast<assets::ConnectionNode*>(mem::alloc_aligned(0x14, 4));
    s->_18 = 0xffffffffu;
    s->connections.clearing = 0;
    head->next = head;
    head->prev = head;
    s->connections.size = 0;
    s->connections.head = head;
    stub_construct(&s->stub);
    assets::SharedHandle conn;
    assets::signal_connect(&conn, reinterpret_cast<const render::SharedPtr<assets::BoundSignal>*>(&s->signal),
                           bind_arg, 0);
    assets::signal_connection_destruct(&conn);
}

// @gow1 002749d8 @gow2 00328cf0 @gow1 00274a44 @gow2 00328d5c
void event_slot_destruct(EventSlot* s) {
    component::file_device_nop(reinterpret_cast<component::FileDevice*>(&s->stub));
    stub_set(&s->stub);
    assets::signal_connection_list_clear(&s->connections);
    assets::signal_shared_ptr_release(&s->signal);
}

}  // namespace gowc::sound
