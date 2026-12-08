// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM grain interpreter (0x3e2468..0x3e4e20).
//
// A sound (SFX) is a script of grains. Every tick, sound_run_grains runs the grains whose delay is over;
// do_grain runs one through g_grain_handlers (grain_table.cpp). The handlers here are the control grains:
// loops, markers and gotos, registers, random choices, delays, pitch bend, child sounds and stream volumes.
// The tone/LFO/plugin/stream grains are in the next part of the core.
#pragma once
#include "gow1/scream/scream.h"

namespace gowc::snd {

void grain_debug_name(SoundHandler* h, const char* name);   // 0x3e2468
s32 do_grain(SoundHandler* h);                              // 0x3e27f8
s32 sound_run_grains(SoundHandler* h);                      // 0x3e29b0

// grain handlers (GrainFunc), by address
s32 grain_reverb(SoundHandler* h, SFX* sfx, Grain* g);                 // 0x3e24b8 type 11
s32 grain_on_stop_marker(SoundHandler* h, SFX* sfx, Grain* g);         // 0x3e24e0 type 43
s32 grain_wait_for_voices(SoundHandler* h, SFX* sfx, Grain* g);        // 0x3e2530 type 38
s32 grain_marker(SoundHandler* h, SFX* sfx, Grain* g);                 // 0x3e25a8 type 35
s32 grain_test_register(SoundHandler* h, SFX* sfx, Grain* g);          // 0x3e25d0 type 34
s32 grain_stop_sound(SoundHandler* h, SFX* sfx, Grain* g);             // 0x3e2708 type 24
s32 grain_loop_start(SoundHandler* h, SFX* sfx, Grain* g);             // 0x3e2730 type 21
s32 grain_control_null(SoundHandler* h, SFX* sfx, Grain* g);           // 0x3e2758 type 20
s32 grain_xref_num(SoundHandler* h, SFX* sfx, Grain* g);               // 0x3e2780 type 3
s32 grain_xref_id(SoundHandler* h, SFX* sfx, Grain* g);                // 0x3e27a8 type 2
s32 grain_null(SoundHandler* h, SFX* sfx, Grain* g);                   // 0x3e27d0 type 0
s32 grain_invalid(SoundHandler* h, SFX* sfx, Grain* g);                // 0x3e2af0 types 12..19
s32 grain_play_cycle(SoundHandler* h, SFX* sfx, Grain* g);             // 0x3e2b30 type 39
s32 grain_loop_continue(SoundHandler* h, SFX* sfx, Grain* g);          // 0x3e2c28 type 23
s32 grain_loop_end(SoundHandler* h, SFX* sfx, Grain* g);               // 0x3e2d28 type 22
s32 grain_ducker(SoundHandler* h, SFX* sfx, Grain* g);                 // 0x3e2e30 type 10
s32 grain_copy_register(SoundHandler* h, SFX* sfx, Grain* g);          // 0x3e2ed0 type 44
s32 grain_add_register(SoundHandler* h, SFX* sfx, Grain* g);           // 0x3e3030 type 40
s32 grain_goto_marker(SoundHandler* h, SFX* sfx, Grain* g);            // 0x3e3170 type 36
s32 grain_dec_register(SoundHandler* h, SFX* sfx, Grain* g);           // 0x3e32e8 type 33
s32 grain_inc_register(SoundHandler* h, SFX* sfx, Grain* g);           // 0x3e33f8 type 32
s32 grain_set_register(SoundHandler* h, SFX* sfx, Grain* g);           // 0x3e3508 type 30
s32 grain_add_pitchbend(SoundHandler* h, SFX* sfx, Grain* g);          // 0x3e35d0 type 29
s32 grain_set_pitchbend(SoundHandler* h, SFX* sfx, Grain* g);          // 0x3e36c0 type 28
s32 grain_stop_child_sound(SoundHandler* h, SFX* sfx, Grain* g);       // 0x3e3758 type 6
s32 grain_goto_random_marker_ex(SoundHandler* h, SFX* sfx, Grain* g);  // 0x3e38d8 type 46
s32 grain_goto_random_marker(SoundHandler* h, SFX* sfx, Grain* g);     // 0x3e3e30 type 37
s32 grain_set_register_random(SoundHandler* h, SFX* sfx, Grain* g);    // 0x3e3ff0 type 31
s32 grain_random_pitchbend(SoundHandler* h, SFX* sfx, Grain* g);       // 0x3e40f8 type 27
s32 grain_delay(SoundHandler* h, SFX* sfx, Grain* g);                  // 0x3e41f8 type 47
s32 grain_random_delay(SoundHandler* h, SFX* sfx, Grain* g);           // 0x3e43f8 type 26
s32 grain_random_play_ex(SoundHandler* h, SFX* sfx, Grain* g);         // 0x3e4470 type 48
s32 grain_random_play(SoundHandler* h, SFX* sfx, Grain* g);            // 0x3e4948 type 25
s32 grain_stream_volumes_ex(SoundHandler* h, SFX* sfx, Grain* g);      // 0x3e4ac8 type 50
s32 grain_stream_volumes(SoundHandler* h, SFX* sfx, Grain* g);         // 0x3e4be8 type 49

}  // namespace gowc::snd
