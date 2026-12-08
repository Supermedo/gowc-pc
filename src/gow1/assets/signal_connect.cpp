// SuperMedo God of War Collection PC - decompiled GOW1: connecting a slot to a boost::signals (v1) signal
// (see signal.h): signal0::connect 0x4064b8 -> signal_base_impl::connect_slot 0x2ccd7c ->
// named_slot_map::insert 0x2c9fc0, with the slot map's group comparator (a boost::function2 taking the
// stored_groups by value, 0x422568) and its std::map _Insert 0x422cc0.
//
// stored_group {kind, shared_ptr<void> group}: kind 0 is an ungrouped slot (empty name), 1 the front group,
// 2 the back group, else a named group. Every by-value pass copies it (a counted reference) and drops the
// copy after the call, as the PS3 code does.
#include "gow1/assets/signal.h"

#include "gow1/assets/std_error.h"
#include "gow1/mem/heap.h"
#include "sdk/ps3std/tree.h"

namespace gowc::assets {

namespace {

// ---- boost::bad_function_call (a runtime_error)

void bad_function_call_destruct(StdError* self);
void bad_function_call_delete(StdError* self);
#define GOWC_BFC_VT(dtor, del)                                                                         \
    {reinterpret_cast<void (*)(ps3std::exception*)>(dtor), reinterpret_cast<void (*)(ps3std::exception*)>(del), \
     reinterpret_cast<const char* (*)(const ps3std::exception*)>(std_error_what),                       \
     reinterpret_cast<void (*)(const ps3std::exception*)>(std_error_doraise)}
const ps3std::ExceptionVt g_bad_function_call_vt =
    GOWC_BFC_VT(bad_function_call_destruct, bad_function_call_delete);   // @gow1 004d8680 @gow2 00518588
#undef GOWC_BFC_VT

// @gow1 00406bf8 @gow2 004688e0
void bad_function_call_destruct(StdError* self) {
    self->base.vt = &g_bad_function_call_vt;
    runtime_error_destruct(self);
}

// @gow1 00406ddc @gow2 00468994
void bad_function_call_delete(StdError* self) {
    bad_function_call_destruct(self);
    mem::free_checked(self);
}

// boost::throw_exception(bad_function_call()) as the function call operators inline it
void throw_bad_function_call() {
    ps3std::string msg("call to empty boost::function");
    alignas(StdError) u8 storage[sizeof(StdError)];
    auto* e = reinterpret_cast<StdError*>(storage);
    std_error_construct(e, &g_runtime_error_vt, msg);
    e->base.vt = &g_bad_function_call_vt;
    render::boost_throw_exception(e);
    bad_function_call_destruct(e);
}

// ---- stored_group copies (the copy constructor and destructor are inlined everywhere)

void group_copy(StoredGroup* d, const StoredGroup* s) {
    d->kind = s->kind;
    d->group.px = s->group.px;
    d->group.pn = s->group.pn;
    if (render::SharedCount* pn = d->group.pn.get()) render::shared_add_ref(pn);
}
void group_drop(StoredGroup* g) {
    if (render::SharedCount* pn = g->group.pn.get()) render::shared_release(pn);
}

// the map's comparator called with copies of a and b (what passing them by value does)
bool group_less(const Signal* s, const StoredGroup* a, const StoredGroup* b) {
    StoredGroup ta, tb;
    group_copy(&ta, a);
    group_copy(&tb, b);
    const bool r = group_compare(s, &ta, &tb) != 0;
    group_drop(&tb);
    group_drop(&ta);
    return r;
}

// ---- std::list<connection_slot_pair> (0x18-byte nodes: next, prev, the connection, the slot's any)

struct SlotList {
    u8 alloc[4];            // 0x00
    bep<SlotNode> head;     // 0x04
    be<u32> size;           // 0x08
};
GOWC_SIZE(SlotList, 0x0c);

AnyHolder* any_clone(const AnyHolder* h) { return h ? h->vt->clone(h) : nullptr; }

// list(): the sentinel linked to itself
void slot_list_construct(SlotList* l) {
    auto* h = static_cast<SlotNode*>(mem::alloc_aligned(0x18, 4));
    h->next = h;
    h->prev = h;
    l->head = h;
    l->size = 0;
}

// _Insert(where, pair(conn, slot)): a node before `where` holding copies
void slot_list_insert(SlotList* l, SlotNode* where, const SharedHandle* conn, const AnyHolder* slot) {
    auto* n = static_cast<SlotNode*>(mem::alloc_aligned(0x18, 4));
    n->next = where;
    n->prev = where->prev;
    shared_handle_copy(&n->conn, conn);
    n->slot = any_clone(slot);
    if (u32(l->size) == 0x0fffffffu) throw_logic_error("list<T> too long");
    where->prev = n;
    l->size = u32(l->size) + 1;
    n->prev->next = n;
}

// list(const list&): a new sentinel, then each element inserted before begin() as it was
void slot_list_copy(SlotList* d, const SlotList* s) {
    slot_list_construct(d);
    SlotNode* where = d->head->next.get();
    for (SlotNode* p = s->head->next.get(); p != s->head.get(); p = p->next.get())
        slot_list_insert(d, where, &p->conn, p->slot.get());
}

// ~list: clear() (each slot's any, then its connection), then the sentinel
void slot_list_destruct(SlotList* l) {
    SlotNode* h = l->head.get();
    SlotNode* p = h->next.get();
    h->next = h;
    h->prev = h;
    l->size = 0;
    while (p != h) {
        SlotNode* next = p->next.get();
        if (AnyHolder* a = p->slot.get()) a->vt->destroy(a);
        signal_connection_destruct(&p->conn);
        mem::free_checked(p);
        p = next;
    }
    mem::free_checked(h);
    l->head = nullptr;
}

// ---- the group map: std::map<stored_group, list<connection_slot_pair>, function2<...>> at Signal+0x10
// (+0x10 the allocator byte, +0x14 head, +0x18 size), 0x28-byte nodes (GroupNode)

struct GroupValue {
    StoredGroup key;   // 0x00
    SlotList slots;    // 0x0c
    GroupValue() = default;
    GroupValue(const GroupValue& o) {
        group_copy(&key, &o.key);
        slot_list_copy(&slots, &o.slots);
    }
    GroupValue& operator=(const GroupValue&) = delete;
    ~GroupValue() {
        slot_list_destruct(&slots);
        render::shared_count_destruct(&key.group.pn);
    }
};
GOWC_SIZE(GroupValue, 0x18);
struct GroupKeyOf {
    const StoredGroup& operator()(const GroupValue& v) const { return v.key; }
};
using GroupTree = ps3std::Tree<GroupValue, GroupKeyOf>;
static_assert(sizeof(GroupTree::Node) == sizeof(GroupNode));

GroupTree* groups_of(Signal* s) { return reinterpret_cast<GroupTree*>(reinterpret_cast<u8*>(s) + 0x10); }
GroupNode* raw(GroupTree::Node* n) { return reinterpret_cast<GroupNode*>(n); }
GroupTree::Node* node(GroupNode* n) { return reinterpret_cast<GroupTree::Node*>(n); }

// @gow1 00422cc0 @gow2 00471bf8  _Insert(addleft, where, value): a node holding a deep copy of the value, linked and
// rebalanced ("map/set<T> too long" past max_size - 1)
GroupNode* group_map_insert_at(Signal* s, bool addleft, GroupNode* where, const GroupValue* v) {
    return raw(groups_of(s)->insert_at(addleft, node(where), *v));
}

// insert(value) for unique keys (inlined in 0x2c9fc0): the node of the group
GroupNode* group_map_insert(Signal* s, const GroupValue* v) {
    GroupNode* h = s->head.get();
    GroupNode* where = h;
    bool addleft = true;
    for (GroupNode* n = h->parent.get(); !n->isnil;) {
        where = n;
        addleft = group_less(s, &v->key, &n->key);
        n = addleft ? n->left.get() : n->right.get();
    }
    GroupNode* prev = where;
    if (addleft) {
        if (where == h->left.get()) return group_map_insert_at(s, true, where, v);
        prev = raw(groups_of(s)->prev_node(node(where)));
    }
    if (group_less(s, &prev->key, &v->key)) return group_map_insert_at(s, addleft, where, v);
    return prev;
}

// @gow1 00423918 @gow2 00472850  insert(hint, value) for unique keys: at the hint when the value goes right before it
// (begin, end or between the hint's predecessor and the hint), else the usual insert
GroupNode* group_map_insert_hint(Signal* s, GroupNode* where, const GroupValue* v) {
    GroupNode* h = s->head.get();
    if (u32(s->size) == 0) return group_map_insert_at(s, true, h, v);   // into the empty tree
    if (where == h->left.get()) {
        if (group_less(s, &v->key, &where->key)) return group_map_insert_at(s, true, where, v);
    } else if (where == h) {
        GroupNode* rmost = h->right.get();
        if (group_less(s, &rmost->key, &v->key)) return group_map_insert_at(s, false, rmost, v);
    } else {
        GroupNode* next = raw(groups_of(s)->prev_node(node(where)));
        if (group_less(s, &next->key, &v->key) && group_less(s, &v->key, &where->key)) {
            if (next->right->isnil) return group_map_insert_at(s, false, next, v);
            return group_map_insert_at(s, true, where, v);
        }
    }
    return group_map_insert(s, v);
}

// ---- the slot function as a boost::any (any::holder<function0<void>>, 0x14 bytes)

struct FunctionHolder : AnyHolder {
    bep<const FunctionManagerVt> manager;   // 0x04
    u8 functor[0x0c];                       // 0x08
};
GOWC_SIZE(FunctionHolder, 0x14);

void function_holder_dtor(AnyHolder* h);
void function_holder_destroy(AnyHolder* h);
AnyHolder* function_holder_clone(const AnyHolder* h);
const AnyHolderVt g_function_holder_vt = {function_holder_dtor, function_holder_destroy,
                                          function_holder_clone};   // @gow1 004d86e8 @gow2 005185d8

// ~function0 (the manager destroys the functor), then ~placeholder. (~placeholder stores the placeholder
// table 0x4d86d0, which sound/event_queue.cpp defines file-local; that store into the dying object is left
// out until the table can be named here.)
void function_holder_release(FunctionHolder* f) {
    f->vt = &g_function_holder_vt;
    if (const FunctionManagerVt* m = f->manager.get()) {
        if (m->manage) m->manage(f->functor, f->functor, 1);
        f->manager = nullptr;
    }
}

// @gow1 004068b0 @gow2 0046859c
void function_holder_dtor(AnyHolder* h) { function_holder_release(static_cast<FunctionHolder*>(h)); }

// @gow1 00406804 @gow2 004684f0
void function_holder_destroy(AnyHolder* h) {
    function_holder_release(static_cast<FunctionHolder*>(h));
    mem::free_checked(h);
}

// a holder of a copy of the function (manager op 0 clones the functor)
FunctionHolder* function_holder_new(const FunctionManagerVt* manager, const u8* functor) {
    auto* f = static_cast<FunctionHolder*>(mem::alloc(0x14));
    f->vt = &g_function_holder_vt;
    f->manager = nullptr;
    if (manager) {
        f->manager = manager;
        manager->manage(functor, f->functor, 0);
    }
    return f;
}

// @gow1 0040641c @gow2 00468108
AnyHolder* function_holder_clone(const AnyHolder* h) {
    auto* f = static_cast<const FunctionHolder*>(h);
    return function_holder_new(f->manager.get(), f->functor);
}

}  // namespace

// @gow1 00421498 @gow2 004703d0  the group map's _Erase(subtree): right subtrees recursively, left ones in the loop; each
// node's slot list (every slot's any, then its connection) and group reference let go, the node freed
void group_map_erase_subtree(Signal* s, GroupNode* n) { groups_of(s)->erase_subtree(node(n)); }

// @gow1 00426748 @gow2 00475680  the group map's destructor: every group erased (as erase(begin(), end())), the sentinel
// freed
void group_map_destruct(Signal* s) { groups_of(s)->destruct(); }

// @gow1 00424d90 @gow2 00473cc8  operator[](key): the group's slot list, the group added with an empty list when missing
// (the empty list temporary lives until the end of the full expression, after the pair)
void* group_map_subscript(Signal* s, const StoredGroup* key) {
    GroupNode* h = s->head.get();
    GroupNode* where = h;
    for (GroupNode* n = h->parent.get(); !n->isnil;) {   // lower_bound
        if (!group_less(s, &n->key, key)) {
            where = n;
            n = n->left.get();
        } else {
            n = n->right.get();
        }
    }
    if (where == h || group_less(s, key, &where->key)) {
        SlotList empty;
        slot_list_construct(&empty);
        alignas(GroupValue) u8 storage[sizeof(GroupValue)];
        auto* v = reinterpret_cast<GroupValue*>(storage);
        group_copy(&v->key, key);
        slot_list_copy(&v->slots, &empty);
        where = group_map_insert_hint(s, where, v);
        v->~GroupValue();
        slot_list_destruct(&empty);
    }
    return &where->slots_alloc;
}

// @gow1 00425928 @gow2 00474860  the group map's erase(where): an end iterator is "invalid map/set<T> iterator" (fatal);
// the node unlinked, its slots and group let go; returns the next group
GroupNode* group_map_erase(Signal* s, GroupNode* where) {
    if (where->isnil) ps3std::throw_out_of_range("invalid map/set<T> iterator");
    return raw(groups_of(s)->erase(node(where)));
}

namespace {

// groups.find(name) (inlined): lower_bound, then the end when name < the key found
GroupNode* group_map_find(Signal* s, const StoredGroup* name) {
    GroupNode* h = s->head.get();
    GroupNode* where = h;
    for (GroupNode* n = h->parent.get(); !n->isnil;) {
        if (!group_less(s, &n->key, name)) {
            where = n;
            n = n->left.get();
        } else {
            n = n->right.get();
        }
    }
    if (where != h && group_less(s, name, &where->key)) where = h;
    return where;
}

// connection::connected(): a body whose signal_disconnect is still set
bool slot_connected(const SlotNode* n) {
    auto* body = static_cast<const ConnectionBody*>(n->conn.px.get());
    return body && body->signal_disconnect;
}

// list::erase(where) (inlined): nothing for the end
void slot_list_erase(GroupNode* g, SlotNode* n) {
    if (g->slots_head.get() == n) return;
    SlotNode* prev = n->prev.get();
    prev->next = n->next;
    n->next->prev = prev;
    if (AnyHolder* a = n->slot.get()) a->vt->destroy(a);
    signal_connection_destruct(&n->conn);
    mem::free_checked(n);
    g->slots_size = u32(g->slots_size) - 1;
}

}  // namespace

// @gow1 002cb5c0 @gow2 0032eed0  named_slot_map::remove_disconnected_slots(): the disconnected slots of every group
// erased, then each group left empty erased too (but the front and the back group)
void named_slot_map_remove_disconnected(Signal* s) {
    GroupNode* h = s->head.get();
    for (GroupNode* g = h->left.get(); g != h;) {
        for (SlotNode* n = g->slots_head->next.get(); n != g->slots_head.get();) {
            SlotNode* next = n->next.get();
            if (!slot_connected(n)) slot_list_erase(g, n);
            n = next;
        }
        if (u32(g->slots_size) == 0 && g != h->left.get() && g != s->back.get()) {
            GroupNode* next = raw(GroupTree::next(node(g)));
            group_map_erase(s, g);
            g = next;
        } else {
            g = raw(GroupTree::next(node(g)));
        }
    }
}

// @gow1 002cb8b8 @gow2 0032f1c8  named_slot_map::disconnect(name): every slot of the group disconnected (the list is walked
// with the next slot taken first), then the group erased
void named_slot_map_disconnect_group(Signal* s, const StoredGroup* name) {
    GroupNode* g = group_map_find(s, name);
    if (g == s->head.get()) return;
    for (SlotNode* n = g->slots_head->next.get(); n != g->slots_head.get();) {
        SlotNode* next = n->next.get();
        signal_connection_disconnect(&n->conn);
        n = next;
    }
    group_map_erase(s, g);
}

// ---- named_slot_map_iterator (inlined everywhere but begin / end / the find_if below)

namespace {

// init_next_group(): the first group from here that has slots; its first slot
void it_init_next_group(SlotIterator* it) {
    while (it->group.get() != it->last_group.get() && u32(it->group->slots_size) == 0)
        it->group = raw(GroupTree::next(node(it->group.get())));
    if (it->group.get() != it->last_group.get()) {
        it->slot_assigned = 1;
        it->slot = it->group->slots_head->next;
    }
}

}  // namespace

// ++it: the next slot, or the first slot of the next group with slots
void slot_iterator_increment(SlotIterator* it) {
    it->slot = it->slot->next;
    if (it->slot.get() == it->group->slots_head.get()) {
        it->group = raw(GroupTree::next(node(it->group.get())));
        it_init_next_group(it);
    }
}

// it == other: same group and (at the end, or the same slot)
bool slot_iterator_equal(const SlotIterator* a, const SlotIterator* b) {
    return a->group.get() == b->group.get() &&
           (a->group.get() == a->last_group.get() || a->slot.get() == b->slot.get());
}

// @gow1 002c94c8 @gow2 0032cdd8  named_slot_map::begin()
SlotIterator* named_slot_map_begin(SlotIterator* it, Signal* s) {
    GroupNode* h = s->head.get();
    it->slot_assigned = 0;
    it->slot = nullptr;
    it->last_group = h;
    it->group = h->left;
    it_init_next_group(it);
    return it;
}

// @gow1 002c93b8 @gow2 0032ccc8  named_slot_map::end()
SlotIterator* named_slot_map_end(SlotIterator* it, Signal* s) {
    GroupNode* h = s->head.get();
    it->slot_assigned = 0;
    it->group = h;
    it->last_group = h;
    it->slot = nullptr;
    it_init_next_group(it);
    return it;
}

// @gow1 00406978 @gow2 00468660  std::find_if(first, last, is_callable()): the first slot whose connection is connected
// and not blocked (first is advanced in place; the result is a copy, its slot only when assigned)
SlotIterator* slot_find_callable(SlotIterator* out, SlotIterator* first, const SlotIterator* last) {
    for (;;) {
        if (slot_iterator_equal(first, last)) break;
        auto* body = static_cast<const ConnectionBody*>(first->slot->conn.px.get());
        if (body && body->signal_disconnect && !body->blocked) break;
        slot_iterator_increment(first);
    }
    out->group = first->group;
    out->last_group = first->last_group;
    out->slot = nullptr;
    out->slot_assigned = first->slot_assigned;
    if (first->slot_assigned) out->slot = first->slot;
    return out;
}

// @gow1 00406e68 @gow2 00468a20  signal1<bool, T1, last_value<bool>>::operator()(a1): a call notification on the signal's
// impl, then last_value over the slot call iterators: the first callable slot is called without checking
// for the end (boost::signals v1 last_value: with no callable slot the PS3 reads past the end iterator's
// slot), then every further callable slot; the result is the last slot's. Each call goes through the slot's
// function1 (an empty one "throws" bad_function_call, then calls through the empty table as on the PS3).
// Callability is checked again before every step (is_callable: connected and not blocked).
bool signal1_call_bool(const render::SharedPtr<BoundSignal>* signal, u32 a1) {
    render::SharedPtr<BoundSignal> notification;
    call_notification_construct(&notification, signal);
    // the slot call: call_bound_slot -> (function1<bool, T1>&) any_cast(slot.second) (a1)
    auto call = [&](const SlotIterator& it) -> bool {
        auto* f = static_cast<FunctionHolder*>(it.slot->slot.get());
        if (!f->manager) throw_bad_function_call();
        using Invoke = u8 (*)(void* functor, u32 a1);
        struct Table {
            FunctionManagerVt base;
            Invoke invoke;   // 0x04
        };
        const auto* table = reinterpret_cast<const Table*>(f->manager.get());
        return table->invoke(f->functor, a1) != 0;
    };
    SlotIterator first, last, begin;
    named_slot_map_begin(&begin, &notification.px->signal);
    named_slot_map_end(&last, &signal->px->signal);
    slot_find_callable(&first, &begin, &last);
    // T value = *first++
    bool value = call(first);
    slot_iterator_increment(&first);
    // while (first != last) value = *first++ (equal() runs find_if on both sides first)
    for (;;) {
        SlotIterator cur;
        slot_find_callable(&cur, &first, &last);
        first = cur;
        if (slot_iterator_equal(&first, &last)) break;
        value = call(first);
        slot_iterator_increment(&first);
    }
    call_notification_destruct(&notification);
    return value;
}

// @gow1 002c95e0 @gow2 0032cef0  named_slot_map::erase(it): the slot's connection disconnected, then the slot taken out of
// its group's list (list::erase: nothing for the list's end)
void named_slot_map_erase(Signal*, SlotIterator* it) {
    SlotNode* n = it->slot.get();
    signal_connection_disconnect(&n->conn);
    slot_list_erase(it->group.get(), n);
}

// @gow1 002c8be8 @gow2 0032c4f8 @gow1 002c8d0c @gow2 0032c61c  ~scoped_connection: disconnect unless released, then ~connection (a controlling
// connection disconnects again: a no-op once disconnected), then the body is let go
void scoped_connection_destruct(SharedHandle* c) {
    if (!c->flag1) signal_connection_disconnect(c);
    if (c->flag0) signal_connection_disconnect(c);
    if (render::SharedCount* pn = c->pn.get()) render::shared_release(pn);
}

// @gow1 00422568 @gow2 004714a0  function2<bool, stored_group, stored_group>::operator(): an empty function "throws"
// bad_function_call (this build's throw_exception returns, and the call below then goes through the empty
// table as on the PS3); the invoker gets copies of both groups
u8 group_compare(const Signal* s, const StoredGroup* a, const StoredGroup* b) {
    if (!s->compare.manager) throw_bad_function_call();
    using Invoke = u8 (*)(const void* functor, const StoredGroup* a, const StoredGroup* b);
    struct Table {
        FunctionManagerVt base;
        Invoke invoke;   // 0x04
    };
    const auto* table = reinterpret_cast<const Table*>(s->compare.manager.get());
    StoredGroup ta, tb;
    group_copy(&ta, a);
    group_copy(&tb, b);
    const u8 r = table->invoke(s->compare.functor, &ta, &tb);
    group_drop(&tb);
    group_drop(&ta);
    return r;
}

// @gow1 002c9fc0 @gow2 0032d8d0  named_slot_map::insert(name, con, slot, at): the group (the back or the first group for an
// ungrouped slot; else the named group, added with an empty list when missing), then a copy of (con, slot)
// pushed at its back (at 0) or front (at 1). Any other `at` returns the iterator with no slot (and, for an
// ungrouped slot, no group: the library leaves it unset, this code has 0).
SlotIterator* named_slot_map_insert(SlotIterator* it, Signal* s, const StoredGroup* name, const SharedHandle* con,
                                    const Any* slot, s32 at) {
    GroupNode* h = s->head.get();
    GroupNode* group = nullptr;
    if (name->kind == 0) {
        if (at == 0) group = s->back.get();
        else if (at == 1) group = h->left.get();
    } else {
        // groups.find(name): lower_bound, then not found when name < the key found
        GroupNode* where = h;
        for (GroupNode* n = h->parent.get(); !n->isnil;) {
            if (!group_less(s, &n->key, name)) {
                where = n;
                n = n->left.get();
            } else {
                n = n->right.get();
            }
        }
        if (where != h && group_less(s, name, &where->key)) where = h;
        group = where;
        if (group == h) {
            // groups.insert(value_type(name, group_list())): the empty list goes with the full expression
            // that builds the pair, the pair after the insert
            SlotList empty;
            slot_list_construct(&empty);
            alignas(GroupValue) u8 storage[sizeof(GroupValue)];
            auto* v = reinterpret_cast<GroupValue*>(storage);
            group_copy(&v->key, name);
            slot_list_copy(&v->slots, &empty);
            slot_list_destruct(&empty);
            group = group_map_insert(s, v);
            v->~GroupValue();
        }
    }
    it->group = group;
    it->last_group = h;
    it->slot = nullptr;
    it->slot_assigned = 0;

    if (at != 0 && at != 1) return it;
    // the pair (con, slot) as a temporary, copied again into the new node
    SharedHandle tmp_conn;
    shared_handle_copy(&tmp_conn, con);
    AnyHolder* tmp_slot = any_clone(slot->content.get());
    auto* slots = reinterpret_cast<SlotList*>(&group->slots_alloc);
    SlotNode* lh = slots->head.get();
    if (at == 0) {
        slot_list_insert(slots, lh, &tmp_conn, tmp_slot);   // push_back
    } else {
        slot_list_insert(slots, lh->next.get(), &tmp_conn, tmp_slot);   // push_front
    }
    if (tmp_slot) tmp_slot->vt->destroy(tmp_slot);
    signal_connection_destruct(&tmp_conn);
    it->slot_assigned = 1;
    it->slot = at == 0 ? lh->prev.get() : lh->next.get();   // --end() / begin()
    return it;
}

// @gow1 002cbf3c @gow2 0032f84c  signal_base_impl::slot_disconnected(signal, saved iterator): unless the signal is being
// cleared, the slot is erased now, or marked for later while a call is in progress; the iterator is freed
void slot_disconnected(void* signal, void* data) {
    auto* self = static_cast<BoundSignal*>(signal);
    if (!((u32(self->flags) >> 30) & 1)) {
        if (s32(self->call_depth) > 0) {
            self->flags = u32(self->flags) | 0x80000000u;
        } else {
            SlotIterator copy = *static_cast<SlotIterator*>(data);
            named_slot_map_erase(&self->signal, &copy);
        }
    }
    mem::free_checked(data);
}

// @gow1 002ccd7c @gow2 0033068c  signal_base_impl::connect_slot(slot, name, data, at): the slot's watch connection made
// non-controlling and held by a scoped connection, the slot inserted, a heap copy of its iterator given to
// the connection (with this signal and slot_disconnected), the list's copy made controlling; returns the
// released scoped connection
SharedHandle* signal_connect_slot(SharedHandle* out, BoundSignal* impl, const Any* slot, const StoredGroup* name,
                                  const render::SharedPtr<SlotData>* data, s32 at) {
    SharedHandle* watch = &data->px->watch;
    watch->flag0 = 0;
    SharedHandle safe;
    shared_handle_copy_clear_flag1(&safe, watch);
    auto* saved = static_cast<SlotIterator*>(mem::alloc(0x10));
    saved->slot_assigned = 0;
    saved->group = nullptr;
    saved->last_group = nullptr;
    saved->slot = nullptr;
    SlotIterator pos;
    named_slot_map_insert(&pos, &impl->signal, name, &data->px->watch, slot, at);
    saved->group = pos.group;
    saved->last_group = pos.last_group;
    saved->slot_assigned = pos.slot_assigned;
    if (pos.slot_assigned) saved->slot = pos.slot;
    // three get_connection() temporaries: the body kept counted around each store
    auto store = [&](auto set) {
        SharedHandle* w = &data->px->watch;
        auto* body = static_cast<ConnectionBody*>(w->px.get());
        render::SharedCount* pn = w->pn.get();
        if (pn) render::shared_add_ref(pn);
        set(body);
        if (pn) render::shared_release(pn);
    };
    store([&](ConnectionBody* b) { b->signal = impl; });
    store([&](ConnectionBody* b) { b->signal_data = saved; });
    store([&](ConnectionBody* b) { b->signal_disconnect = slot_disconnected; });
    pos.slot->conn.flag0 = 1;
    shared_handle_copy_set_flag1(out, &safe);
    mem::free_checked(nullptr);   // the released auto_ptr<iterator>
    scoped_connection_destruct(&safe);
    return out;
}

// @gow1 004064b8 @gow2 004681a4  signal0<void>::connect(slot, at): an inactive slot (no watch connection, or one already
// disconnected) gives an empty connection; else connect_slot with the slot function as an any, an empty
// group name and a counted copy of the slot's data
SharedHandle* signal_connect(SharedHandle* out, const render::SharedPtr<BoundSignal>* signal, const Slot* slot,
                             s32 at) {
    auto* body = static_cast<ConnectionBody*>(slot->data.px->watch.px.get());
    if (!body || !body->signal_disconnect) {
        out->flag0 = 0;
        out->pn = nullptr;
        out->px = nullptr;
        return out;
    }
    BoundSignal* impl = signal->px.get();
    Any fn;
    fn.content = function_holder_new(slot->manager.get(), slot->functor);
    StoredGroup name;
    name.kind = 0;
    name.group.px = nullptr;
    name.group.pn = nullptr;
    render::SharedPtr<SlotData> data;
    data.px = slot->data.px;
    data.pn = slot->data.pn;
    if (render::SharedCount* pn = data.pn.get()) render::shared_add_ref(pn);
    signal_connect_slot(out, impl, &fn, &name, &data, at);
    if (render::SharedCount* pn = data.pn.get()) render::shared_release(pn);
    if (render::SharedCount* pn = name.group.pn.get()) render::shared_release(pn);
    if (AnyHolder* h = fn.content.get()) h->vt->destroy(h);
    return out;
}

}  // namespace gowc::assets
