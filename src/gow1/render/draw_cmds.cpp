// SuperMedo God of War Collection PC - decompiled GOW1: the render commands' base tables and constructors, the
// draw system's ring links and the frame tables' constructor (split from draw_system.cpp; GOW2 has these as
// they are, so the file is shared). The commands' applies stay in draw_system.cpp.
#include <cstring>

#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/render_cmd.h"

extern "C" {
extern gowc::u8 g_00563a08[];   // the screen fade colour: four floats (r, g, b, a)
}

namespace gowc::render {

void render_state_cmd_apply(RenderCmd* self, View*);   // draw_system.cpp
void render_fade_cmd_apply(RenderCmd* self, View*);

// @gow1 00356bf0
void render_cmd_apply_nop(RenderCmd*, View*) {}

// @gow1 00356bf4 @gow2 003b4584 @gow1 001d5dd8 @gow2 002cdde0 @gow1 0014414c @gow2 00236474
u32 render_cmd_pending(RenderCmd* c) { return u32(c->flags) & 2; }

const RenderCmdVt g_render_cmd_vt = {render_cmd_dtor, render_cmd_destroy, render_cmd_apply_nop,
                                     render_cmd_pending};   // @gow1 004d1f20 @gow2 00512a88

// @gow1 00356cfc @gow2 003b45a4  @gow1 00142680 @gow2 002351ac @gow1 00142724 @gow2 003b4670 @gow2 00235208 @gow2 00235244 @gow2 00235250 @gow1 001426dc  @gow1 00142718
void render_cmd_dtor(RenderCmd* c) { c->vt = &g_render_cmd_vt; }
// @gow1 00356ccc @gow2 003b467c  @gow1 00142730 @gow2 003b46ac @gow2 00235214 @gow2 0023525c  @gow1 001426e8
void render_cmd_destroy(RenderCmd* c) {
    c->vt = &g_render_cmd_vt;
    mem::free(c);
}

namespace {

// @gow1 0014268c @gow2 002351b8  pending unless the fade colour is (-1, -1, -1, -1); then the pending bit
u32 render_fade_cmd_pending(RenderCmd* c) {
    const auto* fade = reinterpret_cast<const be<f32>*>(g_00563a08);
    if (f32(fade[0]) == -1.0f && f32(fade[1]) == -1.0f && f32(fade[2]) == -1.0f && f32(fade[3]) == -1.0f)
        return (u32(c->flags) >> 1) & 1;
    return 1;
}

const RenderCmdVt k_render_state_vt = {render_cmd_dtor, render_cmd_destroy, render_state_cmd_apply,
                                       render_cmd_pending};   // @gow1 004d4950 @gow2 00515610
const RenderCmdVt k_render_value_vt = {render_cmd_dtor, render_cmd_destroy, render_fade_cmd_apply,
                                       render_fade_cmd_pending};   // @gow1 004d4938 @gow2 005155f8
}  // namespace


// @gow1 001425e0 @gow2 0023510c @gow1 001423a0 @gow2 00234ecc  (the base table 0x4d1f20 first)
void render_state_cmd_construct(RenderStateCmd* c, u32 mask, u32 a, u32 b, u32 keep_color, u64 e, u32 keep_depth) {
    c->next = nullptr;
    c->prev = nullptr;
    c->flags = 3;
    c->mask = mask;
    c->vt = &k_render_state_vt;
    c->keep_depth = keep_depth;
    c->_18 = e;
    c->_20 = a;
    c->_24 = b;
    c->keep_color = keep_color;
}

// @gow1 00142580 @gow2 002350ac @gow1 001425b0 @gow2 002350dc  (the base table 0x4d1f20 first)
void render_value_cmd_construct(RenderCmd* c, u32 mask) {
    c->next = nullptr;
    c->prev = nullptr;
    c->vt = &k_render_value_vt;
    c->flags = 1;
    c->mask = mask;
}

// ==== the draw system's rings

// @gow1 0019abec @gow2 002916b4  links a command into ring [group][slot], before the first one of a higher priority
void draw_link(DrawSystem* s, u32 group, u32 slot, s32 priority, RenderCmd* c) {
    auto* ring = reinterpret_cast<engine::ObjLink*>(reinterpret_cast<u8*>(s) + ((group * 8 + slot) << 3) + 0x2c);
    c->priority = priority;
    engine::ObjLink* at = ring->next.get();
    for (; at != ring; at = at->next.get()) {
        auto* other = reinterpret_cast<RenderCmd*>(reinterpret_cast<u8*>(at) - 4);
        if (priority <= s32(other->priority)) break;
    }
    auto* link = reinterpret_cast<engine::ObjLink*>(&c->next);
    engine::ObjLink* before = at->prev.get();
    link->next = at;
    at->prev = link;
    link->prev = before;
    before->next = link;
}

// @gow1 0019ac7c @gow2 00291744  a command out of its ring (group and slot are not used)
void draw_unlink(DrawSystem*, u32, u32, RenderCmd* c) {
    auto* link = c ? reinterpret_cast<engine::ObjLink*>(&c->next) : nullptr;
    engine::ObjLink* prev = link->prev.get();
    prev->next = link->next.get();
    engine::ObjLink* next = link->next.get();
    link->next = nullptr;
    next->prev = prev;
    link->prev = nullptr;
}

// @gow1 001e5554 @gow2 002de104 @gow2 002de23c  @gow1 001e5600  zeroes its two sets of tables (0x348 bytes in all)
void frame_tables_construct(u8* t) {
    std::memset(t + 0x118, 0, 0x230);
    std::memset(t, 0, 0x118);
}

// @gow1 001d8438 @gow2 002d130c
void empty_construct(void*) {}

}  // namespace gowc::render
