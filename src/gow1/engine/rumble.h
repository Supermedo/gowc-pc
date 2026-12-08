// SuperMedo God of War Collection PC - decompiled GOW1: the pad rumble player (0x1c0058-0x1c05c8).
//
// A RumbleEffect (a ForceFeedback tweak instance's data from +0x14) is an ADSR envelope over two motor
// waves: the small motor's wave gives an on/off byte, the large motor's a 0..255 strength. Up to four
// modifiers scale or offset the wave parameters by the player's four parameters.
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

// the wave shapes (0x1c00d4)
enum : u32 {
    kWaveZero = 0,
    kWaveOne = 1,
    kWaveSine = 2,      // sin(2 pi phase)
    kWaveSquare = 3,    // 1 below phase 0.5, then 0
    kWaveTriangle = 4,  // phase up to 0.5, then 1 - phase
    kWaveRamp = 5,      // phase
    kWaveRampDown = 6,  // 1 - phase
};

struct RumbleModifier {
    be<u32> targets;           // 0x00 bits: 1 rate 1, 2 amplitude 1, 4 offset 1, 8 rate 2, 0x10 level 2, 0x20 offset 2
    be<s32> param;             // 0x04 the player parameter used (-1: none)
    be<f32> add;               // 0x08 (parameter + add) * mul
    be<f32> mul;               // 0x0c
    be<u32> replace;           // 0x10 nonzero: the value replaces the targets (else it is added)
};
GOWC_SIZE(RumbleModifier, 0x14);

struct RumbleEffect {
    be<f32> rate1;             // 0x00 small motor: wave cycles per second
    be<f32> amplitude1;        // 0x04
    be<f32> phase1;            // 0x08 starting phase
    be<f32> offset1;           // 0x0c
    be<u32> wave1;             // 0x10 kWave*
    be<f32> rate2;             // 0x14 large motor
    be<f32> level2;            // 0x18 times the envelope = the wave's amplitude
    be<f32> phase2;            // 0x1c
    be<f32> offset2;           // 0x20
    be<u32> wave2;             // 0x24
    be<f32> attack;            // 0x28 seconds
    be<f32> decay;             // 0x2c
    be<f32> sustain;           // 0x30 level
    be<f32> release;           // 0x34 seconds
    RumbleModifier mods[4];    // 0x38
};
GOWC_SIZE(RumbleEffect, 0x88);

// envelope states (RumblePlayer::state)
enum : s32 { kRumbleOff = 0, kRumbleAttack = 1, kRumbleDecay = 2, kRumbleSustain = 3, kRumbleRelease = 4 };

struct RumblePlayer {
    bep<u8> pad;                     // 0x00 the pad's state block (platform/pad_state.cpp PadState)
    bep<const RumbleEffect> effect;  // 0x04
    be<f32> time;                    // 0x08 since the start
    be<f32> phase1;                  // 0x0c 0..1
    be<f32> phase2;                  // 0x10
    be<f32> params[4];               // 0x14
    u8 held;                         // 0x24 sustain lasts while set
    u8 _25[3];
    be<s32> state;                   // 0x28 kRumble*
};
GOWC_SIZE(RumblePlayer, 0x2c);

extern const RumbleEffect g_rumble_none;   // 0x52b6b0

void rumble_player_construct(RumblePlayer* p, void* pad);               // 0x1c0058
void rumble_player_start(RumblePlayer* p, const RumbleEffect* e);       // 0x1c0084
void rumble_player_set_param(RumblePlayer* p, f32 value, s32 index);    // 0x1c00b0
void rumble_player_release(RumblePlayer* p);                            // 0x1c00c8
f32 rumble_wave(u32 shape, f32 phase);                                  // 0x1c00d4
void rumble_player_update(RumblePlayer* p);                             // 0x1c01a8
// a pad's actuator request: 0x14 the small motor (on/off), 0x15 the large one (strength)
void pad_set_actuator(void* pad, u32 which, u32 value);                 // 0x1c05c8

}  // namespace gowc::engine
