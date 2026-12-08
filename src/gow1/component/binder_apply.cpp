// SuperMedo God of War Collection PC - decompiled GOW1: Binder::apply (0x2e197c) inserts a timed
// event into timed_a or timed_b, or dispatches immediately when the prop id is the special 999 hook.
// Also: timed-prop bundle copy ctors, tag-message apply, flush of due timed events, and dtor.
#include "gow1/component/binder.h"
#include "gow1/assets/component_server.h"

#include <cstddef>
#include <cstring>

#include "gow1/mem/heap.h"
#include "sdk/ps3std/exception.h"
#include "gow1/render/effect_vectors.h"

#include "gow1/render/dinkum_tree.h"
#include "sdk/ps3std/tree.h"

extern "C" {
extern gowc::be<gowc::u64> g_008102f0;
}

namespace gowc::component {

using render::SharedCount;
using render::shared_release;

// the timed maps' key: due time, then the property's flag word (0x10 bytes)
struct TimedKey {
    be<f64> time;       // 0x00
    be<s32> id;         // 0x08 (PropEntry::flag)
    u8 _0c[4];
};
GOWC_SIZE(TimedKey, 0x10);

// map<TimedKey, TimedPropBundle>::value_type, stored in BinderTimedNode at +0x10 (0xc8 bytes). Its
// destructor (the bundle: pred, then prop) is what the node erasers run.
struct TimedEvent {
    TimedKey key;           // 0x00
    TimedPropBundle b;      // 0x10
};
GOWC_OFFSET(TimedEvent, b, 0x10);
GOWC_SIZE(TimedEvent, 0xc8);

static_assert(sizeof(BinderTimedNode) == 0xe0);
static_assert(offsetof(BinderTimedNode, value) + sizeof(TimedEvent) == 0xd8);

struct TimedKeyNative {
    f64 time;
    s32 id;
};
struct TimedKeyOf {
    TimedKeyNative operator()(const TimedEvent& e) const { return {f64(e.key.time), s32(e.key.id)}; }
};
struct TimedLess {
    bool operator()(const TimedKeyNative& a, const TimedKeyNative& b) const {
        if (a.time < b.time) return true;
        if (b.time < a.time) return false;
        return a.id < b.id;
    }
};

// the binder's TreeHead seen as the library tree it is (same layout: pad, head, size; node values at +0x10)
using TimedMap = ps3std::Tree<TimedEvent, TimedKeyOf, TimedLess>;
static_assert(sizeof(TimedMap) == sizeof(TreeHead));
static_assert(offsetof(TimedMap::Node, value) == offsetof(BinderTimedNode, value));
static_assert(offsetof(TimedMap::Node, isnil) == offsetof(BinderTimedNode, isnil));

static TimedMap* timed_map(TreeHead* t) { return reinterpret_cast<TimedMap*>(t); }
static TimedMap::Node* tnode(BinderTimedNode* n) { return reinterpret_cast<TimedMap::Node*>(n); }
static BinderTimedNode* braw(TimedMap::Node* n) { return reinterpret_cast<BinderTimedNode*>(n); }

static TimedEvent* node_value(BinderTimedNode* n) {
    return reinterpret_cast<TimedEvent*>(n->value);
}

// @gow1 00436b50 @gow2 0047f780  the timed map's _Erase(subtree): right subtrees recursively, left ones in the loop; each
// node's bundle destroyed (pred string, then the property) and the node freed
void timed_map_erase_subtree(TreeHead* tree, BinderTimedNode* n) { timed_map(tree)->erase_subtree(tnode(n)); }

// @gow1 004371b0 @gow2 0047fde0  the timed map's erase(first, last); returns the iterator after the range
BinderTimedNode* timed_map_erase_range(TreeHead* tree, BinderTimedNode* first, BinderTimedNode* last) {
    return braw(render::dinkum::tree_erase_range(timed_map(tree), tnode(first), tnode(last),
                                                 [](TimedMap* t, TimedMap::Node* root) {
                                                     timed_map_erase_subtree(reinterpret_cast<TreeHead*>(t),
                                                                             braw(root));
                                                 }));
}

static u32 prop_event_id(PropEntry* prop) { return u32(s32(prop->flag)); }
static f32 prop_delay(PropEntry* prop) { return prop->delay; }

static void timed_event_fill(TimedEvent* ev, f64 time, u32 id, PropEntry* prop,
                             const u64* ctx_a, const u64* ctx_b, void* pred_ctx) {
    ev->key.time = time;
    ev->key.id = s32(id);
    new (&ev->b.prop) PropEntry(*prop);
    ev->b.time = time;
    ev->b.ctx_a0 = ctx_a[0];
    ev->b.ctx_a1 = ctx_a[1];
    ev->b.ctx_b0 = ctx_b[0];
    ev->b.ctx_b1 = ctx_b[1];
    new (&ev->b.pred) ps3std::string(*static_cast<const ps3std::string*>(pred_ctx));
}

static void timed_rebalance(TreeHead* tree, BinderTimedNode* n) {
    auto* head = static_cast<BinderTimedNode*>(tree->head.get());
    while (n->parent->color == 0) {   // red parent
        BinderTimedNode* pp = n->parent->parent.get();
        if (n->parent.get() == pp->left.get()) {
            BinderTimedNode* w = pp->right.get();
            if (w->color == 0) {
                n->parent->color = 1;
                w->color = 1;
                pp->color = 0;
                n = pp;
            } else {
                if (n == n->parent->right.get()) {
                    n = n->parent.get();
                    BinderTimedNode* p = n->right.get();
                    n->right = p->left;
                    if (!p->left->isnil) p->left->parent = n;
                    p->parent = n->parent;
                    if (n == head->parent.get()) head->parent = p;
                    else if (n == n->parent->left.get()) n->parent->left = p;
                    else n->parent->right = p;
                    p->left = n;
                    n->parent = p;
                }
                n->parent->color = 1;
                n->parent->parent->color = 0;
                BinderTimedNode* g = n->parent->parent.get();
                BinderTimedNode* p = g->left.get();
                g->left = p->right;
                if (!p->right->isnil) p->right->parent = g;
                p->parent = g->parent;
                if (g == head->parent.get()) head->parent = p;
                else if (g == g->parent->right.get()) g->parent->right = p;
                else g->parent->left = p;
                p->right = g;
                g->parent = p;
            }
        } else {
            BinderTimedNode* w = pp->left.get();
            if (w->color == 0) {
                n->parent->color = 1;
                w->color = 1;
                pp->color = 0;
                n = pp;
            } else {
                if (n == n->parent->left.get()) {
                    n = n->parent.get();
                    BinderTimedNode* p = n->left.get();
                    n->left = p->right;
                    if (!p->right->isnil) p->right->parent = n;
                    p->parent = n->parent;
                    if (n == head->parent.get()) head->parent = p;
                    else if (n == n->parent->right.get()) n->parent->right = p;
                    else n->parent->left = p;
                    p->right = n;
                    n->parent = p;
                }
                n->parent->color = 1;
                n->parent->parent->color = 0;
                BinderTimedNode* g = n->parent->parent.get();
                BinderTimedNode* p = g->right.get();
                g->right = p->left;
                if (!p->left->isnil) p->left->parent = g;
                p->parent = g->parent;
                if (g == head->parent.get()) head->parent = p;
                else if (g == g->parent->left.get()) g->parent->left = p;
                else g->parent->right = p;
                p->left = g;
                g->parent = p;
            }
        }
    }
    head->parent->color = 1;
}

static void timed_tree_insert(TreeHead* tree, f64 time, u32 id, PropEntry* prop,
                              const u64* ctx_a, const u64* ctx_b, void* pred_ctx) {
    constexpr u32 kMax = 0xffffffffu / 0xc8u;   // max_size<TimedEvent>
    if (kMax - 1 <= u32(tree->size)) ps3std::throw_length_error("map/set<T> too long");

    auto* head = static_cast<BinderTimedNode*>(tree->head.get());
    TimedKeyNative key{time, s32(id)};
    BinderTimedNode* where = head;
    bool addleft = true;
    for (BinderTimedNode* n = head->parent.get(); !n->isnil;) {
        where = n;
        TimedKeyNative nk = TimedKeyOf{}(*node_value(n));
        addleft = TimedLess{}(key, nk);
        n = addleft ? n->left.get() : n->right.get();
    }

    auto* node = static_cast<BinderTimedNode*>(mem::alloc_aligned(sizeof(BinderTimedNode), 8));
    node->left = head;
    node->parent = where;
    node->right = head;
    timed_event_fill(node_value(node), time, id, prop, ctx_a, ctx_b, pred_ctx);
    node->color = 0;   // red
    node->isnil = 0;
    tree->size = u32(tree->size) + 1;

    if (where == head) {
        head->parent = node;
        head->left = node;
        head->right = node;
    } else if (addleft) {
        where->left = node;
        if (where == head->left.get()) head->left = node;
    } else {
        where->right = node;
        if (where == head->right.get()) head->right = node;
    }
    timed_rebalance(tree, node);
}

void timed_tree_clear(TreeHead* tree) {
    auto* head = static_cast<BinderTimedNode*>(tree->head.get());
    if (!head) return;
    timed_map_erase_subtree(tree, head->parent.get());
    head->parent = head;
    head->left = head;
    head->right = head;
    tree->size = 0;
}

static BinderTimedNode* timed_tree_min(BinderTimedNode* n) {
    while (!n->left->isnil) n = n->left.get();
    return n;
}

static BinderTimedNode* timed_tree_next(BinderTimedNode* n) {
    if (!n->right->isnil) return timed_tree_min(n->right.get());
    BinderTimedNode* p = n->parent.get();
    while (!p->isnil && n == p->right.get()) {
        n = p;
        p = p->parent.get();
    }
    return p;
}

static void fire_timed_node(Binder* self, BinderTimedNode* n) {
    TimedEvent* ev = node_value(n);
    PropEntry* prop = &ev->b.prop;
    BinderTag* tag = prop->tag.px.get();
    u32 tag_id = tag && tag->vt ? tag->vt->_10(tag) : 0;
    if (tag_id == 0xdeaddead) {
        // a dead tag: the server drops the type record of the property's id
        assets::ComponentId id = *reinterpret_cast<const assets::ComponentId*>(&prop->key0);
        assets::server_unregister_type(static_cast<assets::ComponentServer*>(self->server.get()), &id);
    } else {
        u64 ctx_a[2] = {u64(ev->b.ctx_a0), u64(ev->b.ctx_a1)};
        u64 ctx_b[2] = {u64(ev->b.ctx_b0), u64(ev->b.ctx_b1)};
        binder_dispatch_key(self, reinterpret_cast<u64*>(&prop->key0), prop, ctx_a, ctx_b, &ev->b.pred);
    }
}

// ---------------------------------------------------------------------------------------------- apply

// @gow1 002e197c @gow2 0033ef5c @gow2 00340418  (GOW2: the survey split the cold tail off as 0x340418)
void binder_apply(Binder* self, PropEntry* prop, void* ctx_a, void* ctx_b, void* pred_ctx) {
    u32 id = prop_event_id(prop);
    if (id == 0x3e7) {
        BinderTag* tag = prop->tag.px.get();
        u32 tag_id = tag && tag->vt ? tag->vt->_10(tag) : 0;
        // PS3: xoris 0x2152 / cmpwi -0x2153 → reject the empty-tag sentinel 0xdeaddead
        if (tag_id != 0xdeaddead) {
            binder_dispatch_key(self, reinterpret_cast<u64*>(&prop->key0), prop, ctx_a, ctx_b, pred_ctx);
            return;
        }
        id = prop_event_id(prop);
    }

    f64 base = *reinterpret_cast<be<f64>*>(reinterpret_cast<u8*>(self->server.get()) + 0x18);
    f64 time = f64(prop_delay(prop)) + base;

    auto* ca = reinterpret_cast<const u64*>(ctx_a);
    auto* cb = reinterpret_cast<const u64*>(ctx_b);
    if (self->flag_10)
        timed_tree_insert(&self->timed_b, time, id, prop, ca, cb, pred_ctx);
    else
        timed_tree_insert(&self->timed_a, time, id, prop, ca, cb, pred_ctx);
}

// @gow1 002e2f24 @gow2 00340504 @gow1 002e3628 @gow2 00340c08
void timed_prop_bundle_construct(TimedPropBundle* dst, PropEntry* src, f64 time,
                                 const be<u64>* ctx_a, const be<u64>* ctx_b, void* pred) {
    new (&dst->prop) PropEntry(*src);
    dst->time = time;
    dst->ctx_a0 = ctx_a[0];
    dst->ctx_a1 = ctx_a[1];
    dst->ctx_b0 = ctx_b[0];
    dst->ctx_b1 = ctx_b[1];
    new (&dst->pred) ps3std::string(*static_cast<const ps3std::string*>(pred));
}

// the timed map's destructor (inlined): erase(begin(), end()), the head freed
static void timed_map_destruct(TreeHead* t) {
    auto* h = static_cast<BinderTimedNode*>(t->head.get());
    timed_map_erase_range(t, h->left.get(), h);
    mem::free_checked(t->head.get());
    t->head = nullptr;
    t->size = 0;
}

// @gow1 002e5028 @gow2 00342608 @gow1 002e5178 @gow2 00342758  (the tag is released but its fields are left as they are)
void binder_destruct(Binder* self) {
    if (SharedCount* pn = self->tag.pn.get()) shared_release(pn);
    timed_map_destruct(&self->timed_b);
    timed_map_destruct(&self->timed_a);
}

// @gow1 002e3d28 @gow2 00341308
void binder_apply_tag_message(Binder* self, void* key_src) {
    be<u64> key16[2];
    std::memcpy(key16, key_src, 16);
    ps3std::string str_a;
    ps3std::string str_b;

    // PropEntry(-1, key, tag, 0.0, 0, "", ""), applied with the empty context ids and an empty condition
    alignas(8) u8 prop_buf[sizeof(PropEntry)];
    auto* prop = reinterpret_cast<PropEntry*>(prop_buf);
    prop_entry_construct(prop, u32(-1), key16, &self->tag, 0.0, 0, &str_a, &str_b);

    {
        ps3std::string pred_local;
        binder_apply(self, prop, &g_008102f0, &g_008102f0, &pred_local);
    }
    prop_entry_destruct(prop);
}

// @gow1 002e3e74 @gow2 00341454
void binder_flush_timed(Binder* self, f64 t_lo, f64 t_hi) {
    constexpr f64 kEps = 0.0001;
    self->flag_10 = 1;

    auto* head_a = static_cast<BinderTimedNode*>(self->timed_a.head.get());
    if (!head_a) {
        self->flag_10 = 0;
        return;
    }

    // lower_bound: first node with time >= t_lo (PS3 walks left while time >= key)
    BinderTimedNode* first = head_a;
    for (BinderTimedNode* n = head_a->parent.get(); !n->isnil;) {
        if (t_lo <= f64(node_value(n)->key.time)) {
            first = n;
            n = n->left.get();
        } else {
            n = n->right.get();
        }
    }

    // upper bound: first node with time > t_hi+eps (special id 0x7fffffff breaks ties)
    f64 hi = t_hi + kEps;
    BinderTimedNode* last = head_a;
    for (BinderTimedNode* n = head_a->parent.get(); !n->isnil;) {
        TimedEvent* ev = node_value(n);
        bool go_right = f64(ev->key.time) <= hi;
        if (go_right && f64(ev->key.time) == hi) go_right = (u32(s32(ev->key.id)) == 0x7fffffffu);
        if (go_right) {
            n = n->right.get();
        } else {
            last = n;
            n = n->left.get();
        }
    }

    if (first != last) {
        for (BinderTimedNode* n = first; n != last && !n->isnil; n = timed_tree_next(n))
            fire_timed_node(self, n);
        timed_map_erase_range(&self->timed_a, first, last);
    }

    if (u32(self->timed_b.size) == 0) {
        self->flag_10 = 0;
        return;
    }

    // move every timed_b node into timed_a (PS3 re-inserts copies then clears b)
    auto* head_b = static_cast<BinderTimedNode*>(self->timed_b.head.get());
    for (BinderTimedNode* n = head_b->left.get(); !n->isnil;) {
        BinderTimedNode* next = timed_tree_next(n);
        TimedEvent* ev = node_value(n);
        u64 ca[2] = {u64(ev->b.ctx_a0), u64(ev->b.ctx_a1)};
        u64 cb[2] = {u64(ev->b.ctx_b0), u64(ev->b.ctx_b1)};
        timed_tree_insert(&self->timed_a, f64(ev->key.time), u32(s32(ev->key.id)), &ev->b.prop, ca, cb,
                          &ev->b.pred);
        n = next;
    }
    timed_tree_clear(&self->timed_b);
    self->flag_10 = 0;
}

}  // namespace gowc::component
