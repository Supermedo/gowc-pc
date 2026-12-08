// SuperMedo God of War Collection PC - decompiled GOW1: the class 21 system's touch slots, timers and
// handler list (see touch_slots.h / system21.h).
#include <cmath>
#include <cstring>

#include "gow1/engine/coll_query.h"
#include "gow1/engine/collision.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/object.h"
#include "gow1/engine/system21.h"
#include "gow1/engine/touch_slots.h"
#include "gow1/game/hfsm.h"
#include "gow1/mem/heap.h"

extern "C" gowc::bep<gowc::engine::ObjClass> g_00563984;   // the default level (level_sets.cpp)

namespace gowc::engine {

namespace {

System21* post_office() { return reinterpret_cast<System21*>(g_006cffd0[21].get()); }   // 0x6d0024

// the message a slot sends (0x14 bytes, id 0x77): the slot and the instance that entered / left
struct TouchMsg {
    be<u16> id;           // 0x00 0x77
    be<u16> _02;          // 0x02 (left as it was on the stack on the PS3)
    bep<Slot21> slot;     // 0x04
    be<u32> _08;          // 0x08 0
    be<u32> _0c;          // 0x0c 0
    be<u32> instance;     // 0x10 the instance (from the inside list: may carry bit 31, see touch_slot_frame)
};
GOWC_SIZE(TouchMsg, 0x14);

void post_touch(Slot21* slot, u32 instance) {
    TouchMsg m{};
    m.id = 0x77;
    m.slot = slot;
    m._08 = 0;
    m._0c = 0;
    m.instance = instance;
    message_post(g_006cffd0[21].get(), slot->instance.get(), &m);
}

be<u32>* words(HeapArray* a) { return reinterpret_cast<be<u32>*>(a->data.get()); }

}  // namespace

// ---- timers

// @gow1 00140f3c
s32 timer_start(System21* s, u32 id, s32 ms) {
    for (s32 i = 0; i < 0x100; ++i) {
        Timed21& t = s->timed[i];
        if (u32(t.id) != 0) continue;
        t.id = id;
        t.timer = f32(ms) / 1000.0f;
        s->timed_count = u16(u16(s->timed_count) + 1);
        return i;
    }
    return -1;
}

// @gow1 00140fc0  (no range check on `index`)
void timer_stop(System21* s, u32 id, s32 index) {
    Timed21& t = s->timed[index];
    if (u32(t.id) != id) return;
    s->timed_count = u16(u16(s->timed_count) - 1);
    t.id = 0;
}

// @gow1 00140ff4
s32 timer_ms_left(System21* s, u32 index) {
    if (index > 0xff) return -1;
    const Timed21& t = s->timed[index];
    if (u32(t.id) == 0) return -1;
    return s32(f32(t.timer) * 1000.0f);   // fctiwz: truncated
}

// ---- handlers

// @gow1 00141048  (no check for a full table)
void handler_add(System21* s, u32 id, u8* owner) {
    Handler21& h = s->handlers[u16(s->_4630)];
    h.owner = owner;
    h.id = id;
    *reinterpret_cast<be<u32>*>(owner + 0x44) = addr_of(&h);
    s->_4630 = u16(u16(s->_4630) + 1);
}

// ---- touch slots

// @gow1 0014121c
void touch_slot_stop(System21* s, Slot21* slot) {
    if (!(slot->flags & kTouchRunning)) return;
    slot->flags = u8(slot->flags & ~kTouchRunning);
    s->slots_running = u16(u16(s->slots_running) - 1);
}

// @gow1 0014136c
void touch_slot_release(Slot21* slot) { touch_slot_stop(post_office(), slot); }

// @gow1 00141248
void touch_slot_init(Slot21* slot, Instance* instance) {
    slot->instance = instance;
    if (HeapArray* in = slot->inside.get()) {
        reinterpret_cast<void (*)(HeapArray*)>(in->vt->slot_04)(in);   // the deleting destructor
        slot->inside = nullptr;
    }
    slot->radius = 160.0f;
    slot->flags = kTouchRunning | kTouchLocal;
    slot->pos[2] = 0.0f;
    slot->mask = 0;
    slot->pos[0] = 0.0f;
    slot->pos[1] = 0.0f;
}

// @gow1 001412d8
Slot21* touch_slot_start(System21* s, Instance* instance) {
    for (Slot21& slot : s->slots) {
        if (slot.flags & kTouchRunning) continue;
        touch_slot_init(&slot, instance);
        s->slots_running = u16(u16(s->slots_running) + 1);
        return &slot;
    }
    return nullptr;
}

// @gow1 00141560
void touch_slot_frame(Slot21* slot) {
    const f32 x = slot->pos[0], y = slot->pos[1], z = slot->pos[2];
    Vec4 c;
    if (slot->flags & kTouchLocal) {
        // the position in the instance's frame (its matrix at +0x20, rows of 4)
        const Mat4& m = *reinterpret_cast<const Mat4*>(reinterpret_cast<const u8*>(slot->instance.get()) + 0x20);
        c.x = std::fmaf(z, m.m[8], std::fmaf(x, m.m[0], y * m.m[4])) + m.m[12];
        c.y = std::fmaf(z, m.m[9], std::fmaf(x, m.m[1], y * m.m[5])) + m.m[13];
        c.z = std::fmaf(z, m.m[10], std::fmaf(x, m.m[2], y * m.m[6])) + m.m[14];
        c.w = std::fmaf(z, m.m[11], std::fmaf(x, m.m[3], y * m.m[7])) + m.m[15];
    } else {
        c.x = x;
        c.y = y;
        c.z = z;
        c.w = 1.0f;
    }
    CollQuery& q = g_coll_query;
    q._00 = u32(slot->mask);
    q._10[5] = 0;
    q.flags = 2;
    q.report = touch_slot_report;   // (0x4e4b68)
    q._10[1] = addr_of(slot->instance.get());   // the slot's own instance is skipped
    q.mask = 0;
    q._10[0] = 0;
    q._10[2] = 0;
    q._10[3] = 0;
    q._10[4] = addr_of(slot);
    level_touch_spheres(g_00563984.get(), c, slot->radius);

    // the instances inside that were not seen this frame have left
    HeapArray* in = slot->inside.get();
    if (!in) return;
    u32 i = 0;
    for (;;) {
        const u32 n = in->count;
        if (i >= n) return;
        be<u32>* e = &words(in)[i];
        const u32 v = *e;
        if (v & 0x80000000u) {   // seen: cleared for the next frame
            ++i;
            *e = v & 0x7fffffffu;
            continue;
        }
        if (e == &words(in)[n - 1]) {
            in->count = n - 1;
        } else {
            std::memmove(e, e + 1, (n - 1 - i) * 4);   // @lib gow1 0031c5ec memmove
            in->count = u32(in->count) - 1;
        }
        if (!(slot->flags & kTouchLeave)) continue;
        // (the message carries the word now at this place, the next entry, or the dropped one when it was
        // the last: as on the PS3)
        post_touch(slot, *e);
        if (!(slot->flags & kTouchKeep)) {
            touch_slot_release(slot);
            return;
        }
    }
}

// @gow1 0014204c
s32 touch_slot_report() {
    auto* slot = ptr<Slot21>(u32(g_coll_query._10[4]));
    const u32 inst = addr_of(g_coll_hit.instance.get());
    const u32 wants = *reinterpret_cast<const be<u32>*>(ptr<u8>(inst) + 0xec);
    if (wants & ~u32(slot->mask)) return 0xb;
    if (!(slot->flags & (kTouchLeave | kTouchKeep))) {
        // a one-shot slot: the first instance is told and the slot stops
        post_touch(slot, inst);
        touch_slot_release(slot);
        return kCollStop;
    }
    if (!slot->inside) {
        auto* a = static_cast<HeapArray*>(mem::alloc(0x18));
        heap_array_init(a, &g_word_array_vt, 0);   // (base vtable 0x4d48a0 first)
        a->grow_by = 2;
        slot->inside = a;
    }
    HeapArray* in = slot->inside.get();
    be<u32>* d = words(in);
    for (u32 k = 0, n = in->count; k < n; ++k) {
        if ((u32(d[k]) & 0x7fffffffu) == inst) {
            d[k] = u32(d[k]) | 0x80000000u;   // still inside
            return kCollStop;
        }
    }
    // a new one
    if (!(slot->flags & kTouchLeave)) post_touch(slot, inst);
    heap_array_push(in, inst | 0x80000000u);
    return kCollStop;
}

// ---- the HFSM wrappers

// @gow1 0013ab00
Slot21* hfsm_touch_slot_start(Hfsm*, Instance* instance) { return touch_slot_start(post_office(), instance); }
// @gow1 0013ab30
void hfsm_timer_stop(Hfsm* h, s32 index) { timer_stop(post_office(), addr_of(h->obj.owner.get()), index); }
// @gow1 0013ab68
s32 hfsm_timer_start(Hfsm* h, s32 ms) { return timer_start(post_office(), addr_of(h->obj.owner.get()), ms); }
// @gow1 0013a614
void hfsm_handler_add(Hfsm* h, u8* owner) { handler_add(post_office(), addr_of(h->obj.owner.get()), owner); }

// ---- the word array class of the inside lists (destructors write each class's vtable on the way down)

namespace {

void word_array_destruct_body(HeapArray* a) {
    a->vt = &g_word_array_base_vt;
    if (a->data) mem::free_checked(a->data.get());
    a->vt = &g_word_array_root_vt;
}

// @gow1 003814b4
void word_array_root_dtor(HeapArray* a) { a->vt = &g_word_array_root_vt; }
// @gow1 00381484
void word_array_root_delete(HeapArray* a) {
    a->vt = &g_word_array_root_vt;
    mem::free_checked(a);
}
// @gow1 003816c0
void word_array_base_dtor(HeapArray* a) { word_array_destruct_body(a); }
// @gow1 00381658
void word_array_base_delete(HeapArray* a) {
    word_array_destruct_body(a);
    mem::free_checked(a);
}
// @gow1 0038174c
void word_array_dtor(HeapArray* a) {
    a->vt = &g_word_array_vt;
    word_array_destruct_body(a);
}
// @gow1 003814c0
void word_array_delete(HeapArray* a) {
    a->vt = &g_word_array_vt;
    word_array_destruct_body(a);
    mem::free_checked(a);
}

template <class F> void (*vslot(F* f))() { return reinterpret_cast<void (*)()>(f); }

// the grow and heap_array_grow_words / heap_array_grow_halves moved to
// src/engine/engine/heap_arrays.cpp (GOW2 shares them)

}  // namespace

const HeapArrayVt g_word_array_vt = {   // @gow1 004d4888
    vslot(word_array_dtor), vslot(word_array_delete), heap_array_grow_words,
};
const HeapArrayVt g_word_array_base_vt = {   // @gow1 004d48a0
    vslot(word_array_base_dtor), vslot(word_array_base_delete), nullptr,
};
const HeapArrayVt g_word_array_root_vt = {   // @gow1 004d48b0
    vslot(word_array_root_dtor), vslot(word_array_root_delete), nullptr,
};

}  // namespace gowc::engine
