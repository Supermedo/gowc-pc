// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, voice allocation (see voice.h).
#include "gow1/scream/voice.h"
#include "gow1/scream/synth.h"
#include "gow1/scream/volume.h"

// other parts of the SCREAM core (relinked by the coordinator)
namespace gowc::snd {
}  // namespace gowc::snd

namespace gowc::snd {

// voice v is bit v & 31 of word v >> 5 (the PS3 code divides: word = v / 32, bit = v - word * 32)
static inline s32 flag_word(s32 v) { return v / 32; }
static inline u32 flag_bit(s32 v) { return 1u << (v - flag_word(v) * 32); }

// PowerPC slw / sraw: the shift amount is taken mod 64, and 32..63 shift everything out
static inline u32 ppc_slw(u32 x, s32 n) { return (n & 0x20) ? 0u : x << (n & 0x1f); }
static inline s32 ppc_sraw(s32 x, s32 n) { return (n & 0x20) ? (x >> 31) : (x >> (n & 0x1f)); }

// @gow1 003ddac8 @gow2 00447d98
void set_voice_range(s32 range, s32 first, s32 last) {
    g_voice_ranges[range].first = s16(first < 0 ? 0 : first);
    if (last > 0xbf) last = 0xbf;
    g_voice_ranges[range].last = s16(last);
}

// Where a sample loops. data/size describe the sample (a guest address and its byte count); both are
// adjusted past the 16-byte header. PCM samples (pcm == 1) start with {loop start, length} in 16-bit units.
// ADPCM samples either end with a 16-byte loop trailer (-1, loop position in nibble-ish units) or carry the
// loop start as a flag in a block header (flags & 6 == 6).
// @gow1 003ddb00 @gow2 00447dd0
void vag_loop_info(s32 looped, s32 pcm, u32* data, u32* size, u32* loop) {
    if (pcm == 1) {
        u32 d = *data;
        *data = d + 0x10;
        if (looped == 0) {
            *loop = 0;
            *size -= 0x10;
            return;
        }
        const be<u32>* hdr = ptr<be<u32>>(d);
        *size = u32(hdr[1]) << 1;
        *loop = d + 0x10 + (u32(hdr[0]) << 1);
        return;
    }
    if (pcm != 0) return;
    if (looped == 0) {
        *loop = 0;
        *size -= 0x10;
        return;
    }
    u32 d = *data;
    u32 end = d + *size;
    if (s32(*ptr<be<u32>>(end - 0x10)) == -1) {
        u32 x = *ptr<be<u32>>(end - 0xc);
        *size -= 0x10;
        *loop = d + ((x >> 2) / 7) * 16;
        return;
    }
    if (d < end) {
        for (u32 p = d;;) {
            if ((*ptr<u8>(p + 1) & 6) == 6) {
                *loop = p;
                break;
            }
            p += 0x10;
            if (!(end > p)) break;
        }
    }
    // QUIRK: the loop start found above is overwritten; such samples play with loop = 0 (the PS3 does this)
    *loop = 0;
}

// @gow1 003ddc20 @gow2 00447ef0
void get_keyed_on_voices(VoiceFlags* out) {
    for (int i = 0; i < 6; i++) out->bits[i] = u32(g_voices_keyed_on.bits[i]);
}

// @gow1 003ddc58 @gow2 00447f28
void get_released_voices(VoiceFlags* out) {
    for (int i = 0; i < 6; i++) out->bits[i] = u32(g_voices_released.bits[i]);
}

// @gow1 003ddc90 @gow2 00447f60
s32 get_voice_state(s32 v) { return g_voices[v].state; }

// @gow1 003ddcb0 @gow2 00447f80
u8 get_voice_priority(s32 v) { return g_voices[v].priority; }

// @gow1 003ddcd0 @gow2 00447fa0
Voice* get_voice(s32 v) { return v < kNumVoices ? &g_voices[v] : nullptr; }

// The key a tone plays at: note/fine plus the detune and the pitch bend scaled by the tone's bend range.
// @gow1 003ddcf0 @gow2 00447fc0
void tone_pitch(const Tone* t, s32 bend, s32 detune, s32 note, s32 fine, s32* out_note, s32* out_fine) {
    s32 add;
    if (bend < 0)
        add = s32(u32(bend) * u32(s32(t->pb_low))) / 256;
    else
        add = s32(u32(bend) * u32(s32(t->pb_high) << 7)) / 0x7fff;   // 32-bit product (mullw)
    s32 total = (note << 7) + detune + fine + add;
    *out_note = total / 128;
    *out_fine = total - *out_note * 128;
}

// @gow1 003ddda8 @gow2 00448078
bool has_voices(const Handler* h) {
    for (int i = 0; i < 6; i++)
        if (u32(h->voices.bits[i]) != 0) return true;
    return false;
}

// Pitch (0x1000 = the sample's own rate) of note/fine for a sample recorded at center_note/center_fine:
// octaves by shifting 0x1000, semitones and fine steps from the tables (1.0 = 0x8000).
// @gow1 003dddf0 @gow2 004480c0
u16 note_to_pitch(u16 center_note, u16 center_fine, u16 note, s16 fine) {
    s32 n = note;
    s32 f = fine + center_fine - 0x7f;
    while (f < 0) {
        f += 0x7f;
        n--;
    }
    s32 d = n - center_note;
    f &= 0x7f;
    s32 r;
    if (d >= 0) {
        s32 oct = d / 12;
        r = s32(ppc_slw(0x1000, oct) * u32(g_semitone_table[d - oct * 12])) >> 15;
        r = s32(u32(r) * u32(g_finetune_table[f])) >> 15;
    } else {
        s32 oct = -(d / 12);
        s32 rem = d + oct * 12;   // -11..0
        if (rem == 0) {
            r = s32(u32(ppc_sraw(0x1000, oct)) * u32(g_semitone_table[0])) >> 15;
        } else {
            r = s32(u32(ppc_sraw(0x1000, oct + 1)) * u32(g_semitone_table[rem + 12])) >> 15;
        }
        r = s32(u32(r) * u32(g_finetune_table[f])) >> 15;
    }
    return u16(r);
}

// note_to_pitch for a tone; a negative center note marks a sample at the PS1 rate (scaled by 0x10f4a/0x10000).
// @gow1 003ddf80 @gow2 00448250
u16 tone_note_to_pitch(s8 center_note, s8 center_fine, u16 note, s16 fine) {
    if (center_note >= 0) return note_to_pitch(u16(s16(center_note)), u16(s16(center_fine)), note, fine);
    u16 p = note_to_pitch(u16(s16(s8(-center_note))), u16(s16(center_fine)), note, fine);
    return u16((u32(p) * 0x10f4au) >> 16);   // 32-bit product (mullw): wraps for p above 0xf162
}

// @gow1 003de020 @gow2 004482f0
void kill_all_voices() {
    tick_lock();
    for (int i = 0; i < 6; i++) g_voices_kill.bits[i] = 0xffffffffu;
    tick_unlock();
}

// @gow1 003de070 @gow2 00448340
void queue_key_on(s32 v) {
    tick_lock();
    g_voices_key_on.bits[flag_word(v)] |= flag_bit(v);
    g_voices_key_off.bits[flag_word(v)] &= ~flag_bit(v);
    tick_unlock();
}

// @gow1 003de0e8 @gow2 004483b8
void key_off_voices(const VoiceFlags* voices, s32 call_back) {
    tick_lock();
    for (s32 v = 0; v < kNumVoices; v++) {
        u32 bit = flag_bit(v);
        if (!(voices->bits[flag_word(v)] & bit)) continue;
        Voice& vo = g_voices[v];
        if (vo.state == kVoiceFree) continue;
        g_voices_key_off.bits[flag_word(v)] |= bit;
        if (call_back && vo.callback) {
            vo.callback(v, vo.owner.get(), kVoiceKilled);
            vo.callback = nullptr;
        }
        g_voices_key_on.bits[flag_word(v)] &= ~bit;
    }
    tick_unlock();
}

// @gow1 003de260 @gow2 00448530
void release_voice(s32 v) {
    tick_lock();
    Voice& vo = g_voices[v];
    if (vo.state != kVoiceFree && vo.callback) vo.callback(v, vo.owner.get(), kVoiceKilled);
    vo.callback = nullptr;
    g_voices_key_on.bits[flag_word(v)] &= ~flag_bit(v);
    g_voices_key_off.bits[flag_word(v)] |= flag_bit(v);
    tick_unlock();
}

// @gow1 003de350 @gow2 00448620
void unlock_voices() { tick_unlock(); }

// Stops the voice in the synth, frees it and takes it out of the started-voice list (its next link is left).
// @gow1 003de378 @gow2 00448648 @gow1 003de438 @gow2 00448708
void free_voice(s32 v) {
    synth_voice_stop(v);
    Voice* vo = &g_voices[v];
    vo->owner = nullptr;
    vo->state = kVoiceFree;
    Voice* head = g_started_voices;
    if (head == vo) {
        g_started_voices = vo->next.get();
        return;
    }
    for (Voice* p = head; p; p = p->next) {
        if (p->next.get() == vo) {
            p->next = vo->next.get();
            return;
        }
    }
}

// Kills the allocated or started voices that were started for object (Voice::_50).
// @gow1 003de440 @gow2 00448710
void kill_voices_of(const void* object, s32 call_back) {
    tick_lock();
    for (s32 v = 0; v < kNumVoices; v++) {
        Voice& vo = g_voices[v];
        s32 state = vo.state;
        if (u32(state - 1) > 1) continue;   // only kVoicePlaying, kVoiceAllocated
        if (vo._50.get() != object) continue;
        if (call_back && state == kVoicePlaying && vo.callback) vo.callback(v, vo.owner.get(), kVoiceKilled);
        vo.callback = nullptr;
        u32 bit = flag_bit(v);
        s32 w = flag_word(v);
        g_voices_kill.bits[w] |= bit;
        g_voices_key_on.bits[w] &= ~bit;
        g_voices_released.bits[w] &= ~bit;
        g_voices_key_off.bits[w] &= ~bit;
        if (vo.priority != 0x7f) free_voice(v);
    }
    tick_unlock();
}

// @gow1 003de600 @gow2 004488d0
void kill_voices(const VoiceFlags* voices, s32 call_back) {
    tick_lock();
    for (int i = 0; i < 6; i++) {
        g_voices_kill.bits[i] |= u32(voices->bits[i]);
        g_voices_released.bits[i] &= ~u32(voices->bits[i]);
        g_voices_key_off.bits[i] &= ~u32(voices->bits[i]);
        g_voices_key_on.bits[i] &= ~u32(voices->bits[i]);
    }
    for (s32 v = 0; v < kNumVoices; v++) {
        if (!(voices->bits[flag_word(v)] & flag_bit(v))) continue;
        Voice& vo = g_voices[v];
        if (call_back && vo.state != kVoiceFree && vo.callback) vo.callback(v, vo.owner.get(), kVoiceKilled);
        vo.callback = nullptr;
        if (vo.priority != 0x7f) free_voice(v);
    }
    tick_unlock();
}

// A released voice fell silent (sound_tick; called with the tick lock held).
// @gow1 003de7e0 @gow2 00448ab0
void voice_ended(s32 v) {
    Voice& vo = g_voices[v];
    if (vo.callback) {
        vo.callback(v, vo.owner.get(), kVoiceEnded);
        vo.callback = nullptr;
    }
    if (vo.priority != 0x7f) free_voice(v);
    vo.callback = nullptr;
    g_voices_released.bits[flag_word(v)] &= ~flag_bit(v);
}

// @gow1 003de8c0 @gow2 00448b90
void unreserve_voice(s32 v) {
    free_voice(v);
    g_voices_reserved.bits[flag_word(v)] &= ~flag_bit(v);
}

// @gow1 003de920 @gow2 00448bf0
void init_voices() {
    g_pending_ticks = 0;
    for (s32 v = 0; v < kNumVoices; v++) {
        free_voice(v);
        g_voices[v].index = v;
        g_silent_ticks[v] = 0;
    }
    for (int i = 0; i < 6; i++) {
        g_voices_key_on.bits[i] = 0;
        g_voices_key_off.bits[i] = 0;
        g_voices_kill.bits[i] = 0;
        g_voices_keyed_on.bits[i] = 0;
        g_voices_released.bits[i] = 0;
        g_voices_949080.bits[i] = 0;
        g_voices_reserved.bits[i] = 0;
    }
    g_started_voices = nullptr;
    for (VoiceRange& r : g_voice_ranges) {
        r.last = 0xbf;
        r.first = 0;
    }
}

// @gow1 003dea70 @gow2 00448d40
void flush_kills() {
    tick_lock();
    for (s32 v = 0; v < kNumVoices; v++) {
        if (!(g_voices_kill.bits[flag_word(v)] & flag_bit(v))) continue;
        g_voices_keyed_on.bits[flag_word(v)] &= ~flag_bit(v);
        synth_voice_stop(v);
    }
    for (int i = 0; i < 6; i++) g_voices_kill.bits[i] = 0;
    tick_unlock();
}

// @gow1 003deb48 @gow2 00448e18
u32 voice_age(s32 v) {
    if (g_voices[v].state == kVoiceFree) return 0;
    return u32(get_tick()) - u32(g_voices[v].start_tick);
}

// Takes a voice of the range: a free one, else steals the lowest-priority (then oldest) voice that is
// neither reserved nor locked, if its priority is not above the caller's (and not above 0x7d).
// @gow1 003debb8 @gow2 00448e88 @gow1 003defa0 @gow2 00449270
s32 alloc_voice(s32 range, s32 priority, s32 locked) {
    if (range > 0x1f) range = 0x1f;
    s32 first = g_voice_ranges[range].first;
    s32 end = s32(g_voice_ranges[range].last) + 1;
    if (first < end) {
        for (s32 v = first; v < end; v++) {
            Voice& vo = g_voices[v];
            if (vo.state != kVoiceFree) continue;
            vo.state = kVoiceAllocated;
            u32 t = u32(get_tick());
            vo.vol_group = s8(range);
            vo.start_tick = t;
            vo.priority = u8(priority);
            vo.locked = locked ? 1u : 0u;
            g_silent_ticks[v] = 4;
            return v;
        }
    }
    s32 best = first;
    if (end > first + 1) {
        for (s32 c = first + 1; c < end; c++) {
            const Voice& cv = g_voices[c];
            if (cv.state == kVoiceReserved) continue;
            if (u32(cv.locked) & 1) continue;
            const Voice& bv = g_voices[best];
            if (cv.priority < bv.priority)
                best = c;
            else if (cv.priority == bv.priority && u32(cv.start_tick) < u32(bv.start_tick))
                best = c;
        }
    }
    Voice& vo = g_voices[best];
    if (u32(vo.locked) & 1) return -1;
    if (s32(vo.priority) > priority) return -1;
    if (vo.priority > 0x7d) return -1;
    if (vo.state == kVoiceReserved) return -1;
    if (vo.callback) vo.callback(best, vo.owner.get(), kVoiceStolen);
    vo.callback = nullptr;
    g_voices_released.bits[flag_word(best)] &= ~flag_bit(best);
    free_voice(best);
    vo.state = kVoiceAllocated;
    u32 t = u32(get_tick());
    vo.priority = u8(priority);
    vo.start_tick = t;
    vo.locked = locked ? 1u : 0u;
    vo.vol_group = s8(range);
    g_silent_ticks[best] = 4;
    return best;
}

// @gow1 003defa8 @gow2 00449278
s32 reserve_voice(s32 range, s32 priority) {
    if (range > 0x1f) range = 0x1f;
    s32 v = alloc_voice(range, priority, 0);
    if (v > -1) {
        g_voices[v].state = kVoiceReserved;
        g_voices_reserved.bits[flag_word(v)] |= flag_bit(v);
    }
    return v;
}

// Marks the voice started and appends it to the started-voice list (error 0x52 if it is already there).
// @gow1 003df038 @gow2 00449308
void link_started_voice(s32 v) {
    Voice* vo = &g_voices[v];
    if (vo->state == kVoiceFree || vo->state == kVoiceAllocated) vo->state = kVoicePlaying;
    vo->next = nullptr;
    vo->start_tick = u32(get_tick());
    Voice* p = g_started_voices;
    if (!p) {
        g_started_voices = vo;
        return;
    }
    if (p == vo) {
        report_error(0x52, 0, 0, 0, 0);
        return;
    }
    for (;;) {
        Voice* n = p->next;
        if (!n) {
            p->next = vo;
            return;
        }
        if (n == vo) {
            report_error(0x52, 0, 0, 0, 0);
            return;
        }
        p = n;
    }
}

// @gow1 003df158 @gow2 00449428
void start_voices(const VoiceFlags* voices) {
    tick_lock();
    for (s32 v = 0; v < kNumVoices; v++) {
        if (!(voices->bits[flag_word(v)] & flag_bit(v))) continue;
        link_started_voice(v);
        g_voices[v].start_tick = u32(get_tick());
    }
    for (int i = 0; i < 6; i++) {
        g_voices_key_on.bits[i] |= u32(voices->bits[i]);
        g_voices_key_off.bits[i] &= ~u32(voices->bits[i]);
    }
    tick_unlock();
}

// @gow1 003df280 @gow2 00449550
void resume_voices(const VoiceFlags* voices) {
    tick_lock();
    for (s32 v = 0; v < kNumVoices; v++)
        if (voices->bits[flag_word(v)] & flag_bit(v)) synth_update_voice_pitch(v);
    tick_unlock();
}

// @gow1 003df328 @gow2 004495f8
void resume_handler_voices(const Handler* owner) {
    VoiceFlags mine = {};
    tick_lock();
    bool any = false;
    for (s32 v = 0; v < kNumVoices; v++) {
        const Voice& vo = g_voices[v];
        if (vo.state == kVoiceFree || vo.owner.get() != owner) continue;
        mine.bits[flag_word(v)] |= flag_bit(v);
        any = true;
    }
    if (any) resume_voices(&mine);
    tick_unlock();
}

// @gow1 003df410 @gow2 004496e0
void pause_voices(const VoiceFlags* voices) {
    tick_lock();
    for (s32 v = 0; v < kNumVoices; v++)
        if (voices->bits[flag_word(v)] & flag_bit(v)) synth_silence_voice(v);
    tick_unlock();
}

// @gow1 003df4b8 @gow2 00449788
void pause_handler_voices(const Handler* owner) {
    VoiceFlags mine = {};
    tick_lock();
    bool any = false;
    for (s32 v = 0; v < kNumVoices; v++) {
        const Voice& vo = g_voices[v];
        if (vo.state == kVoiceFree || vo.owner.get() != owner) continue;
        mine.bits[flag_word(v)] |= flag_bit(v);
        any = true;
    }
    if (any) pause_voices(&mine);
    tick_unlock();
}

// @gow1 003df5a0 @gow2 00449870
void flush_key_offs() {
    tick_lock();
    for (s32 v = 0; v < kNumVoices; v++) {
        u32 bit = flag_bit(v);
        s32 w = flag_word(v);
        if (!(g_voices_key_off.bits[w] & bit)) continue;
        g_voices_keyed_on.bits[w] &= ~bit;
        g_voices_released.bits[w] |= bit;
        synth_voice_key_off(v);
    }
    for (int i = 0; i < 6; i++) g_voices_key_off.bits[i] = 0;
    tick_unlock();
}

// @gow1 003df690 @gow2 00449960
void flush_key_ons() {
    tick_lock();
    for (s32 v = 0; v < kNumVoices; v++) {
        u32 bit = flag_bit(v);
        s32 w = flag_word(v);
        if (!(g_voices_key_on.bits[w] & bit)) continue;
        g_voices_released.bits[w] &= ~bit;
        g_voices_keyed_on.bits[w] |= bit;
        synth_voice_key_off(v);   // key off first: a voice keyed on again restarts
        synth_voice_key_on(v);
    }
    for (int i = 0; i < 6; i++) g_voices_key_on.bits[i] = 0;
    tick_unlock();
}

// Hands the effect list's positions/ranges to the synth, except those the handler set itself
// (set_by_handler = Handler::flags_3d: bits 0..3 the positions, bit 4 the range).
// @gow1 003df7a0 @gow2 00449a70
void apply_voice_fx(s32 v, const VoiceFx* fx, u32 set_by_handler) {
    for (; fx->type != 0; fx = reinterpret_cast<const VoiceFx*>(reinterpret_cast<const u8*>(fx) + s32(fx->size))) {
        if (fx->type == 1) {
            s32 index = u16(fx->index);
            if (ppc_slw(1, index) & set_by_handler) continue;
            Handler::Vec3Param pos;
            pos.mode = u32(fx->mode);
            pos.x = f32(fx->c);
            pos.y = f32(fx->a);
            pos.z = f32(fx->b);
            synth_set_voice_filter_band(v, index, reinterpret_cast<const SynthFilter*>(&pos));
        } else if (fx->type == 2) {
            if (set_by_handler & 0x10) continue;
            struct {
                be<f32> range[2];
                be<u32> mode;
            } range;
            range.range[0] = f32(fx->a);
            range.range[1] = f32(fx->b);
            range.mode = u32(fx->range_mode);
            synth_set_voice_gain_params(v, reinterpret_cast<const SynthGainParams*>(&range));
        }
    }
}

// Starts an allocated voice: its tone's sample, pitch, the owner's 3D parameters and the envelope go to
// the synth, then the voice is queued for key-on and linked into the started-voice list.
// Noise voices (noise != 0) only get a noise clock from the center note and the pitch bend.
// @gow1 003df8e8 @gow2 00449bb8
void start_voice(s32 v, s32 noise, const VoiceFx* fx) {
    tick_lock();
    Voice& vo = g_voices[v];
    if (noise) {
        s32 n = s32(vo.tone->center_note) + (s32(s16(vo._48)) << 5) / 0x7fff;
        if (n < 0)
            n = 0;
        else if (n > 0x3f)
            n = 0x3f;
        synth_voice_setting_nop(v, n);
    } else {
        u16 flags = vo.flags;
        u32 pcm = (flags >> 7) & 1;
        u32 looped = (flags >> 6) & 1;
        const Tone* t = vo.tone;
        u32 size = t->vag_size;
        u32 data = t->vag;
        u32 loop;
        vag_loop_info(s32(looped), s32(pcm), &data, &size, &loop);
        synth_start_voice_bank_sample(v, data, size, pcm, loop);
        s32 note, fine;
        tone_pitch(vo.tone, s16(vo._48), s16(vo.detune), vo.note, vo.fine, &note, &fine);
        u16 pitch = tone_note_to_pitch(vo.tone->center_note, vo.tone->center_fine, u16(note), s16(fine));
        synth_set_voice_pitch(v, pitch);
        synth_set_voice_filter(v, reinterpret_cast<const SynthFilter*>(&vo.owner->_8c));
        Handler* o = vo.owner;
        if (vo.owner->flags_3d & 1) synth_set_voice_filter_band(v, 0, reinterpret_cast<const SynthFilter*>(&o->vec[0]));
        if (vo.owner->flags_3d & 2) synth_set_voice_filter_band(v, 1, reinterpret_cast<const SynthFilter*>(&o->vec[1]));
        if (vo.owner->flags_3d & 4) synth_set_voice_filter_band(v, 2, reinterpret_cast<const SynthFilter*>(&o->vec[2]));
        if (vo.owner->flags_3d & 8) synth_set_voice_filter_band(v, 3, reinterpret_cast<const SynthFilter*>(&o->vec[3]));
        if (vo.owner->flags_3d & 0x10) synth_set_voice_gain_params(v, reinterpret_cast<const SynthGainParams*>(vo.owner->range));
        if (fx) apply_voice_fx(v, fx, vo.owner->flags_3d);
    }
    synth_set_voice_adsr(v, vo.tone->adsr1, vo.tone->adsr2);
    update_voice_volume(v, 1);
    g_voices_key_on.bits[flag_word(v)] |= flag_bit(v);
    g_voices_kill.bits[flag_word(v)] &= ~flag_bit(v);
    g_voices_key_off.bits[flag_word(v)] &= ~flag_bit(v);
    link_started_voice(v);
    tick_unlock();
}

}  // namespace gowc::snd
