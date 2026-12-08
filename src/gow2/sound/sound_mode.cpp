// SuperMedo God of War Collection PC - decompiled GOW2: a sound setting new in GOW2 (game_init2 sets it to 0).
// It is kept (0x7eef5c = g_smpd_shared + 0x1c, the word SMPD function 29 0x2d24f0 swaps; c19: was its own
// placeholder g_007eef5c, now the same storage as on the PS3), told to SMPD (call 0x1d) once the sound plugin is up (0x7eefc0: g_smpd_shared.state_ptr: was a separate zeroed placeholder), and copied to +0xc
// of the 0x576758 block.
#include "gow1/scream/plugin.h"
#include "gow1/sound/sound_init.h"

extern "C" {

extern gowc::be<gowc::u32> g_00576758[4];
}

namespace gowc::snd {

// @gow2 000446e4
void sound_mode_set(u32 mode) {
    ::gowc::sound::g_smpd_shared.callback = mode;
    if (sound::g_smpd_shared.state_ptr) plugin_call5(0x534d5044, 0x1d, mode, 0, 0, 0, 0);   // SMPD
    g_00576758[3] = mode;
}

// @gow2 00044754
void sound_mode_init() { sound_mode_set(0); }

}  // namespace gowc::snd
