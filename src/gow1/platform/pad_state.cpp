// SuperMedo God of War Collection PC - decompiled GOW1 (P23): the two pads (0x6d074c): their state blocks
// (0x7c bytes each), reset by the pad unit's static initializer, and the per-frame read (0x1c10c0, from the
// clock update): libpad's data into button bytes and sticks, the rumble, the button history and the sticks'
// smoothed direction and strength.
#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "gowc/types.h"
#include "gow1/core/log.h"
#include "gow1/core/trig.h"
#include "sdk/ps3_api.h"
#include "gow1/platform/pad_state.h"

extern "C" gowc::be<gowc::u32> g_0052b738;   // the sticks' dead zone (0x28)

namespace gowc::media {

// Pads and pads() are in pad_state.h / src/engine/platform/pads.cpp (per-game layout)

// @gow1 001c0870
static void pads_init_and_destruction(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    for (PadState& p : pads().pad) pad_reset(&p);
}
// @gow1 001c08e8
void pads_static_init() { pads_init_and_destruction(1, 0xffff); }

// button b of either pad: held / not held / pressed this frame (held now, not before)
// @gow1 001c06ac
u32 pads_held(u32 b) { return (1u << b) & u32(pads().held_any); }
// @gow1 001c06c8
u32 pads_not_held(u32 b) { return (1u << b) & ~u32(pads().held_any); }
// @gow1 001c06e4
u32 pads_pressed(u32 b) { return u32(pads().held_any) & ~u32(pads().held_any_prev) & (1u << b); }

// @gow1 001c0708  released this frame (held before, not now)
u32 pads_released(u32 b) {
    const u32 held = pads().held_any;
    return ((u32(pads().held_any_prev) ^ held) & ~held) & (1u << b);
}
// the dead zone of the stick axes (indexes 0x10..0x13; 0 for the others)
// @gow1 001c0730
u32 pad_axis_dead_zone(u32 axis) { return axis - 0x10 <= 3 ? u32(g_0052b738) : 0u; }

// pad_code_entered (0x1c06a0), pad_track_history (0x1c0648), pad_read (0x1c0934), pads_read (0x1c0ce4),
// pad_stick_update (0x1c0ee4) and pads_update (0x1c10c0) moved to src/engine/platform/pads.cpp:
// GOW2 runs the same code over its own Pads layout.

}  // namespace gowc::media
