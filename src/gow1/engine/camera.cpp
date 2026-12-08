// SuperMedo God of War Collection PC - decompiled GOW1: cameras and the Camera Server (see camera.h).
#include "gow1/engine/camera.h"
#include "gow1/core/trig.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"

#include "gow1/engine/model.h"
#include "gow1/engine/world_level.h"

#include <cmath>
#include <cstdio>
#include <cstring>

// not decompiled yet
extern "C" {
// the class manager base (generic code at 0x34fc88..0x37f774)
}

namespace gowc::engine {

namespace {

constexpr f32 kDefaultFov = 0.95002f;
constexpr u32 kClassCamera = 9;
constexpr u32 kClassWorld = 27;

inline u32 bswap32(u32 v) { return (v >> 24) | ((v >> 8) & 0xff00) | ((v & 0xff00) << 8) | (v << 24); }
// in-place byte swaps of raw data (endian-neutral: the bytes are reversed)
inline void swap32(u8* p) {
    u32 v;
    std::memcpy(&v, p, 4);
    v = bswap32(v);
    std::memcpy(p, &v, 4);
}
inline void swap16(u8* p) {
    u8 t = p[0];
    p[0] = p[1];
    p[1] = t;
}

// what node_find_attachment returns: where to publish the camera
struct Attachment {
    u8 _00[0x60];
    bep<be<u32>> target;   // 0x60 receives the address of Camera::fov
    bep<be<u32>> flag;     // 0x64 set to 1
};

// class 27's object (slot 0x48 of its manager): where shared object pools live

}  // namespace

// ---------------------------------------------------------------------------------------------------------
// curves

// an empty function at the start of the file
// camera_curve_nop (0x16e01c), camera_curve_swap (0x16e020), camera_curve_find (0x16e10c) and
// camera_curve_closest (0x16e1b0) moved to src/engine/engine/camera_curve.cpp

// ---------------------------------------------------------------------------------------------------------
// definitions

CameraDef g_camera_def_null;   // @gow1 0069e10c @gow2-twin 007f06e0

// @gow1 0016ea1c @gow1 0016ef04
void camera_def_init(CameraDef* def, const char* name) {
    objdef_init(def, kClassCamera, 0);
    def->curve = nullptr;
    std::sprintf(def->name, "RCM_%s", name);
    std::memset(&def->params, 0, sizeof(CameraParams));
    def->params.fov = kDefaultFov;
    def->key_count = 0;
    def->keys = nullptr;
}

// @gow1 0016eae0
// @gow1-inline 0016eabc
void camera_def_static_init() { camera_def_init(&g_camera_def_null, "NULL"); }

// nameholder: the level loader's record of the object (its name at +8)
// @gow1 0016ecbc @gow1 0016f02c
void camera_def_construct(CameraDef* def, const u8* nameholder, const CameraDefData* src) {
    objdef_init_from(def, reinterpret_cast<const ObjDefSrc*>(src), 0);
    std::memcpy(&def->params, &src->params, sizeof(CameraParams));
    CameraParams& p = def->params;
    // each minimum is clamped to its maximum (a NaN minimum is replaced too)
    if (!(f32(p.range2_min) <= f32(p.range2_max))) p.range2_min = f32(p.range2_max);
    if (!(f32(p.range3_min) <= f32(p.range3_max))) p.range3_min = f32(p.range3_max);
    if (!(f32(p.range0_min) <= f32(p.range0_max))) p.range0_min = f32(p.range0_max);
    if (!(f32(p.range1_min) <= f32(p.range1_max))) p.range1_min = f32(p.range1_max);
    def->curve = camera_curve_find(src->curve_name);
    std::strcpy(def->name, reinterpret_cast<const char*>(nameholder + 8));
    def->name[3] = '_';   // "RCM_" replaces the first 4 characters
    def->name[0] = 'R';
    def->name[1] = 'C';
    def->name[2] = 'M';
    std::strcpy(def->curve_name, src->curve_name);
    def->keys = nullptr;
    def->key_count = kCameraKeys;
    // the keys in use are the ones up to the last with a name
    for (s32 n = kCameraKeys; n > 0; --n) {
        if (src->keys[n - 1].name[0] != 0) {
            auto* keys = static_cast<CameraKey*>(mem::alloc(u32(n) << 5));
            def->keys = keys;
            for (s32 i = 0; i < s32(def->key_count); ++i) std::memcpy(&keys[i], &src->keys[i], sizeof(CameraKey));
            return;
        }
        def->key_count = n - 1;
    }
}

// ---------------------------------------------------------------------------------------------------------
// cameras

// @gow1 0016eb78 @gow1 0016f274
void camera_construct(Camera* cam, const CameraDef* def) {
    world_node_init(cam, def);
    cam->fov = f32(def->params.fov);
    cam->dirty = 1;
    const auto* d = static_cast<const CameraDef*>(cam->def.get());
    if (!find_named(d->name)) frame_register(current_frame(), d->name, addr_of(cam));
    cam->fov_ref = kDefaultFov;
    for (int i = 0; i < 16; ++i) cam->projection.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    cam->_118 = 0;
    cam->dirty = 1;
    cam->near_plane = -100.0f;
    cam->far_plane = -200.0f;
    cam->_114 = 0x40;
    cam->_f0 = 0;
    cam->attached = 0;
    cam->_108 = 0;
}

// @gow1 0016eaf0 @gow1 0016efa4
void camera_destruct(Camera* cam) {
    if (const auto* d = static_cast<const CameraDef*>(cam->def.get())) {
        if (find_named(d->name) == cam) frame_remove(current_frame(), d->name);
    }
    obj_detach(cam);
}

// camera_focal_scale (0x16e8f8) moved to src/engine/engine/camera_alloc.cpp (GOW2 shares it)

// @gow1 0016e864
Obj* camera_owner_anim(const Obj* o) {
    Instance* owner = o->owner;
    if (owner && owner->model) return owner->model->anim;
    return nullptr;
}

// camera_alloc (0x16e89c) moved to src/engine/engine/camera_alloc.cpp (GOW2 shares it)

// @gow1 0016e96c
void camera_attach(Camera* cam) {
    auto* a = reinterpret_cast<Attachment*>(node_find_channel(cam));
    if (a) {
        *a->target = addr_of(&cam->fov);
        *a->flag = 1;
    }
    if ((camera_owner_anim(cam) != nullptr && s16(cam->joint) >= 0) || a) cam->attached = 1;
}

// ---------------------------------------------------------------------------------------------------------
// the Camera Server

// @gow1 0016f3b8 @gow2-twin 00264fa8
const char* camera_server_name(CameraServer*) { return "Camera Server"; }

// @gow1 0016f3c0 @gow2-open 00264fb0
void camera_server_free(CameraServer* s, ObjHdr* o) {
    camera_destruct(static_cast<Camera*>(o));
    mem::pool_free(s->pool, o);
}

// @gow1 0016f410 @gow2-open 00265000
ObjHdr* camera_server_alloc(CameraServer* s, const ObjDef* def) {
    auto* cam = static_cast<Camera*>(mem::pool_alloc(s->pool));
    camera_construct(cam, static_cast<const CameraDef*>(def));
    return cam;
}

// moved to src/engine/engine/class_updates.cpp: obj_class_deactivate_pending (0x16f464 and its identical copies)

// Converts the little-endian level data in place, then builds the definition in the current heap.
// @gow1 0016f510
CameraDef* camera_server_load_def(CameraServer*, const u8* nameholder, CameraDefData* data) {
    u8* b = reinterpret_cast<u8*>(data);
    swap32(b + 0x04);   // the ObjDef header except its id
    swap16(b + 0x08);
    swap16(b + 0x0a);
    swap32(b + 0x0c);
    for (u32 o = 0x10; o < 0x50; o += 4) swap32(b + o);
    swap32(b + 0x70);   // params
    swap32(b + 0x74);
    swap16(b + 0x7a);
    swap16(b + 0x78);
    for (u32 o = 0x7c; o < 0xcc; o += 4) swap32(b + o);
    for (u32 k = 0; k < kCameraKeys; ++k) {
        swap32(b + 0xe4 + k * 0x20);
        swap32(b + 0xe8 + k * 0x20);
    }
    auto* def = static_cast<CameraDef*>(mem::heap_alloc(mem::heap_current(), sizeof(CameraDef), 0x10));
    camera_def_construct(def, nameholder, data);
    return def;
}

// @gow1 0016fa70 @gow1 0016fc24
void camera_server_construct(CameraServer* s, const ObjClassDef* def) {
    // ObjClass (vtables 0x4d1770, then 0x4d16f8)
    s->hdr.id = (u32(def->id) & 0x0fffffff) | kObjLive;
    s->hdr.state = kObjStateNew;
    s->hdr.prev = nullptr;
    s->hdr.next = nullptr;
    s->hdr.guard = 0xdeadbeef;
    s->max_active = u32(def->max_active);
    s->_1c = u32(def->_08);
    s->_20 = -1;
    s->active_tail = nullptr;
    s->active = nullptr;
    s->active_count = 0;
    s->hdr.guard = u32(def->_10);   // the definition's word replaces the guard
    // pooled manager (0x4d4380)
    void* head = &s->nodes_next;
    s->nodes_prev = head;
    s->nodes_next = head;
    s->hdr.id = (u32(s->hdr.id) & 0xf000ffff) | (obj_class(def->id) << 16);   // type = own class index
    s->_34 = 0;
    s->_30 = 1;
    s->vt = &g_camera_server_vt;
    s->hdr.slot = 0xffff;
    // cameras come from the world's shared pool for class 9, or a pool of their own
    s->pool = world_shared_pool(kClassCamera, sizeof(Camera), 0, 4, 0x10);
}

// @gow1 00350350 @gow2-open 0039d43c  (class 9's default level alloc)
ObjHdr* camera_server_make(ObjClass*, const ObjDef* def) {
    auto* s = static_cast<CameraServer*>(mem::alloc(sizeof(CameraServer)));
    camera_server_construct(s, reinterpret_cast<const ObjClassDef*>(def));
    return &s->hdr;
}

// camera_server_destruct (0x16fdd8) moved to src/engine/engine/server_dtors.cpp (GOW2 shares it)
void camera_server_destruct(CameraServer* s);

// camera_server_destroy (0x16fe78) moved to src/engine/engine/server_dtors.cpp (GOW2 shares it)
void camera_server_destroy(CameraServer* s);

namespace {
inline CameraServer* server(ObjClass* c) { return static_cast<CameraServer*>(c); }
void vt_dtor(ObjClass* c) { camera_server_destruct(server(c)); }
void vt_destroy(ObjClass* c) { camera_server_destroy(server(c)); }
// slot 0x28 loads a definition: (manager, the loader's record of the object, its data) -> definition.
// ObjClassVt declares it as (ObjClass*, ObjHdr*); callers cast it back to this type.
CameraDef* vt_load_def(ObjClass* c, const u8* nameholder, CameraDefData* data) {
    return camera_server_load_def(server(c), nameholder, data);
}
ObjHdr* vt_alloc(ObjClass* c, const ObjDef* d) { return camera_server_alloc(server(c), d); }
void vt_free(ObjClass* c, ObjHdr* o) { camera_server_free(server(c), o); }
}  // namespace

const ObjClassVt g_camera_server_vt = {   // @gow1 004d5210 @gow2-twin 00515f88
    vt_dtor, vt_destroy, ::gowc::engine::pooled_register, ::gowc::engine::obj_class_update_all, ::gowc::engine::obj_class_shutdown, ::gowc::engine::obj_class_create, ::gowc::engine::obj_class_activate, ::gowc::engine::obj_class_update,
    ::gowc::engine::obj_class_deactivate, ::gowc::engine::obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(vt_load_def), ::gowc::engine::obj_class_slot_2c, ::gowc::engine::obj_class_pause_all, ::gowc::engine::obj_class_resume_all, ::gowc::engine::obj_class_slot_38, ::gowc::engine::obj_class_slot_3c,
    ::gowc::engine::obj_class_slot_40, ::gowc::engine::obj_class_slot_44, ::gowc::engine::obj_class_slot_48, vt_alloc, ::gowc::engine::obj_class_slot_50, vt_free, ::gowc::engine::pooled_construct, ::gowc::engine::obj_class_can_free,
    ::gowc::engine::obj_class_can_deactivate, ::gowc::engine::obj_class_can_activate, ::gowc::engine::obj_class_find_existing,
};

}  // namespace gowc::engine
