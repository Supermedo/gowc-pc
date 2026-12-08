// SuperMedo God of War Collection PC - decompiled GOW1: the weapon attachments' statics (behaviours.cpp); the
// "CombatFile" tweak template is made by game_templates.cpp.
#pragma once
#include "gowc/types.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"

namespace gowc::game {

struct WeaponAttachmentStatics {
    bep<vfs::TweakTemplate> combat_file;   // 0x560a08 the "CombatFile" template
    bep<mem::Pool> pool_a;                 // +0x04
    bep<mem::Pool> pool_b;                 // +0x08
};
GOWC_SIZE(WeaponAttachmentStatics, 0x0c);
extern WeaponAttachmentStatics g_weapon_attachments;   // 0x560a08

}  // namespace gowc::game
