// SuperMedo God of War Collection PC - decompiled GOW1: Medusa's Gaze stages (behaviours.cpp), tweakable under
// /Player/MedusaHead (script_commands.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::game {

// a Medusa's Gaze stage ("Stage %d ...")
struct GazeEffectSettings {
    be<f32> distance;              // +0x00 12 (Distance)
    be<f32> cone_base_radius;      // +0x04 3.25 (Cone Base Rad)
    be<f32> cone_top_radius;       // +0x08 0.5 (Cone Top Rad)
    be<f32> drain;                 // +0x0c 3 (Drain)
    be<f32> flash_distance;        // +0x10 14 (Flash Distance)
    be<f32> flash_cone_base_radius;   // +0x14 2.5 (Flash Cone Base Rad)
    be<f32> flash_cone_top_radius;    // +0x18 0.5 (Flash Cone Top Rad)
    be<f32> flash_points;          // +0x1c 10 (Flash Points)
    be<u32> allow_flash_freeze;    // +0x20 1 (Allow Flash Freeze)
    be<f32> nuke_points;           // +0x24 10 (Nuke Points)
    be<u32> allow_nuke;            // +0x28 1 (Allow Nuke)
    be<u16> freeze_factor;         // +0x2c 1 (Freeze Factor)
    be<u16> flash_freeze_factor;   // +0x2e 10000 (Flash Freeze Factor)
    char beam_object[0x18];     // +0x30 "goEyeBeam" (Effect)
    char flash_object[0x18];    // +0x48 "goMedHeadFlash" (Flash Effect)
};
GOWC_SIZE(GazeEffectSettings, 0x60);
extern GazeEffectSettings g_gaze_effects[3];   // 0x562110

}  // namespace gowc::game
