// SuperMedo God of War Collection PC - decompiled GOW1: the Berserk Blade's stages (behaviours.cpp), tweakable
// under /Player/BerserkBlade (script_commands.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::game {

struct BerserkBladeStage {
    be<f32> scale;              // +0x00 1 ("Stage %d Damage Multiplier")
    char blade_object[0x18];    // +0x04 "goBerserkBlade" ("Stage %d GO Name")
};
GOWC_SIZE(BerserkBladeStage, 0x1c);
extern BerserkBladeStage g_berserk_blade_stages[3];   // 0x562268

}  // namespace gowc::game
