// SuperMedo God of War Collection PC - decompiled GOW1: SCREAM core, handlers (0x3db4d8..0x3dd788).
#include "gow1/scream/handler.h"
#include "gow1/scream/grain.h"
#include "gow1/scream/play.h"
#include "gow1/scream/voice.h"

#include <cstdio>
#include <cstring>

#include "gow1/scream/sound_api.h"
#include "sdk/ps3_api.h"

namespace gowc::snd {

// other parts of the SCREAM core (relinked by the coordinator)

// Where print() output goes. Quirk: the default handler passes the text to printf as the format, so a
// '%' in a printed name is interpreted a second time.
fnp<void(const char*)> g_print_func = print_default;   // @gow1 00532608 @gow2 0056d8b8

namespace {

// 1 << group as the PPU's slw computes it: a negative group shifts the bit out
u32 group_bit(s8 group) {
    u32 n = u32(s32(group)) & 0x3f;
    return n < 32 ? 1u << n : 0;
}

// the PS3 code spins forever on a broken handler list / handler type table
[[noreturn]] void hang_forever() {
    for (volatile int spin = 1; spin;) {
    }
    for (;;) {
    }
}

// first word of a name-table entry: zero is an empty slot
u32 name_word(const SoundName* e) {
    u32 w;
    std::memcpy(&w, e->name, 4);
    return w;
}

}  // namespace

// @gow1 003db4d8 @gow2 004457a8
void set_print_func(void (*func)(const char*)) {
    if (func) {
        g_print_func = func;
        return;
    }
    g_print_func = print_default;
}

// @gow1 003db500 @gow2 004457d0
void set_grain_debug(s32 on) { g_grain_debug = on; }

// @gow1 003db510 @gow2 004457e0
s32 get_grain_debug() { return g_grain_debug; }

// @gow1 003db520 @gow2 004457f0
void vprint(const char* fmt, va_list ap) {
    std::vsnprintf(g_print_buffer, 0x200, fmt, ap);
    g_print_func(g_print_buffer);
}

// @gow1 003db588 @gow2 00445858
void debug_print(const char* fmt, ...) {
    if (g_grain_debug != 0) {
        va_list ap;
        va_start(ap, fmt);
        vprint(fmt, ap);
        va_end(ap);
    }
}

// @gow1 003db5e8 @gow2 004458b8
void print(const char* fmt, ...) {
    if (g_quiet == 0) {
        va_list ap;
        va_start(ap, fmt);
        vprint(fmt, ap);
        va_end(ap);
    }
}

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-security"
#endif
// @gow1 003db648 @gow2 00445918
void print_default(const char* text) {
    std::printf(text);   // the formatted text is used as the format again (see g_print_func)
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Puts `count` handlers of `stride` bytes in their unused state: serial 1, not active, no voices.
// @gow1 003db670 @gow2 00445940
void init_handler_pool(Handler* pool, s32 count, u32 kind, s32 stride) {
    if (count < 1) return;
    u8* p = reinterpret_cast<u8*>(pool);
    for (s32 i = 0; i < count; i++, p += stride) {
        Handler* h = reinterpret_cast<Handler*>(p);
        h->handle = u32(i) << 16 | kind << 24 | 1;
        h->voices.bits[5] = 0;
        h->data = 0;
        h->effects = nullptr;
        h->flags = 0;
        h->vol_group = 0;
        for (int w = 0; w < 5; w++) h->voices.bits[w] = 0;
    }
}

// @gow1 003db6e0 @gow2 004459b0
s32 next_voice(const Handler* h, s32 from) {
    for (s32 v = from; v <= 0xbf; v++) {
        s32 word = v / 32;
        s32 bit = v - word * 32;
        u32 mask = bit >= 0 ? 1u << bit : 0;   // slw: a negative amount (from < 0) shifts the bit out
        if (mask & h->voices.bits[word]) return v;
    }
    return -1;
}

// Runs the effect chain from its end to e. An effect with bit 31 set is idle; one with _08 == 1 counts
// _04 down every tick and runs when it reaches 0, else it runs while _04 is 0. 1 stops the chain.
// @gow1 003db760 @gow2 00445a30
s32 run_effects(Effect* e, Handler* h) {
    if (e->next && run_effects(e->next, h) == 1) return 1;
    if (s32(e->flags) < 0) return 0;
    s32 left;
    if (e->_08 == 1) {
        left = e->_04 - 1;
        e->_04 = left;
    } else {
        left = e->_04;
    }
    if (left != 0) return 0;
    return e->callback(e, h);
}

// @gow1 003db848 @gow2 00445b18
void free_effects(Effect* e) {
    if (e->next) free_effects(e->next);
    e->flags = 0;
}

// @gow1 003db890 @gow2 00445b60
Effect* find_effect(Handler* h, u32 mask) {
    for (Effect* e = h->effects; e; e = e->next) {
        if (mask & e->flags) return e;
    }
    return nullptr;
}

// @gow1 003db8c8 @gow2 00445b98
Effect* alloc_effect() {
    for (int i = 0; i < 64; i++) {
        if (!(g_effects[i].flags & 1)) {
            g_effects[i].flags = 1;
            g_effects[i].next = nullptr;
            return &g_effects[i];
        }
    }
    return nullptr;
}

// @gow1 003db938 @gow2 00445c08
void add_effect(Handler* h, Effect* e) {
    if (!h->effects) {
        h->effects = e;
        return;
    }
    Effect* last = h->effects;
    while (last->next) last = last->next;
    last->next = e;
}

// @gow1 003db968 @gow2 00445c38
void init_handler_types() {
    for (int i = 0; i < 8; i++) {
        HandlerType* t = g_handler_types[i];
        if (t && t->init) t->init();
    }
}

// @gow1 003db9e8 @gow2 00445cb8
void init_handler_system() {
    init_handler_pool(g_sound_handlers, 0x100, kHandlerBlock, sizeof(SoundHandler));
    init_handler_types();
    for (Effect& e : g_effects) {
        e.next = nullptr;
        e.flags = 0;
    }
    g_active_head = nullptr;
    g_active_tail = nullptr;
}

// @gow1 003dba50 @gow2 00445d20
PlayFunc* find_play_func(u32 type_id) {
    for (int i = 0; i < 8; i++) {
        HandlerType* t = g_handler_types[i];
        if (t && t->id == type_id) return t->play.get();
    }
    return nullptr;
}

// @gow1 003dbaa0 @gow2 00445d70
HandlerType* find_handler_type(u32 type_id) {
    for (int i = 0; i < 8; i++) {
        HandlerType* t = g_handler_types[i];
        if (t && t->id == type_id) return t;
    }
    return nullptr;
}

// @gow1 003dbae0 @gow2 00445db0
HandlerType* get_handler_type(s32 kind) {
    if (kind > 7) return nullptr;
    return g_handler_types[kind];   // signed compare: a negative kind reads before the table
}

// Gain of a volume group: attenuation (16.16) times group volume (1/1024), both squared unless the
// volume curve is linear (2). Groups above 30 are not scaled.
// @gow1 003dbb08 @gow2 00445dd8
f32 stream_group_gain(s32 group) {
    if (group > 0x1e) return 1.0f;
    f32 atten = f32(s32(g_group_atten[group])) * (1.0f / 65536.0f);
    if (u16(s16(g_volume_curve)) != 2) {
        f32 v = f32(s32(g_group_volume[group]));
        return atten * atten * (v * v * (1.0f / 1024.0f)) * (1.0f / 1024.0f);
    }
    return atten * f32(s32(g_group_volume[group])) * (1.0f / 1024.0f);
}

// Services the playing VAG streams through the hooks snd_stream installed (mode 0x1046 every third tick,
// 0x1047 otherwise).
// @gow1 003dbbc0 @gow2 00445e90
void update_streams() {
    Handler* h = g_active_head;
    s32 phase = s32(u32(get_tick()) % 3);
    s32 mode = phase == 0 ? 0x1046 : 0x1047;
    u8 info[0x38];   // what the third hook reports; not used
    for (; h; h = h->next_active) {
        if (handle_kind(h->handle) != kHandlerVagStream) continue;
        if (h->flags & 2) continue;   // paused
        HandlerType* t = g_handler_types[kHandlerVagStream];
        if (!t || !t->update) continue;
        if (!g_812618(h->handle)) continue;
        g_81261c(h->handle, mode);
        g_812620(h->handle, info);
    }
}

// @gow1 003dbd48 @gow2 00446018
void dump_handle_info(Handler* h) {
    auto* s = static_cast<SoundHandler*>(h);
    print("Sound Handle Info (Tick = %d):\n", get_tick());
    print("   Handle: %x\n", u32(h->handle));
    print("     Type: %s\n", g_handler_type_names[handle_kind(h->handle)]);   // no bound check (kinds 6..31)
    print("    Index: %d\n", handle_slot(h->handle));
    print("   Volume: %d\n", s32(s16(s->vol_base)));
    if (handle_kind(h->handle) != kHandlerBlock) return;
    print("        BlockPtr = 0x%8.8x\n", u32(s->block.addr));
    if (s->block->flags & 0x100) print("      Block Name = %s\n", s->block->names->name);
    u32 id = s->block->bank_id;
    print("         BlockID = %c%c%c%c\n", id >> 24, id >> 16 & 0xff, id >> 8 & 0xff, id & 0xff);
    print("           Sound = 0x%8.8x\n", u32(h->data));
    print("     Sound Index = %d\n", (u32(s->sfx.addr) - u32(s->block->sounds.addr)) / 12);
    print("\t  Next Grain = %d\n", s32(s16(s->next_grain)));
    print("      start tick = %d\n", s32(s->start_tick));
}

// @gow1 003dbed0 @gow2 004461a0
void print_handler(Handler* h, u32 what) {
    u32 handle = h->handle;
    u32 kind = handle_kind(handle);
    if (kind == kHandlerBlock) {
        if (!(what & 1)) return;
        auto* s = static_cast<SoundHandler*>(h);
        u32 index = (u32(s->sfx.addr) - u32(s->block->sounds.addr)) / 12;
        char bank[0x80] = {};    // both start as "" padded with zeros
        char sound[0x80] = {};
        if (s->block->flags & 0x100) {
            BlockNames* names = s->block->names;
            SoundName* e = names->sounds;
            std::strcpy(bank, names->name);   // the 8-character name is not always terminated
            // scans until the sound's entry or the 32nd empty entry (filled entries are not counted)
            s32 empty_left = 32;
            for (;; e++) {
                if (name_word(e) == 0) {
                    if (--empty_left == 0) break;
                } else if (s16(e->index) == s32(index)) {
                    std::strcpy(sound, e->name);
                    break;
                }
            }
        }
        f32 gain = stream_group_gain(s->vol_group);
        f32 vol = f32(s32(s16(h->sound_vol)) + s32(s16(s->vol_mod))) / 127.0f * (f32(s32(s16(h->vol))) * gain);
        print("handle %x (sound %d: %s, bank=%s), starttick=%d, gamevol=%d, actualvol=%.0f, gamepan=%d, "
              "actualpan=%d, regs=%d, %d, %d, %d\n",
              handle, index, sound, bank, s32(s->start_tick), s32(s16(s->vol_base)), f64(vol),
              s32(s16(s->pan_base)), s32(s16(h->pan)), s32(s->regs[0]), s32(s->regs[1]), s32(s->regs[2]),
              s32(s->regs[3]));
    } else if (kind == kHandlerVagStream) {
        if (!(what & 2)) return;
        s32 group = h->vol_group;
        f32 gain = stream_group_gain(group);
        f32 vol = f32(s32(s16(h->vol))) * gain;
        print("handle %x (stream), groupvol=%d, actualvol=%.0f, actualpan=%d\n", handle,
              s32(g_group_volume[group]), f64(vol), s32(s16(h->pan)));
    }
}

// @gow1 003dc1d0 @gow2 004464a0
void print_active_handlers(u32 what) {
    Handler* h = g_active_head;
    print("---------------------- ACTIVE SCREAM SOUNDS ----------------------\n");
    s32 count = 0;
    for (; h; h = h->next_active) {
        count++;
        print_handler(h, what);
    }
    print("..... tick %d had %d sounds playing .....................................\n", get_tick(), count);
}

// @gow1 003dc268 @gow2 00446538
void unregister_handler_type(HandlerType* t) {
    tick_lock();
    for (s32 i = 0; i < s32(t->num_kinds); i++) {
        u32 kind = t->kinds[i];
        if (g_handler_types[kind]) g_handler_types[kind] = nullptr;
    }
    tick_unlock();
}

// @gow1 003dc2f8 @gow2 004465c8
void register_handler_type(HandlerType* t) {
    tick_lock();
    for (s32 i = 0; i < s32(t->num_kinds); i++) {
        u32 kind = t->kinds[i];
        if (g_handler_types[kind]) {
            print("SCREAM: Error registering type!\n");
            hang_forever();   // with the tick lock held
        }
        g_handler_types[kind] = t;
    }
    tick_unlock();
}

// @gow1 003dc3c0 @gow2 00446690
void remove_effect(Handler* h, Effect* e) {
    if (!e) return;
    tick_lock();
    Effect* p = h->effects;
    e->flags &= ~1u;
    if (e == p) {
        h->effects = e->next;
    } else {
        for (; p; p = p->next) {
            if (p->next == e) {
                p->next = e->next;
                break;
            }
        }
    }
    tick_unlock();
}

// @gow1 003dc470 @gow2 00446740
void remove_effect_by_mask(Handler* h, u32 mask) {
    if (Effect* e = find_effect(h, mask)) remove_effect(h, e);
}

// @gow1 003dc4c8 @gow2 00446798
void activate_handler(Handler* h) {
    tick_lock();
    h->next_active = nullptr;
    h->handle |= kHandleActive;
    h->prev_active = nullptr;
    Handler* tail = g_active_tail;
    if (!tail) {
        g_active_tail = h;
        g_active_head = h;
        tick_unlock();
        return;
    }
    if (h != tail) {
        h->prev_active = tail;
        tail->next_active = h;
        g_active_tail = h;
        tick_unlock();
        return;
    }
    tick_unlock();
    print("SCREAM: Crap... active sound list problem!\n");
    hang_forever();
}

namespace {

// takes slot `slot` (handler h) of a pool: new serial number, not active yet
Handler* claim_handler(Handler* h, s32 slot, u32 kind, u32 data) {
    u32 serial = u16(u16(h->handle) + 1);
    h->flags = 0;
    h->data = data;
    h->next_active = nullptr;
    h->prev_active = nullptr;
    h->parent = nullptr;
    h->first_child = nullptr;
    h->next_sibling = nullptr;
    h->handle = serial | u32(slot) << 16 | kind << 24;
    return h;
}

}  // namespace

// First free handler (data == 0) of slots first..end-1 of a pool of `stride`-byte handlers.
// @gow1 003dc580 @gow2 00446850
Handler* alloc_handler_in(void* pool, s32 first, s32 end, u32 kind, s32 stride, u32 data) {
    tick_lock();
    if (first < end) {
        for (s32 slot = first; slot < end; slot++) {
            auto* h = reinterpret_cast<Handler*>(static_cast<u8*>(pool) + slot * stride);
            if (h->data == 0) {
                claim_handler(h, slot, kind, data);
                tick_unlock();
                return h;
            }
        }
    }
    tick_unlock();
    return nullptr;
}

// @gow1 003dc6e0 @gow2 004469b0
Handler* alloc_handler(void* pool, s32 count, u32 kind, s32 stride, u32 data) {
    tick_lock();
    for (s32 slot = 0; slot < count; slot++) {
        auto* h = reinterpret_cast<Handler*>(static_cast<u8*>(pool) + slot * stride);
        if (h->data == 0) {
            claim_handler(h, slot, kind, data);
            tick_unlock();
            return h;
        }
    }
    tick_unlock();
    return nullptr;
}

// Stops the active handlers of the volume groups in group_mask.
// @gow1 003dc820 @gow2 00446af0
void stop_groups(u32 group_mask) {
    Handler* h = g_active_head;   // read before the lock
    tick_lock();
    for (; h; h = h->next_active) {
        if ((group_bit(h->vol_group) & group_mask) && s32(h->handle) < 0) stop_sound(h->handle);
    }
    tick_unlock();
}

// @gow1 003dc8c0 @gow2 00446b90
void continue_handler(Handler* h, s32 children) {
    u32 kind = handle_kind(h->handle);
    if (children) {
        for (Handler* c = h->first_child; c; c = c->next_sibling) continue_handler(c, 1);
    }
    resume_handler_voices(h);
    h->flags &= ~2;
    if (kind <= 7) {
        HandlerType* t = g_handler_types[kind];
        if (t && t->pause) t->pause(h, 0);
    }
}

// @gow1 003dc9b0 @gow2 00446c80
void continue_groups(u32 group_mask) {
    Handler* h = g_active_head;   // read before the lock
    tick_lock();
    for (; h; h = h->next_active) {
        if ((group_bit(h->vol_group) & group_mask) && (h->flags & 2)) continue_handler(h, 1);
    }
    tick_unlock();
}

// @gow1 003dca68 @gow2 00446d38
void pause_handler(Handler* h, s32 children) {
    u32 kind = handle_kind(h->handle);
    if (children) {
        for (Handler* c = h->first_child; c; c = c->next_sibling) pause_handler(c, 1);
    }
    h->flags |= 2;
    pause_handler_voices(h);
    if (kind <= 7) {
        HandlerType* t = g_handler_types[kind];
        if (t && t->pause) t->pause(h, 1);
    }
}

// @gow1 003dcb50 @gow2 00446e20
void pause_groups(u32 group_mask) {
    Handler* h = g_active_head;   // read before the lock
    tick_lock();
    for (; h; h = h->next_active) {
        if ((group_bit(h->vol_group) & group_mask) && !(h->flags & 2)) pause_handler(h, 1);
    }
    tick_unlock();
}

// @gow1 003dcc08 @gow2 00446ed8
Handler* get_handler(u32 handle) {
    if (handle == 0) return nullptr;
    if (handle == 0xffffffffu) {
        report_error(0x64, 0, 0, 0, 0);
        return nullptr;
    }
    u32 kind = handle_kind(handle);
    s32 slot = s32(handle_slot(handle));
    if (kind == kHandlerBlock) {
        if (slot > 0xff) {   // cannot happen (8-bit slot)
            report_error(0x65, handle, 0, 0, 0);
            return nullptr;
        }
        if (g_sound_handlers[slot].handle == handle) return &g_sound_handlers[slot];
    } else if (kind > 7) {
        return nullptr;
    }
    HandlerType* t = g_handler_types[kind];
    if (!t || !t->lookup) return nullptr;
    return t->lookup(handle);
}

// Makes the handler of child_handle the last child of parent.
// @gow1 003dcd28 @gow2 00446ff8
void attach_child(Handler* parent, u32 child_handle) {
    tick_lock();
    Handler* c = get_handler(child_handle);
    if (c) {
        if (c == parent || c->parent) {
            report_error(0x75, 0, 0, 0, 0);
            tick_unlock();
            return;
        }
        Handler* first = parent->first_child;
        c->parent = parent;
        if (!first) {
            parent->first_child = c;
        } else {
            Handler* last = first;
            while (last->next_sibling) last = last->next_sibling;
            last->next_sibling = c;
        }
    }
    tick_unlock();
}

// Frees a handler: its effects, its place in the active list and under its parent. Its children are
// freed too (children != 0, or a parentless handler with children: error 0x78), otherwise they move to
// its parent.
// @gow1 003dce00 @gow2 004470d0
void free_handler(Handler* h, s32 children) {
    if (!children && !h->parent && h->first_child) {
        report_error(0x78, 0, 0, 0, 0);
        children = 1;
    }
    tick_lock();
    if (children) {
        while (h->first_child) free_handler(h->first_child, children);
    }
    if (h->effects) {
        free_effects(h->effects);
        h->effects = nullptr;
    }
    Handler* prev = h->prev_active;
    if (!prev) {
        g_active_head = h->next_active;
    } else if (prev->next_active == h) {
        prev->next_active = h->next_active;
    } else {
        print("list problem 1!\n");
        dump_handle_info(h);
    }
    Handler* next = h->next_active;
    if (!next) {
        g_active_tail = h->prev_active;
    } else if (next->prev_active == h) {
        next->prev_active = h->prev_active;
    } else {
        print("list problem 2!\n");
        dump_handle_info(h);
    }
    if (Handler* parent = h->parent) {
        Handler* first = parent->first_child;
        if (h == first) {
            parent->first_child = h->next_sibling;
        } else {
            Handler* p = first;
            for (;;) {
                if (!p) {   // not among its parent's children
                    tick_unlock();
                    report_error(0x74, 0, 0, 0, 0);
                    return;
                }
                if (p->next_sibling == h) break;
                p = p->next_sibling;
            }
            p->next_sibling = h->next_sibling;
        }
        // the children go to the end of the parent's child list
        Handler* kids = h->first_child;
        for (Handler* c = kids; c; c = c->next_sibling) c->parent = h->parent;
        parent = h->parent;
        if (!parent->first_child) {
            parent->first_child = kids;
        } else {
            Handler* last = parent->first_child;
            while (last->next_sibling) last = last->next_sibling;
            last->next_sibling = kids;
        }
    }
    h->data = 0;
    h->handle &= ~kHandleActive;
    tick_unlock();
}

// Stops a handler (and its children if asked): flags it stopping (4), lets its type stop it, then
// releases (or, immediate / paused, silences) its voices and frees it. A handler stopped a second time is
// stopped immediately with its children.
// @gow1 003dd0a0 @gow2 00447370
void stop_handler(Handler* h, s32 children, s32 immediate, s32 c) {
    if (c != 0 && immediate == 0 && (h->flags & 4)) return;
    tick_lock();
    if (s32(h->handle) >= 0) {
        tick_unlock();
        return;
    }
    bool again = false;
    u8 flags = h->flags;
    h->flags = flags | 4;
    if (flags & 4) {
        again = true;
        immediate = 1;
        children = 1;
    }
    if (children && h->first_child) {
        for (Handler* ch = h->first_child; ch; ch = ch->next_sibling) stop_handler(ch, children, immediate, c);
        if (s32(h->handle) >= 0) {
            tick_unlock();
            return;
        }
    }
    u32 kind = handle_kind(h->handle);
    if (kind == kHandlerAme) {
        u8* state = ptr<u8>(*ptr<be<u32>>(u32(h->data) + 0x18) + 6);   // AME data: clear bit 1
        *state &= ~2;
    } else if (kind == kHandlerBlock) {
        auto* s = static_cast<SoundHandler*>(h);
        if (again) {
            stop_sound_script(s, 1, c);
        } else if (stop_sound_script(s, immediate, c) != 0) {
            tick_unlock();
            return;
        }
    } else {
        HandlerType* t = g_handler_types[kind];   // no bound check on the kind
        if (t && t->stop) t->stop(h, immediate);
        tick_unlock();
        return;
    }
    tick_lock();
    if (immediate != 0 || (h->flags & 2)) {
        kill_voices(&h->voices, 1);
    } else {
        key_off_voices(&h->voices, 1);
    }
    tick_unlock();
    if (s32(h->handle) < 0) free_handler(h, 0);
    tick_unlock();
}

// Once per tick: runs every active handler (block sounds' grains, other types' update callback) and its
// effects; stops the ones that are done.
// @gow1 003dd328 @gow2 004475f8
void update_handlers() {
    for (Handler* h = g_active_head; h; h = h->next_active) {
        u32 kind = handle_kind(h->handle);
        if (kind == kHandlerBlock) {
            if (!(h->flags & 2) && sound_run_grains(static_cast<SoundHandler*>(h)) != 0) {
                stop_handler(h, 1, 0, 0);
                continue;
            }
        } else if (kind <= 7) {
            HandlerType* t = g_handler_types[kind];
            if (t && t->update && t->update(h) != 0) {
                stop_handler(h, 1, 0, 0);
                continue;
            }
        }
        if (h->effects && !(h->flags & 2) && run_effects(h->effects, h) != 0) stop_handler(h, 1, 0, 0);
    }
    if (g_8126a4 != 0 && g_8126a8 > 0) g_8126a8 -= 1;
}

// Unlinks and stops the first child of parent whose data is `data`; 1 if there was one.
// @gow1 003dd480 @gow2 00447750
s32 stop_child_with_data(Handler* parent, u32 data) {
    Handler* first = parent->first_child;
    Handler* c = first;
    for (; c; c = c->next_sibling) {
        if (u32(c->data) == data) break;
    }
    if (!c) return 0;
    if (first == c) {
        parent->first_child = c->next_sibling;
    } else {
        for (Handler* p = first; p;) {
            Handler* n = p->next_sibling;
            if (n == c) {
                p->next_sibling = c->next_sibling;
                break;
            }
            p = n;
        }
    }
    c->parent = nullptr;
    stop_handler(c, 1, 0, 0);
    return 1;
}

// @gow1 003dd548 @gow2 00447818
void stop_all_handlers() {
    Handler* h = g_active_head;   // read before the lock
    tick_lock();
    for (; h; h = h->next_active) {
        if (s32(h->handle) >= 0) print("testing deactivated handler on the active list!\n");
        if (!h->parent && !(h->flags & 4)) stop_handler(h, 1, 1, 0);
    }
    VoiceFlags all;
    for (auto& w : all.bits) w = 0xffffffffu;
    kill_voices(&all, 1);
    tick_unlock();
    while (g_active_head) sys_timer_usleep(33000);
}

// @gow1 003dd658 @gow2 00447928
void stop_handle(u32 handle, s32 children, s32 immediate, s32 c) {
    if (Handler* h = get_handler(handle)) stop_handler(h, children, immediate, c);
}

// @gow1 003dd6d8 @gow2 004479a8
void stop_sounds_of(u32 data, s32 immediate, s32 c) {
    for (Handler* h = g_active_head; h; h = h->next_active) {
        if (u32(h->data) == data) stop_handle(h->handle, 1, immediate, c);
    }
}

// @gow1 003dd768 @gow2 00447a38
s32 get_tick() { return g_tick; }

// @gow1 003dd778 @gow2 00447a48
void set_tick(s32 tick) { g_tick = tick; }

}  // namespace gowc::snd
