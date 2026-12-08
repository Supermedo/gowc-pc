// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the skip map (instance.h), split from
// src/gow1/engine/instance.cpp. Its search differs in GOW2 (0x3a6000 starts from the last search's path).
#include <initializer_list>

#include "gow1/engine/instance.h"
#include "gow1/mem/heap.h"
#include "gowc/game.h"
#include "sdk/libc.h"

namespace gowc::engine {

// @gow1 0035c85c @gow2 003a6520  a head and an update node from the small pools (by level count); nothing once made
void skipmap_init(SkipMap* m, u32 max_level) {
    if (m->head) return;
    m->max_level = max_level;
    m->level = 0;
    for (bep<SkipNode>* side : {&m->head, &m->update}) {
        auto* n = static_cast<SkipNode*>(mem::pool_alloc(mem::g_heaps.small_pools.get()[u32(m->max_level)].get()));
        n->level = u32(m->max_level);
        n->value = nullptr;
        n->key = 0;
        *side = n;
    }
    for (u32 i = 0; i < u32(m->max_level); ++i) {
        m->head->next[i] = nullptr;
        m->update->next[i] = nullptr;
    }
    m->made = 1;
}

// @gow1 00382f34 @gow2 0041ac9c  every node, then the update and head nodes, back to the small pools (by level count)
void skipmap_free(SkipMap* m) {
    auto give_back = [](SkipNode* n) {
        mem::pool_free(mem::g_heaps.small_pools.get()[u32(n->level)].get(), n);
    };
    if (SkipNode* head = m->head.get()) {
        for (SkipNode* n = head->next[0].get(); n;) {
            SkipNode* next = n->next[0].get();
            give_back(n);
            n = next;
        }
    }
    if (SkipNode* u = m->update.get()) {
        give_back(u);
        m->update = nullptr;
    }
    if (SkipNode* h = m->head.get()) {
        give_back(h);
        m->head = nullptr;
    }
}

namespace {
bep<SkipNode>& skip_link(SkipNode* n, u32 i) {
    return *reinterpret_cast<bep<SkipNode>*>(reinterpret_cast<u8*>(n) + 0xc + 4 * i);
}

#if GOWC_GAME == 1
// @gow1 0035c350  predecessor of key (keys run high to low); fills update->next[i]
SkipNode* skipmap_search(SkipMap* m, u32 key) {
    SkipNode* node = m->head.get();
    s32 lvl = s32(u32(m->level));
    if (lvl < 0) return node;
    for (s32 i = lvl; i >= 0; --i) {
        for (;;) {
            SkipNode* next = skip_link(node, u32(i)).get();
            if (!next || u32(next->key) <= key) break;
            node = next;
        }
        skip_link(m->update.get(), u32(i)) = node;
    }
    return node;
}
#else
// @gow2 003a6000 (checked against the asm)  as GOW1's, but once made (+8) it starts from the last search's path (the update node), when
// that path is still ahead of `key`: from the level above the highest one whose update entry's successor at that
// level is still ahead; else from the lowest level whose update entry is past `key` again, else from the head
SkipNode* skipmap_search(SkipMap* m, u32 key) {
    SkipNode* node;
    s32 lvl;
    if (!u32(m->made)) {
        lvl = s32(u32(m->level));
        node = m->head.get();
        if (lvl < 0) return node;
    } else {
        SkipNode* u = m->update.get();
        SkipNode* f = skip_link(u, 0).get();
        const s32 top = s32(u32(m->level));
        if (f && u32(f->key) > key) {
            s32 k = 1;
            if (top > 0) {
                SkipNode* n = skip_link(skip_link(u, 1).get(), 1).get();   // (u->next[1] is not checked)
                if (n && u32(n->key) > key) {
                    for (k = 2; k <= top; ++k) {
                        n = skip_link(skip_link(u, u32(k)).get(), u32(k)).get();
                        if (!n || u32(n->key) <= key) break;
                    }
                }
            }
            lvl = k - 1;
            node = skip_link(u, u32(lvl)).get();
        } else if (top <= 0) {
            lvl = top;
            node = m->head.get();
            if (lvl < 0) return node;
        } else {
            s32 i = 1;
            while (i <= top && u32(skip_link(u, u32(i))->key) <= key) ++i;
            if (i > top) {
                lvl = top;
                node = m->head.get();
            } else {
                lvl = i;
                node = skip_link(u, u32(i)).get();
            }
        }
    }
    for (s32 i = lvl; i >= 0; --i) {
        for (;;) {
            SkipNode* next = skip_link(node, u32(i)).get();
            if (!next || u32(next->key) <= key) break;
            node = next;
        }
        skip_link(m->update.get(), u32(i)) = node;
    }
    return node;
}
#endif

// @gow1 0035c6b4 @gow2 003a6378  0 .. min(level+1, max_level-1); almost always 0 (rand() < 16383.5)
u32 skipmap_random_level(SkipMap* m) {
    u32 cap = u32(m->level) + 1;
    if (u32(m->max_level) <= cap) cap = u32(m->level);
    u32 lvl = 0;
    for (;;) {
        const s32 r = sdk::rand();
        if (!(float(r) < 16383.5f) || lvl == cap) return lvl;
        ++lvl;
    }
}
}  // namespace

// @gow1 0035c51c @gow2 003a61e0
void* skipmap_find(SkipMap* m, const be<u32>* key) {
    SkipNode* pred = skipmap_search(m, u32(*key));
    SkipNode* n = skip_link(pred, 0).get();
    if (n && u32(n->key) == u32(*key)) return n->value.get();
    return nullptr;
}

// @gow1 0035c590 @gow2 003a6254  the node holding `value` under `key` taken out (when several hold the key, the first one is
// unlinked and the found one takes its value); 1 when it was there
u32 skipmap_remove(SkipMap* m, const be<u32>* key, void* value) {
    SkipNode* n = skip_link(skipmap_search(m, u32(*key)), 0).get();
    if (!n || u32(*key) != u32(n->key)) return 0;
    SkipNode* hit = n;
    for (;;) {
        if (u32(hit->key) != u32(n->key)) return 0;
        if (hit->value.get() == value) break;
        hit = skip_link(hit, 0).get();
        if (!hit) return 0;
    }
    if (n != hit) hit->value = n->value.get();
    for (u32 i = 0;;) {
        SkipNode* pred = skip_link(m->update.get(), i).get();
        if (skip_link(pred, i).get() != n) break;
        skip_link(pred, i) = skip_link(n, i).get();
        ++i;
        if (!(u32(m->level) >= i)) break;
    }
    mem::pool_free(mem::g_heaps.small_pools.get()[u32(n->level)].get(), n);
    return 1;
}

// @gow1 0035c740 @gow2 003a6404
void skipmap_insert(SkipMap* m, const be<u32>* key, void* value) {
    skipmap_search(m, u32(*key));
    const u32 lvl = skipmap_random_level(m);
    if (u32(m->level) < lvl) {
        m->level = lvl;
        skip_link(m->update.get(), lvl) = m->head.get();
    }
    auto* n = static_cast<SkipNode*>(mem::pool_alloc(mem::g_heaps.small_pools.get()[lvl].get()));
    n->value = value;
    n->key = u32(*key);
    n->level = lvl;
    for (u32 i = 0; i <= lvl; ++i) {
        SkipNode* pred = skip_link(m->update.get(), i).get();
        skip_link(n, i) = skip_link(pred, i).get();
        skip_link(pred, i) = n;
    }
}

// @gow1 00159a5c @gow2 0024dd7c  the instance cache: a skip map of level 5
void instance_cache_init(SkipMap* cache) { skipmap_init(cache, 5); }

}  // namespace gowc::engine
