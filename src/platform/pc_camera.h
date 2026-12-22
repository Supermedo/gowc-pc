// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the camera options, shared by both games.
//
//   - Field of view (settings.ini CameraFov, percent; 100 = the game's own): the gameplay camera's view is widened or
//     narrowed (the tangent of its half angle scaled, so 133 shows what a 21:9 screen would beside a 16:9 one).
//   - Camera distance (CameraDistance, percent; 100 = the game's own): the gameplay camera moves along the line to
//     the point it looks at (that point stays where it was on screen). A small range: the levels are built for
//     the designers' angles.
//   - Controller presets (ControlPreset, 0 Classic), set on the games' own Controller Display screen (the controller
//     diagram in Options), whose labels and hints follow the preset:
//       Classic      the original PS2 controls (which the PS3 collection kept).
//       Classic+     the original sticks and buttons in play; Circle goes back in menus (Triangle still does) and Start
//                    pauses (Select opens the menus) in the game and its menus.
//       Modern       Classic+, and: the right stick looks around (the camera orbits its point by a few degrees and
//                    springs back), L1 held then the left stick tilted rolls (sent to the game as the right stick),
//                    R3 alone is Rage (sent as L3 + R3), L3 + R3 together is photo mode.
//       Southpaw     Modern with the sticks swapped in play.
//       Custom       the player's own (CustomButtons, CustomFlags): on the Controller Display, Cross opens its editor,
//                    where the seven labelled actions (kRemap) are moved between their buttons (picking a button
//                    swaps the two actions, so none is left without one) and the extras (the right stick, Rage on R3,
//                    Circle back, Start pause) are chosen. The buttons move in play only (menus keep theirs).
//   - Photo mode (PhotoMode, 0 off; also on the Controller Display): in play an R3 tap (Classic, Classic+, whose
//     L3 + R3 is still Rage) or L3 + R3 (Modern, Southpaw), or F2: the world stops, the HUD is hidden and the camera
//     flies freely; the same again (or Circle) gives the game back as it was.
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
// keyboard / controller and the pad scripts together). The presets' changes are made here, and the camera's controls
// taken out of it: while the photo / free camera flies the game sees an idle pad.
void filter_pad(bindings::Ps3Pad& p, bool focused);

// ---- the game thread: the games' hooks
// (each game's playing frame) the game is in play this frame: photo mode may start
void note_play_frame();
// (each game's flow frame) whether the game is in play or in a menu over it (pause, Power Up, ...): the presets'
// Start / Select swap applies there only (not on the front end's "press Start"). `in_play` is true only while the
// game is in its playing flow state (11); `can_photo` is true when photo mode may start (not during movies, fades,
// level loads, death or info popups). Leaving play or starting a movie aborts photo mode cleanly.
void note_flow(bool in_game, bool in_play = false, bool can_photo = false);

// the controller presets
enum Preset { kClassic, kClassicPlus, kModern, kSouthpaw, kCustom };
constexpr int kPresets = 5;
int preset();
// (the overlay's icons) a Triangle icon shows Circle: the preset's Circle is Back and the game is not in play
bool back_is_circle();
// the Controller Display's labels the preset changes: the text to show instead of the game's (null: the game's own).
// `compact`: GOW2's spacing ("Block/Roll"). The labels other than the right stick's change only while the screen is up.
// A changed label is drawn highlighted (GOW1: kHighlight's colour; GOW2: its texts' style 1, the same red).
enum Label { kLabelRightStick, kLabelLeftStick, kLabelL1, kLabelSelect, kLabelStart,
             kLabelTriangle, kLabelCircle, kLabelCross, kLabelSquare, kLabelR1, kLabelL2 };
const char* diagram_label(Label which, bool compact);
constexpr uint8_t kHighlight[3] = {0xd8, 0x5a, 0x30};   // r g b
// photo mode is on: the world must stay stopped (the game holds its pause without a menu) and the HUD hidden
bool photo_active();
// the HUD is not drawn (photo mode)
bool hud_hidden();
// (issue #111, settings HUDOpacity) what the games' interface is drawn at: the setting while the game is in play,
// 1 in menus (any thread)
float hud_opacity();
// (the games' Controller Display, each frame it is drawn; `game` 1 or 2) the screen is up: while it is, d-pad left /
// right switch the preset, Square photo mode and (Custom) Cross opens its editor (kept from the game), and a hint row
// under the diagram shows them
void note_controller_screen(int game);
// Optional solid-wall segment raycast callback: given world segment from -> to, returns true and writes *hit_dist
// (world distance from `from` to the nearest hit) when static level geometry blocks the segment.
using WallRayFn = bool (*)(const float from[3], const float to[3], float* hit_dist);
// the gameplay camera's final matrix and fov (radians, the game's full angle) for this frame, `focus` the point it
// looks at (null: none; the distance and nudge are then not applied). Applies the field of view, the distance (clamped
// against level walls when `wall_ray` is provided), the nudge and the debug free camera. `weight` (0..1): how much of
// the field of view / distance / nudge applies (0 during cutscenes, QTEs, scripted/focus cameras). Returns true when
// it changed anything.
bool gameplay(float m[16], float* fov, const float* focus, float weight = 1.0f, WallRayFn wall_ray = nullptr);
// When pc_camera has displaced the main gameplay camera (CameraDistance != 100%, right-stick nudge, free cam or photo
// mode), returns true and fills `out[0..2]` with the unmodified PS3 camera eye position so visibility zones / PVS and
// fog stay anchored to the authored camera path and never deactivate visible level assets (issue #100). Returns false
// when the camera was not moved (default PS3 behaviour).
bool visibility_eye(float out[3]);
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
