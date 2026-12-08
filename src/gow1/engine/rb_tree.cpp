// SuperMedo God of War Collection PC - decompiled GOW1: the engine's compact red-black tree (see rb_tree.h).
// The PS3 code inlines the nil-node check into every link access; here it is rb_nil().
#include "gow1/engine/rb_tree.h"

extern "C" {
extern gowc::u8 g_006cffb0[0x10];
}

namespace gowc::engine {

namespace {

constexpr u32 kRed = 0x80000000u;

// @gow1 001b7130 @gow2 002abf0c  a node from the pool
RbNode* node_alloc() { return static_cast<RbNode*>(mem::pool_alloc(rb_nodes().pool.get())); }

// @gow1 001b7100 @gow2 002abedc  back to the pool
void node_free(RbNode* n) { mem::pool_free(rb_nodes().pool.get(), n); }

u16 index_of(const RbNode* n) { return u16((addr_of(n) - u32(rb_nodes().base)) >> 4); }
RbNode* at(u16 i) { return ptr<RbNode>(u32(rb_nodes().base) + u32(i) * 0x10); }

bool is_red(const RbNode* n) { return (u32(n->value) & kRed) != 0; }
void set_black(RbNode* n) { n->value = u32(n->value) & ~kRed; }
void set_red(RbNode* n) {
    if (n != rb_nil()) n->value = u32(n->value) | kRed;
}

RbNode* parent(const RbNode* n) { return at(n->parent); }
RbNode* left(const RbNode* n) { return at(n->left); }
RbNode* right(const RbNode* n) { return at(n->right); }

// the link setters never write into nil; a child's parent link follows unless the child is nil
void set_parent(RbNode* n, RbNode* p) {
    if (n != rb_nil()) n->parent = index_of(p);
}
void set_left(RbNode* n, RbNode* c) {
    if (n == rb_nil()) return;
    if (c != rb_nil()) c->parent = index_of(n);
    n->left = index_of(c);
}
void set_right(RbNode* n, RbNode* c) {
    if (n == rb_nil()) return;
    if (c != rb_nil()) c->parent = index_of(n);
    n->right = index_of(c);
}

}  // namespace

RbNodePool& rb_nodes() { return *reinterpret_cast<RbNodePool*>(g_006cffb0); }

RbNode* rb_nil() {
    RbNodePool& r = rb_nodes();
    if (!r.nil) {
        RbNode* n = node_alloc();
        n->parent = 0;
        n->right = 0;
        n->left = 0;
        n->value = 0;
        r.nil = n;
        n->key = 0;
        const u16 self = index_of(n);
        n->parent = self;
        n->left = self;
        n->right = self;
    }
    return r.nil.get();
}

// @gow1 001b7878 @gow2 002ac658  a subtree freed, children first (left, then right); the root link is not touched
void rb_free_subtree(bep<RbNode>* root, RbNode* n) {
    RbNode* r = right(n);
    RbNode* l = left(n);
    if (l != rb_nil()) rb_free_subtree(root, l);
    if (r != rb_nil()) rb_free_subtree(root, r);
    node_free(n);
}

// @gow1 001b8514 @gow2 002ad2f4
void rb_rotate_left(bep<RbNode>* root, RbNode* x) {
    RbNode* y = right(x);
    set_right(x, left(y));
    RbNode* p = parent(x);
    set_parent(y, p);
    if (p == rb_nil()) *root = y;
    else if (x == left(p)) set_left(p, y);
    else set_right(p, y);
    set_left(y, x);
}

// @gow1 001b7bf8 @gow2 002ac9d8
void rb_rotate_right(bep<RbNode>* root, RbNode* x) {
    RbNode* y = left(x);
    set_left(x, right(y));
    RbNode* p = parent(x);
    set_parent(y, p);
    if (p == rb_nil()) *root = y;
    else if (x == right(p)) set_right(p, y);
    else set_left(p, y);
    set_right(y, x);
}

// @gow1 001b9220 @gow2 002ae000
void rb_insert_fixup(bep<RbNode>* root, RbNode* z) {
    RbNode* p = parent(z);
    while (p != rb_nil() && z != root->get() && is_red(p)) {
        RbNode* g = parent(p);
        if (g == rb_nil()) break;
        if (p == left(g)) {
            RbNode* uncle = right(g);
            if (is_red(uncle)) {
                set_black(p);
                set_black(uncle);
                set_red(g);
                z = g;
            } else {
                if (z == right(p)) {
                    z = p;
                    rb_rotate_left(root, z);
                    p = parent(z);
                    g = parent(p);
                }
                set_black(p);
                set_red(g);
                rb_rotate_right(root, g);
            }
        } else {
            RbNode* uncle = left(g);
            if (is_red(uncle)) {
                set_black(p);
                set_black(uncle);
                set_red(g);
                z = g;
            } else {
                if (z == left(p)) {
                    z = p;
                    rb_rotate_right(root, z);
                    p = parent(z);
                    g = parent(p);
                }
                set_black(p);
                set_red(g);
                rb_rotate_left(root, g);
            }
        }
        p = parent(z);
    }
    set_black(root->get());
}

// @gow1 001ba674 @gow2 002af454
void rb_insert(bep<RbNode>* root, RbNode* z, u32 key) {
    if (!*root) *root = rb_nil();
    RbNode* nil = rb_nil();
    set_parent(z, nil);
    set_left(z, nil);
    set_right(z, nil);
    set_red(z);
    z->key = key;
    RbNode* y = nil;
    for (RbNode* x = root->get(); x != nil;) {
        y = x;
        if (key == u32(x->key)) return;   // already there; the node stays unlinked
        x = key < u32(x->key) ? left(x) : right(x);
    }
    set_parent(z, y);
    if (y == nil) *root = z;
    else if (key < u32(y->key)) set_left(y, z);
    else set_right(y, z);
    rb_insert_fixup(root, z);
}

// @gow1 001bb820 @gow2 002b0600
RbNode* rb_node_create(bep<RbNode>* root, u32 value, u32 key) {
    RbNode* n = node_alloc();
    n->left = 0;
    n->value = 0;
    n->parent = 0;
    n->right = 0;
    if (n != rb_nodes().nil.get()) n->value = kRed;
    n->key = 0;
    n->value = (value & ~kRed) | (u32(n->value) & kRed);
    rb_insert(root, n, key);
    return n;
}

// @gow1 001b7a1c @gow2 002ac7fc  the node with the key, null if none
RbNode* rb_find(bep<RbNode>* root, u32 key) {
    if (!*root) *root = rb_nil();
    RbNode* nil = rb_nil();
    for (RbNode* x = root->get(); x != nil;) {
        if (u32(x->key) == key) return x;
        x = key < u32(x->key) ? left(x) : right(x);
    }
    return nullptr;
}

// @gow1 001b8e30 @gow2 002adc10  the delete fix-up, run on x while x is still linked (x is the node about to go)
void rb_erase_fixup(bep<RbNode>* root, RbNode* x) {
    while (x != root->get() && !is_red(x)) {
        RbNode* p = parent(x);
        if (x == left(p)) {
            RbNode* w = right(p);
            if (is_red(w)) {
                set_black(w);
                set_red(p);
                rb_rotate_left(root, p);
                p = parent(x);
                w = right(p);
            }
            if (!is_red(right(w)) && !is_red(left(w))) {
                set_red(w);
                x = p;
                continue;
            }
            if (!is_red(right(w))) {
                set_red(w);
                set_black(left(w));
                rb_rotate_right(root, w);
                p = parent(x);
                w = right(p);
            }
            if (is_red(p)) set_red(w);
            else set_black(w);
            set_black(p);
            set_black(right(w));
            rb_rotate_left(root, p);
        } else {
            RbNode* w = left(p);
            if (is_red(w)) {
                set_black(w);
                set_red(p);
                rb_rotate_right(root, p);
                p = parent(x);
                w = left(p);
            }
            if (!is_red(left(w)) && !is_red(right(w))) {
                set_red(w);
                x = p;
                continue;
            }
            if (!is_red(left(w))) {
                set_red(w);
                set_black(right(w));
                rb_rotate_left(root, w);
                p = parent(x);
                w = left(p);
            }
            if (is_red(p)) set_red(w);
            else set_black(w);
            set_black(p);
            set_black(left(w));
            rb_rotate_right(root, p);
        }
        x = root->get();
    }
    set_black(x);
}

// @gow1 001b95d0 @gow2 002ae3b0  removes z and frees a node. With children, z takes the key and value (not the colour)
// of its in-order successor, or of its only child, and that node is the one unlinked; the fix-up runs on
// the node to unlink before it goes.
void rb_erase(bep<RbNode>* root, RbNode* z) {
    if (!*root) *root = rb_nil();
    RbNode* nil = rb_nil();
    if (left(z) == nil && right(z) == nil) {
        RbNode* p = parent(z);
        if (p == nil) {
            *root = nil;
            node_free(z);
            return;
        }
        rb_erase_fixup(root, z);
        if (left(p) == z) set_left(p, nil);
        else set_right(p, nil);
        node_free(z);
        return;
    }
    if (left(z) == nil && right(z) == nil) return;   // (re-tested; never true here)
    RbNode* y;
    if (left(z) == nil || right(z) == nil) {
        y = left(z) != nil ? left(z) : right(z);
    } else {
        y = right(z);
        while (left(y) != nil) y = left(y);
    }
    z->key = y->key;
    z->value = (u32(y->value) & ~kRed) | (u32(z->value) & kRed);
    rb_erase_fixup(root, y);
    RbNode* p = parent(y);
    RbNode* c = right(y) != nil ? right(y) : left(y);
    if (left(p) == y) set_left(p, c);
    else set_right(p, c);
    node_free(y);
}

}  // namespace gowc::engine
