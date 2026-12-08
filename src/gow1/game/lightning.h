// SuperMedo God of War Collection PC - decompiled GOW1: Poseidon's Rage ("Lightning") state (behaviours.cpp),
// tweakable under /Player/Lightning (script_commands.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::game {

struct SubTrackRanges {
    be<u32> cancel;             // 0x562018 the lightning's cancel flag (magic/lightning.cpp)
    be<u32> allow_movement;     // +0x04 ("Allow Movement")
    be<u16> range_a[3];         // +0x08 0, 0, 1000 (half floats: "Ground Impulse Right", "Up", "Away")
    be<u16> range_b[3];         // +0x0e 0, 0, 1000 ("Air Impulse Right", "Up", "Away")
};
GOWC_SIZE(SubTrackRanges, 0x14);
extern SubTrackRanges g_sub_track_ranges;   // 0x562018

// a Lightning stage ("Stage %d ...")
struct SubTrackParams {
    be<f32> unk_00[4];          // +0x00 10, 10, 3, 6 (Damage Per Second, Magic Drain, Duration, Reach)
    be<f32> unk_10[4];          // +0x10 1, 1, 5, 10 (Mash Damage Scale, Mash Reach Scale, Mashometer Drain,
                                //       Mashometer Max)
    be<u32> unk_20;             // +0x20 1 (Allow Mashing)
    be<f32> unk_24[3];          // +0x24 1, 1, 1 (Tint Red, Green, Blue)
    be<u16> unk_30;             // +0x30 6 (Bright Camera Filter)
    be<u16> unk_32;             // +0x32 0xffff (Dark Camera Filter)
    be<u16> unk_34;             // +0x34 5 (Flash Freq)
    be<u16> unk_36;             // +0x36 0 (Fog Template)
};
GOWC_SIZE(SubTrackParams, 0x38);
extern SubTrackParams g_sub_track_params[3];   // 0x56202c

}  // namespace gowc::game
