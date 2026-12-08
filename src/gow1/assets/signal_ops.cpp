// SuperMedo God of War Collection PC - decompiled GOW1: the boost::signals slot map (copy, clear) and the
// shared bound signal event slots hold (see signal.h).
#include "gow1/assets/signal.h"

#include "gow1/mem/heap.h"

extern "C" {
}

namespace gowc::assets {

// @gow1 002c9c30 @gow2 0032d540 @gow1 002c9df8 @gow2 0032d708  named_slot_map(compare): a copy of the comparator (through a temporary,
// as boost::function's copy does), an empty map, then clear() (which adds the front and back groups)
void signal_copy_construct(Signal* dst, const SignalFunction* src) {
    SignalFunction tmp;
    tmp.manager = nullptr;
    if (const FunctionManagerVt* m = src->manager.get()) {
        tmp.manager = m;
        m->manage(src->functor, tmp.functor, 0);
    }
    dst->compare.manager = nullptr;
    if (const FunctionManagerVt* m = tmp.manager.get()) {
        dst->compare.manager = m;
        m->manage(tmp.functor, dst->compare.functor, 0);
        m->manage(tmp.functor, tmp.functor, 1);
        tmp.manager = nullptr;
    }
    auto* head = static_cast<GroupNode*>(mem::alloc_aligned(0x28, 4));
    head->left = nullptr;
    head->parent = nullptr;
    head->right = nullptr;
    head->color = 1;
    dst->head = head;
    head->isnil = 1;
    dst->size = 0;
    dst->head->parent = dst->head;
    dst->head->left = dst->head;
    dst->head->right = dst->head;
    dst->back = nullptr;
    signal_clear(dst);
}

// @gow1 002c96c4 @gow2 0032cfd4  named_slot_map::clear(): erase every group with its slots, then add the front (1) and
// back (2) groups; back = the last group
void signal_clear(Signal* s) {
    for (GroupNode* n = s->head->parent.get(); !n->isnil;) {
        group_map_erase_subtree(s, n->right.get());
        GroupNode* left = n->left.get();
        // ~list<connection_slot_pair>
        n->slots_size = 0;
        SlotNode* lh = n->slots_head.get();
        SlotNode* p = lh->next.get();
        lh->next = lh;
        lh->prev = lh;
        while (p != n->slots_head.get()) {
            SlotNode* next = p->next.get();
            if (AnyHolder* slot = p->slot.get()) slot->vt->destroy(slot);
            signal_connection_destruct(&p->conn);
            mem::free_checked(p);
            p = next;
        }
        mem::free_checked(n->slots_head.get());
        n->slots_head = nullptr;
        if (render::SharedCount* pn = n->key.group.pn.get()) render::shared_release(pn);
        mem::free_checked(n);
        n = left;
    }
    s->size = 0;
    s->head->parent = s->head;
    s->head->left = s->head;
    s->head->right = s->head;
    StoredGroup front;
    front.kind = 1;
    front.group.px = nullptr;
    front.group.pn = nullptr;
    group_map_subscript(s, &front);
    if (render::SharedCount* pn = front.group.pn.get()) render::shared_release(pn);
    StoredGroup back;
    back.kind = 2;
    back.group.px = nullptr;
    back.group.pn = nullptr;
    group_map_subscript(s, &back);
    if (render::SharedCount* pn = back.group.pn.get()) render::shared_release(pn);
    // back = --end(): from the sentinel that is its rightmost node
    s->back = s->head;
    s->back = s->back->right;
}

// @gow1 002ccba4 @gow2 003304b4 @gow1 002ccc90 @gow2 003305a0  ~shared_ptr
void signal_shared_ptr_release(render::SharedPtr<void>* p) {
    if (render::SharedCount* pn = p->pn.get()) render::shared_release(pn);
}

// @gow1 002cbe60 @gow2 0032f770 @gow1 002cc344 @gow2 0032fc54  signal_base_impl(compare, combiner) (two identical copies): no call in progress, the slot map, a clone of the
// tracked any; the two flag bits cleared
void bound_signal_construct(BoundSignal* b, const SignalFunction* compare, const Any* tracked) {
    b->call_depth = 0;
    signal_copy_construct(&b->signal, compare);
    AnyHolder* t = tracked->content.get();
    b->tracked = t ? t->vt->clone(t) : nullptr;
    b->flags = u32(b->flags) & 0x3fffffffu;
}

// @gow1 002cc03c @gow2 0032f94c  disconnect_all_slots(): nothing while already clearing; with no call in progress the
// slot map is cleared, else every slot is disconnected and the cleanup is left to the last call (bit 31)
void bound_signal_disconnect_all(BoundSignal* b) {
    if ((u32(b->flags) >> 30) & 1) return;
    if (s32(b->call_depth) == 0) {
        b->flags = u32(b->flags) | 0x40000000u;
        signal_clear(&b->signal);
    } else {
        b->flags = u32(b->flags) | 0xc0000000u;
        SlotIterator i, end;
        named_slot_map_begin(&i, &b->signal);
        for (;;) {
            named_slot_map_end(&end, &b->signal);
            if (slot_iterator_equal(&end, &i)) break;
            signal_connection_disconnect(&i.slot->conn);
            slot_iterator_increment(&i);
        }
    }
    b->flags = u32(b->flags) & ~0x40000000u;
}

// @gow1 002cc3dc @gow2 0032fcec  num_slots(): the connected slots (end() taken again on every step)
u32 bound_signal_num_slots(BoundSignal* b) {
    u32 n = 0;
    SlotIterator i, end;
    named_slot_map_begin(&i, &b->signal);
    for (;;) {
        named_slot_map_end(&end, &b->signal);
        if (slot_iterator_equal(&end, &i)) return n;
        auto* body = static_cast<const ConnectionBody*>(i.slot->conn.px.get());
        if (body && body->signal_disconnect) ++n;
        slot_iterator_increment(&i);
    }
}

// @gow1 002cc674 @gow2 0032ff84  empty(): no connected slot
bool bound_signal_empty(BoundSignal* b) {
    SlotIterator i, end;
    named_slot_map_begin(&i, &b->signal);
    for (;;) {
        named_slot_map_end(&end, &b->signal);
        if (slot_iterator_equal(&end, &i)) return true;
        auto* body = static_cast<const ConnectionBody*>(i.slot->conn.px.get());
        if (body && body->signal_disconnect) return false;
        slot_iterator_increment(&i);
    }
}

// @gow1 002cbe08 @gow2 0032f718
void bound_signal_remove_disconnected(BoundSignal* b) { named_slot_map_remove_disconnected(&b->signal); }
// @gow1 002cbe34 @gow2 0032f744
void bound_signal_disconnect_group(BoundSignal* b, const StoredGroup* name) {
    named_slot_map_disconnect_group(&b->signal, name);
}

// @gow1 002cbef8 @gow2 0032f808 @gow1 002cbff8 @gow2 0032f908  call_notification(impl): a counted copy, one more call in progress
void call_notification_construct(render::SharedPtr<BoundSignal>* self, const render::SharedPtr<BoundSignal>* impl) {
    render::SharedCount* pn = impl->pn.get();
    self->px = impl->px;
    self->pn = pn;
    if (pn) render::shared_add_ref(pn);
    self->px->call_depth = s32(self->px->call_depth) + 1;
}

// @gow1 002cc92c @gow2 0033023c @gow1 002cca68 @gow2 00330378  ~call_notification: when the last call ends and a disconnect was delayed
// (flags bit 31), the disconnected slots go now; then the reference is let go
void call_notification_destruct(render::SharedPtr<BoundSignal>* self) {
    BoundSignal* b = self->px.get();
    b->call_depth = s32(b->call_depth) - 1;
    if (s32(b->call_depth) == 0 && s32(u32(b->flags)) < 0) {
        bound_signal_remove_disconnected(b);
        self->px->flags = u32(self->px->flags) & 0x7fffffffu;
    }
    if (render::SharedCount* pn = self->pn.get()) render::shared_release(pn);
}

// @gow1 002cd1ac @gow2 00330abc @gow1 002cd280 @gow2 00330b90  ~signal_base_impl (two identical copies)
void bound_signal_destruct(BoundSignal* b) {
    b->flags = u32(b->flags) | 0x40000000u;   // clearing: disconnects no longer erase
    if (AnyHolder* t = b->tracked.get()) t->vt->destroy(t);
    group_map_destruct(&b->signal);
    if (const FunctionManagerVt* m = b->signal.compare.manager.get()) {
        m->manage(b->signal.compare.functor, b->signal.compare.functor, 1);
        b->signal.compare.manager = nullptr;
    }
}

// sp_counted_impl_p<BoundSignal> (library code, written natively but for dispose)
// @gow1 00426708 @gow2 00475640
static void bound_count_dtor(render::SharedCount* self) { self->vt = &render::g_shared_count_base_vt; }
// @gow1 00426714 @gow2 0047564c
static void bound_count_destroy_self(render::SharedCount* self) {
    self->vt = &render::g_shared_count_base_vt;
    mem::free_checked(self);
}
static void bound_count_destroy(render::SharedCount* self) {
    if (self) self->vt->destroy_self(self);
}
static void* bound_count_get_deleter(render::SharedCount*) { return nullptr; }
// @gow1 004269e0 @gow2 00475918  dispose: delete px
static void bound_count_dispose(render::SharedCount* self) {
    if (auto* b = static_cast<BoundSignal*>(static_cast<render::SharedCountPtr*>(self)->px.get())) {
        bound_signal_destruct(b);
        mem::free_checked(b);
    }
}
static const render::SharedCountVt g_bound_signal_count_vt = {   // @gow1 004d99f8 @gow2 00518698
    bound_count_dtor,           // 0x426708
    bound_count_destroy_self,   // 0x426714
    bound_count_dispose,
    bound_count_destroy,        // 0x3ae190
    bound_count_get_deleter,    // 0x426700
};

// @gow1 002cd354 @gow2 00330c64 @gow1 002cd52c @gow2 00330e3c  a new shared BoundSignal: a slot map with this comparator and a clone of
// the tracked object
void signal_make_bound_shared(render::SharedPtr<BoundSignal>* out, const SignalFunction* compare,
                              const Any* tracked) {
    out->px = nullptr;
    out->pn = nullptr;
    auto* b = static_cast<BoundSignal*>(mem::alloc(0x2c));
    b->call_depth = 0;
    signal_copy_construct(&b->signal, compare);
    AnyHolder* t = tracked->content.get();
    b->tracked = t ? t->vt->clone(t) : nullptr;
    b->flags = u32(b->flags) & 0x3fffffffu;
    auto* pn = static_cast<render::SharedCountPtr*>(mem::alloc(0x10));
    pn->vt = &render::g_shared_count_base_vt;
    pn->vt = &g_bound_signal_count_vt;
    pn->use_count = 1;
    pn->weak_count = 1;
    pn->px = b;
    render::SharedCount* old = out->pn.get();
    out->pn = pn;
    out->px = b;
    if (old) render::shared_release(old);
}

}  // namespace gowc::assets
