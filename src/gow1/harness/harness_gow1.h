// SuperMedo God of War Collection PC - PC harness (no PS3 counterpart): GOW1 internal hooks and variables.
//
// Shared between src/gow1/harness/harness_gow1.cpp (the GOW1 command registrations) and the minimal hook sites
// in src/gow1/game/ and src/gow1/foe/. None of the files that include this header are in src/gow2/shared_files.txt.
#pragma once
#include "platform/harness/harness.h"

namespace gowc::harness {

// Run-time debug variables replacing the one-shot GOWC_* environment checks in GOW1 game/foe code.
// Defined at namespace scope in harness_gow1.cpp so they are unique across TUs and visible to var_list at boot.
extern Var g_var_god;             // GOWC_GOD: keep hero health full
extern Var g_var_magic;           // GOWC_MAGIC: keep hero magic full
extern Var g_var_hero_log;        // GOWC_HEROLOG: log hero state every N frames (0 = off)
extern Var g_var_auto_qte;        // GOWC_AUTOQTE: auto-complete QTE button/stick prompts
extern Var g_var_player_dmg;      // GOWC_PLAYER_DMG: player hit damage scale in percent (100 = 1.0x)
extern Var g_var_flow_log;        // GOWC_FLOWLOG: log game flow state every N frames (0 = off)
extern Var g_var_var_log;         // GOWC_VARGET: log LevelData script variable reads/writes
extern Var g_var_countdown_hold;  // GOWC_CD_HOLD: freeze script countdown timers

// Queued warp / glide requests from hero_warp and hero_glide, consumed inside player_brain_after
// (src/gow1/game/player.cpp) so placement uses the same safe path as GOWC_WARP.
bool gow1_take_warp(float& x, float& y, float& z);
bool gow1_take_glide(float out[6], int& frames);
void gow1_clear_pending_motion();
uint32_t gow1_motion_cancel_gen();

// State for level_load so game_flow_level_in_frame (src/gow1/game/game_flow.cpp) applies the same
// entry-point / missing-start-point guard as GOWC_START_LEVEL when jumping to sub-levels.
bool gow1_level_load_active();
const char* gow1_level_load_from();
void gow1_level_load_clear();

}  // namespace gowc::harness
