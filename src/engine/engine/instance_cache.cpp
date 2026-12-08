// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the instance cache's teardown (moved from
// src/gow1/engine/instance.cpp). GOW2's copy calls its own instance_deactivate_children2.
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

#if GOWC_GAME == 2
void instance_deactivate_children2(Instance* in);   // 0x24d7e0 (src/gow2/engine/instance2.cpp)
#endif

namespace {
void deactivate_children(Instance* in) {
#if GOWC_GAME == 2
    instance_deactivate_children2(in);
#else
    instance_deactivate_children(in);
#endif
}
}  // namespace

// a list's first node taken off (inlined where it is used)
DList* list_pop_front(DList* head) {
    DList* n = head->next;
    DList* prev = n->prev;
    prev->next = n->next;
    DList* next = n->next;
    n->next = nullptr;
    next->prev = prev;
    n->prev = nullptr;
    return n;
}

// Destroys every cached instance and the cache entries.
// @gow1 00159ff4 @gow2 0024e324
void instance_cache_destroy(SkipMap* cache) {
    if (cache->head) {
        for (SkipNode* node = cache->head->next[0]; node; node = node->next[0]) {
            auto* e = static_cast<CacheEntry*>(node->value.get());
            while (s32(e->free_count) > 0) {
                DList* n = e->list.next;
                auto* in = static_cast<Instance*>(n->value.get());
                e->free_count = s32(e->free_count) - 1;
                list_pop_front(&e->list);
                mem::pool_free(mem::g_heaps.pool_12, n);
                deactivate_children(in);
                ObjClass* c = obj_class_of(in);
                c->vt->destroy(c, in);
            }
            DList* head = &e->list;
            if (head != head->next.get()) {
                DList* p = head->next;
                do {
                    DList* next = p->next;
                    mem::pool_free(mem::g_heaps.pool_12, p);
                    p = next;
                } while (head != p);
            }
            head->prev = head;
            head->next = head;
            mem::free_checked(e);
        }
    }
    skipmap_free(cache);
}

}  // namespace gowc::engine
