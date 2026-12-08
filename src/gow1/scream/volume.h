// SuperMedo God of War Collection PC - GOW1 SCREAM: volume groups, duckers, the playback (speaker) mode
// and the volume/pan math that turns a voice's volume and pan into next-synth's per-channel gains.
//
// Volume groups: g_group_volume[0..31] (0..0x400) scaled by the duckers' g_group_atten (16.16); group 32 is
// the master volume. g_volume_curve 2 = linear, anything else squares the volumes.
// Pans are degrees (0 = front, 90 = right, 180 = behind); values <= -20000 are fixed speaker positions
// (-20000..-20007, -20005 = silent).
#pragma once
#include "gow1/scream/scream.h"

namespace gowc::snd {

// g_playback_mode bits
enum PlaybackMode : s32 {
    kModeMono = 0x1,
    kModeStereo = 0x2,
    kModeStereoHP = 0x4,      // headphones
    kModeDpl2 = 0x8,          // Dolby Pro Logic II (phase-inverted rear sources)
    kMode51 = 0x20,
    kMode71 = 0x40,
    kModeCenterLR = 0x100,    // 5.1/7.1: non-positional sounds go to left+right instead of one channel
    kModeLcr = 0x300,         // 5.1/7.1 output variants (with 0x800 / 0x1000 / 0x2000)
    kModeCurve = 0x400,       // bend pan angles towards the speakers
    kModeTablePan = 0x8000,   // plain table panning (g_pan_table); 0x8008 = table panning with DPL2 phase
};

s32 sound_vol_group(const SFXBlock* block, s16 index);   // 0x3d1e40 -1 if no such sound
void reset_group_duckers();                // 0x3d1e90
s32 get_group_volume(s32 group);           // 0x3d1ed8 32 = master
s32 get_playback_mode();                   // 0x3d1f08
s16 get_volume_curve();                    // 0x3d1f18
void compute_volume_pan(s32 vol, s32 pan_a, s32 vol2, s32 pan_b, s32 pan_c, be<s32>* out, u32 flags);   // 0x3d1f28
void pan_to_lr(s32 vol, s32 pan, be<s16>* lr);   // 0x3d20a0
s16 group_scaled_volume(s16 vol, s32 group);   // 0x3d2378
s16 midi_pan_to_degrees(s32 pan);          // 0x3d2450 0..127 -> 270..360/0..90
void set_group_ducker(u32 group, const GroupDucker* params);   // 0x3d24a0 null: remove
float group_gain(s32 group);               // 0x3d2600 32 = master
void apply_playback_mode();                // 0x3d26c0
void set_playback_mode(s32 mode);          // 0x3d2b00
void init_audio_output();                  // 0x3d2b10
s32 handle_vol_group(u32 handle);          // 0x3d2b90 -1 if the handle is stale
void compute_output_gains(const be<s32>* vol_pan, float vol, float dry, float wet, float pan_offset, float spread,
                          s32 group, s16 flags, be<f32>* gains);   // 0x3d2bd0
s32 update_voice_volume(s32 voice, s32 reset);   // 0x3d3a30
void refresh_group_volumes(u32 mask);      // 0x3d3e18
void update_duckers();                     // 0x3d3f80
void set_volume_curve(s16 curve);          // 0x3d4218
void set_group_volume(s32 group, s32 vol); // 0x3d4230

}  // namespace gowc::snd
