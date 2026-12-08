// SuperMedo God of War Collection PC - the PS3 C++ library (Dinkumware, statically linked): the red-black
// tree behind std::map / std::set (<xtree>), on PS3-layout nodes in game memory.
//
// Layout (GCC, 32-bit pointers):
//   tree:  +0 allocator (empty, padded) | +4 head node pointer | +8 size                         (12 bytes)
//   node:  +0 left | +4 parent | +8 right | +0xc value (+0x10 for an 8-byte aligned value) | then color
//          (u8, 0 red / 1 black), isnil (u8)
// The head node is the sentinel: isnil = 1, black; head->parent = root, head->left = leftmost,
// head->right = rightmost; every leaf link points at the head. Empty: all three point at the head.
// The algorithms are Dinkumware's (_Insert / erase / _Lrotate / _Rrotate / _Erase), so trees built here
// have the same shape as the game's.
#pragma once
#include <utility>

#include "gowc/types.h"
#include "sdk/ps3std/alloc.h"
#include "sdk/ps3std/exception.h"

namespace gowc::ps3std {

template <class V>
struct TreeNode {
    bep<TreeNode> left, parent, right;
    V value;
    u8 color, isnil;
};

enum : u8 { kRed = 0, kBlack = 1 };

struct DefaultLess {
    template <class A, class B>
    bool operator()(const A& a, const B& b) const { return a < b; }
};

// V is the stored value; KeyOf(const V&) returns the key, compared with Less (operator< by default).
// Values are copy-constructed into new nodes (allocator::construct).
template <class V, class KeyOf, class Less = DefaultLess>
struct Tree {
    using Node = TreeNode<V>;
    using Key = decltype(KeyOf{}(std::declval<const V&>()));

    u8 alloc_pad[4];
    bep<Node> head;
    be<u32> size;

    static Key key(const Node* n) { return KeyOf{}(n->value); }
    Node* root() const { return head->parent; }

    // the constructor: _Buyheadnode (black, isnil) linked to itself
    void construct() {
        Node* h = allocate<Node>(1);
        h->left = nullptr; h->parent = nullptr; h->right = nullptr;
        h->color = kBlack; h->isnil = 1;
        head = h;
        size = 0;
        h->parent = h; h->left = h; h->right = h;
    }

    // the destructor: erase every node, free the head
    void destruct() {
        Node* h = head;
        erase_subtree(h->parent);
        h->parent = h; h->left = h; h->right = h;
        deallocate(h);
        head = nullptr;
        size = 0;
    }

    void erase_subtree(Node* n) {   // _Erase: right subtrees recursively, left iteratively
        while (!n->isnil) {
            erase_subtree(n->right);
            Node* l = n->left;
            ps3std::destroy(&n->value);
            deallocate(n);
            n = l;
        }
    }

    Node* lower_bound(const Key& k) const {
        Node* where = head;
        for (Node* n = root(); !n->isnil;) {
            if (Less{}(key(n), k)) n = n->right;
            else { where = n; n = n->left; }
        }
        return where;
    }
    Node* upper_bound(const Key& k) const {
        Node* where = head;
        for (Node* n = root(); !n->isnil;) {
            if (Less{}(k, key(n))) { where = n; n = n->left; }
            else n = n->right;
        }
        return where;
    }
    Node* find(const Key& k) const {
        Node* w = lower_bound(k);
        return (w == head || Less{}(k, key(w))) ? head.get() : w;
    }

    static Node* min(Node* n) { while (!n->left->isnil) n = n->left; return n; }
    static Node* max(Node* n) { while (!n->right->isnil) n = n->right; return n; }
    static Node* next(Node* n) {   // iterator ++
        if (n->isnil) return n;
        if (!n->right->isnil) return min(n->right);
        Node* p;
        while (!(p = n->parent)->isnil && n == p->right) n = p;
        return p;
    }

    void lrotate(Node* w) {
        Node* p = w->right;
        w->right = p->left;
        if (!p->left->isnil) p->left->parent = w;
        p->parent = w->parent;
        if (w == root()) head->parent = p;
        else if (w == w->parent->left) w->parent->left = p;
        else w->parent->right = p;
        p->left = w;
        w->parent = p;
    }
    void rrotate(Node* w) {
        Node* p = w->left;
        w->left = p->right;
        if (!p->right->isnil) p->right->parent = w;
        p->parent = w->parent;
        if (w == root()) head->parent = p;
        else if (w == w->parent->right) w->parent->right = p;
        else w->parent->left = p;
        p->right = w;
        w->parent = p;
    }

    // _Insert(addleft, where, value): links a new red node under `where` and rebalances
    Node* insert_at(bool addleft, Node* where, const V& v) {
        if (max_size<V>() - 1 <= u32(size)) throw_length_error("map/set<T> too long");
        Node* h = head;
        Node* n = allocate<Node>(1);
        n->left = h; n->parent = where; n->right = h;
        ps3std::construct(&n->value, v);
        n->color = kRed; n->isnil = 0;
        size = u32(size) + 1;
        if (where == h) {
            h->parent = n; h->left = n; h->right = n;
        } else if (addleft) {
            where->left = n;
            if (where == h->left) h->left = n;
        } else {
            where->right = n;
            if (where == h->right) h->right = n;
        }
        for (Node* p = n; p->parent->color == kRed;) {
            Node* pp = p->parent->parent;
            if (p->parent == pp->left) {
                Node* w = pp->right;
                if (w->color == kRed) {
                    p->parent->color = kBlack; w->color = kBlack; pp->color = kRed; p = pp;
                } else {
                    if (p == p->parent->right) { p = p->parent; lrotate(p); }
                    p->parent->color = kBlack; p->parent->parent->color = kRed;
                    rrotate(p->parent->parent);
                }
            } else {
                Node* w = pp->left;
                if (w->color == kRed) {
                    p->parent->color = kBlack; w->color = kBlack; pp->color = kRed; p = pp;
                } else {
                    if (p == p->parent->left) { p = p->parent; rrotate(p); }
                    p->parent->color = kBlack; p->parent->parent->color = kRed;
                    lrotate(p->parent->parent);
                }
            }
        }
        root()->color = kBlack;
        return n;
    }

    // insert(value) for unique keys: the node holding the key (existing or new)
    Node* insert_unique(const V& v) {
        const Key k = KeyOf{}(v);
        Node* where = head;
        bool addleft = true;
        for (Node* n = root(); !n->isnil;) {
            where = n;
            addleft = Less{}(k, key(n));
            n = addleft ? n->left : n->right;
        }
        Node* prev = where;
        if (addleft) {
            if (where == head->left) return insert_at(true, where, v);
            prev = prev_node(where);
        }
        if (Less{}(key(prev), k)) return insert_at(addleft, where, v);
        return prev;
    }
    // insert(value) for equal keys (multimap / multiset): after the last node with an equal key
    Node* insert_equal(const V& v) {
        const Key k = KeyOf{}(v);
        Node* where = head;
        bool addleft = true;
        for (Node* n = root(); !n->isnil;) {
            where = n;
            addleft = Less{}(k, key(n));
            n = addleft ? n->left : n->right;
        }
        return insert_at(addleft, where, v);
    }
    Node* prev_node(Node* n) const {   // iterator --
        if (n->isnil) return n->right;
        if (!n->left->isnil) return max(n->left);
        Node* p;
        while (!(p = n->parent)->isnil && n == p->left) n = p;
        return n->isnil ? n : p;
    }

    // erase(where): unlinks and frees one node, returns its successor
    Node* erase(Node* erased) {
        Node* h = head;
        Node* succ = next(erased);
        Node* fix;
        Node* fixparent;
        Node* p = erased;
        if (p->left->isnil) fix = p->right;
        else if (p->right->isnil) fix = p->left;
        else { p = succ; fix = p->right; }

        if (p == erased) {   // at most one child
            fixparent = erased->parent;
            if (!fix->isnil) fix->parent = fixparent;
            if (root() == erased) h->parent = fix;
            else if (fixparent->left == erased) fixparent->left = fix;
            else fixparent->right = fix;
            if (h->left == erased) h->left = fix->isnil ? fixparent : min(fix);
            if (h->right == erased) h->right = fix->isnil ? fixparent : max(fix);
        } else {             // two children: the successor takes its place
            erased->left->parent = p;
            p->left = erased->left;
            if (p == erased->right) {
                fixparent = p;
            } else {
                fixparent = p->parent;
                if (!fix->isnil) fix->parent = fixparent;
                fixparent->left = fix;
                p->right = erased->right;
                erased->right->parent = p;
            }
            if (root() == erased) h->parent = p;
            else if (erased->parent->left == erased) erased->parent->left = p;
            else erased->parent->right = p;
            p->parent = erased->parent;
            u8 c = p->color; p->color = erased->color; erased->color = c;
        }

        if (erased->color == kBlack) {
            for (; fix != root() && fix->color == kBlack; fix = fixparent, fixparent = fix->parent) {
                if (fix == fixparent->left) {
                    Node* w = fixparent->right;
                    if (w->color == kRed) {
                        w->color = kBlack; fixparent->color = kRed; lrotate(fixparent); w = fixparent->right;
                    }
                    if (w->isnil) {
                        fix = fixparent;
                    } else if (w->left->color == kBlack && w->right->color == kBlack) {
                        w->color = kRed;
                    } else {
                        if (w->right->color == kBlack) {
                            w->left->color = kBlack; w->color = kRed; rrotate(w); w = fixparent->right;
                        }
                        w->color = fixparent->color; fixparent->color = kBlack; w->right->color = kBlack;
                        lrotate(fixparent);
                        break;
                    }
                } else {
                    Node* w = fixparent->left;
                    if (w->color == kRed) {
                        w->color = kBlack; fixparent->color = kRed; rrotate(fixparent); w = fixparent->left;
                    }
                    if (w->isnil) {
                        fix = fixparent;
                    } else if (w->right->color == kBlack && w->left->color == kBlack) {
                        w->color = kRed;
                    } else {
                        if (w->left->color == kBlack) {
                            w->right->color = kBlack; w->color = kRed; lrotate(w); w = fixparent->left;
                        }
                        w->color = fixparent->color; fixparent->color = kBlack; w->left->color = kBlack;
                        rrotate(fixparent);
                        break;
                    }
                }
            }
            fix->color = kBlack;
        }
        ps3std::destroy(&erased->value);
        deallocate(erased);
        if (u32(size) != 0) size = u32(size) - 1;
        return succ;
    }

    // erase(first, last); a full range clears the tree
    void erase(Node* first, Node* last) {
        if (first == head->left && last == head) {
            erase_subtree(head->parent);
            head->parent = head; head->left = head; head->right = head;
            size = 0;
            return;
        }
        while (first != last) first = erase(first);
    }
    // erase(key): the number of nodes erased
    u32 erase_key(const Key& k) {
        Node* first = lower_bound(k);
        Node* last = upper_bound(k);
        u32 n = 0;
        for (Node* i = first; i != last; i = next(i)) ++n;
        erase(first, last);
        return n;
    }
};

// std::map<K, M>: value = pair<const K, M>
template <class K, class M>
struct MapPair {
    K first;
    M second;
};
template <class K, class M>
struct MapKeyOf {
    template <class T> static T native(const be<T>& v) { return v; }
    template <class T> static T native(const T& v) { return v; }
    auto operator()(const MapPair<K, M>& p) const { return native(p.first); }
};
template <class K, class M>
using Map = Tree<MapPair<K, M>, MapKeyOf<K, M>>;

}  // namespace gowc::ps3std
