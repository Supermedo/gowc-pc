// SuperMedo God of War Collection PC - decompiled GOW1: the /System variables the VFS makes at start-up
// (sound tuning; the Flash ones are in 0x181530).
#include "gow1/vfs/variables.h"
#include "gow1/engine/flash_player.h"

extern "C" {
extern gowc::u8 g_0052b59c[0xc8];   // the sound tuning values (reverb presets, underwater, mic)
extern gowc::u8 g_006cfd4c[0xb0];
extern gowc::u8 g_0069e7e4[4];      // the styles' blue components
extern gowc::u8 g_0069e7e8[];       // +0x10 the /System/Flash directory   // +0x90 Override Reverb, +0x94.. Doppler, Directionality, Slow Mo
}

namespace gowc::vfs {

namespace {

const char kSoundDir[] = "/System/Sound";   // (0x5316a8 points at it)
u8* sound_values() { return g_0052b59c; }
u8* sound_state() { return g_006cfd4c + 0x90; }   // 0x6cfddc

// @gow1 001c2594
void sound_vars_extra(const char*) {}

// @gow1 001b06dc  the reverb presets and the listener's tuning
void sound_reverb_vars(const char* dir) {
    static const char* const kReverb[7] = {"Outdoor Small", "Outdoor Medium", "Outdoor Large", "Indoor Small",
                                           "Indoor Medium", "Indoor Large", "Underwater"};   // 0x531638
    add_flag(dir, "Override Reverb", sound_state());
    for (int i = 1; i <= 7; ++i) add_s32(dir, kReverb[i - 1], sound_values() + i * 4);
    sound_vars_extra(dir);
    add_f32(dir, "Doppler", sound_state() + 4);
    add_f32(dir, "Directionality", sound_state() + 8);
    add_f32(dir, "Doppler Limit", sound_values() + 0x20);
    add_f32(dir, "Slow Mo Scale", sound_state() + 0xc);
    add_f32(dir, "Slow Mo Max Slew", sound_state() + 0x10);
}

}  // namespace

// @gow1 001b3a4c
void sound_vars_init() {
    u8* v = sound_values() + 0x24;   // 0x52b5c0
    make_group(kSoundDir);
    sound_reverb_vars(kSoundDir);
    sound_vars_extra(kSoundDir);
    add_s32(kSoundDir, "Underwater Volume Scale", v + 0xc);
    add_s32(kSoundDir, "Underwater Pitch Offset", v + 0x10);
    add_s32(kSoundDir, "Underwater Music Vol Scale", v + 0x14);
    add_f32(kSoundDir, "Underwater Tween Time", v + 0x18);
    add_f32(kSoundDir, "Mic Max Distance", v + 0x1c);
    add_f32(kSoundDir, "Mic Boom Ratio", v + 0x20);
}

// @gow1 00181530
void flash_vars_init() {
    const char* dir = "/System/Flash";
    *reinterpret_cast<bep<Dir>*>(g_0069e7e8 + 0x10) = make_group(dir);
    u8* v = reinterpret_cast<u8*>(&engine::g_flash_msg_style);
    add_f32(dir, "Msg Type Rate", v);
    add_u8(dir, "Msg Style 1 Red", v + 4);
    add_u8(dir, "Msg Style 1 Green", v + 5);
    add_u8(dir, "Msg Style 1 Blue", g_0069e7e4);
    add_f32(dir, "Msg Style 1 Slant", v + 8);
    add_u8(dir, "Msg Style 2 Red", g_0069e7e4 + 1);
    add_u8(dir, "Msg Style 2 Green", v + 6);
    add_u8(dir, "Msg Style 2 Blue", v + 7);
    add_f32(dir, "Msg Style 2 Slant", v + 0xc);
}

}  // namespace gowc::vfs
