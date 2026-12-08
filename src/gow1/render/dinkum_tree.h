// SuperMedo God of War Collection PC - the Dinkumware <xtree> members the game instantiates out of line that
// ps3std::Tree (sdk/ps3std/tree.h) does not have: the deep copy (_Copy and the copy constructor) and
// insert(value) going through a type's own out-of-line _Insert. Same scheme as dinkum_vector.h: the
// algorithm once here, one small typed function per PS3 copy (shader_maps.cpp).
#pragma once
#include "gowc/types.h"
#include "sdk/ps3std/exception.h"
#include "sdk/ps3std/tree.h"

namespace gowc::render::dinkum {

// _Copy(rootnode, wherenode): a copy of the subtree under rootnode hung below wherenode; returns its root
// (the head when rootnode is nil). Each node keeps its color, so the copy has the same shape. (The library
// erases the partial copy and rethrows when a copy throws; the port's allocations do not throw.)
template <class Tr, class CopyFn>
typename Tr::Node* tree_copy(Tr* t, typename Tr::Node* root, typename Tr::Node* where, CopyFn copy) {
    using Node = typename Tr::Node;
    Node* h = t->head.get();
    Node* newroot = h;
    if (!root->isnil) {
        // _Buynode(head, where, head, value, color)
        Node* n = ps3std::allocate<Node>(1);
        n->left = h;
        n->parent = where;
        n->right = h;
        ps3std::construct(&n->value, root->value);
        n->color = root->color;
        n->isnil = 0;
        if (newroot->isnil) newroot = n;
        n->left = copy(t, root->left.get(), n);
        n->right = copy(t, root->right.get(), n);
    }
    return newroot;
}

// the copy constructor: a new head, then _Copy(right) (root, size, leftmost, rightmost)
template <class Tr, class CopyFn>
void tree_copy_construct(Tr* d, const Tr* s, CopyFn copy) {
    d->construct();
    typename Tr::Node* h = d->head.get();
    h->parent = copy(d, s->head->parent.get(), h);
    d->size = u32(s->size);
    typename Tr::Node* root = h->parent.get();
    if (!root->isnil) {
        h->left = Tr::min(root);
        h->right = Tr::max(root);
    } else {
        h->left = h;
        h->right = h;
    }
}

// insert(value) for unique keys (k = the value's key), through the type's _Insert(addleft, where, value):
// the node holding the key (the new one, or the one already there)
template <class Tr, class K, class V, class InsertFn>
typename Tr::Node* tree_insert_unique(Tr* t, const K& k, const V* v, InsertFn insert_at) {
    using Node = typename Tr::Node;
    Node* h = t->head.get();
    Node* where = h;
    bool addleft = true;
    for (Node* n = h->parent.get(); !n->isnil;) {
        where = n;
        addleft = k < Tr::key(n);
        n = addleft ? n->left.get() : n->right.get();
    }
    Node* prev = where;
    if (addleft) {
        if (where == h->left.get()) return insert_at(t, true, where, v);
        prev = t->prev_node(where);
    }
    if (Tr::key(prev) < k) return insert_at(t, addleft, where, v);
    return prev;
}

// the same with the map's own comparison (less(a, b) is a < b), for keys without an operator<
template <class Tr, class K, class V, class Less, class InsertFn>
typename Tr::Node* tree_insert_unique_less(Tr* t, const K& k, const V* v, Less less, InsertFn insert_at) {
    using Node = typename Tr::Node;
    Node* h = t->head.get();
    Node* where = h;
    bool addleft = true;
    for (Node* n = h->parent.get(); !n->isnil;) {
        where = n;
        addleft = less(k, Tr::key(n));
        n = addleft ? n->left.get() : n->right.get();
    }
    Node* prev = where;
    if (addleft) {
        if (where == h->left.get()) return insert_at(t, true, where, v);
        prev = t->prev_node(where);
    }
    if (less(Tr::key(prev), k)) return insert_at(t, addleft, where, v);
    return prev;
}

// erase(where) as the library checks it: an end iterator is "invalid map/set<T> iterator" (fatal);
// returns the next node
template <class Tr>
typename Tr::Node* tree_erase_checked(Tr* t, typename Tr::Node* where) {
    if (where->isnil) ps3std::throw_out_of_range("invalid map/set<T> iterator");
    return t->erase(where);
}

// erase(first, last): the whole tree goes through the type's own _Erase(root) (erase_subtree(t, root)),
// then the head is relinked to itself; any other range is erased node by node (each step checked).
// Returns the iterator after the range (begin() after a full clear).
template <class Tr, class EraseSubtreeFn>
typename Tr::Node* tree_erase_range(Tr* t, typename Tr::Node* first, typename Tr::Node* last,
                                    EraseSubtreeFn erase_subtree) {
    using Node = typename Tr::Node;
    Node* h = t->head.get();
    if (first == h->left.get() && last == h) {
        erase_subtree(t, h->parent.get());
        t->size = 0;
        h = t->head.get();
        h->parent = h;
        h->left = h;
        h->right = h;
        return h->left.get();
    }
    while (first != last) first = tree_erase_checked(t, first);
    return first;
}

}  // namespace gowc::render::dinkum
