// SuperMedo God of War Collection PC - decompiled GOW2: class 9's level object, the camera server (GOW1
// src/gow1/engine/camera.cpp camera_server_make 0x350350 / camera_server_construct 0x16fc24 / g_camera_server_vt
// 0x4d5210). camera.cpp is not built for gow2; GOW2's cameras are 0x118 bytes, its table is 0x515f88.
#include "gow1/engine/camera.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/mem/heap.h"

extern "C" {
using gowc::engine::ObjClass;
using gowc::engine::ObjHdr;
using gowc::engine::ObjDef;
}
namespace gowc::render { u32 effect_find2(const char* name, engine::ObjClass* level); }   // 0x278508 (gow2/render/effects.cpp)

namespace gowc::engine {

ObjHdr* camera_record_load2(ObjClass*, void* rec, void* payload);   // 0x265100 (camera_record2.cpp)

void pooled_register(ObjClass*);                                 // render/texture_server.cpp
bool pooled_construct(ObjClass* c, ObjHdr* o, const ObjDef*);
void obj_class_update_all(ObjClass*);                            // obj_class.cpp
void obj_class_slot_2c(ObjClass*);
void obj_class_slot_28(ObjClass*, ObjHdr*);
bool obj_class_construct(ObjClass*, ObjHdr*, const ObjDef*);
bool obj_class_can_deactivate(ObjClass*, ObjHdr*);
ObjHdr* obj_class_find_existing(ObjClass*, const ObjDef*);
mem::Pool* world_shared_pool2(u32 cls, u32 size, u32 count, u16 grow, u32 align);   // instance_level2.cpp

// ---------------------------------------------------------------------------------------------------------
// GOW2's cameras (0x118 bytes; GOW1 Camera 0x120): the definition's name is at +0x74 and its fov at +0x10; a name at
// +0x98 gives the object the camera follows (+0x114)

namespace {
struct Camera2 : WorldNode {
    Mat4 projection;      // 0x0b0 identity at construction
    be<u64> _f0;          // 0x0f0
    be<f32> fov;          // 0x0f8 from the definition (+0x10)
    be<f32> fov_ref;      // 0x0fc 0.95002
    be<u32> dirty;        // 0x100 bit 0 set, then 0x19
    be<f32> near_plane;   // 0x104 -100
    be<f32> far_plane;    // 0x108 -200
    be<u32> _10c;         // 0x10c 0x40
    be<u32> _110;         // 0x110 0
    be<u32> target;       // 0x114 the object named at definition +0x98 (0: none)
};
GOWC_SIZE(Camera2, 0x118);

const char* def_name(const Camera2* cam) { return ptr<const char>(addr_of(cam->def.get()) + 0x74); }
}  // namespace

// @gow2 00264594 @gow2 00264e10  GOW1 camera_construct 0x16f274
void camera_construct2(void* p, const ObjDef* def) {
    auto* cam = static_cast<Camera2*>(p);
    world_node_init(cam, def);
    const u8* d = reinterpret_cast<const u8*>(def);
    cam->fov = f32(*reinterpret_cast<const be<f32>*>(d + 0x10));
    cam->dirty = u32(cam->dirty) | 1;
    if (!find_named(def_name(cam))) frame_register(current_frame(), def_name(cam), addr_of(cam));
    cam->fov_ref = 0.95002f;
    for (int i = 0; i < 16; ++i) cam->projection.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    cam->dirty = 0x19;
    cam->near_plane = -100.0f;
    cam->far_plane = -200.0f;
    cam->_10c = 0x40;
    cam->_f0 = 0;
    cam->_110 = 0;
    cam->target = d[0x98] ? render::effect_find2(reinterpret_cast<const char*>(d + 0x98), nullptr) : 0;
}

// @gow2 0026446c @gow2 0026472c  GOW1 camera_destruct 0x16efa4
void camera_destruct2(void* p) {
    auto* cam = static_cast<Camera2*>(p);
    if (cam->def && find_named(def_name(cam)) == cam) frame_remove(current_frame(), def_name(cam));
    obj_detach(cam);
}

// @gow2 00264228  GOW1 camera_owner_anim 0x16e864: the animation of the model of a camera's owner instance (+0x18; its
// model +0xfc, the model's animation +0x8c), or null
Obj* camera_owner_anim2(const void* o) {
    const u32 owner = *reinterpret_cast<const be<u32>*>(static_cast<const u8*>(o) + 0x18);
    if (owner) {
        if (const u32 model = *ptr<be<u32>>(owner + 0xfc)) return ptr<Obj>(u32(*ptr<be<u32>>(model + 0x8c)));
    }
    return nullptr;
}

// @gow2 002642d4  GOW1 camera_attach 0x16e96c: a camera on an animation channel gets the channel's target (+0x60) pointed
// at its fov and the channel's flag (+0x64) set; one with an owner animation and a joint (+0x60 >= 0), or a channel,
// is attached (GOW2: bit 1 of +0x100, GOW1 a field of its own)
void camera_attach2(Obj* o) {
    auto* cam = reinterpret_cast<Camera2*>(o);
    u8* a = node_find_channel(reinterpret_cast<Node*>(o));
    if (a) {
        *ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(a + 0x60))) = addr_of(&cam->fov);
        *ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(a + 0x64))) = 1;
    }
    if ((camera_owner_anim2(o) && s16(*reinterpret_cast<const be<u16>*>(reinterpret_cast<u8*>(o) + 0x60)) >= 0) || a)
        cam->dirty = u32(cam->dirty) | 2;
}

// @gow2 00265000  GOW1 camera_server_alloc 0x16f410
ObjHdr* camera_server_alloc2(ObjClass* c, const ObjDef* def) {
    auto* cam = static_cast<Camera2*>(mem::pool_alloc(static_cast<PooledServer*>(c)->pool));
    camera_construct2(cam, def);
    return cam;
}

// @gow2 00264fb0  GOW1 camera_server_free 0x16f3c0
void camera_server_free2(ObjClass* c, ObjHdr* o) {
    camera_destruct2(static_cast<Camera2*>(o));
    mem::pool_free(static_cast<PooledServer*>(c)->pool, o);
}

// GOW2 0x515f88 (GOW1 g_camera_server_vt 0x4d5210)
const ObjClassVt g_camera_server_vt2 = {
    reinterpret_cast<void (*)(ObjClass*)>(camera_server_destruct), reinterpret_cast<void (*)(ObjClass*)>(camera_server_destroy),
    pooled_register, obj_class_update_all, obj_class_shutdown, obj_class_create,
    obj_class_activate, obj_class_update, obj_class_deactivate, obj_class_destroy, reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(camera_record_load2), obj_class_slot_2c,
    obj_class_pause_all, obj_class_resume_all, obj_class_slot_38, obj_class_slot_3c, obj_class_slot_40,
    obj_class_slot_44, obj_class_slot_48, camera_server_alloc2, reinterpret_cast<void* (*)(ObjClass*, ObjHdr*)>(obj_class_slot_28),
    camera_server_free2, pooled_construct, reinterpret_cast<bool (*)(ObjClass*)>(obj_class_construct), obj_class_can_deactivate,
    reinterpret_cast<bool (*)(ObjClass*, ObjHdr*)>(obj_class_construct), obj_class_find_existing,
};

// @gow2 00265950 @gow2 00265794  GOW1 camera_server_construct 0x16fc24: a pooled server whose 0x118-byte cameras come from the
// world's shared class 9 pool
void camera_server_construct2(PooledServer* s, const ObjDef* def) {
    pooled_server_init(s, def, &g_camera_server_vt2, 0);
    s->pool = world_shared_pool2(9, 0x118, 0, 4, 0x10);
}

// @gow2 0039d43c  class 9's levels' slot 0x4c (GOW1 camera_server_make 0x350350)
ObjHdr* camera_server_make2(ObjClass*, const ObjDef* def) {
    auto* s = static_cast<PooledServer*>(mem::alloc(sizeof(PooledServer)));
    camera_server_construct2(s, def);
    return s ? &s->hdr : nullptr;
}

}  // namespace gowc::engine
