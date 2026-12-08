// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, sound API (0x3d8b90..0x3db4d8).
#include "gow1/scream/sound_api.h"
#include "gow1/scream/play.h"
#include "gow1/scream/sfx.h"
#include "gow1/scream/system.h"

#include <cstring>

#include "gow1/scream/handler.h"
#include "gowc/arena.h"

namespace gowc::snd {

// other parts of the SCREAM core (relinked by the coordinator)

namespace {

// a sound of an SFX block (12-byte entries)
SFX* block_sound(SFXBlock* b, s32 index) { return ptr<SFX>(u32(b->sounds.addr) + u32(index) * 12); }

// the first word of a name-table entry: zero ends a hash chain
u32 name_word(const SoundName* e) {
    u32 w;
    std::memcpy(&w, e->name, 4);
    return w;
}

// print() only when not quiet and g_531a1c allows it (the "couldn't find" messages)
bool lookup_messages_on() { return g_quiet == 0 && g_531a1c != 0; }

}  // namespace

// @gow1 003d8b90 @gow2 00442e60
s32 set_random_index(u16 index) {
    tick_lock();
    if (index > 0xf9) {
        tick_unlock();
        return -1;
    }
    g_random_index = s16(index);
    tick_unlock();
    return 0;
}

// @gow1 003d8bf8 @gow2 00442ec8
void set_pan_table(be<s16>* table) { g_pan_table = table; }

// @gow1 003d8c08 @gow2 00442ed8
be<s16>* get_pan_table() { return g_pan_table; }

// @gow1 003d8c18 @gow2 00442ee8
void select_pan_table(s32 which) {
    if (which == 0) {
        set_pan_table(g_default_pan_table);
    } else if (which == 1) {
        set_pan_table(g_pan_table2);
    } else {
        report_error(0x83, 0, 0, 0, 0);
        set_pan_table(g_default_pan_table);
    }
}

// @gow1 003d8c88 @gow2 00442f58
s32 get_block_type_word(SFXBlock* b) {
    if (b && b->data_id == kBlockSBlk) return 0x1e00;
    return 0;
}

// @gow1 003d8cc0 @gow2 00442f90
void set_81240c(s32 value) {
    if (value < 0) value = 0;
    if (value > 0x7f) value = 0x7f;
    g_81240c = value;
}

// @gow1 003d8ce8 @gow2 00442fb8
s32 get_81240c() { return g_81240c; }

// Collects the tones of program `prog` (SFXBlock::_20 table: {s8 count, pad, u32 tones} per program)
// whose key range holds `key`. Looks at no more than 32 tones.
// @gow1 003d8cf8 @gow2 00442fc8
s32 collect_tones(SFXBlock* b, s32 prog, s32 key, bep<Tone>* out) {
    if (s16(b->num_sounds) <= prog) {
        report_error(0x4e, 0, 0, 0, 0);
        return 0;
    }
    u32 entry = u32(b->_20) + u32(prog) * 8;
    s32 count = s8(*ptr<u8>(entry));
    Tone* t = ptr<Tone>(*ptr<be<u32>>(entry + 4));
    s32 found = 0;
    for (s32 i = 0; i < count && i < 32; i++, t++) {
        if (t->map_low <= key && t->map_high >= key) {
            *out++ = t;
            found++;
        }
    }
    return found;
}

// Bucket of a sound name in a block's name hash: every fourth character, summed signed.
// @gow1 003d8de0 @gow2 004430b0
s32 sound_name_hash(const char* name) {
    s32 len = s32(std::strlen(name));
    s32 sum = 0;
    for (s32 i = 0; i < len; i += 4) sum += s8(name[i]);
    if (sum < 0) sum = -sum;
    return sum % 32;
}

// Index of the sound called `name` in block b (*out = b), or with b == null in every block of g_blocks2,
// then g_812400 (*out = the block it was found in). -1 if not found.
// @gow1 003d8e68 @gow2 00443138
s32 find_sound_by_name(SFXBlock* b, const char* name, SFXBlock** out) {
    tick_lock();
    if (b) {
        if (b->data_id != kBlockSBlk || !(b->flags & 0x100)) {
            tick_unlock();
            return -1;
        }
        BlockNames* names = b->names;
        SoundName* e = &names->sounds[s16(names->hash_start[sound_name_hash(name)])];
        for (; name_word(e) != 0; e++) {
            if (std::strncmp(e->name, name, 16) == 0) {
                if (out) *out = b;
                tick_unlock();
                return s16(e->index);
            }
        }
        tick_unlock();
        return -1;
    }
    for (SFXBlock* blk = g_blocks2; blk; blk = blk->next) {
        s32 index = find_sound_by_name(blk, name, out);
        if (index > -1) {
            *out = blk;   // unlike the search above, no null check (the PS3 would fault on a null out)
            tick_unlock();
            return index;
        }
    }
    for (SFXBlock* blk = g_812400; blk; blk = blk->next) {
        s32 index = find_sound_by_name(blk, name, out);
        if (index > -1) {
            *out = blk;
            tick_unlock();
            return index;
        }
    }
    tick_unlock();
    return -1;
}

// @gow1 003d90d8 @gow2 004433a8
SFXBlock* find_block_by_name(const char* name) {
    tick_lock();
    for (SFXBlock* b = g_blocks2; b; b = b->next) {
        if ((b->flags & 0x100) && std::strncmp(b->names->name, name, 8) == 0) {
            tick_unlock();
            return b;
        }
    }
    tick_unlock();
    return nullptr;
}

// Stops every playing sound of block b. A block of another handler type has 0x1c-byte entries.
// @gow1 003d91a8 @gow2 00443478
void stop_block_sounds(SFXBlock* b, s32 immediate) {
    if (!b) return;
    tick_lock();
    if (b->data_id != kBlockSBlk) {
        for (s32 i = 0; i < s16(b->_14); i++) stop_sounds_of(u32(b->sounds.addr) + u32(i) * 0x1c, immediate, 0);
    } else {
        for (s32 i = 0; i < s16(b->num_sounds); i++) stop_sounds_of(u32(b->sounds.addr) + u32(i) * 12, immediate, 0);
    }
    tick_unlock();
}

// Pitch modifier: the current one of a MIDI/AME handler, the one the sound was started with for a block sound.
// @gow1 003d92c0 @gow2 00443590
s32 get_sound_pitch_mod(u32 handle) {
    tick_lock();
    u32 kind = handle_kind(handle);
    s32 pm = 0;
    if (kind == kHandlerMidi || kind == kHandlerAme) {
        if (Handler* h = get_handler(handle)) pm = h->pitch_mod;
    } else if (kind == kHandlerBlock) {
        if (auto* h = static_cast<SoundHandler*>(get_handler(handle))) pm = h->pm_base;
    }
    tick_unlock();
    return pm;
}

// @gow1 003d9380 @gow2 00443650
s32 get_sound_pan(u32 handle) {
    tick_lock();
    s32 pan = 0;
    if (handle_kind(handle) == kHandlerBlock) {
        if (auto* h = static_cast<SoundHandler*>(get_handler(handle))) pan = h->pan_base;
    } else {
        if (Handler* h = get_handler(handle)) pan = h->pan;
    }
    tick_unlock();
    return pan;
}

// @gow1 003d9438 @gow2 00443708
s32 get_sound_pitch_bend(u32 handle) {
    tick_lock();
    s32 pb = 0;
    if (handle_kind(handle) == kHandlerBlock) {
        if (auto* h = static_cast<SoundHandler*>(get_handler(handle))) pb = h->pb_base;
    }
    tick_unlock();
    return pb;
}

// @gow1 003d94c0 @gow2 00443790
s32 get_sound_note(u32 handle) {
    tick_lock();
    s32 note = 0;
    if (handle_kind(handle) == kHandlerBlock) {
        if (auto* h = static_cast<SoundHandler*>(get_handler(handle))) note = s8(h->note) * 128 + s8(h->fine);
    }
    tick_unlock();
    return note;
}

// @gow1 003d9558 @gow2 00443828
void get_sound_18_1a(u32 handle, s16* a, s16* b) {
    tick_lock();
    if (handle_kind(handle) - kHandlerVagStream <= 1) {   // stream or block sound
        if (Handler* h = get_handler(handle)) {
            *a = h->_18;
            *b = h->_1a;
        }
    }
    tick_unlock();
}

// @gow1 003d9608 @gow2 004438d8
u32 sound_is_still_playing(u32 handle) {
    if (handle == 0 || handle == 0xffffffffu) return handle;
    return get_handler(handle) ? handle : 0;
}

// @gow1 003d9670 @gow2 00443940
void continue_sound(u32 handle) {
    tick_lock();
    if (Handler* h = get_handler(handle)) continue_handler(h, 1);
    tick_unlock();
}

// @gow1 003d96d0 @gow2 004439a0
void pause_sound(u32 handle) {
    tick_lock();
    if (Handler* h = get_handler(handle)) pause_handler(h, 1);
    tick_unlock();
}

// The setters below go to the block-sound code for kind 5 (some also for streams, kind 4) and to the
// registered handler type's callback for any other kind; the handle is not checked here.

// @gow1 003d9730 @gow2 00443a00
void set_sound_regs(u32 handle, const be<s32>* regs) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (kind == kHandlerBlock) {
        set_handler_regs(handle, regs);
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_regs) {
        t->set_regs(handle, regs);
    }
    tick_unlock();
}

// @gow1 003d9800 @gow2 00443ad0
void set_sound_reg(u32 handle, s32 reg, s8 value) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (kind == kHandlerBlock) {
        set_handler_reg(handle, reg, value);
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_reg) {
        t->set_reg(handle, reg, value);
    }
    tick_unlock();
}

// @gow1 003d98f0 @gow2 00443bc0
s32 get_sound_reg(u32 handle, s32 reg) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    s32 value;
    if (kind == kHandlerBlock) {
        value = get_handler_reg(handle, reg);
    } else {
        value = 0;
        if (HandlerType* t = get_handler_type(kind); t && t->get_reg) value = s8(t->get_reg(handle, reg));
    }
    tick_unlock();
    return value;
}

// @gow1 003d99d8 @gow2 00443ca8
void set_sound_pitch_mod(u32 handle, s16 pm) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (u32(kind) - kHandlerVagStream <= 1) {
        set_handler_pitch_mod(handle, pm);
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_pitch_mod) {
        t->set_pitch_mod(handle, pm);
    }
    tick_unlock();
}

// @gow1 003d9ab0 @gow2 00443d80
void set_sound_pitch_bend(u32 handle, s16 pb) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (kind == kHandlerBlock) {
        set_handler_pitch_bend(handle, pb);
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_pitch_bend) {
        t->set_pitch_bend(handle, pb);
    }
    tick_unlock();
}

// @gow1 003d9b80 @gow2 00443e50
void set_sound_note(u32 handle, s32 note) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (kind == kHandlerBlock) {
        set_handler_note(handle, note);
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_note) {
        t->set_note(handle, note);
    }
    tick_unlock();
}

// @gow1 003d9c50 @gow2 00443f20
void set_sound_fx(u32 handle, const be<f32>* fx) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (u32(kind) - kHandlerVagStream <= 1) {
        set_handler_fx(handle, fx);
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_fx) {
        t->set_fx(handle, fx);
    }
    tick_unlock();
}

// @gow1 003d9d28 @gow2 00443ff8
void set_sound_range(u32 handle, const be<u32>* range) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (u32(kind) - kHandlerVagStream <= 1) {
        set_handler_range(handle, reinterpret_cast<const RangeParams*>(range));
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_range) {
        t->set_range(handle, range);
    }
    tick_unlock();
}

// @gow1 003d9e00 @gow2 004440d0
void set_sound_vec(u32 handle, const Handler::Vec3Param* v, u32 mask) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (u32(kind) - kHandlerVagStream <= 1) {
        set_handler_vec(handle, v, mask);
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_vec) {
        t->set_vec(handle, v, mask);
    }
    tick_unlock();
}

// @gow1 003d9ef0 @gow2 004441c0
void set_sound_params_14(u32 handle, const be<u32>* p) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (u32(kind) - kHandlerVagStream <= 1) {
        set_handler_params_14(handle, p);
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_params_14) {
        t->set_params_14(handle, p);
    }
    tick_unlock();
}

// @gow1 003d9fc8 @gow2 00444298
void set_sound_18_1a(u32 handle, s16 a, s16 b) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (u32(kind) - kHandlerVagStream <= 1) {
        set_handler_18_1a(handle, a, b, 0);
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_18_1a) {
        t->set_18_1a(handle, a, b);
    }
    tick_unlock();
}

// @gow1 003da0c0 @gow2 00444390
void set_sound_vol_pan_x(u32 handle, s32 vol, s32 pan, s32 x) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (u32(kind) - kHandlerVagStream <= 1) {
        set_handler_vol_pan_x(handle, vol, pan, x, 0);
    } else if (HandlerType* t = get_handler_type(kind)) {
        // a type without the four-argument callback gets the plain vol/pan one with the same arguments
        if (t->set_vol_pan_x) {
            t->set_vol_pan_x(handle, vol, pan, x);
        } else if (t->set_vol_pan) {
            t->set_vol_pan(handle, vol, pan, x);
        }
    }
    tick_unlock();
}

// Applies the parameters `mask` selects to a playing sound. Not set: volume 0x7fffffff, pan / _50 / _54 /
// _56 -2 (callees leave those alone). The effect-send fields not selected are set to -2.0 in *p.
// @gow1 003da230 @gow2 00444500
u32 set_sound_params(u32 handle, PlayParams* p) {
    if (!get_handler(handle)) return 0;
    u32 mask = p->mask;
    if ((mask & 0x30) == 0x30) {   // auto-pan (0x20) wins over a plain pan
        mask &= ~0x10u;
        p->mask = mask;
    }
    mask = p->mask;
    s32 vol = 0x7fffffff;
    s32 pan = -2;
    s32 x = -2;
    s32 a = -2;
    s32 b = -2;
    if (mask & 0x08) vol = p->vol;
    if (mask & 0x10) pan = p->pan;
    if (mask & 0x40) x = p->_50;
    if (mask & 0x100) a = p->_54;
    if (mask & 0x200) b = p->_56;
    if (mask & 0x58) set_sound_vol_pan_x(handle, vol, pan, x);
    if (p->mask & 0x300) set_sound_18_1a(handle, s16(a), s16(b));
    if (p->mask & 0x20) auto_pan(handle, p->pan, 0, 0x1e, 4);
    if (p->mask & 0x02) set_sound_pitch_mod(handle, p->pitch_mod);
    if (p->mask & 0x04) set_sound_pitch_bend(handle, p->pitch_bend);
    if (p->mask & 0x80) set_sound_params_14(handle, p->_14);
    if (p->mask & 0x01) {
        set_sound_reg(handle, 0, p->regs[0]);
        set_sound_reg(handle, 1, p->regs[1]);
        set_sound_reg(handle, 2, p->regs[2]);
        set_sound_reg(handle, 3, p->regs[3]);
    }
    if (u32 vec_mask = p->mask & 0x1e000) set_sound_vec(handle, p->vec, vec_mask);
    if (p->mask & 0x20000) set_sound_range(handle, reinterpret_cast<const be<u32>*>(p->range));
    if (!(p->mask & 0x400)) p->vol_scale = -2.0f;
    mask = p->mask;
    if (!(mask & 0x10001000)) {
        for (int i = 0; i < 8; i++) p->fx_gains[i] = -2.0f;
    }
    if (!(mask & 0x10000800)) p->fx_send = -2.0f;
    if (mask & 0x10001c00) set_sound_fx(handle, &p->fx_send);
    return handle;
}

// levels: effect send level, then the eight channel gains
// @gow1 003da6b0 @gow2 00444980
u32 set_sound_fx_levels(u32 handle, const f32* levels) {
    PlayParams p;   // only the fields the mask selects are read
    p.fx_send = levels[0];
    p.mask = 0x1800;
    for (int i = 0; i < 8; i++) p.fx_gains[i] = levels[1 + i];
    return set_sound_params(handle, &p);
}

// @gow1 003da728 @gow2 004449f8
void set_sound_vol_pan(u32 handle, s32 vol, s32 pan) {
    s32 kind = s32(handle_kind(handle));
    tick_lock();
    if (u32(kind) - kHandlerVagStream <= 1) {
        set_handler_vol_pan(handle, vol, pan, 0);
    } else if (HandlerType* t = get_handler_type(kind); t && t->set_vol_pan) {
        t->set_vol_pan(handle, vol, pan, 0);
    }
    tick_unlock();
}

// mask: 0x08 vol, 0x10 pan, 0x20 auto-pan to pan, 0x02 pitch modifier, 0x04 pitch bend
// @gow1 003da820 @gow2 00444af0
u32 set_sound_vol_pan_pm_pb(u32 handle, u32 mask, s32 vol, s32 pan, s16 pm, s16 pb) {
    if (!get_handler(handle)) return 0;
    if ((mask & 0x30) == 0x30) mask &= ~0x10u;
    if (!(mask & 0x08)) vol = 0x7fffffff;
    s32 new_pan = (mask & 0x10) ? pan : -2;
    if (mask & 0x18) set_sound_vol_pan(handle, vol, new_pan);
    if (mask & 0x20) auto_pan(handle, pan, 0, 0x1e, 4);
    if (mask & 0x02) set_sound_pitch_mod(handle, pm);
    if (mask & 0x04) set_sound_pitch_bend(handle, pb);
    return handle;
}

// The 16 bytes of user data of a sound, by block (or bank name) and index (or, index -1, sound name).
// @gow1 003daa18 @gow2 00444ce8
void* get_sound_user_data(SFXBlock* b, const char* bank_name, s32 index, const char* sound_name) {
    if (!b && bank_name) {
        b = find_block_by_name(bank_name);
        if (!b) {
            if (lookup_messages_on()) print("SCREAM: Couldn't find named bank -> %s\n", bank_name);
            return nullptr;
        }
    }
    if (index > -1) {
        if (!b) return nullptr;
    } else if (index == -1) {
        index = find_sound_by_name(b, sound_name, &b);
        if (index < 0) {
            if (lookup_messages_on()) print("SCREAM: Didn't find sound named -> %s\n", sound_name);
            return nullptr;
        }
    }
    if (!b) {
        // index < -1 without a block: the PS3 code reads the user data pointer at address 0x3c and faults
        fatal("SCREAM get_sound_user_data: no block for index %d", index);
    }
    if (b->data_id != kBlockSBlk) return nullptr;
    return ptr<void>(u32(index) * 16 + u32(b->user_data));
}

// Whether a sound loops (SFX::flags bit 0). Quirk: the name is looked up for index 0, not -1 (sound 0 of
// a block can only be asked about by name).
// @gow1 003dab98 @gow2 00444e68
s32 is_sound_a_looper(SFXBlock* b, const char* bank_name, s32 index, const char* sound_name) {
    if (!b && bank_name) {
        b = find_block_by_name(bank_name);
        if (!b) {
            if (lookup_messages_on()) print("SCREAM: Couldn't find named bank -> %s\n", bank_name);
            return 0;
        }
    }
    if (index > -1 && !b) return 0;
    if (index == 0) {
        index = find_sound_by_name(b, sound_name, &b);
        if (index < 0) {
            if (lookup_messages_on()) print("SCREAM: Didn't find sound named -> %s\n", sound_name);
            return 0;
        }
    }
    if (!b) {
        // index < 0 without a block: the PS3 code reads the block id at address 0 (and on a mismatch asks
        // the handler type of that id with a null block); it faults
        fatal("SCREAM is_sound_a_looper: no block for index %d", index);
    }
    if (b->data_id != kBlockSBlk) return 0;
}

// @gow1 003dad78 @gow2 00445048
s32 is_block_sound_a_looper(SFXBlock* b, s32 index) {
    if (!b) return 0;
    if (b->data_id == kBlockSBlk) return block_sound_is_looper(b, index);
    HandlerType* t = find_handler_type(b->data_id);
    if (!t || !t->is_looper) return 0;
    return t->is_looper(b, index);
}

// @gow1 003dae68 @gow2 00445138
void stop_sound(u32 handle) {
    tick_lock();
    if (Handler* h = get_handler(handle)) stop_handler(h, 1, 0, 0);
    tick_unlock();
}

// Plays sound `index` of block b (b == -1: the first block of g_blocks2). Another handler type's block is
// played by that type's play callback. Returns the handle, 0 on failure.
// @gow1 003daed0 @gow2 004451a0
u32 play_sound_ex(SFXBlock* b, s32 index, s32 vol, s32 pan, s16 pm, s16 pb) {
    if (u32(reinterpret_cast<std::uintptr_t>(b)) == 0xffffffffu) b = g_blocks2;   // the PS3 compares 32 bits
    if (!b) return 0;
    if (b->data_id == kBlockSBlk) {
        PlayParams p;   // only the fields the mask selects are read (the PS3 leaves the rest as the stack has it)
        std::memset(&p, 0, sizeof(p));
        p.vol = vol;
        p.pan = pan;
        p.pitch_mod = pm;
        p.pitch_bend = pb;
        p.mask = 0x1e;
        p._50 = 0;
        // (0x3dafe0) an SFX block plays here, with the sound's own volume and pan; no volume group (-1)
        const SFX* sfx = block_sound(b, index);
        return play_sound(b, index, -1, sfx->vol, s16(sfx->pan), &p);
    }
    PlayFunc* play = find_play_func(b->data_id);
    if (!play) return 0;
    return play(b, index, vol, pan, pm, pb);
}

// Plays a sound described by p: block pointer (mask 0x20000000) or bank name (empty: all blocks), index
// (mask 0x40000000) or sound name. Returns the handle, 0 on failure.
// @gow1 003db0a0 @gow2 00445370
u32 play_sound_params(PlayParams* p) {
    SFXBlock* b;
    if (p->mask & 0x20000000) {
        b = p->block;
        if (!b) return 0;
    } else if (p->bank_name[0] == 0) {
        b = nullptr;
    } else {
        b = find_block_by_name(p->bank_name);
        if (!b) {
            if (lookup_messages_on()) print("SCREAM: Couldn't find named bank -> %s\n", p->bank_name);
            return 0;
        }
    }
    s32 index;
    if (p->mask & 0x40000000) {
        index = s16(p->index);
    } else {
        SFXBlock* found = b;
        index = find_sound_by_name(b, p->sound_name, &found);
        if (index < 0) {
            if (lookup_messages_on()) print("SCREAM: Didn't find sound named -> %s\n", p->sound_name);
            return 0;
        }
        b = found;
    }
    if (!b) return 0;
    if (b->data_id == kBlockSBlk) {   // (0x3db290) played here with the caller's parameters
        const SFX* sfx = block_sound(b, index);
        return play_sound(b, index, -1, sfx->vol, s16(sfx->pan), p);
    }
    s32 vol = (p->mask & 0x08) ? s32(p->vol) : 0x400;
    s16 pm = (p->mask & 0x02) ? s16(p->pitch_mod) : s16(0);
    s16 pb = (p->mask & 0x04) ? s16(p->pitch_bend) : s16(0);
    s32 pan = (p->mask & 0x30) ? s32(p->pan) : -1;
    return play_sound_ex(b, index, vol, pan, pm, pb);
}

// @gow1 003db350 @gow2 00445620
u32 play_sound_by_name(SFXBlock* b, const char* bank_name, const char* sound_name, s32 vol, s32 pan, s16 pm,
                       s16 pb) {
    if (!b) {
        if (!bank_name) return 0;
        b = find_block_by_name(bank_name);
        if (!b) {
            if (lookup_messages_on()) print("SCREAM: Couldn't find named bank -> %s\n", bank_name);
            return 0;
        }
    }
    if (b->data_id != kBlockSBlk) return 0;
    SFXBlock* found = b;
    s32 index = find_sound_by_name(b, sound_name, &found);
    if (index < 0) {
        if (lookup_messages_on()) print("SCREAM: Didn't find sound named -> %s\n", sound_name);
        return 0;
    }
    return play_sound_ex(found, index, vol, pan, pm, pb);
}

}  // namespace gowc::snd
