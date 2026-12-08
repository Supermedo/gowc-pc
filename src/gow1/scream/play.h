// SCREAM (989 Sound) core: starting and stopping sounds, the tone/LFO/stream/child-sound grains and the
// stream track volumes (GOW1 0x3e4e20..0x3e8000).
#pragma once

#include "gow1/scream/scream.h"

namespace gowc::snd {

// Parameters of a stream start, given to the snd_stream hooks g_8126b0 (defaults) and g_8126ac (start).
// Same head as PlayParams up to 0xa4.
struct StreamParams {
    be<s32> vol_base;         // 0x00 the sound's vol_base (default 0x400)
    be<s32> pan_base;         // 0x04 the sound's pan_base
    be<s16> pitch_mod;        // 0x08 Handler::pitch_mod
    u8 _unk_0a[6];            // 0x0a
    be<u32> mask;             // 0x10 0x80001fda, | 0x2000.. for each 3D vector set, 0x20000 range
    be<u32> _14;              // 0x14 Handler::_8c
    be<f32> _18[3];           // 0x18 Handler::_90
    be<f32> fx_send;          // 0x24
    be<f32> fx_gains[8];      // 0x28
    be<f32> vol_scale;        // 0x48 default 1.0
    u8 _unk_4c[4];            // 0x4c
    be<s32> _50;              // 0x50 Handler::_1e
    be<s16> _54;              // 0x54 Handler::_18 (default 0x400)
    be<s16> _56;              // 0x56 Handler::_1a
    Handler::Vec3Param vec[4];   // 0x58 masks 0x2000, 0x4000, 0x8000, 0x10000
    be<f32> range[2];         // 0x98 mask 0x20000
    be<u32> range_mode;       // 0xa0
    be<u16> _a4;              // 0xa4 stream grain data +0x0a
    be<u16> _a6;              // 0xa6 stream grain data +0x0c
    be<s16> vol;              // 0xa8 0..127 (flags 0x20000000)
    be<s16> pan;              // 0xaa 0..359 (flags 0x10000000)
    be<f32> levels[8];        // 0xac track levels 0..1 (default 1.0; flags 8)
    bep<char> filename;       // 0xcc
    be<u32> _d0;              // 0xd0 stream grain data +0x1c (path mode → QueuedFile::_108)
    be<u32> bin_off;          // 0xd4 flags&2: binary source fields → QueuedFile::_108/_10c
    be<u32> bin_len;          // 0xd8
    be<s32> vol_group;        // 0xdc the SFX's volume group
    be<u32> flags;            // 0xe0 bit 31 always set by the grain; 2=binary, 0x10/0x20/0x40 queue ops
    be<u32> _e4;              // 0xe4 → QueuedFile loop_count / loop_accum
    be<u32> sync_handle;      // 0xe8 a stream already playing under the sound (types 2/4/6, flag 1)
    be<s32> _ec;              // 0xec default -1
    be<f32> file_time_base;   // 0xf0 → QueuedFile::time_base
    u8 queue_mark;            // 0xf4 set when queueing behind a live stream → handler flags |= 2
    u8 _f5[3];
    be<u32> queue_handle;     // 0xf8 type 8: the stream under the sound to queue behind
    be<s32> _fc;              // 0xfc → Stream::sync_flags
    be<s32> _100;             // 0x100 → Stream::sync_align
    be<u32> _104;             // 0x104 → QueuedFile::_304
};
GOWC_SIZE(StreamParams, 0x108);

// What set_track_volumes changes.
struct TrackVolumes {
    u8 _unk_00[2];            // 0x00
    be<u16> mask;             // 0x02 tracks to change (bit n = track n)
    be<f32> vol[8];           // 0x04 0..127; -1..-4 the sound's registers, -5 keep the old target, <= -6 globals
    u8 _unk_24[0x20];         // 0x24
    be<f32> time[8];          // 0x44 seconds to get there (<= 0: at once)
};
GOWC_SIZE(TrackVolumes, 0x64);

// The track-volume effect. It comes from the 0x24-byte Effect pool (alloc_effect 0x3db8c8) but uses fields
// up to 0xb8, so on the PS3 it writes into the next four pool slots (kept as in the original).
struct TrackVolEffect {
    be<u32> flags;            // 0x00 bit 0 in use, 0x20 track volumes, bit 31 while set_track_volumes runs
    be<s32> _04;              // 0x04
    be<s32> _08;              // 0x08
    bep<Effect> next;         // 0x0c
    fnp<s32(Effect*, Handler*)> callback;   // 0x10 track_volume_effect
    be<f32> step[8];          // 0x14 level change per tick
    u8 _unk_34[0x22];         // 0x34
    be<u16> mask;             // 0x56 tracks still moving
    be<f32> target[8];        // 0x58
    u8 _unk_78[0x20];         // 0x78
    be<f32> time[8];          // 0x98
};
GOWC_SIZE(TrackVolEffect, 0xb8);

s32 grain_stream(SoundHandler* h, SFX* sfx, Grain* g);   // 0x3e4e20 type 45
s32 grain_branch_to_child(SoundHandler* h, SFX* sfx, Grain* g);   // 0x3e5838 type 8
s32 grain_silence_voices(SoundHandler* h, SFX* sfx, Grain* g);   // 0x3e5b48 type 42
s32 grain_plugin(SoundHandler* h, SFX* sfx, Grain* g);   // 0x3e5bb8 type 7
s32 grain_key_off_voices(SoundHandler* h, SFX* sfx, Grain* g);   // 0x3e5c50 type 41
s32 stop_sound_script(SoundHandler* h, s32 immediate, s32 mark_stopping);   // 0x3e5ca0
void key_off_sound(u32 handle);   // 0x3e5ed0
s32 grain_lfo(SoundHandler* h, SFX* sfx, Grain* g);   // 0x3e5f80 type 4
s32 grain_tone(SoundHandler* h, SFX* sfx, Grain* g);   // 0x3e60f8 types 1 and 9
u32 start_sound_at_grain(SFXBlock* block, u32 index, s16 grain, const be<f32>* fx);   // 0x3e6688
void print_handle_started(Handler* h);   // 0x3e68f8
u32 play_sound(SFXBlock* block, s32 index, s8 vol_group, s16 vol, s16 pan, const PlayParams* p);   // 0x3e6af0
s32 grain_start_child_sound(SoundHandler* h, SFX* sfx, Grain* g);   // 0x3e7308 type 5
s32 grain_step();   // 0x3e79f0
s32 track_volume_effect(Effect* e, Handler* h);   // 0x3e7a48
void set_track_volumes(u32 handle, const TrackVolumes* p);   // 0x3e7cb8
s32 auto_vol_effect(Effect* e, Handler* h);   // 0x3e80d0 Effect callback: one step of a volume fade
void auto_vol(u32 handle, s32 vol, s32 time, s32 mode);   // 0x3e82c0 fade a sound to `vol` over `time` ticks

}  // namespace gowc::snd
