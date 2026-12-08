// SuperMedo God of War Collection PC - decompiled GOW1: cameras and the Camera Server (class 9).
//
// A camera is a WorldNode with a projection: field of view, near/far planes and a matrix. Its definition
// (CameraDef) comes from the level data with up to 12 keys and an optional curve (CameraCurve, a list of
// rational cubic segments looked up by name). Every camera registers itself under its definition's name
// ("RCM_<name>") so game code can find it. The Camera Server is the class manager that pools them.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

// ---------------------------------------------------------------------------------------------------------
// camera curves

// A curve resource: count rational cubic segments (one 4x4 matrix each, rows = t^3, t^2, t, 1 weights of
// x, y, z, w) and the end parameter of each segment. The two pointers are filled in by camera_curve_find.
struct CameraCurve {
    be<u32> count;             // 0x00
    be<u32> _04;
    bep<Mat4> segments;        // 0x08 -> the matrices right after this header
    bep<be<f32>> knots;        // 0x0c -> count end parameters after the matrices
    // Mat4 segments[count]; f32 knots[count];
};
GOWC_SIZE(CameraCurve, 0x10);

void camera_curve_swap(CameraCurve* c);                       // 0x16e020 little-endian data -> big-endian
CameraCurve* camera_curve_find(const char* name);             // 0x16e10c
void camera_curve_closest(Vec4* out, const CameraCurve* c, Vec4 p);   // 0x16e1b0 out.w = parameter (-1: none)

// ---------------------------------------------------------------------------------------------------------
// definitions

struct CameraParams {
    be<f32> fov;               // 0x00 0.95002 by default
    be<u32> flags;             // 0x04 low byte: the hero states it applies to (game/hero_camera.cpp), then
                               //      0x100 fixed, 0x400 along the curve's tangent, 0x800 / 0x4000 follow
                               //      jumps, 0x1000 restart the animation, 0x2000 keep the look, 0x10000
                               //      several targets, 0x40000 a fixed point, 0x80000 no distance cap,
                               //      0x100000 its own distance blend
    be<u16> pitch_mode;        // 0x08 0: as the camera turned, 1: as the volume, 2/3: towards the pivot,
    be<u16> yaw_mode;          // 0x0a 4: free (the right stick)
    be<f32> follow;            // 0x0c how far the pivot follows the target (negative: from behind)
    be<f32> range0_max;        // 0x10 range0_min is clamped to it (the pivot distance, x16)
    be<f32> range0_min;        // 0x14
    be<f32> range1_max;        // 0x18 the camera distance (x16)
    be<f32> range1_min;        // 0x1c
    be<f32> pitch_range;       // 0x20 degrees either side of the volume's
    be<f32> yaw_range;         // 0x24
    be<f32> range2_max;        // 0x28 the target's place on screen (pitch, a fraction of the half view)
    be<f32> range2_min;        // 0x2c
    be<f32> range3_min;        // 0x30 clamped to range3_max (yaw)
    be<f32> range3_max;        // 0x34
    be<f32> damping;           // 0x38 the curve parameter's lag
    be<f32> dist_blend;        // 0x3c
    be<s32> filter;            // 0x40 the CameraFilter template
    be<u32> _44;
    be<u32> blend;             // 0x48 the blend in from another camera
    be<s32> priority;          // 0x4c
    be<f32> offset[3];         // 0x50 a fixed point in the volume's space (x16)
};
GOWC_SIZE(CameraParams, 0x5c);

struct CameraKey {
    char name[0x18];           // 0x00 empty: unused
    be<u32> blend;             // 0x18 the blend in when coming from the camera named
    be<u32> sticky;            // 0x1c nonzero: keep the camera named over this one
};
GOWC_SIZE(CameraKey, 0x20);

constexpr int kCameraKeys = 12;

// the definition as stored in the level file (little-endian until camera_server_load_def swaps it)
struct CameraDefData {
    ObjDef hdr;                // 0x000
    be<u32> _10[16];           // 0x010
    char curve_name[0x20];     // 0x050
    CameraParams params;       // 0x070
    CameraKey keys[kCameraKeys];   // 0x0cc
};
GOWC_OFFSET(CameraDefData, params, 0x70);
GOWC_SIZE(CameraDefData, 0x24c);

struct CameraDef : ObjDef {
    CameraParams params;       // 0x10
    be<s32> key_count;         // 0x6c
    bep<CameraKey> keys;       // 0x70 copied from the data (mem::alloc), 0 when none
    bep<CameraCurve> curve;    // 0x74
    char name[0x18];           // 0x78 "RCM_<object name>", the camera's registered name
    char curve_name[0x18];     // 0x90
};
GOWC_SIZE(CameraDef, 0xa8);

extern CameraDef g_camera_def_null;   // 0x69e10c "RCM_NULL"

void camera_def_init(CameraDef* def, const char* name);                               // 0x16ea1c / 0x16ef04
void camera_def_construct(CameraDef* def, const u8* nameholder, const CameraDefData* src);   // 0x16ecbc / 0x16f02c
void camera_def_static_init();                                                        // 0x16eae0

// ---------------------------------------------------------------------------------------------------------
// cameras

struct Camera : WorldNode {
    Mat4 projection;           // 0x0b0 identity at construction
    be<u64> _f0;               // 0x0f0
    be<f32> fov;               // 0x0f8 from the definition
    be<f32> fov_ref;           // 0x0fc 0.95002 (the default fov)
    be<u32> dirty;             // 0x100
    be<u32> attached;          // 0x104 set by camera_attach
    be<u32> _108;
    be<f32> near_plane;        // 0x10c -100
    be<f32> far_plane;         // 0x110 -200
    be<u32> _114;              // 0x114 0x40
    be<u32> _118;
    u8 _pad11c[4];
};
GOWC_SIZE(Camera, 0x120);

void camera_construct(Camera* cam, const CameraDef* def);   // 0x16eb78 / 0x16f274
void camera_destruct(Camera* cam);                          // 0x16eaf0 / 0x16efa4
f32 camera_focal_scale(const Camera* cam);                  // 0x16e8f8
Obj* camera_owner_anim(const Obj* o);                     // 0x16e864
Camera* camera_alloc();                                     // 0x16e89c raw pool slot from the Camera Server
void camera_attach(Camera* cam);                            // 0x16e96c

// ---------------------------------------------------------------------------------------------------------
// the Camera Server (class 9)

// A pooled class manager (base vtable 0x4d4380): objects come from a fixed-size pool shared with class 27's
// world (or created for this class), and a list of 12-byte nodes from mem::g_heaps.pool_12.
struct CameraServer : ObjClass {
    be<u32> _30;               // 0x30 1
    be<u32> _34;               // 0x34 0
    u8 _38[4];
    bep<void> nodes_next;      // 0x3c list of 12-byte nodes (sentinel = &nodes_next)
    bep<void> nodes_prev;      // 0x40
    u8 _44[4];
    bep<mem::Pool> pool;       // 0x48 cameras (0x120 bytes each)
};
GOWC_SIZE(CameraServer, 0x4c);

// a class manager's definition
struct ObjClassDef {
    be<u32> id;                // 0x00 class index in the low half
    be<u32> _04;
    be<u32> _08;               // 0x08 -> ObjClass::_1c
    be<u32> max_active;        // 0x0c
    be<u32> _10;               // 0x10 -> the manager header's guard word
};

extern const ObjClassVt g_camera_server_vt;   // 0x4d5210

void camera_server_construct(CameraServer* s, const ObjClassDef* def);   // 0x16fa70 / 0x16fc24
ObjHdr* camera_server_make(ObjClass* c, const ObjDef* def);              // 0x350350 class 9's default level alloc
void camera_server_destruct(CameraServer* s);                            // 0x16fdd8 / 0x16ff30
void camera_server_destroy(CameraServer* s);                             // 0x16fe78
const char* camera_server_name(CameraServer* s);                         // 0x16f3b8
CameraDef* camera_server_load_def(CameraServer* s, const u8* nameholder, CameraDefData* data);   // 0x16f510
ObjHdr* camera_server_alloc(CameraServer* s, const ObjDef* def);         // 0x16f410
void camera_server_free(CameraServer* s, ObjHdr* o);                     // 0x16f3c0
void camera_server_static_init();                                        // 0x16fff8

// update_all of the manager class at 0x4d1608: deactivates every pending object that is not paused
void obj_class_deactivate_pending(ObjClass* c);                          // 0x16f464

}  // namespace gowc::engine
