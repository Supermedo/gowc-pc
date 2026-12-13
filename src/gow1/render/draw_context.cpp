// SuperMedo God of War Collection PC - decompiled GOW1: the renderer's draw context (see draw_context.h).
#include "gow1/render/draw_context.h"

#include "gow1/engine/stopwatch.h"
#include "gow1/mem/heap.h"
#include "gow1/assets/std_error.h"
#include "gow1/render/debug_lines.h"
#include "gow1/render/dinkum_vector.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "gow1/render/shared_count.h"
#include "platform/rsx/gcm_state.h"

extern "C" {
extern gowc::u8 g_006d3158[];   // the renderer's "none" handle pair
}

namespace gowc::render {

bep<DrawContext> g_draw_context;   // @gow1 006d315c @gow2 0058e384

DrawContextRef::DrawContextRef(const DrawContextRef& o) : id(o.id) {
    obj.px = o.obj.px;
    obj.pn = o.obj.pn;
    if (SharedCount* pn = o.obj.pn.get()) shared_add_ref(pn);
}
DrawContextRef& DrawContextRef::operator=(const DrawContextRef& o) {
    if (obj.pn.get() != o.obj.pn.get()) {
        if (SharedCount* pn = o.obj.pn.get()) shared_add_ref(pn);
        SharedCount* old = obj.pn.get();
        obj.px = o.obj.px;
        obj.pn = o.obj.pn;
        if (old) shared_release(old);
    } else {
        obj.px = o.obj.px;
    }
    id = o.id;
    return *this;
}
DrawContextRef::~DrawContextRef() {
    if (SharedCount* pn = obj.pn.get()) shared_release(pn);
}

namespace {
constexpr u32 kHandleSlots = 0x1000;
}

// @gow1 003b4290 @gow2 003bf440
void handle_pool_construct(HandlePool* p) {
    p->slots.construct();
    p->nodes.construct();
    HandleNode* head = &p->free;
    head->slot = nullptr;
    head->list = head;
    head->next = head;
    head->prev = head;

    p->slots.reserve(kHandleSlots);
    for (u32 i = 0; i < kHandleSlots; ++i) {
        HandleSlot s;
        s.index = i;
        s._08 = 0;
        s._04 = 0;
        p->slots.push_back(s);
    }

    // every slot starts on the free list, in order
    for (u32 i = 0; i < kHandleSlots; ++i) {
        auto* n = static_cast<HandleNode*>(mem::alloc(sizeof(HandleNode)));
        HandleNode* first = head->list.get();
        HandleNode* last = first->prev.get();
        n->next = first;
        n->prev = last;
        first->prev = n;
        n->slot = p->slots.begin_ptr() + i;
        n->list = first->list.get();
        last->next = n;
        bep<HandleNode> np;
        np = n;
        p->nodes.push_back(np);
    }
}

// @gow1 001ffc44 @gow2 0015933c @gow2 00159420  @gow1 001ffd28
void draw_context_construct(DrawContext* c) {
    handle_pool_construct(c);
    c->clear_color = 0xff000000;
    c->grid_extent = 0x28;
    c->callbacks.construct();
    c->end_callbacks.construct();
    c->view = nullptr;
    c->show_grid = 0;
    c->_30.construct();
    c->quad = *reinterpret_cast<be<u32>*>(g_006d3158);
    c->color_dark = 0xff404040;
    c->color_mid = 0xff808080;
    c->color_white = 0xffffffff;
    draw_context_clear_counters(c);
    g_draw_context = c;
}

namespace {

void handle_node_isolate(HandleNode* n) {
    n->list = n;
    HandleNode* prev = n->prev.get();
    prev->next = n->next.get();
    HandleNode* next = n->next.get();
    n->next = n;
    next->prev = prev;
    n->prev = n;
}

void handle_node_destroy(HandleNode* n) {
    if (!n) return;
    if (n->list.get() == n) {
        HandleNode* p = n->next.get();
        while (p != n) {
            handle_node_isolate(p);
            p = n->next.get();
        }
    } else {
        handle_node_isolate(n);
    }
    mem::free_checked(n);
}

}  // namespace

// @gow1 001fdfb0 @gow2 00157000  none targets, the shader cache, the quad, then the vectors and the handle pool
// @gow1 001fd8b4 @gow2 001576e4  unused clone (the renderer state's object at R+0x34664)
void draw_context_destruct(DrawContext* c) {
    RenderTargets none{};
    none.zmin = 0.0f;
    none.zmax = 1.0f;
    none.viewport_mode = 1;
    none.scissor_inset = 0;
    gfx_set_targets(g_gfx, &none);
    state_cache_clear_targets(g_gfx->_0bc.get());
    const u32 none_h = *reinterpret_cast<be<u32>*>(g_006d3158);
    if (u32(c->quad) != none_h) handles_free(c, c->quad);
    g_draw_context = nullptr;

    if (c->end_callbacks.first) mem::free_checked(c->end_callbacks.first.get());
    c->end_callbacks.first = nullptr;
    c->end_callbacks.last = nullptr;
    c->end_callbacks.end = nullptr;
    if (c->callbacks.first) mem::free_checked(c->callbacks.first.get());
    c->callbacks.first = nullptr;
    c->callbacks.last = nullptr;
    c->callbacks.end = nullptr;

    if (DrawContextRef* p = c->_30.first.get()) {
        for (DrawContextRef* e = c->_30.last.get(); p != e; ++p) p->~DrawContextRef();
        mem::free_checked(c->_30.first.get());
    }
    c->_30.first = nullptr;
    c->_30.last = nullptr;
    c->_30.end = nullptr;

    if (c->nodes.first) {
        const u32 n = c->nodes.size();
        for (u32 i = 0; i < n; ++i) handle_node_destroy(c->nodes.begin_ptr()[i].get());
        c->nodes.last = c->nodes.first;
    }
    HandleNode* head = &c->free;
    if (head->list.get() != head) {
        handle_node_isolate(head);
    } else {
        HandleNode* p = head->next.get();
        while (p != head) {
            handle_node_isolate(p);
            p = head->next.get();
        }
    }
    if (c->nodes.first) mem::free_checked(c->nodes.first.get());
    c->nodes.first = nullptr;
    c->nodes.last = nullptr;
    c->nodes.end = nullptr;
    if (c->slots.first) mem::free_checked(c->slots.first.get());
    c->slots.first = nullptr;
    c->slots.last = nullptr;
    c->slots.end = nullptr;
}

// @gow1 003b02a8 @gow2 003bb458  vector<DrawContextRef>::insert(where, val): _Insert_n(where, 1, val) (inlined), the
// iterator at the same offset returned
DrawContextRef* draw_ref_vec_insert(DrawContextRef** out, ps3std::vector<DrawContextRef>* v, DrawContextRef* where,
                                    const DrawContextRef* val) {
    const u32 off = v->size() == 0 ? 0 : u32(where - v->begin_ptr());
    dinkum::insert_n(v, where, 1, *val, assets::vector_xlen);
    *out = v->begin_ptr() + off;
    return *out;
}

// @gow1 001fdd08 @gow2 0015743c
void draw_context_hold(DrawContext* c, u32 id, void* px) {
    DrawContextRef e;
    e.id = id;
    e.obj.px = px;
    e.obj.pn = shared_count_new(px, &g_shared_count_ptr_vt7);
    DrawContextRef* at;
    draw_ref_vec_insert(&at, &c->_30, c->_30.end_ptr(), &e);   // push_back
}

// @gow1 001fe3c8 @gow2 00157af8
void draw_context_drop(DrawContext* c, u32 id) {
    DrawContextRef* first = c->_30.begin_ptr();
    DrawContextRef* last = c->_30.end_ptr();
    for (;;) {
        if (first == last) return;
        if (u32(first->id) != id) {
            ++first;
            continue;
        }
        DrawContextRef* d = first;
        for (DrawContextRef* s = first + 1; s != last; ++s, ++d) *d = *s;
        --last;
        last->~DrawContextRef();
        c->_30.last = last;
    }
}

// @gow1 001fd314 @gow2 0015694c  a frame starts: the context's counters cleared, the default RSX state
void draw_context_begin_frame(DrawContext* c) {
    // (the PS3 copies a stack block whose first 0x20 bytes are cleared: view_time and draws get stack garbage)
    uw_crop_set_pass_scissor(0, 0, 0xfff, 0xfff);
    draw_context_clear_counters(c);
    gfx_frame_state(g_gfx);
    if (c->show_grid)
        debug_grid(g_debug_lines.get(), s32(c->grid_extent), &c->color_dark, &c->color_mid, &c->color_white);
}

// @gow1 001fcb64 @gow2 0015619c  the frame's drawing ends: the end callbacks
void draw_context_end_frame(DrawContext* c) {
    engine::Stopwatch total, callbacks;
    engine::stopwatch_construct(&total);
    engine::stopwatch_construct(&callbacks);
    for (u32 i = 0; c->end_callbacks.first && i < c->end_callbacks.size(); ++i)
        call_delegate(c->end_callbacks.first.get()[i]);
    c->end_callback_time = f32(c->end_callback_time) + engine::stopwatch_elapsed(&callbacks);
    gfx_end_draw(g_gfx);
    uw_crop_clear();   // clear after draw_entries finishes; marks are recorded before draw_context_begin_frame
    rsx::latch_game_aspect();   // latch one aspect for the upcoming game frame so projections/UI/crops agree
    c->view_time = f32(c->view_time) + engine::stopwatch_elapsed(&total);
}

// @gow1 001fd0a0 @gow2 001566d8
void draw_context_flip(DrawContext*) { gfx_flip(g_gfx); }

// @gow1 001fd074 @gow2 001566ac  the frame flipped, then the CPU waits for the RSX back end
void draw_context_flip_and_wait(DrawContext*) { gfx_flip_and_wait(g_gfx); }

// @gow1 001fca8c @gow2 001560c4  the view being drawn
void draw_context_set_view(DrawContext* c, SceneView* view) { c->view = view; }

// @gow1 001fcb14 @gow2 0015614c  the view is done: its time (since sw started) added to view_time
void draw_context_end_view(DrawContext* c, const engine::Stopwatch* sw) {
    c->view = nullptr;
    const f32 t = c->view_time;
    c->view_time = t + engine::stopwatch_elapsed(sw);
}

// @gow1 001fd7ec @gow2 00156f38  a whole draw list for a view, timed into view_time
void draw_context_draw_list(DrawContext* c, SceneView* view, DrawList* list, u32 flags, Shader* shader) {
    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    c->view = view;
    draw_entries(c, list->entries, 0, s32(u32(list->count)), flags, shader);
    c->view = nullptr;
    const f32 t = c->view_time;
    c->view_time = t + engine::stopwatch_elapsed(&sw);
}

// @gow1 001fd0cc @gow2 00156704  spins until every node's slot 0x14 says ready; the time spent waiting (from the first
// unready pass) and in total are added to the frame's counters
void draw_context_wait_nodes(DrawContext* c, const ps3std::vector<bep<RenderNode>>* nodes) {
    engine::Stopwatch total, wait;
    engine::stopwatch_construct(&total);
    engine::stopwatch_construct(&wait);
    using Ready = u8 (*)(RenderNode*);
    bool waited = false;
    for (;;) {
        u32 unready = 0;
        for (bep<RenderNode>* n = nodes->begin_ptr(); n != nodes->end_ptr(); ++n) {
            RenderNode* r = n->get();
            if (!reinterpret_cast<Ready>(r->vt->slot_14)(r)) ++unready;
        }
        if (unready == 0) break;
        if (!waited) {
            waited = true;
            engine::stopwatch_construct(&wait);   // PS3: stopwatch_reset 0x272ef0 (the same once constructed)
        }
    }
    if (waited) c->node_wait_time = f32(c->node_wait_time) + engine::stopwatch_elapsed(&wait);
    c->node_check_time = f32(c->node_check_time) + engine::stopwatch_elapsed(&total);
}

}  // namespace gowc::render
