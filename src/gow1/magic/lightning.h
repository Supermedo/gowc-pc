// SuperMedo God of War Collection PC - decompiled GOW1: Poseidon's Rage, the "Lightning" magic
// (SCR_Lightning, 0xe9d9c-0xea4ff and 0xeac64-0xec8b4). While it lasts, Kratos floats in a crackling sphere
// ("goLightningRadius") under a main bolt; up to five single bolts reach the targets within range and hurt
// them a few times a second; strikes ("goStrikeGrp") fall around him; mashing the button raises the damage
// and the reach. The light flashes between the stage's camera filters meanwhile.
//
// Its statics live next to each other on the PS3 (0x561f28-0x5620eb). game/sub_track.h and
// game/lightning.h hold the first ones under older names: g_sub_track_state (0x561f28: +0 the main bolt,
// the flash, the flash's light set at +0x10), g_sub_track_ranges (0x562018: +0 cancel, +4 allow movement,
// the impulses), g_sub_track_params (0x56202c, the three stages; read here through LightningStage).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::engine { struct C4Obj; }

namespace gowc::magic {

// a stage's settings (game::SubTrackParams, "/Player/Lightning/Stage %d ...")
struct LightningStage {
    be<f32> damage_per_second;   // 0x00 10
    be<f32> magic_drain;         // 0x04 10
    be<f32> duration;            // 0x08 3 seconds
    be<f32> reach;               // 0x0c 6
    be<f32> mash_damage_scale;   // 0x10 1 (at a full mashometer)
    be<f32> mash_reach_scale;    // 0x14 1
    be<f32> mashometer_drain;    // 0x18 5 per second
    be<f32> mashometer_max;      // 0x1c 10
    be<u32> allow_mashing;       // 0x20 1
    be<f32> tint[3];             // 0x24 1, 1, 1: the player while it lasts, and the targets
    be<s16> bright_filter;       // 0x30 6 the camera filter at a flash
    be<s16> dark_filter;         // 0x32 -1 between flashes
    be<s16> flash_freq;          // 0x34 5 flashes per second
    be<s16> fog_template;        // 0x36 0 the fog (-1: none) whose colour the flash lights
};
GOWC_SIZE(LightningStage, 0x38);

// the shared settings (0x50e898 data, "/Player/Lightning"; script_commands.cpp's LightningTuning)
struct LightningTuning {
    be<s16> damage_freq;         // 0x00 5 hits a second
    u8 _02[2];
    be<f32> mash_max_spin;       // 0x04 1200 degrees a second at a full mashometer
    be<f32> movement_speed;      // 0x08 10
    be<s16> from_above_bolt_freq;   // 0x0c 20 strikes a second
    u8 _0e[2];
    char hit_sound[0x18];        // 0x10
    be<s32> hit_context;         // 0x28 -1
};
GOWC_SIZE(LightningTuning, 0x2c);

// a bolt to one target
struct LightningBeam {
    bep<engine::Instance> bolt;  // 0x00 "goLightningSingleBolt" (spawned on first use)
    be<u32> target;              // 0x04 the target's handle (0: none)
    be<f32> timer;               // 0x08 until the next hit
};
GOWC_SIZE(LightningBeam, 0x0c);
extern LightningBeam g_lightning_beams[5];   // 0x561fc8

struct LightningStrikes {
    bep<engine::Instance> strike[4];   // 0x00 "goStrikeGrp", reused in turn
    bep<engine::Instance> radius;      // 0x10 "goLightningRadius"
};
GOWC_SIZE(LightningStrikes, 0x14);
extern LightningStrikes g_lightning_strikes;   // 0x562004

struct LightningRun {
    be<s32> users;               // 0x00 SCR_Lightning objects running
    be<f32> strike_timer;        // 0x04 counts down to the next strike
    be<s16> next_strike;         // 0x08 0..3
    u8 _0a[2];
    be<f32> mash;                // 0x0c the mashometer
    be<f32> time;                // 0x10 since the start
    be<f32> radius_scale;        // 0x14 the sphere's size, easing to the reach
};
GOWC_SIZE(LightningRun, 0x18);
extern LightningRun g_lightning_run;   // 0x5620d4

bool lightning_active();                                                  // 0xe9d9c the main bolt exists
void lightning_flash_start(s16 fog, s16 on, s16 off, s16 rate, f32 time);   // 0xe9eac
void lightning_beam_hit_object(LightningBeam* b, engine::Instance* in, u32 handle, f32 damage);   // 0xe9fd4
void lightning_beam_free(LightningBeam* b);                               // 0xea1ac
void lightning_stop();                                                    // 0xea1f4
void lightning_set_cancel(u32 on);                                        // 0xea394
engine::ObjClass* lightning_level();                                      // 0xea3a8 the "WAD_R_Lghtn" level
LightningBeam* lightning_beam(u32 i);                                     // 0xea424
void lightning_release(engine::C4Obj* o);                                 // 0xeac64
void lightning_beam_hit_creature(LightningBeam* b, void* target, u32 handle, f32 damage);   // 0xead48
void lightning_beam_update(LightningBeam* b);                             // 0xeb118
void scr_lightning(engine::C4Obj* o);                                     // 0xeb644

}  // namespace gowc::magic
