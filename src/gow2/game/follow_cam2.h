// SuperMedo God of War Collection PC - decompiled GOW2: the follow camera's volumes (src/gow2/game/follow_cam2.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::game {

// a camera volume asked for this frame (0x1c)
struct CamVol2 {
    be<u32> obj;        // 0x00 the "RCM_<name>" definition (a class-9 object)
    be<u32> mode;       // 0x04 its mode (0: none yet)
    be<f32> weight;     // 0x08
    be<f32> a, b, c;    // 0x0c its definition's +0x54..+0x5c (or its matching sub-record's)
    be<s32> priority;   // 0x18 its definition's +0x60 (INT_MIN: not wanted)
};
GOWC_SIZE(CamVol2, 0x1c);

// GOW2 0x576c6c: the follow camera's volumes
struct FollowVols2 {
    be<u32> state;          // 0x000 the follow camera's state
    be<s32> count;          // 0x004 volumes asked for this frame
    CamVol2 vols[32];       // 0x008
    be<u32> flags;          // 0x388 the current definition's flags this frame (+0x18)
    be<s32> next_count;     // 0x38c the count the next frame starts with
    be<s32> hold;           // 0x390 frames counted down
    be<u32> follow_obj;     // 0x394 "goFollow"'s class-9 child (game_follow_init2)
    be<s32> kept_count;     // 0x398
    CamVol2 kept[32];       // 0x39c the volumes kept from the frames before
    be<u32> handle;         // 0x71c the follow handle
    be<u32> flags_last;     // 0x720 ... the frame before
    be<u32> _724, _728;     // 0x724 (either set: a fixed 4:3 viewport)
    be<u32> water_fx;       // 0x72c "FSE_UnderwaterEffect" while under water
};
GOWC_SIZE(FollowVols2, 0x730);


// a curve search's arguments (0x30, on the stack): the pivot, the curve, the pivot distance's limits and (limited
// modes) the volume's pitch / yaw range; GOW1's CurveSearch is its nearest
struct CurveArgs2 {
    be<f32> pivot[4];      // 0x00
    be<u32> curve;         // 0x10 the definition's curve (CameraCurve)
    be<f32> near_;         // 0x14 the definition's +0x18 x16: closer costs the difference
    be<f32> far_;          // 0x18 the definition's +0x14 x16: further away costs the difference
    be<f32> pitch_lo, pitch_hi;   // 0x1c the volume's pitch -+ the definition's pitch range
    be<f32> yaw_lo, yaw_hi;       // 0x24 the volume's yaw -+ its yaw range
    be<u32> tangent;       // 0x2c the definition's flag 0x400 (the angles in the curve tangent's frame)
};
GOWC_SIZE(CurveArgs2, 0x30);

// GOW2 0x5773a4: the follow mode's search state for the curve searches with flags 0x1800000 or 0x400000 and the
// roll (0x5b000 readies it, 0x5b50c, 0x3a0608 and 0x3a0870 read it)
struct CamCurveState2 {
    be<f32> pivot[4];      // 0x00
    be<u32> curve;         // 0x10
    be<u32> no_800000;     // 0x14 1 without the definition's flag 0x800000
    be<u32> no_1000000;    // 0x18 1 without its flag 0x1000000
    be<f32> d60;           // 0x1c the definition's +0x60
    be<u32> roll;          // 0x20 its flag 0x400000 (as the bit)
    be<u32> zero;          // 0x24 0
    be<u32> _28;           // 0x28
    be<f32> near_;         // 0x2c the definition's +0x18 x16 (the roll search)
    be<f32> inv[16];       // 0x30 the camera matrix's inverse
    be<f32> yaw_span;      // 0x70 y_hi - y_lo
    be<f32> pitch_span;    // 0x74 p_hi - p_lo
    be<f32> p_hi, p_lo;    // 0x78 the point's place on screen as angles (pitch)
    be<f32> y_hi, y_lo;    // 0x80 (yaw)
    be<f32> dir[4];        // 0x88 the pivot to the target, normalized (the roll search)
    be<f32> hd;            // 0x98 the camera's horizontal distance (the 0x1800000 search)
    be<f32> point[4];      // 0x9c the point looked at
    be<u32> mode;          // 0xac the mode searched for
    u8 _b0[0x98];          // 0xb0
};
GOWC_SIZE(CamCurveState2, 0x148);

}  // namespace gowc::game

extern "C" gowc::game::FollowVols2 g_follow_vols2;   // 0x576c6c
extern "C" gowc::game::CamCurveState2 g_cam_curve2;  // 0x5773a4

namespace gowc::game {
void follow_cam_handle_run2(u8* o);   // 0x39f628 the follow handle's first run
void pc_photo_camera_frame2();        // PC feature: photo mode's camera (platform/pc_camera.h)
}  // namespace gowc::game
