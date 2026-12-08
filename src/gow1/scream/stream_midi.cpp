// SuperMedo God of War Collection PC - decompiled GOW1: snd_stream's .mid sequencer (see stream_midi.h).
#include "gow1/scream/stream_midi.h"

#include <cstring>

#include "gow1/scream/sfx.h"
#include "gow1/scream/sound_api.h"

namespace gowc::snd::stream {

MarkerFn g_marker_fns[8];   // @gow1 00924a70 @gow2 0094dff0

namespace {

// the time signature's denominator exponent (mod 10) to a note value
const be<u32> g_pow2[10] = {1, 2, 4, 8, 16, 32, 64, 128, 256, 512};   // @gow1 005346c0 @gow2 0056f970

// divwu / divdu: the PPU leaves an undefined result when dividing by 0 (no trap); 0 here
u32 div32(u32 a, u32 b) { return b != 0 ? a / b : 0; }
u64 div64(u64 a, u64 b) { return b != 0 ? a / b : 0; }

u32 load_be32(const u8* p) { return u32(p[0]) << 24 | u32(p[1]) << 16 | u32(p[2]) << 8 | u32(p[3]); }
u16 load_be16(const u8* p) { return u16(u16(p[0]) << 8 | p[1]); }

// tick units one update of period_us moves on: ticks_per_beat * period / tempo, << 12
u32 step_for(u32 ticks_per_beat, s32 period_us, u32 tempo) {
    return u32(div64(u64(u32(ticks_per_beat * u32(period_us))) << 12, u64(tempo)));
}

// an "X" marker of a note value: wanted while count * unit is shorter than a bar, else the whole bar
void quantize_note(Sequence* q, f32 unit, u32 mode) {
    const f32 bar = f32(u32(q->beats_per_bar)) / f32(u32(q->beat_unit));
    if (f32(u32(q->quantize_count)) * unit < bar) {
        q->quantize = mode;
    } else {
        q->quantize = 0x100;
        q->quantize_count = 1;
    }
}

}  // namespace

// @gow1 003f92c8 @gow2 00463598  a tempo or time signature event was read: new ticks per beat (time signature), new step,
// and the ticks not counted yet rescaled to it
void seq_retime(Sequence* q) {
    const u32 f = q->flags;
    if ((f & kSeqTimeSig) != 0) {
        const u32 division = load_be16(q->data.get() + 0xc);
        const u32 tpb = div32(division << 2, u32(q->beat_unit));
        q->ticks_per_beat = tpb;
        q->tick_unit = div32(tpb << 12, division);
    }
    const u32 old_step = q->step;
    const u32 units = old_step * u32(q->pending_ticks) + u32(q->frac);
    q->flags = f & ~u32(kSeqTempo | kSeqTimeSig);
    const u32 step = step_for(q->ticks_per_beat, q->period_us, q->tempo);
    q->step = step;
    const u32 scaled = div32(step * units, old_step);
    const u32 ticks = div32(scaled, step);
    q->pending_ticks = ticks;
    q->frac = scaled - ticks * step;
}

// @gow1 003f9360 @gow2 00463630  counts the pending ticks into tick / sub-beat / beat / bar (flags say which started)
void seq_count_ticks(Sequence* q) {
    q->flags = u32(q->flags) & ~0x187u;
    while (u32(q->pending_ticks) != 0) {
        const u32 tpb = q->ticks_per_beat;
        const u32 unit = q->beat_unit;
        const u32 old = q->flags;
        q->pending_ticks = u32(q->pending_ticks) - 1;
        const u32 tick = u32(q->tick_in_bar) + 1;
        q->flags = old | kSeqTick;
        q->tick_in_bar = tick;
        const u32 sub = (unit * tpb) >> 5;
        if (tick != div32(tick, sub) * sub) continue;
        q->flags = old | kSeqTick | kSeqSubBeat;
        q->sub_in_bar = u32(q->sub_in_bar) + 1;
        if (tick - div32(tick, tpb) * tpb != 0) continue;
        q->flags = old | kSeqTick | kSeqSubBeat | kSeqBeat;
        const u32 beat = u32(q->beat_in_bar) + 1;
        q->beat_in_bar = beat;
        if (beat != u32(q->beats_per_bar)) continue;
        q->beat_in_bar = 0;
        q->flags = old | kSeqTick | kSeqSubBeat | kSeqBeat | kSeqBar;
        q->bar = u32(q->bar) + 1;
        q->tick_in_bar = 0;
        q->sub_in_bar = 0;
    }
}

// @gow1 003f9438 @gow2 00463708  the decimal number in the n characters at s (a leading '-' negates); 0 for n <= 0 or when
// a character is not a digit
s32 parse_int(const char* s, s32 n) {
    if (n <= 0) return 0;
    s32 v = 0;
    s32 sign = 1;
    for (s32 i = 0; i < n; ++i) {
        if (i == 0 && u8(s[0]) == '-') {
            sign = -sign;
            continue;
        }
        const u8 c = u8(s[i]);
        v = v * 10 + s8(c) - 0x30;
        if (u8(c - 0x30) > 9) return 0;
    }
    return v * sign;
}

// @gow1 003f94e8 @gow2 004637b8  reads the variable-length delta time at the cursor into delta
void seq_read_delta(Sequence* q) {
    const u8* d = q->data.get();
    u32 pos = q->cursor;
    u64 v = d[pos] & 0x7f;
    q->delta = v;
    while (s8(d[pos]) < 0) {
        ++pos;
        v <<= 7;
        q->delta = v;
        q->cursor = pos;
        v |= d[pos] & 0x7f;
        q->delta = v;
    }
    q->cursor = pos + 1;
}

// @gow1 003f9558 @gow2 00463828  runs a marker text:
//   "R<L|G><n>[<n>]<op><value>": sound register n (L, 0..3) or global register n (G, 1..64); op is '=', '+'
//     or '-'; value is a number or another register ("L<n>" / "G<n>"); results are stored as s8
//   "X<kind><count>": quantize request ('0' off, '-1', 'M' bar, 'Q' / 'E' / 'S' / 'T' quarter / eighth /
//     sixteenth / thirty-second notes, falling back to the bar when count of them is not shorter than one)
//   "F<name>(a,b,c,d)": calls the registered marker function name with the stream's handle and up to four
//     integer arguments (spaces before a number are skipped; missing ones are 0)
void seq_marker(Sequence* q, const char* text, s32 len) {
    const char c0 = text[0];
    if (c0 == 'R') {
        s32 skip = 3;
        s32 digits = 1;
        if (u8(text[3] - 0x30) <= 9) {
            skip = 4;
            digits = 2;
        }
        const s32 reg = parse_int(text + 2, digits);
        if (text[1] == 'L') {
            if (reg > 3) return;
        } else if (text[1] == 'G') {
            if (u32(reg - 1) > 0x3f) return;
        }
        const char* op = text + skip;
        const u8 src = u8(op[1]);
        s32 value;
        if (u8(src - 0x30) <= 9 || src == '-') {
            value = parse_int(op + 1, len - skip - 1);
        } else {
            const s32 n = parse_int(op + 2, len - skip - 1);
            if (op[1] == 'L') {
                value = get_sound_reg(u32(q->handle), n);
            } else if (op[1] == 'G') {
                value = get_global_reg(n);
            } else {
                return;
            }
        }
        if (text[1] == 'L') {
            if (u8(op[0]) == '=') {
                set_sound_reg(u32(q->handle), reg, s8(value));
            } else {
                const s32 cur = get_sound_reg(u32(q->handle), reg);
                if (op[0] == '+') {
                    set_sound_reg(u32(q->handle), reg, s8(cur + value));
                } else if (op[0] == '-') {
                    set_sound_reg(u32(q->handle), reg, s8(cur - value));
                }
            }
        } else if (text[1] == 'G') {
            if (u8(op[0]) == '=') {
                set_global_reg(reg, s8(value));
            } else {
                const s32 cur = get_global_reg(reg);
                if (op[0] == '+') {
                    set_global_reg(reg, s8(cur + value));
                } else if (op[0] == '-') {
                    set_global_reg(reg, s8(cur - value));
                }
            }
        }
        return;
    }
    if (c0 == 'X') {
        q->flags = u32(q->flags) | kSeqQuantize;
        if (len == 4) {
            q->quantize_count = s8(text[2]) * 10 + s8(text[3]) - 0x210;
        } else {
            q->quantize_count = s8(text[2]) - 0x30;
        }
        switch (text[1]) {
        case '0':
            q->quantize = 0;
            q->quantize_count = 1;
            break;
        case '-':
            if (u8(text[2]) == '1') q->quantize = 0x400;
            break;
        case 'M': q->quantize = 0x100; break;
        case 'Q': quantize_note(q, 0.25f, 0x40); break;
        case 'E': quantize_note(q, 0.125f, 0x20); break;
        case 'S': quantize_note(q, 0.0625f, 0x10); break;
        case 'T': quantize_note(q, 0.03125f, 8); break;
        default: break;
        }
        return;
    }
    if (c0 != 'F') return;

    // the frame the PS3 keeps on its stack: four argument words, then the name
    struct {
        s32 args[4];
        char name[0x100];   // 0x40 on the PS3 stack (longer names overran it)
    } f;
    f.name[0] = 0;
    s32 at = 1;          // index of '(' (or len)
    s32 name_len = 0;
    if (len > 1 && text[1] != '(') {
        name_len = len - 1;
        for (s32 i = 1; i < len; ++i) {
            if (text[i] == '(') {
                name_len = i - 1;
                break;
            }
            f.name[i - 1] = text[i];
            at = i + 1;
        }
    }
    f.name[name_len] = 0;
    s32 slot = 0;
    for (;;) {
        if (std::strcmp(f.name, g_marker_fns[slot].name) == 0 && u32(g_marker_fns[slot].used) != 0) break;
        if (++slot > 7) return;
    }
    std::memset(f.args, 0, sizeof(f.args));
    if (text[at] == '(') {
        s32 i = at + 1;
        if (i < len && text[i] != ')') {
            s32 arg = 0;
            for (;;) {
                s32 start = i;
                char c = text[i];
                if (c != ',' && c != ')' && i < len) {
                    for (;;) {
                        if (c == ' ') start = i + 1;
                        ++i;
                        c = text[i];
                        if (c == ',' || c == ')' || i >= len) break;
                    }
                }
                if (i > start) {
                    const s32 v = parse_int(text + start, i - start);
                    if (arg < 4) f.args[arg] = v;   // further words landed in the (spent) name buffer
                }
                const s32 next = i + (u8(text[i]) == ',' ? 1 : 0);
                if (len <= next) break;
                i = next;
                ++arg;
                if (text[i] == ')') break;
            }
        }
    }
    g_marker_fns[slot].fn(u32(q->handle), f.args[0], f.args[1], f.args[2], f.args[3]);
}

// @gow1 003f9d68 @gow2 00464038  one event at the cursor: meta events end of track (0x2f), marker (6), tempo (0x51) and
// time signature (0x58) are read, other meta events and channel messages skipped (no running status; sysex
// 0xf0 leaves the cursor where it is)
void seq_event(Sequence* q) {
    const u8* d = q->data.get();
    const u32 pos = q->cursor;
    const u8 st = d[pos];
    if (st == 0xf0) return;
    if (st == 0xff) {
        q->cursor = pos + 1;
        const u8 type = d[pos + 1];
        if (type == 0x2f) {
            // NB: the cursor ends on the length byte, not after it
            q->cursor = pos + 2;
            q->flags = u32(q->flags) | kSeqEnded;
            q->cursor = pos + 2 + d[pos + 2];
            return;
        }
        if (type == 6) {
            q->cursor = pos + 2;
            const u32 n = d[pos + 2];
            q->cursor = pos + 3;
            char text[0x100];   // 0x48 bytes on the PS3 stack
            std::memcpy(text, d + pos + 3, n);
            q->cursor = n + u32(q->cursor);
            text[n] = 0;
            seq_marker(q, text, s32(n));
            return;
        }
        if (type == 0x58) {
            q->cursor = pos + 3;
            q->beats_per_bar = d[pos + 3];
            q->cursor = pos + 4;
            const u8 e = d[pos + 4];
            q->flags = u32(q->flags) | kSeqTimeSig;
            q->beat_unit = u32(g_pow2[e % 10]);
            q->cursor = pos + 7;
            return;
        }
        if (type == 0x51) {
            q->cursor = pos + 6;
            q->flags = u32(q->flags) | kSeqTempo;
            q->tempo = u32(d[pos + 3]) << 16 | u32(d[pos + 4]) << 8 | d[pos + 5];
            return;
        }
        q->cursor = pos + 2;
        q->cursor = d[pos + 2] + pos + 3;
        return;
    }
    switch (st & 0xf0) {
    case 0x80: case 0x90: case 0xa0: case 0xb0: case 0xe0:
        q->cursor = pos + 3;
        break;
    case 0xc0: case 0xd0:
        q->cursor = pos + 2;
        break;
    case 0xf0:
        if ((st & 8) == 0 && (st & 0xf) >= 2 && (st & 0xf) <= 3) {
            q->cursor = pos + 3;
        } else {
            q->cursor = pos + 1;
        }
        break;
    default: break;
    }
}

// @gow1 003fa078 @gow2 00464348  runs every event whose delta time has passed (events with a zero delta right away), then
// retimes after tempo / time signature events and starts a looping sequence again at its end
void seq_run(Sequence* q) {
    if (u64(q->delta) > u64(q->now)) return;
    do {
        q->now = u64(q->now) - u64(q->delta);
        for (;;) {
            seq_event(q);
            if (q->data.get()[u32(q->cursor)] != 0) break;
            q->cursor = u32(q->cursor) + 1;
        }
        u32 f = q->flags;
        if ((f & (kSeqTempo | kSeqTimeSig)) != 0) {
            seq_retime(q);
            f = q->flags;
        }
        if ((f & kSeqEnded) != 0 && (f & kSeqLoop) != 0) {
            q->cursor = 0x16;
            q->bar = 0;
            q->flags = f & ~u32(kSeqEnded);
        }
        seq_read_delta(q);
    } while (u64(q->now) >= u64(q->delta));
}

// @gow1 003fa178 @gow2 00464448  one update of period_us (service_update): whole ticks into the counters and the clock,
// then the events that are due; nothing once the track ended
void seq_update(Sequence* q, s32 period_us) {
    if ((u32(q->flags) & kSeqEnded) != 0) return;
    if (s32(q->period_us) != period_us) {
        q->period_us = period_us;
        q->step = step_for(q->ticks_per_beat, period_us, q->tempo);
    }
    const u32 units = u32(q->frac) + u32(q->step);
    const u32 unit = q->tick_unit;
    q->frac = units;
    if (units < unit) return;
    const u32 ticks = div32(units, unit);
    q->pending_ticks = u32(q->pending_ticks) + ticks;
    q->now = u64(q->now) + u64(ticks);
    q->frac = units - ticks * unit;
    seq_count_ticks(q);
    seq_run(q);
}

// @gow1 003fa240 @gow2 00464510  starts the sequence of a loaded .mid (format 0..2, metrical division, first chunk after
// MThd an MTrk): 120 bpm 4/4 until the file says otherwise, then the events at time 0. loop: start again at
// the end of the track. 1, or 0 if the file is not one
s32 seq_start(u32 handle, Sequence* q, s32 period_us, s32 loop) {
    u8* d = q->data.get();
    const u16 division = load_be16(d + 0xc);
    d[0xc] = u8(division >> 8);   // the PS3 stores it back (its byte-order macro is a no-op there)
    d[0xd] = u8(division);
    if (load_be32(d) != 0x4d546864) return 0;   // "MThd"
    if (s32(load_be32(d + 4)) != 6) return 0;
    if (load_be16(d + 8) > 2) return 0;
    if (s16(division) < 0) return 0;            // SMPTE time is not supported
    if (s32(load_be32(d + 0xe)) != 0x4d54726b) return 0;   // "MTrk"
    q->delta = 0;
    q->cursor = 0x16;
    q->now = 0;
    q->handle = handle;
    q->track_len = load_be32(d + 0x12);
    q->tempo = 500000;
    q->beat_unit = 4;
    q->tick_unit = div32(u32(division) << 12, division);
    q->period_us = period_us;
    q->bar = 0;
    q->flags = u8(loop) != 0 ? u32(kSeqLoop) : 0u;
    q->beats_per_bar = 4;
    q->ticks_per_beat = division;
    q->pending_ticks = 0;
    q->frac = 0;
    q->tick_in_bar = 0;
    q->sub_in_bar = 0;
    q->beat_in_bar = 0;
    q->step = u32((u64(division) * u64(u32(period_us)) << 12) / 500000u);
    seq_read_delta(q);
    seq_run(q);
    return 1;
}

// @gow1 003fa3d0 @gow2 004646a0  frees the marker function slot of that name (used or not); the slot, or -1
s32 unregister_marker_fn(const char* name) {
    for (s32 slot = 0; slot < 8; ++slot) {
        if (std::strcmp(name, g_marker_fns[slot].name) == 0) {
            MarkerFn& m = g_marker_fns[slot];
            m.used = 0;
            m.name[0] = 0;
            m.fn.addr = 0;
            return slot;
        }
    }
    return -1;
}

// @gow1 003fa4b0 @gow2 00464780  registers a marker function in the first free slot: the slot, -1 when all 8 are used, -2
// when the name is longer than 32 characters
s32 register_marker_fn(const char* name, u32 fn) {
    s32 slot = 0;
    while (u32(g_marker_fns[slot].used) != 0) {
        if (++slot > 7) return -1;
    }
    const std::size_t n = std::strlen(name);
    if (n > 0x20) return -2;
    MarkerFn& m = g_marker_fns[slot];
    m.fn.addr = fn;
    std::memcpy(m.name, name, n);
    reinterpret_cast<u8*>(&m)[4 + n] = 0;   // strcpy: for 32 characters on fn's first byte
    m.used = 1;
    return slot;
}

}  // namespace gowc::snd::stream
