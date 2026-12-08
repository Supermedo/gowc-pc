// SuperMedo God of War Collection PC - decompiled GOW1: the BMI boss's four stages of moves (effects_misc.cpp),
// tweakable under /GlobGame/BMI as "S%d ..." (script_commands.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::game {

struct SpringAnimSet {
    be<u16> ids_a[8];      // +0x00 0x35, -1, 0x32, 0x39, -1, 0x39, 0x38, -1 (Close Left/Center/Right, Mid Left/
                           //       Center/Right, Far Left/Center)
    be<u16> id_10;         // +0x10 0x38 (Far Right)
    u8 _unk_12[2];
    be<f32> weight_14;     // +0x14 0.5 (Idle Time)
    be<u16> ids_b[4];      // +0x18 0x66, 0x64, 0x65, 0x67 (Platform Left/Center/Right/Back)
    be<f32> weight_20;     // +0x20 0.5 (Platform Idle Time)
};
GOWC_SIZE(SpringAnimSet, 0x24);
extern SpringAnimSet g_spring_anim_sets[4];   // 0x53ae38

}  // namespace gowc::game
