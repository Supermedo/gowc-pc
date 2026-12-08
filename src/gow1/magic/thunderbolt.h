// SuperMedo God of War Collection PC - decompiled GOW1: Zeus' Fury ("Thunderbolt") housekeeping (thunderbolt.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine { struct C4Obj; struct ObjClass; struct Instance; }

namespace gowc::magic {

extern bep<engine::Instance> g_thunderbolt_bolt;     // 0x5624bc
extern bep<engine::Instance> g_thunderbolt_charge;   // 0x5624c0
extern u8 g_thunderbolt_triggers;                    // 0x5624c4
extern be<s16> g_thunderbolt_clips[7];               // 0x56254c
extern s8 g_thunderbolt_charging;                    // 0x56255a
extern s8 g_thunderbolt_showing;                     // 0x56255b
extern be<u32> g_thunderbolt_kept;                   // 0x56255c
extern s8 g_thunderbolt_state;                       // 0x562560 0 idle, 1/2 a charge (to throw), 3 a throw queued
extern s8 g_thunderbolt_count;                       // 0x562561 queued throws
extern be<f32> g_thunderbolt_time;                   // 0x562564 seconds charged

// a stage of the magic (script_commands.cpp's ThunderboltStage, 0x5624c8)
struct ThunderboltStage {
    be<s32> arrow_emitter;       // 0x00
    be<f32> magic_drain;         // 0x04
    be<f32> playback_speed;      // 0x08
    be<f32> charge_time;         // 0x0c
    be<u32> allow_charging;      // 0x10
    struct Charge {
        be<s32> arrow_emitter;
        be<f32> threshold;
        be<f32> magic_drain;
    } charge[2];                 // 0x14, 0x20
};
GOWC_SIZE(ThunderboltStage, 0x2c);

s32 thunderbolt_shown();                              // 0xfa564
void thunderbolt_trigger_release(engine::C4Obj* o);   // 0xfa594
void thunderbolt_clip_play(s32 clip, f32 weight);     // 0xfa64c
void thunderbolt_clips_reset();                       // 0xfa740
void thunderbolt_charge_release(engine::C4Obj* o);    // 0xfa7ec
void thunderbolt_clip_set(s32 clip, f32 weight, f32 phase);   // 0xfa80c
void thunderbolt_remove();                            // 0xfa95c
void thunderbolt_show_release(engine::C4Obj* o);      // 0xfa9b4
engine::ObjClass* thunderbolt_level();                // 0xfa9d4 "WAD_R_Thblt"
void thunderbolt_spawn();                             // 0xfaa50
void thunderbolt_keep(u32 keep);                      // 0xfab14
void scr_playback_thunderbolt(engine::C4Obj* o);      // 0xfaef0
void scr_trigger_thunderbolt(engine::C4Obj* o);       // 0xfafd4
void scr_throw_thunderbolt(engine::C4Obj* o);         // 0xfb190
void scr_show_thunderbolt(engine::C4Obj* o);          // 0xfb738
void thunderbolt_find_clips();                        // 0xfb8c8
void scr_charge_thunderbolt(engine::C4Obj* o);        // 0xfba2c

}  // namespace gowc::magic
