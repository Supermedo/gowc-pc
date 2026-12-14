// SuperMedo God of War Collection PC - PC harness (no PS3 counterpart): GOW2 internal hooks.
//
// Shared between src/gow2/harness/harness_gow2.cpp and the minimal hook sites in src/gow2/game/.
#pragma once

#include "platform/harness/harness.h"

namespace gowc::harness {

// Runtime variable form of GOWC_MOVIE_SKIP (defined in src/gow2/game/script_entities2.cpp); read by both
// script_requests_run2 (stage 2) and movie_run2 (live mid-movie skip).
extern Var g_var_movie_skip;

// Consumed once by player_entity_thaw2 (src/gow2/game/script_spawn2.cpp) when a harness level_load is in flight,
// enabling a safe entry-point / missing-start-point fallback without altering the PS3 path otherwise.
bool gow2_consume_level_load_thaw();

// Consumed once by game_flow_hero_wait_frame2 (src/gow2/game/game_flow2.cpp) right after level_start2 so
// g_00577e28 is cleared when it was set by harness level_load from the menu (state 3), leaving PS3 bonus
// launches untouched.
bool gow2_consume_menu_level_load();

// Clears pending harness level_load flags when returning to the shell/menu (game_flow_shell_frame2).
void gow2_clear_level_load_flags();

}  // namespace gowc::harness
