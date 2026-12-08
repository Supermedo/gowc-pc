// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, starting and stopping the sound system,
// the auto-pan effect, user data words and the time scale (0x3d5430..0x3d6128).
#pragma once
#include "gow1/scream/scream.h"

namespace gowc::snd {

void print_banner();                       // 0x3d5430 "SCREAM PS3 (c)2005 ..." version banner
s32 auto_pan_effect(Effect* e, Handler* h);   // 0x3d5508 Effect callback: one step of an auto-pan
void auto_pan(u32 handle, s32 pan, s32 dir, s32 time, s32 mode);   // 0x3d5730 pan a sound to `pan` over time
s32 set_user_data(u32 index, u32 value);   // 0x3d5ac0 g_user_data[index]; -1 if index > 15
u32 get_user_data(u32 index);              // 0x3d5ae8 0 if index > 15
f32 get_time_scale();                      // 0x3d5b10
u32 get_time_scale_flags();                // 0x3d5b20
s32 is_sound_system_started();             // 0x3d5b30
u32 get_core_version();                    // 0x3d5b50 0x102
s32 stop_sound_system();                   // 0x3d5b58 0, -2 if not started
s32 start_sound_system(u32 flags, s32 tick_priority, s32 synth_arg, s32 lfo_interval);   // 0x3d5c00 0, -1 if started
void retune_voices();                      // 0x3d5e00 recomputes every playing voice's pitch (time scale change)
s32 set_time_scale_flags(u32 flags);       // 0x3d6048
s32 set_time_scale(f32 scale);             // 0x3d60a8 -1 unless scale > 0

}  // namespace gowc::snd
