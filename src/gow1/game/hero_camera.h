// SuperMedo God of War Collection PC - decompiled GOW1: the hero camera (game/hero_camera.cpp, the camera
// modes' frame in game/camera_mode.cpp).
//
// The hero camera (0x8e4 bytes, made by the hero handle) keeps a ring of 4 camera modes blended from one
// camera volume (a class 9 Camera whose CameraDef says how to follow the hero) to the next. A mode is the
// camera's matrix plus a "look": the point looked at, the camera's angles, the point's angles as seen from
// the camera and its distance; each frame keeps the last frame's look beside the live one.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine {
struct Camera;
struct CameraCurve;
struct CameraParams;
struct C4Obj;
}

namespace gowc::game {

// a native 4-vector (PS3 by-value vector arguments)
struct V4 {
    f32 x, y, z, w;
};

// the live part of a camera mode (+0x64) and its copy from the frame before (+0xe4)
struct CamLook {
    be<f32> point[4];      // 0x00 the point looked at
    be<f32> yaw;           // 0x10 the camera's angles (degrees)
    be<f32> pitch;         // 0x14
    be<f32> tyaw;          // 0x18 the point's angles as seen from the camera
    be<f32> tpitch;        // 0x1c
    be<f32> dist;          // 0x20 the camera to the point
    be<f32> roll;          // 0x24
    be<f32> _28[2];        // 0x28
    be<f32> filter[12];    // 0x30 from the CameraFilter template (+0x14)
    be<f32> fov;           // 0x60 the volume's field of view
    be<f32> damping;       // 0x64 the definition's damping
    be<f32> filter2[3];    // 0x68 from the CameraFilter template (+0x44)
    be<f32> reach;         // 0x74 how far the camera sits from the point (/16, capped)
    be<f32> _78;           // 0x78
    be<f32> _7c;           // 0x7c
};
GOWC_SIZE(CamLook, 0x80);

struct CamMode {
    engine::Mat4 xform;            // 0x000 the camera's matrix
    bep<engine::Camera> volume;    // 0x040 the camera volume followed (null: none)
    bep<engine::CameraCurve> curve;   // 0x044 the definition's curve (+0x74)
    be<f32> curve_t;               // 0x048 the parameter along it (-1: not found yet)
    be<f32> blend;                 // 0x04c the blend in from the mode before
    be<f32> blend_t;               // 0x050 -1
    u8 anim;                       // 0x054 the volume's animation was restarted
    u8 _55[3];
    be<u32> jump;                  // 0x058 0: on the ground, 1: jumping, 2: in the air (the height kept)
    be<f32> drop;                  // 0x05c the height left out
    be<f32> base_y;                // 0x060 the height when the jump started
    CamLook look;                  // 0x064
    CamLook last;                  // 0x0e4
};
GOWC_SIZE(CamMode, 0x164);
GOWC_OFFSET(CamMode, look, 0x64);

// the volume's definition parameters (its CameraDef's +0x10)
const engine::CameraParams& cam_params(const engine::Camera* vol);
// the world matrix of a node (its local one when it has no parent joint)
const engine::Mat4& cam_node_world(engine::WorldNode* n);

// hero_camera.cpp
void cam_mode_reset(u8* m);                                      // 0x5aab8
void cam_mode_release(u8* m);                                    // 0x5b484
void cam_mode_start(u8* m, u8* def, u8* prev, f32 blend);        // 0x5d2ac
void cam_mode_push(u8* cam, u8* def, f32 blend);                 // 0x51670
void hero_cam_set_fade(f32 v);                                   // 0x5104c (+0x754)
void hero_cam_set_fade_now(f32 v);                               // 0x51068 (+0x754 and +0x750)
void hero_cam_set_volumes(u32 on);                               // 0x5103c
void hero_cam_viewport_flag(u32 on);                             // 0x50ff0
u32 cam_hero_state();                                            // 0x50e84
void cam_water_sound(u8* cam);                                   // 0x51158
void cam_modes_frame(u8* cam);                                   // 0x51300
void cam_volume_update(u8* cam);                                 // 0x52e74
void cam_keep_local(u8* cam);                                    // 0x533c8
void cam_follow_frame(u8* cam);                                  // 0x54464
void cam_shake_frame(u8* cam);                                   // 0x54d74
void cam_restore_local(u8* cam);                                 // 0x54fc8
void hero_cam_frame(u8* cam);                                    // 0x55db0

// camera_mode.cpp
f32 cam_angle_clamp(f32 a, f32 lo, f32 hi);                      // 0x58514 (wrapping at +-180)
f32 cam_angle_excess(f32 a, f32 lo, f32 hi);                     // 0x585f4
void cam_mat_from_angles(f32 pitch, f32 yaw, f32 roll, engine::Mat4* m);   // 0x586c0
void cam_angles_dir(f32 yaw, f32 pitch, V4* out);                // 0x587a4
void cam_dir_angles_up(const V4& dir, const V4& up, f32& yaw, f32& pitch);   // 0x58824
void cam_mat_angles(const engine::Mat4* m, f32& pitch, f32& yaw, f32& roll);   // 0x5891c
void cam_dir_angles(const V4& dir, f32& yaw, f32& pitch);        // 0x589b8
void cam_angles_axes(f32 yaw, f32 pitch, V4* dir, V4* up);       // 0x58a64
void cam_look_from_mat(const engine::Mat4* m, CamLook* l);       // 0x58b10
void cam_look_to_mat(engine::Mat4* m, const CamLook* l);         // 0x58cd4
// the camera curve search: a score for the curve's point pt at parameter t with the pivot p (lower is better)
using CurveScore = f32 (*)(f32 t, const V4& p, const V4& pt);
f32 curve_score_range(f32 t, const V4& p, const V4& pt);         // 0x58f8c
f32 curve_score_targets(f32 t, const V4& p, const V4& pt);       // 0x58e38
f32 curve_score_clamped(f32 t, const V4& p, const V4& pt);       // 0x59004
f32 curve_score_limits(f32 t, const V4& p, const V4& pt);        // 0x59ce8
CurveScore curve_search_begin(engine::Camera* vol, const engine::CameraCurve* curve, CurveScore score);
f32 curve_search_near(f32 t0, engine::Camera* vol, const engine::CameraCurve* curve, const V4& p,
                      CurveScore score);                         // 0x594c4 (null score: the volume's)
f32 curve_search_first(engine::Camera* vol, const engine::CameraCurve* curve, const V4& p, const V4& cam,
                       const V4& dir, u32 blended, CurveScore score);   // 0x5a558
V4 cam_jump_follow(CamMode* m, const V4& p, const V4& prev, u32 flags);   // 0x5ace0
V4 cam_targets_point(CamMode* m, u32 flags);                     // 0x5b218
void cam_mode_follow(CamMode* m);                                // 0x5b4d8
void cam_mode_frame(CamMode* m, u32 keep);                       // 0x5c914
void cam_hermite(f32 a, f32 da, f32 b, f32 db, f32 t, be<f32>* value, be<f32>* slope);   // 0x5ae70
void cam_mode_blend(f32 t, CamMode* a, CamMode* b, CamMode* out);  // 0x5af10

}  // namespace gowc::game
