// SuperMedo God of War Collection PC - decompiled GOW1: the draw system (class 2, table 0x4d5e28 over the
// system base). It owns 5 groups of 8 draw rings, the VU microcode table, the main view, a few render
// state commands linked into the rings, two pass lists and the per-frame buffers; its update_all (0x19b818)
// writes the frame's packets.
#include <cmath>
#include <cstring>

#include "platform/pc_camera.h"
#include "gowc/game.h"
#include "gow1/core/crc32.h"
#include "gow1/core/trig.h"
#include "gow1/core/int_format.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/stopwatch.h"
#include "gow1/engine/system_class.h"
#include "gow1/mem/heap.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/debug_text.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/render_cmd.h"
#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "gow1/render/microcode.h"
#include "gow1/render/screen_fade.h"
#include "gow1/render/shader_path.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"
#include "gow1/render/view.h"
#include "engine/render/frame_tables.h"
#include "sdk/gcm_inline.h"

extern "C" {
extern gowc::be<gowc::u32> g_006a24bc;                 // the microcode table (made once)
extern gowc::be<gowc::u32> g_006a24c0;                 // a 0x30-byte object with an empty constructor
extern gowc::be<gowc::u32> g_006a24ac;                 // the main view
extern gowc::be<gowc::u32> g_006a24c4, g_006a24c8, g_006a24cc, g_006a24d0;   // render state commands
extern gowc::be<gowc::u32> g_006a2498;
extern gowc::be<gowc::u32> g_006a249c, g_006a24a0;     // the two pass lists
extern gowc::be<gowc::u32> g_006a24a4;                 // 0x348 bytes of per-frame tables
extern gowc::be<gowc::u32> g_006a24a8;                 // 0x7c bytes of per-frame counters
extern gowc::u8 g_006a0fe4[8];                         // the viewport list head {next, prev} (game_init.cpp)
extern gowc::u8 g_00563a08[];                          // the screen fade colour: four floats (r, g, b, a)
extern gowc::u8 g_007d92e0;                            // set: the shaders skip the alpha test (shader.cpp)
// the default shader's tables (render/shader_hashes.cpp) are 0x21d0 bytes; the alpha-test byte above is their
// +0x2048 (declared here with its size so the placeholder covers the hashes at +0x204c..0x21d0, which a
// 0x2048-byte placeholder had laid over the next global: the BasicShader texture hash lost its top byte)
extern gowc::u8 g_007d7298[0x21d0];
extern gowc::u8 g_007d9468;                            // a GOWShader option of the pass (shader.cpp)
// not decompiled yet
extern gowc::be<gowc::u32> g_00563a1c;                 // the light target (sub_track.cpp)
extern gowc::be<gowc::f32> g_0052b220;                 // the light target's level / 128 (1 at first)
}
namespace gowc::render {
void recreate_screen_targets();   // 0x14dd64 screen_targets.cpp
}


namespace gowc::render {
void vertex_format_init(VertexFormat* f, u32 base_vertex);         // 0x216c04 (mesh.cpp)
// gs_packet.cpp: the frame tables and slot lists the GS packets come from
void frame_tables_nop();                                           // 0x1e54c4
void frame_table_clear(u8* tables, s32 group, s32 kind, s32 slot); // 0x1e54c8
void frame_tables_reset_counts(u8* tables);                        // 0x1e54fc
void slot_lists_nop();                                             // 0x1df754
void slot_list_clear(u8* lists, s32 row, s32 slot);                // 0x1df758
void slot_lists_reset_tail(u8* lists);                             // 0x1df780
void slot_list_each(u8* lists, s32 row, s32 slot);                 // 0x1df7c0
extern DrawList& g_gs_draw_list;                                   // 0x6583c0 = R+0xf4948 (gs_packet.cpp)
extern ps3std::vector<be<u32>>& g_gs_packet_handles;               // 0x6983c8 = R+0x134950
extern u8 g_renderer_state[0x134980];                              // 0x563a78

be<u32> g_draw_in_frame;      // @gow1 006d2134 set while the draw system's frame runs
be<u32> g_draw_search_runs;   // @gow1 00811e00 set: the frame finds its runs by searching (never set)
}  // namespace gowc::render

namespace gowc::boot {
void loading_frame();            // 0xa2298 (legal_screen.cpp)
u32 loading_frames_off();      // 0xa224c (main.cpp)
}

namespace gowc::render {

// ==== the VU microcode table: render/microcode.cpp




// ==== render state commands: small objects linked into the draw rings by priority


void screen_fill(const be<f32>* color);


// @gow1 001423fc  a clear of the targets: the colour unless keep_color, depth unless keep_depth (a
// pending command first drops its pending bit)
void render_state_cmd_apply(RenderCmd* self, View*) {
    auto* c = static_cast<RenderStateCmd*>(self);
    if (c->vt->pending(c) != 0) c->flags = u32(c->flags) & ~2u;
    u32 what = u32(c->keep_color) == 0 ? 1 : 0;
    if (u32(c->keep_depth) == 0) what |= 2;
    gfx_clear(g_gfx.get(), what, 0, 1.0f, 0, 0);
}

// @gow1 001424b0  the screen fade colour as a full-screen fill: a pending command fills with the fade
// colour and resets it to (-1, -1, -1, -1); otherwise white with alpha 0
void render_fade_cmd_apply(RenderCmd* self, View*) {
    if (self->vt->pending(self) != 0) {
        auto* fade = reinterpret_cast<be<f32>*>(g_00563a08);
        screen_fill(fade);
        self->flags = u32(self->flags) & ~2u;
        fade[3] = -1.0f;
        fade[0] = -1.0f;
        fade[1] = -1.0f;
        fade[2] = -1.0f;
        return;
    }
    be<f32> color[4];
    color[2] = 1.0f;
    *reinterpret_cast<be<u32>*>(&color[3]) = 0;
    color[0] = 1.0f;
    color[1] = 1.0f;
    screen_fill(color);
}



// @gow1 001506bc  a full-screen fill in 'color' (r, g, b, a): when the selected size set is not the full
// screen, the screen is cleared to black first; then the quad over the selected size with the fill
// shader (R+0x30568, its colour at R+0x34654)
void screen_fill(const be<f32>* color) {
    Gfx* g = g_gfx.get();
    const u32 sel = g->_034;
    if (u32(g->layout.width) != u32((&g->layout.width)[sel]) ||
        u32(g->layout.height) != u32((&g->layout.height)[sel])) {
        RenderTargets screen;
        screen.color[0] = nullptr;
        screen.color[1] = nullptr;
        screen.color[2] = nullptr;
        screen.color[3] = nullptr;
        screen.depth = nullptr;
        screen.zmin = 0.0f;
        screen.zmax = 1.0f;
        screen.viewport_mode = 1;
        screen.scissor_inset = 0;
        gfx_set_targets(g, &screen);
        gfx_clear(g_gfx.get(), 1, 0, 1.0f, 0, 0);
    }
    RenderTargets sized;
    sized.color[0] = nullptr;
    sized.color[1] = nullptr;
    sized.color[2] = nullptr;
    sized.color[3] = nullptr;
    sized.depth = nullptr;
    sized.zmin = 0.0f;
    sized.zmax = 1.0f;
    sized.viewport_mode = 2;
    sized.scissor_inset = 0;
    gfx_set_targets(g_gfx.get(), &sized);
    auto* fill = reinterpret_cast<be<f32>*>(g_renderer_state + 0x34654);
    fill[3] = f32(color[3]);
    fill[2] = f32(color[2]);
    fill[1] = f32(color[1]);
    fill[0] = f32(color[0]);
    draw_with_shader(reinterpret_cast<bep<DrawContext>*>(g_renderer_state + 0x34664)->get(),
                     reinterpret_cast<Shader*>(g_renderer_state + 0x30568));
}

// ==== the draw system

struct DrawSystem : engine::System {
    engine::ObjLink rings[5][8];   // 0x2c
};
GOWC_SIZE(DrawSystem, 0x16c);


namespace {

// @gow1 0019acb8 @gow2-twin 00291780  the active commands of ring [group][slot] that share a bit with 'mask', applied for 'view'
void draw_ring_apply(DrawSystem* s, View* view, u32 mask, u32 group, u32 slot) {
    auto* ring = &s->rings[0][0] + (group * 8 + slot);
    for (engine::ObjLink* l = ring->next.get(); l != ring; l = l->next.get()) {
        auto* c = l ? reinterpret_cast<RenderCmd*>(reinterpret_cast<u8*>(l) - 4) : nullptr;
        if ((mask & u32(c->mask)) == 0) continue;
        if ((u32(c->flags) & 1) == 0) continue;
        c->vt->apply(c, view);
    }
}

// a link of the viewport list 0x6a0fe4
struct ViewportLink {
    bep<ViewportLink> next;   // 0x00
    bep<ViewportLink> prev;   // 0x04
    bep<View> view;           // 0x08
};

// @gow1 0019b644  ring [group][slot] for every viewport with a camera (when the viewports are in use),
// then for the main view, each with the mask cut to the view's bits
void draw_rings_for_views(DrawSystem* s, u32 group, u32 slot, u32 mask) {
    if (u32(g_video._4c) == 0) return;
    auto* head = reinterpret_cast<ViewportLink*>(g_006a0fe4);
    for (ViewportLink* l = head->next.get(); l != head; l = l->next.get()) {
        View* v = l->view.get();
        if (u32(v->_3a8) == 0) continue;
        auto* cams = reinterpret_cast<ViewLink*>(&v->cameras);
        ViewLink* first = v->cameras.next.get();
        if (first == cams || !first->camera) continue;
        const u32 m = mask & u32(v->_3b0);
        if (m != 0) draw_ring_apply(s, v, m, group, slot);
    }
    View* main = ptr<View>(u32(g_006a24ac));
    if (u32(main->_3a8) == 0) return;
    const u32 m = mask & u32(main->_3b0);
    if (m == 0) return;
    draw_ring_apply(s, main, m, group, slot);
}

}  // namespace

// a pass list: two halves of 8 words, then 2x2 buffers of 0x400 words
struct PassBuffer {
    be<u32> capacity;   // 0x400
    be<u32> words;
};
struct PassList;
struct PassListVt {
    void (*nop)(PassList* self);                          // 0x00
    void (*note)(PassList* self, u32 group, u32 kind, u32 row, u32 x);              // 0x04
    void (*flush)(PassList* self, u32 group, u32 half);   // 0x08
    void (*reset)(PassList* self);                        // 0x0c
    void (*draw)(PassList* self, u32 group, u32 kind, u32 slot, u32 variant);       // 0x10
};
struct PassList {
    bep<const PassListVt> vt;   // 0x00
    be<u32> used[2][8];         // 0x04 per group: [0] half 0, [1..4] half 1
    PassBuffer bufs[2][2];      // 0x44
};
GOWC_SIZE(PassList, 0x64);

}  // namespace gowc::render

namespace gowc::render {   // the pass lists' other slots (draw_passes_b.cpp)
void pass_list_slot_note(PassList* p, u32 group, u32 kind, u32 row, u32 x);          // 0x1a1294 / 0x19f608
void pass_list_slot_clear(PassList* p, u32 group, u32 half);                          // 0x1a15f4 / 0x19f64c
void pass_list_slot_a_flush(PassList* p, u32 group, u32 kind, u32 slot, u32 variant); // 0x1a16b8
void pass_list_slot_b_flush(PassList* p, u32 group, u32 kind, u32 slot, u32 variant); // 0x19f710
}

namespace gowc::render {

namespace {
// @gow1 001a1290  @gow1 0019f604 @gow2-twin 00296f24
void pass_list_nop(PassList*) {}
// @gow1 001a129c @gow2-twin 002be7fc  @gow1 0019f610 @gow2-twin 00296f30  both groups' words cleared
void pass_list_reset(PassList* p) {
    for (u32 g = 0; g < 2; ++g)
        for (u32 i = 0; i < 8; ++i) p->used[g][i] = 0u;
}
const PassListVt k_pass_list_a_vt = {pass_list_nop, pass_list_slot_note, pass_list_slot_clear, pass_list_reset, pass_list_slot_a_flush};   // @gow1 004d6028
const PassListVt k_pass_list_b_vt = {pass_list_nop, pass_list_slot_note, pass_list_slot_clear, pass_list_reset, pass_list_slot_b_flush};   // @gow1 004d6008

PassList* pass_list_make(const PassListVt* vt) {
    auto* p = static_cast<PassList*>(mem::alloc(sizeof(PassList)));
    for (auto& half : p->used)
        for (auto& w : half) w = 0u;
    for (auto& row : p->bufs)
        for (auto& b : row) {
            b.capacity = 0x400;
            auto* words = static_cast<be<u32>*>(mem::alloc(0x1000));
            for (int i = 0; i < 0x400; ++i) words[i] = 0u;
            b.words = addr_of(words);
        }
    p->vt = vt;
    return p;
}

PassList* pass_list_a() { return ptr<PassList>(u32(g_006a249c)); }
PassList* pass_list_b() { return ptr<PassList>(u32(g_006a24a0)); }
u8* frame_tables() { return ptr<u8>(u32(g_006a24a4)); }
u8* slot_lists() { return ptr<u8>(u32(g_006a24a8)); }
u32 table_count(u32 group, u32 kind, u32 slot) {
    return *reinterpret_cast<be<u32>*>(frame_tables() + s32(kind * 0x1c + group * 0x8c) + slot * 4);
}


RenderStateCmd* new_state_cmd() {
    return static_cast<RenderStateCmd*>(mem::heap_alloc(mem::heap_current(), 0x30, 0x10));
}

// @gow1 0019b2d0  one kind of a group's frame tables: kind 4 first walks slot list 4 (when it has
// objects), then a GS packet per filled slot (the mask is not used)
void draw_build_kind(DrawSystem*, u32 group, u32 kind, u32 /*mask*/) {
    if (kind == 4 && *reinterpret_cast<be<u32>*>(slot_lists() + s32(group * 0x14) + 0x60) != 0u)
        slot_list_each(slot_lists(), s32(group), 4);
    for (u32 slot = 0; slot < 7; ++slot)
        if (table_count(group, kind, slot) != 0) gs_packet_build(frame_tables(), group, kind, slot);
}

// @gow1 0019aeb8  a group's pass lists flushed (half 0 when its word is set, half 1 when any of the next
// four are), then its frame tables and slot lists emptied
void draw_flush_group(DrawSystem*, u32 group) {
    PassList* a = pass_list_a();
    if (u32(a->used[group][0]) != 0) a->vt->flush(a, group, 0);
    if (u32(a->used[group][1]) != 0 || u32(a->used[group][2]) != 0 || u32(a->used[group][4]) != 0 ||
        u32(a->used[group][3]) != 0)
        a->vt->flush(a, group, 1);
    PassList* b = pass_list_b();
    if (u32(b->used[group][0]) != 0) b->vt->flush(b, group, 0);
    if (u32(b->used[group][1]) != 0 || u32(b->used[group][2]) != 0 || u32(b->used[group][4]) != 0 ||
        u32(b->used[group][3]) != 0)
        b->vt->flush(b, group, 1);
    for (u32 kind = 0; kind < 5; ++kind)
        for (u32 slot = 0; slot < 7; ++slot)
            if (table_count(group, kind, slot) != 0)
                frame_table_clear(frame_tables(), s32(group), s32(kind), s32(slot));
    for (u32 row = 0; row < 5; ++row)
        if (*reinterpret_cast<be<u32>*>(slot_lists() + s32((group * 5 + row) << 2) + 0x50) != 0u)
            slot_list_clear(slot_lists(), s32(group), s32(row));
}

// draw_gs_state_packet 0x19b4f8: src/engine/render/frame_tables.cpp

// @gow1 0019facc
void draw_frame_end_nop(u32) {}

}  // namespace

// ==== the frame's draw (0x154024)

DrawList& frame_draw_list() { return *reinterpret_cast<DrawList*>(g_renderer_state + 0xb4940); }   // 0x6183b8

namespace {

// the runs of the sorted frame list: per group, kind (0..4) and slot (0..7) the entries [a0, a1) without
// key bit 59 and [b0, b1) with it. The walk indexes kind * 8 + the key's 4-bit slot field, as the PS3
// does (a slot past 7 lands in the next kind, or past the table: the spare rows here)
struct EntryRun {
    s32 a0, a1, b0, b1;
};
constexpr u32 kRunsPerGroup = 5 * 8;
struct FrameRuns {
    EntryRun run[2 * kRunsPerGroup + 32];
    EntryRun& at(u32 group, u32 kind, u32 slot) { return run[group * kRunsPerGroup + kind * 8 + slot]; }
};

u32 key_group(u64 key) { return u32(key >> 63); }
u32 key_kind(u64 key) { return u32(key >> 60) & 7; }
u32 key_slot(u64 key) { return u32(key >> 55) & 0xf; }
bool key_second(u64 key) { return (key >> 59) & 1; }
constexpr u64 kKeyRunMask = 0xff80000000000000ull;   // group, kind, bit 59, slot

bool key_is(u64 key, u32 group, u32 kind, u32 slot) {
    return key_group(key) == group && key_kind(key) == kind && key_slot(key) == slot;
}

// one group's runs by walking the sorted list once: every entry starts or continues the run of its
// top 9 key bits
void runs_scan(FrameRuns& r, u32 group, const DrawList& list) {
    for (u32 k = 0; k < 5; ++k)
        for (u32 s = 0; s < 8; ++s) r.at(group, k, s) = {-1, -1, -1, -1};
    s32 i = 0;
    while (i < s32(u32(list.count))) {
        const u64 key = list.entries[i].key;
        if (key_group(key) != group) {
            ++i;
            continue;
        }
        s32 end = i + 1;
        while (end < s32(u32(list.count)) && (u64(list.entries[end].key) & kKeyRunMask) == (key & kKeyRunMask))
            ++end;
        EntryRun& e = r.at(group, key_kind(key), key_slot(key));
        if (!key_second(key)) {
            e.a0 = i;
            e.a1 = end;
        } else {
            e.b0 = i;
            e.b1 = end;
        }
        i = end;
    }
}

// the first entry of (group, kind, slot) with bit 59 equal to 'second', and the end of its run
// (both the count when none)
void run_search(const DrawList& list, u32 group, u32 kind, u32 slot, bool second, s32& first, s32& end) {
    const s32 n = s32(u32(list.count));
    first = n;
    end = n;
    s32 i = 0;
    for (; i < n; ++i) {
        const u64 key = list.entries[i].key;
        if (key_is(key, group, kind, slot) && key_second(key) == second) break;
    }
    if (i >= n) return;
    first = i;
    for (; i < n; ++i) {
        const u64 key = list.entries[i].key;
        if (!key_is(key, group, kind, slot) || key_second(key) != second) {
            end = i;
            return;
        }
    }
}

// one group's runs by searching the list for each kind and slot (g_draw_search_runs set)
void runs_search(FrameRuns& r, u32 group, const DrawList& list) {
    for (u32 k = 0; k < 5; ++k)
        for (u32 s = 0; s < 8; ++s) {
            EntryRun& e = r.at(group, k, s);
            run_search(list, group, k, s, false, e.a0, e.a1);
            run_search(list, group, k, s, true, e.b0, e.b1);
        }
}

void draw_range(s32 first, s32 end) {
    if (first != end) draw_entries(g_draw_context.get(), frame_draw_list().entries, first, end, 0, nullptr);
}
void draw_a(const EntryRun& e) { draw_range(e.a0, e.a1); }
void draw_b(const EntryRun& e) { draw_range(e.b0, e.b1); }
// every slot's first runs, then every slot's second runs
void draw_kind(FrameRuns& r, u32 group, u32 kind) {
    for (u32 s = 0; s < 8; ++s) draw_a(r.at(group, kind, s));
    for (u32 s = 0; s < 8; ++s) draw_b(r.at(group, kind, s));
}

RenderTargets targets(Texture* c0, Texture* c1, Texture* depth, u32 viewport_mode) {
    RenderTargets t;
    t.color[0] = c0;
    t.color[1] = c1;
    t.color[2] = nullptr;
    t.color[3] = nullptr;
    t.depth = depth;
    t.zmin = 0.0f;
    t.zmax = 1.0f;
    t.viewport_mode = viewport_mode;
    t.scissor_inset = 0;
    return t;
}

Texture* rs_texture(u32 off) { return reinterpret_cast<bep<Texture>*>(g_renderer_state + off)->get(); }
RenderCmd* cmd(const be<u32>& g) { return ptr<RenderCmd>(u32(g)); }

// the frame's stencil commands (each left out when the command buffer cannot make room, as libgcm's
// inline writers do)
bool gcm_room(u32 words) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (ctx->end.get() < ctx->current.get() + words) return ctx->callback(ctx, words) == 0;
    return true;
}
void stencil_test(u32 enable) {
    if (gcm_room(2)) gcm::method1_unsafe(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_STENCIL_TEST_ENABLE, enable);
}
void method3_room(u32 method, u32 a, u32 b, u32 c) {
    if (!gcm_room(4)) return;
    be<u32>* p = gcm::cur(gCellGcmCurrentContext.get());
    p[0] = CELL_GCM_METHOD(method, 3);
    p[1] = a;
    p[2] = b;
    p[3] = c;
    gcm::advance(gCellGcmCurrentContext.get(), p + 4);
}
void stencil_func(u32 func, u32 ref, u32 mask) { method3_room(CELL_GCM_NV4097_SET_STENCIL_FUNC, func, ref, mask); }
void stencil_op(u32 op) { method3_room(CELL_GCM_NV4097_SET_STENCIL_OP_FAIL, op, op, op); }

}  // namespace

// ==== the frame's debug lines: debug_lines_flush (GOW1 0x14f158 / GOW2 0x24208c) moved to
// src/engine/render/debug_lines.cpp (GOW2 shares it)

// ==== the volume pass (0x153650): two lists of closed volumes counted into stencil with two-sided
// stencil (back faces increment, front faces decrement, depth tested, no depth writes, colour added),
// then the fill shader R+0x30610 over the screen where the count is above 0x80, blended by destination
// alpha
namespace {

void method1_room(u32 method, u32 value) {
    if (gcm_room(2)) gcm::method1_unsafe(gCellGcmCurrentContext.get(), method, value);
}
// the blend writes made unconditionally after one room check of 5 words (as the PS3 does)
void blend_on_room(u32 sfactor, u32 dfactor) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (ctx->end.get() < ctx->current.get() + 5) ctx->callback(ctx, 5);
    be<u32>* p = gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_BLEND_ENABLE, 1);
    p[1] = 1;
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_BLEND_FUNC_SFACTOR, 2);
    p[3] = sfactor;
    p[4] = dfactor;
    gcm::advance(ctx, p + 5);
}

DrawList* rs_list(u32 off) { return reinterpret_cast<DrawList*>(g_renderer_state + off); }

}  // namespace

// @gow1 00153650  (nothing when both lists are empty; both are emptied after)
void volume_pass() {
    DrawList* outer = rs_list(0x348b0);
    DrawList* inner = rs_list(0x748b8);
    if (u32(inner->count) == 0 && u32(outer->count) == 0) return;
    method1_room(CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, 1);
    method1_room(CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
    method1_room(CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
    method1_room(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);   // add
    blend_on_room(0x10001, 0x10001);                                  // one, one
    stencil_test(1);
    stencil_func(0x207, 1, 0xff);                                     // always
    method3_room(CELL_GCM_NV4097_SET_STENCIL_OP_FAIL, 0x1e00, 0x8508, 0x1e00);   // keep, decrement wrap on depth fail
    method1_room(CELL_GCM_NV4097_SET_TWO_SIDED_STENCIL_TEST_ENABLE, 1);
    method3_room(CELL_GCM_NV4097_SET_BACK_STENCIL_FUNC, 0x207, 1, 0xff);
    method3_room(CELL_GCM_NV4097_SET_BACK_STENCIL_OP_FAIL, 0x1e00, 0x8507, 0x1e00);   // increment wrap
    SceneView v;
    view_construct(&v);
    draw_context_draw_list(g_draw_context.get(), &v, outer, 0, reinterpret_cast<Shader*>(g_renderer_state + 0xb48c0));
    draw_context_draw_list(g_draw_context.get(), &v, inner, 0, reinterpret_cast<Shader*>(g_renderer_state + 0x306b8));
    method1_room(CELL_GCM_NV4097_SET_TWO_SIDED_STENCIL_TEST_ENABLE, 0);
    stencil_func(0x204, 0x80, 0xff);                                  // greater
    method3_room(CELL_GCM_NV4097_SET_STENCIL_OP_FAIL, 0x1e00, 0x1e00, 0);   // keep, keep, zero
    method1_room(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x800b800b);   // reverse subtract
    blend_on_room(0x3050305, 0x10001);                                // one minus destination alpha, one
    *reinterpret_cast<be<u32>*>(g_renderer_state + 0x345f0) = 1;
    draw_with_shader(g_draw_context.get(), reinterpret_cast<Shader*>(g_renderer_state + 0x30610));
    stencil_test(0);
    inner->count = 0;
    outer->count = 0;
    view_destruct(&v);
}

// ==== the resolve pass (0x14e2d4): the antialiased scene drawn onto the bound targets with the resolve
// shader (R+0x30008), as one full-screen strip or, under the light target's split, a strip per band

namespace {

// a vertex of the resolve strip (0x24 bytes)
struct ResolveVertex {
    be<f32> pos[3];     // 0x00 clip x, y, z
    be<f32> color[4];   // 0x0c
    be<f32> uv[2];      // 0x1c
};
static_assert(sizeof(ResolveVertex) == 0x24);

void resolve_vertex(ResolveVertex* v, f32 x, f32 y, f32 z, const be<f32>* color, f32 u, f32 t) {
    v->pos[0] = x;
    v->pos[1] = y;
    v->pos[2] = z;
    v->color[0] = f32(color[0]);
    v->color[1] = f32(color[1]);
    v->color[2] = f32(color[2]);
    v->color[3] = f32(color[3]);
    v->uv[0] = u;
    v->uv[1] = t;
}

// the colour a fraction f of the way from colour a to colour b (4 floats each)
void band_lerp(be<f32>* out, const be<f32>* a, const be<f32>* b, f32 f) {
    for (int i = 0; i < 4; ++i) out[i] = std::fmaf(f32(b[i]) - f32(a[i]), f, f32(a[i]));
}
void band_copy(be<f32>* out, const be<f32>* c) {
    for (int i = 0; i < 4; ++i) out[i] = f32(c[i]);
}

}  // namespace

// @gow1 00146b58  the vertical gradient seen by the viewport's camera: a gradient of three colours
// (color[0..3], [4..7], [8..11]) at three heights key[0] <= key[1] <= key[2] (0..1 from straight down to
// straight up; clamped outside), cut to the part the camera sees (its pitch -+ half its view angle).
// The bands: the screen's top, each key on the screen, the screen's bottom; band_at their positions down
// the screen (0 top, 1 bottom), band_color their colours. Returns the band count (2..5).
s32 sky_bands(void* viewport, const be<f32>* color, be<f32>* band_color, const be<f32>* key, be<f32>* band_at) {
    // the viewport's cameras (a list at +0x360; the camera at +8 of each node)
    const u32 cams = addr_of(viewport) + 0x360;
    auto first_cam = [cams]() -> engine::WorldNode* {
        const u32 next = u32(*ptr<be<u32>>(cams));
        if (next == cams) return nullptr;
        return ptr<engine::WorldNode>(u32(*ptr<be<u32>>(next + 8)));
    };
    engine::WorldNode* cam = first_cam();
    const engine::Mat4* m = &cam->local;
    if (s16(cam->joint) != -1) {
        if (u64(cam->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(cam, engine::g_xform_stamp);
        m = &cam->world;
    }
    const engine::Mat4 world = *m;
    const f32 pitch = std::fabs(math::acos_poly(world.m[9]));   // the look's angle from straight down
    const f32 fov = *reinterpret_cast<const be<f32>*>(reinterpret_cast<const u8*>(first_cam()) + 0xf8);
    const f32 half = ((1.0f / gfx_aspect(g_gfx.get())) * fov) * 0.5f;
    const f32 top = (half + pitch) / -3.1415920f + 1.0f;
    const f32 bottom = (pitch - half) / -3.1415920f + 1.0f;
    const be<f32>* c0 = color;
    const be<f32>* c1 = color + 4;
    const be<f32>* c2 = color + 8;
    const f32 k0 = key[0];
    band_at[0] = 0.0f;
    s32 n;
    if (!(top >= k0)) {   // the top above the first key
        band_copy(band_color + 4, c0);
        band_copy(band_color, c0);
        n = 2;
        if (!(bottom < key[0])) {
            const f32 span = bottom - top;
            band_at[1] = (f32(key[0]) - top) / span;
            if (bottom < key[1]) {
                band_lerp(band_color + 8, c0, c1, (bottom - f32(key[0])) / (f32(key[1]) - f32(key[0])));
                n = 3;
            } else {
                band_copy(band_color + 8, c1);
                band_at[2] = (f32(key[1]) - top) / span;
                if (bottom >= key[2]) {
                    band_at[3] = (f32(key[2]) - top) / span;
                    band_copy(band_color + 16, c2);
                    band_copy(band_color + 12, c2);
                    n = 5;
                } else {
                    band_lerp(band_color + 12, c1, c2, (bottom - f32(key[1])) / (f32(key[2]) - f32(key[1])));
                    n = 4;
                }
            }
        }
    } else if (!(bottom > key[2])) {   // the bottom at or above the last key
        const f32 k1 = key[1];
        if (top > k1) {
            band_lerp(band_color, c1, c2, (top - k1) / (f32(key[2]) - k1));
            band_lerp(band_color + 4, c1, c2, (bottom - f32(key[1])) / (f32(key[2]) - f32(key[1])));
            n = 2;
        } else if (bottom >= k1) {
            band_lerp(band_color, c0, c1, (top - k0) / (k1 - k0));
            band_at[1] = (f32(key[1]) - top) / (bottom - top);
            band_copy(band_color + 4, c1);
            band_lerp(band_color + 8, c1, c2, (bottom - f32(key[1])) / (f32(key[2]) - f32(key[1])));
            n = 3;
        } else {
            band_lerp(band_color, c0, c1, (top - k0) / (k1 - k0));
            band_lerp(band_color + 4, c0, c1, (bottom - f32(key[0])) / (f32(key[1]) - f32(key[0])));
            n = 2;
        }
    } else {   // the bottom below the last key
        const f32 k1 = key[1];
        const f32 k2 = key[2];
        if (top <= k1) {
            band_lerp(band_color, c0, c1, (top - k0) / (k1 - k0));
            const f32 span = bottom - top;
            band_at[1] = (f32(key[1]) - top) / span;
            band_copy(band_color + 4, c1);
            band_copy(band_color + 12, c2);
            band_copy(band_color + 8, c2);
            band_at[2] = (f32(key[2]) - top) / span;
            n = 4;
        } else if (top <= k2) {
            band_lerp(band_color, c1, c2, (top - k1) / (k2 - k1));
            band_at[1] = (f32(key[2]) - top) / (bottom - top);
            band_copy(band_color + 8, c2);
            band_copy(band_color + 4, c2);
            n = 3;
        } else {
            band_copy(band_color + 4, c2);
            band_copy(band_color, c2);
            n = 2;
        }
    }
    band_at[n - 1] = 1.0f;
    return n;
}

// (external: render_passes.cpp uses it too)

// @gow1 0014ddbc  the strip: corner texture coordinates u[0..3] / v[0..3] (top left, bottom left, top
// right, bottom right) and one colour for every vertex, at depth z. 'split' (the light target's) cuts
// the screen into horizontal bands (sky_bands 0x146b58 gives each band's position and colour), two vertices each.
void resolve_strip(Shader* shader, u32 split, const be<f32>* u, const be<f32>* v, void* split_arg,
                   const be<f32>* color, f32 z) {
    VertexBuffer vb;
    skin_init(&vb.block);
    VertexFormat format;
    vertex_format_init(&format, 0);
    s32 vertices;
    if (split == 0) {
        vertices = 4;
        auto* p = reinterpret_cast<ResolveVertex*>(vertex_buffer_alloc(&vb, 0x24, 4));
        resolve_vertex(&p[0], -1.0f, 1.0f, z, color, u[0], v[0]);
        resolve_vertex(&p[1], 1.0f, 1.0f, z, color, u[2], v[2]);
        resolve_vertex(&p[2], -1.0f, -1.0f, z, color, u[1], v[1]);
        resolve_vertex(&p[3], 1.0f, -1.0f, z, color, u[3], v[3]);
    } else {
        const f32 u0 = u[0], u2 = u[2], v0 = v[0], v2 = v[2];
        const f32 du_left = f32(u[1]) - u0, du_right = f32(u[3]) - u2;
        const f32 dv_left = f32(v[1]) - v0, dv_right = f32(v[3]) - v2;
        be<f32> band_at[5];          // sp+0x88: each band's position down the screen (0..1)
        be<f32> band_color[20];      // sp+0x9c: each band's colour
        const s32 bands = sky_bands(engine::find_named("The_Viewport"), color, band_color, static_cast<const be<f32>*>(split_arg), band_at);
        vertices = bands * 2;
        auto* p = reinterpret_cast<ResolveVertex*>(vertex_buffer_alloc(&vb, 0x24, vertices));
        for (s32 i = 0; i < bands; ++i, p += 2) {
            const f32 t = band_at[i];
            const f32 y = -((t + t) - 1.0f);
            const be<f32>* c = &band_color[i * 4];
            resolve_vertex(&p[0], -1.0f, y, z, c, std::fmaf(du_left, t, u0), std::fmaf(dv_left, t, v0));
            resolve_vertex(&p[1], 1.0f, y, z, c, std::fmaf(du_right, t, u2), std::fmaf(dv_right, t, v2));
        }
    }
    vertex_format_set_stream(&format, 0, 0, 0x24, 1, &vb);      // position: float3
    vertex_format_set_stream(&format, 2, 0xc, 0x24, 2, &vb);    // colour: float4
    vertex_format_set_stream(&format, 5, 0x1c, 0x24, 0, &vb);   // texcoord: float2
    shader->vt->slot_1c(shader, 0);
    shader->vt->slot_14(shader);
    u8 map[0x0c];   // streams: attribute 0 <- 0, 3 <- 2, 8 <- 5; attributes 0, 3 and 8 read
    *reinterpret_cast<be<u64>*>(map) = 0x500002000ull;
    *reinterpret_cast<be<u16>*>(map + 8) = 0x109;
    gfx_bind_vertex_streams(g_gfx.get(), map, &format, 0x500002000ull, 0);
    gfx_forget_vertex_streams(g_gfx.get());
    gfx_draw_bound_arrays(g_gfx.get(), 1, 0, u32(vertices) & ~1u);
    shader->vt->slot_18(shader);
    vertex_buffer_release(&vb);
}



// @gow1 001508a4  a quad (a strip of four vertices) with `shader`: corner positions pos[0..7] (x, y; depth
// 0), texture coordinates uv[0..7] and one colour for all four (the movie player's frame)
void draw_quad(Shader* shader, const be<f32>* pos, const be<f32>* uv, const be<f32>* color) {
    VertexBuffer vb;
    skin_init(&vb.block);
    VertexFormat format;
    vertex_format_init(&format, 0);
    auto* p = reinterpret_cast<ResolveVertex*>(vertex_buffer_alloc(&vb, 0x24, 4));
    for (int i = 0; i < 4; ++i)
        resolve_vertex(&p[i], pos[i * 2], pos[i * 2 + 1], 0.0f, color, uv[i * 2], uv[i * 2 + 1]);
    vertex_format_set_stream(&format, 0, 0, 0x24, 1, &vb);
    vertex_format_set_stream(&format, 2, 0xc, 0x24, 2, &vb);
    vertex_format_set_stream(&format, 5, 0x1c, 0x24, 0, &vb);
    shader->vt->slot_1c(shader, 0);
    shader->vt->slot_14(shader);
    u8 map[0x0c];   // as resolve_strip's
    *reinterpret_cast<be<u64>*>(map) = 0x500002000ull;
    *reinterpret_cast<be<u16>*>(map + 8) = 0x109;
    gfx_bind_vertex_streams(g_gfx.get(), map, &format, 0x500002000ull, 0);
    gfx_forget_vertex_streams(g_gfx.get());
    gfx_draw_bound_arrays(g_gfx.get(), 1, 0, 4);
    shader->vt->slot_18(shader);
    vertex_buffer_release(&vb);
}

namespace {

// the light target's object (0x563a1c +0xf8): its colour first
struct LightTargetState {
    be<f32> color[4];   // 0x00
    u8 _10[0x28];
    be<s32> level;      // 0x38 -1: off
    u8 _3c[0x10];
    u8 split[0x38];     // 0x4c what the bands are cut by
    be<u32> flags;      // 0x84 bit 1: split the screen
};
GOWC_OFFSET(LightTargetState, level, 0x38);
GOWC_OFFSET(LightTargetState, flags, 0x84);

}  // namespace

// @gow1 00151c84  the light target's fog layer: the layer texture's surface (+0x70; else the default
// texture) as the fog shader's scene (R+0x346c4), the main colour target and depth bound, blending by mode
// (0: one, one minus source alpha; 1: added; 2: reverse subtracted; others leave it), then the strip with
// the fog shader (R+0x30370) with the set's three colours, their r, g, b doubled (split by the layered
// floats when `layered`)
void fog_layer_draw(void* texture, u32 layered, s32 mode, const be<f32>* u, const be<f32>* v,
                    const be<f32>* layers, const void* light_set) {
    auto* surface = reinterpret_cast<bep<Texture>*>(g_renderer_state + 0x346c4);
    if (!texture) *surface = gfx_default_texture(g_gfx.get());
    else *surface = *reinterpret_cast<bep<Texture>*>(static_cast<u8*>(texture) + 0x70);
    RenderTargets main_target = targets(rs_texture(0x30768), nullptr, rs_texture(0x3076c), 0);
    gfx_set_targets(g_gfx.get(), &main_target);
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (mode == 1) {
        if (gcm_room(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);
        blend_on_room(1, 1);
    } else if (mode == 2) {
        if (gcm_room(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x800b800b);
        blend_on_room(1, 1);
    } else if (mode == 0) {
        if (gcm_room(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);
        blend_on_room(1, 0x303);
    }
    be<f32> colors[12];   // sp+0x94: colour, vec_10, vec_20
    const auto* src = static_cast<const be<f32>*>(light_set);
    for (int i = 0; i < 12; ++i) colors[i] = f32(src[i]);
    for (int i = 0; i < 3; ++i) {
        be<f32>* c = &colors[i * 4];
        c[0] = f32(c[0]) + f32(c[0]);
        c[1] = f32(c[1]) + f32(c[1]);
        c[2] = f32(c[2]) + f32(c[2]);
    }
    resolve_strip(reinterpret_cast<Shader*>(g_renderer_state + 0x30370), layered & 0xff, u, v,
                  const_cast<be<f32>*>(layers), colors, 0.0f);
}

// resolve_bind (GOW1 0x15339c / GOW2 0x2475b8), resolve_constants (0x14e7f8 / 0x2415d0), level_unloaded_nop
// (0x14d3f8 / 0x23fb98), fade_bind (0x15257c / 0x2454ec) and fade_constants (0x151034 / 0x2439ec) moved to
// src/engine/render/screen_passes.cpp (GOW2 shares them)

// @gow1 0014e2d4  the resolve: depth test on (less or equal), the resolve shader's inputs (the scene's
// colour and depth targets, a flag, the quarter / half / three-quarter texel sizes of the selected size)
// and the strip, coloured and split by the light target when there is one
void resolve_pass(Texture* color, Texture* depth, u8 flag) {
    if (gcm_room(2)) gcm::method1_unsafe(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, 1);
    if (gcm_room(2)) gcm::method1_unsafe(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_DEPTH_FUNC, 0x203);
    u8* r = g_renderer_state;
    r[0x30838] = flag;
    *reinterpret_cast<bep<Texture>*>(r + 0x3083c) = color;
    *reinterpret_cast<bep<Texture>*>(r + 0x30840) = depth;
    Gfx* g = g_gfx.get();
    const u32 sel = g->_034;
    const f32 w = f32(s32(u32((&g->layout.width)[sel])));
    const f32 h = f32(s32(u32((&g->layout.height)[sel])));
    be<f32> u[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    be<f32> v[4] = {0.0f, 1.0f, 0.0f, 1.0f};
    auto texel = [r](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(r + off); };
    texel(0x30850) = 1.0f / w;
    texel(0x30844) = 0.25f / w;
    texel(0x3085c) = 0.75f / h;
    texel(0x3084c) = 0.75f / w;
    texel(0x30858) = 0.5f / h;
    texel(0x30848) = 0.5f / w;
    texel(0x30860) = 1.0f / h;
    texel(0x30854) = 0.25f / h;
    auto* shader = reinterpret_cast<Shader*>(r + 0x30008);
    if (u32(g_00563a1c) != 0) {
        auto* lt = ptr<LightTargetState>(*ptr<be<u32>>(u32(g_00563a1c) + 0xf8));
        const s32 level = lt->level;
        r[0x30864] = level != -1 ? 1 : 0;
        g_0052b220 = f32(level) * 0.0078125f;
        const u32 split = (u32(lt->flags) >> 1) & 1;
        resolve_strip(shader, split, u, v, split ? lt->split : nullptr, lt->color, 0.0f);
        return;
    }
    be<f32> white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    resolve_strip(shader, 0, u, v, nullptr, white, 0.0f);
}

// @gow1 00154024  the frame's draw: the GS packets of the frame (g_gs_draw_list) sorted into the frame
// list, split into runs by group / kind / slot and drawn pass by pass: group 1 kind 0 marks the stencil
// (when it has entries) and group 0 kind 2 draws outside the marks, then the scene kinds 1, 0 and 2 into
// the antialiased scene target, the resolve and post passes (0x14e2d4) into the main colour target,
// 0x153650, the late slots of kind 2 (the draw rings of group 2 slot 5 after slot 5), kinds 3 and 4, the
// fade, then the debug lines and text onto the screen. The packets' handles go back to the draw context.
void frame_draw(DrawSystem* sys) {
    if (g_renderer_state[0x30761] != 0) {   // the screen targets are to be recreated
        g_renderer_state[0x30761] = 0;
        recreate_screen_targets();
    }
    if (boot::loading_frames_off() == 0) {
        boot::loading_frame();
        return;
    }
    const u32 viewports = u32(g_video._4c);
    mem::heap_push(mem::g_heaps.bp.get());
    {
        CellGcmContextData* ctx = gCellGcmCurrentContext.get();
        cellGcmReserveMethodSize(ctx, 4);
        gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_STENCIL_MASK, 0xff);
        gcm::method1_unsafe(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_BACK_STENCIL_MASK, 0xff);
    }
    auto* viewport = static_cast<View*>(engine::find_named("The_Viewport"));
    draw_context_begin_frame(g_draw_context.get());
    u8& list_made = g_renderer_state[0xb4938];
    if (list_made == 0) list_made = 1;

    // the frame's packets sorted into the frame list
    DrawList& list = frame_draw_list();
    {
        DrawContext* dc = g_draw_context.get();
        list.count = 0;
        SceneView v;
        view_construct(&v);
        draw_view(dc, &v, g_gs_draw_list.entries, s32(u32(g_gs_draw_list.count)), &list);
        view_destruct(&v);
    }
    FrameRuns runs;
    for (u32 group = 0; group < 2; ++group) {
        if (u32(g_draw_search_runs) == 0) runs_scan(runs, group, list);
        else runs_search(runs, group, list);
    }

    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    {
        DrawContext* dc = g_draw_context.get();
        SceneView v;
        view_construct(&v);
        draw_context_set_view(dc, &v);   // (left pointing at the destroyed view, as on the PS3)
        view_destruct(&v);
    }
    RenderTargets aa_scene = targets(rs_texture(0x30764), nullptr, rs_texture(0x30770), 0);
    gfx_set_targets(g_gfx.get(), &aa_scene);

    bool marked = false;
    bool any_mark = false;
    for (u32 s = 0; s < 8 && !any_mark; ++s) {
        const EntryRun& e = runs.at(1, 0, s);
        any_mark = e.a0 != e.a1 || e.b0 != e.b1;
    }
    if (any_mark) {
        gfx_clear(g_gfx.get(), 7, 0xff000000, 1.0f, 0, 0);
        stencil_test(1);
        stencil_func(0x207, 0xff, 0xff);   // always
        stencil_op(0x1e01);                // replace
        g_007d92e0 = 1;
        draw_kind(runs, 1, 0);
        g_007d92e0 = 0;
        gfx_clear(g_gfx.get(), 3, 0xff000000, 1.0f, 0, 0);
        stencil_op(0x1e00);                // keep
        g_007d9468 = 0;
        stencil_func(0x205, 0, 0xff);      // not equal
        draw_kind(runs, 0, 2);
        stencil_func(0x202, 0, 0xff);      // equal
        marked = true;
    } else {
        RenderCmd* c = cmd(g_006a24c4);
        c->vt->apply(c, ptr<View>(u32(g_006a24ac)));
        g_007d9468 = 0;
    }
    draw_kind(runs, 1, 1);
    if (marked) stencil_test(0);
    if (RenderCmd* c = cmd(g_006a24c8); u32(c->flags) & 1) c->vt->apply(c, ptr<View>(u32(g_006a24ac)));
    g_007d92e0 = 1;
    g_007d9468 = 1;
    draw_kind(runs, 1, 0);
    g_007d92e0 = 0;
    draw_a(runs.at(1, 2, 0));
    draw_b(runs.at(1, 2, 0));
    g_007d9468 = 0;
    for (u32 s = 1; s < 8; ++s) draw_a(runs.at(1, 2, s));

    // the resolve: the main depth cleared (stencil 0x80), the post passes into the main colour target
    RenderTargets depth_only = targets(nullptr, nullptr, rs_texture(0x3076c), 0);
    g_007d9468 = 1;
    gfx_set_targets(g_gfx.get(), &depth_only);
    gfx_clear(g_gfx.get(), 6, 0xff000000, 1.0f, 0, 0x80);
    RenderTargets resolve = targets(rs_texture(0x30768), rs_texture(0x30774), rs_texture(0x3076c), 0);
    gfx_set_targets(g_gfx.get(), &resolve);
    resolve_pass(rs_texture(0x30764), rs_texture(0x30770), 0);
    g_007d9468 = 0;
    RenderTargets main_target = targets(rs_texture(0x30768), nullptr, rs_texture(0x3076c), 0);
    gfx_set_targets(g_gfx.get(), &main_target);
    volume_pass();
    for (u32 s = 1; s < 8; ++s) {
        draw_b(runs.at(1, 2, s));
        if (s == 5) draw_rings_for_views(sys, 2, 5, 0x40000055);
    }
    draw_kind(runs, 1, 3);
    if (viewports != 0)
        if (RenderCmd* c = cmd(g_006a24cc); u32(c->flags) & 1) c->vt->apply(c, viewport);
    if (!platform::pc_camera::hud_hidden()) draw_kind(runs, 1, 4);   // PC feature: photo mode hides the HUD
    fade_frame();
    if (RenderCmd* c = cmd(g_006a24d0); u32(c->flags) & 1) c->vt->apply(c, nullptr);
    draw_context_end_view(g_draw_context.get(), &sw);

    RenderTargets screen = targets(nullptr, nullptr, nullptr, 1);
    gfx_set_targets(g_gfx.get(), &screen);
    debug_lines_flush();
    debug_text_flush();
    draw_context_end_frame(g_draw_context.get());

    // the frame's packet handles back to the draw context
    auto& h = g_gs_packet_handles;
    if (h.first && u32(addr_of(h.last.get()) - addr_of(h.first.get())) + 3 > 6) {
        u32 i = 0;
        do {
            handles_free(g_draw_context.get(), h.first.get()[i]);
            ++i;
        } while (h.first && i < u32(s32(addr_of(h.last.get()) - addr_of(h.first.get())) >> 2));
    }
    mem::heap_pop();
    if (h.last.get() != h.first.get()) h.last = h.first.get();
    g_gs_draw_list.count = 0;
    gfx_wait_particle_queue(g_gfx.get());
}

namespace {
// @gow1 0038d468 @gow2-twin 00425e28
void draw_system_destroy_self(engine::ObjClass* c) { mem::free_checked(c); }
// @gow1 0019abe4 @gow2-twin 002916ac
engine::ObjHdr* draw_system_alloc(engine::ObjClass*, const engine::ObjDef*) { return nullptr; }

// @gow1 0019b818  the frame: with the frame arena as the packet target, both groups' GS packets built
// (group 0 for the views' bits 0x800000aa, group 1 for 0x40000055) and their passes flushed, the frame's
// draw (0x154024), the per-frame tables reset and the frame's GS state packet
void draw_system_update_all(engine::ObjClass* c) {
    auto* s = reinterpret_cast<DrawSystem*>(c);
    g_draw_in_frame = 1;
    g_006a2498 = 0;
    vif::push_arena(g_video.arena.get());
    pass_list_b()->vt->nop(pass_list_b());
    pass_list_a()->vt->nop(pass_list_a());
    frame_tables_nop();
    slot_lists_nop();
    for (u32 kind = 1; kind <= 4; ++kind) draw_build_kind(s, 0, kind, 0x800000aa);
    draw_flush_group(s, 0);
    for (u32 kind = 1; kind <= 4; ++kind) draw_build_kind(s, 1, kind, 0x40000055);
    draw_flush_group(s, 1);
    frame_draw(s);
    pass_list_b()->vt->reset(pass_list_b());
    pass_list_a()->vt->reset(pass_list_a());
    frame_tables_reset_counts(frame_tables());
    slot_lists_reset_tail(slot_lists());
    draw_gs_state_packet();
    vif::align16();
    vif::pop_arena();
    draw_frame_end_nop(0);
    g_draw_in_frame = 0;
}

engine::ObjClassVt make_vt() {
    engine::ObjClassVt vt = engine::g_system_vt;
    // 0x38d454 (dtor) only restores the base tables: the system's own one
    vt.destroy_self = draw_system_destroy_self;
    vt.update_all = draw_system_update_all;
    vt.alloc = draw_system_alloc;
    return vt;
}
}  // namespace

const engine::ObjClassVt g_draw_system_vt = make_vt();   // @gow1 004d5e28 @gow2-twin 00516b30

// @gow1 0019c568 @gow1 0019cae4  (class 2 in 0x1bbf84; 0x19cae4 is the other constructor copy, system_init inlined)
void draw_system_construct(void* obj, const engine::ObjDef* def) {
    auto* s = static_cast<DrawSystem*>(obj);
    engine::system_init(s, def);
    s->vt = &g_draw_system_vt;
    for (auto& group : s->rings)
        for (auto& r : group) {
            r.prev = &r;
            r.next = &r;
        }
    if (g_006a24bc == 0u) {
        auto* t = static_cast<MicrocodeTable*>(mem::alloc(sizeof(MicrocodeTable)));
        microcode_table_construct(t);
        g_006a24bc = addr_of(t);
    }
    void* o = mem::alloc(0x30);
    empty_construct(o);
    g_006a24c0 = addr_of(o);
    auto* view = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x3b8, 0x10));
    gowc::render::view_construct(view);
    g_006a24ac = addr_of(view);
    *reinterpret_cast<be<u32>*>(view + 0x3b0) = 0xc0000000u;

    auto* c = new_state_cmd();
    render_state_cmd_construct(c, 0, 0, 1, 0, 0, 0);
    g_006a24c4 = addr_of(c);
    c = new_state_cmd();
    render_state_cmd_construct(c, 0x40000000, 0, 1, 0xffffffff, 0x44, 0);
    g_006a24c8 = addr_of(c);
    draw_link(s, 1, 7, 0x8000, c);
    c = new_state_cmd();
    render_state_cmd_construct(c, 1, 0, 1, 0xffffffff, 0x44, 0);
    g_006a24cc = addr_of(c);
    draw_link(s, 3, 7, 0x8000, c);
    auto* v = static_cast<RenderCmd*>(mem::heap_alloc(mem::heap_current(), 0x18, 0x10));
    render_value_cmd_construct(v, 0x40000000);
    g_006a24d0 = addr_of(v);
    draw_link(s, 4, 7, 0x8000, v);

    g_006a2498 = 0;
    g_006a249c = addr_of(pass_list_make(&k_pass_list_a_vt));
    g_006a24a0 = addr_of(pass_list_make(&k_pass_list_b_vt));
    auto* ft = static_cast<u8*>(mem::alloc(0x348));
    frame_tables_construct(ft);
    g_006a24a4 = addr_of(ft);
    auto* n = static_cast<be<u32>*>(mem::alloc(0x7c));
    g_006a24a8 = addr_of(n);
    for (int i = 0; i < 0x14; ++i) n[i] = 0u;           // 2 x 5 pairs
    for (int i = 0x14; i < 0x1e; ++i) n[i] = 0u;        // 2 x 5 words at 0x50
    n[0x1e] = 0u;                                       // 0x78
}

}  // namespace gowc::render
