// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): play assists.
//
//   - Auto QTE (settings.ini AutoQTE, request #11): while the game shows one of its quick-time prompts in play, the
//     pad gets what the prompt asks for, as GOW III's Hephaestus' Ring does: a face button's prompt (and a mash
//     prompt) its button pressed and let go again and again, a stick rotation the left stick turned the shown way, a
//     stick shake the stick pushed from side to side (or back and forth). The prompts are the ones the button icons
//     already know (engine/engine/pc_button_icons.cpp); prompts that start something (the circle over a stunned
//     enemy, "R2" at a chest or door, "R1" at a ledge) are left to the player.
//   - Costumes (request #87): see costume() below.
//   - Cheats (request #13; CheatHealth, CheatMagic, CheatRage, OrbMultiplier): each frame of the hero the chosen meters
//     are filled (each game's hero frame calls its own filler), and the red orbs an orb pays are multiplied.
#pragma once

#include "platform/input_bindings.h"

namespace gowc::platform::pc_assist {

enum Qte { kQteNone, kQteMash, kQteRotateCW, kQteRotateCCW, kQteShakeX, kQteShakeY };

// AutoQTE is on (any thread)
bool auto_qte();
// (the game thread, the prompt hooks) a QTE prompt was drawn this frame: what it asks for (`action`: a bindings::Action
// for kQteMash)
void note_qte(Qte kind, int action);
// (issue #130; the game thread, each game's game_prompt_show_queued) the HUD prompt slot whose prompt is up (-1: none).
// Slot 2 is what the hero holds (both games' actor_tie: GOW1's ballista crank "WiggleBackForth", GOW2's turning handles'
// stick rotation): a stick prompt there tells the player how to move what he holds, it is no QTE, and the turned or
// shaken stick only fought the player's own push. A button mash there (GOW1's "R2ButtonPress" door lift) still counts.
void note_prompt_slot(int slot);
// (the game thread, src/sdk/pad.cpp: every read of port 0, after pc_camera::filter_pad) the assists' input
void filter_pad(bindings::Ps3Pad& p);

// (request #87) a new game's costume, any of the game's costumes, unlocked or not (PC Settings "New game costume";
// each game's new game puts it in its Costume_Choice variable, so saves keep it). A costume's own effects come with
// its hero file and stay. costume_count: 5 in GOW1 (r_hero1..5), 7 in GOW2 (r_hero10..16); costume(): 0 or 1..count
int costume_count();
int costume();

// (request #13) the cheats: a meter kept full, and what a red orb counts
enum Cheat { kCheatHealth, kCheatMagic, kCheatRage };
bool cheat(Cheat c);
float orb_multiplier();   // 1, 2, 5 or 10

}  // namespace gowc::platform::pc_assist
