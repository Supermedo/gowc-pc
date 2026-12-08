// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2: the pads' per-frame read (from the clock update):
// libpad's data into button bytes and sticks, the rumble, the button history and the sticks' smoothed direction
// and strength. Moved from gow1/platform/pad_state.cpp: GOW2 runs the same code over its own
// Pads layout (pad_state.h) and with a different pi constant in the sticks.
#include <cmath>
#include <cstdio>

#include "gowc/types.h"
#include "gowc/game.h"
#include "gow1/core/log.h"
#include "gow1/core/trig.h"
#include "sdk/ps3_api.h"
#include "gow1/platform/pad_state.h"

extern "C" gowc::u8 g_006d074c[GOWC_PICK(0x100, 0x108)];   // Pads (GOW2 0x82253c)

namespace gowc::media {

Pads& pads() { return *reinterpret_cast<Pads*>(g_006d074c); }

// the sticks' angle constant: GOW1's is a little under pi, GOW2's is pi
static constexpr f32 kPi = GOWC_PICK(3.1415920257568359f, 3.1415927410125732f);

// @gow1 001c06a0 @gow2 002b5114  the code test of a pad (the remaster's: the code is not compared, the pad's +0x34 is
// returned)
u32 pad_code_entered(void* pad, u32 /*code*/) { return u32(static_cast<PadState*>(pad)->history_reset); }

// @gow1 001c0648 @gow2 002b50bc  the button history: a press of L3 (or a reset asked for) clears it; otherwise each frame's
// new presses go in below the old ones shifted up by three
static void pad_track_history(PadState* p) {
    const u32 pressed = (u32(p->held) & 0xffff) & (u32(p->held) ^ u32(p->held_prev));
    if ((pressed & 0x200) || u32(p->history_reset)) {
        p->history_reset = 0;
        p->history = 0;
        return;
    }
    if (pressed) p->history = pressed | (u32(p->history) << 3);
}

// @gow1 001c0934 @gow2 002b5304  one pad from libpad: status, rumble (when it has an actuator), buttons and sticks
static void pad_read(PadState* p) {
    p->status = 0;
    p->held_prev = u32(p->held);
    CellPadInfo2 info;
    s32 err = cellPadGetInfo2(&info);
    if (err != 0) {
        core::log_printf("ERROR: cellPadGetInfo () error %d\n", err);
        return;
    }
    u32 port = p->port;
    const u32 status = info.port_status[port];
    if (!(status & 1)) return;   // not connected
    const bool changed = (status >> 1) & 1;   // CELL_PAD_STATUS_ASSIGN_CHANGES
    if (changed) {
        core::log_printf("BP: New gamepad %d is connected: device type %d\n", port, u32(info.device_type[port]));
        port = p->port;
    }
    if (u32(info.device_capability[port]) & 0x10) {   // CELL_PAD_CAPABILITY_ACTUATOR
        if (changed) {
            std::puts("BP: Pad has rumble.");
            port = p->port;
        }
        const f32 scale = p->rumble_scale;
        s32 v = s32(scale * f32(p->rumble_large));
        u8 large = 0;
        if (v > 0) large = v > 0xfe ? 0xff : u8(v);
        v = s32(scale * f32(p->rumble_small));
        const u8 small = v > 0 ? 1 : 0;
        // the packed actuator word; its low half is whatever the register held (the low bits of the pad's
        // address), so the compare takes the address in too
        const u32 act = (u32(small) << 24) | (u32(large) << 16) | (addr_of(p) & 0xffff);
        if (u32(p->rumble_sent) != act) {
            CellPadActParam param{};
            param.motor[0] = small;
            param.motor[1] = large;
            if (cellPadSetActDirect(port, &param) == 1) p->rumble_sent = act;   // (libpad answers 0 on success)
            port = p->port;
        }
        p->rumble_large = 0;
        p->rumble_small = 0;
    }
    CellPadData data;
    err = cellPadGetData(port, &data);
    if (err != 0) {
        core::log_printf("ERROR: cellPadGetData (%d) error %d\n", u32(p->port), err);
        return;
    }
    if (s32(data.len) > 0) {
        const u32 d1 = u16(data.button[2]) & 0xff;   // select L3 R3 start up right down left
        const u32 d2 = u16(data.button[3]) & 0xff;   // L2 R2 L1 R1 triangle circle cross square
        p->held = (d1 << 8) | d2;
    }
    const u32 held = p->held;
    for (u32 i = 0; i < 16; ++i) p->buttons[i] = (held & (1u << i)) ? 0xff : 0;
    if (s32(data.len) > 0) {
        p->right_y = u8(u16(data.button[5]));
        p->right_x = u8(u16(data.button[4]));
        p->left_x = u8(u16(data.button[6]));
        p->left_y = u8(u16(data.button[7]));
    }
    p->status = 7;
}

// @gow1 001c0ce4 @gow2 002b56b4  both pads, then the held bits of either (GOW2: its own Pads layout; the
// argument the GOW2 code passes on to pad_read is not used there)
static void pads_read() {
    Pads& ps = pads();
    ps.held_any_prev = u32(ps.held_any);
    ps.held_any = 0;
    for (PadState& p : ps.pad) {
        pad_read(&p);
        pad_track_history(&p);
        ps.held_any = u32(p.held) | u32(ps.held_any);
    }
}

// @gow1 001c0ee4 @gow2 002b57b8  a stick from its two axis bytes (indexes from +0x10): halfway to the new position, then
// its angle and strength
static void pad_stick_update(PadStick* s, const PadState* p, u32 x_byte, u32 y_byte) {
    const u8* in = reinterpret_cast<const u8*>(p) + 0x10;
    const f32 fy = f32(in[y_byte]) / 255.0f;
    const f32 fx = f32(in[x_byte]) / 255.0f;
    const f32 raw_y = -((fy + fy) - 1.0f);
    const f32 raw_x = (fx + fx) - 1.0f;
    s->y = std::fmaf(f32(s->y) - raw_y, 0.5f, raw_y);
    s->x = std::fmaf(f32(s->x) - raw_x, 0.5f, raw_x);
    const f32 x = s->x, y = s->y;
    const f32 deg = (math::atan2_xy(x, y) / kPi) * 180.0f;   // TOC GOW1 0x500864 (0x40490fd8, a little under pi), GOW2 0x53fd40 (0x40490fdb, pi)
    f32 fold = std::fabs(deg);   // the angle from the nearest axis, 0..45
    if (fold > 90.0f) fold = 180.0f - fold;
    if (fold > 45.0f) fold = 90.0f - fold;
    const f32 len2 = std::fmaf(x, x, y * y);
    const f32 c = math::sin_cos((fold / 180.0f) * kPi, 1);
    const f32 strength = std::sqrt(len2) * ((c + 1.0f) * 0.5f);
    s->strength = strength;
    const f32 t = (strength - 0.33f) / 0.67f;
    if (t <= 0.0f) {
        s->strength = 0.0f;
    } else {
        s->strength = t < 1.0f ? t : 1.0f;
        s->angle = deg;
        const f32 rad = (deg / 180.0f) * kPi;
        s->sin = math::sin_cos(rad, 0);
        s->cos = math::sin_cos(rad, 1);
    }
    s->dx = f32(s->sin) * f32(s->strength);
    s->dy = f32(s->cos) * f32(s->strength);
}

// @gow1 001c10c0 @gow2 002b5994  the pads' frame: read both, then their sticks (GOW2's takes an argument
// (the clock passes 1) that only goes to pad_read, which does not read it)
void pads_update() {
    pads_read();
    for (PadState& p : pads().pad) {
        pad_stick_update(&p.sticks[0], &p, 0x10, 0x11);
        pad_stick_update(&p.sticks[1], &p, 0x12, 0x13);
    }
}

}  // namespace gowc::media
