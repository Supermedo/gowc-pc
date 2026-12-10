// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the controls screen. Opened in game with
// F1 (bindable: ControlsKey in settings.ini) and from the launcher's CONTROLS entry; drawn on the PC overlay
// (pc_overlay.h) in the games' stone-and-gold look. Every PS3 input can be bound to two keys and one controller
// input; the button icon set can be picked; reset to defaults. Changes apply at once and are saved.
// The screen's own navigation is fixed (arrows / Enter / Esc, d-pad / A / B) so no binding can lock it.
#pragma once
#include "platform/input_bindings.h"
#include "platform/pc_ui.h"

namespace gowc::platform::pc_menu {

// called by every read of pad port 0 (src/sdk/pad.cpp) with the raw XInput pad (null: none) and whether the
// keyboard may be read: opens / closes the screen with the controls key and runs it. true: the screen is open
// (or its keys are still held after closing), the game must see an idle pad
bool poll(const bindings::RawPad* pad, bool focused);

void open();            // (the launcher's CONTROLS entry)
bool is_open();
// (the RSX thread) a hash of everything draw() paints: a flip that already has that picture in its texture can
// skip composing and uploading the screen again. 0 while closed.
uint32_t picture();

// (the overlay, RSX thread) draw the screen when open
void draw(ui::Canvas& c);

}  // namespace gowc::platform::pc_menu
