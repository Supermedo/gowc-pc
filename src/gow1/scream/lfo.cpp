// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, LFOs (see lfo.h).
#include "gow1/scream/lfo.h"

#include "gow1/scream/sfx.h"

namespace gowc::snd {

// @gow1 003d6128 @gow2 004403f8
s32 lfo_wave_off(LFOTracker*, s32) { return 0; }

// One cycle is 0x800 phase units; g_cos_table holds a quarter wave.
// @gow1 003d6130 @gow2 00440400
s32 lfo_wave_cosine(LFOTracker*, s32 phase) {
    if (phase <= 0x200) return g_cos_table[phase];
    if (phase <= 0x400) return -s32(g_cos_table[0x400 - phase]);
    if (phase <= 0x600) return -s32(g_cos_table[phase - 0x400]);
    return g_cos_table[0x800 - phase];
}

// @gow1 003d61d0 @gow2 004404a0
s32 lfo_wave_square(LFOTracker* lfo, s32 phase) {
    return phase < s32(u32(lfo->_18)) ? 0x7fff : -0x7fff;   // _18 = duty phase
}

// @gow1 003d61f8 @gow2 004404c8
s32 lfo_wave_triangle(LFOTracker*, s32 phase) {
    if (phase <= 0x1ff) return s32(u32(phase) * 0x7fffu) / 512;
    if (phase <= 0x5ff) return 0x7fff - s32(u32(phase) * 0xfffeu - 0x1fffc00u) / 1024;
    return s32(u32(phase) * 0x7fffu - 0x2fffa00u) / 512 - 0x7fff;
}

// @gow1 003d6268 @gow2 00440538
s32 lfo_wave_saw(LFOTracker*, s32 phase) {
    if (phase <= 0x3ff) return (phase * 0x7fff) / 0x3ff;
    return s32(u32(phase) * 0x7fffu - 0x1fffc00u) / 1024 - 0x7fff;
}

// @gow1 003d62c0 @gow2 00440590
s32 lfo_step(LFOTracker* lfo, s32 ticks) {
    s32 old = s32(u32(lfo->_0c));
    s32 now = s32(u32(old) + u32(ticks) * u32(lfo->_10));
    lfo->_0c = u32(now);
    if (now > 0x7ffffff) lfo->_0c = u32(now) - 0x8000000u;   // one cycle = 0x800 << 16 (signed compare)
    s32 v = g_lfo_wave_funcs[u16(lfo->_00)](lfo, old >> 16);
    if (lfo->_04 & 1) v = -v;
    return v;
}

// Does not clear lfo->next.
// @gow1 003d6360 @gow2 00440630
void lfo_remove(LFOTracker* lfo) {
    lfo->_05 &= ~1;
    LFOTracker* prev = nullptr;
    for (LFOTracker* l = g_lfo_list; l; prev = l, l = l->next) {
        if (l != lfo) continue;
        if (prev) prev->next = lfo->next;
        else g_lfo_list = lfo->next;
        g_lfo_count = g_lfo_count - 1;
        return;
    }
}

// @gow1 003d63f8 @gow2 004406c8
void remove_handler_lfos(Handler* h) {
    auto* sh = static_cast<SoundHandler*>(h);
    for (s32 i = 0; i < 4; i++) lfo_remove(&sh->lfo[i]);
}

// @gow1 003d6450 @gow2 00440720
s32 lfo_add(LFOTracker* lfo) {
    if (lfo->_05 & 1) return 1;
    if (g_lfo_count == 10) return 0;
    g_lfo_count = g_lfo_count + 1;
    lfo->next = nullptr;
    lfo->_05 |= 1;
    if (!g_lfo_list) {
        g_lfo_list = lfo;
    } else {
        LFOTracker* l = g_lfo_list;
        while (l->next) l = l->next;
        l->next = lfo;
    }
    return 1;
}

// @gow1 003d64d8 @gow2 004407a8
void lfo_calc_range(LFOTracker* lfo) {
    switch (lfo->_02) {
        case 1: {   // volume: scaled by the volume of the sound
            SFX* sfx = reinterpret_cast<SFX*>(static_cast<std::uintptr_t>(u32(lfo->handler->data)));
            if (!sfx) {
                lfo->range = 0;
                print("SCREAM: CALC LFO RANGE on an LFO not connected to a sound!\n");
            } else {
                lfo->range = s32(u32(s32(sfx->vol)) * u32(u16(lfo->_06))) >> 10;
            }
            break;
        }
        case 2: lfo->range = s32(u16(lfo->_06) * 0xb4) >> 10; break;      // pan, degrees
        case 3: lfo->range = s32(u16(lfo->_06) * 0x17d0) >> 10; break;    // pitch modulation
        case 4: lfo->range = s32(u16(lfo->_06) * 0x7fff) >> 10; break;    // pitch bend
        default: break;
    }
    lfo->_24 = 0;
}

// @gow1 003d65f8 @gow2 004408c8
u32 lfo_update(LFOTracker* lfo) {
    auto* sh = static_cast<SoundHandler*>(lfo->handler.get());
    u32 r = 0;
    switch (lfo->_02) {
        case 1: {
            s32 v = lfo_step(lfo, g_531e44);
            s32 m = s32((u32(v) - 0x7fffu) * u32(s32(lfo->range))) >> 16;
            if (s16(sh->vol_mod) != m) { sh->vol_mod = s16(m); r = 1; }
            break;
        }
        case 2: {
            s32 v = lfo_step(lfo, g_531e44);
            s32 m = s32(u32(v) * u32(s32(lfo->range))) >> 15;
            if (s16(sh->pan_mod) != m) { sh->pan_mod = s16(m); r = 1; }
            break;
        }
        case 3: {
            s32 v = lfo_step(lfo, g_531e44);
            s32 m = s32(u32(v) * u32(s32(lfo->range))) >> 15;
            if (s16(sh->pm_mod) != m) { sh->pm_mod = s16(m); r = 2; }
            break;
        }
        case 4: {
            s32 v = lfo_step(lfo, g_531e44);
            s32 m = s32(u32(v) * u32(s32(lfo->range))) >> 15;
            if (s16(sh->pb_mod) != m) { sh->pb_mod = s16(m); r = 2; }
            break;
        }
        case 5: {   // modulate the rate of another LFO of the sound
            LFOTracker* t = &sh->lfo[lfo->_03];
            s32 v = lfo_step(lfo, g_531e44);
            u32 depth = ((u32(t->_14) >> 8) * u16(lfo->_06)) >> 10;
            t->_10 = u32(t->_14) + (u32(s32(u32(v) * depth) >> 15) << 8);
            break;
        }
        case 6: {   // modulate the depth of another LFO of the sound
            LFOTracker* t = &sh->lfo[lfo->_03];
            s32 v = lfo_step(lfo, g_531e44);
            u32 depth = (u32(t->_08) * u16(lfo->_06)) >> 10;
            t->_06 = u16(u32(t->_08) + u32(s32(u32(v) * depth) >> 15));
            lfo_calc_range(t);
            break;
        }
        default: break;
    }
    return r & 3;
}

// @gow1 003d6838 @gow2 00440b08
void lfo_run() {
    if (g_531e44 == 0) return;
    u32 tick = u32(get_tick());
    if (tick % u32(s32(g_531e44)) != 0) return;
    for (LFOTracker* l = g_lfo_list; l; l = l->next) {
        u32 r = lfo_update(l);
        if (r & 1) set_handler_vol_pan(l->handler->handle, 0x7fffffff, -2, 1);
        if (r & 2) update_handler_pitch(l->handler);
    }
}

// Random wave: one random value per half cycle.
// @gow1 003d6918 @gow2 00440be8
s32 lfo_wave_random(LFOTracker* lfo, s32 phase) {
    if (phase > 0x3ff) {
        if (u32(lfo->_1c) == 1u) {
            lfo->_1c = 0;
            lfo->_18 = u32(((rand16() << 1) & 0xfffe) - 0x7ffe);
        }
    } else if (u32(lfo->_1c) == 0u) {
        lfo->_1c = 1;
        s32 a = rand16() & 0x7fff;
        s32 b = rand16() & 1;
        lfo->_18 = u32(a * -b);
    }
    return s32(u32(lfo->_18));
}

// @gow1 003d6a08 @gow2 00440cd8
void lfo_start(LFOTracker* lfo) {
    lfo->owner = lfo->handler->handle;
    if (s16(lfo->_00) == 5) {   // random wave: pick the first value now
        s32 a = rand16();
        s32 b = rand16();
        lfo->_1c = 1;
        lfo->_18 = u32((a & 0x7fff) * -(b & 1));
    }
    lfo_calc_range(lfo);
    tick_lock();
    if (lfo_add(lfo)) lfo_update(lfo);
    tick_unlock();
}

// @gow1 00531e48 @gow2 0056d0f8
fnp<s32(LFOTracker* lfo, s32 phase)> g_lfo_wave_funcs[6] = {
    lfo_wave_off, lfo_wave_cosine, lfo_wave_square, lfo_wave_triangle, lfo_wave_saw, lfo_wave_random,
};

}  // namespace gowc::snd
