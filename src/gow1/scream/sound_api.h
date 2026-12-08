// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, sound API (0x3d8b90..0x3db4d8).
//
// Playing sounds of SFX blocks by index or name, finding blocks/sounds by name, and reading or changing a
// playing sound through its handle. Sounds of SFX blocks (handle kind 5) are handled by the core; other
// handle kinds are forwarded to their registered HandlerType callbacks.
#pragma once
#include "gow1/scream/scream.h"

namespace gowc::snd {

s32 set_random_index(u16 index);                    // 0x3d8b90 -1 if index > 249
void set_pan_table(be<s16>* table);                 // 0x3d8bf8
be<s16>* get_pan_table();                           // 0x3d8c08
void select_pan_table(s32 which);                   // 0x3d8c18 0 = default, 1 = second table
s32 get_block_type_word(SFXBlock* b);               // 0x3d8c88 0x1e00 for an SFX block, else 0
void set_81240c(s32 value);                         // 0x3d8cc0 clamped to 0..127
s32 get_81240c();                                   // 0x3d8ce8
s32 collect_tones(SFXBlock* b, s32 prog, s32 key, bep<Tone>* out);   // 0x3d8cf8 up to 32
s32 sound_name_hash(const char* name);              // 0x3d8de0 0..31
s32 find_sound_by_name(SFXBlock* b, const char* name, SFXBlock** out);   // 0x3d8e68 index or -1
SFXBlock* find_block_by_name(const char* name);     // 0x3d90d8
void stop_block_sounds(SFXBlock* b, s32 immediate);   // 0x3d91a8
s32 get_sound_pitch_mod(u32 handle);                // 0x3d92c0
s32 get_sound_pan(u32 handle);                      // 0x3d9380
s32 get_sound_pitch_bend(u32 handle);               // 0x3d9438
s32 get_sound_note(u32 handle);                     // 0x3d94c0 note * 128 + fine
void get_sound_18_1a(u32 handle, s16* a, s16* b);   // 0x3d9558 Handler::_18 / _1a of a stream or sound
u32 sound_is_still_playing(u32 handle);             // 0x3d9608 the handle, or 0
void continue_sound(u32 handle);                    // 0x3d9670
void pause_sound(u32 handle);                       // 0x3d96d0
void set_sound_regs(u32 handle, const be<s32>* regs);   // 0x3d9730 four registers
void set_sound_reg(u32 handle, s32 reg, s8 value);  // 0x3d9800
s32 get_sound_reg(u32 handle, s32 reg);             // 0x3d98f0
void set_sound_pitch_mod(u32 handle, s16 pm);       // 0x3d99d8
void set_sound_pitch_bend(u32 handle, s16 pb);      // 0x3d9ab0
void set_sound_note(u32 handle, s32 note);          // 0x3d9b80
void set_sound_fx(u32 handle, const be<f32>* fx);   // 0x3d9c50 PlayParams::fx_send.. (10 floats)
void set_sound_range(u32 handle, const be<u32>* range);   // 0x3d9d28 PlayParams::range (f32, f32, u32)
void set_sound_vec(u32 handle, const Handler::Vec3Param* v, u32 mask);   // 0x3d9e00
void set_sound_params_14(u32 handle, const be<u32>* p);   // 0x3d9ef0 PlayParams::_14
void set_sound_18_1a(u32 handle, s16 a, s16 b);     // 0x3d9fc8
void set_sound_vol_pan_x(u32 handle, s32 vol, s32 pan, s32 x);   // 0x3da0c0
u32 set_sound_params(u32 handle, PlayParams* p);    // 0x3da230 the handle, 0 if stale
u32 set_sound_fx_levels(u32 handle, const f32* levels);   // 0x3da6b0 send level + 8 gains
void set_sound_vol_pan(u32 handle, s32 vol, s32 pan);   // 0x3da728
u32 set_sound_vol_pan_pm_pb(u32 handle, u32 mask, s32 vol, s32 pan, s16 pm, s16 pb);   // 0x3da820
void* get_sound_user_data(SFXBlock* b, const char* bank_name, s32 index, const char* sound_name);   // 0x3daa18
s32 is_sound_a_looper(SFXBlock* b, const char* bank_name, s32 index, const char* sound_name);   // 0x3dab98
s32 is_block_sound_a_looper(SFXBlock* b, s32 index);   // 0x3dad78
void stop_sound(u32 handle);                        // 0x3dae68
u32 play_sound_ex(SFXBlock* b, s32 index, s32 vol, s32 pan, s16 pm, s16 pb);   // 0x3daed0 b -1: g_blocks2
u32 play_sound_params(PlayParams* p);               // 0x3db0a0
u32 play_sound_by_name(SFXBlock* b, const char* bank_name, const char* sound_name, s32 vol, s32 pan, s16 pm, s16 pb);   // 0x3db350

}  // namespace gowc::snd
