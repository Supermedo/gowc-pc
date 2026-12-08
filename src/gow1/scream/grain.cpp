// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM grain interpreter (0x3e2468..0x3e4e20).
//
// Script registers: a register number r >= 0 is local register r of the sound (SoundHandler::regs, no range
// check), r < 0 is global register -r (g_global_regs[-r - 1]). Debug prints show global registers as -r.
// Grain handlers return extra ticks for the next grain's delay, or a negative value to stop the sound.
#include "gow1/scream/grain.h"
#include "gow1/scream/handler.h"
#include "gow1/scream/play.h"
#include "gow1/scream/sfx.h"
#include "gow1/scream/sound_api.h"
#include "gow1/scream/volume.h"

#include <cstring>

#include "gow1/scream/scream.h"

// other parts of the SCREAM core (relinked by the coordinator)
                                                               // sound index by name, -1 if none
                                                                                       // sound; 0 when none left

namespace gowc::snd {

namespace {

// grain data of Ducker
struct DuckerData {
    be<s16> ducker;           // 0x00 first argument of 0x3d24a0
    be<s16> _02;              // 0x02
    be<u32> _04;              // 0x04
    be<u32> _08;              // 0x08
    be<u32> _0c;              // 0x0c
    be<u32> _10;              // 0x10
};
GOWC_SIZE(DuckerData, 0x14);

// what 0x3d24a0 takes (built on the stack)
struct DuckerParams {
    be<s32> _00;              // 0x00 DuckerData::_02, sign-extended
    be<u32> _04;              // 0x04 DuckerData::_04..0x10 as they are
    be<u32> _08;              // 0x08
    be<u32> _0c;              // 0x0c
    be<u32> _10;              // 0x10
    be<s32> _14;              // 0x14 always 0x10000
};
GOWC_SIZE(DuckerParams, 0x18);

// grain data of Stop Child Sound
struct ChildSoundData {
    u8 _unk_00[0xc];          // 0x00
    be<s32> index;            // 0x0c sound index in the sound's own block, or < 0: look it up by name
    char name[16];            // 0x10 not always 0-terminated
};

// grain data of Goto Random Marker Ex and Random Play Ex: a random pick that does not repeat recent picks
struct RandomPickData {
    s8 arg0;                  // 0x00 Goto Random Marker Ex: lowest marker; Random Play Ex: number of blocks
    s8 arg1;                  // 0x01 Goto Random Marker Ex: highest marker; Random Play Ex: grains per block
    s8 mode;                  // 0x02 0 = any value, 1 = none of the last history_len picks
    s8 history_len;           // 0x03 (used as at most 16, and at most the number of values - 1)
    s8 pos;                   // 0x04 next slot of history (0..15)
    s8 history[16];           // 0x05 ring of the last picks (-1 = empty slot)
    s8 state;                 // 0x15 0 = history not full yet, 1 = full, 2 = repeat the cycle of the history
};
GOWC_SIZE(RandomPickData, 0x16);

// grain data of Delay
struct DelayData {
    u8 kind;                  // 0x00 1 = none; bit 1: random (below range, or bit 2: below a register); 4 = a register
    s8 reg;                   // 0x01 script register number
    be<u16> range;            // 0x02
};
GOWC_SIZE(DelayData, 4);

// The volumes of the tracks of a multi-track stream, as 0x3e7cb8 takes them (the Ex grain's data is one)
struct StreamTrackVolumes {
    be<u16> _00;              // 0x00
    be<u16> mask;             // 0x02 bit i: vol[i] is given
    be<f32> vol[16];          // 0x04 0.0 .. 1.0
    be<s32> _44[16];          // 0x44
};
GOWC_SIZE(StreamTrackVolumes, 0x84);

// grain data of Stream MultiTrack Volumes
struct StreamLevelsData {
    u8 _unk_00[4];            // 0x00
    s8 level[16];             // 0x04 per track: 0..127; -1..-4 local register 0..3; -5 silent; <= -6 global
                              //      register -5 - level
};
GOWC_SIZE(StreamLevelsData, 0x14);

}  // namespace

// divw/divwu do not trap on a zero divisor: the quotient is undefined (0 on the Cell, as RPCS3 models it), so
// the remainder the code computes as a - a / b * b comes out as a. Spelled out because the host would fault.
static s32 rem_s32(s32 a, s32 b) { return b == 0 ? a : a % b; }
static u32 rem_u32(u32 a, u32 b) { return b == 0 ? a : a % b; }

// a script register by number (see the top of the file), no range checks
static s8& script_reg(SoundHandler* h, s8 r) { return r > -1 ? h->regs[r] : g_global_regs[~r]; }

// The goto grains rerun grains in the same tick. The ninth goto in one tick (cause 0x84) instead runs the
// grain again next tick: back one grain, one tick of delay.
static bool goto_limit_reached(SoundHandler* h) {
    if (++g_8126a0 <= 8) return false;
    report_error(0x84, 8, 0, 0, 0);
    h->next_grain = s16(h->next_grain - 1);
    return true;
}

// Finds the first Marker grain with this number; the next grain to run is the marker.
static bool goto_marker(SoundHandler* h, SFX* sfx, s32 marker) {
    for (s32 i = 0; i < u8(sfx->num_grains); i++) {
        const Grain& m = sfx->grains.get()[i];
        if (m.type == kGrainMarker && s8(m.arg[0]) == marker) {
            h->next_grain = s16(i - 1);
            return true;
        }
    }
    return false;
}

// Runs one of `count` blocks of `size` grains that follow the grain: jumps to block `choice`; do_grain skips
// the blocks after it when it is done.
static void start_cycle_block(SoundHandler* h, s32 choice, s8 count, s8 size) {
    h->next_grain = s16(h->next_grain + choice * size);
    h->cycle_left = s16(size + 1);
    h->cycle_active = 1;
    h->cycle_skip = s16((count - choice - 1) * size);
}

// A random-play grain while a block of a cycle runs (cause 0xa: bank, sound index, grain number from 1).
static void report_cycle_busy(SoundHandler* h, SFX* sfx) {
    SFXBlock* block = h->block;
    u32 bank_id = block->bank_id;
    u32 sound = find_sound_index(block, sfx);
    report_error(0xa, bank_id, sound, u32(s16(h->next_grain) + 1), 0);
}

// The pick of Goto Random Marker Ex / Random Play Ex: base + 0 .. range - 1. Mode 1 rerolls picks that are in
// the history window; once the history holds all values but one, the next pick is that one and from then on
// the cycle of the history repeats (state 2).
static s32 random_pick(RandomPickData* d, s32 base, s8 range) {
    s8* ring = d->history;
    s8 hist = d->history_len;
    if (hist > 15) hist = 16;
    if (range - 1 < hist) hist = s8(range - 1);
    if (d->state == 0) d->state = u8(ring[hist - 1]) != 0xff ? 1 : 0;

    if (d->mode == 0) return base + rem_s32(rand16(), range);
    if (d->mode != 1) {
        report_error(0xc, u32(s32(d->mode)), 0, 0, 0);
        return 0;   // and the grain goes on with 0
    }
    if (d->state == 1 && range - 1 == hist) {
        // the one value missing from the history: the sum of all values minus the history's
        s32 values = 0, picked = 0;
        for (s32 k = 0; k < hist; k++) {
            values += base + k;
            picked += ring[k];
        }
        d->state = 2;
        return s8(base + range - 1 + values - picked);
    }
    if (d->state == 2) return ring[(d->pos - hist + 15) % 16];

    // reroll while the pick is among the last `hist` picks (window start .. pos - 1 of the ring)
    s8 start = s8((d->pos - hist + 16) % 16);
    for (;;) {
        s32 pick = base + rem_s32(rand16(), range);
        s8 pos = d->pos;
        s32 end = start > pos ? pos + 16 : pos + 1;
        bool repeated = false;
        for (s8 j = start; j < end; j++) {
            if (ring[s8(j % 16)] == pick) {
                repeated = true;
                j = s8(end);   // the loop is left this way (the counter is a byte)
            }
        }
        if (!repeated) return pick;
    }
}

// records a pick in the history ring
static void remember_pick(RandomPickData* d, s32 pick) {
    s8 pos = d->pos;
    d->history[pos] = s8(pick);
    d->pos = s8((pos + 1) % 16);
}

// @gow1 003e2468 @gow2 0044c738
void grain_debug_name(SoundHandler* h, const char* name) {
    if (g_grain_debug != 0) print("handle %x, grain %i: %s\n", u32(h->handle), s32(s16(h->next_grain)), name);
}

// @gow1 003e24b8 @gow2 0044c788
s32 grain_reverb(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "Reverb");
    return 0;
}

// @gow1 003e24e0 @gow2 0044c7b0
s32 grain_on_stop_marker(SoundHandler* h, SFX* sfx, Grain*) {
    // ends the script: the next grain would be past the last one
    grain_debug_name(h, "On Stop Marker");
    h->next_grain = s16(u8(sfx->num_grains) - 1);
    return 0;
}

// @gow1 003e2530 @gow2 0044c800
s32 grain_wait_for_voices(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "Wait For Voices");
    if (has_voices(h) || (h->flags & 0x10) != 0) {
        h->next_grain = s16(h->next_grain - 1);   // this grain again next tick
        return 1;
    }
    return 0;
}

// @gow1 003e25a8 @gow2 0044c878
s32 grain_marker(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "Marker");
    return 0;
}

// @gow1 003e25d0 @gow2 0044c8a0
s32 grain_test_register(SoundHandler* h, SFX*, Grain* g) {
    // skips the next grain unless the test holds (0: reg < value, 1: ==, 2: >, 3: !=; others never skip)
    grain_debug_name(h, "Test Register");
    s8 v = script_reg(h, s8(g->arg[0]));
    s8 op = s8(g->arg[1]);
    s8 c = s8(g->arg[2]);
    switch (op) {
    case 0:
        if (c <= v) h->next_grain = s16(h->next_grain + 1);
        break;
    case 1:
        if (c != v) h->next_grain = s16(h->next_grain + 1);
        break;
    case 2:
        if (c >= v) h->next_grain = s16(h->next_grain + 1);
        break;
    case 3:
        if (c == v) h->next_grain = s16(h->next_grain + 1);
        break;
    default:
        break;
    }
    return 0;
}

// @gow1 003e2708 @gow2 0044c9d8
s32 grain_stop_sound(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "Stop Sound");
    return -1;
}

// @gow1 003e2730 @gow2 0044ca00
s32 grain_loop_start(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "Loop Start");
    return 0;
}

// @gow1 003e2758 @gow2 0044ca28
s32 grain_control_null(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "Null");
    return 0;
}

// @gow1 003e2780 @gow2 0044ca50
s32 grain_xref_num(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "XREF Num");
    return 0;
}

// @gow1 003e27a8 @gow2 0044ca78
s32 grain_xref_id(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "XREF ID");
    return 0;
}

// @gow1 003e27d0 @gow2 0044caa0
s32 grain_null(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "NULL");
    return 0;
}

// Runs the grain at next_grain and sets up the next one. Returns 1 when the sound should end (a grain stopped
// it, or the script ran out and nothing plays any more).
// @gow1 003e27f8 @gow2 0044cac8
s32 do_grain(SoundHandler* h) {
    SFX* sfx = ptr<SFX>(h->data);
    if (!sfx) {
        print("SCREAM: in DoGrain but handler's SH.Sound member is NULL!\n");
        for (;;) {
            // the PS3 spins here forever (the volatile read keeps the loop well-defined)
            static volatile int s_spin;
            (void)s_spin;
        }
    }
    Grain* g = sfx->grains.get() + s16(h->next_grain);
    u8 type = g->type;
    if (type > 0x32) {
        report_error(0x5f, type, 0, 0, 0);
        return 1;
    }
    s32 extra = g_grain_handlers[type](h, sfx, g);
    if (extra <= -1) return 1;

    if (h->cycle_active) {
        h->cycle_left = s16(h->cycle_left - 1);
        if (h->cycle_left == 0) {
            // the chosen block of the cycle is done: skip the blocks after it
            h->cycle_active = 0;
            h->next_grain = s16(h->next_grain + h->cycle_skip);
        }
    }
    s16 next = s16(h->next_grain + 1);
    h->next_grain = next;
    if (next > u8(sfx->num_grains) - 1) {
        s32 done = (!has_voices(h) && !h->first_child) ? 1 : 0;
        h->next_grain = -1;
        return done;
    }
    h->countdown = s16(sfx->grains.get()[next].delay + extra);
    return 0;
}

// One tick of a sound's script: runs the grains that are due. Returns nonzero when the sound should end.
// @gow1 003e29b0 @gow2 0044cc80
s32 sound_run_grains(SoundHandler* h) {
    s32 steps = g_8126a8;
    if (h->next_grain == -1) {
        // the script is done: the sound ends once it has no voices and no child sounds
        if (h->first_child) return 0;
        return has_voices(h) ? 0 : 1;
    }
    h->flags = u8(h->flags & 0xaf);   // 0x10 and 0x40 (Loop End ran) are per tick
    h->countdown = s16(h->countdown - 1);
    g_8126a0 = 0;
    for (;;) {
        if (h->next_grain == -1) return 0;
        s32 mode = g_8126a4;
        if (mode == 0) {
            if (h->countdown > 0) return 0;
        } else if (mode == 1) {
            if (steps <= 0) return 0;
        } else {
            return 0;
        }
        s32 r = do_grain(h);
        if (g_8126a4 != 0) steps--;
        if (r != 0) return r;
    }
}

// @gow1 003e2af0 @gow2 0044cdc0
s32 grain_invalid(SoundHandler*, SFX*, Grain* g) {
    report_error(0x5f, g->type, 0, 0, 0);
    return -1;
}

// Runs the blocks of grains after it in turn, one per pass: arg[0] blocks of arg[1] grains; arg[2] is the
// block to run next (kept in the bank data).
// @gow1 003e2b30 @gow2 0044ce00
s32 grain_play_cycle(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Play Cycle");
    if (h->cycle_active) {
        report_error(0xd, 0, 0, 0, 0);
        return -1;
    }
    s8 block = s8(g->arg[2]);
    g->arg[2] = u8(g->arg[2] + 1);
    if (s8(g->arg[0]) == s8(g->arg[2])) g->arg[2] = 0;
    start_cycle_block(h, block, s8(g->arg[0]), s8(g->arg[1]));
    return 0;
}

// leaves the loop: continues after the next Loop End
// @gow1 003e2c28 @gow2 0044cef8
s32 grain_loop_continue(SoundHandler* h, SFX* sfx, Grain*) {
    grain_debug_name(h, "Loop Continue");
    s32 count = u8(sfx->num_grains);
    for (s32 i = s16(h->next_grain) + 1; i < count; i++) {
        if (sfx->grains.get()[i].type == kGrainLoopEnd) {
            h->next_grain = s16(i);
            return 0;
        }
    }
    report_error(9, 0, 0, 0, 0);
    return -1;
}

// back to the last Loop Start; the second time in one tick it waits a tick first
// @gow1 003e2d28 @gow2 0044cff8
s32 grain_loop_end(SoundHandler* h, SFX* sfx, Grain*) {
    grain_debug_name(h, "Loop End");
    for (s32 i = s16(h->next_grain) - 1; i > -1; i--) {
        if (sfx->grains.get()[i].type == kGrainLoopStart) {
            h->next_grain = s16(i - 1);
            if (h->flags & 0x40) return 1;
            h->flags = u8(h->flags | 0x40);
            return 0;
        }
    }
    report_error(8, 0, 0, 0, 0);
    return -1;
}

// @gow1 003e2e30 @gow2 0044d100
s32 grain_ducker(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Ducker");
    const auto* d = reinterpret_cast<const DuckerData*>(grain_data(h, g));
    DuckerParams p;
    p._00 = s32(s16(d->_02));
    p._04 = d->_04;
    p._08 = d->_08;
    p._0c = d->_0c;
    p._10 = d->_10;
    p._14 = 0x10000;
    set_group_ducker(u32(s32(s16(d->ducker))), reinterpret_cast<const GroupDucker*>(&p));
    return 0;
}

// register arg[1] = register arg[0]
// @gow1 003e2ed0 @gow2 0044d1a0
s32 grain_copy_register(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Copy Register");
    s8 value;
    s8 src = s8(g->arg[0]);
    if (src > -1) {
        value = h->regs[src];
        debug_print("  copy from local reg %i\n", src);
    } else {
        value = g_global_regs[~src];
        debug_print("  copy from global reg %i\n", -src);
    }
    s8 dst = s8(g->arg[1]);
    if (dst > -1) {
        h->regs[dst] = value;
        debug_print("  copy to local reg %i\n", dst);
    } else {
        g_global_regs[~dst] = value;
        debug_print("  copy to global reg %i\n", -dst);
    }
    debug_print("  value: %i\n", value);
    return 0;
}

// register arg[1] += arg[0], clamped to -128..127
// @gow1 003e3030 @gow2 0044d300
s32 grain_add_register(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Add Register");
    s8 reg = s8(g->arg[1]);
    s32 v = script_reg(h, reg) + s8(g->arg[0]);
    if (v > 127) v = 127;
    else if (v < -128) v = -128;
    if (reg > -1) {
        h->regs[reg] = s8(v);
        debug_print("  setting local reg %i to %i\n", reg, v);
    } else {
        g_global_regs[~reg] = s8(v);
        debug_print("  setting global reg %i to %i\n", -reg, v);
    }
    return 0;
}

// @gow1 003e3170 @gow2 0044d440
s32 grain_goto_marker(SoundHandler* h, SFX* sfx, Grain* g) {
    grain_debug_name(h, "Goto Marker");
    if (goto_limit_reached(h)) return 1;
    s32 marker = s8(g->arg[0]);
    debug_print("  marker %i\n", marker);
    if (goto_marker(h, sfx, marker)) return 0;
    report_error(0xb, 0, 0, 0, 0);
    return -1;
}

// @gow1 003e32e8 @gow2 0044d5b8
s32 grain_dec_register(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Decrement Register");
    s8 reg = s8(g->arg[0]);
    s32 v = script_reg(h, reg) - 1;
    if (v < -128) v = -128;
    if (reg > -1) {
        h->regs[reg] = s8(v);
        debug_print("  set local reg %i to %i\n", reg, v);
    } else {
        g_global_regs[~reg] = s8(v);
        debug_print("  set global reg %i to %i\n", -reg, v);
    }
    return 0;
}

// @gow1 003e33f8 @gow2 0044d6c8
s32 grain_inc_register(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Increment Register");
    s8 reg = s8(g->arg[0]);
    s32 v = script_reg(h, reg) + 1;
    if (v > 127) v = 127;
    if (reg > -1) {
        h->regs[reg] = s8(v);
        debug_print("  set local reg %i to %i\n", reg, v);
    } else {
        g_global_regs[~reg] = s8(v);
        debug_print("  set global reg %i to %i\n", -reg, v);
    }
    return 0;
}

// register arg[0] = arg[1]
// @gow1 003e3508 @gow2 0044d7d8
s32 grain_set_register(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Set Register");
    s8 reg = s8(g->arg[0]);
    s8 value = s8(g->arg[1]);
    if (reg > -1) {
        h->regs[reg] = value;
        debug_print("  set local reg %i to %i\n", reg, value);
    } else {
        g_global_regs[~reg] = value;
        debug_print("  set global reg %i to %i\n", -reg, value);
    }
    return 0;
}

// pitch bend += arg[0] / 127 of the full bend up, clamped
// @gow1 003e35d0 @gow2 0044d8a0
s32 grain_add_pitchbend(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Add Pitchbend");
    s32 bend = s16(h->pitch_bend) + s8(g->arg[0]) * 0x7fff / 127;
    if (bend > 0x7fff) bend = 0x7fff;
    else if (bend < -0x8000) bend = -0x8000;
    debug_print("  pitchbend: %i\n", bend);
    set_handler_pitch_bend(h->handle, s16(bend));
    return 0;
}

// pitch bend = arg[0]: up in 127ths of 0x7fff, down in steps of 256
// @gow1 003e36c0 @gow2 0044d990
s32 grain_set_pitchbend(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Set Pitchbend");
    s32 a = s8(g->arg[0]);
    s32 bend = a < 0 ? a * 256 : a * 0x7fff / 127;
    debug_print("  pitchbend: %i\n", bend);
    set_handler_pitch_bend(h->handle, s16(bend));
    return 0;
}

// stops every child of this sound that plays the named / indexed sound
// @gow1 003e3758 @gow2 0044da28
s32 grain_stop_child_sound(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Stop Child Sound");
    auto* d = reinterpret_cast<ChildSoundData*>(grain_data(h, g));
    tick_lock();
    SFXBlock* block;
    s32 index = d->index;
    if (index >= 0) {
        block = h->block;
        debug_print("  by index: %i\n", index);
    } else {
        // by name: first with no block given, then in the sound's own block
        SFXBlock* found = nullptr;
        index = find_sound_by_name(nullptr, d->name, &found);
        debug_print("  by name: %.16s\n", d->name);
        if (index < 0 || !found) {
            index = find_sound_by_name(h->block, d->name, &found);
            if (index < 0) {
                if (g_quiet == 0) print("SCREAM: Didn't find child sound named -> %s\n", d->name);
                tick_unlock();
                return 0;
            }
        }
        block = found;
    }
    SFX* sound = block->sounds.get() + index;
    while (stop_child_with_data(h, addr_of(sound)) != 0) {
    }
    tick_unlock();
    return 0;
}

// goes to a random marker arg0..arg1 of the grain data, avoiding recent ones in mode 1
// @gow1 003e38d8 @gow2 0044dba8
s32 grain_goto_random_marker_ex(SoundHandler* h, SFX* sfx, Grain* g) {
    grain_debug_name(h, "Goto Random Marker Ex");
    if (goto_limit_reached(h)) return 1;
    auto* d = reinterpret_cast<RandomPickData*>(grain_data(h, g));
    // the pick is not cut to a byte: one above 127 never matches a marker or the (byte) history
    s32 marker = random_pick(d, d->arg0, s8(d->arg1 - d->arg0 + 1));
    debug_print("  marker %i\n", marker);
    if (!goto_marker(h, sfx, marker)) {
        report_error(0xc, u32(marker), 0, 0, 0);
        return -1;
    }
    remember_pick(d, marker);
    return 0;
}

// goes to a random marker arg[0]..arg[1]
// @gow1 003e3e30 @gow2 0044e100
s32 grain_goto_random_marker(SoundHandler* h, SFX* sfx, Grain* g) {
    grain_debug_name(h, "Goto Random Marker");
    if (goto_limit_reached(h)) return 1;
    s32 span = s8(g->arg[1]) - s8(g->arg[0]);
    u16 r = rand16();
    s32 marker = rem_s32(r, span + 1) + s8(g->arg[0]);
    debug_print("  marker %i\n", marker);
    if (goto_marker(h, sfx, marker)) return 0;
    report_error(0xc, u32(marker), 0, 0, 0);
    return -1;
}

// register arg[0] = random arg[1]..arg[2]
// @gow1 003e3ff0 @gow2 0044e2c0
s32 grain_set_register_random(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Set Register Random");
    s32 span = s8(g->arg[2]) - s8(g->arg[1]);
    u16 r = rand16();
    s32 v = rem_s32(r, span + 1) + s8(g->arg[1]);
    s8 reg = s8(g->arg[0]);
    if (reg > -1) {
        h->regs[reg] = s8(v);
        debug_print("  set local reg %i to %i\n", reg, v);   // the value before it is cut to a byte
    } else {
        g_global_regs[~reg] = s8(v);
        debug_print("  set global reg %i to %i\n", -reg, v);
    }
    return 0;
}

// pitch bend = random -0x8000..0x7fff scaled by arg[0] percent
// @gow1 003e40f8 @gow2 0044e3c8
s32 grain_random_pitchbend(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Random Pitchbend");
    u16 r = rand16();
    s32 m = u16(r % 0x7fff);
    s32 bend = m * 0xffff / 0x7fff - 0x8000;
    bend = bend * s8(g->arg[0]) / 100;
    debug_print("  pitchbend: %i\n", bend);
    set_handler_pitch_bend(h->handle, s16(bend));
    return 0;
}

// waits a fixed, random or register-given number of ticks (counts as a goto for the per-tick limit)
// @gow1 003e41f8 @gow2 0044e4c8
s32 grain_delay(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Delay");
    if (goto_limit_reached(h)) return 1;
    const auto* d = reinterpret_cast<const DelayData*>(grain_data(h, g));
    s32 delay;
    if (d->kind == 1) {
        delay = 0;
    } else if (d->kind & 2) {
        u16 r = rand16();
        if (d->kind & 4) {
            // below the register's value, read as unsigned 16 bits (a negative one is near 0x10000)
            delay = u16(rem_u32(r, u16(script_reg(h, d->reg))));
        } else {
            delay = u16(rem_u32(r, d->range));
        }
    } else if (d->kind == 4) {
        delay = script_reg(h, d->reg);
    } else {
        delay = 0;
    }
    debug_print("  delay: %i\n", delay);
    return delay;
}

// waits a random 0..arg ticks (the 24 argument bits)
// @gow1 003e43f8 @gow2 0044e6c8
s32 grain_random_delay(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Random Delay");
    u16 r = rand16();
    s32 delay = s32(rem_u32(r, grain_data_offset(g) + 1));
    debug_print("  delay: %i\n", delay);
    return delay;
}

// Runs one random block of the arg0 blocks of arg1 grains after it, avoiding recent ones in mode 1.
// @gow1 003e4470 @gow2 0044e740
s32 grain_random_play_ex(SoundHandler* h, SFX* sfx, Grain* g) {
    grain_debug_name(h, "Random Play Ex");
    if (h->cycle_active) {
        report_cycle_busy(h, sfx);
        return -1;
    }
    if (goto_limit_reached(h)) return 1;
    auto* d = reinterpret_cast<RandomPickData*>(grain_data(h, g));
    s32 choice = random_pick(d, 0, d->arg0);
    start_cycle_block(h, choice, d->arg0, d->arg1);
    remember_pick(d, choice);
    return 0;
}

// Runs one random block of the arg[0] blocks of arg[1] grains after it, never the same block twice in a row
// (arg[2] = the last one, kept in the bank data).
// @gow1 003e4948 @gow2 0044ec18
s32 grain_random_play(SoundHandler* h, SFX* sfx, Grain* g) {
    grain_debug_name(h, "Random Play");
    if (h->cycle_active) {
        report_cycle_busy(h, sfx);
        return -1;
    }
    if (g->arg[0] == 0 || g->arg[1] == 0) return 0;
    u16 r = rand16();
    s32 count = s8(g->arg[0]);
    s32 choice = r % count;
    if (s8(g->arg[2]) == choice) {
        choice++;
        if (count == choice) choice = 0;
    }
    g->arg[2] = u8(choice);
    start_cycle_block(h, choice, s8(g->arg[0]), s8(g->arg[1]));
    return 0;
}

// The stream grains need snd_stream's hooks (start, defaults, set values); without them: cause 0x8c.
static bool stream_player_present() { return bool(g_8126ac) && bool(g_8126b0) && bool(g_8126b4); }

// The first child handler whose handle has bit 26 set. That is handler kind 4 (VAG stream), but the test
// is that one bit, so a child sound (kind 5) matches too.
static Handler* first_stream_child(SoundHandler* h) {
    for (Handler* c = h->first_child; c; c = c->next_sibling) {
        if (u32(c->handle) & 0x04000000) return c;
    }
    return nullptr;
}

// sets the track volumes of the sound's stream to the StreamTrackVolumes in the grain data
// @gow1 003e4ac8 @gow2 0044ed98
s32 grain_stream_volumes_ex(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Stream MultiTrack Volumes Ex");
    if (!stream_player_present()) {
        report_error(0x8c, h->handle, 0, 0, 0);
        return 0;
    }
    if (Handler* c = first_stream_child(h)) set_track_volumes(c->handle, reinterpret_cast<const TrackVolumes*>(grain_data(h, g)));
    return 0;
}

// sets the volumes of the 16 tracks of the sound's stream from levels / script registers
// @gow1 003e4be8 @gow2 0044eeb8
s32 grain_stream_volumes(SoundHandler* h, SFX*, Grain* g) {
    StreamTrackVolumes vols;
    std::memset(&vols, 0, sizeof(vols));
    grain_debug_name(h, "Stream MultiTrack Volumes");
    if (!stream_player_present()) {
        report_error(0x8c, h->handle, 0, 0, 0);
        return 0;
    }
    const auto* d = reinterpret_cast<const StreamLevelsData*>(grain_data(h, g));
    Handler* c = first_stream_child(h);
    if (!c) return 0;
    for (s32 i = 0; i < 16; i++) {
        s8 level = d->level[i];
        f32 vol;
        if (level > -1) vol = f32(level) / 127.0f;
        else if (level > -5) vol = f32(h->regs[~level]) / 127.0f;
        else if (level == -5) vol = 0.0f;
        else vol = f32(g_global_regs[-6 - level]) / 127.0f;
        vols.vol[i] = vol;
        vols.mask = u16(vols.mask | 1 << i);
        vols._44[i] = 0;
    }
    set_track_volumes(c->handle, reinterpret_cast<const TrackVolumes*>(&vols));
    return 0;
}

}  // namespace gowc::snd
