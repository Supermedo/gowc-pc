// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the camera options, shared by both games.
//
//   - Field of view (settings.ini CameraFov, percent; 100 = the game's own): the gameplay camera's view is widened or
//     narrowed (the tangent of its half angle scaled, so 133 shows what a 21:9 screen would beside a 16:9 one).
//   - Camera distance (CameraDistance, percent; 100 = the game's own): the gameplay camera moves along the line to
//     the point it looks at (that point stays where it was on screen). A small range: the levels are built for
//     the designers' angles.
//   - Right stick (StickLayout, 0 Classic): Classic is the PS3's, the stick rolls. Modern makes the right stick a
//     small look-around (the camera orbits its point by a few degrees and springs back when let go) and rolls with
//     L1 held and the left stick tilted after it (sent to the game as the right stick).
//   - Photo mode (PhotoMode, 0 off): an R3 tap (or F2) in play: the world stops, the HUD is hidden and the camera
//     flies freely; the same again (or Circle) gives the game back as it was. While it is on, R3 is the camera's and
//     never reaches the game (both games use it only for port debug aids; L3 + R3 is Rage, so it is left alone).
//   Both are set on the games' own Controller Display screen (the controller diagram in Options).
//   - The debug free camera (GOWC_FREECAM=1, or 2 for always on; never in the player's menu): the photo
//     camera without stopping the world or hiding the HUD.
//
// Every one is off (or 100%) by default; then nothing here changes a camera, the pad or a frame.
//
// Matrices here are native floats in the games' layout: rows 0..2 the camera's x, y, z axes (it looks down -z),
// row 3 its position (m[12..14]).
#pragma once
#include <cstdint>

#include "platform/input_bindings.h"
#include "platform/pc_ui.h"

namespace gowc::platform::pc_camera {

// ---- the game thread: the pad (src/sdk/pad.cpp, every read of port 0, with the PS3 view of the read: mapped
// keyboard / controller and the pad scripts together). The camera's controls are taken out of it: while the
// photo / free camera flies the game sees an idle pad; while the nudge is held, no R3 and a centred right stick.
void filter_pad(bindings::Ps3Pad& p, bool focused);

// ---- the game thread: the games' hooks
// (each game's playing frame) the game is in play this frame: photo mode may start
void note_play_frame();
// photo mode is on: the world must stay stopped (the game holds its pause without a menu) and the HUD hidden
bool photo_active();
// the HUD is not drawn (photo mode)
bool hud_hidden();
// (the games' Controller Display, each frame it is drawn) the screen is up: while it is, d-pad left / right switch the
// right stick's layout and Square photo mode (kept from the game), and a hint row under the diagram shows both
void note_controller_screen();
// the gameplay camera's final matrix and fov (radians, the game's full angle) for this frame, `focus` the point it
// looks at (null: none; the distance and nudge are then not applied). Applies the field of view, the distance,
// the nudge and the debug free camera. `weight` (0..1): how much of the field of view / distance / nudge applies
// (GOW2: less while a cutscene camera's look is blended in). Returns true when it changed anything.
bool gameplay(float m[16], float* fov, const float* focus, float weight = 1.0f);
// (each game's playing frame, also while photo mode holds the world) the camera seen this frame: while the photo
// camera flies it replaces m / fov (true: written); once it lands the camera as it was before is given back
// (true once).
bool photo_frame(float m[16], float* fov);
// (the same frame) there is no camera to fly: photo mode is given up
void photo_abort();

// ---- the overlay (RSX thread)
// true: the photo mode's help or the Controller Display's hint row is up (draw it)
bool overlay_wanted();
void draw(ui::Canvas& c);

}  // namespace gowc::platform::pc_camera
