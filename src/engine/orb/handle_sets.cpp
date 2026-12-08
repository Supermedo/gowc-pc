// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the game handle sets per level (effect_handle.h),
// split from src/gow1/orb/effect_handle.cpp and src/gow1/game/level_loader.cpp.
#include "gow1/orb/effect_handle.h"
#include "gow1/engine/instance.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::bep<gowc::engine::SkipMap> g_0053b61c;   // the handle sets by level
}

namespace gowc::orb {

// @gow1 000aee5c @gow1 000aeec4 @gow2 000c328c @gow2 000c32f4
void handle_set_construct(HandleSet* s, void* level) {
    s->level = level;
    for (bep<engine::DList>& l : s->lists) {
        auto* head = static_cast<engine::DList*>(mem::alloc(8));
        head->prev = head;
        head->next = head;
        l = head;
    }
}

// @gow1 000af234 @gow2 000c3534  the map of handle sets by level (inlined into GOW1's level_system_init)
void handle_sets_init() {
    auto* map = static_cast<engine::SkipMap*>(mem::alloc(sizeof(engine::SkipMap)));
    map->head = nullptr;
    map->update = nullptr;
    engine::skipmap_init(map, 2);
    g_0053b61c = map;
}

// @gow1 000aefd4 @gow2 000c376c  every handle of that kind cleared in every level's set (moved here from
// src/gow1/orb/effect_handle.cpp)
void handles_clear_kind(u32 kind) {
    engine::SkipNode* head = g_0053b61c->head.get();
    if (!head) return;
    for (engine::SkipNode* n = head->next[0].get(); n;) {
        engine::SkipNode* next = n->next[0].get();
        handle_set_clear(static_cast<HandleSet*>(n->value.get()), kind);
        n = next;
    }
}

// @gow1 000aef2c @gow2 000c335c  at the end of its kind's list (moved here from src/gow1/orb/effect_handle.cpp,
// )
void handle_set_add(HandleSet* s, GameHandle* h) {
    engine::DList* head = s->lists[u32(h->vt->kind(h))].get();
    auto* n = static_cast<engine::DList*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    n->value = h;
    n->prev = nullptr;
    engine::DList* tail = head->prev.get();
    n->next = head;
    head->prev = n;
    n->prev = tail;
    tail->next = n;
}

// @gow1 000af290 @gow2 000c3150  each handle updated; the dead ones destroyed and dropped (moved here from
// src/gow1/orb/effect_handle.cpp)
void handle_set_update(HandleSet* s) {
    for (u32 kind = 0; kind < 3; ++kind) {
        engine::DList* head = s->lists[kind].get();
        for (engine::DList* n = head->next.get(); n != head;) {
            auto* h = static_cast<GameHandle*>(n->value.get());
            engine::DList* next = n->next.get();
            h->vt->update(h);
            if (s32(u32(h->flags)) < 0) {
                h->vt->destroy(h);
                engine::DList* prev = n->prev.get();
                prev->next = n->next;
                engine::DList* after = n->next.get();
                n->next = nullptr;
                after->prev = prev;
                n->prev = nullptr;
                mem::pool_free(mem::g_heaps.pool_12.get(), n);
            }
            n = next;
        }
    }
}

// @gow1 000aed60 @gow2 000c3670  every handle of that kind unlinked, stopped and destroyed (moved here from
// src/gow1/orb/effect_handle.cpp)
void handle_set_clear(HandleSet* s, u32 kind) {
    engine::DList* head = s->lists[kind].get();
    while (head->next.get() != head) {
        engine::DList* n = head->next.get();
        auto* h = static_cast<GameHandle*>(n->value.get());
        engine::DList* prev = n->prev.get();
        prev->next = n->next;
        engine::DList* next = n->next.get();
        n->next = nullptr;
        next->prev = prev;
        n->prev = nullptr;
        mem::pool_free(mem::g_heaps.pool_12.get(), n);
        h->vt->stop(h);
        h->vt->destroy(h);
    }
}

// @gow1 000af15c @gow1 000af42c @gow2 000c37dc @gow2 000c39b8  every kind cleared, its list's nodes freed and its
// head freed (moved here from src/gow1/orb/effect_handle.cpp)
void handle_set_destruct(HandleSet* s) {
    for (u32 kind = 0; kind < 3; ++kind) {
        handle_set_clear(s, kind);
        engine::DList* head = s->lists[kind].get();
        if (!head) continue;
        for (engine::DList* n = head->next.get(); n != head;) {
            engine::DList* next = n->next.get();
            mem::pool_free(mem::g_heaps.pool_12.get(), n);
            n = next;
        }
        head->prev = head;
        head->next = head;
        mem::free_checked(head);
    }
}

}  // namespace gowc::orb
