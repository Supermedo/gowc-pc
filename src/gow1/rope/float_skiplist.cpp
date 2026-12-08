// SuperMedo God of War Collection PC - decompiled GOW1: the float-keyed skip list (see float_skiplist.h).
#include "gow1/rope/float_skiplist.h"

#include <initializer_list>

#include "gow1/mem/heap.h"
#include "sdk/libc.h"

namespace gowc::rope {

namespace {

bep<FloatSkipNode>& link(FloatSkipNode* n, s32 i) {
    return *reinterpret_cast<bep<FloatSkipNode>*>(reinterpret_cast<u8*>(n) + 0xc + 4 * i);
}

mem::Pool* level_pool(u32 level) { return mem::g_heaps.tiny_pools.get()[level].get(); }

FloatSkipNode* new_node(u32 level) { return static_cast<FloatSkipNode*>(mem::pool_alloc(level_pool(level))); }

}  // namespace

// @gow1 00354f94 @gow2 003b5328  the predecessor of `key` (the last node whose key is above it) at every level into
// update->next[i]; with the finger set the walk starts from the last search's path: forward from it while
// it is still before the key (as high as its next nodes stay before it), else from the lowest of its
// predecessors that is before the key (or the head)
FloatSkipNode* float_skiplist_search(FloatSkipList* l, const be<f32>* key) {
    const f32 k = *key;
    FloatSkipNode* u = l->update.get();
    s32 lvl;
    FloatSkipNode* x;
    if (u32(l->finger) == 0) {
        lvl = l->level;
        x = l->head.get();
        if (lvl < 0) return x;
    } else {
        FloatSkipNode* p0 = link(u, 0).get();
        if (p0 && f32(p0->key) > k) {
            const s32 top = l->level;
            lvl = 0;
            if (top > 0) {
                FloatSkipNode* n = link(link(u, 1).get(), 1).get();
                if (n && f32(n->key) > k) {
                    s32 i = 1;
                    for (;;) {
                        ++i;
                        if (top < i) break;
                        n = link(link(u, i).get(), i).get();
                        if (!n || !(f32(n->key) > k)) break;
                    }
                    lvl = i - 1;
                }
            }
            x = link(u, lvl).get();
        } else {
            const s32 top = l->level;
            if (top <= 0) {
                lvl = top;
                x = l->head.get();
                if (lvl < 0) return x;
            } else if (!(f32(link(u, 1)->key) <= k)) {
                lvl = 1;
                x = link(u, 1).get();
            } else {
                s32 i = 1;
                for (;;) {
                    ++i;
                    if (top < i) {
                        lvl = top;
                        x = l->head.get();
                        break;
                    }
                    FloatSkipNode* p = link(u, i).get();
                    if (!(f32(p->key) <= k)) {
                        lvl = i;
                        x = p;
                        break;
                    }
                }
            }
        }
    }
    for (s32 i = lvl;; --i) {
        for (;;) {
            FloatSkipNode* n = link(x, i).get();
            if (!n || !(f32(n->key) > k)) break;
            x = n;
        }
        link(u, i) = x;
        if (i == 0) break;
    }
    return x;
}

// @gow1 0035517c @gow2 003b5510  0 .. min(level + 1, max_level - 1); almost always 0 (rand() < 16383.5)
u32 float_skiplist_random_level(FloatSkipList* l) {
    u32 cap = u32(l->level) + 1;
    if (!(u32(l->max_level) > cap)) cap = u32(l->level);
    u32 lvl = 0;
    for (;;) {
        const s32 r = sdk::rand();
        if (!(f32(r) < 16383.5f) || lvl == cap) return lvl;
        ++lvl;
    }
}

// @gow1 00355264 @gow2 003b55f8
void float_skiplist_insert(FloatSkipList* l, const be<f32>* key, void* value) {
    float_skiplist_search(l, key);
    const u32 lvl = float_skiplist_random_level(l);
    if (u32(l->level) < lvl) {
        l->level = s32(lvl);
        link(l->update.get(), s32(lvl)) = l->head.get();
    }
    const f32 k = *key;
    FloatSkipNode* n = new_node(lvl);
    n->key = k;
    n->value = value;
    n->level = lvl;
    for (u32 i = 0; i <= lvl; ++i) {
        FloatSkipNode* pred = link(l->update.get(), s32(i)).get();
        link(n, s32(i)) = link(pred, s32(i)).get();
        link(link(l->update.get(), s32(i)).get(), s32(i)) = n;
    }
}

// @gow1 00355380 @gow2 003b5714  a head and an update node (both at the top level, links 0 .. max_level - 1 cleared)
void float_skiplist_init(FloatSkipList* l, u32 max_level) {
    if (l->head) return;
    l->max_level = max_level;
    l->level = 0;
    for (bep<FloatSkipNode>* side : {&l->head, &l->update}) {
        const u32 top = u32(l->max_level);
        FloatSkipNode* n = new_node(top);
        n->level = top;
        n->value = nullptr;
        n->key = 0.0f;
        *side = n;
    }
    for (u32 i = 0; u32(l->max_level) > i; ++i) {
        link(l->head.get(), s32(i)) = nullptr;
        link(l->update.get(), s32(i)) = nullptr;
    }
    l->finger = 1;
}

// @gow1 003554b4 @gow2 003b5848  every node, then the update and head nodes, back to their pools
void float_skiplist_free(FloatSkipList* l) {
    if (FloatSkipNode* head = l->head.get()) {
        for (FloatSkipNode* n = link(head, 0).get(); n;) {
            FloatSkipNode* next = link(n, 0).get();
            mem::pool_free(level_pool(u32(n->level)), n);
            n = next;
        }
    }
    if (FloatSkipNode* u = l->update.get()) {
        mem::pool_free(level_pool(u32(u->level)), u);
        l->update = nullptr;
    }
    if (FloatSkipNode* h = l->head.get()) {
        mem::pool_free(level_pool(u32(h->level)), h);
        l->head = nullptr;
    }
}

}  // namespace gowc::rope
