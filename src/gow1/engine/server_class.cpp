// SuperMedo God of War Collection PC - decompiled GOW1: the server class (vtable 0x4d6360), the class
// manager the "...Server" definitions make: class 0 allocates it from the definition (0x1bd9bc).
#include <cstdio>
#include <cstdlib>
#include "gow1/engine/object.h"
#include "gow1/render/video.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/level_set.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gs_layout.h"
#include "gow1/render/view.h"
#include "gow1/render/pc_ups_camera.h"   // PC
#include "platform/pc_camera.h"          // PC feature: visibility eye anchor (issue #100)
#include "engine/engine/server.h"

namespace gowc::engine {

ObjHdr* class_manager_alloc(ObjClass*, const ObjDef* def);
ObjHdr* world_alloc(const ObjDef* def);   // world_class.cpp
void instance_set_construct(void* obj, const ObjDef* def);
ObjHdr* class3_set_alloc(const ObjDef* def);
void hfsm_set_construct(void* obj, const ObjDef* def);
void system21_construct(void* obj, const ObjDef* def);   // system_class.cpp
void levels_set_construct(void* obj, const ObjDef* def);   // level_sets.cpp
ObjHdr* c4_set_alloc(const ObjDef* def);
ObjHdr* c7_set_alloc(const ObjDef* def);
ObjHdr* c9_set_alloc(const ObjDef* def);
void c20_set_construct(void* obj, const ObjDef* def);
ObjHdr* lights_set_alloc(const ObjDef* def);
void c8_set_construct(void* obj, const ObjDef* def);
void c12_set_construct(void* obj, const ObjDef* def);
ObjHdr* c35_set_alloc(const ObjDef* def);
ObjHdr* event_class_alloc_manager(const ObjDef* def);
void sound_set_construct(void* obj, const ObjDef* def);
void c26_set_construct(void* obj, const ObjDef* def);
void c21_set_construct(void* obj, const ObjDef* def);
void c13_set_construct(void* obj, const ObjDef* def);
void c27_set_construct(void* obj, const ObjDef* def);
void c1c_set_construct(void* obj, const ObjDef* def);
void c0f_set_construct(void* obj, const ObjDef* def);
void c30_set_construct(void* obj, const ObjDef* def);
ObjHdr* clock_system_alloc(const ObjDef* def);   // system_class.cpp
ObjHdr* frame_start_system_alloc(const ObjDef* def);

// the server class itself (Server, g_server_vt, server_alloc): src/engine/engine/server.cpp, server.h

}  // namespace gowc::engine

extern "C" {

}

// ==== class 13, the render server (0x4d5830 over the server): a server whose members are the renderer's
// class managers, each also kept in a field
extern "C" {
extern gowc::be<gowc::u32> g_006a0fcc, g_006a0fd0, g_006a0fdc;
extern gowc::be<gowc::u32> g_006a0fd4, g_006a0fd8;
extern gowc::bep<gowc::render::View> g_006a0fe0;   // the view being drawn (null outside the frame's views)
extern gowc::u8 g_006a0fe4[];                       // the viewport list head {next, prev}
extern gowc::bep<void> g_006a0fec;                  // the game's view (game_view.cpp)
extern gowc::bep<void> g_006a0ff0;                  // a second view of the same kind (none at boot)
extern gowc::be<gowc::u32> g_006a0ff4;              // the view's packet (view_packet_new)
extern gowc::be<gowc::u32> g_006a0ff8;              // the packet again, with the near plane 0.005 further out
extern gowc::be<gowc::u32> g_006a0ffc;              // 1: the view has none of the bits 0x800000aa
extern gowc::bep<gowc::engine::ObjClass> g_00563984;   // the default level
extern gowc::be<gowc::u32> g_00563a1c;              // the light target (sub_track.cpp)
extern gowc::be<gowc::u32> g_006d03ec;              // every class paused (class_registry.cpp)
}

namespace gowc::render {
void draw_system_construct(void* obj, const engine::ObjDef* def);   // render/draw_system.cpp
void vram_pool_copy_60_to_20(u8* pool);                             // 0x1e0ec0 gs_texture.cpp
}
namespace gowc::game {
struct GameView;
void game_view_frame(GameView* g);   // 0x144fbc game_view.cpp
}

namespace gowc::engine {

void class3_late_update(ObjClass* c);    // 0x135388 world_class.cpp
u32 view_packet_new(render::View* v);    // 0x1a5afc view_packet.cpp

struct RenderServer : Server {
    bep<ObjClass> c0f;   // 0x34
    bep<ObjClass> c1c;   // 0x38
    bep<ObjClass> c13;   // 0x3c
    bep<ObjClass> c21;   // 0x40
    bep<ObjClass> c23;   // 0x44
    bep<ObjClass> c27;   // 0x48
};
GOWC_SIZE(RenderServer, 0x4c);

namespace {
// @gow1 0038b818 @gow2 00423904
void render_server_dtor(ObjClass*) {}
// @gow1 0038b868 @gow2 00423cb0
void render_server_destroy_self(ObjClass* c) { mem::free_checked(c); }

// @gow1 00189ff8  the renderer's managers, by class id
ObjHdr* render_server_alloc(ObjClass* c, const ObjDef* def) {
    auto* s = reinterpret_cast<RenderServer*>(c);
    auto made = [&](bep<ObjClass>& field, void (*ctor)(void*, const ObjDef*)) {
        void* o = mem::alloc(0xd8);
        ctor(o, def);
        field = static_cast<ObjClass*>(o);
        return o ? reinterpret_cast<ObjHdr*>(static_cast<u8*>(o) + 4) : nullptr;
    };
    switch ((u32(*reinterpret_cast<const be<u32>*>(def)) >> 16) & 0xfff) {
    case 0x0f: return made(s->c0f, c0f_set_construct);
    case 0x13: return made(s->c13, c13_set_construct);
    case 0x1c: return made(s->c1c, c1c_set_construct);
    case 0x21: return made(s->c21, c21_set_construct);
    case 0x23: {
        ObjHdr* h = c35_set_alloc(def);
        s->c23 = reinterpret_cast<ObjClass*>(reinterpret_cast<u8*>(h) - 4);
        return h;
    }
    case 0x27: return made(s->c27, c27_set_construct);
    default: return nullptr;
    }
}

// vram_pools_copy (0x184884) moved to src/gow1/render/gs_layout.cpp (GOW2 0x279f00 is the same code)

}  // namespace

// the light target (g_00563a1c: +0xc view bits, +0x10 flags, +0xf8 its light set)
struct LightTarget {
    u8 _unk_00[0xc];
    be<u32> view_bits;        // 0x0c the views it lights
    be<u32> flags;            // 0x10 bit 1: changed
    u8 _unk_14[0xe4];
    bep<u8> light_set;        // 0xf8 (+0x30 a depth range, +0x80 the frame stamp it was set in)
};
GOWC_OFFSET(LightTarget, light_set, 0xf8);

// @gow1 00142844  a view's depth range: the light set's while it was set this frame, else 524287
void light_target_view_depth(LightTarget* t, render::View* v) {
    u8* set = t->light_set.get();
    f32 z;
    if (u32(*reinterpret_cast<be<u32>*>(set + 0x80)) == u32(render::g_video.frame)) {
        z = f32(u32(*reinterpret_cast<be<u32>*>(set + 0x30)));
    } else {
        z = 524287.0f;
    }
    if (f32(v->zscale) == z) return;
    v->zscale = z;
    v->dirty = 1;
    t->flags = u32(t->flags) | 2;
}

namespace {

struct ViewportLink {
    bep<ViewportLink> next;     // 0x00
    bep<ViewportLink> prev;     // 0x04
    bep<render::View> view;     // 0x08
};

// the view's first camera (null with none)
Camera* first_camera(render::View* v) {
    auto* head = reinterpret_cast<render::ViewLink*>(&v->cameras);
    render::ViewLink* l = v->cameras.next.get();
    return l != head ? l->camera.get() : nullptr;
}

// @gow1 0018a6c8  the render server's frame: the views move with their cameras, the level's listed shapes
// see every live view (by camera position), then each live view is drawn: its packet twice (the second with
// the near plane 0.005 further out), the shapes' pass and the render sets' update_alls (only class 33's
// unless the game draws the world). When the classes are not paused: class 3's late players.
void render_server_frame(ObjClass* c) {
    auto* s = reinterpret_cast<RenderServer*>(c);
    render::vram_pools_copy();
    if (g_006a0fec) game::game_view_frame(static_cast<game::GameView*>(g_006a0fec.get()));
    if (g_006a0ff0) game::game_view_frame(static_cast<game::GameView*>(g_006a0ff0.get()));

    auto* head = reinterpret_cast<ViewportLink*>(g_006a0fe4);
    level_view_begin(g_00563984.get());
    for (ViewportLink* l = head->next.get(); l != head; l = l->next.get()) {
        render::View* v = l->view.get();
        if (u32(v->_3a8) == 0) {
            level_view_no_camera(g_00563984.get(), v->_3b0);
            continue;
        }
        Camera* cam = first_camera(v);
        if (!cam) continue;
        const Mat4* m = &cam->local;
        if (s16(cam->joint) != kJointNone) {
            if (u64(cam->stamp) != u64(g_xform_stamp)) node_update_world(cam, g_xform_stamp);
            m = &cam->world;
        }
        Vec4 eye;   // the matrix's last row
        eye.x = f32(m->m[12]);
        eye.y = f32(m->m[13]);
        eye.z = f32(m->m[14]);
        eye.w = f32(m->m[15]);
        // PC feature (no PS3 counterpart): when pc_camera moved the main gameplay camera (CameraDistance,
        // right-stick nudge, free cam or photo mode), query level visibility zones at the unmodified PS3 camera
        // position so stepping outside an authored SheetZoneBox never deactivates visible level assets (issue #100).
        float vis_eye[3];
        if ((u32(v->_3b0) & 0x800000aau) == 0 && platform::pc_camera::visibility_eye(vis_eye)) {
            eye.x = vis_eye[0];
            eye.y = vis_eye[1];
            eye.z = vis_eye[2];
        }
        level_view_at(g_00563984.get(), eye, v->_3b0);
    }
    level_view_pass(g_00563984.get(), 0);

    if (u32(g_00563a1c) != 0) {
        const u32 mask = ptr<LightTarget>(u32(g_00563a1c))->view_bits;
        for (ViewportLink* l = head->next.get(); l != head; l = l->next.get()) {
            render::View* v = l->view.get();
            if (u32(v->_3a8) == 0 || (mask & u32(v->_3b0)) == 0) continue;
            light_target_view_depth(ptr<LightTarget>(u32(g_00563a1c)), v);
        }
    }

    render_set_call_frame_begin(s->c21.get());
    render_set_call_frame_begin(s->c13.get());
    render_set_call_frame_begin(s->c0f.get());
    render_set_call_frame_begin(s->c27.get());
    render_set_call_frame_begin(s->c1c.get());
    for (ViewportLink* l = head->next.get(); l != head; l = l->next.get()) {
        g_006a0fe0 = l->view.get();
        render::View* v = g_006a0fe0.get();
        if (u32(v->_3a8) == 0) continue;
        const u32 packet = view_packet_new(v);
        g_006a0ff4 = packet;
        g_006a0fe0->_3b4 = packet;
        v = g_006a0fe0.get();
        const f32 near_plane = v->near_plane;
        v->dirty = 1;
        v->near_plane = near_plane - 0.005f;
        g_006a0ff8 = view_packet_new(g_006a0fe0.get());
        v = g_006a0fe0.get();
        v->near_plane = near_plane;
        v->dirty = 1;
        render::pc_ups_camera(v);   // (PC: the frame's camera, for DLSS / FSR)
        g_006a0ffc = (u32(g_006a0fe0->_3b0) & 0x800000aau) == 0 ? 1u : 0u;
        level_view_pass(g_00563984.get(), g_006a0fe0->_3b0);
        ObjClass* c21 = s->c21.get();
        c21->vt->update_all(c21);
#if GOWC_GAME == 1   // (GOW1 only: GOW2's frame is src/gow2/engine/render_server.cpp render_server_frame2)
        if (u32(render::g_video._4c) == 0) continue;
#endif
        ObjClass* c13 = s->c13.get();
        c13->vt->update_all(c13);
        if (first_camera(g_006a0fe0.get())) {
            ObjClass* c0f = s->c0f.get();
            c0f->vt->update_all(c0f);
        }
        ObjClass* c27 = s->c27.get();
        c27->vt->update_all(c27);
        ObjClass* c1c = s->c1c.get();
        c1c->vt->update_all(c1c);
    }
    g_006a0fe0 = nullptr;
    render_set_call_frame_end(s->c1c.get());
    render_set_call_frame_end(s->c27.get());
    render_set_call_frame_end(s->c21.get());
    render_set_call_frame_end(s->c13.get());
    render_set_call_frame_end(s->c0f.get());
    if (u32(g_006d03ec) == 0) class3_late_update(g_006cffd0[3].get());
}

ObjClassVt make_render_server_vt() {
    ObjClassVt vt = g_server_vt;
    vt.dtor = render_server_dtor;
    vt.destroy_self = render_server_destroy_self;
    vt.update_all = render_server_frame;
    vt.alloc = render_server_alloc;
    return vt;
}
}  // namespace

const ObjClassVt g_render_server_vt = make_render_server_vt();   // @gow1 004d5830 @gow2 005165a8

// @gow1 0018ad88 @gow1 0018a430  (class 13 in 0x1bbf84) also sets up the 40 KB scratch buffer
void render_server_construct(void* obj, const ObjDef* def) {
    auto* s = static_cast<RenderServer*>(obj);
    server_alloc_in(s, def);
    s->vt = &g_render_server_vt;
    s->hdr.state = (u16(s->hdr.state) & ~0x3fu) | (u16(s->hdr.state) & 0x1fu);   // drops 0x20
    g_006a0fd4 = 0xa000;
    g_006a0fcc = 0;
    g_006a0fd0 = 0;
    g_006a0fd8 = addr_of(mem::heap_alloc(mem::heap_current(), 0xa000, 0x10));
    g_006a0fcc = u32(g_006a0fdc);
    if (u32(g_006a0fd0) < u32(g_006a0fdc)) g_006a0fd0 = u32(g_006a0fdc);
    g_006a0fe0 = 0;
    g_006a0fdc = 0;
    s->c0f = nullptr;
    s->c1c = nullptr;
    s->c13 = nullptr;
    s->c21 = nullptr;
    s->c23 = nullptr;
    s->c27 = nullptr;
}

}  // namespace gowc::engine

namespace gowc::engine {

namespace {
ObjHdr* make(u32 size, void (*ctor)(void*, const ObjDef*), const ObjDef* def) {
    void* o = mem::alloc(size);
    ctor(o, def);
    return o ? reinterpret_cast<ObjHdr*>(static_cast<u8*>(o) + 4) : nullptr;
}
}  // namespace

// @gow1 001bbf84  the manager of a class, by the definition's class id (bits 16..27)
ObjHdr* class_manager_alloc(ObjClass*, const ObjDef* def) {
    const u32 cls = (u32(*reinterpret_cast<const be<u32>*>(def)) >> 16) & 0xfff;
    switch (cls) {
    case 1: return make(0xdc, instance_set_construct, def);
    case 2: return make(0x16c, render::draw_system_construct, def);
    case 3: return class3_set_alloc(def);
    case 4: return c4_set_alloc(def);
    case 5: return server_alloc(nullptr, def);   // @gow1 001bc570 (inlined: a plain server)
    case 6: return lights_set_alloc(def);
    case 7: return c7_set_alloc(def);
    case 8: return make(0xd8, c8_set_construct, def);
    case 9: return c9_set_alloc(def);
    case 10: return clock_system_alloc(def);
    case 11: return frame_start_system_alloc(def);
    case 12: return make(0xd8, c12_set_construct, def);
    case 13: return make(0x4c, render_server_construct, def);
    case 16: return event_class_alloc_manager(def);
    case 17: return make(0xd8, levels_set_construct, def);
    case 20: return make(0xd8, c20_set_construct, def);
    case 21: return make(0x4638, system21_construct, def);
    case 23: return make(0xd8, hfsm_set_construct, def);
    case 24: return make(0xd8, sound_set_construct, def);
    case 26: return make(0xd8, c26_set_construct, def);
    case 27: return world_alloc(def);
    case 30: return make(0xd8, c30_set_construct, def);
    case 33: return make(0xd8, c21_set_construct, def);
    default: return nullptr;
    }
}

}  // namespace gowc::engine
