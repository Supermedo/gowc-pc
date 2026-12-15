// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart, issue #60): other controllers, the ones
// Windows sees only through DirectInput (an 8BitDo pad in its D-input mode, a Switch Pro controller, generic USB
// pads). They are read with SDL2's game controller layer on their own thread (sdl_pad.cpp): SDL's built-in list of
// controller layouts, then a gamecontrollerdb.txt next to the exe (the community list of layouts, for a pad SDL
// does not know), then a common DirectInput layout. XInput pads and PlayStation controllers are left to their own
// readers (pad.cpp, ps_pad.h). The buttons come out as the XInput pad's, so the PC controls treat it as the
// controller; the motors are driven like the XInput pad's. GOWC_SDL_PAD=0 turns it off.
#pragma once
#include <cstdint>

#include "platform/input_bindings.h"

namespace gowc::platform::sdl_pad {

// the newest state of such a controller; false (and `out` untouched) when none is connected
bool read(bindings::RawPad& out);
// the motors: `large` the left (strong, low) one, `small` the right (light, high) one, 0..255
void rumble(uint8_t large, uint8_t small);

}  // namespace gowc::platform::sdl_pad
