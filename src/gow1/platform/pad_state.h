// SuperMedo God of War Collection PC - decompiled GOW1: a pad's state block (pad_state.cpp; 0x7c bytes,
// two at 0x6d074c + 8). The game's channel sets read it (engine/channel_set.cpp, game/player_controls.cpp).
#pragma once
#include "gowc/types.h"
#include "gowc/game.h"

namespace gowc::media {

// a stick's state, smoothed over frames
struct PadStick {
    be<f32> x, y;          // 0x00 -1..1 (y up), each frame halfway to the raw value
    be<f32> angle;         // 0x08 degrees from up towards right (kept while in the dead zone)
    be<f32> strength;      // 0x0c 0..1 past the dead zone (0.33), the square's corners pulled in
    be<f32> sin, cos;      // 0x10 of angle
    be<f32> dx, dy;        // 0x18 sin * strength, cos * strength
};
GOWC_SIZE(PadStick, 0x20);

struct PadState {
    be<u32> port;          // 0x00
    be<u32> _04;
    be<u32> status;        // 0x08 7 after a read of a connected pad, else 0
    be<f32> rumble_scale;  // 0x0c 1.0 after reset
    u8 buttons[16];        // 0x10 0xff while held, in the bit order of `held`
    u8 left_x, left_y;     // 0x20 0x80 = centred
    u8 right_x, right_y;   // 0x22
    u8 rumble_small;       // 0x24 asked for this frame (on when scaled > 0)
    u8 rumble_large;       // 0x25 asked for this frame (0..255)
    u8 _26[2];
    be<u32> held;          // 0x28 bits 0..7 L2 R2 L1 R1 triangle circle cross square, 8..15 select L3 R3
                           //      start up right down left
    be<u32> held_prev;     // 0x2c
    be<u32> history;       // 0x30 newly pressed buttons, three bits shifted in per press
    be<u32> history_reset; // 0x34
    PadStick sticks[2];    // 0x38 left, right
    be<u32> rumble_sent;   // 0x78 the last actuator word sent
};
GOWC_SIZE(PadState, 0x7c);

// the two pads (GOW1 0x6d074c, GOW2 0x82253c). GOW2 keeps the pads at the same place but moved the two
// held words behind them (pads_read 0x2b56b4 against GOW1 0x1c0ce4).
struct Pads {
#if GOWC_GAME == 1
    be<u32> held_any;       // 0x00 both pads' held bits
    be<u32> held_any_prev;  // 0x04
    PadState pad[2];        // 0x08
#else
    u8 _00[8];              // 0x00 (not the pads')
    PadState pad[2];        // 0x08 (0x822544)
    be<u32> held_any_prev;  // 0x100
    be<u32> held_any;       // 0x104
#endif
};
GOWC_OFFSET(Pads, pad, 8);
GOWC_OFFSET(Pads, held_any, GOWC_PICK(0, 0x104));
GOWC_OFFSET(Pads, held_any_prev, GOWC_PICK(4, 0x100));
GOWC_SIZE(Pads, GOWC_PICK(0x100, 0x108));

Pads& pads();   // src/engine/platform/pads.cpp

// the pads' frame: both read, then their sticks (src/engine/platform/pads.cpp)
void pads_update();

// back to the start-up state: sticks and input cleared, rumble scale 1 (src/engine/platform/pad_reset.cpp)
void pad_reset(PadState* p);

}  // namespace gowc::media
