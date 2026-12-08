// SuperMedo God of War Collection PC - decompiled GOW2: class 0xf's level object, the model server (GOW1
// engine/pooled_server.cpp C0fServer / c0f_server_make 0x38cf08 / constructor 0x19198c / g_c0f_server_vt
// 0x4d5b90). The layout is GOW1's (0x6c bytes over the class 33-style server); the table is GOW2's (0x5168d0).
#include <cmath>
#include <cstdlib>

#include "gow1/engine/camera.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"
#include "sdk/libc.h"

extern "C" {
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
// not decompiled yet (GOW2): the model server's slots (vtable 0x5168d0); pooled_server.cpp is not built for gow2
extern gowc::be<gowc::u32> g_007f2e4c;                // the view being drawn (GOW1 0x6a0fe0)
extern gowc::be<gowc::u32> g_007f0790;                // the shadow camera switch (shadow_volume.cpp)
}

namespace gowc::render { void shadow_camera(engine::Mat4* M); }   // src/gow2/render/shadow_volume.cpp

namespace gowc::engine { void c13_obj_free2(ObjClass* c, ObjHdr* o); }   // 0x28e230 (c13_frame2.cpp)
namespace gowc::engine {

extern const HeapArrayVt g_class8_array_vt;          // 0x511fa8 (src/engine/engine/heap_arrays.cpp)
extern const HeapArrayVt g_model_data_array_vt;      // (GOW2 0x5167f0)
extern const HeapArrayVt g_model_data_array_vt_b;    // 0x516828

// @gow2 00425370  (GOW1 model_desc_make_empty 0x38cd20; slot 0x38) a model description with no record behind it
// (0xb8 bytes): id 0x2000f, no link ring, the three arrays at +0x18 / +0x30 / +0x48 empty on the current heap
// (class 8 and two model data arrays), +0x60 = 0, +0x68 = 0, +0x70 = ~0; the rest left as allocated. Checked against
// the asm (tools/gow2_diff.py).
u32 model_desc_make_empty2(ObjClass*) {
    auto* d = static_cast<u8*>(mem::alloc(0xb8));
    *reinterpret_cast<be<u32>*>(d + 4) = 0u;
    *reinterpret_cast<be<u32>*>(d + 0) = 0x2000fu;
    heap_array_init(reinterpret_cast<HeapArray*>(d + 0x18), &g_class8_array_vt, 0);
    heap_array_init(reinterpret_cast<HeapArray*>(d + 0x30), &g_model_data_array_vt, 0);
    heap_array_init(reinterpret_cast<HeapArray*>(d + 0x48), &g_model_data_array_vt_b, 0);
    *reinterpret_cast<be<u64>*>(d + 0x68) = 0ull;
    *reinterpret_cast<be<u32>*>(d + 0x60) = 0u;
    *reinterpret_cast<be<u64>*>(d + 0x70) = ~0ull;
    return addr_of(d);
}

void c0f_server_frame_begin2(ObjClass* cl);   // 0x288e5c (below)
void model_obj_draw2(ObjClass* c, ModelObj* o, u32 inside);   // 0x28aa14 (src/gow2/engine/model_draw2.cpp)
void c0f_server_update_all2(ObjClass* cl);    // 0x28b91c (below)
void c27_frame_begin(ObjClass* c);            // 0x2964b0 (src/engine/engine/stencil_volume_frame.cpp)
void c27_update_all2(ObjClass* c);            // 0x296668 (src/gow2/engine/stencil_volume2.cpp)

ObjHdr* c27_alloc(ObjClass* c, const ObjDef* def);   // 0x4265a0 (src/engine/engine/stencil_volume_make.cpp)
ObjHdr* c1c_alloc(ObjClass* c, const ObjDef* def);   // 0x2d7444 (the same file)
void c1c_free(ObjClass* c, ObjHdr* o);               // 0x2d73fc

void c0f_server_dtor(ObjClass* c);   // 0x288298 (src/engine/engine/server_dtors.cpp)
void c0f_server_destroy_self(ObjClass* c);   // 0x2891d0
bool c0f_model_can_deactivate(ObjClass* c, ObjHdr* o);   // 0x4252bc
bool c0f_model_can_activate(ObjClass* c, ObjHdr* o);   // 0x424fa0

void c13_server_dtor(ObjClass* c);   // 0x290320 (src/engine/engine/server_dtors.cpp)
void c13_server_destroy_self(ObjClass* c);   // 0x2915ec (src/engine/engine/server_dtors.cpp)

struct RecordHeader;
ObjHdr* model_record_load2(ObjClass*, RecordHeader* rec, u8* data);   // 0x287f60 (model_record2.cpp)
void model_level_end2(ObjClass*, void*, ObjHdr* o);                  // 0x4250dc
ObjHdr* model_obj_alloc2(ObjClass*, const ObjDef*);                  // 0x425078 (model_record2.cpp)
void model_obj_free2(ObjClass*, ObjHdr* o);                          // 0x425030 (model_record2.cpp)

void pooled_register(ObjClass*);                                 // render/texture_server.cpp
bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef*);
bool obj_class_construct(ObjClass*, ObjHdr*, const ObjDef*);     // obj_class.cpp
ObjHdr* obj_class_find_existing(ObjClass*, const ObjDef*);
void obj_class_slot_28(ObjClass*, ObjHdr*);
struct FlashServer2;
void c21_server_init2(FlashServer2* s, const ObjDef* def, const ObjClassVt* vt);   // flash_server.cpp
void flash_server_frame_end(ObjClass*);                                              // flash_server.cpp

namespace {
// class 15's server (GOW1 C0fServer): the class 33-style server (0x50 bytes) and its own words
struct C0fServer2 : PooledServer {
    be<u32> _4c;                            // 0x4c 2
    be<u32> _50, _54, _58, _5c, _60, _64;   // 0x50
    bep<mem::Pool> items;                   // 0x68 0x24-byte items
};
GOWC_SIZE(C0fServer2, 0x6c);
}  // namespace

const RenderServerVt g_c0f_server_vt2 = {{   // (GOW2 0x5168d0, GOW1 g_c0f_server_vt 0x4d5b90)
    c0f_server_dtor, c0f_server_destroy_self, pooled_register, c0f_server_update_all2, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(model_record_load2), reinterpret_cast<void (*)(ObjClass*)>(model_level_end2),
    obj_class_pause_all, obj_class_resume_all, gowc::engine::model_desc_make_empty2, obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44,
    obj_class_slot_48, model_obj_alloc2, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28), model_obj_free2,
    pooled_construct, reinterpret_cast<bool (*)(ObjClass*)>(obj_class_construct), c0f_model_can_deactivate, c0f_model_can_activate,
    obj_class_find_existing,},
    c0f_server_frame_begin2, flash_server_frame_end,
};

// @gow2 00287c04 @gow2 002874e0  the model server's constructor (GOW1 0x19198c / 0x191268): the class 33-style
// server with this table, no longer new, its words cleared and a pool of 0x24-byte items
void c0f_server_construct2(C0fServer2* s, const ObjDef* def) {
    c21_server_init2(reinterpret_cast<FlashServer2*>(s), def, &g_c0f_server_vt2);
    s->hdr.state = u16(s->hdr.state) & ~kObjStateNew;
    s->_5c = 0;
    s->_60 = 0;
    s->_64 = 0;
    s->_54 = 0;
    s->_58 = 0;
    s->_50 = 0;
    s->items = mem::pool_create(mem::heap_current(), 0x24, 0, 0x10, 4);
}

u32 sphere_tree_size(u32 n);   // src/engine/engine/sphere_tree.cpp

// @gow2 00287e28  GOW1 c0f_sphere_tree_alloc 0x191bb0 (pooled_server_b.cpp): the server's still models (not dying,
// owner without bit 2 of the halfword at +0xf0 -- GOW1 tests the word --, mask +0xc0 without bit 62; at most
// 0x400) counted into _54, _58 cleared, the old buffer _50 freed, and with any model a new one on the world
// level's heap (+0x44 -> +0x9c; GOW1 +0x74), 32-aligned: the model table (_50) and the tree's nodes (_5c) after it
void c0f_sphere_tree_alloc2(ObjClass* c) {
    auto w32 = [](void* b, u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(b) + off); };
    s32 n = 0;
    for (ObjLink* l = c->active.get(); l; l = l->next.get()) {
        ObjHdr* h = obj_from_active_link(l);
        if (u16(h->state) & 3) continue;
        if (u16(*ptr<be<u16>>(u32(w32(h, 0x18)) + 0xf0)) & 2) continue;
        if (u64(*reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(h) + 0xc0)) & 0x4000000000000000ull) continue;
        if (n > 0x3ff) break;
        ++n;
    }
    w32(c, 0x54) = u32(n);
    w32(c, 0x58) = 0u;
    if (u32(w32(c, 0x50)) != 0) mem::free(ptr<void>(u32(w32(c, 0x50))));
    if (n <= 0) return;
    mem::heap_push(ptr<mem::Heap>(u32(w32(ptr<u8>(u32(w32(c, 0x44))), 0x9c))));
    const u32 nodes = sphere_tree_size(u32(n));
    void* buf = mem::heap_alloc(mem::heap_current(), (u32(n) + nodes * 5) * 4, 0x20);
    w32(c, 0x50) = addr_of(buf);
    w32(c, 0x5c) = u32(n) * 4 + addr_of(buf);
    mem::heap_pop();
}

void c0f_model_frame_begin(ObjClass*, ObjHdr* h);   // 0x285958 (src/engine/engine/sphere_tree.cpp)
BoundSphere* sphere_merge(BoundSphere* out, const BoundSphere* a, const BoundSphere* b);   // 0x285a18
BoundSphere* sphere_tree_build(BoundSphere* out, BoundSphere* e, BoundSphere* tree, s32 node, s32 lo, s32 hi,
                               s32 cap);   // 0x285c38

namespace {
// @gow2 002888dc  GOW1 c0f_build_sphere_tree 0x1923c0 (pooled_server.cpp): GOW2 tests the owner's halfword at +0xf0,
// takes the heap from the world level's +0x9c, reads the part's joint (+0x14) and count (+8) as halfwords and its
// sphere at +4 after the counted words (GOW1 +0x3c), and sets bit 1 of the animation's halfword +0x28
void c0f_build_sphere_tree2(C0fServer2* c) {
    auto w32 = [](void* b, u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(b) + off); };
    auto h16 = [](void* b, u32 off) -> be<u16>& { return *reinterpret_cast<be<u16>*>(static_cast<u8*>(b) + off); };
    auto model_of = [&](u8* h) { return ptr<Model>(u32(w32(ptr<u8>(u32(w32(h, 0x18))), 0xfc))); };
    if (u32(c->_50)) {
        ObjHdr* list[0x400];
        s32 n = 0;
        for (ObjLink* l = c->active.get(); l; l = l->next.get()) {
            ObjHdr* h = obj_from_active_link(l);
            if (u16(h->state) & 3) continue;
            if (u16(h16(ptr<u8>(u32(w32(h, 0x18))), 0xf0)) & 2) continue;
            if (u64(*reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(h) + 0xc0)) & 0x4000000000000000ull) continue;
            if (n > 0x3ff) break;
            list[n++] = h;
        }
        c->_58 = u32(n);
        if (n > 0) {
            mem::heap_push(ptr<mem::Heap>(u32(w32(ptr<u8>(u32(w32(c, 0x44))), 0x9c))));
            const u32 nodes = sphere_tree_size(u32(n));
            auto* e = static_cast<BoundSphere*>(mem::heap_alloc(mem::heap_current(), u32(n) * 0x14, 0x20));
            mem::heap_pop();
            BoundSphere acc{};   // (a model without parts keeps the previous one's)
            for (s32 k = 0; k < n; ++k) {
                u8* h = reinterpret_cast<u8*>(list[k]);
                const u32 parts = u32(w32(h, 0xe4));
                for (u32 j = 0; j < parts; ++j) {
                    u8* part = ptr<u8>(u32(ptr<be<u32>>(u32(w32(h, 0xe8)))[j]));
                    Model* model = model_of(h);
                    const s32 joint = s32(u32(u16(h16(part, 0x14))));
                    Mat4 m;
                    if (u64(model->stamp) == u64(g_xform_stamp)) m = model->world_joints.get()[joint];
                    else model_joint_world(&m, model, joint);
                    // the part's sphere is a BoundSphere (radius +4, centre +8; 0x288b00..0x288b70)
                    const auto* b = reinterpret_cast<const BoundSphere*>(part + (u32(u16(h16(part, 8))) + 5) * 4 + 4);
                    const f32 x = b->x, y = b->y, z = b->z;
                    auto M = [&](u32 i) { return f32(m.m[i]); };
                    BoundSphere sp{};
                    sp.x = std::fmaf(M(8), z, std::fmaf(M(0), x, M(4) * y)) + M(12);
                    sp.y = std::fmaf(M(9), z, std::fmaf(M(1), x, M(5) * y)) + M(13);
                    sp.z = std::fmaf(M(10), z, std::fmaf(M(2), x, M(6) * y)) + M(14);
                    sp.r = std::sqrt(std::fmaf(M(2), M(2), std::fmaf(M(0), M(0), M(1) * M(1)))) * f32(b->r);
                    // (the PS3 also leaves the centre and radius in 0x7f3f84, as GOW1 does in 0x6a20f8)
                    if (j == 0) {
                        acc = sp;
                    } else {
                        BoundSphere merged;
                        sphere_merge(&merged, &sp, &acc);
                        acc = merged;
                    }
                }
                ptr<be<u32>>(u32(c->_50))[k] = addr_of(h);
                *reinterpret_cast<be<s16>*>(h + 0x11a) = s16(k);
                if (Obj* anim = model_of(h)->anim.get()) h16(anim, 0x28) = u16(u16(h16(anim, 0x28)) | 2);
                e[k] = acc;
                e[k].index = s16(k);
                e[k]._2 = 0;
            }
            auto* tree = ptr<BoundSphere>(u32(c->_5c));
            for (u32 i = 0; i < nodes; ++i) {
                tree[i]._2 = 0;
                tree[i].z = 0.0f;
                tree[i].y = 0.0f;
                tree[i].x = 0.0f;
                tree[i].r = 0.0f;
                tree[i].index = -0x2a;
            }
            BoundSphere root;
            sphere_tree_build(&root, e, tree, 1, 0, n, s32(nodes));
            mem::free(e);
        }
    }
    c->_60 = 1;
    c->_64 = 0;
}
}  // namespace

namespace {
// @gow2 0028b4e0  GOW1 c0f_tree_draw 0x194ffc (pooled_server.cpp), the same walk: GOW2 takes the drawn view from
// 0x7f2e4c, its level bits from +0x3b4 and the model's view bits as a word (+0xd8); its fifth argument (0x3f from
// update_all) is not read
void c0f_tree_draw2(ObjClass* cl, BoundSphere* tree, const Mat4* v, u32 node, u32 /*planes*/) {
    auto* c = reinterpret_cast<C0fServer2*>(cl);
    auto* view = ptr<render::View>(u32(g_007f2e4c));
    auto* table = ptr<be<u32>>(u32(c->_50));
    const u32 bits = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(view) + 0x3b4));
    auto V = [&](u32 i) { return f32(v->m[i]); };
    u32 stack[32];
    u32 sp = 0;
    for (;;) {
        const BoundSphere& s = tree[node - 1];
        const f32 x = s.x, y = s.y, z = s.z, r = s.r;
        if (s16(s.index) != -1) {
            auto* h = ptr<ObjHdr>(u32(table[s16(s.index)]));
            static const bool no_view_cull = std::getenv("GOWC_NOVIEWCULL") != nullptr;   // (PC test aid)
            if (h && no_view_cull && (bits & u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(h) + 0xd8)))) {
                model_obj_draw2(cl, reinterpret_cast<ModelObj*>(h), 0);
            } else if (h && (bits & u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(h) + 0xd8)))) {
                const f32 cz = std::fmaf(z, V(10), std::fmaf(x, V(2), V(6) * y)) + V(14);
                const f32 nearp = view->near_plane, farp = view->far_plane;
                if (!(cz - r >= nearp) && !(cz + r <= farp)) {
                    u32 in = nearp > cz + r ? 0x20 : 0;
                    if (cz - r > farp) in |= 0x10;
                    const f32 xs = (std::fmaf(z, V(8), std::fmaf(x, V(0), V(4) * y)) + V(12)) * f32(view->planes[0].x);
                    const f32 xd = cz * f32(view->planes[0].z);
                    if (!(std::fabs(xs) - r >= xd)) {
                        if (xs + xd > r) in |= 1;
                        if (xd - xs > r) in |= 2;
                        const f32 ys =
                            (std::fmaf(z, V(9), std::fmaf(x, V(1), V(5) * y)) + V(13)) * f32(view->planes[1].y);
                        const f32 yd = cz * f32(view->planes[1].z);
                        if (!(std::fabs(ys) - r >= yd)) {
                            if (ys + yd > r) in |= 8;
                            if (yd - ys > r) in |= 4;
                            model_obj_draw2(cl, reinterpret_cast<ModelObj*>(h), (in & 0x3f) == 0x3f);
                        }
                    }
                }
            }
        } else {
            const f32 cz = V(14) + std::fmaf(V(10), z, std::fmaf(x, V(2), V(6) * y));
            const f32 xs = (V(12) + std::fmaf(V(8), z, std::fmaf(V(0), x, V(4) * y))) * f32(view->planes[0].x);
            const f32 ys = (V(13) + std::fmaf(V(9), z, std::fmaf(V(1), x, V(5) * y))) * f32(view->planes[1].y);
            static const bool no_view_cull2 = std::getenv("GOWC_NOVIEWCULL") != nullptr;   // (PC test aid)
            if (no_view_cull2 || !(cz - r >= f32(view->near_plane)) && !(cz + r <= f32(view->far_plane)) &&
                !(cz * f32(view->planes[0].z) <= std::fabs(xs) - r) &&
                !(cz * f32(view->planes[1].z) <= std::fabs(ys) - r)) {
                stack[sp++] = node * 2;
                node = node * 2 + 1;
                continue;
            }
        }
        if (sp == 0) return;
        node = stack[--sp];
    }
}
}  // namespace

// @gow2 0028b91c  GOW1 c0f_server_update_all 0x195520 (pooled_server.cpp): with the drawn view (its +0x3b4) showing
// the class (+0x48), each active model in the view (+0xd8) that is not in the sphere tree is drawn; then, with a
// tree, the view's first camera's world matrix (the shadow camera's when the switch is on, a GOW2 addition) gives
// it a fresh inverse when it moved, and the tree is drawn through that inverse (all six planes, mask 0x3f)
void c0f_server_update_all2(ObjClass* cl) {
    auto* c = reinterpret_cast<C0fServer2*>(cl);
    u8* view = ptr<u8>(u32(g_007f2e4c));
    const u32 bits = u32(*reinterpret_cast<be<u32>*>(view + 0x3b4));
    const bool tree = u32(c->_60) && u32(c->_58) != 0;
    if (!(bits & u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(cl) + 0x48)))) return;
    auto in_view = [&](ObjHdr* h) { return (bits & u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(h) + 0xd8))) != 0; };
    if (!tree) {
        for (ObjLink* l = cl->active.get(); l; l = l->next.get()) {
            ObjHdr* h = obj_from_active_link(l);
            if (in_view(h)) model_obj_draw2(cl, reinterpret_cast<ModelObj*>(h), 0);
        }
        return;
    }
    for (ObjLink* l = cl->active.get(); l; l = l->next.get()) {
        ObjHdr* h = obj_from_active_link(l);
        if (!in_view(h)) continue;
        if (*reinterpret_cast<be<s16>*>(reinterpret_cast<u8*>(h) + 0x11a) >= 0) continue;
        model_obj_draw2(cl, reinterpret_cast<ModelObj*>(h), 0);
    }
    auto* head = reinterpret_cast<render::ViewLink*>(view + 0x360);
    render::ViewLink* first = head->next.get();
    Camera* cam = first != head ? first->camera.get() : nullptr;   // (the PS3 reads through null)
    const Mat4* world = &cam->local;
    if (s16(cam->joint) != kJointNone) {
        if (u64(cam->stamp) != u64(g_xform_stamp)) node_update_world(cam, g_xform_stamp);
        world = &cam->world;
    }
    Mat4 m = *world;
    if (u64(cam->_f0) < u64(cam->stamp)) {
        if (u32(g_007f0790) != 0) render::shadow_camera(&m);
        cam->_f0 = u64(cam->stamp);
        Mat4 inv;
        render::mat4_inverse_rigid(&inv, &m);
        cam->projection = inv;
        cam->dirty = u32(cam->dirty) | 1;
    }
    Mat4 v = cam->projection;
    c0f_tree_draw2(cl, ptr<BoundSphere>(u32(c->_5c)), &v, 1, 0x3f);
}

// @gow2 00288e5c  GOW1 c0f_server_frame_begin 0x192940: slot 0x6c, the models' frame begins (dying ones
// deactivated, paused ones skipped); the tree rebuilt once it has been out of date (_60 = 0) for three frames
void c0f_server_frame_begin2(ObjClass* cl) {
    auto* c = reinterpret_cast<C0fServer2*>(cl);
    for (ObjLink* l = cl->active.get(); l;) {
        ObjHdr* h = obj_from_active_link(l);
        l = l->next.get();
        if (u16(h->state) & kObjStatePaused) continue;
        if (u16(h->state) & 3) cl->vt->deactivate(cl, h);
        else c0f_model_frame_begin(cl, h);
    }
    if (u32(c->_60)) return;
    c->_64 = u32(c->_64) + 1;
    if (u32(c->_64) > 2) c0f_build_sphere_tree2(c);
}

// @gow2 00425104  class 0xf's levels' slot 0x4c (GOW1 c0f_server_make 0x38cf08)
ObjHdr* c0f_server_make2(ObjClass*, const ObjDef* def) {
    auto* s = static_cast<C0fServer2*>(mem::alloc(sizeof(C0fServer2)));
    c0f_server_construct2(s, def);
    return s ? &s->hdr : nullptr;
}

}  // namespace gowc::engine

// ==== class 0x11's (GOW1 19's) level object (GOW1 C13Server / c13_server_make 0x198658). GOW2's is 0x58 bytes:
// +0x50 the outermost world level, +0x54 the shared pool of 0x800-byte objects itself (GOW1 kept a C13Shared
// {0, pool} on the world level's +0x44), and the level is always the world class's current one.

extern "C" {
// not decompiled yet (GOW2): the c13 server's slots (vtable 0x516ab0); pooled_server.cpp / c13_record.cpp are
// not built for gow2
// c13_update_all2 0x28e2c4: src/gow2/engine/c13_frame2.cpp
// c13_frame_begin2 0x290478: src/gow2/engine/c13_frame2.cpp
}

namespace gowc::engine {

PoolRing* world_pools2(u8* l, u32 cls);                                                     // instance_level2.cpp
mem::Pool* world_pool_create2(u8* l, u32 cls, u32 size, u32 count, u16 grow, u32 align);
u32 obj_class_slot_38(ObjClass*);
ObjHdr* c13_record_load2(ObjClass*, void*, void* payload);   // 0x28f450 (c13_record2.cpp)
ObjHdr* c13_obj_alloc2(ObjClass* c, const ObjDef* def);       // 0x28fe50 (c13_record2.cpp)
bool c13_obj_can_activate2(ObjClass*, ObjHdr* o);              // 0x28ea98 (c13_record2.cpp)
bool c13_obj_can_deactivate2(ObjClass*, ObjHdr* o);            // 0x28ea34 (c13_frame2.cpp)
ObjHdr* c27_record_load(ObjClass*, void*, void* payload);      // 0x29656c (src/engine/engine/c27_record.cpp)
void c13_level_end(ObjClass*, void*, ObjHdr* o);              // 0x28e1a8 (src/engine/engine/c13_finish.cpp)
void c13_frame_begin2(ObjClass* mgr);                          // 0x290478 (c13_frame2.cpp)
void c13_update_all2(ObjClass* mgr);                           // 0x28e2c4 (c13_frame2.cpp)

namespace {
// how big the shared pool starts for one level (the rest: none, growing by 4); GOW2 reads the grow as a word
struct C13PoolSize2 {
    const char* level;
    u32 count;
    u32 grow;
};
struct C13Server2 : PooledServer {
    be<u32> _4c;              // 0x4c 2
    be<u32> world;            // 0x50 the outermost world level
    bep<mem::Pool> shared;    // 0x54 the world's 0x800-byte, 64-aligned objects
};
GOWC_SIZE(C13Server2, 0x58);
}  // namespace

const C13PoolSize2 g_c13_pool_size2 = {"wad_r_perm", 0x5f, 0};   // @gow2 0056ca14 (GOW1 g_c13_pool_size 0x531628)

const RenderServerVt g_c13_server_vt2 = {{   // (GOW2 0x516ab0, GOW1 g_c13_server_vt)
    c13_server_dtor, c13_server_destroy_self, pooled_register, c13_update_all2, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(c13_record_load2), reinterpret_cast<void (*)(ObjClass*)>(c13_level_end),
    obj_class_pause_all, obj_class_resume_all, obj_class_slot_38,   // 0x28dea8: "return 0"
    obj_class_slot_3c, obj_class_slot_40, obj_class_slot_44, obj_class_slot_48, c13_obj_alloc2,
    reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28), c13_obj_free2, pooled_construct,
    reinterpret_cast<bool (*)(ObjClass*)>(obj_class_construct), c13_obj_can_deactivate2, c13_obj_can_activate2, obj_class_find_existing,},
    c13_frame_begin2, flash_server_frame_end,
};

// @gow2 0028f190 @gow2 0028f320  the c13 server's constructor (GOW1 0x1984d0 / 0x1986b8): the world's shared pool of class 0x11,
// made on the outermost world level on first use (0x5f to start with for wad_r_perm, else none growing by 4)
void c13_server_construct2(C13Server2* s, const ObjDef* def) {
    // (the PS3 passes no table to the base constructor; it is set right after)
    c21_server_init2(reinterpret_cast<FlashServer2*>(s), def, &g_c13_server_vt2);
    s->vt = &g_c13_server_vt2;
    ObjClass* wc = world_class();
    auto* w = ptr<u8>(wc->vt->slot_48(wc));
    const u32 outer = u32(*reinterpret_cast<be<u32>*>(w + 0x1c0));
    u8* o = outer ? ptr<u8>(outer) : w;
    s->world = addr_of(o);
    const u32 oo = u32(*reinterpret_cast<be<u32>*>(o + 0x1c0));
    PoolRing* ring = oo ? world_pools2(ptr<u8>(oo), 0x11) : ptr<PoolRing>(u32(*reinterpret_cast<be<u32>*>(o + 0xf0)));
    if (ring) {
        s->shared = ring->next->pool.get();
        return;
    }
    const C13PoolSize2& z = g_c13_pool_size2;
    const u32 def_o = u32(*reinterpret_cast<be<u32>*>(o + 0x34));
    const bool named = sdk::stricmp(z.level, ptr<const char>(def_o + 0x34)) == 0;
    s->shared = world_pool_create2(o, 0x11, 0x800, named ? z.count : 0, u16(named ? z.grow : 4), 0x40);
}

// @gow2 0028f2c0  class 0x11's levels' slot 0x4c (GOW1 c13_server_make 0x198658)
ObjHdr* c13_server_make2(ObjClass*, const ObjDef* def) {
    auto* s = static_cast<C13Server2*>(mem::alloc(sizeof(C13Server2)));
    c13_server_construct2(s, def);
    return s ? &s->hdr : nullptr;
}

}  // namespace gowc::engine

// ==== class 0x17's (GOW1 28's) and 0x20's (GOW1 39's) level objects: plain class 33-style servers (0x50 bytes)
// with their own tables (GOW1 c1c_server_make 0x1de398, c27_server_make 0x38d5a8)

namespace gowc::engine { void obj_class_deactivate_pending(ObjClass* c); }   // src/engine/engine/class_updates.cpp
namespace gowc::engine {   // (src/gow1/engine/stencil_volume.cpp, shared with gow2)
void c27_destroy(ObjClass* c, ObjHdr* o);   // 0x295044
void c27_free(ObjClass*, ObjHdr* o);        // 0x426558
}

namespace gowc::engine {
bool c27_can_deactivate(ObjClass*, ObjHdr* o);   // 0x294fa4 (src/engine/engine/c27_record.cpp)
bool c27_can_activate(ObjClass*, ObjHdr* o);   // 0x2951c0 (src/engine/engine/c27_record.cpp)
void c1c_update_all2(ObjClass* cl);              // 0x2d792c (c1c_server2.cpp)

u32 flash_server_class_def(ObjClass* c);   // flash_server.cpp
// src/engine/engine/server_dtors.cpp
void c1c_server_dtor(ObjClass* c);           // 0x435ec8
void c1c_server_destroy_self(ObjClass* c);   // 0x435d64
void c27_server_dtor(ObjClass* c);           // 0x426684
void c27_server_destroy(ObjClass* c);        // 0x4274d4
bool obj_class_can_deactivate(ObjClass*, ObjHdr*);

const RenderServerVt g_c1c_server_vt2 = {{   // (GOW2 0x518040, GOW1 g_c1c_server_vt)
    c1c_server_dtor, c1c_server_destroy_self, pooled_register, c1c_update_all2, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, obj_class_slot_28, obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, flash_server_class_def, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, c1c_alloc, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    c1c_free, pooled_construct, reinterpret_cast<bool (*)(ObjClass*)>(obj_class_construct), obj_class_can_deactivate,
    reinterpret_cast<bool (*)(ObjClass*, ObjHdr*)>(obj_class_construct), obj_class_find_existing,},
    gowc::engine::obj_class_deactivate_pending, flash_server_frame_end,
};

const RenderServerVt g_c27_server_vt2 = {{   // (GOW2 0x516c18, GOW1 g_c27_server_vt)
    c27_server_dtor, c27_server_destroy, pooled_register, c27_update_all2, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, c27_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(c27_record_load), obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, flash_server_class_def, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, c27_alloc, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    c27_free, pooled_construct, reinterpret_cast<bool (*)(ObjClass*)>(obj_class_construct), c27_can_deactivate, c27_can_activate,
    obj_class_find_existing,},
    c27_frame_begin, flash_server_frame_end,
};

namespace {
// GOW2's makers call the base constructor (whose table r5 they leave unset) and then set their own table
ObjHdr* plain_server_make2(const ObjDef* def, const RenderServerVt* vt) {
    auto* s = static_cast<PooledServer*>(mem::alloc(0x50));
    c21_server_init2(reinterpret_cast<FlashServer2*>(s), def, vt);
    s->vt = vt;
    return &s->hdr;
}
}  // namespace

// @gow2 002d739c  class 0x17's levels' slot 0x4c (GOW1 c1c_server_make 0x1de398)
ObjHdr* c1c_server_make2(ObjClass*, const ObjDef* def) { return plain_server_make2(def, &g_c1c_server_vt2); }
// @gow2 00426604  class 0x20's levels' slot 0x4c (GOW1 c27_server_make 0x38d5a8)
ObjHdr* c27_server_make2(ObjClass*, const ObjDef* def) { return plain_server_make2(def, &g_c27_server_vt2); }

}  // namespace gowc::engine
