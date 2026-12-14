// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart, issue #22): PlayStation controllers read
// directly, without Steam or DS4Windows. A DualSense, DualSense Edge or DualShock 4 on USB or Bluetooth is found
// through Windows HID (rechecked every 1.5 s while none is there) and read on its own thread (ps_pad.cpp). Its
// buttons come out as the XInput pad's (cross A, circle B, square X, triangle Y, L1 / R1 the shoulders, L2 / R2 the
// triggers, Options Menu, Share / Create and a touchpad click View), so the PC controls (input_bindings.h) treat it
// as the controller. The motors (issue #25) are driven like the XInput pad's.
#pragma once
#include <cstdint>

#include "platform/input_bindings.h"

namespace gowc::platform::ps_pad {

// the newest state of the PlayStation controller; false (and `out` untouched) when none is connected
bool read(bindings::RawPad& out);
// the motors: `large` the left (strong, low) one, `small` the right (light, high) one, 0..255
void rumble(uint8_t large, uint8_t small);

}  // namespace gowc::platform::ps_pad
