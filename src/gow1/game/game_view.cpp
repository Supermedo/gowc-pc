// SuperMedo God of War Collection PC - decompiled GOW1: the game's view (0x28 bytes, g_006a0fec, made by
// game_init over "The_Viewport"): its own camera and renderer view, four render commands in the draw system's
// rings (two state commands and two commands with a small double arena each), and its place on the
// viewport list (0x6a0fe4).
#include <cmath>

#include "sdk/cxxrt.h"
#include "gow1//engine/camera.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/c4_object.h"
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/render_cmd.h"
#include "gow1/render/video.h"
#include "gow1/render/vif_packet.h"
#include "gow1/render/view.h"

namespace gowc::game { void frame_blur_cmd_dtor(render::RenderCmd* c); }
namespace gowc::game { void frame_blur_cmd_destroy(render::RenderCmd* c); }
namespace gowc::game { void frame_blur_cmd_apply(render::RenderCmd* c, render::View* v); }
extern "C" {
// not decompiled yet: arena command A's slots (the fade blur)
extern gowc::u8 g_006a0fe4[];   // the viewport list head {next, prev}
extern gowc::u8 g_0052bbc0[0x2c];   // +0x28: the largest float (3.4e38)
extern gowc::bep<gowc::mem::Arena> g_00563a58;
extern gowc::u8 g_006a0fec[];   // the game views (two slots; game_init fills the first)
}

namespace gowc::render {

// view_add_camera (0x1a200c) and view_remove_camera (0x1a2390) moved to src/engine/render/view_cameras.cpp
// (GOW2 shares them)
void view_add_camera(View* v, engine::Camera* cam, u32 priority);

// @gow1 001a3450 @gow1 001a3034  view_construct (0x1a336c) with `cam` on the ring first
void view_construct_camera(View* v, engine::Camera* cam, u32 priority) {
    auto* head = reinterpret_cast<ViewLink*>(&v->cameras);
    v->cameras.next = head;
    v->cameras.prev = head;
    view_add_camera(v, cam, priority);
    view_set_viewport(0.0f, 0.0f, 1.0f, 1.0f, 1.0f, v);
    v->near_plane = -10.0f;
    v->far_plane = -10000.0f;
    v->zscale = 524287.0f;
    engine::Camera* first = nullptr;
    if (v->cameras.next.get() != head) first = v->cameras.next->camera.get();
    if (u32(v->dirty) != 0 || (first && (u32(first->dirty) | u32(first->attached)) != 0))
        view_update(v);
    v->_3a4 = 0;
    v->_3b4 = 0;
    v->_3b0 = 0x41;
    v->_3a8 = 1;
}
}  // namespace gowc::render

namespace gowc::game {

namespace {

using render::RenderCmd;
using render::RenderCmdVt;

// two render commands with a small double arena each (the packets they call are rebuilt when pending)
struct ArenaCmdA : RenderCmd {
    be<f32> fade;                  // 0x18
    bep<mem::DoubleArena> arena;   // 0x1c
};
GOWC_SIZE(ArenaCmdA, 0x20);
struct ArenaCmdB : RenderCmd {
    bep<mem::DoubleArena> arena;   // 0x18
};
GOWC_SIZE(ArenaCmdB, 0x1c);

}  // namespace
// arena_cmd_b_dtor (0x381c74) and arena_cmd_b_destroy (0x381d3c) moved to src/engine/game/game_view_list.cpp
// (GOW2 shares them)
void arena_cmd_b_dtor(render::RenderCmd* self);
void arena_cmd_b_destroy(render::RenderCmd* self);
namespace {

// @gow1 0014748c  (GOW2 0x239ac4: gs_context2_state2 in src/gow2/game/game_view2.cpp) a GIF A+D list of 11 registers: GS context 2 set up to draw over the frame (ZBUF_2,
// TEST_2, XYOFFSET_2 0, SCISSOR_2, ALPHA_2, RGBAQ with Q 1.0, FRAME_2, TEXFLUSH, TEX1_2 bilinear, TEX0_2,
// CLAMP_2 clamped)
void gs_context2_state(u64 alpha, u64 test, u64 frame, u64 scissor, u64 zbuf, u64 tex0, u64 rgba) {
    be<u32>* t = g_0069e1d0.get();
    t[0] = 0xbu;   // NLOOP 11
    t[3] = 0u;
    t[2] = 0xeu;   // A+D
    t[1] = 0x10000000u;
    auto* q = reinterpret_cast<be<u64>*>(g_0069e1d0.get() + 4);
    const u64 list[22] = {zbuf, 0x4f, test, 0x48, 0, 0x19, scissor, 0x41, alpha, 0x43,
                          rgba | 0x3f80000000000000ull, 1, frame, 0x4d, 0, 0x3f, 0x60, 0x15, tex0, 7, 5, 9};
    for (u32 i = 0; i < 22; ++i) q[i] = list[i];
    g_0069e1d0 = g_0069e1d0.get() + 0x30;
}

// a DMA CALL tag (id 5) of `addr`, on a qword boundary
void dma_call(u32 addr) {
    render::vif::align16();
    be<u32>* p = g_0069e1d0.get();
    p[1] = addr;
    p[0] = 0x50000000u;
    g_0069e1d0 = p + 2;
}

// @gow1 00143d78  arena command B: when pending, its arena is flipped and rewritten with the GS context 2
// state packet, a DMA CALL of g_00563a58's packets and a RET; then (always) a DMA CALL of its arena
void arena_cmd_b_apply(RenderCmd* self, render::View*) {
    auto* c = static_cast<ArenaCmdB*>(self);
    if (c->vt->pending(c) != 0) {
        mem::Arena* a = c->arena.get();
        render::vif::push_arena(a);
        auto* stack = reinterpret_cast<bep<mem::Arena>*>(g_0069e1f4);
        mem::Arena* top = stack[u32(g_0069e1dc)].get();
        top->vt->swap(top);
        render::vif::use_arena(stack[u32(g_0069e1dc)].get());
        const u32 off0 = render::g_video.offsets[0];
        render::vif::begin_dma(0x10000000u);
        *g_0069e1d0.get() = 0u;   // VIF NOP
        g_0069e1d0 = g_0069e1d0.get() + 1;
        render::vif::begin_direct();
        const u32 rw = render::g_video.render_w, rh = render::g_video.render_h;
        const u64 fbw = u64(rw >> 6);
        const u64 frame = (u64(u32(render::g_video.fmt_18)) << 24) | u64(off0) | fbw << 16 | 0xffffffff00000000ull;
        const u64 scissor = (((u64(rw) - 1) << 16) & 0x0000ffffffff0000ull) | (u64(rh) - 1) << 48;
        const u64 zbuf = u64(u32(render::g_video.offsets[1])) | u64(u32(render::g_video.color_fmt)) << 24;
        const u64 tex0 = fbw << 14 | u64(u32(off0 << 5)) | 0x6a8000000ull;
        gs_context2_state(0, 0x3000d, frame, scissor, zbuf, tex0, 0x80808080u);
        render::vif::end_direct();
        render::vif::end_dma();
        dma_call(addr_of(g_00563a58->lo.get()));
        render::vif::align16();
        be<u32>* p = g_0069e1d0.get();
        p[1] = 0u;
        p[0] = 0x60000000u;   // DMA RET
        g_0069e1d0 = p + 2;
        render::vif::align16();
        render::vif::pop_arena();
        c->flags = u32(c->flags) & ~2u;
    }
    dma_call(addr_of(c->arena->lo.get()));
}

const RenderCmdVt k_arena_cmd_a_vt = {reinterpret_cast<void (*)(gowc::render::RenderCmd*)>(gowc::game::frame_blur_cmd_dtor), reinterpret_cast<void (*)(gowc::render::RenderCmd*)>(gowc::game::frame_blur_cmd_destroy), reinterpret_cast<void (*)(gowc::render::RenderCmd*, gowc::render::View*)>(gowc::game::frame_blur_cmd_apply), render::render_cmd_pending};   // @gow1 004d7178
const RenderCmdVt k_arena_cmd_b_vt = {arena_cmd_b_dtor, arena_cmd_b_destroy, arena_cmd_b_apply,
                                      render::render_cmd_pending};   // @gow1 004d49a8 @gow2-twin 00515668

void cmd_init(RenderCmd* c, const RenderCmdVt* vt, u32 value) {
    c->next = nullptr;
    c->prev = nullptr;
    c->flags = 3;
    c->mask = value;
    c->vt = vt;
}

mem::DoubleArena* small_arena(u32 size) {
    auto* a = static_cast<mem::DoubleArena*>(mem::alloc(sizeof(mem::DoubleArena)));
    a->vt = &mem::g_arena_vt;
    mem::double_arena_setup(a, size);
    return a;
}

struct ViewLink {
    bep<ViewLink> next;   // 0x00
    bep<ViewLink> prev;   // 0x04
    bep<void> view;       // 0x08
};

render::DrawSystem* draw_system() { return reinterpret_cast<render::DrawSystem*>(g_006cffd0[2].get()); }

}  // namespace

struct GameView {
    bep<render::View> viewport;       // 0x00 "The_Viewport"
    bep<engine::Camera> camera;       // 0x04
    bep<render::View> view;           // 0x08
    bep<render::RenderStateCmd> state_a;   // 0x0c
    bep<render::RenderStateCmd> state_b;   // 0x10
    bep<ArenaCmdA> cmd_a;             // 0x14
    bep<ArenaCmdB> cmd_b;             // 0x18
    bep<void> ring_next;              // 0x1c an empty ring
    bep<void> ring_prev;              // 0x20
    be<u32> listed;                   // 0x24 on the viewport list
};
GOWC_SIZE(GameView, 0x28);

// game_view_list (0x143b44) moved to src/engine/game/game_view_list.cpp (GOW2 shares it)
void game_view_list(GameView* g);

// @gow1 0014561c @gow1 00145ae8
void game_view_construct(GameView* g, render::View* viewport) {
    g->ring_prev = &g->ring_next;
    g->ring_next = &g->ring_next;
    g->viewport = viewport;
    g->listed = 0;
    engine::Camera* cam = engine::camera_alloc();
    engine::camera_construct(cam, &engine::g_camera_def_null);
    g->camera = cam;
    auto* view = static_cast<render::View*>(mem::heap_alloc(mem::heap_current(), sizeof(render::View), 0x10));
    render::view_construct_camera(view, g->camera.get(), 0);
    g->view = view;
    view->_3b0 = (u32(view->_3b0) & 0x40000055u) << 1;

    auto* a = static_cast<ArenaCmdA*>(mem::heap_alloc(mem::heap_current(), sizeof(ArenaCmdA), 0x10));
    cmd_init(a, &k_arena_cmd_a_vt, g->view->_3b0);
    a->fade = 0.0f;
    a->arena = small_arena(0x4000);
    g->cmd_a = a;
    render::draw_link(draw_system(), 2, 6, 0, reinterpret_cast<render::RenderCmd*>(a));
    if (f32(g->cmd_a->fade) != 0.5f) {
        g->cmd_a->fade = 0.5f;
        g->cmd_a->flags = u32(g->cmd_a->flags) | 2;
    }

    auto* s = static_cast<render::RenderStateCmd*>(mem::heap_alloc(mem::heap_current(), 0x30, 0x10));
    render::render_state_cmd_construct(s, g->view->_3b0, 0, 1, 0xffffffff, 0x44, 0);
    g->state_a = s;
    render::draw_link(draw_system(), 2, 7, 0x8000, reinterpret_cast<render::RenderCmd*>(s));
    s = static_cast<render::RenderStateCmd*>(mem::heap_alloc(mem::heap_current(), 0x30, 0x10));
    render::render_state_cmd_construct(s, g->viewport->_3b0, 0, 2, 0, 0, 1);
    g->state_b = s;
    render::draw_link(draw_system(), 0, 7, 0x7fff, reinterpret_cast<render::RenderCmd*>(s));

    auto* b = static_cast<ArenaCmdB*>(mem::heap_alloc(mem::heap_current(), sizeof(ArenaCmdB), 0x10));
    cmd_init(b, &k_arena_cmd_b_vt, g->viewport->_3b0);
    b->arena = small_arena(0x100);
    g->cmd_b = b;
    render::draw_link(draw_system(), 0, 7, 0x8000, reinterpret_cast<render::RenderCmd*>(b));
    game_view_list(g);
}


// ---- the frame: the game camera follows the nearest view source in front of the viewport's camera

// a node a view source is tied to (only the fields read here)
struct ViewSourceNode : engine::WorldNode {
    u8 _b0[0x10];
    be<u64> flags;                    // 0xc0 bit 54: never a candidate
    u8 _c8[0x114 - 0xc8];
    be<u32> flags2;                   // 0x114 bit 3: the position is the owner model's root joint
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(ViewSourceNode, flags2, 0x114);
#pragma clang diagnostic pop

struct ViewSource;
struct ViewSourceVt {
    // the camera's matrix for an eye matrix, and a near plane (left alone: not changed)
    void (*camera)(engine::Mat4* out, ViewSource* self, engine::Mat4 eye, f32* near_plane);   // 0x00
};
// a member of GameView's ring (0x1c): where a camera can be
struct ViewSource {
    bep<const ViewSourceVt> vt;       // 0x00
    engine::Vec4 facing;              // 0x04 its node's forward axis (unit), w: its plane offset
    engine::Vec4 toward;              // 0x14 eye -> its position (unit), w: its w less the eye's
    bep<ViewSourceNode> node;         // 0x24
    be<u32> fade;                     // 0x28 the arena command A draws
    be<u32> keep_bit7;                // 0x2c 0: the view gets bit 0x80
};
GOWC_OFFSET(ViewSource, node, 0x24);

namespace {
// the view's matrices are current (its camera's too)
void view_refresh(render::View* v) {
    auto* head = reinterpret_cast<render::ViewLink*>(&v->cameras);
    render::ViewLink* l = v->cameras.next.get();
    engine::Camera* cam = l != head ? l->camera.get() : nullptr;
    if (u32(v->dirty) != 0 || (cam && (u32(cam->dirty) | u32(cam->attached)) != 0)) render::view_update(v);
}

const engine::Mat4& node_matrix(engine::WorldNode* n) {
    if (s16(n->joint) == engine::kJointNone) return n->local;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return n->world;
}

be<u32>& cmd_kind(void* cmd) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(cmd) + 0x10); }
}  // namespace

// @gow1 00144cf8  how far the source is from the eye; when its position is behind its forward axis (as seen
// from the eye) its facing plane and direction are kept, else (or with flag bit 54) the largest float
f32 view_source_distance(ViewSource* s, engine::Vec4 eye) {
    ViewSourceNode* n = s->node.get();
    if (u64(n->flags) & 0x0040000000000000ull) return *reinterpret_cast<const be<f32>*>(g_0052bbc0 + 0x28);
    const engine::Mat4& m = node_matrix(n);
    n = s->node.get();
    f32 dx = m.m[4], dy = m.m[5], dz = m.m[6];
    const f32 len = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dy = dy * inv;
        dx = dx * inv;
    }
    auto* owner = reinterpret_cast<u8*>(n->owner.get());
    f32 px, py, pz, pw;
    if ((u32(n->flags2) & 8) == 0) {
        auto* pos = reinterpret_cast<const be<f32>*>(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(owner + 0x1c))) + 0x48);
        px = pos[0];
        py = pos[1];
        pz = pos[2];
        pw = pos[3];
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
    if (!(ahead < 0.0f)) return *reinterpret_cast<const be<f32>*>(g_0052bbc0 + 0x28);
    s->facing.x = dx;
    s->facing.y = dy;
    s->facing.z = dz;
    s->facing.w = std::fmaf(dz, pz, std::fmaf(px, dx, py * dy));
    const f32 d2 = std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy));
    const f32 d = std::sqrt(d2);
    f32 tx = vx, ty = vy, tz = vz;
    if (d != 0.0f) {
        const f32 inv = 1.0f / d;
        tz = vz * inv;
        tx = vx * inv;
        ty = vy * inv;
    }
    s->toward.x = tx;
    s->toward.y = ty;
    s->toward.z = tz;
    s->toward.w = pw - f32(eye.w);
    return std::sqrt(d2);
}

// @gow1 00144fbc  the game view's frame: with a viewport camera and a source closer than 1e7, the game view
// is on, takes the viewport's projection and rectangle, and its camera the source's matrix; else it is off.
// The four render commands follow (bit 0 of +0x10; command A only with the source's fade).
void game_view_frame(GameView* g) {
    render::View* vp = g->viewport.get();
    auto* head = reinterpret_cast<render::ViewLink*>(&vp->cameras);
    render::ViewLink* first = vp->cameras.next.get();
    engine::Camera* cam = first != head ? first->camera.get() : nullptr;
    ViewSource* best = nullptr;
    if (cam) {
        const engine::Mat4& em = node_matrix(cam);
        engine::Vec4 eye;
        eye.x = f32(em.m[12]);
        eye.y = f32(em.m[13]);
        eye.z = f32(em.m[14]);
        eye.w = f32(em.m[15]);
        auto* ring = reinterpret_cast<ViewLink*>(&g->ring_next);
        f32 nearest = 10000000.0f;
        for (ViewLink* l = static_cast<ViewLink*>(g->ring_next.get()); l != ring; l = l->next.get()) {
            auto* src = static_cast<ViewSource*>(l->view.get());
            const f32 d = view_source_distance(src, eye);
            if (d < nearest) {
                nearest = d;
                best = src;
            }
        }
    }
    if (!best) {
        g->view->_3a8 = 0;
        cmd_kind(g->state_b.get()) = u32(cmd_kind(g->state_b.get())) & ~1u;
        cmd_kind(g->state_a.get()) = u32(cmd_kind(g->state_a.get())) & ~1u;
        cmd_kind(g->cmd_a.get()) = u32(cmd_kind(g->cmd_a.get())) & ~1u;
        cmd_kind(g->cmd_b.get()) = u32(cmd_kind(g->cmd_b.get())) & ~1u;
        return;
    }

    g->view->_3a8 = 1;
    if (u32(best->keep_bit7) == 0) g->view->_3b0 = u32(g->view->_3b0) | 0x80;
    else g->view->_3b0 = u32(g->view->_3b0) & ~0x80u;
    render::View* view = g->view.get();
    vp = g->viewport.get();
    view_refresh(vp);
    view->dirty = 1;
    view->tan_y = f32(vp->tan_y);
    view = g->view.get();
    vp = g->viewport.get();
    view_refresh(vp);
    view->tan_x = f32(vp->tan_x);
    view->dirty = 1;
    g->view->dirty = 1;
    g->view->near_plane = f32(g->viewport->near_plane);
    g->view->dirty = 1;
    g->view->far_plane = f32(g->viewport->far_plane);
    view = g->view.get();
    vp = g->viewport.get();
    view->vp_y0 = f32(vp->vp_y0);
    view->vp_y1 = f32(vp->vp_y1);
    view->vp_x0 = f32(vp->vp_x0);
    view->vp_x1 = f32(vp->vp_x1);
    view->aspect_scale = f32(vp->aspect_scale);
    view->fov_scale = vp->fov_scale;
    engine::Camera* gc = g->camera.get();
    gc->dirty = 1;
    gc->fov = f32(cam->fov);

    f32 near_plane = 0.0f;
    gc = g->camera.get();
    engine::Mat4 out;
    best->vt->camera(&out, best, node_matrix(cam), &near_plane);
    gc->local = out;
    const u64 stamp = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = stamp;
    gc->_f0 = 0;
    gc->dirty = 1;
    gc->stamp = s16(gc->joint) == engine::kJointNone ? stamp : 0;
    if (near_plane < 0.0f) {
        g->view->dirty = 1;
        g->view->near_plane = near_plane;
    }
    if (u32(best->fade) != 0) cmd_kind(g->cmd_a.get()) = u32(cmd_kind(g->cmd_a.get())) | 1;
    else cmd_kind(g->cmd_a.get()) = u32(cmd_kind(g->cmd_a.get())) & ~1u;
    cmd_kind(g->state_b.get()) = u32(cmd_kind(g->state_b.get())) | 1;
    cmd_kind(g->state_a.get()) = u32(cmd_kind(g->state_a.get())) | 1;
    cmd_kind(g->cmd_b.get()) = u32(cmd_kind(g->cmd_b.get())) | 1;
}


// ---- the game view's end, and its sources

namespace {
bep<GameView>* game_views() { return reinterpret_cast<bep<GameView>*>(g_006a0fec); }

// a link of the view's source ring (from pool 12)
struct SourceLink {
    bep<SourceLink> next;   // 0x00
    bep<SourceLink> prev;   // 0x04
    bep<ViewSource> source; // 0x08
};
}  // namespace

// game_view_unlist (0x14435c) moved to src/engine/game/game_view_list.cpp (GOW2 shares it)
void game_view_unlist(GameView* g);

// @gow1 00144450 @gow2-twin 00236720  @gow1 00144674 @gow2-twin 00236944  the view's end: off the viewport list, its four commands out of their
// rings and destroyed, its renderer view freed, its camera destructed, the source links freed
void game_view_destruct(GameView* g) {
    game_view_unlist(g);
    auto drop = [](u32 group, u32 slot, RenderCmd* c) {
        render::draw_unlink(draw_system(), group, slot, c);
        if (c) c->vt->destroy(c);
    };
    if (g->cmd_a) drop(2, 6, g->cmd_a.get());
    if (g->state_a) drop(2, 7, g->state_a.get());
    if (g->state_b) drop(0, 7, g->state_b.get());
    if (g->cmd_b) drop(0, 7, g->cmd_b.get());
    if (g->view) mem::free(g->view.get());
    if (g->camera) engine::camera_destruct(g->camera.get());
    auto* ring = reinterpret_cast<SourceLink*>(&g->ring_next);
    if (ring->next.get() != ring) {
        SourceLink* l = ring->next.get();
        do {
            SourceLink* next = l->next.get();
            mem::pool_free(mem::g_heaps.pool_12.get(), l);
            l = next;
        } while (l != ring);
    }
    ring->prev = ring;
    ring->next = ring;
}

// game_view_remove_source 0x14415c: src/engine/game/mirror_source.cpp (GOW2 0x236484)
void game_view_remove_source(GameView* g, ViewSource* src);

// mirror_camera 0x144a20, the view source vtables 0x4d49d0 / 0x4d49c0 and game_view_add_mirror 0x144898 moved to
// src/engine/game/mirror_source.cpp (GOW2 0x236cf0 / 0x515690 / 0x515680 / 0x236b68 are the same)

// ---- SCR_Mirror: a class-4 script object that makes its model a mirror in every game view

// the mirror's state (0x14 bytes, the object's +0x4c)
struct MirrorState {
    be<u32> fade;                    // 0x00 the type's first word
    be<u32> keep_bit7;               // 0x04 its second
    bep<engine::C13Part> model;      // 0x08 the owner's first class-15 object
    bep<ViewSource> sources[2];      // 0x0c one per game view (made once the view exists)
};
GOWC_SIZE(MirrorState, 0x14);

// @gow1 00143bd0  @gow1 00143ca4  the owner's model with the mirror's two words; the model's bit 61 cleared
// in both flag words, its layers set to mode 0 and its mask rebuilt
void mirror_construct(MirrorState* m, engine::C4Obj* o, const be<u32>* words) {
    u8* link = reinterpret_cast<u8*>(o->owner->children[engine::child_slot(15)].get());
    auto* model = link ? reinterpret_cast<engine::C13Part*>(link - 0x14) : nullptr;
    m->model = model;
    m->fade = u32(words[0]);
    m->keep_bit7 = u32(words[1]);
    model->sounds = 0;
    engine::C13Part* p = m->model.get();
    p->bits_c0 = u64(p->bits_c0) & ~0x2000000000000000ull;
    p->bits_c8 = u64(p->bits_c8) & ~0x2000000000000000ull;
    engine::c13_part_set_layer_mode(m->model.get(), 0);
    engine::c13_part_mask(m->model.get(), u32(m->model->mask));
    m->sources[0] = nullptr;
    m->sources[1] = nullptr;
}

// @gow1 0014425c  @gow1 001442dc  its sources taken off the game views
void mirror_destruct(MirrorState* m) {
    for (u32 i = 0; i < 2; ++i) {
        GameView* g = game_views()[i].get();
        if (g && m->sources[i]) game_view_remove_source(g, m->sources[i].get());
    }
}

// mirror_update 0x144974: src/engine/game/mirror_source.cpp (GOW2 0x236c44)
void mirror_update(MirrorState* m);

namespace {
// @gow1 00381ce0  the object's release: the state destructed and freed
void scr_mirror_release(engine::C4Obj* o) {
    if (auto* m = static_cast<MirrorState*>(o->type_state.get())) {
        mirror_destruct(m);
        mem::free_checked(m);
    }
    o->type_state = nullptr;
}

// @gow1 00381dc0  the run after the first
void scr_mirror_run(engine::C4Obj* o) { mirror_update(static_cast<MirrorState*>(o->type_state.get())); }
}  // namespace

// @gow1 00381dcc  SCR_Mirror's first run: the state made from the object's words; with state bit 2 and the
// owner not hidden (bit 0), later runs go to scr_mirror_run and, unless the object waits, the update runs now
void scr_mirror_first_run(engine::C4Obj* o) {
    if (!o->type_state) {
        const u32 off = o->data_offset;
        u8* data = o->data.get();
        auto* m = static_cast<MirrorState*>(mem::alloc(sizeof(MirrorState)));
        mirror_construct(m, o, reinterpret_cast<const be<u32>*>(data + off));
        o->type_state = m;
    }
    o->release = scr_mirror_release;
    if (!(u16(o->state) & 4)) return;
    if (engine::Instance* owner = o->owner.get(); owner && (u16(owner->state) & 1)) return;
    o->run = scr_mirror_run;
    if (s16(o->delay) < 0) return;
    mirror_update(static_cast<MirrorState*>(o->type_state.get()));
}

}  // namespace gowc::game
