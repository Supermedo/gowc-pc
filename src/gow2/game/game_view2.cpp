// SuperMedo God of War Collection PC - decompiled GOW2: the game's view over "The_Viewport" (GOW1
// src/gow1/game/game_view.cpp game_view_construct 0x14561c and game_init's viewport part 0xa42ec). GOW2's views are
// 0x3c0 bytes, its cameras 0x118 (src/gow2/engine/camera_server2.cpp), and arena command A is GOW2's own (0x1c bytes,
// table 0x517800, a 0x240-byte half arena) instead of GOW1's fade blur.
#include <cmath>

#include "gow1/engine/camera.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/render_cmd.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"
#include "gow1/render/view.h"

extern "C" {
// GOW2 globals (not named yet)
extern gowc::u8 g_00577c30[0x278];          // +0xa0 "The_Viewport"
extern gowc::u8 g_007f2e3c[8];             // the viewport list head {next, prev}
extern gowc::be<gowc::u32> g_007f2e44;     // the game view
extern gowc::u8 g_006ba044[0x44];           // the 17 fixed packet arenas (GOW1 0x563a20; +0x38 GOW1 g_00563a58)
extern gowc::u8 g_007f06e0[0xb0];           // the null camera definition (GOW1 engine::g_camera_def_null)
// not decompiled yet (GOW2): the commands' slots
extern gowc::u8 g_0056bc90[0x30];          // a constants block (+0x28 the far distance)
}

namespace gowc::engine {
Camera* camera_alloc();                                     // 0x2647b4 (src/engine/engine/camera_alloc.cpp)
void camera_construct2(void* cam, const ObjDef* def);      // 0x264594 (src/gow2/engine/camera_server2.cpp)
}

namespace gowc::render {
void view_add_camera(View* v, engine::Camera* cam, u32 priority);   // 0x298d80 (src/engine/render/view_cameras.cpp)
void view_construct_camera2(View* v, engine::Camera* cam, u32 priority);   // 0x299ef4 (src/gow2/render/view.cpp)
}

namespace gowc::game {

void frame_register_current(const char* name, void* value);   // 0x2b2418 (src/engine/engine/frame_registry.cpp)
void arena_cmd_b_dtor(render::RenderCmd* self);     // 0x418cd0 (src/engine/game/game_view_list.cpp)
void arena_cmd_b_destroy(render::RenderCmd* self);  // 0x418b94
struct GameView;
void game_view_list(GameView* g);                   // 0x235d90 (src/engine/game/game_view_list.cpp)

namespace {

using render::RenderCmd;
using render::RenderCmdVt;

// arena command A (GOW2): a render command with a double arena of 0x240-byte halves
struct ArenaCmdA2 : RenderCmd {
    bep<mem::DoubleArena> arena;   // 0x18
};
GOWC_SIZE(ArenaCmdA2, 0x1c);
struct ArenaCmdB2 : RenderCmd {
    bep<mem::DoubleArena> arena;   // 0x18
};
GOWC_SIZE(ArenaCmdB2, 0x1c);

// @gow2 00239ac4  (GOW1 0x14748c in src/gow1/game/game_view.cpp, the same code) a GIF A+D list of 11 registers: GS
// context 2 set up to draw over the frame (ZBUF_2, TEST_2, XYOFFSET_2 0, SCISSOR_2, ALPHA_2, RGBAQ with Q 1.0,
// FRAME_2, TEXFLUSH, TEX1_2 bilinear, TEX0_2, CLAMP_2 clamped)
void gs_context2_state2(u64 alpha, u64 test, u64 frame, u64 scissor, u64 zbuf, u64 tex0, u64 rgba) {
    namespace vif = render::vif;
    vif::put_word(0xbu);   // NLOOP 11
    vif::put_word(0x10000000u);
    vif::put_word(0xeu);   // A+D
    vif::put_word(0u);
    const u64 list[22] = {zbuf, 0x4f, test, 0x48, 0, 0x19, scissor, 0x41, alpha, 0x43,
                          rgba | 0x3f80000000000000ull, 1, frame, 0x4d, 0, 0x3f, 0x60, 0x15, tex0, 7, 5, 9};
    for (u32 i = 0; i < 22; ++i) {
        vif::put_word(u32(list[i] >> 32));
        vif::put_word(u32(list[i]));
    }
}

// a DMA CALL tag (id 5) of `addr`, on a qword boundary
void dma_call2(u32 addr) {
    render::vif::align16();
    render::vif::put_word(0x50000000u);
    render::vif::put_word(addr);
}

// @gow2 002c69e8  arena command A (GOW2's own): when pending, its arena is flipped and rewritten with only a DMA RET
// (on qword boundaries), flags bits 1 and 2 cleared; then (always) a DMA CALL of its arena. Checked against the asm.
void arena_cmd_a_apply2(RenderCmd* self, render::View*) {
    auto* c = static_cast<ArenaCmdA2*>(self);
    if (c->vt->pending(c) != 0) {
        mem::Arena* a = c->arena.get();
        render::vif::push_arena(a);   // the stack's top is now `a`
        a->vt->swap(a);
        render::vif::use_arena(a);
        render::vif::align16();
        render::vif::put_word(0x60000000u);   // DMA RET
        render::vif::put_word(0u);
        render::vif::align16();
        render::vif::pop_arena();
        c->flags = u32(c->flags) & ~6u;
    }
    dma_call2(addr_of(c->arena->lo.get()));
}

// @gow2 0023609c  (GOW1 arena_cmd_b_apply 0x143d78) arena command B: when pending, its arena is flipped and
// rewritten with the GS context 2 state packet, a DMA CALL of the fixed arena +0x38's packets and a RET, and flags
// bits 1 and 2 are cleared (GOW1: bit 1 only); then (always) a DMA CALL of its arena. The marks count is GOW2's byte
// (push_arena / pop_arena). Checked against the asm (tools/gow2_diff.py).
void arena_cmd_b_apply2(RenderCmd* self, render::View*) {
    auto* c = static_cast<ArenaCmdB2*>(self);
    if (c->vt->pending(c) != 0) {
        mem::Arena* a = c->arena.get();
        render::vif::push_arena(a);   // the stack's top is now `a` (the PS3 code reads it back from the stack)
        a->vt->swap(a);
        render::vif::use_arena(a);
        const u32 off0 = render::g_video.offsets[0];
        render::vif::begin_dma(0x10000000u);
        render::vif::put_word(0u);   // VIF NOP
        render::vif::begin_direct();
        const u32 rw = render::g_video.render_w, rh = render::g_video.render_h;
        const u64 fbw = u64(rw >> 6);
        const u64 frame = (u64(u32(render::g_video.fmt_18)) << 24) | u64(off0) | fbw << 16 | 0xffffffff00000000ull;
        const u64 scissor = (((u64(rw) - 1) << 16) & 0x0000ffffffff0000ull) | (u64(rh) - 1) << 48;
        const u64 zbuf = u64(u32(render::g_video.offsets[1])) | u64(u32(render::g_video.color_fmt)) << 24;
        const u64 tex0 = fbw << 14 | u64(u32(off0 << 5)) | 0x6a8000000ull;
        gs_context2_state2(0, 0x3000d, frame, scissor, zbuf, tex0, 0x80808080u);
        render::vif::end_direct();
        render::vif::end_dma();
        dma_call2(addr_of(reinterpret_cast<bep<mem::Arena>*>(g_006ba044 + 0x38)->get()->lo.get()));
        render::vif::align16();
        render::vif::put_word(0x60000000u);   // DMA RET
        render::vif::put_word(0u);
        render::vif::align16();
        render::vif::pop_arena();
        c->flags = u32(c->flags) & ~6u;
    }
    dma_call2(addr_of(c->arena->lo.get()));
}

void arena_cmd_a_dtor2(RenderCmd* self);
void arena_cmd_a_destroy2(RenderCmd* self);
void arena_cmd_a_apply2(RenderCmd* self, render::View*);
const RenderCmdVt k_arena_cmd_a_vt2 = {arena_cmd_a_dtor2, arena_cmd_a_destroy2, arena_cmd_a_apply2, render::render_cmd_pending};

// @gow2 002c6e50 @gow2 002c697c  arena command A's destructor (GOW1 arena_cmd_b_dtor's body): its arena destroyed (slot 1), the
// plain render command's table left
void arena_cmd_a_dtor2(RenderCmd* self) {
    auto* c = static_cast<ArenaCmdA2*>(self);
    c->vt = &k_arena_cmd_a_vt2;
    mem::DoubleArena* a = c->arena.get();
    if (a) a->vt->destroy(a);
    c->vt = &render::g_render_cmd_vt;
}
// @gow2 002c6dcc  the same, then freed
void arena_cmd_a_destroy2(RenderCmd* self) {
    arena_cmd_a_dtor2(self);
    mem::free(self);
}   // @gow2 00517800
// GOW2's table 0x515668 (tagged on GOW1's k_arena_cmd_b_vt in game_view.cpp)
const RenderCmdVt k_arena_cmd_b_vt2 = {arena_cmd_b_dtor, arena_cmd_b_destroy, arena_cmd_b_apply2, render::render_cmd_pending};

mem::DoubleArena* small_arena(u32 half) {
    auto* a = static_cast<mem::DoubleArena*>(mem::alloc(sizeof(mem::DoubleArena)));
    a->vt = &mem::g_arena_vt;
    mem::double_arena_setup(a, half);
    return a;
}

void cmd_init(RenderCmd* c, const RenderCmdVt* vt, u32 mask) {
    c->next = nullptr;
    c->prev = nullptr;
    c->vt = &render::g_render_cmd_vt;
    c->flags = 3;
    c->vt = vt;
    c->mask = mask;
}

// @gow2 002c6c8c @gow2 002c6ebc  arena command A
void arena_cmd_a_construct2(ArenaCmdA2* c, u32 mask) {
    cmd_init(c, &k_arena_cmd_a_vt2, mask);
    c->arena = small_arena(0x240);
}

// @gow2 00236fc8  (GOW1 view_source_distance 0x144cf8) how far a view source (0x1c: +0x04 facing, +0x14 toward,
// +0x24 its node) is from the eye; when its position is behind its node's forward axis (as seen from the eye) its
// facing plane and direction are kept, else (or with node flag bit 54) the far distance. GOW2 takes the position
// from the owner's object +0x54 (w 1.0; GOW1 +0x48 with its w) unless node +0x114 bit 3 picks the model's root
// joint. Checked against the asm (tools/gow2_diff.py).
f32 view_source_distance2(u8* s, engine::Vec4 eye) {
    auto F = [](const u8* b, u32 o) -> f32 { return *reinterpret_cast<const be<f32>*>(b + o); };
    auto set = [](u8* b, u32 o, f32 v) { *reinterpret_cast<be<f32>*>(b + o) = v; };
    const f32 far = F(g_0056bc90, 0x28);
    auto* n = ptr<engine::WorldNode>(u32(*reinterpret_cast<be<u32>*>(s + 0x24)));
    u8* nb = reinterpret_cast<u8*>(n);
    if (u64(*reinterpret_cast<be<u64>*>(nb + 0xc0)) & 0x0040000000000000ull) return far;
    const engine::Mat4* m = &n->local;
    if (s16(n->joint) != engine::kJointNone) {
        if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
        m = &n->world;
    }
    nb = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(s + 0x24)));
    f32 dx = m->m[4], dy = m->m[5], dz = m->m[6];
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dy = dy * inv;
        dx = dx * inv;
    }
    u8* owner = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(nb + 0x18)));
    f32 px, py, pz, pw;
    if ((u32(*reinterpret_cast<be<u32>*>(nb + 0x114)) & 8) == 0) {
        const u8* obj = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(owner + 0x1c)));
        px = F(obj, 0x54);
        py = F(obj, 0x58);
        pz = F(obj, 0x5c);
        pw = 1.0f;
    } else {
        auto* model = ptr<engine::Model>(u32(*reinterpret_cast<be<u32>*>(owner + 0xfc)));
        if (u64(model->stamp) != u64(engine::g_xform_stamp)) engine::model_update(model, engine::g_xform_stamp);
        const engine::Mat4& root = model->world_joints.get()[0];
        px = root.m[12];
        py = root.m[13];
        pz = root.m[14];
        pw = root.m[15];
    }
    const f32 vy = py - f32(eye.y);
    const f32 vx = px - f32(eye.x);
    const f32 vz = pz - f32(eye.z);
    const f32 ahead = std::fmaf(dz, vz, std::fmaf(vx, dx, vy * dy));
    if (!(ahead < 0.0f)) return far;
    set(s, 0x04, dx);
    set(s, 0x08, dy);
    set(s, 0x0c, dz);
    set(s, 0x10, std::fmaf(dz, pz, std::fmaf(px, dx, py * dy)));
    const f32 d2 = std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy));
    const f32 d = std::sqrt(d2);
    f32 tx = vx, ty = vy, tz = vz;
    if (d != 0.0f) {
        const f32 inv = 1.0f / d;
        tz = vz * inv;
        tx = vx * inv;
        ty = vy * inv;
    }
    set(s, 0x14, tx);
    set(s, 0x18, ty);
    set(s, 0x1c, tz);
    set(s, 0x20, pw - f32(eye.w));
    return std::sqrt(d2);
}

render::DrawSystem* draw_system() { return reinterpret_cast<render::DrawSystem*>(engine::class_by_type(2)); }

}  // namespace

struct GameView {
    bep<render::View> viewport;            // 0x00 "The_Viewport"
    bep<engine::Camera> camera;            // 0x04
    bep<render::View> view;                // 0x08
    bep<render::RenderStateCmd> state_a;   // 0x0c
    bep<render::RenderStateCmd> state_b;   // 0x10
    bep<ArenaCmdA2> cmd_a;                 // 0x14
    bep<ArenaCmdB2> cmd_b;                 // 0x18
    bep<void> ring_next;                   // 0x1c an empty ring
    bep<void> ring_prev;                   // 0x20
    be<u32> listed;                        // 0x24 on the viewport list
};
GOWC_SIZE(GameView, 0x28);

}  // namespace gowc::game
namespace gowc::engine {
void camera_destruct2(void* p);   // 0x26446c (src/gow2/engine/camera_server2.cpp)
}
namespace gowc::game {
void game_view_unlist(GameView* g);   // 0x23662c (src/engine/game/game_view_list.cpp)

// @gow2 00236720 @gow2 00236944  (GOW1 game_view_destruct 0x144450, the camera through GOW2's camera destructor) the
// view's end: off the viewport list, its four commands out of their rings and destroyed, its renderer view freed, its
// camera destructed, the source links freed
void game_view_destruct2(GameView* g) {
    game_view_unlist(g);
    auto drop = [](u32 group, u32 slot, RenderCmd* c) {
        render::draw_unlink(draw_system(), group, slot, c);
        if (c) c->vt->destroy(c);
    };
    if (g->cmd_a) drop(2, 6, g->cmd_a.get());
    if (g->state_a) drop(2, 7, reinterpret_cast<RenderCmd*>(g->state_a.get()));
    if (g->state_b) drop(0, 7, reinterpret_cast<RenderCmd*>(g->state_b.get()));
    if (g->cmd_b) drop(0, 7, g->cmd_b.get());
    if (g->view) mem::free(g->view.get());
    if (g->camera) engine::camera_destruct2(g->camera.get());
    struct Link {
        bep<Link> next, prev;
    };
    auto* ring = reinterpret_cast<Link*>(&g->ring_next);
    if (ring->next.get() != ring) {
        Link* l = ring->next.get();
        do {
            Link* next = l->next.get();
            mem::pool_free(mem::g_heaps.pool_12.get(), l);
            l = next;
        } while (l != ring);
    }
    ring->prev = ring;
    ring->next = ring;
}

// @gow2 002378ec @gow2 00237c8c  GOW1 game_view_construct 0x14561c
void game_view_construct2(GameView* g, render::View* viewport) {
    g->ring_prev = &g->ring_next;
    g->ring_next = &g->ring_next;
    g->viewport = viewport;
    g->listed = 0;
    engine::Camera* cam = engine::camera_alloc();
    engine::camera_construct2(cam, reinterpret_cast<const engine::ObjDef*>(g_007f06e0));
    g->camera = cam;
    auto* view = static_cast<render::View*>(mem::heap_alloc(mem::heap_current(), sizeof(render::View), 0x10));
    render::view_construct_camera2(view, g->camera.get(), 0);
    g->view = view;
    view->_3b0 = (u32(view->_3b0) & 0x40000055u) << 1;

    auto* a = static_cast<ArenaCmdA2*>(mem::heap_alloc(mem::heap_current(), sizeof(ArenaCmdA2), 0x10));
    arena_cmd_a_construct2(a, g->view->_3b0);
    g->cmd_a = a;
    render::draw_link(draw_system(), 2, 6, 0, a);

    auto* s = static_cast<render::RenderStateCmd*>(mem::heap_alloc(mem::heap_current(), 0x30, 0x10));
    render::render_state_cmd_construct(s, g->view->_3b0, 0, 1, 0xffffffff, 0x44, 0);
    g->state_a = s;
    render::draw_link(draw_system(), 2, 7, 0x8000, reinterpret_cast<RenderCmd*>(s));
    s = static_cast<render::RenderStateCmd*>(mem::heap_alloc(mem::heap_current(), 0x30, 0x10));
    render::render_state_cmd_construct(s, g->viewport->_3b0, 0, 2, 0, 0, 1);
    g->state_b = s;
    render::draw_link(draw_system(), 0, 7, 0x7fff, reinterpret_cast<RenderCmd*>(s));

    auto* b = static_cast<ArenaCmdB2*>(mem::heap_alloc(mem::heap_current(), sizeof(ArenaCmdB2), 0x10));
    cmd_init(b, &k_arena_cmd_b_vt2, g->viewport->_3b0);
    b->arena = small_arena(0x100);
    g->cmd_b = b;
    render::draw_link(draw_system(), 0, 7, 0x8000, b);
    game_view_list(g);
}

// @gow2 000b7654  GOW1 game_init's viewport part: "The_Viewport" (0x3c0 bytes) on the front of the viewport list,
// then the game view over it
void viewport_init2() {
    void* viewport = mem::heap_alloc(mem::heap_current(), 0x3c0, 0x10);
    render::view_construct(viewport);
    auto& vp = *reinterpret_cast<be<u32>*>(g_00577c30 + 0xa0);
    vp = addr_of(viewport);
    struct Link {
        bep<Link> next, prev;
        bep<void> object;
    };
    auto* link = static_cast<Link*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    auto* head = reinterpret_cast<Link*>(g_007f2e3c);
    link->object = viewport;
    link->next = nullptr;
    Link* first = head->next.get();
    link->prev = head;
    head->next = link;
    link->next = first;
    first->prev = link;
    frame_register_current("The_Viewport", ptr<void>(u32(vp)));
    auto* g = static_cast<GameView*>(mem::alloc(0x28));
    game_view_construct2(g, ptr<render::View>(u32(vp)));
    g_007f2e44 = addr_of(g);
}

// ---- the frame: the game camera follows the nearest view source in front of the viewport's
// camera (GOW1 game_view_frame 0x144fbc, src/gow1/game/game_view.cpp)

struct ViewSource2;
struct ViewSourceVt2 {
    // the camera's matrix for an eye matrix, and a near plane (left alone: not changed)
    void (*camera)(engine::Mat4* out, ViewSource2* self, engine::Mat4 eye, f32* near_plane);   // 0x00
};
// a member of GameView's ring (GOW1 ViewSource)
struct ViewSource2 {
    bep<const ViewSourceVt2> vt;      // 0x00
    engine::Vec4 facing;              // 0x04
    engine::Vec4 toward;              // 0x14
    bep<engine::WorldNode> node;      // 0x24
    be<u32> fade;                     // 0x28 the arena command A draws
    be<u32> keep_bit7;                // 0x2c 0: the view gets bit 0x80
};
GOWC_SIZE(ViewSource2, 0x30);

namespace {
engine::WorldNode* first_camera2(render::View* v) {
    auto* head = reinterpret_cast<render::ViewLink*>(&v->cameras);
    render::ViewLink* l = v->cameras.next.get();
    return l != head ? reinterpret_cast<engine::WorldNode*>(l->camera.get()) : nullptr;
}
be<u32>& cam_flags(engine::WorldNode* c) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(c) + 0x100); }
// the view's matrices are current (its camera's flags bits 0-1: changed)
void view_refresh2(render::View* v) {
    engine::WorldNode* cam = first_camera2(v);
    if (u32(v->dirty) != 0 || (cam && (u32(cam_flags(cam)) & 3) != 0)) render::view_update(v);
}
const engine::Mat4& node_matrix2(engine::WorldNode* n) {
    if (s16(n->joint) == engine::kJointNone) return n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return n->world;
}
be<u32>& cmd_kind2(void* cmd) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(cmd) + 0x10); }
}  // namespace

// @gow2 00237284  GOW1 game_view_frame 0x144fbc: with a viewport camera and a source closer than 1e7, the game view
// is on, takes the viewport's projection and rectangle, and its camera the source's matrix (and the viewport
// camera's field of view, +0xf8); else it is off. The four render commands follow (bit 0 of +0x10; command A only
// with the source's fade). GOW2 tests the camera's flags bits 0-1 for the refresh and ors bit 0 into them.
void game_view_frame2(GameView* g) {
    engine::WorldNode* cam = first_camera2(g->viewport.get());
    ViewSource2* best = nullptr;
    if (cam) {
        const engine::Mat4& em = node_matrix2(cam);
        engine::Vec4 eye;
        eye.x = f32(em.m[12]);
        eye.y = f32(em.m[13]);
        eye.z = f32(em.m[14]);
        eye.w = f32(em.m[15]);
        auto* ring = reinterpret_cast<render::ViewLink*>(&g->ring_next);
        f32 nearest = 10000000.0f;
        for (auto* l = reinterpret_cast<render::ViewLink*>(g->ring_next.get()); l != ring; l = l->next.get()) {
            auto* src = reinterpret_cast<ViewSource2*>(l->camera.get());   // (the link's +8)
            const f32 d = view_source_distance2(reinterpret_cast<u8*>(src), eye);
            if (d < nearest) {
                nearest = d;
                best = src;
            }
        }
    }
    if (!best) {
        g->view->_3a8 = 0;
        cmd_kind2(g->state_b.get()) = u32(cmd_kind2(g->state_b.get())) & ~1u;
        cmd_kind2(g->state_a.get()) = u32(cmd_kind2(g->state_a.get())) & ~1u;
        cmd_kind2(g->cmd_a.get()) = u32(cmd_kind2(g->cmd_a.get())) & ~1u;
        cmd_kind2(g->cmd_b.get()) = u32(cmd_kind2(g->cmd_b.get())) & ~1u;
        return;
    }

    g->view->_3a8 = 1;
    if (u32(best->keep_bit7) == 0) g->view->_3b0 = u32(g->view->_3b0) | 0x80;
    else g->view->_3b0 = u32(g->view->_3b0) & ~0x80u;
    render::View* vp = g->viewport.get();
    render::View* view = g->view.get();
    view_refresh2(vp);
    view->dirty = 1;
    view->tan_y = f32(vp->tan_y);
    vp = g->viewport.get();
    view = g->view.get();
    view_refresh2(vp);
    view->tan_x = f32(vp->tan_x);
    view->dirty = 1;
    g->view->dirty = 1;
    g->view->near_plane = f32(g->viewport->near_plane);
    g->view->dirty = 1;
    g->view->far_plane = f32(g->viewport->far_plane);
    vp = g->viewport.get();
    view = g->view.get();
    view->vp_y0 = f32(vp->vp_y0);
    view->vp_y1 = f32(vp->vp_y1);
    view->vp_x0 = f32(vp->vp_x0);
    view->vp_x1 = f32(vp->vp_x1);
    view->aspect_scale = f32(vp->aspect_scale);
    view->fov_scale = f32(vp->fov_scale);
    auto* gc = reinterpret_cast<engine::WorldNode*>(g->camera.get());
    *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(gc) + 0xf8) = f32(*reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(cam) + 0xf8));
    cam_flags(gc) = u32(cam_flags(gc)) | 1;

    f32 near_plane = 0.0f;
    gc = reinterpret_cast<engine::WorldNode*>(g->camera.get());
    engine::Mat4 out;
    best->vt->camera(&out, best, node_matrix2(cam), &near_plane);
    gc->local = out;
    const u64 stamp = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = stamp;
    cam_flags(gc) = u32(cam_flags(gc)) | 1;
    *reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(gc) + 0xf0) = 0;
    gc->stamp = s16(gc->joint) == engine::kJointNone ? stamp : 0;
    if (near_plane < 0.0f) {
        g->view->near_plane = near_plane;
        g->view->dirty = 1;
    }
    if (u32(best->fade) != 0) cmd_kind2(g->cmd_a.get()) = u32(cmd_kind2(g->cmd_a.get())) | 1;
    else cmd_kind2(g->cmd_a.get()) = u32(cmd_kind2(g->cmd_a.get())) & ~1u;
    cmd_kind2(g->state_b.get()) = u32(cmd_kind2(g->state_b.get())) | 1;
    cmd_kind2(g->state_a.get()) = u32(cmd_kind2(g->state_a.get())) | 1;
    cmd_kind2(g->cmd_b.get()) = u32(cmd_kind2(g->cmd_b.get())) | 1;
}

// gs_context2_state2 for other files (render/mpeg_copy_c14.cpp)
void gs_context2_state_ext(u64 alpha, u64 test, u64 frame, u64 scissor, u64 zbuf, u64 tex0, u64 rgba) {
    gs_context2_state2(alpha, test, frame, scissor, zbuf, tex0, rgba);
}

}  // namespace gowc::game
