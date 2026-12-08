// SuperMedo God of War Collection PC - decompiled GOW1: the fog settings' tweak variables (// A's light_target.cpp slot 4 calls it with the settings and the directory name).
#include "gow1/vfs/variables.h"

extern "C" gowc::u8 g_00563a18[];   // the blend mode names

namespace gowc::game {

// Fog_R/G/B/A (+0x00..+0x0c), CentreZ (+0x30), Blend Mode (+0x34, a choice) and BackPlane_A (+0x38), each
// group closed by the (empty) end_group hook.
// @gow1 001428c8
void fog_settings_add_vars(u8* fog, const char* dir) {
    vfs::end_group(dir);
    vfs::add_f32(dir, "Fog_R", fog);
    vfs::add_f32(dir, "Fog_G", fog + 4);
    vfs::add_f32(dir, "Fog_B", fog + 8);
    vfs::add_f32(dir, "Fog_A", fog + 0xc);
    vfs::end_group(dir);
    vfs::add_u32(dir, "CentreZ", fog + 0x30);
    vfs::end_group(dir);
    vfs::add_choice(dir, "Blend Mode", fog + 0x34, g_00563a18, 0);
    vfs::end_group(dir);
    vfs::add_s32(dir, "BackPlane_A", fog + 0x38);
}

}  // namespace gowc::game

