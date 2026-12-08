// SuperMedo God of War Collection PC - decompiled GOW1/GOW2: a view's camera ring (moved from
// src/gow1/game/game_view.cpp; both games share the code).
#include "gow1/engine/camera.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"

namespace gowc::render {

// @gow1 001a200c @gow2 00298d80  a camera on the view's ring, before the first one of a lower priority
void view_add_camera(View* v, engine::Camera* cam, u32 priority) {
    struct Link {
        bep<Link> next;               // 0x00
        bep<Link> prev;               // 0x04
        bep<engine::Camera> camera;   // 0x08
        be<u32> priority;             // 0x0c
    };
    auto* head = reinterpret_cast<Link*>(&v->cameras);
    Link* at = head->next.get();
    while (at != head && priority < u32(at->priority)) at = at->next.get();
    auto* l = static_cast<Link*>(mem::alloc(sizeof(Link)));
    l->prev = nullptr;
    l->priority = priority;
    l->camera = cam;
    Link* before = at->prev.get();
    at->prev = l;
    l->prev = before;
    l->next = at;
    before->next = l;
    v->dirty = 1;
}

// @gow1 001a2390 @gow2 00298f98  a camera off the view's ring (when it is on it)
void view_remove_camera(View* v, engine::Camera* cam) {
    struct Link {
        bep<Link> next;               // 0x00
        bep<Link> prev;               // 0x04
        bep<engine::Camera> camera;   // 0x08
    };
    auto* head = reinterpret_cast<Link*>(&v->cameras);
    for (Link* l = head->next.get(); l != head; l = l->next.get()) {
        if (l->camera.get() != cam) continue;
        Link* prev = l->prev.get();
        prev->next = l->next.get();
        Link* next = l->next.get();
        l->next = nullptr;
        next->prev = prev;
        l->prev = nullptr;
        v->dirty = 1;
        mem::free_checked(l);
        return;
    }
}

}  // namespace gowc::render
