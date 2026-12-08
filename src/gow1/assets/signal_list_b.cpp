// SuperMedo God of War Collection PC - decompiled GOW1: the rest of the two explicitly instantiated
// std::list classes of the boost::signals code: list<bound_object> (0x41e098-0x421498)
// and list<connection> (0x426ad8-0x42a000). Both have 0x14-byte nodes {next, prev, 12-byte value}; the
// constructors, destructors, reverse and _Insert_n are in signal_slot.cpp.
//
// The PS3 build emits every member of both classes (Dinkumware <list>: iterators, front/back, push/pop,
// insert/erase, assign, resize, splice, remove, unique, merge, sort, swap). Nothing in the game calls them;
// they are written once here as templates over the element kind and tagged per copy.
//
// Element kinds: a bound_object {trackable, its list iterator, the disconnect callback} is a plain 12-byte
// value; operator== compares the first two words and operator< the trackable pointer (unsigned). A
// connection is a SharedHandle: copied / released through its count, compared by px.
#include "gow1/assets/signal.h"

#include <cstring>

#include "gow1/mem/heap.h"

namespace gowc::assets {

// signal_slot.cpp
void connection_list_incsize(ConnectionList* list, u32 n);   // 0x4277a0
void bound_list_incsize(ConnectionList* list, u32 n);        // 0x41ed48

// a reverse_iterator of these lists: 8 bytes, the wrapped iterator (the node) at +4
struct ListRevIt {
    be<u32> _base;                  // 0x00
    bep<ConnectionNode> current;    // 0x04
};
GOWC_SIZE(ListRevIt, 0x08);


namespace {

BoundValue* bound_of(ConnectionNode* n) { return reinterpret_cast<BoundValue*>(reinterpret_cast<u8*>(n) + 8); }

struct BoundKind {
    using Value = BoundValue;
    static void incsize(ConnectionList* l, u32 n) { bound_list_incsize(l, n); }
    static void construct(ConnectionNode* n, const Value* v) { std::memcpy(bound_of(n), v, sizeof(Value)); }
    static void destroy(ConnectionNode*) {}
    static bool equal(ConnectionNode* n, const Value* v) {
        return u32(bound_of(n)->obj) == u32(v->obj) && u32(bound_of(n)->data) == u32(v->data);
    }
    static bool equal_nodes(ConnectionNode* a, ConnectionNode* b) { return equal(a, bound_of(b)); }
    static bool less(ConnectionNode* a, ConnectionNode* b) { return u32(bound_of(a)->obj) < u32(bound_of(b)->obj); }
};

struct ConnKind {
    using Value = SharedHandle;
    static void incsize(ConnectionList* l, u32 n) { connection_list_incsize(l, n); }
    static void construct(ConnectionNode* n, const Value* v) { shared_handle_copy(&n->conn, v); }
    static void destroy(ConnectionNode* n) { signal_connection_destruct(&n->conn); }
    static bool equal(ConnectionNode* n, const Value* v) { return shared_handle_px_equal(&n->conn, v) != 0; }
    static bool equal_nodes(ConnectionNode* a, ConnectionNode* b) { return equal(a, &b->conn); }
    static bool less(ConnectionNode* a, ConnectionNode* b) { return shared_handle_px_less(&a->conn, &b->conn) != 0; }
};

ConnectionNode* new_node() { return static_cast<ConnectionNode*>(mem::alloc_aligned(0x14, 4)); }

// a new node holding a copy of v, linked before `where`
template <class K>
ConnectionNode* insert(ConnectionList* list, ConnectionNode* where, const typename K::Value* v) {
    ConnectionNode* prev = where->prev.get();
    ConnectionNode* node = new_node();
    node->next = where;
    node->prev = prev;
    K::construct(node, v);
    K::incsize(list, 1);
    where->prev = node;
    node->prev->next = node;
    return node;
}

// erase(where): unlinked and freed unless it is the sentinel; the next node
template <class K>
ConnectionNode* erase(ConnectionList* list, ConnectionNode* where) {
    ConnectionNode* next = where->next.get();
    if (list->head.get() != where) {
        ConnectionNode* prev = where->prev.get();
        prev->next = next;
        where->next->prev = prev;
        K::destroy(where);
        mem::free_checked(where);
        list->size = u32(list->size) - 1;
    }
    return next;
}

// clear(): the sentinel relinked to itself first, then every node freed
template <class K>
void clear(ConnectionList* list) {
    ConnectionNode* head = list->head.get();
    list->size = 0;
    ConnectionNode* n = head->next.get();
    head->prev = head;
    head->next = head;
    while (list->head.get() != n) {
        ConnectionNode* next = n->next.get();
        K::destroy(n);
        mem::free_checked(n);
        n = next;
    }
}

// _Splice(where, right, first, last, count): [first, last) of `right` moved before `where` (the PS3 store
// order: the three prevs read first, last->prev taken again after where->prev is set)
template <class K>
void splice_nodes(ConnectionList* list, ConnectionNode* where, ConnectionList* right, ConnectionNode* first,
                  ConnectionNode* last, u32 count) {
    if (list != right) {
        K::incsize(list, count);
        right->size = u32(right->size) - count;
    }
    ConnectionNode* last_prev = last->prev.get();
    ConnectionNode* where_prev = where->prev.get();
    ConnectionNode* first_prev = first->prev.get();
    where->prev = last_prev;
    last->prev = first->prev;
    first_prev->next = last;
    last_prev->next = where;
    where_prev->next = first;
    first->prev = where_prev;
}

// splice(where, right, first): one node; nothing when it is already in place
template <class K>
void splice_one(ConnectionList* list, ConnectionNode* where, ConnectionList* right, ConnectionNode* first) {
    if (right->head.get() == first) return;
    ConnectionNode* last = first->next.get();
    if (right == list && (first == where || last == where)) return;
    splice_nodes<K>(list, where, right, first, last, 1);
}

// splice(where, right): all of another list
template <class K>
void splice_all(ConnectionList* list, ConnectionNode* where, ConnectionList* right) {
    if (list == right) return;
    u32 count = right->size;
    if (count == 0) return;
    splice_nodes<K>(list, where, right, right->head->next.get(), right->head.get(), count);
}

// splice(where, right, first, last): the count is right's size when the range is all of it, else counted
template <class K>
void splice_range(ConnectionList* list, ConnectionNode* where, ConnectionList* right, ConnectionNode* first,
                  ConnectionNode* last) {
    if (first == last) return;
    u32 count = 0;
    if (list == right) {
        if (last == where) return;
    } else if (right->head->next.get() == first && right->head.get() == last) {
        count = right->size;
    } else {
        ConnectionNode* n = first;
        do {
            ++count;
            n = n->next.get();
        } while (last != n);
    }
    splice_nodes<K>(list, where, right, first, last, count);
}

// merge(right): both sorted; each right node that is less than the current one goes before it
template <class K>
void merge(ConnectionList* list, ConnectionList* right) {
    if (list == right) return;
    ConnectionNode* last1 = list->head.get();
    ConnectionNode* last2 = right->head.get();
    ConnectionNode* first1 = last1->next.get();
    ConnectionNode* first2 = last2->next.get();
    while (first1 != last1 && first2 != last2) {
        if (K::less(first2, first1)) {
            ConnectionNode* mid2 = first2->next.get();
            splice_nodes<K>(list, first1, right, first2, mid2, 1);
            first2 = mid2;
        } else {
            first1 = first1->next.get();
        }
    }
    if (first2 != last2) splice_nodes<K>(list, last1, right, first2, last2, right->size);
}

void swap_lists(ConnectionList* a, ConnectionList* b) {
    ConnectionNode* head = a->head.get();
    u32 size = a->size;
    a->size = u32(b->size);
    a->head = b->head;
    b->size = size;
    b->head = head;
}

void init_list(ConnectionList* list) {
    ConnectionNode* head = new_node();
    head->prev = head;
    head->next = head;
    list->head = head;
    list->size = 0;
}

template <class K>
void destruct_list(ConnectionList* list) {
    clear<K>(list);
    mem::free_checked(list->head.get());
    list->head = nullptr;
}

// sort(): Dinkumware's merge sort over 26 bins (25 used), one node at a time into a temporary list
template <class K>
void sort(ConnectionList* list) {
    if (u32(list->size) < 2) return;
    constexpr u32 kMaxBins = 25;
    ConnectionList temp{};
    ConnectionList bins[kMaxBins + 1] = {};
    init_list(&temp);
    for (ConnectionList& b : bins) init_list(&b);
    u32 maxbin = 0;
    while (u32(list->size) != 0) {
        splice_one<K>(&temp, temp.head->next.get(), list, list->head->next.get());
        u32 bin = 0;
        for (; bin < maxbin && u32(bins[bin].size) != 0; ++bin) {
            merge<K>(&bins[bin], &temp);
            swap_lists(&bins[bin], &temp);
        }
        if (bin == kMaxBins) {
            merge<K>(&bins[bin - 1], &temp);
        } else {
            swap_lists(&bins[bin], &temp);
            if (bin == maxbin) ++maxbin;
        }
    }
    for (u32 bin = 1; bin < maxbin; ++bin) merge<K>(&bins[bin], &bins[bin - 1]);
    swap_lists(list, &bins[maxbin - 1]);
    for (s32 i = kMaxBins; i >= 0; --i) destruct_list<K>(&bins[i]);
    destruct_list<K>(&temp);
}

// erase(first, last): the whole list is a clear(); returns last
template <class K>
ConnectionNode* erase_range(ConnectionList* list, ConnectionNode* first, ConnectionNode* last) {
    ConnectionNode* head = list->head.get();
    if (head->next.get() == first && head == last) {
        head->prev = last;
        head->next = last;
        list->size = 0;
        ConnectionNode* n = first;
        while (list->head.get() != n) {
            ConnectionNode* next = n->next.get();
            K::destroy(n);
            mem::free_checked(n);
            n = next;
        }
        return last;
    }
    while (first != last) first = erase<K>(list, first);
    return last;
}

// remove(value): every element equal to *value (read again for each node)
template <class K>
void remove(ConnectionList* list, const typename K::Value* v) {
    ConnectionNode* last = list->head.get();
    ConnectionNode* n = last->next.get();
    while (n != last) {
        if (K::equal(n, v)) n = erase<K>(list, n);
        else n = n->next.get();
    }
}

// unique(): each run of equal elements cut down to its first
template <class K>
void unique(ConnectionList* list) {
    if (u32(list->size) < 2) return;
    ConnectionNode* first = list->head->next.get();
    ConnectionNode* after = first->next.get();
    while (list->head.get() != after) {
        if (K::equal_nodes(first, after)) {
            after = erase<K>(list, after);
        } else {
            first = after;
            after = after->next.get();
        }
    }
}

// n copies of v before `where`
template <class K>
void insert_n(ConnectionList* list, ConnectionNode* where, u32 n, const typename K::Value* v) {
    for (; n != 0; --n) insert<K>(list, where, v);
}

// resize(n, v): copies of v appended, or the back elements dropped
template <class K>
void resize(ConnectionList* list, u32 n, const typename K::Value* v) {
    u32 size = list->size;
    if (size < n) {
        insert_n<K>(list, list->head.get(), n - size, v);
        return;
    }
    while (n < u32(list->size)) {
        ConnectionNode* back = list->head->prev.get();
        if (list->head.get() == back) continue;   // (never: a non-empty list) the PS3 loop would spin here
        erase<K>(list, back);
    }
}

// operator=(right): cleared, then a copy of each element appended
template <class K>
ConnectionList* assign_list(ConnectionList* list, const ConnectionList* right) {
    if (list == right) return list;
    const ConnectionNode* rlast = right->head.get();
    const ConnectionNode* rn = rlast->next.get();
    clear<K>(list);
    ConnectionNode* where = list->head.get();
    for (; rn != rlast; rn = rn->next.get())
        insert<K>(list, where, reinterpret_cast<const typename K::Value*>(reinterpret_cast<const u8*>(rn) + 8));
    return list;
}

}  // namespace

// ---- iterators and accessors (both classes; the code is the same for either element)

// @gow1 0041e098 @gow2 0046cfd0 @gow1 0041e134 @gow2 0046d06c @gow1 00426b18 @gow2 00475a50 @gow1 00426b30 @gow2 00475a68  begin()
bep<ConnectionNode>* list_begin(bep<ConnectionNode>* out, const ConnectionList* list) {
    *out = list->head->next;
    return out;
}
// @gow1 0041e0b0 @gow2 0046cfe8 @gow1 00426ad8 @gow2 00475a10 @gow1 0041e14c @gow2 0046d084 @gow1 00426b48 @gow2 00475a80  end()
bep<ConnectionNode>* list_end(bep<ConnectionNode>* out, const ConnectionList* list) {
    *out = list->head;
    return out;
}
// @gow1 0041e0c4 @gow2 0046cffc @gow1 00426c80 @gow2 00475bb8  iterator !=
s32 list_iter_not_equal(const bep<ConnectionNode>* a, const bep<ConnectionNode>* b) {
    return a->get() != b->get() ? 1 : 0;
}
// @gow1 0041e0f0 @gow2 0046d028 @gow1 0041e21c @gow2 0046d154 @gow1 00426ba8 @gow2 00475ae0 @gow1 00426c30 @gow2 00475b68  ++it
bep<ConnectionNode>* list_iter_inc(bep<ConnectionNode>* it) {
    *it = (*it)->next;
    return it;
}
// @gow1 0041e1cc @gow2 0046d104 @gow1 0041e230 @gow2 0046d168 @gow1 00426be0 @gow2 00475b18 @gow1 00426c44 @gow2 00475b7c  --it
bep<ConnectionNode>* list_iter_dec(bep<ConnectionNode>* it) {
    *it = (*it)->prev;
    return it;
}
// @gow1 0041e1ac @gow2 0046d0e4 @gow1 0041e580 @gow2 0046d4b8 @gow1 00426bc0 @gow2 00475af8 @gow1 00426fbc @gow2 00475ef4  it++
bep<ConnectionNode>* list_iter_post_inc(bep<ConnectionNode>* out, bep<ConnectionNode>* it) {
    ConnectionNode* n = it->get();
    *out = n;
    *it = n->next;
    return out;
}
// @gow1 0041e454 @gow2 0046d38c @gow1 0041e4d0 @gow2 0046d408 @gow1 00426ec0 @gow2 00475df8 @gow1 00426ef0 @gow2 00475e28  it--
bep<ConnectionNode>* list_iter_post_dec(bep<ConnectionNode>* out, bep<ConnectionNode>* it) {
    ConnectionNode* n = it->get();
    *out = n;
    *it = n->prev;
    return out;
}
// @gow1 0041e108 @gow2 0046d040 @gow1 0041e19c @gow2 0046d0d4 @gow1 0041e20c @gow2 0046d144 @gow1 0041e430 @gow2 0046d368 @gow1 00426aec @gow2 00475a24 @gow1 00426b98 @gow2 00475ad0 @gow1 00426c20 @gow2 00475b58
// @gow1 00426e6c @gow2 00475da4  *it: the element
void* list_iter_deref(const bep<ConnectionNode>* it) { return reinterpret_cast<u8*>(it->get()) + 8; }
// @gow1 0041e128 @gow2 0046d060 @gow1 00426b0c @gow2 00475a44  a node's element (node + 8)
void* list_node_value(ConnectionNode* n) { return reinterpret_cast<u8*>(n) + 8; }
// @gow1 0041e26c @gow2 0046d1a4 @gow1 00426cac @gow2 00475be4  the iterator's node
ConnectionNode* list_iter_node(const bep<ConnectionNode>* it) { return it->get(); }
// @gow1 0041e3ec @gow2 0046d324 @gow1 00426e3c @gow2 00475d74  returns its argument (an empty allocator / iterator-base copy)
void* list_self(void* p) { return p; }
// @gow1 0041e168 @gow2 0046d0a0 @gow1 00426b64 @gow2 00475a9c  max_size()
u32 list_max_size(const ConnectionList*) { return 0x15555555; }
// @gow1 0041e174 @gow2 0046d0ac @gow1 00426b70 @gow2 00475aa8  empty()
s32 list_empty(const ConnectionList* list) { return u32(list->size) == 0 ? 1 : 0; }
// @gow1 0041e3f4 @gow2 0046d32c @gow1 0041e440 @gow2 0046d378 @gow1 00426e44 @gow2 00475d7c @gow1 00426e7c @gow2 00475db4  front()
void* list_front(const ConnectionList* list) { return reinterpret_cast<u8*>(list->head->next.get()) + 8; }
// @gow1 0041e474 @gow2 0046d3ac @gow1 0041e4ec @gow2 0046d424 @gow1 00426edc @gow2 00475e14 @gow1 00426f10 @gow2 00475e48  back()
void* list_back(const ConnectionList* list) { return reinterpret_cast<u8*>(list->head->prev.get()) + 8; }
// @gow1 0041e408 @gow2 0046d340 @gow1 0041e41c @gow2 0046d354 @gow1 00426e28 @gow2 00475d60 @gow1 00426e58 @gow2 00475d90  rbegin(): reverse_iterator(end())
ListRevIt* list_rbegin(ListRevIt* out, const ConnectionList* list) {
    out->current = list->head;
    return out;
}
// @gow1 0041e488 @gow2 0046d3c0 @gow1 0041e4a0 @gow2 0046d3d8 @gow1 00426e90 @gow2 00475dc8 @gow1 00426ea8 @gow2 00475de0  rend(): reverse_iterator(begin())
ListRevIt* list_rend(ListRevIt* out, const ConnectionList* list) {
    out->current = list->head->next;
    return out;
}
// @gow1 0041e3ac @gow2 0046d2e4 @gow1 00426cb4 @gow2 00475bec  _Buynode(): the sentinel, linked to itself
ConnectionNode* list_buy_head(ConnectionList*) {
    ConnectionNode* n = new_node();
    n->prev = n;
    n->next = n;
    return n;
}
// @gow1 0041e500 @gow2 0046d438  _Buynode(next, prev, value) of a bound object
ConnectionNode* bound_list_buy_node(ConnectionList*, ConnectionNode* next, ConnectionNode* prev, const BoundValue* v) {
    ConnectionNode* n = new_node();
    std::memcpy(bound_of(n), v, sizeof(BoundValue));
    n->next = next;
    n->prev = prev;
    return n;
}
// @gow1 00426f3c @gow2 00475e74  _Buynode(next, prev, value) of a connection
ConnectionNode* connection_list_buy_node(ConnectionList*, ConnectionNode* next, ConnectionNode* prev,
                                         const SharedHandle* v) {
    ConnectionNode* n = new_node();
    n->next = next;
    n->prev = prev;
    shared_handle_copy(&n->conn, v);
    return n;
}

// @gow1 00420d08 @gow2 0046fc40 @gow1 00429810 @gow2 00478748  swap(right)
void list_swap(ConnectionList* list, ConnectionList* right) { swap_lists(list, right); }

// ---- list<bound_object>

// @gow1 0041e280 @gow2 0046d1b8  clear()
void bound_list_clear(ConnectionList* list) { clear<BoundKind>(list); }
// @gow1 0041e2f8 @gow2 0046d230  erase(where)
bep<ConnectionNode>* bound_list_erase(bep<ConnectionNode>* out, ConnectionList* list, ConnectionNode* where) {
    *out = erase<BoundKind>(list, where);
    return out;
}
// @gow1 0041e760 @gow2 0046d698  unique()
void bound_list_unique(ConnectionList* list) { unique<BoundKind>(list); }
// @gow1 0041e858 @gow2 0046d790  remove(value)
void bound_list_remove(ConnectionList* list, const BoundValue* v) { remove<BoundKind>(list, v); }
// @gow1 0041e940 @gow2 0046d878  erase(first, last)
bep<ConnectionNode>* bound_list_erase_range(bep<ConnectionNode>* out, ConnectionList* list, ConnectionNode* first,
                                            ConnectionNode* last) {
    *out = erase_range<BoundKind>(list, first, last);
    return out;
}
// @gow1 0041ea78 @gow2 0046d9b0  pop_back()
void bound_list_pop_back(ConnectionList* list) {
    ConnectionNode* back = list->head->prev.get();
    if (list->head.get() != back) erase<BoundKind>(list, back);
}
// @gow1 0041eae8 @gow2 0046da20  pop_front()
void bound_list_pop_front(ConnectionList* list) {
    ConnectionNode* front = list->head->next.get();
    if (list->head.get() != front) erase<BoundKind>(list, front);
}
// @gow1 0041f260 @gow2 0046e198  _Insert(where, value)
void bound_list_insert_at(ConnectionList* list, ConnectionNode* where, const BoundValue* v) {
    insert<BoundKind>(list, where, v);
}
// @gow1 0041f518 @gow2 0046e450  _Splice(where, right, first, last, count)
void bound_list_splice_nodes(ConnectionList* list, ConnectionNode* where, ConnectionList* right,
                             ConnectionNode* first, ConnectionNode* last, u32 count) {
    splice_nodes<BoundKind>(list, where, right, first, last, count);
}
// @gow1 0041f5d4 @gow2 0046e50c  push_back(value)
void bound_list_push_back(ConnectionList* list, const BoundValue* v) { insert<BoundKind>(list, list->head.get(), v); }
// @gow1 0041f68c @gow2 0046e5c4  insert(where, value): the new element's iterator
bep<ConnectionNode>* bound_list_insert(bep<ConnectionNode>* out, ConnectionList* list, ConnectionNode* where,
                                       const BoundValue* v) {
    *out = insert<BoundKind>(list, where, v);
    return out;
}
// @gow1 0041f758 @gow2 0046e690  push_front(value)
void bound_list_push_front(ConnectionList* list, const BoundValue* v) {
    insert<BoundKind>(list, list->head->next.get(), v);
}
// @gow1 0041f940 @gow2 0046e878 @gow1 00420440 @gow2 0046f378  assign(n, value): the value copied first, the list cleared, n copies
void bound_list_assign_n(ConnectionList* list, u32 n, const BoundValue* v) {
    const BoundValue copy = *v;
    clear<BoundKind>(list);
    insert_n<BoundKind>(list, list->head->next.get(), n, &copy);
}
// @gow1 0041fa80 @gow2 0046e9b8  n copies at the front
void bound_list_insert_n_front(ConnectionList* list, u32 n, const BoundValue* v) {
    insert_n<BoundKind>(list, list->head->next.get(), n, v);
}
// @gow1 0041fc38 @gow2 0046eb70  resize(n, value)
void bound_list_resize_with(ConnectionList* list, u32 n, const BoundValue* v) {
    const BoundValue copy = *v;
    resize<BoundKind>(list, n, &copy);
}
// @gow1 0041fdd0 @gow2 0046ed08  operator=(right)
ConnectionList* bound_list_assign(ConnectionList* list, const ConnectionList* right) {
    return assign_list<BoundKind>(list, right);
}
// @gow1 0041ffc0 @gow2 0046eef8  merge(right)
void bound_list_merge(ConnectionList* list, ConnectionList* right) { merge<BoundKind>(list, right); }
// @gow1 00420168 @gow2 0046f0a0  splice(where, right, first)
void bound_list_splice_one(ConnectionList* list, ConnectionNode* where, ConnectionList* right, ConnectionNode* first) {
    splice_one<BoundKind>(list, where, right, first);
}
// @gow1 0042023c @gow2 0046f174  splice(where, right)
void bound_list_splice_all(ConnectionList* list, ConnectionNode* where, ConnectionList* right) {
    splice_all<BoundKind>(list, where, right);
}
// @gow1 00420330 @gow2 0046f268  splice(where, right, first, last)
void bound_list_splice_range(ConnectionList* list, ConnectionNode* where, ConnectionList* right,
                             ConnectionNode* first, ConnectionNode* last) {
    splice_range<BoundKind>(list, where, right, first, last);
}
// @gow1 00420b98 @gow2 0046fad0  resize(n): zeroed elements appended
void bound_list_resize(ConnectionList* list, u32 n) {
    const BoundValue zero{};
    resize<BoundKind>(list, n, &zero);
}
// @gow1 00420d38 @gow2 0046fc70  sort()
void bound_list_sort(ConnectionList* list) { sort<BoundKind>(list); }

// ---- list<connection>

// @gow1 00426d90 @gow2 00475cc8  clear()
void connection_list_clear(ConnectionList* list) { clear<ConnKind>(list); }
// @gow1 00426cf4 @gow2 00475c2c  erase(where)
bep<ConnectionNode>* connection_list_erase(bep<ConnectionNode>* out, ConnectionList* list, ConnectionNode* where) {
    *out = erase<ConnKind>(list, where);
    return out;
}
// @gow1 00427308 @gow2 00476240  remove(value)
void connection_list_remove(ConnectionList* list, const SharedHandle* v) { remove<ConnKind>(list, v); }
// @gow1 00427408 @gow2 00476340  erase(first, last)
bep<ConnectionNode>* connection_list_erase_range(bep<ConnectionNode>* out, ConnectionList* list,
                                                 ConnectionNode* first, ConnectionNode* last) {
    *out = erase_range<ConnKind>(list, first, last);
    return out;
}
// @gow1 00427568 @gow2 004764a0  pop_back()
void connection_list_pop_back(ConnectionList* list) {
    ConnectionNode* back = list->head->prev.get();
    if (list->head.get() != back) erase<ConnKind>(list, back);
}
// @gow1 004275f0 @gow2 00476528  pop_front()
void connection_list_pop_front(ConnectionList* list) {
    ConnectionNode* front = list->head->next.get();
    if (list->head.get() != front) erase<ConnKind>(list, front);
}
// @gow1 00427678 @gow2 004765b0  unique()
void connection_list_unique(ConnectionList* list) { unique<ConnKind>(list); }
// @gow1 00427cb8 @gow2 00476bf0  _Insert(where, value)
void connection_list_insert_at(ConnectionList* list, ConnectionNode* where, const SharedHandle* v) {
    insert<ConnKind>(list, where, v);
}
// @gow1 00427d6c @gow2 00476ca4  _Splice(where, right, first, last, count)
void connection_list_splice_nodes(ConnectionList* list, ConnectionNode* where, ConnectionList* right,
                                  ConnectionNode* first, ConnectionNode* last, u32 count) {
    splice_nodes<ConnKind>(list, where, right, first, last, count);
}
// @gow1 00427e28 @gow2 00476d60  operator=(right)
ConnectionList* connection_list_assign(ConnectionList* list, const ConnectionList* right) {
    return assign_list<ConnKind>(list, right);
}
// @gow1 00427f98 @gow2 00476ed0  push_front(value)
void connection_list_push_front(ConnectionList* list, const SharedHandle* v) {
    insert<ConnKind>(list, list->head->next.get(), v);
}
// @gow1 00428128 @gow2 00477060  insert(where, value): the new element's iterator
bep<ConnectionNode>* connection_list_insert(bep<ConnectionNode>* out, ConnectionList* list, ConnectionNode* where,
                                            const SharedHandle* v) {
    *out = insert<ConnKind>(list, where, v);
    return out;
}
// @gow1 004281f0 @gow2 00477128  push_back(value)
void connection_list_push_back(ConnectionList* list, const SharedHandle* v) {
    insert<ConnKind>(list, list->head.get(), v);
}
// @gow1 004282a8 @gow2 004771e0  resize(n, value)
void connection_list_resize_with(ConnectionList* list, u32 n, const SharedHandle* v) {
    resize<ConnKind>(list, n, v);
}
// @gow1 00428430 @gow2 00477368  n copies at the front
void connection_list_insert_n_front(ConnectionList* list, u32 n, const SharedHandle* v) {
    insert_n<ConnKind>(list, list->head->next.get(), n, v);
}
// @gow1 00428510 @gow2 00477448 @gow1 004296a8 @gow2 004785e0  assign(n, value): the value copied to a temporary first, the list cleared,
// n copies, the temporary released
void connection_list_assign_n(ConnectionList* list, u32 n, const SharedHandle* v) {
    SharedHandle copy;
    shared_handle_copy(&copy, v);
    clear<ConnKind>(list);
    insert_n<ConnKind>(list, list->head->next.get(), n, &copy);
    signal_connection_destruct(&copy);
}
// @gow1 00428980 @gow2 004778b8  splice(where, right, first)
void connection_list_splice_one(ConnectionList* list, ConnectionNode* where, ConnectionList* right,
                                ConnectionNode* first) {
    splice_one<ConnKind>(list, where, right, first);
}
// @gow1 00428a54 @gow2 0047798c  splice(where, right)
void connection_list_splice_all(ConnectionList* list, ConnectionNode* where, ConnectionList* right) {
    splice_all<ConnKind>(list, where, right);
}
// @gow1 00428bd0 @gow2 00477b08  merge(right)
void connection_list_merge(ConnectionList* list, ConnectionList* right) { merge<ConnKind>(list, right); }
// @gow1 00428d98 @gow2 00477cd0  splice(where, right, first, last)
void connection_list_splice_range(ConnectionList* list, ConnectionNode* where, ConnectionList* right,
                                  ConnectionNode* first, ConnectionNode* last) {
    splice_range<ConnKind>(list, where, right, first, last);
}
// @gow1 004294f8 @gow2 00478430  resize(n): copies of an empty connection (the temporary released at the end)
void connection_list_resize(ConnectionList* list, u32 n) {
    SharedHandle empty{};
    resize<ConnKind>(list, n, &empty);
    signal_connection_destruct(&empty);
}
// @gow1 00429840 @gow2 00478778  sort()
void connection_list_sort(ConnectionList* list) { sort<ConnKind>(list); }

}  // namespace gowc::assets
