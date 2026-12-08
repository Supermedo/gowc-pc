// SuperMedo God of War Collection PC - decompiled GOW1/GOW2: the game view onto the viewport list (moved from
// src/gow1/game/game_view.cpp; both games share the code). GameView (0x28 bytes) is defined in
// game_view.cpp (GOW1) and src/gow2/game/game_view2.cpp (GOW2): +8 its view, +0x24 the listed flag.
#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/render_cmd.h"

extern "C" {
extern gowc::u8 g_006a0fe4[];   // the viewport list head {next, prev}
}

namespace gowc::game {

struct GameView;

namespace {
// arena command B (game_view.cpp ArenaCmdB): a render command with a small double arena
struct ArenaCmdB : render::RenderCmd {
    bep<mem::DoubleArena> arena;   // 0x18
};
GOWC_SIZE(ArenaCmdB, 0x1c);

struct ViewLink {
    bep<ViewLink> next;   // 0x00
    bep<ViewLink> prev;   // 0x04
    bep<void> view;       // 0x08
};
}  // namespace

// @gow1 00143b44 @gow2 00235d90  the view on the front of the viewport list, once
void game_view_list(GameView* g) {
    auto* raw = reinterpret_cast<u8*>(g);
    auto& listed = *reinterpret_cast<be<u32>*>(raw + 0x24);
    if (u32(listed)) return;
    auto* n = static_cast<ViewLink*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    auto* head = reinterpret_cast<ViewLink*>(g_006a0fe4);
    n->view = reinterpret_cast<bep<void>*>(raw + 8)->get();
    n->next = nullptr;
    ViewLink* first = head->next.get();
    head->next = n;
    n->next = first;
    n->prev = head;
    first->prev = n;
    listed = 1;
}

// @gow1 0014435c @gow2 0023662c  the view off the viewport list, once (moved from gow1/game/game_view.cpp)
void game_view_unlist(GameView* g) {
    auto* raw = reinterpret_cast<u8*>(g);
    auto& listed = *reinterpret_cast<be<u32>*>(raw + 0x24);
    if (!u32(listed)) return;
    void* view = reinterpret_cast<bep<void>*>(raw + 8)->get();
    auto* head = reinterpret_cast<ViewLink*>(g_006a0fe4);
    if (head->next.get() != head) {
        ViewLink* l = head->next.get();
        while (l->view.get() != view) {
            l = l->next.get();
            if (l == head) {
                listed = 0;
                return;
            }
        }
        ViewLink* prev = l->prev.get();
        prev->next = l->next.get();
        ViewLink* next = l->next.get();
        l->next = nullptr;
        next->prev = prev;
        l->prev = nullptr;
        mem::pool_free(mem::g_heaps.pool_12.get(), l);
    }
    listed = 0;
}

// @gow1 00381c74 @gow2 00418cd0  its arena destroyed, then the base table
void arena_cmd_b_dtor(render::RenderCmd* self) {
    auto* c = static_cast<ArenaCmdB*>(self);
    mem::DoubleArena* a = c->arena.get();
    if (a) a->vt->destroy(a);
    c->vt = &render::g_render_cmd_vt;
}
// @gow1 00381d3c @gow2 00418b94
void arena_cmd_b_destroy(render::RenderCmd* self) {
    arena_cmd_b_dtor(self);
    mem::free(self);
}

}  // namespace gowc::game
