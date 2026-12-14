// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, sound handler support (see sfx.h).
#include "gow1/scream/sfx.h"
#include "gow1/scream/handler.h"
#include "gow1/scream/lfo.h"
#include "gow1/scream/synth.h"
#include "gow1/scream/volume.h"

#include <cmath>

#include "gow1/scream/voice.h"

// other parts of the SCREAM core (relinked by the coordinator)
namespace gowc::snd {
}  // namespace gowc::snd

namespace gowc::snd {

// @gow1 003e0188 @gow2 0044a458
bool begin_grain_stepping() {
    if (g_8126a4 != 0) return false;
    g_8126a4 = 1;
    g_8126a8 = 0;
    return true;
}

// @gow1 003e01b8 @gow2 0044a488
bool end_grain_stepping() {
    if (g_8126a4 != 1) return false;
    g_8126a4 = 0;
    return true;
}

// @gow1 003e01e0 @gow2 0044a4b0
s32 grain_stepping() { return g_8126a4; }

// @gow1 003e01f0 @gow2 0044a4c0
s32 get_global_reg(s32 n) {
    if (u32(n - 1) > 0x3f) return 0;
    return g_global_regs[n - 1];
}

// @gow1 003e0218 @gow2 0044a4e8
void set_global_reg(s32 n, s8 value) {
    if (u32(n - 1) > 0x3f) return;
    g_global_regs[n - 1] = value;
}

// @gow1 003e0238 @gow2 0044a508
s32 find_on_stop_marker(const Handler* h) {
    const SFX* sfx = ptr<SFX>(h->data);
    s32 n = u8(sfx->num_grains);
    if (n <= 0) return -1;
    const Grain* g = sfx->grains;
    for (s32 i = 0; i < n; i++) {
        if (g[i].type == kGrainOnStopMarker) return i == n - 1 ? -1 : i;
    }
    return -1;
}

// @gow1 003e02b8 @gow2 0044a588
s32 find_sound_index(const SFXBlock* b, const SFX* s) {
    s32 n = b->num_sounds;
    const SFX* p = b->sounds;
    for (s32 i = 0; i < n; i++)
        if (&p[i] == s) return i;
    return -1;
}

// @gow1 003e0310 @gow2 0044a5e0
u32 block_sound_is_looper(const SFXBlock* b, s32 index) { return b->sounds.get()[index].flags & 1; }

// A positional pan narrowed by distance: centred up to 0xaa, full beyond 0x355 (or if not panned).
// @gow1 003e0338 @gow2 0044a608
s32 pan_by_distance(s32 pan, s32 distance) {
    if (distance > 0x355 || pan <= -20000) return pan;
    if (distance <= 0xaa) return 0;
    if (pan > 0xb4) return 0x168 - ((0x168 - pan) * (distance - 0xaa)) / 0x2ac;
    return (pan * (distance - 0xaa)) / 0x2ac;
}

// The priority a tone's voice gets: tones flagged (flags bits 1..2) lose up to all, a fifth or half of
// their priority as the sound gets quieter (dry volume plus a quarter of the effect sends below 0x2c8).
// @gow1 003e03c0 @gow2 0044a690
s32 tone_priority(const SoundHandler* h, const Tone* t) {
    s32 prio, drop;
    if (!t) {
        prio = 0x7f;
        drop = 0x7f;
    } else {
        prio = t->priority;
        u16 flags = t->flags;
        if ((flags & 6) == 0) return prio;
        u32 mode = (flags >> 1) & 3;
        if (mode == 1)
            drop = prio / 5;
        else if (mode == 2)
            drop = prio / 2;
        else
            drop = prio;
        if (drop == 0) return prio;
    }
    f32 vol = f32(s16(h->vol_base));
    f32 fx = vol * f32(h->fx_send);
    if (!(fx <= 0.0f)) {
        f32 sum = f32(h->fx_gains[0]) + f32(h->fx_gains[1]);
        for (int i = 2; i < 8; i++) sum = sum + f32(h->fx_gains[i]);
        f32 k = sum * 0.125f;
        k = k * 0.25f;
        fx = fx * k;
    }
    f32 dry = vol * f32(h->vol_scale);
    s32 loud = s32(std::fmaf(dry, 0.75f, fx));   // fmadds
    if (loud > 0x2c8) return prio;
    return s8(prio - (drop - (loud * drop) / 0x2c8));
}

// Whether another instance of sfx may play (1) or not (0). When the limit is reached and the SFX allows
// it (flags 0x10: quieter than vol; 0x20: oldest), *victim is the instance to stop.
// @gow1 003e0528 @gow2 0044a7f8
s32 check_instance_limit(const SFX* sfx, s32 vol, s32 match_sfx, SoundHandler** victim) {
    Handler* h = g_active_head;
    if (u8(sfx->instance_limit) == 0) return 0;
    if (victim) *victim = nullptr;
    s32 count = 0;
    SoundHandler* best = nullptr;
    for (; h; h = h->next_active) {
        if (handle_kind(h->handle) != kHandlerBlock) continue;
        SoundHandler* sh = static_cast<SoundHandler*>(h);
        if (!((match_sfx && sh->sfx.get() == sfx) || u32(h->data) == addr_of(sfx))) continue;
        if (h->flags & 4) continue;   // stopping
        count++;
        if (!best)
            best = sh;
        else if (((sfx->flags & 0x10) && s16(sh->vol_base) < s16(best->vol_base)) ||
                 ((sfx->flags & 0x20) && u32(sh->start_tick) < u32(best->start_tick)))
            best = sh;
    }
    if (s32(sfx->instance_limit) - 1 >= count) return 1;
    if (!best) return 0;
    if ((sfx->flags & 0x10) && s16(best->vol_base) < vol) {
        *victim = best;
        return 1;
    }
    if (sfx->flags & 0x20) {
        *victim = best;
        return 1;
    }
    return 0;
}

// @gow1 003e06c0 @gow2 0044a990
SoundHandler* alloc_sound_handler(const SFX* sfx, s32 vol, s32 match_sfx) {
    if (sfx && (sfx->flags & 8)) {
        SoundHandler* victim;
        if (!check_instance_limit(sfx, vol, match_sfx, &victim)) return nullptr;
        if (victim) stop_handler(victim, 1, 0, 1);
    }
    return static_cast<SoundHandler*>(alloc_handler(g_sound_handlers, 0x100, kHandlerBlock, sizeof(SoundHandler), 0));
}

// A sound's voice ended or was taken: once the sound has no voices and no grains left it is freed, and
// so is its parent if that was waiting only for this child.
// @gow1 003e0760 @gow2 0044aa30
void sound_voice_callback(s32 voice, Handler* h, s32 reason) {
    (void)reason;
    s32 w = voice / 32;
    h->voices.bits[w] &= ~(1u << (voice - w * 32));
    SoundHandler* sh = static_cast<SoundHandler*>(h);
    if (has_voices(h) || sh->next_grain != -1) return;
    if (!h->parent && h->first_child) return;
    tick_lock();
    Handler* parent = h->parent;
    remove_handler_lfos(h);
    free_handler(h, 0);
    if (parent && !parent->first_child && !has_voices(parent) &&
        static_cast<SoundHandler*>(parent)->next_grain == -1) {
        remove_handler_lfos(parent);
        free_handler(parent, 0);
    }
    tick_unlock();
}

// Recomputes the pitch of every voice of h: stream handlers scale their voices' base pitch by
// 2^(pitch_mod / 1536); sound handlers combine base + modulation and retune each tone.
// @gow1 003e08b8 @gow2 0044ab88
void update_handler_pitch(Handler* h) {
    if (handle_kind(h->handle) == kHandlerVagStream) {
        tick_lock();
        for (s32 v = next_voice(h, 0); v != -1; v = next_voice(h, v + 1)) {
            f32 scale = powf(2.0f, f32(s16(h->pitch_mod)) / 1536.0f);
            Voice& vo = g_voices[v];
            vo._48 = 0;
            if (h->flags & 2) continue;   // paused
            f32 p = scale * f32(vo.base_pitch());
            p = p * 4096.0f;
            synth_set_voice_pitch(v, s32(p));
        }
        tick_unlock();
        return;
    }
    SoundHandler* sh = static_cast<SoundHandler*>(h);
    s32 pb = s32(s16(sh->pb_base)) + s32(s16(sh->pb_mod));
    h->pitch_mod = s16(s16(sh->pm_base) + s16(sh->pm_mod));
    if (pb > 0x7fff)
        sh->pitch_bend = 0x7fff;
    else if (pb < -0x8000)
        sh->pitch_bend = -0x8000;
    else
        sh->pitch_bend = s16(pb);
    tick_lock();
    for (s32 v = next_voice(h, 0); v != -1; v = next_voice(h, v + 1)) {
        Voice& vo = g_voices[v];
        s16 bend = sh->pitch_bend;
        vo._48 = bend;
        vo.detune = s16(h->pitch_mod);
        if (h->flags & 2) continue;   // paused
        if (vo.flags & 8) {           // noise voice
            s32 n = s32(vo.tone->center_note) + (s32(bend) << 5) / 0x7fff;
            if (n < 0)
                n = 0;
            else if (n > 0x3f)
                n = 0x3f;
            synth_voice_setting_nop(v, n);
        } else {
            s32 note, fine;
            tone_pitch(vo.tone, s16(sh->pitch_bend), s16(h->pitch_mod), s8(sh->note), s8(sh->fine), &note, &fine);
            u16 pitch = tone_note_to_pitch(vo.tone->center_note, vo.tone->center_fine, u16(note), s16(fine));
            synth_set_voice_pitch(v, pitch);
        }
    }
    tick_unlock();
}

// @gow1 003e0be8 @gow2 0044aeb8
void set_handler_pitch_mod(u32 handle, s16 pm) {
    Handler* h = get_handler(handle);
    if (!h) return;
    for (Handler* c = h->first_child; c; c = c->next_sibling) set_handler_pitch_mod(c->handle, pm);
    if (handle_kind(h->handle) != kHandlerVagStream)
        static_cast<SoundHandler*>(h)->pm_base = pm;
    else
        h->pitch_mod = pm;
    update_handler_pitch(h);
}

// @gow1 003e0cd0 @gow2 0044afa0
void set_handler_pitch_bend(u32 handle, s16 pb) {
    Handler* h = get_handler(handle);
    if (!h) return;
    for (Handler* c = h->first_child; c; c = c->next_sibling) set_handler_pitch_bend(c->handle, pb);
    static_cast<SoundHandler*>(h)->pb_base = pb;
    update_handler_pitch(h);
}

// @gow1 003e0d80 @gow2 0044b050
void set_handler_note(u32 handle, s32 note) {
    Handler* h = get_handler(handle);
    s32 n = note / 128;
    s32 fine = note - n * 128;
    if (!h) return;
    SoundHandler* sh = static_cast<SoundHandler*>(h);
    sh->fine = u8(fine);
    sh->note = u8(n);
    update_handler_pitch(h);
}

// @gow1 003e0df0 @gow2 0044b0c0
void set_handler_regs(u32 handle, const be<s32>* regs) {
    tick_lock();
    Handler* h = get_handler(handle);
    if (h) {
        SoundHandler* sh = static_cast<SoundHandler*>(h);
        for (int i = 0; i < 4; i++) sh->regs[i] = s8(s32(regs[i]));
    }
    tick_unlock();
}

// @gow1 003e0e78 @gow2 0044b148
void set_handler_reg(u32 handle, u32 reg, s8 value) {
    if (reg > 3) return;
    tick_lock();
    Handler* h = get_handler(handle);
    if (h) static_cast<SoundHandler*>(h)->regs[reg] = value;
    tick_unlock();
}

// @gow1 003e0f18 @gow2 0044b1e8
s8 get_handler_reg(u32 handle, u32 reg) {
    if (reg > 3) return 0;
    tick_lock();
    Handler* h = get_handler(handle);
    if (h) {
        s8 value = static_cast<SoundHandler*>(h)->regs[reg];
        tick_unlock();
        return value;
    }
    tick_unlock();
    return 0;
}

// @gow1 003e0fd8 @gow2 0044b2a8
s32 get_current_grain(u32 handle) {
    tick_lock();
    Handler* h = get_handler(handle);
    if (h && handle_kind(h->handle) != kHandlerVagStream) {
        SoundHandler* sh = static_cast<SoundHandler*>(h);
        s32 g = sh->next_grain;
        if (s32(u8(sh->sfx->num_grains)) - 1 >= g) {
            tick_unlock();
            return g;
        }
    }
    tick_unlock();
    return -1;
}

// Sets Handler::_18/_1a (-1 = 0x400 / 0, -2 = keep the base value) and re-mixes the voices.
// QUIRK: the new values are stored only while walking the voices, so a handler without voices keeps the
// old ones.
// @gow1 003e1080 @gow2 0044b350
void set_handler_18_1a(u32 handle, s16 a, s16 b, s32 skip_children) {
    Handler* h = get_handler(handle);
    if (!h) return;
    SoundHandler* sh = static_cast<SoundHandler*>(h);
    bool stream = handle_kind(h->handle) == kHandlerVagStream;
    s32 na, nb;
    if (a == -1)
        na = 0x400;
    else if (a == -2)
        na = stream ? s16(h->_18) : s16(sh->base_18);
    else
        na = a;
    if (b == -1)
        nb = 0;
    else if (b == -2)
        nb = stream ? s16(h->_1a) : s16(sh->base_1a);
    else
        nb = b;
    bool same = s16(h->_18) == na && s16(h->_1a) == nb;
    if (same && !skip_children) return;
    if (!same && !skip_children)
        for (Handler* c = h->first_child; c; c = c->next_sibling) set_handler_18_1a(c->handle, a, b, 0);
    tick_lock();
    for (s32 v = next_voice(h, 0); v != -1; v = next_voice(h, v + 1)) {
        if (!stream) {
            h->_18 = s16(na);
            sh->base_18 = s16(na);
            h->_1a = s16(nb);
            sh->base_1a = s16(nb);
        } else {
            h->_18 = s16(na);
            h->_1a = s16(nb);
        }
        if (!(h->flags & 2)) update_voice_volume(v, 0);
        Voice& vo = g_voices[v];
        if (vo.tone) vo.priority = u8(tone_priority(sh, vo.tone));
    }
    tick_unlock();
}

// @gow1 003e1308 @gow2 0044b5d8
void set_handler_fx(u32 handle, const be<f32>* fx) {
    Handler* h = get_handler(handle);
    if (!h) return;
    for (Handler* c = h->first_child; c; c = c->next_sibling) set_handler_fx(c->handle, fx);
    f32 f = fx[9];
    if (f == -1.0f)
        h->vol_scale = 1.0f;
    else if (f != -2.0f)
        h->vol_scale = f;
    f = fx[0];
    if (f == -1.0f)
        h->fx_send = 0.0f;
    else if (f != -2.0f)
        h->fx_send = f;
    for (int i = 0; i < 8; i++) {
        f = fx[1 + i];
        if (f == -1.0f)
            h->fx_gains[i] = 0.0f;
        else if (f != -2.0f)
            h->fx_gains[i] = f;
    }
    tick_lock();
    for (s32 v = next_voice(h, 0); v != -1; v = next_voice(h, v + 1))
        if (!(h->flags & 2)) update_voice_volume(v, 0);
    tick_unlock();
}

// The voice loop shared by both volume/pan setters: hand the new mix of every voice to the synth.
static void remix_voices(Handler* h, bool stream, s32 nv, s32 np) {
    SoundHandler* sh = static_cast<SoundHandler*>(h);
    s32 nv16 = s16(nv);
    for (s32 v = next_voice(h, 0); v != -1; v = next_voice(h, v + 1)) {
        Voice& vo = g_voices[v];
        if (stream) {
            compute_volume_pan(s16(h->sound_vol), s16(h->sound_pan), vo.stream_vol, s16(vo.stream_pan), 0, &vo.vol, 3);
        } else {
            h->pan = s16(np);
            sh->vol_base = s16(nv);
            h->vol = s16(nv);
            sh->pan_base = s16(np);
            s32 tone_pan;
            if (ptr<SFX>(h->data)->flags & 4)   // pan narrowed by distance (volume as the distance)
                tone_pan = pan_by_distance(s16(vo.tone_pan), s32(f32(nv16) * f32(h->vol_scale)));
            else
                tone_pan = s16(vo.tone_pan);
            compute_volume_pan(s32(s16(h->sound_vol)) + s16(sh->vol_mod), s16(h->sound_pan), vo.tone_vol, tone_pan,
                        s16(sh->pan_mod), &vo.vol, 3);
        }
        if (!(h->flags & 2)) update_voice_volume(v, 0);
        if (vo.tone) vo.priority = u8(tone_priority(sh, vo.tone));
    }
}

// Sets volume, pan and Handler::_1e (see the top of sfx.h for -1/-2/0x7fffffff), passes the volume
// scaled by each child's own volume to the children, and re-mixes the voices.
// QUIRK: a sound handler's base values are stored once per child (and per voice), so without children or
// voices only the current values change.
// @gow1 003e14d8 @gow2 0044b7a8
void set_handler_vol_pan_x(u32 handle, s32 vol, s32 pan, s32 x, s32 skip_children) {
    Handler* h = get_handler(handle);
    if (!h) return;
    SoundHandler* sh = static_cast<SoundHandler*>(h);
    bool stream = handle_kind(h->handle) == kHandlerVagStream;
    const SFX* sfx = ptr<SFX>(h->data);
    s32 nv;
    if (vol < 0) {
        nv = -vol;
    } else if (vol == 0x7fffffff) {
        nv = stream ? s16(h->vol) : s16(sh->vol_base);
    } else {
        remove_effect_by_mask(h, 2);
        nv = vol;
    }
    s16 cur_vol = h->vol;
    s32 np;
    if (pan == -1)
        np = sfx->pan;
    else if (pan == -2)
        np = stream ? s16(h->pan) : s16(sh->pan_base);
    else
        np = pan;
    s32 nx;
    if (x == -1)
        nx = 0;
    else if (x == -2)
        nx = stream ? s16(h->_1e) : s16(sh->base_1e);
    else
        nx = x;
    if (cur_vol == nv && s16(h->pan) == np && s16(h->_1e) == nx) {
        if (!skip_children) return;
        h->vol = s16(nv);
        h->pan = s16(np);
        h->_1e = s16(nx);
    } else {
        h->vol = s16(nv);
        h->pan = s16(np);
        h->_1e = s16(nx);
        if (!skip_children) {
            for (Handler* c = h->first_child; c; c = c->next_sibling) {
                s32 cv;
                if (stream) {
                    cv = s32(s16(h->vol)) * s32(s16(h->sound_vol)) / 0x7f;
                } else {
                    sh->vol_base = s16(nv);
                    sh->pan_base = s16(np);
                    sh->base_1e = s16(nx);
                    cv = s32(s16(nv)) * s32(s16(h->sound_vol)) / 0x7f;
                }
                set_handler_vol_pan_x(c->handle, cv, pan, x, 0);
            }
        }
    }
    tick_lock();
    remix_voices(h, stream, nv, np);
    tick_unlock();
}

// set_handler_vol_pan_x without _1e; a stream's default pan (-1) is its own sound_pan.
// @gow1 003e19b0 @gow2 0044bc80
void set_handler_vol_pan(u32 handle, s32 vol, s32 pan, s32 skip_children) {
    Handler* h = get_handler(handle);
    if (!h) return;
    SoundHandler* sh = static_cast<SoundHandler*>(h);
    bool stream = handle_kind(h->handle) == kHandlerVagStream;
    const SFX* sfx = ptr<SFX>(h->data);
    s32 nv;
    if (vol < 0) {
        nv = -vol;
    } else if (vol == 0x7fffffff) {
        nv = stream ? s16(h->vol) : s16(sh->vol_base);
    } else {
        remove_effect_by_mask(h, 2);
        nv = vol;
    }
    s16 cur_vol = h->vol;
    s32 np;
    if (pan == -1)
        np = stream ? s16(h->sound_pan) : s16(sfx->pan);
    else if (pan == -2)
        np = stream ? s16(h->pan) : s16(sh->pan_base);
    else
        np = pan;
    if (cur_vol == nv && s16(h->pan) == np) {
        if (!skip_children) return;
        h->vol = s16(nv);
        h->pan = s16(np);
    } else {
        h->vol = s16(nv);
        h->pan = s16(np);
        if (!skip_children) {
            for (Handler* c = h->first_child; c; c = c->next_sibling) {
                s32 cv;
                if (stream) {
                    cv = s32(s16(h->vol)) * s32(s16(h->sound_vol)) / 0x7f;
                } else {
                    sh->vol_base = s16(nv);
                    sh->pan_base = s16(np);
                    cv = s32(s16(nv)) * s32(s16(h->sound_vol)) / 0x7f;
                }
                set_handler_vol_pan(c->handle, cv, pan, 0);
            }
        }
    }
    tick_lock();
    remix_voices(h, stream, nv, np);
    tick_unlock();
}

// The SFX's own volume/pan changed (sound editing): every top-level instance takes them, restarts its
// LFOs and re-mixes and retunes its voices.
// QUIRK: the LFO restart is passed lfo[0] for every running LFO slot (the PS3 code never advances it).
// @gow1 003e1e48 @gow2 0044c118
void refresh_sfx_handlers(const SFX* sfx) {
    tick_lock();
    for (Handler* h = g_active_head; h; h = h->next_active) {
        if (u32(h->data) != addr_of(sfx) || h->parent) continue;
        SoundHandler* sh = static_cast<SoundHandler*>(h);
        h->sound_vol = s16(sfx->vol);
        h->vol = -1;
        h->sound_pan = s16(sfx->pan);
        for (int i = 0; i < 4; i++)
            if (s16(sh->lfo[i]._00) != 0 && sh->lfo[i]._02 == 1) lfo_calc_range(&sh->lfo[0]);
        set_handler_vol_pan(h->handle, 0x7fffffff, -2, 0);
        update_handler_pitch(h);
    }
    tick_unlock();
}

// @gow1 003e1f80 @gow2 0044c250
void set_handler_range(u32 handle, const RangeParams* r) {
    Handler* h = get_handler(handle);
    if (!h) return;
    for (Handler* c = h->first_child; c; c = c->next_sibling) set_handler_range(c->handle, r);
    h->range[0] = f32(r->range[0]);
    h->range[1] = f32(r->range[1]);
    h->range_mode = u32(r->mode);
    h->flags_3d |= 0x10;
    tick_lock();
    for (s32 v = next_voice(h, 0); v != -1; v = next_voice(h, v + 1)) synth_set_voice_gain_params(v, reinterpret_cast<const SynthGainParams*>(r->range));
    tick_unlock();
}

// @gow1 003e2088 @gow2 0044c358
void set_handler_vec(u32 handle, const Handler::Vec3Param* v, u32 mask) {
    Handler* h = get_handler(handle);
    if (!h) return;
    for (Handler* c = h->first_child; c; c = c->next_sibling) set_handler_vec(c->handle, v, mask);
    if (mask == 0) return;
    static const u32 kMasks[4] = {0x2000, 0x4000, 0x8000, 0x10000};
    for (int i = 0; i < 4; i++) {
        if (!(mask & kMasks[i])) continue;
        h->vec[i] = v[i];
        h->flags_3d |= 1u << i;
    }
    tick_lock();
    for (s32 vi = next_voice(h, 0); vi != -1; vi = next_voice(h, vi + 1))
        for (int i = 0; i < 4; i++)
            if (mask & kMasks[i]) synth_set_voice_filter_band(vi, i, reinterpret_cast<const SynthFilter*>(&v[i]));
    tick_unlock();
}

// @gow1 003e2368 @gow2 0044c638
void set_handler_params_14(u32 handle, const be<u32>* p) {
    Handler* h = get_handler(handle);
    if (!h) return;
    for (Handler* c = h->first_child; c; c = c->next_sibling) set_handler_params_14(c->handle, p);
    h->_8c = u32(p[0]);
    for (int i = 0; i < 3; i++) h->_90[i] = f32(reinterpret_cast<const be<f32>*>(p)[1 + i]);
    tick_lock();
    for (s32 v = next_voice(h, 0); v != -1; v = next_voice(h, v + 1)) synth_set_voice_filter(v, reinterpret_cast<const SynthFilter*>(p));
    tick_unlock();
}

}  // namespace gowc::snd
