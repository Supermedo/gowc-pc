// SuperMedo God of War Collection PC - decompiled GOW1: sub tracks / dust and the flashing light
// (0xe8a68-0xeac38). The statics are defined in behaviours.cpp (their static initializer lives there).
#pragma once
#include "gowc/types.h"

namespace gowc::game {

struct SubTrackState {   // 0x561f28
    be<u32> main_bolt;          // 0x561f28 the lightning's main bolt (an Instance; magic/lightning.cpp)
    be<f32> flash_time;         // +0x04 counts down; at 0 the flash level goes up again
    be<s16> flash_on;           // +0x08 the light level at a flash (-1: none)
    be<s16> flash_rate;         // +0x0a flashes per second
    be<s16> flash_off;          // +0x0c the light level between flashes (-1: none)
    be<s16> flash_light;        // +0x0e -1: no light; else `vectors` is lit while it flashes
    be<f32> vectors[3][4];      // +0x10 0 (the light set on g_00563a1c+0xf8)
    be<u32> unk_40;             // +0x40 0x10000
    be<u32> unk_44;             // +0x44 0
    be<s32> unk_48;             // +0x48 -1
    be<u32> unk_4c[4];          // +0x4c 0
    be<f32> unk_5c;             // +0x5c 0
    be<f32> unk_60;             // +0x60 0.5
    be<f32> unk_64;             // +0x64 1
    be<f32> unk_68;             // +0x68 0
    be<f32> rect_a[4];          // +0x6c -0.5, -0.5, 0.5, 0.5
    be<f32> rect_b[4];          // +0x7c -0.375, 0.375, -0.375, 0.375
    be<f32> unk_8c;             // +0x8c 0
    be<u32> lit_stamp;          // +0x90 the frame the light was set
    u8 _unk_94[4];
    be<s32> unk_98;             // +0x98 0 (-1 once the light is set)
    be<f32> flash_left;         // +0x9c the flashing runs while this is >= 0
};
GOWC_OFFSET(SubTrackState, unk_40, 0x40);
GOWC_OFFSET(SubTrackState, rect_a, 0x6c);
GOWC_OFFSET(SubTrackState, unk_98, 0x98);
GOWC_SIZE(SubTrackState, 0xa0);
extern SubTrackState g_sub_track_state;   // 0x561f28

void sub_track_flash_update();   // 0xe9dbc
void sub_track_update();         // 0xeac38

}  // namespace gowc::game
