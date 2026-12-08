// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2 (same code): a pad's state block reset (moved
// verbatim from gow1/platform/pad_state.cpp, so gow2 has it too).
#include "gowc/types.h"
#include "gow1/platform/pad_state.h"

namespace gowc::media {

// @gow1 001c0770 @gow2 002b5140 @gow1 001c0750 @gow2 002b5120
static void pad_stick_clear(PadStick* s) {
    s->x = 0.0f;
    s->cos = 0.0f;
    s->sin = 0.0f;
    s->strength = 0.0f;
    s->angle = 0.0f;
    s->y = 0.0f;
}

// @gow1 001c0578 @gow2 002b4fec
static void pad_clear_input(PadState* p) {
    p->history = 0;
    p->held = 0;
    p->held_prev = 0;
    for (u8& b : p->buttons) b = 0;
    p->left_x = p->left_y = p->right_x = p->right_y = 0;
    p->rumble_small = p->rumble_large = 0;
    p->right_y = 0x80;
    p->left_x = 0x80;
    p->left_y = 0x80;
    p->right_x = 0x80;
}

// @gow1 001c0790 @gow2 002b5160 @gow1 001c0800 @gow2 002b51d0
void pad_reset(PadState* p) {
    for (PadStick& s : p->sticks) pad_stick_clear(&s);
    pad_clear_input(p);
    p->rumble_scale = 1.0f;   // TOC 0x500840
}

}  // namespace gowc::media
