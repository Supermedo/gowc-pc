// SCREAM (989 Sound) core: starting and stopping sounds, the tone/LFO/stream/child-sound grains and the
// stream track volumes (GOW1 0x3e4e20..0x3e8000).
#include "gow1/scream/play.h"
#include "gow1/scream/grain.h"
#include "gow1/scream/handler.h"
#include "gow1/scream/lfo.h"
#include "gow1/scream/plugin.h"
#include "gow1/scream/sfx.h"
#include "gow1/scream/sound_api.h"
#include "gow1/scream/voice.h"
#include "gow1/scream/volume.h"

#include <cmath>
#include <cstdio>
#include <cstring>

// other parts of the SCREAM core (relinked by the coordinator)
extern "C" {
}

namespace gowc::snd {

namespace {

// grain data of the Stream grain (type 45)
struct StreamGrainData {
    u8 _00;                   // 0x00
    s8 vol;                   // 0x01 0..127; -1..-4 registers, -5 random, <= -6 globals
    u8 _unk_02[2];            // 0x02
    be<s16> pan;              // 0x04 0..359 (+ the sound's pan); -1..-4 registers, -5 random, -6..-19999
                              //      globals, <= -20000 passed as is
    u8 _unk_06[4];            // 0x06
    be<u16> _0a;              // 0x0a -> StreamParams::_a4
    be<u16> _0c;              // 0x0c -> StreamParams::_a6
    be<u16> flags;            // 0x0e 0x100: chunks follow at 0x24
    bep<char> name;           // 0x10 file name
    be<u32> type;             // 0x14 bits 1-3: 8 = queue behind the sound's stream, 2/4/6 (or bit 0) = sync to
                              //      it; 0x10 -> StreamParams flags 0x08000080
    be<u32> _18;              // 0x18 -> StreamParams::_e4
    be<u32> _1c;              // 0x1c -> StreamParams::_d0
    be<u32> root;             // 0x20 g_user_data index of the directory (> 15: set to 0 in the bank data)
};
GOWC_SIZE(StreamGrainData, 0x24);

// a chunk after StreamGrainData (flags 0x100); type 0 ends the list
struct StreamChunk {
    be<u32> type;             // 0x00 1 = 3D vector, 2 = range, 3 = track levels
    be<u32> size;             // 0x04 to the next chunk
    union {
        struct {
            u8 _08[2];
            be<u16> index;    // 0x0a Handler::vec[index] (0..3)
            be<f32> y, z, x;  // 0x0c
            be<u32> mode;     // 0x18
        } vec;
        struct {
            be<u32> mode;     // 0x08
            be<f32> range[2]; // 0x0c
        } range;
        struct {
            u8 _08[2];
            u8 count;         // 0x0a levels given (up to 8)
            u8 _0b;
            s8 levels[8];     // 0x0c 0..127; -1..-4 registers, -5 = 0, <= -6 globals
        } tracks;
    };
};

// grain data of the LFO grain (type 4)
struct LFOGrainData {
    u8 index;                 // 0x00 h->lfo[index]
    u8 target;                // 0x01 0 = stop the LFO
    u8 _02;                   // 0x02 -> LFOTracker::_03
    u8 wave;                  // 0x03 -> LFOTracker::_00
    be<u16> _04;              // 0x04 -> LFOTracker::_18 for wave 2
    be<u16> _06;              // 0x06 -> LFOTracker::_06, _08
    be<u16> _08;              // 0x08 low byte -> LFOTracker::_04 (2 = random start phase)
    be<u16> phase;            // 0x0a start phase
    be<u32> _0c;              // 0x0c -> LFOTracker::_10, _14
};
GOWC_SIZE(LFOGrainData, 0x10);

// grain data of the Branch To Child Sound grain (type 8)
struct BranchGrainData {
    u8 _unk_00[9];            // 0x00
    s8 keep_voices;           // 0x09 0: silence the sound's voices first
    u8 _unk_0a[2];            // 0x0a
    be<s32> index;            // 0x0c sound in the block; < 0: by name
    char name[16];            // 0x10
};
GOWC_SIZE(BranchGrainData, 0x20);

// grain data of the Start Child Sound grain (type 5)
struct ChildGrainData {
    be<s32> vol;              // 0x00 0..127 (128..255 are fixed up to -128..-1); -1..-4 registers, -5 random,
                              //      <= -6 globals
    be<s32> pan;              // 0x04 degrees; -1..-4 registers, -5 random, <= -6 globals
    u8 type;                  // 0x08 bits 0-3 volume mode, bits 4-6 pan mode, bit 7 use this sound's volume group
    u8 _unk_09[3];            // 0x09
    be<s32> index;            // 0x0c sound in the block; < 0: by name
    char name[16];            // 0x10
};
GOWC_SIZE(ChildGrainData, 0x20);

// grain data of the Plugin grain (type 7)
struct PluginGrainData {
    be<u32> id;               // 0x00
    be<s32> op;               // 0x04
    u8 data[1];               // 0x08 passed to the plugin
};

}  // namespace

// @gow1 003e4e20 @gow2 0044f0f0
s32 grain_stream(SoundHandler* h, SFX* sfx, Grain* g) {
    grain_debug_name(h, "Stream");
    if (!g_8126ac || !g_8126b0 || !g_8126b4) {
        report_error(0x8c, h->handle, 0, 0, 0);
        return 0;
    }
    if (h->flags & 0x20) return 0;
    h->flags |= 0x10;

    auto* d = reinterpret_cast<StreamGrainData*>(grain_data(h, g));
    StreamParams p;
    g_8126b0(&p);
    u32 flags = u32(p.flags) | 0x80000000;
    p.queue_handle = 0;
    p.sync_handle = 0;
    p.flags = flags;

    // a stream already playing under this sound (the handle test is only bit 26, true for kinds 4 and 5)
    u32 type = u32(d->type) & 0xe;
    if (type == 8) {
        for (Handler* c = h->first_child; c; c = c->next_sibling) {
            u32 ch = c->handle;
            if (ch & 0x04000000) {
                p.queue_handle = ch;
                p._fc = 4;
                p._100 = 1;
            }
        }
    } else if (type == 2 || type == 4 || type == 6 || (d->type & 1)) {
        for (Handler* c = h->first_child; c; c = c->next_sibling) {
            u32 ch = c->handle;
            if (ch & 0x04000000) p.sync_handle = ch;
        }
        if (p.sync_handle != 0) {
            u32 t = d->type;
            if ((t & 0xe) == 2) {
                flags |= 0x10;
                p.flags = flags;
                t = d->type;
            }
            if (t & 1) {
                flags |= 0x40;
                p.flags = flags;
            }
        }
    }
    if (d->type & 0x10) {
        flags |= 0x80 | 0x08000000;
        p.flags = flags;
    }

    p.mask = 0x80001fda;
    p.vol_base = h->vol_base;
    s32 vol = d->vol;
    s32 v;
    if (vol >= 0) {
        v = vol * h->sound_vol;
    } else if (vol > -5) {
        v = h->regs[-vol - 1] * h->sound_vol;
    } else if (vol == -5) {
        v = (rand16() & 0x7f) * h->sound_vol;
    } else {
        v = g_global_regs[-6 - vol] * h->sound_vol;
    }
    p.vol = s16(v / 127);

    s16 pan = d->pan;
    flags |= 0x20000000;
    p.pan_base = h->pan_base;
    p.flags = flags;
    if (pan >= -19999 && pan <= -1) {
        if (pan > -5) {
            p.pan = s16(h->regs[-pan - 1] * 360 / 127);
        } else if (pan == -5) {
            p.pan = s16(rand16() % 360);
        } else {
            p.pan = s16(g_global_regs[-6 - pan] * 360 / 127);   // no bounds check: pan -70.. reads past the 64
        }
    } else if (pan <= -20000) {
        p.pan = pan;
    } else {
        s16 a = s16(pan + h->sound_pan);
        p.pan = a;
        if (a < 0) {
            do a = s16(a + 360); while (a < 0);
            p.pan = a;
        }
        a = p.pan;
        if (a > 359) {
            do a = s16(a - 360); while (a > 359);
            p.pan = a;
        }
    }
    flags |= 0x10000000;
    p.flags = flags;
    debug_print("  volume: %i\n", s32(s16(p.vol)));
    debug_print("  pan: %i\n", s32(s16(p.pan)));

    p.vol_group = sfx->vol_group;
    p._14 = h->_8c;
    p._18[0] = h->_90[0];
    p._18[1] = h->_90[1];
    p._18[2] = h->_90[2];
    p.fx_send = h->fx_send;
    for (int i = 0; i < 8; i++) p.fx_gains[i] = h->fx_gains[i];
    p.vol_scale = h->vol_scale;
    p._50 = h->_1e;
    p.pitch_mod = h->pitch_mod;
    p._54 = h->_18;
    p._56 = h->_1a;

    // chunks: set the sound's 3D vectors/range (only those not set yet) and the track levels
    u32 f3d = h->flags_3d;
    auto* c = (d->flags & 0x100) ? reinterpret_cast<StreamChunk*>(reinterpret_cast<u8*>(d) + 0x24) : nullptr;
    if (c && c->type != 0) {
        for (; c->type != 0; c = reinterpret_cast<StreamChunk*>(reinterpret_cast<u8*>(c) + u32(c->size))) {
            u32 ct = c->type;
            if (ct == 2) {
                if (!(f3d & 0x10)) {
                    f3d |= 0x10;
                    h->range_mode = c->range.mode;
                    h->flags_3d = f3d;
                    h->range[0] = c->range.range[0];
                    h->range[1] = c->range.range[1];
                }
            } else if (ct == 3) {
                flags |= 8;
                p.flags = flags;
                for (s32 i = 0; i < 8 && i < c->tracks.count; i++) {
                    s32 l = c->tracks.levels[i];
                    float f;
                    if (l > -1) {
                        f = float(l) / 127.0f;
                    } else if (l > -5) {
                        f = float(h->regs[-l - 1]) / 127.0f;
                    } else if (l == -5) {
                        f = 0.0f;
                    } else {
                        f = float(g_global_regs[-6 - l]) / 127.0f;
                    }
                    p.levels[i] = f;
                }
            } else if (ct == 1) {
                u32 n = c->vec.index;
                if (n <= 3 && !(f3d & (1u << n))) {
                    f3d |= 1u << n;
                    h->vec[n].x = c->vec.x;
                    h->vec[n].y = c->vec.y;
                    h->vec[n].mode = c->vec.mode;
                    h->vec[n].z = c->vec.z;
                    h->flags_3d = f3d;
                }
            }
        }
    }
    static const u32 kVecMask[4] = {0x2000, 0x4000, 0x8000, 0x10000};
    for (int n = 0; n < 4; n++) {
        if (f3d & (1u << n)) {
            p.mask = p.mask | kVecMask[n];
            p.vec[n] = h->vec[n];
        }
    }
    if (f3d & 0x10) {
        p.mask = p.mask | 0x20000;
        p.range[0] = h->range[0];
        p.range[1] = h->range[1];
        p.range_mode = h->range_mode;
    }
    p.flags = flags | 0x40000000;
    p._a4 = d->_0a;
    p._a6 = d->_0c;

    u32 root = d->root;
    if (root > 15) {
        root = 0;
        d->root = 0;
    }
    char filename[0x80];
    if (g_user_data[root] != 0) {
        std::sprintf(filename, "%s/%s", ptr<char>(g_user_data[root]), d->name.get());
    } else {
        std::sprintf(filename, "%s/%s", g_stream_root, d->name.get());
    }
    debug_print("  filename: %s\n", filename);
    p._e4 = d->_18;
    p.filename = filename;   // a stack buffer: the port's stacks must be below 4 GB like the PS3's
    p._d0 = d->_1c;
    u32 stream = g_8126ac(&p);
    if (stream != 0) attach_child(h, stream);
    return 0;
}

// Replaces the sound's script with another sound of the block (or, by name, of any block) and goes on with it.
// @gow1 003e5838 @gow2 0044fb08
s32 grain_branch_to_child(SoundHandler* h, SFX*, Grain* g) {
    SFXBlock* block = h->block;
    SoundHandler* other = nullptr;
    grain_debug_name(h, "Branch To Child Sound");
    auto* d = reinterpret_cast<BranchGrainData*>(grain_data(h, g));
    s32 index = d->index;
    if (index > -1) {
        debug_print("  by index: %i\n", index);
    } else {
        const char* name = d->name;
        debug_print("  by name: %.16s\n", name);
        SFXBlock* found = nullptr;
        index = find_sound_by_name(found, name, &found);
        if (index < 0 || !found) {
            index = find_sound_by_name(h->block, name, &found);
            if (index < 0) {
                if (!g_quiet) print("SCREAM: Didn't find child sound named -> %s\n", name);
                return -1;
            }
        }
        block = found;
    }
    if (index < 0 || index >= block->num_sounds) {
        print("SCREAM: snd_SFX_GRAIN_TYPE_BRANCH invalid sound index %d\n", index);
        return -1;
    }
    if (d->keep_voices == 0) {
        kill_voices(&h->voices, 0);
        h->voices.bits[5] = 0;
        h->voices.bits[0] = 0;
        h->voices.bits[1] = 0;
        h->voices.bits[2] = 0;
        h->voices.bits[3] = 0;
        h->voices.bits[4] = 0;
    }
    SFX* s = &block->sounds[index];
    if (s->flags & 8) {
        // instance limit: may stop an older instance (not this one)
        if (check_instance_limit(s, h->vol_base, 0, &other) == 0) return -1;
        if (other && other != h) stop_handler(other, 1, 0, 1);
    }
    u8 num_grains = u8(s->num_grains);
    s->flags = u16(s->flags | 0x4000);
    if (num_grains == 0) return -1;
    h->data = addr_of(s);
    h->sound_vol = s->vol;
    h->sound_pan = s->pan;
    h->vol_group = s->vol_group;
    Grain* grains = s->grains;
    h->block = block;
    h->next_grain = -1;
    h->cycle_skip = 0;
    h->cycle_active = 0;
    h->countdown = s16(s32(grains[0].delay));
    h->cycle_left = 0;
    return 0;
}

// Plays a tone (grain data = a Tone) on a new voice of the sound.
// @gow1 003e60f8 @gow2 004503c8
s32 grain_tone(SoundHandler* h, SFX* sfx, Grain* g) {
    auto* t = reinterpret_cast<Tone*>(grain_data(h, g));
    if (t->flags & 8) {
        grain_debug_name(h, "Noise");
    } else {
        grain_debug_name(h, "Waveform");
    }
    if (h->flags & 0x20) return 0;
    h->flags |= 0x10;

    void* extra = nullptr;   // flags 0x100: more data follows the tone
    if (t->flags & 0x100) extra = reinterpret_cast<u8*>(t) + 0x18;
    s8 priority = tone_priority(h, t);
    tick_lock();
    u16 tf = t->flags;
    s32 voice;
    if (tf & 8) {
        voice = alloc_voice(sfx->vol_group, priority, tf & 0x20);   // noise: the SFX's volume group
    } else {
        voice = alloc_voice(h->vol_group, priority, tf & 0x20);
    }
    if (voice == -1) {
        tick_unlock();
        return 0;
    }

    Voice& v = g_voices[voice];
    u16 vflags = t->flags;
    v.callback = sound_voice_callback;
    h->voices.bits[voice / 32] = h->voices.bits[voice / 32] | 1u << (voice - voice / 32 * 32);
    v.owner = h;
    v.tone = t;
    v._50 = h->block.get();
    v.flags = vflags;

    s8 tv = t->vol;
    if (tv >= 0) {
        v.tone_vol = tv;
    } else {
        if (tv > -5) {
            v.tone_vol = h->regs[-tv - 1];
        } else if (tv == -5) {
            v.tone_vol = s8(rand16() & 0x7f);
        } else {
            v.tone_vol = g_global_regs[-6 - tv];
        }
        if (v.tone_vol < 0) v.tone_vol = 0;
    }

    s16 tp = t->pan;
    if (tp <= -20000) {
        v.tone_pan = tp;
    } else if (h->pan <= -20000) {
        v.tone_pan = h->pan;
    } else {
        if (tp >= 0) {
            v.tone_pan = tp;
        } else {
            if (tp > -5) {
                v.tone_pan = s16(h->regs[-tp - 1] * 360 / 127);
            } else if (tp == -5) {
                v.tone_pan = s16(rand16() % 360);
            } else {
                v.tone_pan = s16(g_global_regs[-6 - tp] * 360 / 127);
            }
            s16 a = v.tone_pan;
            if (a < 0) {
                do a = s16(a + 360); while (a < 0);
                v.tone_pan = a;
            }
        }
        s16 a = v.tone_pan;
        if (a > 359) {
            do a = s16(a - 360); while (a > 359);
            v.tone_pan = a;
        }
    }

    v.note = s8(h->note);
    v.fine = s8(h->fine);
    v._48 = h->pitch_bend;
    v.priority = u8(priority);
    v.detune = h->pitch_mod;
    v.vol_group = h->vol_group;
    s32 pan;
    if (ptr<SFX>(h->data)->flags & 4) {
        pan = pan_by_distance(v.tone_pan, s32(float(s16(h->vol_base)) * float(h->vol_scale)));
    } else {
        pan = v.tone_pan;
    }
    debug_print("  volume: %i\n", s32(v.tone_vol));
    debug_print("  pan: %i\n", pan);
    compute_volume_pan(h->sound_vol + h->vol_mod, h->sound_pan, v.tone_vol, pan, h->pan_mod, &v.vol, 3);
    start_voice(voice, t->flags >> 3 & 1, static_cast<const VoiceFx*>(extra));
    tick_unlock();
    return 0;
}

// @gow1 003e5b48 @gow2 0044fe18
s32 grain_silence_voices(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "Silence Voices");
    kill_voices(&h->voices, 0);
    h->voices.bits[5] = 0;
    h->voices.bits[0] = 0;
    h->voices.bits[1] = 0;
    h->voices.bits[2] = 0;
    h->voices.bits[3] = 0;
    h->voices.bits[4] = 0;
    return 0;
}

// @gow1 003e5bb8 @gow2 0044fe88
s32 grain_plugin(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Plugin");
    auto* d = reinterpret_cast<PluginGrainData*>(grain_data(h, g));
    // the plugin's function gets the sound's handle, the grain's data after the two words, and the handler
    return plugin_call5(d->id, d->op, u32(h->handle), addr_of(d->data), addr_of(h), 0, 0);
}

// @gow1 003e5c50 @gow2 0044ff20
s32 grain_key_off_voices(SoundHandler* h, SFX*, Grain*) {
    grain_debug_name(h, "Key Off Voices");
    key_off_voices(&h->voices, 0);
    return 0;
}

// Stops a sound's script. Without `immediate`, a sound with a marker grain runs its release part (the
// grains after the marker) right away; one without keys its voices off. Returns nonzero while the sound
// still has voices or children.
// @gow1 003e5ca0 @gow2 0044ff70
s32 stop_sound_script(SoundHandler* h, s32 immediate, s32 mark_stopping) {
    s32 marker = find_on_stop_marker(h);
    s32 steps = g_8126a8;
    if (mark_stopping) h->flags |= 0x20;

    if (marker != -1 && immediate == 0) {
        tick_lock();
        h->next_grain = s16(marker + 1);
        key_off_voices(&h->voices, 0);
        h->flags &= 0xaf;
        g_8126a0 = immediate;
        while (h->next_grain != -1) {
            s32 mode = g_8126a4;
            if (mode != 0 && (mode != 1 || steps <= 0)) break;
            s32 r = do_grain(h);
            steps -= (g_8126a4 != 0);
            if (r != 0) break;
        }
        tick_unlock();
        if (has_voices(h)) return 1;
        remove_handler_lfos(h);
        return h->first_child != nullptr;
    }

    tick_lock();
    h->next_grain = -1;
    s32 ret;
    if (!has_voices(h)) {
        remove_handler_lfos(h);
        ret = h->first_child ? 1 : 0;
    } else if (immediate == 0) {
        key_off_voices(&h->voices, 0);
        ret = 1;
    } else {
        ret = 0;
    }
    tick_unlock();
    return ret;
}

// @gow1 003e5ed0 @gow2 004501a0
void key_off_sound(u32 handle) {
    tick_lock();
    auto* h = static_cast<SoundHandler*>(get_handler(handle));
    if (h) {
        for (Handler* c = h->first_child; c; c = c->next_sibling) key_off_sound(c->handle);
        tick_lock();
        key_off_voices(&h->voices, 1);
        tick_unlock();
        h->next_grain = -1;
    }
    tick_unlock();
}

// @gow1 003e5f80 @gow2 00450250
s32 grain_lfo(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "LFO");
    auto* d = reinterpret_cast<LFOGrainData*>(grain_data(h, g));
    LFOTracker* l = &h->lfo[d->index];
    u8 target = d->target;
    l->_02 = target;
    if (target == 0) {
        lfo_remove(l);
        l->_00 = 0;
        return 0;
    }
    u8 wave = d->wave;
    l->_00 = wave;
    l->_02 = d->target;
    l->_03 = d->_02;
    l->_04 = u8(d->_08);
    l->_06 = d->_06;
    l->_08 = d->_06;
    l->_10 = d->_0c;
    l->_18 = 0;
    l->_14 = d->_0c;
    l->_24 = 0;
    if (wave == 2) {
        l->_1c = 0;
        l->_18 = d->_04;
    } else {
        l->_1c = 0;
    }
    if (l->_04 & 2) {
        l->_0c = (u32(rand16()) << 16) & 0x07ff0000;
    } else {
        l->_0c = u32(d->phase) << 16;
    }
    lfo_start(l);
    return 0;
}

// Starts sound `index` of the block at one grain and runs only that grain now (no callers in GOW1).
// `fx` = fx_send, fx_gains[8], vol_scale (as in PlayParams +0x24). Returns the handle while the sound
// still plays, else 0.
// @gow1 003e6688 @gow2 00450958
u32 start_sound_at_grain(SFXBlock* block, u32 index, s16 grain, const be<f32>* fx) {
    SFX* s = &block->sounds[index];
    if (s->num_grains == 0) return 0;
    tick_lock();
    SoundHandler* h = alloc_sound_handler(nullptr, 0, 0);
    if (!h) {
        tick_unlock();
        return 0;
    }
    h->data = addr_of(s);
    h->start_tick = get_tick();
    tick_unlock();
    h->sound_vol = s->vol;
    h->flags = 0;
    h->sound_pan = s->pan;
    h->base_18 = 0x400;
    h->_14 = 0;
    h->vol = 0x400;
    h->pan = 0;
    h->_1e = 0;
    h->vol_base = 0x400;
    h->base_1a = 0;
    h->pan_base = 0;
    h->base_1e = 0;
    h->vol_mod = 0;
    h->pan_mod = 0;
    h->mod_1e = 0;
    h->pitch_mod = 0;
    h->pitch_bend = 0;
    h->pb_base = 0;
    h->pb_mod = 0;
    h->effects = nullptr;
    h->fine = 0;
    h->vol_group = s->vol_group;
    h->note = 60;
    h->_8c = 0;
    h->next_grain = grain;
    h->block = block;
    h->countdown = 0;
    h->fx_send = fx[0];
    for (int i = 0; i < 8; i++) h->fx_gains[i] = fx[1 + i];
    h->vol_scale = fx[9];
    do_grain(h);
    h->next_grain = -1;
    if (h->countdown == 0) {
        if (g_8126a4 == 0 && !has_voices(h) && !h->first_child) {
            free_handler(h, 0);
            return 0;
        }
    }
    activate_handler(h);
    return h->handle;
}

// Grain debug output when a sound or stream starts.
// @gow1 003e68f8 @gow2 00450bc8
void print_handle_started(Handler* hd) {
    if (g_grain_debug == 0) return;
    u32 handle = hd->handle;
    u32 kind = handle >> 24 & 0x1f;
    if (kind == 5) {
        auto* h = static_cast<SoundHandler*>(hd);
        SFXBlock* b = h->block;
        u32 index = (u32(h->sfx.addr) - u32(b->sounds.addr)) / 12;
        if (!(b->flags & 0x100)) {
            print("handle %x started (index %i in bank at %p)\n", handle, index, static_cast<void*>(b));
            return;
        }
        char bank[17] = "";
        char name[17] = "";
        BlockNames* names = b->names;
        SoundName* sn = names->sounds;
        std::snprintf(bank, 16, "%s", names->name);   // name[8] is not terminated: runs into the next field
        for (s32 empty = 0x20;; sn++) {
            if (*reinterpret_cast<const be<u32>*>(sn->name) == 0) {   // empty slot
                if (--empty == 0) break;
            } else if (sn->index == s32(index)) {
                std::snprintf(name, 16, "%s", sn->name);
                break;
            }
        }
        name[16] = 0;
        bank[16] = 0;
        print("handle %x started (\"%s\" (%i) from bank \"%s\")\n", u32(hd->handle), name, index, bank);
    } else if (kind == 4) {
        print("handle %x started (stream)\n", handle);
    }
}

// Starts sound `index` of the block. vol_group -1 = the SFX's own; vol/pan are the sound's (Handler::sound_vol,
// sound_pan); p gives the rest (PlayParams::mask). Runs the script's first grains (all grains up to the first
// delay unless grain stepping is on). Returns the handle, or 0 if the sound is done or could not start.
// @gow1 003e6af0 @gow2 00450dc0
u32 play_sound(SFXBlock* block, s32 index, s8 vol_group, s16 vol, s16 pan, const PlayParams* p) {
    s32 steps = g_8126a8;
    if (index < 0 || index >= block->num_sounds) return 0;
    SFX* s = &block->sounds[index];
    u8 num_grains = u8(s->num_grains);
    u16 sflags = u16(s->flags | 0x4000);
    s->flags = sflags;
    if (num_grains == 0) return 0;

    u32 m = p->mask;
    s32 v = (m & 8) ? s32(p->vol) : 0x400;
    s16 v18 = (m & 0x100) ? s16(p->_54) : s16(0x400);
    s16 v1a = (m & 0x200) ? s16(p->_56) : s16(0);
    s32 pn = (m & 0x10) ? s32(p->pan) : -1;
    s16 v1e = (m & 0x40) ? s16(s32(p->_50)) : s16(0);
    s16 pm = (m & 2) ? s16(p->pitch_mod) : s16(0);
    s16 pb = (m & 4) ? s16(p->pitch_bend) : s16(0);
    if (v == 0x7fffffff) v = 0x400;
    if (pn == -1 || pn == -2) pn = 0;
    if (sflags & 2) stop_sounds_of(addr_of(s), 0, 1);

    tick_lock();
    SoundHandler* h = alloc_sound_handler(s, v, s32(u32(p->mask)) >= 0 ? 1 : 0);
    if (!h) {
        tick_unlock();
        return 0;
    }
    h->sfx = s;
    h->data = addr_of(s);
    h->start_tick = get_tick();
    remove_handler_lfos(h);
    h->_0e = 0x400;
    h->sound_vol = vol;
    h->sound_pan = pan;
    h->_14 = 0;
    h->vol = s16(v);
    h->pan = s16(pn);
    h->_1e = v1e;
    h->flags = 0;
    h->effects = nullptr;
    h->_10 = 0;
    h->_18 = v18;
    h->_1a = v1a;
    h->pitch_mod = pm;
    h->vol_group = vol_group == -1 ? s->vol_group : vol_group;
    h->fine = 0;
    h->note = 60;
    for (int i = 0; i < 6; i++) h->voices.bits[i] = 0;
    Grain* grains = s->grains;
    h->vol_base = s16(v);
    h->base_18 = v18;
    h->base_1a = v1a;
    h->pan_base = s16(pn);
    h->base_1e = v1e;
    h->pb_base = pb;
    h->pm_base = pm;
    h->countdown = s16(s32(grains[0].delay));
    h->next_grain = 0;
    h->pitch_bend = pb;
    h->vol_mod = 0;
    h->mod_18 = 0;
    h->mod_1a = 0;
    h->pan_mod = 0;
    h->mod_1e = 0;
    h->pb_mod = 0;
    h->pm_mod = 0;
    if (p->mask & 1) {
        for (int i = 0; i < 4; i++) h->regs[i] = p->regs[i];
    } else {
        for (int i = 0; i < 4; i++) h->regs[i] = 0;
    }

    h->flags_3d = 0;
    m = p->mask;
    if (m & 0x1e000) {
        if (m & 0x2000) {
            h->vec[0] = p->vec[0];
            h->flags_3d = 1;
        }
        if (m & 0x4000) {
            h->vec[1] = p->vec[1];
            h->flags_3d = h->flags_3d | 2;
        }
        if (m & 0x8000) {
            h->vec[2] = p->vec[2];
            h->flags_3d = h->flags_3d | 4;
        }
        if (m & 0x10000) {
            h->vec[3] = p->vec[3];
            h->flags_3d = h->flags_3d | 8;
        }
        m = p->mask;
    }
    if (m & 0x20000) {
        h->range[0] = p->range[0];
        h->range[1] = p->range[1];
        h->range_mode = p->range_mode;
        h->flags_3d = h->flags_3d | 0x10;
        m = p->mask;
    }
    if (m & 0x80) {
        h->_8c = p->_14[0];
        std::memcpy(h->_90, &p->_14[1], sizeof(h->_90));   // three floats
    } else {
        h->_8c = 0;
    }
    m = p->mask;
    if (m & 0x10000000) {
        h->fx_send = p->fx_send;
        for (int i = 0; i < 8; i++) h->fx_gains[i] = p->fx_gains[i];
        h->vol_scale = p->vol_scale;
    }
    if (m & 0x400) {
        h->vol_scale = p->vol_scale;
    } else {
        h->vol_scale = 1.0f;
    }
    if (!(m & 0x10000000)) {
        h->fx_send = (m & 0x800) ? float(p->fx_send) : 0.0f;
        if (m & 0x1000) {
            for (int i = 0; i < 8; i++) h->fx_gains[i] = p->fx_gains[i];
        } else {
            for (int i = 0; i < 8; i++) h->fx_gains[i] = 0.0f;
        }
    }
    h->cycle_active = 0;
    h->cycle_skip = 0;
    h->block = block;
    h->cycle_left = 0;
    for (int i = 0; i < 4; i++) {
        LFOTracker& l = h->lfo[i];
        l._00 = 0;
        l._0c = 0;
        l._02 = 0;
        l._04 = 0;
        l._05 = 0;
        l.handler = h;
    }
    h->flags &= 0xaf;
    g_8126a0 = 0;
    print_handle_started(h);

    s32 r = 0;
    bool stop;
    for (;;) {
        if (h->next_grain == -1) {
            activate_handler(h);
            stop = false;
            break;
        }
        s32 mode = g_8126a4;
        if (mode == 0) {
            if (h->countdown != 0) {
                activate_handler(h);
                stop = r != 0;
                break;
            }
        } else if (mode != 1 || steps <= 0) {
            activate_handler(h);
            stop = false;
            break;
        }
        r = do_grain(h);
        steps -= (g_8126a4 != 0);
        if (r != 0) {
            activate_handler(h);
            stop = true;
            break;
        }
    }
    if (!stop) {
        if (g_8126a4 != 0 || h->countdown != 0 || has_voices(h) || h->first_child) {
            tick_unlock();
            return h->handle;
        }
    }
    stop_handler(h, 1, 0, 0);
    tick_unlock();
    return 0;
}

// Starts another sound of the block (or, by name, of any block) as a child of this one, with this sound's
// current parameters.
// @gow1 003e7308 @gow2 004515d8
s32 grain_start_child_sound(SoundHandler* h, SFX*, Grain* g) {
    grain_debug_name(h, "Start Child Sound");
    if (h->flags & 0x20) return 0;
    SFXBlock* block = h->block;
    auto* d = reinterpret_cast<ChildGrainData*>(grain_data(h, g));
    if (h->sound_vol == 0) {
        u32 mode = d->type & 0xf;
        if (mode == 0 || mode == 2) return 0;   // the child would be silent
    }
    s32 index = d->index;
    if (index > -1) {
        debug_print("  by index: %i\n", index);   // not range-checked
    } else {
        const char* name = d->name;
        SFXBlock* found = nullptr;
        index = find_sound_by_name(nullptr, name, &found);
        debug_print("  by name: %.16s\n", name);
        if (index < 0 || !found) {
            index = find_sound_by_name(h->block, name, &found);
            if (index < 0) {
                if (!g_quiet) print("SCREAM: Didn't find child sound named -> %s\n", name);
                return 0;
            }
        }
        block = found;
    }

    s32 vol = d->vol;
    SFX* child = &block->sounds[index];
    if (vol > 0x7f) {   // a byte value stored unsigned: fix it up in the bank data
        vol -= 0x100;
        d->vol = vol;
    }
    s32 rv = vol;
    if (vol <= -1) {
        if (vol > -5) {
            rv = u8(h->regs[-vol - 1]);
        } else if (vol == -5) {
            rv = rand16() & 0x7f;
        } else {
            rv = u8(g_global_regs[-6 - vol]);
        }
    }
    s32 a = s8(rv);
    s8 av = s8(a < 0 ? -a : a);   // |value| as a byte (128 wraps to -128)
    s8 cvol;
    switch (d->type & 0xf) {
        case 0: cvol = s8(av * h->sound_vol / 127); break;                         // of this sound's volume
        case 1: cvol = s8(av * child->vol / 127); break;                           // of the child's own
        case 2: cvol = s8(av * (child->vol * h->sound_vol) / 16129); break;        // of both
        case 3: cvol = av; break;
        default: cvol = 127; break;
    }

    s32 pan = d->pan;
    s32 rp = pan;
    if (pan <= -1) {
        if (pan == -5) {
            rp = u16(rand16()) % 360;
        } else {
            s32 r = pan > -5 ? h->regs[-pan - 1] : g_global_regs[-6 - pan];
            r = r < 0 ? -r : r;
            if (r > 127) r = 127;
            rp = r * 360 / 127;
        }
    }
    u32 hi = u32(s32(s8(d->type)) >> 4) & 0xff;
    s16 cpan;
    switch (hi & 7) {
        case 0: cpan = s16(s16(rp + h->sound_pan) % 360); break;
        case 1: cpan = s16(s16(rp + child->pan) % 360); break;
        case 2: cpan = s16(s16(h->sound_pan + child->pan + rp) % 360); break;
        case 3: cpan = s16(s16(rp) % 360); break;
        default: cpan = 0; break;
    }
    s8 vol_group = (hi & 8) ? h->vol_group : s8(-1);

    PlayParams p;
    p.mask = 0x80001fdf;
    p.vol = h->vol_base;
    p.pan = h->pan_base;
    p.pitch_mod = h->pm_base;
    p.pitch_bend = h->pb_base;
    for (int i = 0; i < 4; i++) p.regs[i] = h->regs[i];
    p._14[0] = h->_8c;
    std::memcpy(&p._14[1], h->_90, sizeof(h->_90));   // three floats
    p.fx_send = h->fx_send;
    for (int i = 0; i < 8; i++) p.fx_gains[i] = h->fx_gains[i];
    p.vol_scale = h->vol_scale;
    u32 f3d = h->flags_3d;
    p._50 = h->_1e;
    p._54 = h->_18;
    p._56 = h->_1a;
    if (f3d & 1) {
        p.mask = 0x80003fdf;
        p.vec[0] = h->vec[0];
    }
    if (f3d & 2) {
        p.mask = p.mask | 0x4000;
        p.vec[1] = h->vec[1];
    }
    if (f3d & 4) {
        p.mask = p.mask | 0x8000;
        p.vec[2] = h->vec[2];
    }
    if (f3d & 8) {
        p.mask = p.mask | 0x10000;
        p.vec[3] = h->vec[3];
    }
    if (f3d & 0x10) {
        p.mask = p.mask | 0x20000;
        p.range[0] = h->range[0];
        p.range[1] = h->range[1];
        p.range_mode = h->range_mode;
    }
    u32 handle = play_sound(block, index, vol_group, cvol, cpan, &p);
    if (handle != 0) attach_child(h, handle);
    return 0;
}

// Grain single-stepping (g_8126a4 = 1): lets the sound tick run one more grain.
// @gow1 003e79f0 @gow2 00451cc0
s32 grain_step() {
    if (g_8126a4 != 0) {
        tick_lock();
        g_8126a8 = 1;
        update_handlers();
        tick_unlock();
    }
    return 1;
}

// The track-volume effect (attached to a stream handler by set_track_volumes): moves each track level
// towards its target by its step per tick.
// @gow1 003e7a48 @gow2 00451d18
s32 track_volume_effect(Effect* e, Handler* h) {
    auto* t = reinterpret_cast<TrackVolEffect*>(e);
    be<f32> levels[8] = {};
    Handler* stream = nullptr;
    if ((u32(h->handle) >> 24 & 0x1f) == 4) {
        stream = h;
    } else {
        for (Handler* c = h->first_child; c; c = c->next_sibling) {
            if (c->handle & 0x04000000) stream = get_handler(c->handle);
        }
        if (!stream) {
            remove_effect(stream, e);   // null handler (only reached for non-stream handlers)
            return 0;
        }
    }
    if (!g_8126b8 || !g_8126b4) {
        remove_effect(stream, e);
        return 0;
    }
    g_8126b8(stream->handle, 8, levels);
    for (s32 i = 0; i < 8; i++) {
        u16 mask = t->mask;
        if (!(mask >> i & 1)) continue;
        float step = t->step[i];
        float l = step + float(levels[i]);
        levels[i] = l;
        u16 cleared = u16(mask & ~(1 << i));
        if (step > 0.0f) {
            float target = t->target[i];
            if (target <= l) {
                levels[i] = target;
                t->mask = cleared;
            }
        } else if (step < 0.0f) {
            float target = t->target[i];
            if (target >= l) {
                levels[i] = target;
                t->mask = cleared;
            }
        }
    }
    g_8126b4(stream->handle, 8, levels);
    if (t->mask == 0) remove_effect(h, e);
    return 0;
}

// Fades a sound's stream tracks (the stream handle itself, or a sound with a stream child) to new levels.
// @gow1 003e7cb8 @gow2 00451f88
void set_track_volumes(u32 handle, const TrackVolumes* p) {
    if (!p) return;
    be<f32> levels[8] = {};
    tick_lock();
    Handler* h = get_handler(handle);
    if (h) {
        SoundHandler* owner;   // the sound whose registers -1..-4 read
        Handler* stream;
        if ((handle >> 24 & 0x1f) == 4) {
            Handler* parent = h->parent;
            owner = (parent && (u32(parent->handle) >> 24 & 0x1f) == 5) ? static_cast<SoundHandler*>(parent)
                                                                         : nullptr;
            stream = h;
        } else {
            stream = nullptr;
            for (Handler* c = h->first_child; c; c = c->next_sibling) {
                if (c->handle & 0x04000000) stream = get_handler(c->handle);
            }
            owner = static_cast<SoundHandler*>(h);
        }
        if (stream && g_8126b8 && g_8126b4) {
            g_8126b8(stream->handle, 8, levels);
            auto* t = reinterpret_cast<TrackVolEffect*>(find_effect(stream, 0x20));
            if (!t) {
                t = reinterpret_cast<TrackVolEffect*>(alloc_effect());
                if (!t) {
                    print("Unable to allocate effect for track volumes on handle %x\n", handle);
                    tick_unlock();
                    return;
                }
                t->flags = t->flags | 0x20;
                t->callback = track_volume_effect;
                t->_04 = 0;
                t->mask = p->mask;   // past the 0x24-byte effect (see TrackVolEffect)
                t->_08 = 0;
                add_effect(stream, reinterpret_cast<Effect*>(t));
            }
            t->flags = t->flags | 0x80000000;
            t->mask = u16(t->mask | p->mask);
            for (s32 i = 0; i < 8; i++) {
                if (!(p->mask >> i & 1)) continue;
                float v = p->vol[i];
                if (v > -1.0f) {
                    t->target[i] = v / 127.0f;
                } else if (v > -5.0f) {
                    if (!owner) {
                        t->target[i] = 0.0f;
                    } else {
                        s32 n = s32(-v);
                        t->target[i] = float(owner->regs[n - 1]) / 127.0f;
                    }
                } else if (v < -5.0f) {
                    s32 n = s32(-v);
                    t->target[i] = float(g_global_regs[n - 6]) / 127.0f;
                }
                // v == -5 (random elsewhere) leaves the old target
                t->time[i] = p->time[i];
                float time = p->time[i];
                float target = t->target[i];
                if (time > 0.0f) {
                    float l = levels[i];
                    if (target != l) {
                        t->step[i] = (target - l) / (time * 240.0f);
                        continue;
                    }
                }
                t->mask = u16(t->mask & ~(1 << i));
                levels[i] = target;
            }
            g_8126b4(stream->handle, 8, levels);
            t->flags = t->flags & 0x7fffffff;
        }
    }
    tick_unlock();
}

namespace {

constexpr u32 kEffectAutoVol = 2;   // Effect::flags kind bit of the volume-fade effect
constexpr s32 kKeepPan = -2;
constexpr s32 kFadeStopVol = -4;    // fade to 0 then stop the handler

s16 auto_vol_current(Handler* h) {
    if (handle_kind(h->handle) == kHandlerBlock) {
        return static_cast<SoundHandler*>(h)->vol_base;
    }
    return h->vol;
}

}  // namespace

// One step of a volume fade: moves the volume by _18 (units, or 1/32 unit when |_18| > 1) and stops at
// the target _20. Target -4 means "fade to 0 then stop" (the callback returns 1 so update_handlers
// stops the handler). In slow mode (_08 == 1) the next step is _1c ticks away.
// @gow1 003e80d0 @gow2 004523a0
s32 auto_vol_effect(Effect* e, Handler* h) {
    s32 stop_after = 0;
    if (e->_20 == kFadeStopVol) {
        stop_after = 1;
        e->_20 = 0;
    }
    const s32 step = e->_18;
    const s16 cur = auto_vol_current(h);
    s16 next;
    if (std::abs(step) < 2) {
        next = s16(step + cur);
    } else {
        next = s16(u32(step + (s32(cur) << 5)) >> 5);
    }
    s16 applied;
    if (step > 0) {
        if (e->_20 < next) {
            applied = s16(e->_20);
        } else {
            applied = next;
        }
    } else if (step != 0) {
        if (e->_20 <= next) {
            applied = next;
        } else {
            applied = s16(e->_20);
        }
    } else {
        applied = next;
    }
    set_sound_vol_pan(h->handle, -s32(applied), kKeepPan);
    if (e->_20 == applied) {
        remove_effect(h, e);
        return stop_after;
    }
    if (e->_08 == 1) {
        e->_04 = e->_1c;
    }
    if (stop_after != 0) {
        e->_20 = kFadeStopVol;
    }
    return 0;
}

// Fades sound `handle` to `vol` (0..127, or -4 = fade out and stop). time: ticks for the move
// (mode 4: ticks per full scale; mode 3: rescale a running fade's remaining time). A zero time sets
// the volume at once (or stops when vol is -4).
// @gow1 003e82c0 @gow2 00452590
void auto_vol(u32 handle, s32 vol, s32 time, s32 mode) {
    tick_lock();
    Handler* h = get_handler(handle);
    if (h == nullptr) {
        tick_unlock();
        return;
    }
    const u32 kind = handle_kind(handle);
    bool stop_when_done = false;
    if (vol == kFadeStopVol) {
        vol = 0;
        stop_when_done = true;
    } else if ((kind - 4u) >= 2u) {
        // not a stream or block: scale by the sound's own volume
        s32 scaled = s32(vol) * s32(s16(h->sound_vol)) >> 10;
        if (scaled >= 0x80) {
            vol = 0x7f;
        } else {
            vol = scaled;
        }
    }
    s32 cur;
    s32 full;
    if (kind == kHandlerBlock) {
        cur = s32(static_cast<SoundHandler*>(h)->vol_base);
        full = 0x400;
    } else {
        cur = s32(s16(h->vol));
        full = 0x7f;
    }
    s32 delta = vol - cur;
    if (mode == 4) {
        time = s32(time * std::abs(delta) / full);
        if (time == 0) {
            remove_effect_by_mask(h, kEffectAutoVol);
            if (stop_when_done) {
                stop_sound(handle);
            } else {
                set_sound_vol_pan(handle, -vol, kKeepPan);
            }
            tick_unlock();
            return;
        }
    } else if (time == 0) {
        remove_effect_by_mask(h, kEffectAutoVol);
        if (stop_when_done) {
            stop_sound(handle);
        } else {
            set_sound_vol_pan(handle, -vol, kKeepPan);
        }
        tick_unlock();
        return;
    }
    if (delta == 0) {
        remove_effect_by_mask(h, kEffectAutoVol);
        tick_unlock();
        return;
    }
    bool is_new = false;
    u32 flags;
    Effect* e = find_effect(h, kEffectAutoVol);
    if (e == nullptr) {
        e = alloc_effect();
        if (e == nullptr) {
            set_sound_vol_pan(handle, -vol, kKeepPan);
            tick_unlock();
            return;
        }
        is_new = true;
        flags = e->flags | kEffectAutoVol;
        e->callback = auto_vol_effect;
        e->flags = flags;
    } else {
        flags = e->flags | 0x80000000u;
        e->flags = flags;
        if (mode == 3) {
            s32 left = vol - e->_20;
            if (left == 0) {
                remove_effect_by_mask(h, kEffectAutoVol);
                set_sound_vol_pan(handle, -vol, kKeepPan);
                tick_unlock();
                return;
            }
            time = std::abs(time * delta / left);
            if (time < 1) time = 1;
        }
    }
    if (std::abs(delta) < time) {
        s32 ticks = std::abs(time / delta);
        e->_04 = ticks;
        e->_08 = 1;
        e->_1c = ticks;
        e->_18 = cur <= vol ? 1 : -1;
    } else {
        e->_04 = 0;
        e->_18 = (delta << 5) / time;
        e->_08 = 0;
    }
    e->_20 = stop_when_done ? kFadeStopVol : vol;
    if (is_new) {
        add_effect(h, e);
    } else {
        e->flags = flags & 0x7fffffffu;
    }
    tick_unlock();
}

}  // namespace gowc::snd
