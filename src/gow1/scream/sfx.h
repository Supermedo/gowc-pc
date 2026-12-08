// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, sound (SFX block) handler support
// (0x3e0188..0x3e2468): grain stepping and global registers, sound lookups, instance limits and handler
// allocation, the voice callback of sound handlers, and the parameter setters (pitch, note, registers,
// volume/pan, effect sends, 3D positions) that walk a handler's child sounds and update its voices.
//
// Volume/pan arguments: -1 = the sound's default, -2 = keep the current base value, 0x7fffffff (volume)
// = keep; a negative volume is used as is (no fade stop).
#pragma once
#include "gow1/scream/scream.h"

namespace gowc::snd {

// the parameter block of set_handler_range (Handler::range / range_mode)
struct RangeParams {
    be<f32> range[2];         // 0x00
    be<u32> mode;             // 0x08
};
GOWC_SIZE(RangeParams, 0xc);

bool begin_grain_stepping();               // 0x3e0188 false if already stepping
bool end_grain_stepping();                 // 0x3e01b8 false if not stepping
s32 grain_stepping();                      // 0x3e01e0
s32 get_global_reg(s32 n);                 // 0x3e01f0 n = 1..64, 0 otherwise
void set_global_reg(s32 n, s8 value);      // 0x3e0218 n = 1..64
s32 find_on_stop_marker(const Handler* h); // 0x3e0238 grain index, -1 if none or it is the last grain
s32 find_sound_index(const SFXBlock* b, const SFX* s);   // 0x3e02b8 -1 if not in the block
u32 block_sound_is_looper(const SFXBlock* b, s32 index);   // 0x3e0310 SFX flags bit 0
s32 pan_by_distance(s32 pan, s32 distance);   // 0x3e0338
s32 tone_priority(const SoundHandler* h, const Tone* t);   // 0x3e03c0 voice priority, lowered for quiet sounds
s32 check_instance_limit(const SFX* sfx, s32 vol, s32 match_sfx, SoundHandler** victim);   // 0x3e0528
SoundHandler* alloc_sound_handler(const SFX* sfx, s32 vol, s32 match_sfx);   // 0x3e06c0 null if limited
void sound_voice_callback(s32 voice, Handler* h, s32 reason);   // 0x3e0760 Voice::callback of sound voices
void update_handler_pitch(Handler* h);     // 0x3e08b8
void set_handler_pitch_mod(u32 handle, s16 pm);   // 0x3e0be8
void set_handler_pitch_bend(u32 handle, s16 pb);  // 0x3e0cd0
void set_handler_note(u32 handle, s32 note);      // 0x3e0d80 note * 128 + fine
void set_handler_regs(u32 handle, const be<s32>* regs);   // 0x3e0df0 four registers
void set_handler_reg(u32 handle, u32 reg, s8 value);      // 0x3e0e78 reg 0..3
s8 get_handler_reg(u32 handle, u32 reg);          // 0x3e0f18 0 if invalid
s32 get_current_grain(u32 handle);                // 0x3e0fd8 -1 if none
void set_handler_18_1a(u32 handle, s16 a, s16 b, s32 skip_children);   // 0x3e1080
void set_handler_fx(u32 handle, const be<f32>* fx);   // 0x3e1308 {send, gains[8], vol scale}; -1 = default, -2 = keep
void set_handler_vol_pan_x(u32 handle, s32 vol, s32 pan, s32 x, s32 skip_children);   // 0x3e14d8
void set_handler_vol_pan(u32 handle, s32 vol, s32 pan, s32 skip_children);   // 0x3e19b0
void refresh_sfx_handlers(const SFX* sfx);        // 0x3e1e48 the SFX's volume/pan changed
void set_handler_range(u32 handle, const RangeParams* r);   // 0x3e1f80
void set_handler_vec(u32 handle, const Handler::Vec3Param* v, u32 mask);   // 0x3e2088 masks 0x2000..0x10000
void set_handler_params_14(u32 handle, const be<u32>* p);   // 0x3e2368 Handler::_8c.._98

}  // namespace gowc::snd
