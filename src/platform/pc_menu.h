// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the PC's own screens, drawn on the PC overlay
// (pc_overlay.h) in the games' stone-and-gold look, in two modes:
//   - PC Settings: display mode, window size, resolution, the upscaler (DLSS / FSR) and sharpness, anti-aliasing,
//     texture filtering, VSync, frame rate and its limit, the field of view and camera distance, vibration,
//     background audio. Opened with F1 (bindable: ControlsKey in settings.ini), the Options lists' "PC Settings" row
//     and the launcher's SETTINGS item.
//   - Bindings: every PS3 input bound to two keys and one controller input, the button icon set, the PC Settings key.
//     Opened from the games' Controls page (the controller diagram: Select, or at once for keyboard players) and the
//     launcher's CONTROLS entry.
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

enum Mode { kSettings, kBindings };
void open(Mode mode);
bool is_open();

// (the overlay, RSX thread) draw the screen when open
void draw(ui::Canvas& c);

// (PC feature) a row only the launcher adds to PC Settings (gamesel: Add to Steam), above Reset to defaults: its name,
// the text after it (read on the overlay's thread every frame: a string that stays) and what Enter does (the pad's
// thread). Set before the screen is first opened.
struct ExtraRow {
    const char* name = nullptr;
    const char* (*value)() = nullptr;
    void (*press)() = nullptr;
};
void set_extra_row(const ExtraRow& row);

}  // namespace gowc::platform::pc_menu
