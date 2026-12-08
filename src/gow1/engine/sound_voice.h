// SuperMedo God of War Collection PC - decompiled GOW1: a voice of a sound (class 24's 0x38-byte objects),
// shared by class 24's server (pooled_server.cpp) and class 26's emitters (level_sets.cpp)
#pragma once
#include "gow1/engine/object.h"

namespace gowc::engine {

// the object header without its guard: the emitter's ring link takes 0x10..0x18
struct SoundVoice {
    be<u32> id;            // 0x00 as ObjHdr::id
    be<u16> state;         // 0x04
    be<u16> slot;          // 0x06
    bep<ObjHdr> next;      // 0x08 the manager's active list
    bep<ObjHdr> prev;      // 0x0c
    ObjLink link;          // 0x10 on the emitter's ring
    u8 play_state;         // 0x18 1: playing, 3: stopping, 4 / 0: ...
    u8 busy;               // 0x19 nonzero: wait for the sound tick before stopping
    be<u16> vflags;        // 0x1a 0x2000 looping, 0x4000, 0x800 (from the emitter's flags 4 / 0x20 / 0x40)
    be<u32> handle;        // 0x1c SCREAM handle: bits 0-3 the volume group, bit 4 looping, 16-27 the serial, 28-31 the slot
    be<u32> voice;         // 0x20 the playing SMPD voice (0: none; nonzero: kept)
    u8 send[4];            // 0x24
    be<s16> vol_l;         // 0x28 0..0x400
    be<s16> vol_r;         // 0x2a
    be<s16> pan_l;         // 0x2c degrees (0..720)
    be<s16> pan_r;         // 0x2e
    be<s16> pitch;         // 0x30
    be<s16> fx;            // 0x32
    be<u32> dirty;         // 0x34 what changed (each field its bit)
};
GOWC_SIZE(SoundVoice, 0x38);

bool sound_handle_alive(const be<u32>* handle);          // 0x1b2754 a SCREAM handle still names its voice
void sound_voice_take_handle(SoundVoice* v);             // 0x1b2828
void sound_voice_set_handle(SoundVoice* v, u32 handle);  // 0x1b28b4
void sound_voice_start(SoundVoice* v, const ObjDef* sound);   // 0x1b3424
void sound_voice_kill(SoundVoice* v);                    // 0x1b2c08

}  // namespace gowc::engine
