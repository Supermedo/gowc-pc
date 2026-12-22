// SuperMedo God of War Collection PC - decompiled GOW2: class 13, the render server (GOW1 engine/server_class.cpp
// render_server_construct). GOW2's frame scratch buffer is 0x20a000 bytes (GOW1 0xa000), and its globals sit at
// 0x7f2e4c..0x7f2e64 (GOW1 0x6a0fcc..0x6a0fe0, the frame's view state).
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "engine/engine/server.h"
#include "gow1/engine/level_set.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "gow1/render/pc_ups_camera.h"   // PC
#include "platform/pc_camera.h"          // PC feature: visibility eye anchor (issue #100)
#include "gow1/render/video.h"
#include "gow1/render/gs_layout.h"
#include "gow2/engine/coll2.h"
#include "gow2/render/effects.h"

extern "C" {
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
extern int g_ptdbg2;   // (n1 test aid: coll_level.cpp prints a point query's candidates while set)
extern gowc::be<gowc::u32> g_007f2e4c;   // the view being drawn (GOW1 0x6a0fe0)
extern gowc::be<gowc::u32> g_007f2e54;   // the scratch buffer's use: now (GOW1 0x6a0fcc)
extern gowc::be<gowc::u32> g_007f2e58;   // ... the most so far (GOW1 0x6a0fd0)
extern gowc::be<gowc::u32> g_007f2e5c;   // its size (GOW1 0x6a0fd4)
extern gowc::be<gowc::u32> g_007f2e60;   // the buffer (GOW1 0x6a0fd8)
extern gowc::be<gowc::u32> g_007f2e64;   // its cursor (GOW1 0x6a0fdc)
extern gowc::be<gowc::u32> g_008223e4;           // nonzero: fixed fog depth (emitters keep their sound)
// view_packet_new2 0x29c5f4: src/gow2/engine/view_packet2.cpp
// draw_cost_estimate2 0x2951d4: src/gow2/render/draw_system.cpp
// class3_late_update2 0x227d60: src/gow2/engine/class3_track2.cpp
extern gowc::u8 g_007f2e3c[8];                   // the viewport list {next, prev} (GOW1 0x6a0fe4)
extern gowc::be<gowc::u32> g_007f2e44;           // the game view (GOW1 0x6a0fec)
extern gowc::be<gowc::u32> g_007f2e48;           // the second game view (GOW1 0x6a0ff0)
extern gowc::be<gowc::u32> g_007f2e50;           // 1: the view being drawn shows the world (GOW1 0x6a0ffc)
extern gowc::be<gowc::u32> g_007f43b0;           // the fog
void* render_class_slot_50_zero2(ObjClass*, ObjHdr*);   // slot 0x50 (GOW1 0x38b28c; vslots_hi2.cpp)
}

namespace gowc::render {
struct FogParams;
u32 fog_params_from_keys2(FogParams* out, EffectKey* keys);   // 0x42cc04 (fog_packets2.cpp)
u32 effect_find_hash2(u32 hash, engine::ObjClass* level);   // 0x278abc (src/gow2/render/effects.cpp)
void draw_cost_estimate2();   // 0x2951d4 (src/gow2/render/draw_system.cpp)
}

namespace gowc::game {
struct GameView;
void game_view_frame2(GameView* g);   // 0x237284 (src/gow2/game/game_view2.cpp)
}  // namespace gowc::game

namespace gowc::engine {
u32 view_packet_new2(render::View* v);   // 0x29c5f4 (view_packet2.cpp)
void class3_late_update2(ObjClass* c);   // 0x227d60 (class3_track2.cpp)

void level_records_begin2();                        // 0x252718 (src/gow2/engine/world_level2.cpp)
void level_records_want2(s32 bit, u32 level);      // 0x2527b0
void level_records_update2();                      // 0x253b98
void c8_server_update(ObjClass*, ObjHdr*);   // engine/material_server.cpp (0x4238f0 is one of its copies)

struct RenderServer2 : Server {
    bep<ObjClass> c0f;   // 0x34
    bep<ObjClass> c1c;   // 0x38
    bep<ObjClass> c13;   // 0x3c
    bep<ObjClass> c21;   // 0x40
    bep<ObjClass> c23;   // 0x44
    bep<ObjClass> c27;   // 0x48
};
GOWC_SIZE(RenderServer2, 0x4c);

void c0f_set_construct2(void* obj, const ObjDef* def);   // render_sets.cpp
void c13_set_construct2(void* obj, const ObjDef* def);
void c1c_set_construct2(void* obj, const ObjDef* def);
void c21_set_construct2(void* obj, const ObjDef* def);
void c27_set_construct2(void* obj, const ObjDef* def);

namespace {
be<u32>& fog_u32(u8* f, u32 off) { return *reinterpret_cast<be<u32>*>(f + off); }
be<f32>& fog_f32(u8* f, u32 off) { return *reinterpret_cast<be<f32>*>(f + off); }
}  // namespace

// @gow2 002c5324  GOW1 light_target_view_depth 0x142844: the fog's depth range for a view. With 0x8223e4 set, or
// once its settings (+0x40, copied from the +0x1c source when the stamp +0x30 is current) are live (+0x2c):
// its keys cleared, flag bits 1-2 cleared, depth = min(2 * +0x8c, 524287) and +0x190 = 1. A new stamp with live
// settings resets them (+0x8c = 0x10000, 0.5 / 1.0 weights, +0xbc = -1) first; with none the depth is 524287 and
// +0x190 = 0. The view's zscale takes the depth (dirty when it changed).
void fog_view_depth2(u32 fog, render::View* v) {
    u8* f = ptr<u8>(fog);
    auto* effect = ptr<render::RenderEffect>(fog);
    bool live = u32(g_008223e4) != 0;
    if (!live) {
        render::render_effect_ramps2(effect);
        const u32 stamp = u32(render::g_video.frame);   // TOC 0x5400c8 = 0x822664 (c19: was g_00822658 + 0xc, own storage)
        bool check = true;
        if (u32(fog_u32(f, 0x30)) == stamp) {
            if (u32(fog_u32(f, 0x1c)) != 0) {
                render::fog_params_from_keys2(ptr<render::FogParams>(fog + 0x40), ptr<render::EffectKey>(u32(fog_u32(f, 0x1c))));
                f[0x2c] = 1;
                live = true;
                check = false;
            }
        } else {
            fog_u32(f, 0x30) = stamp;
        }
        if (check) {
            if (f[0x2c] != 0) {
                std::memset(f + 0x50, 0, 0x30);
                fog_u32(f, 0x8c) = 0x10000u;
                fog_f32(f, 0x84) = 0.5f;
                fog_u32(f, 0x98) = 0u;
                fog_f32(f, 0x9c) = 1.0f;
                fog_u32(f, 0xbc) = 0xffffffffu;
                fog_u32(f, 0xc0) = 0u;
                fog_u32(f, 0x80) = 0u;
                fog_f32(f, 0x88) = 1.0f;
                fog_u32(f, 0x90) = 0u;
                fog_u32(f, 0x94) = 0u;
                f[0xa0] = 0;
                fog_u32(f, 0xb8) = 0u;
                f[0x2c] = 0;
                live = true;
            }
        }
    }
    render::render_effect_keys_clear(effect);
    fog_u32(f, 0x10) = u32(fog_u32(f, 0x10)) & ~6u;
    f32 z = 524287.0f;
    if (live) {
        const f32 d = f32(s32(u32(fog_u32(f, 0x8c)) << 1));
        if (d < z) z = d;
        fog_u32(f, 0x190) = 1u;
    } else {
        fog_u32(f, 0x190) = 0u;
    }
    if (f32(v->zscale) != z) {
        v->zscale = z;
        v->dirty = 1;
    }
}

// ---- the frame

namespace {
struct ViewportLink2 {
    bep<ViewportLink2> next;    // 0x00
    bep<ViewportLink2> prev;    // 0x04
    bep<render::View> view;     // 0x08
};
// the viewport list and the frame's view state (GOW2 0x7f2e3c; GOW1 0x6a0fe4.. 0x6a0ffc)
ViewportLink2* viewports() { return reinterpret_cast<ViewportLink2*>(g_007f2e3c); }
// the view's first camera object (null with none)
u8* first_camera2(render::View* v) {
    auto* head = reinterpret_cast<render::ViewLink*>(&v->cameras);
    render::ViewLink* l = v->cameras.next.get();
    return l != head ? reinterpret_cast<u8*>(l->camera.get()) : nullptr;
}
u32 camera_flags(const u8* cam) { return *reinterpret_cast<const be<u32>*>(cam + 0x100); }
void call_slot(ObjClass* c, u32 off) {
    reinterpret_cast<void (*const*)(ObjClass*)>(reinterpret_cast<const u8*>(c->vt.get()))[off / 4](c);
}
// the views' camera allows drawing (no camera, or its flag 8)
bool camera_draws(render::View* v) {
    const u8* cam = first_camera2(v);
    return !cam || (camera_flags(cam) & 8);
}
}  // namespace

// @gow2 0027f934  GOW1 render_server_frame 0x18a6c8: the VRAM pools' maps copied, the game views' frames, the
// shapes' view begin; each live view whose camera has flag 0x10 and that draws the world (no bit of 0x800000aa)
// lists the collision table 5 contacts at the camera (instances: their effect hook 0x2527b0; effects (class 0xd):
// key 1 with (depth + sum) * scale); the shapes' view pass; the fog's depth for the views it covers; the render
// sets' frame begin (slot 0x5c); each live view: its two packets (the second with the near plane 0.005 further out),
// then (no camera or one with flag 8) classes 0x1b and 0x11's update_alls and, with a camera, class 0xf's; then
// 0x2951d4, a second pass over the views for classes 0x20 and 0x17; the sets' frame end (slot 0x60), class 3's late
// players.
void render_server_frame2(ObjClass* c) {
    auto* s = reinterpret_cast<RenderServer2*>(c);
    render::vram_pools_copy();
    if (g_007f2e44) game::game_view_frame2(ptr<game::GameView>(u32(g_007f2e44)));
    if (g_007f2e48) game::game_view_frame2(ptr<game::GameView>(u32(g_007f2e48)));
    level_records_begin2();
    ViewportLink2* head = viewports();
    static const bool eyelog = std::getenv("GOWC_EYELOG") != nullptr;   // (n1 test aid)
    u32 eye_views = 0, eye_cam = 0, eye_flags = 0;
    for (ViewportLink2* l = head->next.get(); l != head; l = l->next.get()) {
        render::View* v = l->view.get();
        if (u32(v->_3a8) == 0) continue;
        u8* cam = first_camera2(v);
        if (eyelog && cam && !eye_cam) { eye_cam = addr_of(cam); eye_flags = camera_flags(cam); }
        if (!cam || !(camera_flags(cam) & 0x10)) continue;
        ++eye_views;
        auto* n = reinterpret_cast<WorldNode*>(cam);
        const Mat4* m = &n->local;
        if (s16(n->joint) != kJointNone) {
            if (u64(n->stamp) != u64(g_xform_stamp)) node_update_world(n, g_xform_stamp);
            m = &n->world;
        }
        if ((u32(v->_3b0) & 0x800000aau) != 0) continue;
        Vec4 eye;
        eye.x = f32(m->m[12]);
        eye.y = f32(m->m[13]);
        eye.z = f32(m->m[14]);
        eye.w = f32(m->m[15]);
        // PC feature (no PS3 counterpart): when pc_camera moved the gameplay camera (CameraDistance, right-stick
        // nudge, free cam or photo mode), query visibility hulls & render effects at the unmodified PS3 camera eye
        // so stepping outside a table-5 visibility hull never deactivates level assets (issue #100), and union any
        // additional level-asset slots (cls == 1 only, never double-applying cls == 0xd effects) at the moved eye.
        float vis_eye[3];
        const bool have_vis_eye = platform::pc_camera::visibility_eye(vis_eye);
        const Vec4 query_eye = have_vis_eye ? Vec4{vis_eye[0], vis_eye[1], vis_eye[2], eye.w} : eye;
        CollHitList2 hits;
        const s32 count = coll_level_point_query2(5, 0, query_eye, 1, &hits);
        if (std::getenv("GOWC_EYELOG")) {   // (n1 test aid: the camera eye and the level zones it is in, when they change)
            static u64 last_sig = ~0ull;
            u64 sig = u64(count);
            for (s32 i = 0; i < count; ++i) sig = sig * 1000003u + u32(hits.e[i].mat_id) * 31u + u32(hits.e[i].group);
            if (sig != last_sig) {
                last_sig = sig;
                std::fprintf(stderr, "[eye] %.1f %.1f %.1f cam %08x owner %08x joint %d zones %d:", f32(query_eye.x), f32(query_eye.y), f32(query_eye.z), addr_of(cam), addr_of(n->owner.get()), s32(s16(n->joint)), count);
                for (s32 i = 0; i < count; ++i) std::fprintf(stderr, " %08x/%08x", u32(hits.e[i].group), u32(hits.e[i].mat_id));
                std::fprintf(stderr, "\n");
                if (std::getenv("GOWC_EYEDUMP")) {   // (the query again, its candidates and hulls printed)
                    CollHitList2 again;
                    g_ptdbg2 = 1;
                    coll_level_point_query2(5, 0, query_eye, 1, &again);
                    g_ptdbg2 = 0;
                }
            }
        }
        for (s32 i = 0; i < count; ++i) {
            const CollHitEntry2& e = hits.e[i];
            const u32 o = render::effect_find_hash2(u32(e.mat_id), ptr<ObjClass>(u32(e.group)));
            if (!o) continue;
            const u16 cls = *ptr<be<u16>>(o + 2);
            if (cls == 1) {
                level_records_want2(s32(u32(*ptr<be<u32>>(o + 0x50))), u32(e.group));
            } else if (cls == 0xd) {
                render::render_effect_key_add(ptr<render::RenderEffect>(u32(*ptr<be<u32>>(o + 8))), 1, o,
                                              (f32(e.depth) + f32(e.sum)) * f32(e.scale));
            }
        }
        if (have_vis_eye) {
            CollHitList2 extra;
            const s32 ecount = coll_level_point_query2(5, 0, eye, 1, &extra);
            for (s32 i = 0; i < ecount; ++i) {
                const CollHitEntry2& e = extra.e[i];
                const u32 o = render::effect_find_hash2(u32(e.mat_id), ptr<ObjClass>(u32(e.group)));
                if (o && *ptr<be<u16>>(o + 2) == 1)
                    level_records_want2(s32(u32(*ptr<be<u32>>(o + 0x50))), u32(e.group));
            }
        }
    }
    if (eyelog) {
        static u32 last = ~0u;
        const u32 sig = eye_views ? 1u : (eye_cam ^ eye_flags ^ 0x80000000u);
        if (sig != last) {
            last = sig;
            if (!eye_views) std::fprintf(stderr, "[eye] no view with a flag-0x10 camera (first camera %08x flags %08x)\n", eye_cam, eye_flags);
        }
    }
    level_records_update2();
    if (u32(g_007f43b0) != 0) {
        const u32 mask = *ptr<be<u32>>(u32(g_007f43b0) + 0xc);
        for (ViewportLink2* l = head->next.get(); l != head; l = l->next.get()) {
            render::View* v = l->view.get();
            if (u32(v->_3a8) == 0 || (mask & u32(v->_3b0)) == 0) continue;
            fog_view_depth2(u32(g_007f43b0), v);
        }
    }
    call_slot(s->c21.get(), 0x5c);
    call_slot(s->c13.get(), 0x5c);
    call_slot(s->c0f.get(), 0x5c);
    call_slot(s->c27.get(), 0x5c);
    call_slot(s->c1c.get(), 0x5c);
    for (ViewportLink2* l = head->next.get(); l != head; l = l->next.get()) {
        g_007f2e4c = addr_of(l->view.get());
        render::View* v = l->view.get();
        if (u32(v->_3a8) == 0) continue;
        v->_3b4 = view_packet_new2(v);
        v = ptr<render::View>(u32(g_007f2e4c));
        const f32 near_plane = v->near_plane;
        v->dirty = 1;
        v->near_plane = near_plane - 0.005f;
        v = ptr<render::View>(u32(g_007f2e4c));
        v->_3bc = view_packet_new2(v);
        v = ptr<render::View>(u32(g_007f2e4c));
        v->near_plane = near_plane;
        v->dirty = 1;
        v = ptr<render::View>(u32(g_007f2e4c));
        render::pc_ups_camera(v);   // (PC: the frame's camera, for DLSS / FSR)
        g_007f2e50 = (u32(v->_3b0) & 0x800000aau) == 0 ? 1u : 0u;
        if (!camera_draws(v)) continue;
        call_slot(s->c21.get(), 0x0c);
        call_slot(s->c13.get(), 0x0c);
        if (!first_camera2(ptr<render::View>(u32(g_007f2e4c)))) continue;
        call_slot(s->c0f.get(), 0x0c);
    }
    render::draw_cost_estimate2();
    for (ViewportLink2* l = head->next.get(); l != head; l = l->next.get()) {
        render::View* v = l->view.get();
        g_007f2e4c = addr_of(v);
        if (u32(v->_3a8) == 0) continue;
        g_007f2e50 = (u32(v->_3b0) & 0x800000aau) == 0 ? 1u : 0u;
        if (!camera_draws(v)) continue;
        call_slot(s->c27.get(), 0x0c);
        call_slot(s->c1c.get(), 0x0c);
    }
    g_007f2e4c = 0;
    call_slot(s->c1c.get(), 0x60);
    call_slot(s->c27.get(), 0x60);
    call_slot(s->c21.get(), 0x60);
    call_slot(s->c13.get(), 0x60);
    call_slot(s->c0f.get(), 0x60);
    class3_late_update2(obj_class_by_index(3));
}

namespace {
// (GOW2 0x423904 / 0x423cb0; the tags are on server_class.cpp's render_server_dtor / _destroy_self)
void render_server_dtor2(ObjClass*) {}
void render_server_destroy_self2(ObjClass* c) { mem::free_checked(c); }

// @gow2 0027f658  GOW1 render_server_alloc 0x189ff8: the renderer's managers by GOW2 class id (no class 0x23)
ObjHdr* render_server_alloc2(ObjClass* c, const ObjDef* def) {
    auto* s = reinterpret_cast<RenderServer2*>(c);
    auto made = [&](bep<ObjClass>& field, void (*ctor)(void*, const ObjDef*)) {
        void* o = mem::alloc(0xd8);
        ctor(o, def);
        field = static_cast<ObjClass*>(o);
        return o ? reinterpret_cast<ObjHdr*>(static_cast<u8*>(o) + 4) : nullptr;
    };
    switch ((u32(*reinterpret_cast<const be<u32>*>(def)) >> 16) & 0xfff) {
    case 0x0f: return made(s->c0f, c0f_set_construct2);
    case 0x11: return made(s->c13, c13_set_construct2);
    case 0x17: return made(s->c1c, c1c_set_construct2);
    case 0x1b: return made(s->c21, c21_set_construct2);
    case 0x20: return made(s->c27, c27_set_construct2);
    default: return nullptr;
    }
}

ObjClassVt make_render_server_vt2() {
    ObjClassVt vt = g_server_vt;
    vt.dtor = render_server_dtor2;
    vt.destroy_self = render_server_destroy_self2;
    vt.update_all = render_server_frame2;
    vt.slot_2c = reinterpret_cast<void (*)(ObjClass*)>(c8_server_update);
    vt.alloc = render_server_alloc2;
    vt.slot_50 = render_class_slot_50_zero2;
    return vt;
}
}  // namespace

const ObjClassVt g_render_server_vt2 = make_render_server_vt2();   // (GOW2 0x5165a8)

// @gow2 00280188 @gow2 00280024  (class 13 in 0x2b0dcc) GOW1 render_server_construct 0x18ad88 with a 0x20a000-byte scratch buffer
void render_server_construct2(void* obj, const ObjDef* def) {
    auto* s = static_cast<RenderServer2*>(obj);
    server_alloc_in(s, def);
    s->vt = &g_render_server_vt2;
    s->hdr.state = (u16(s->hdr.state) & ~0x3fu) | (u16(s->hdr.state) & 0x1fu);   // drops 0x20
    g_007f2e5c = 0x20a000;
    g_007f2e54 = 0;
    g_007f2e58 = 0;
    g_007f2e60 = addr_of(mem::heap_alloc(mem::heap_current(), 0x20a000, 0x10));
    g_007f2e54 = u32(g_007f2e64);
    if (u32(g_007f2e58) < u32(g_007f2e64)) g_007f2e58 = u32(g_007f2e64);
    g_007f2e4c = 0;
    g_007f2e64 = 0;
    s->c27 = nullptr;
    s->c0f = nullptr;
    s->c1c = nullptr;
    s->c13 = nullptr;
    s->c21 = nullptr;
    s->c23 = nullptr;
}

}  // namespace gowc::engine
