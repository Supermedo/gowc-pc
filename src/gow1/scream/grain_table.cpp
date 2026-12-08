// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, the grain handler table (GrainType order).
#include "gow1/scream/grain.h"
#include "gow1/scream/play.h"

namespace gowc::snd {

// @gow1 005328d4 @gow2 0056db84
fnp<GrainFunc> g_grain_handlers[51] = {
    grain_null,                   // 0
    grain_tone,                   // 1
    grain_xref_id,                // 2
    grain_xref_num,               // 3
    grain_lfo,                    // 4
    grain_start_child_sound,      // 5
    grain_stop_child_sound,       // 6
    grain_plugin,                 // 7
    grain_branch_to_child,        // 8
    grain_tone,                   // 9
    grain_ducker,                 // 10
    grain_reverb,                 // 11
    grain_invalid, grain_invalid, grain_invalid, grain_invalid,   // 12..15
    grain_invalid, grain_invalid, grain_invalid, grain_invalid,   // 16..19
    grain_control_null,           // 20
    grain_loop_start,             // 21
    grain_loop_end,               // 22
    grain_loop_continue,          // 23
    grain_stop_sound,             // 24
    grain_random_play,            // 25
    grain_random_delay,           // 26
    grain_random_pitchbend,       // 27
    grain_set_pitchbend,          // 28
    grain_add_pitchbend,          // 29
    grain_set_register,           // 30
    grain_set_register_random,    // 31
    grain_inc_register,           // 32
    grain_dec_register,           // 33
    grain_test_register,          // 34
    grain_marker,                 // 35
    grain_goto_marker,            // 36
    grain_goto_random_marker,     // 37
    grain_wait_for_voices,        // 38
    grain_play_cycle,             // 39
    grain_add_register,           // 40
    grain_key_off_voices,         // 41
    grain_silence_voices,         // 42
    grain_on_stop_marker,         // 43
    grain_copy_register,          // 44
    grain_stream,                 // 45
    grain_goto_random_marker_ex,  // 46
    grain_delay,                  // 47
    grain_random_play_ex,         // 48
    grain_stream_volumes,         // 49
    grain_stream_volumes_ex,      // 50
};

}  // namespace gowc::snd
