// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the PC's own screens, drawn on the PC overlay
// (pc_overlay.h) in the games' stone-and-gold look, in two modes:
//   - PC Settings: display mode, window size, resolution, the upscaler (DLSS / FSR) and sharpness, anti-aliasing,
//     texture filtering, VSync, frame rate and its limit, the field of view and camera distance, vibration,
//     background audio. Opened with F1 (bindable: ControlsKey in settings.ini), Select + Start together on a
//     controller, the Options lists' "PC Settings" row and the launcher's SETTINGS item.
//   - Bindings: every PS3 input bound to two keys and one controller input, the button icon set, the PC Settings key.
//     Opened from the games' Controls page (the controller diagram: Select, or at once for keyboard players) and the
//     launcher's CONTROLS entry.
//   - Trophies (PC feature): the game's own trophies and which are unlocked (platform/trophies.h); PC Settings'
//     Trophies row opens it once the game has read its trophy set.
// Each has its reset to defaults. Changes apply at once and are saved.
// The screen's own navigation is fixed (arrows / Enter / Esc, d-pad / A / B) so no binding can lock it.
#pragma once
#include "platform/input_bindings.h"
#include "platform/pc_ui.h"

namespace gowc::platform::pc_menu {

// called by every read of pad port 0 (src/sdk/pad.cpp) with the raw XInput pad (null: none) and whether the
// keyboard may be read: opens / closes the screen with the controls key and runs it. true: the screen is open
// (or its keys are still held after closing), the game must see an idle pad
bool poll(const bindings::RawPad* pad, bool focused);

// (PC feature) kTrophies: the game's trophies (platform/trophies.h), PC Settings' Trophies row
enum Mode { kSettings, kBindings, kTrophies };
void open(Mode mode);
bool is_open();

// (the overlay, RSX thread) draw the screen when open
void draw(ui::Canvas& c);

// (PC feature) rows the program adds to PC Settings: the launcher's Add to Steam (above Reset to defaults) and the
// games' Exit to launcher / Exit to desktop (platform/game_exit.h; `last`: after Close). Each has its name, the text
// after it (null: none; read on the overlay's thread every frame: a string that stays) and what Enter does (the pad's
// thread). With `ask`, the first Enter only shows `ask` in place of the name (as Reset to defaults does), and
// `ask_note` in place of the text after it, and a second Enter on the row runs it; moving off the row or Esc takes the
// question back. Added before the screen is first
// opened; at most four.
struct ExtraRow {
    const char* name = nullptr;
    const char* (*value)() = nullptr;
    void (*press)() = nullptr;
    const char* ask = nullptr;
    const char* ask_note = nullptr;
    bool last = false;
};
void add_extra_row(const ExtraRow& row);

// (issue #85) the render resolution as the Resolution row's step (0 720p, 1 1080p, 2 1440p, 3 4K; the nearest), and
// set the way that row sets it (the window goes to the size too). The games' Options lists use these.
int resolution_step();
void set_resolution_step(int step);

}  // namespace gowc::platform::pc_menu
