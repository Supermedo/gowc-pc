// SuperMedo God of War Collection PC - decompiled GOW1: the screen fade (see screen_fade.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::render {

struct FadeKeys {
    be<f32> key[4][4];    // 0x00 RGBA, 0..1
    be<f32> length[3];    // 0x40 seconds from key n to key n + 1
    be<s32> value[4];     // 0x4c an integer per key, interpolated too
    be<f32> total;        // 0x5c the three lengths summed (the live copy only)
};
GOWC_SIZE(FadeKeys, 0x60);

struct FadeOutput {
    be<f32> time;         // 0x00 since fade_start
    be<u32> state;        // 0x04 the screen effect: 0 / 3 none, 1 the frame copy, 2 the fade colour (fade_start)
    be<s32> red;          // 0x08 0..255
    be<s32> green;        // 0x0c
    be<s32> blue;         // 0x10
    be<s32> alpha;        // 0x14 0..128
    be<s32> value;        // 0x18
    be<u32> dirty;        // 0x1c the effect must be redrawn (the black screen / MPEG copy packets set it too)
    be<s16> request;      // 0x20 the state to switch to once the fade time runs out
    u8 _22[2];
};
GOWC_SIZE(FadeOutput, 0x24);

FadeOutput& fade_output();   // 0x52b264

void fade_start(const FadeKeys* f);   // 0x171c1c
void fade_update();                   // 0x171d14
void fade_nop();                      // 0x171f50
// once a frame: the fade time counted down (then the requested state taken), the fade stepped while its
// clock runs, and the current effect drawn
void fade_frame();                    // 0x172910

}  // namespace gowc::render
