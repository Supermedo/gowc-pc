// SuperMedo God of War Collection PC - decompiled GOW2: a creature's moves (GOW2 only; GOW1's combat controller
// plays one move at a time, GOW2's "hit volume set" keeps a list of them). The set (the creature's +0x1c0, built in
// creature2.cpp): +0x30 the creature, +0x40 its template, +0x44 its volume data, +0xa8 the list of active moves
// (nodes {next, prev, move} from the node pool 0x7efb84), +0xb0 the move that owns the creature's animation, +0xb4
// a 4-entry stack. A move (from the pool 0x58bad0 of the creature's level heap, 0x2c0+ bytes): +0 its set, +4 the
// animation eval it plays, +0x18 0x20 bytes of 0xff, +0x38..+0x47 sixteen flags, +0x48 an empty ring, +0x50 the frame
// it last ran its events, +0x54.. (0xe3404), +0x64, +0x68 its move set entry, +0x6c the entry's data, +0x2b0 /
// +0x2b4 flags (8: it owns the animation), +0x2b8 an 8-entry stack (+0x2c0).
// A move set entry ("set"): +0 the move data (self-relative; +0 the speed and +2 the blend as half floats, +4 flags,
// +8 the animation's name hash, +0xc the event id), +8 flags (0x8000 none, 0x10000 nothing, 0x20000 a choice: 0xe3c00
// picks the entry, 0x40000 keeps the other moves), +0x14 the start point (half float), +0x1f the event's argument.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <initializer_list>

#include "gow2/engine/pc_frames2.h"   // PC: per-frame shares at an unlocked frame rate
#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/core/quat.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/engine/model_obj.h"
#include "gow2/engine/dyna_desc.h"
#include "gow2/game/follow_cam2.h"

extern "C" {
extern gowc::be<gowc::f32> g_0056baec;   // the frame step in seconds (PC test log)
extern gowc::u8 g_005775b8[0x3b4];       // the hero state (+0x95: kind 9 move entries allowed)
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block
extern gowc::be<gowc::u32> g_00577968;   // the player
extern gowc::be<gowc::u32> g_00577658;   // the hero state flags (0x200 god blades, 0x7c00 an item in hand)
extern gowc::u8 g_0058bad0[];            // the moves' dyna descriptor ("tMove..." pool)
extern gowc::u8 g_0057796c[];            // the move sound player

// not decompiled yet (GOW2)
extern gowc::be<gowc::u32> g_00577518;   // the object handle table
extern gowc::be<gowc::u32> g_00576758;   // (nonzero: no move choice by the animation)
extern gowc::be<gowc::s32> g_00577de8;   // the game flow's state (GOW1 0x53b080)
extern gowc::be<gowc::u32> g_007eec74[];   // the instances' child-list slots by class
}

#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void**, unsigned long*);
#else
#include <execinfo.h>
static inline unsigned short RtlCaptureStackBackTrace(unsigned long, unsigned long max_n, void** bt, unsigned long*) {
    int n = ::backtrace(bt, int(max_n));
    return n > 0 ? static_cast<unsigned short>(n) : 0;
}
#endif

namespace gowc::engine {
void anim_player_seek_clip2(u8* player, u32 idx, f32 t);     // 0x20f140 (anim_clip_evals2.cpp)
f32 class3_eval_dt2(u8* e);                                                          // 0x2267d0
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32 max, s32 a, s32 b);   // 0x20f384 (model2.cpp)
s32 anim_player_clip_evals2(Obj* anim, u32 idx, u32 layer, bep<u8>* out, s32 max);   // 0x20f01c
void anim_player_clip_rate2(f32 rate, Obj* anim, u32 idx);                           // 0x20e3ec
void anim_player_clip_start_at2(f32 t, Obj* anim, u32 idx);                          // 0x20f0b0

// @gow2 00224bb0  (GOW1 anim_record_find_group 0x13247c; GOW2's group hash is at +0x2c) the record's group named
// `hash`, null if none
u8* anim_record_find_group2(u8* record, u32 hash) {
    const u32 groups = *reinterpret_cast<be<u16>*>(record + 0x12);
    for (u32 g = 0; g < groups; ++g) {
        u8* group = ptr<u8>(addr_of(record) + u32(*reinterpret_cast<be<u32>*>(record + 0x18 + 4 * g)));
        if (u32(*reinterpret_cast<be<u32>*>(group + 0x2c)) == hash) return group;
    }
    return nullptr;
}

// @gow2 00224c10  (GOW1 anim_record_find_anim 0x1324dc; GOW2's clips at +0x34, their hash at +0x20) the index,
// counted over all groups, of the animation named `hash`; only groups with flag 0x40 (any_kind 0) or 0x20
// (otherwise) are searched. -1 if none.
s32 anim_record_find_anim2(u8* record, u32 hash, s32 any_kind) {
    const u32 groups = *reinterpret_cast<be<u16>*>(record + 0x12);
    if (groups == 0) return -1;
    const s32 a = any_kind < 0 ? -any_kind : any_kind;
    const u32 mask = ((u32(s32(a - 1) >> 26)) & 0x20) + 0x20;
    s32 base = 0;
    for (u32 g = 0;;) {
        u8* group = ptr<u8>(addr_of(record) + u32(*reinterpret_cast<be<u32>*>(record + 0x18 + 4 * g)));
        const u32 count = *reinterpret_cast<be<u32>*>(group + 0x0c);
        if ((u32(*reinterpret_cast<be<u32>*>(group + 0x08)) & mask) != 0 && count != 0) {
            for (u32 i = 0; i < count; ++i) {
                u8* clip = ptr<u8>(addr_of(group) + u32(*reinterpret_cast<be<u32>*>(group + 0x34 + 4 * i)));
                if (u32(*reinterpret_cast<be<u32>*>(clip + 0x20)) == hash) return base + s32(i);
            }
        }
        if (++g == groups) return -1;
        base += s32(count);
    }
}
}  // namespace gowc::engine

namespace gowc::mem { Heap* heap_of(u32 addr); void free_checked(void* p); }   // 0x2624fc, 0x262bf0

namespace gowc::game {
u8* move_event_pick2(u8* m, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);   // 0xe6a78 (hit_volume2.cpp)
void hv_move_event2(u8* hv, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want);  // 0xec504 (hit_volume2.cpp)
}  // namespace gowc::game

namespace gowc::game {
void stats_move_note2(u8* st, const u8* data);   // 0x89fb0 (game_flow2.cpp)

void hit_volumes_off2(u8* hv, u32 m);   // 0xe555c
u8* hv_choice_pick2(u8* hv, u8* set);   // 0xe3c00 (below)
s32 ai_test2(u8* t, u8* c, u8* obj);    // 0x12774 (ai_decide2.cpp)
void hit_volumes_set2(f32 t, void* hv, u8* set, u32 now);   // 0xec2e0 (reactive2.cpp)
void hv_follow_set2(u8* hv, u8* set);   // 0xec424
void move_events2(u8* m);               // 0xea0ec (move_events2.cpp)
u8* hit_volumes_tied2(u8* hv);          // 0xe4f54 (move_events2.cpp)
u8* screen_obj2();   // 0x11f528 (camera_object2.cpp)
s32 magic_ready2(u8* p, be<u32>* ready);   // 0x904ec (player_hud2.cpp)
u8 hero_item_byte2(u32 item);              // 0x89a50 (hero_stats2.cpp)
s32 move_entry_test2(u8* hv, u32 cur, u8* e, be<s32>* rank, s32 kind, u32 bits, u32 tgt, s32 tmove, s32 tcls, s32 thp,
                     u32 want);   // 0xe63c8
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);   // 0x1fc8c (script_frame2.cpp)

namespace {
using VFn = void (*)();
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
be<u32>& w(void* base, u32 off) { return at<be<u32>>(base, off); }
be<f32>& f(void* base, u32 off) { return at<be<f32>>(base, off); }
u8* p8(u32 a) { return ptr<u8>(a); }
u8* rel(u8* at_) {
    const u32 o = *reinterpret_cast<be<u32>*>(at_);
    return o ? ptr<u8>(addr_of(at_) + o) : nullptr;   // (32-bit wrap: offsets may be negative)
}
template <class R = void, class... A>
R vcall(void* o, u32 slot, A... a) {
    auto* vt = ptr<const VFn>(u32(w(o, 0)));
    return reinterpret_cast<R (*)(void*, A...)>(vt[slot])(o, a...);
}
// a half float (sign bit 15, the rest the exponent and mantissa's top) as the PS3 widens it: the bits moved up and
// divided by 2^-112
f32 half2(u16 h) {
    const u32 bits = (u32(h & 0x8000) << 16) | (u32(h & 0x7fff) << 13);
    return std::bit_cast<f32>(bits) / std::bit_cast<f32>(0x07800000u);
}
// the clip with the index `idx` counted over the record's groups (null past the end or in a group with flag 0x20000)
u8* record_clip2(u8* rec, u32 idx) {
    const u32 groups = at<be<u16>>(rec, 0x12);
    for (u32 g = 0; g < groups; ++g) {
        u8* grp = ptr<u8>(addr_of(rec) + u32(w(rec, 0x18 + 4 * g)));
        const u32 n = w(grp, 0xc);
        if (idx < n) {
            if (u32(w(grp, 8)) & 0x20000) return nullptr;
            return ptr<u8>(addr_of(grp) + u32(w(grp, 0x34 + 4 * idx)));
        }
        idx -= n;
    }
    return nullptr;
}
}  // namespace

// @gow2 000ec328  the set `hv` takes its own entry with id `id` (one of its table's (+0x40) entries, +0x14: low 12
// bits the count, the rest the list's offset; each list word a self-relative pointer to an entry, +0xc its id): `set`
// copied to +0x78 (0x25 bytes) with its first word pointing at that entry, then made current (0xec2e0, now, t -1).
// Nothing when it has no such entry
void hv_take_set2(u8* hv, const u8* set, u32 id) {
    u8* tab = p8(w(hv, 0x40)) + 0x14;
    const u32 word = w(tab, 0);
    const s32 n = s32(word & 0xfff);
    if (n <= 0) return;
    u8* list = word ? p8(addr_of(tab) + u32(s32(word) >> 12)) : nullptr;
    u8* e = nullptr;
    for (s32 i = 0;; i++) {
        if (i >= n) return;
        u8* slot = list + 4 * i;
        const u32 v = w(slot, 0);
        e = v ? p8(addr_of(slot) + v) : nullptr;   // (self-relative, 32-bit)
        if (u32(w(e, 0xc)) == id) break;
    }
    u8* d = hv + 0x78;
    for (u32 o = 0; o < 0x24; o += 4) w(d, o) = u32(*reinterpret_cast<const be<u32>*>(set + o));
    d[0x24] = set[0x24];
    w(d, 0) = u32(addr_of(e) - addr_of(d));
    hit_volumes_set2(-1.0f, hv, d, 1);
}

// @gow2 000ec424  the set `hv` follows `set`: it takes its own entry with the id of the entry `set` points at
// (its first word, self-relative; +0xc)
void hv_follow_set2(u8* hv, u8* set) {
    const u32 v = w(set, 0);
    u8* e = v ? p8(addr_of(set) + v) : nullptr;
    hv_take_set2(hv, set, w(e, 0xc));
}

// @gow2 000ce3f0  the index of the animation named `hash` on the player's record (+0x1c): a group's first index
// (+4), else a single animation's (-1: none)
s32 anim_index_of2(u8* player, u32 hash) {
    u8* rec = p8(w(player, 0x1c));
    if (u8* g = engine::anim_record_find_group2(rec, hash)) return s32(u32(w(g, 4)));
    return engine::anim_record_find_anim2(rec, hash, 0);
}

// @gow2 000ce45c  the controller's main player (+0x90) plays the animation named `hash` at once (blend -1), when it
// has one. Checked against the asm.
void anim_ctl_play_now2(u8* ctl, u32 hash) {
    u8* pl = p8(w(ctl, 0x90));
    const s32 idx = anim_index_of2(pl, hash);
    if (idx != -1) engine::anim_play_clip2(-1.0f, reinterpret_cast<engine::Obj*>(pl), u32(idx), nullptr, 0, 1, 0);
}

// @gow2 000cebe0  the controller's players (the main one +0x90, then the ring +0x94) seeked to time `t` in their
// animation named `hash` (those without it left). Checked against the asm.
void anim_ctl_seek_all2(u8* ctl, u32 hash, f32 t) {
    u8* main = p8(w(ctl, 0x90));
    if (const s32 idx = anim_index_of2(main, hash); idx != -1) engine::anim_player_seek_clip2(p8(w(ctl, 0x90)), u32(idx), t);
    u8* head = ctl + 0x94;
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
        u8* pl = p8(w(p8(n), 8));
        if (const s32 idx = anim_index_of2(pl, hash); idx != -1) engine::anim_player_seek_clip2(pl, u32(idx), t);
    }
}

// @gow2 000ce4bc  every other animation player of the controller (the ring +0x94, nodes {next, prev, player}) plays
// the animation named `hash` too (blended by `blend`, from `start` of its length at `speed`; +0x38 its index); a
// player without it is reset and restarted unless the controller's +0x100 has bit 0
void anim_ctl_play_others2(f32 speed, f32 blend, f32 start, u8* ctl, u32 hash) {
    u8* head = ctl + 0x94;
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
        u8* pl = p8(w(p8(n), 8));
        auto* anim = reinterpret_cast<engine::Obj*>(pl);
        const s32 idx = anim_index_of2(pl, hash);
        if (idx == -1) {
            if (u32(w(ctl, 0x100)) & 1) continue;
            engine::anim_player_reset(anim, 0, 1);
            engine::anim_player_restart(anim);
            continue;
        }
        engine::anim_play_clip2(blend, anim, u32(idx), nullptr, 0, 1, 1);
        bep<u8> evals[0x40];
        if (engine::anim_player_clip_evals2(anim, u32(idx), 0, evals, 0x40) == 0) continue;
        u8* e = evals[0].get();
        if (!e) continue;
        const u32 clip = w(e, 0x3c);
        const f32 len = clip ? f32(f(p8(clip), 0x14)) : 0.0f;
        engine::anim_player_clip_start_at2(len * start, anim, u32(idx));
        engine::anim_player_clip_rate2(speed, anim, u32(idx));
        w(pl, 0x38) = u32(idx);
    }
}

// @gow2 000ce678  (GOW1 stance_play_clip 0xbbae8, with the controller's other players) the controller's clip `clip`
// played on its animation player (+0x90; blended by `blend`) and on its other players (by the clip's name hash: a
// blend group's +0x2c, else the clip's +0x20), from `start` of its length at the rate `speed`: the layer-0 channel's
// first live eval (null when there is none, or for clip -1, which empties the held evals). Unless that eval is a
// blend (+0x30 0x108) the controller takes it: its clip (+0xa0), the held evals (+0xac.., +0xcc their count; the
// first one's +0x44 cleared before; the speed into the first one's +0x50 -> +0x54 when +0x9c's flag 8 is set), +0xa8 0
u8* anim_ctl_play_clip2(f32 speed, f32 blend, f32 start, u8* ctl, u32 clip) {
    auto* anim = reinterpret_cast<engine::Obj*>(p8(w(ctl, 0x90)));
    if (s32(clip) == -1) {
        at<be<u16>>(ctl, 0xcc) = 0;
        return nullptr;
    }
    engine::anim_play_clip2(blend, anim, clip, nullptr, 0, 1, 1);
    // the clip's name hash: a blend group's own (+0x2c), else the clip's (+0x20); the PS3 reads address 0x20 for a
    // clip past the record's end
    u8* rec = p8(w(reinterpret_cast<u8*>(anim), 0x1c));
    u32 hash = 0;
    {
        u32 idx = clip;
        const u32 groups = at<be<u16>>(rec, 0x12);
        for (u32 g = 0; g < groups; ++g) {
            u8* grp = ptr<u8>(addr_of(rec) + u32(w(rec, 0x18 + 4 * g)));
            const u32 n = w(grp, 0xc);
            if (idx < n) {
                const u32 fl = w(grp, 8);
                if (fl & 0x20000) break;
                if (fl & 0x20) hash = w(grp, 0x2c);
                else hash = w(ptr<u8>(addr_of(grp) + u32(w(grp, 0x34 + 4 * idx))), 0x20);
                break;
            }
            idx -= n;
        }
    }
    anim_ctl_play_others2(speed, blend, start, ctl, hash);
    bep<u8> evals[0x40];
    const s32 n = engine::anim_player_clip_evals2(anim, clip, 0, evals, 0x40);
    if (n == 0 || !evals[0]) return nullptr;
    u8* e = evals[0].get();
    const u32 c = w(e, 0x3c);
    const f32 len = c ? f32(f(p8(c), 0x14)) : 0.0f;
    engine::anim_player_clip_start_at2(len * start, anim, clip);
    engine::anim_player_clip_rate2(speed, anim, clip);
    if (u32(w(e, 0x30)) & 0x108) return e;
    w(ctl, 0xa0) = clip;
    if (u16(at<be<u16>>(ctl, 0xcc)) != 0) w(p8(w(ctl, 0xac)), 0x44) = 0u;
    for (s32 i = 0; i < n; ++i) w(ctl, 0xac + 4 * i) = addr_of(evals[i].get());
    if (w(ctl, 0xac) && w(ctl, 0x9c) && (u16(at<be<u16>>(p8(w(ctl, 0x9c)), 0)) & 8))
        f(p8(w(p8(w(ctl, 0xac)), 0x50)), 0x54) = f(p8(w(ctl, 0x88)), 0x15c);
    at<be<u16>>(ctl, 0xcc) = u16(n);
    w(ctl, 0xa8) = 0u;
    return e;
}

// @gow2 000e3404  the move's event state cleared (+0x54..+0x57 0, +0x58 / +0x5c / +0x60 -1)
void move_events_clear2(u8* m) {
    m[0x54] = 0;
    w(m, 0x58) = 0xffffffffu;
    w(m, 0x60) = 0xffffffffu;
    w(m, 0x5c) = 0xffffffffu;
    m[0x57] = 0;
    m[0x56] = 0;
    m[0x55] = 0;
}

// @gow2 000e4218  a move from the pool 0x58bad0 of the level's heap (+0x9c; null: none)
void* move_alloc2(u8* level) {
    mem::Pool* pool = engine::dyna_pool_find(g_0058bad0, ptr<mem::Heap>(u32(w(level, 0x9c))));
    return pool ? mem::pool_alloc(pool) : nullptr;
}

// @gow2 000e46b0  the active move (list +0xa8) playing `set` (its +0x6c -> +0xc); 0: none
u32 hit_volumes_find2(u8* hv, u32 set) {
    for (u32 n = w(hv, 0xa8); n != addr_of(hv + 0xa8); n = w(p8(n), 0)) {
        const u32 m = w(p8(n), 8);
        if (u32(w(p8(w(p8(m), 0x6c)), 0xc)) == set) return m;
    }
    return 0;
}

// @gow2 000e55ec  the move `m` taken off the set (none: the one owning the animation, +0xb0, if any)
void hit_volumes_drop2(u8* hv, u32 m) {
    if (m) {
        hit_volumes_off2(hv, m);
        return;
    }
    if (const u32 own = w(hv, 0xb0)) hit_volumes_off2(hv, own);
}

// @gow2 000e5618  every active move that does not own the animation (+0x2b4 bit 8 clear) taken off the set
void hit_volumes_drop_others2(u8* hv) {
    for (u32 n = w(hv, 0xa8); n != addr_of(hv + 0xa8);) {
        const u32 m = w(p8(n), 8);
        n = w(p8(n), 0);
        if (!(u32(w(p8(m), 0x2b4)) & 8)) hit_volumes_off2(hv, m);
    }
}

// @gow2 000e55ac  the first active move playing the animation named `hash` (its data +0x6c -> +8) taken off
void hit_volumes_drop_named2(u8* hv, u32 hash) {
    for (u32 n = w(hv, 0xa8); n != addr_of(hv + 0xa8);) {
        const u32 m = w(p8(n), 8);
        n = w(p8(n), 0);
        if (u32(w(p8(w(p8(m), 0x6c)), 8)) == hash) {
            hit_volumes_off2(hv, m);
            return;
        }
    }
}

// @gow2 000ebafc @gow2 000ed854  the move `m` started from the entry `set` with the animation `clip`: linked onto the set's list,
// its fields reset, event 0x40b posted for the creature's instance (the data's id, the entry's argument), the clip
// played on the creature's animation controller (slot 13) at the data's speed and blend (scaled by the template's
// first block +4 / +8) from `t` (-1: the entry's start point); a move whose eval is not a blend owns the animation
// (+0xb0, flag 8). Its events (and, unless the creature's +0x168 has 0x2000, every active move's) run once this
// frame. A creature with +0x16c bit 0x200000 plays the move's sound (unless data flag 8 or move flags 0xe600000) and
// clears the player's +0x18. When any move (or the volume data's +0x5c) has flag 0x200000, the tied creature's set
// follows the entry, and with +0x168 bit 0x4000 the screen object's creature's set too (its +0x4c the creature's
// first actor handle, +0x70 0.1).
void move_start2(f32 t, u8* m, u8* hv, u8* set, u32 clip) {
    // the ring +0x48 empty; the 8-entry stack at +0x2c0
    w(m, 0x4c) = addr_of(m + 0x48);
    w(m, 0x48) = addr_of(m + 0x48);
    m[0x2be] = 0;
    w(m, 0x2b8) = addr_of(m + 0x2c0);
    m[0x2bc] = 8;
    m[0x2bd] = 0xff;
    m[0x2bf] = 0;
    // onto the end of the set's list
    u8* node = static_cast<u8*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    u8* head = hv + 0xa8;
    w(node, 4) = 0u;
    w(node, 8) = addr_of(m);
    const u32 last = w(head, 4);
    w(head, 4) = addr_of(node);
    w(node, 0) = addr_of(head);
    w(p8(last), 0) = addr_of(node);
    w(node, 4) = last;
    w(m, 4) = 0u;
    w(m, 0x2b0) = 0u;
    w(m, 0x2b4) = 0u;
    w(m, 0x50) = 0xffffffffu;
    w(m, 0) = addr_of(hv);
    for (u32 i = 0; i < 16; ++i) m[0x38 + i] = 0;
    std::memset(m + 0x18, 0xff, 0x20);
    w(m, 0x64) = 0u;
    u8* data = rel(set);
    w(m, 0x6c) = addr_of(data);
    w(m, 0x68) = addr_of(set);
    move_events_clear2(m);
    u8* creature = p8(w(hv, 0x30));
    script_event_post2(0x40b, w(data, 0xc), u32(s32(s8(set[0x1f]))), 0, w(creature, 4));
    if (std::getenv("GOWC_MOVENAMES")) {   // (n1 test aid: the move data's first bytes and "MOV_" strings near it)
        std::fprintf(stderr, "[movedata] %08x at %08x:", u32(w(data, 0xc)), addr_of(data));
        for (u32 i = 0; i < 0x20; ++i) std::fprintf(stderr, " %02x", data[i]);
        for (s32 d = -0x400; d < 0x400; ++d) {
            const char* q = reinterpret_cast<const char*>(data + d);
            if (q[0] == 'M' && q[1] == 'O' && q[2] == 'V' && q[3] == '_') std::fprintf(stderr, " [%+d %.40s]", d, q);
        }
        std::fprintf(stderr, "\n");
    }
    u8* ctl = p8(vcall<u32>(creature, 13));
    u8* tb = rel(p8(w(hv, 0x40)));
    if (t == -1.0f) t = half2(at<be<u16>>(set, 0x14));
    const f32 speed = half2(at<be<u16>>(data, 0)) * f32(f(tb, 4));
    const f32 blend = half2(at<be<u16>>(data, 2)) * f32(f(tb, 8));
    u8* e = anim_ctl_play_clip2(speed, blend, t, ctl, clip);
    w(m, 4) = addr_of(e);
    if (!(u32(w(e, 0x30)) & 0x108)) {
        w(hv, 0xb0) = addr_of(m);
        w(m, 0x2b4) = u32(w(m, 0x2b4)) | 8u;
    }
    const u32 frame = u32(render::g_video.frame);   // (0x822664)
    if (u32(w(m, 0x50)) != frame) {
        w(m, 0x50) = frame;
        move_events2(m);
    }
    if (u32(w(creature, 0x16c)) & 0x200000) {
        if (!(data[4] & 8) && !(u32(w(m, 0x2b0)) & 0x0e600000u)) stats_move_note2(g_0057796c, data);
        w(p8(u32(g_00577968)), 0x18) = 0u;
    }
    if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) {
        for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
            u8* v = p8(w(p8(n), 8));
            if (u32(w(v, 0x50)) != frame) {
                w(v, 0x50) = frame;
                move_events2(v);
            }
        }
    }
    u32 any = u32(w(p8(w(hv, 0x44)), 0x5c)) & 0x200000;
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) any |= u32(w(p8(w(p8(n), 8)), 0x2b0)) & 0x200000;
    if (!any) return;
    if (u8* tied = hit_volumes_tied2(hv)) hv_follow_set2(p8(w(tied, 0x1c0)), set);
    if (!(u32(w(creature, 0x168)) & 0x4000)) return;
    u8* scr = screen_obj2();
    u8* other = p8(w(p8(w(scr, 4)), 0x1c0));
    u32 h = 0;
    if (const u32 ring = w(p8(w(creature, 4)), 0xf4)) {
        for (u32 n = w(p8(ring), 0); n != ring; n = w(p8(n), 0)) {
            const u32 v = w(p8(n), 8);
            if ((v & 0xe0000000u) == 0) {
                h = v;
                break;
            }
        }
    }
    w(other, 0x4c) = h;
    f(other, 0x70) = 0.1f;
    hv_follow_set2(other, set);
}

// @gow2 000ebfe8  the set's move entry `set` started at once (at `t`; -1: its own start point): a choice entry
// (flag 0x20000) picks its entry first; flag 0x10000: nothing; 0x8000: only `drop` (if any) taken off. Otherwise
// the animation its data names (+8) on the creature's controller (none: nothing); unless the entry keeps the other
// moves (0x40000) or the data has flag 8, `drop` (or every move not owning the animation) is taken off; the move
// playing the same animation (a blend clip, flags 0x108) or the one owning the animation is taken off; a new move
// from the creature's level pool started with it
void hit_volumes_start_now2(f32 t, u8* hv, u32 drop, u8* set) {
    u32 flags = w(set, 8);
    if (flags & 0x20000) {
        set = hv_choice_pick2(hv, set);
        flags = w(set, 8);
    }
    if (flags & 0x10000) return;
    if (flags & 0x8000) {
        if (drop) hit_volumes_drop2(hv, drop);
        return;
    }
    u8* data = rel(set);
    if (data == nullptr) return;
    u8* creature = p8(w(hv, 0x30));
    u8* ctl = p8(vcall<u32>(creature, 13));
    const s32 clip = anim_index_of2(p8(w(ctl, 0x90)), w(data, 8));
    if (clip == -1) return;
    if (!(u32(w(set, 8)) & 0x40000) && !(data[4] & 8)) {
        if (drop) hit_volumes_drop2(hv, drop);
        else hit_volumes_drop_others2(hv);
    }
    u8* c = record_clip2(p8(w(p8(w(ctl, 0x90)), 0x1c)), u32(clip));
    // (the PS3 reads address 0 for a clip past the record's end)
    if (c && (u32(w(c, 0)) & 0x108)) hit_volumes_drop_named2(hv, w(data, 8));
    else hit_volumes_drop2(hv, 0);
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* il = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(w(creature, 4)))));
    u8* m = static_cast<u8*>(move_alloc2(p8(w(il, 0x88))));
    move_start2(t, m, hv, set, u32(clip));
}


// @gow2 000e4b18  (GOW1 0xcb048) every object the move holds (the ring +0x48) let go (its +4 |= 3) and its node freed
void move_let_go2(u8* m) {
    u8* head = m + 0x48;
    for (u32 n = w(head, 0); n != addr_of(head);) {
        u8* nd = p8(n);
        n = w(nd, 0);
        u8* o = p8(w(nd, 8));
        at<be<u16>>(o, 4) = u16(at<be<u16>>(o, 4) | 3);
        const u32 prev = w(nd, 4);
        w(p8(prev), 0) = w(nd, 0);
        const u32 next = w(nd, 0);
        w(nd, 0) = 0u;
        w(p8(next), 4) = prev;
        w(nd, 4) = 0u;
        mem::pool_free(mem::g_heaps.pool_12.get(), nd);
    }
}

// @gow2 000ce994  the controller plays the animation named `hash` (anim_ctl_play_clip2 by its index)
u8* anim_ctl_play_named2(f32 speed, f32 blend, f32 start, u8* ctl, u32 hash) {
    return anim_ctl_play_clip2(speed, blend, start, ctl, u32(anim_index_of2(p8(w(ctl, 0x90)), hash)));
}

// @gow2 000e5244 @gow2 000e5cf4  the move ended: unless the creature's level owner has flag 2, event 0x417 (the data's id) when its
// eval has reached its clip's end (time + a frame over the length >= 1); the objects it holds let go; the set's
// animation owner cleared when it owned it, else (owner without flag 2) the move's animation played again from its
// start; off the set's list; its heap stack (+0x2b8, when +0x2bf) freed and its ring (+0x48) emptied
void move_end2(u8* m) {
    u8* hv = p8(w(m, 0));
    u8* creature = p8(w(hv, 0x30));
    engine::ObjClass* c1 = engine::obj_class_by_index(engine::kClassInstance);
    auto* il = static_cast<u8*>(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(w(creature, 4)))));
    u8* owner = p8(w(il, 0x88));
    const bool keep = (u16(at<be<u16>>(owner, 8)) & 2) != 0;
    if (!keep) {
        u8* e = p8(w(m, 4));
        const f32 time = f(e, 0xc);
        const f32 dt = engine::class3_eval_dt2(e);
        f32 len = 0.0f;
        if (const u32 c = w(e, 0x3c)) len = f(p8(c), 0x14);
        const f32 at_ = (time + dt) / len;
        if (static const char* me = std::getenv("GOWC_MOVEEND"); me && std::strtoul(me, nullptr, 16) == u32(w(p8(w(m, 0x6c)), 0xc)))   // (n1 test aid: that move's end, how far its clip got)
            std::fprintf(stderr, "[moveend] %08x inst %08x at %.3f (time %.3f len %.3f)\n", u32(w(p8(w(m, 0x6c)), 0xc)),
                         u32(w(creature, 4)), at_, time, len);
        if (std::getenv("GOWC_MOVEEND_BT") && std::getenv("GOWC_MOVEEND") && std::strtoul(std::getenv("GOWC_MOVEEND"), nullptr, 16) == u32(w(p8(w(m, 0x6c)), 0xc))) {   // (n1 test aid: who ended it; map with llvm-symbolizer --obj=gow2.exe)
            void* bt[10];
            const unsigned short n = RtlCaptureStackBackTrace(0, 10, bt, nullptr);
            std::fprintf(stderr, "[moveend] bt");
            for (unsigned short i = 0; i < n; i++) std::fprintf(stderr, " %p", bt[i]);
            std::fprintf(stderr, "\n");
        }
        if (!(at_ <= 0.0f) && !(at_ < 1.0f))
            script_event_post2(0x417, w(p8(w(m, 0x6c)), 0xc), 0, 0, w(creature, 4));
    }
    move_let_go2(m);
    if (u32(w(m, 0x2b4)) & 8) {
        w(hv, 0xb0) = 0u;
    } else if (!keep) {
        u8* ctl = p8(vcall<u32>(creature, 13));
        u8* tb = rel(p8(w(hv, 0x40)));
        u8* data = p8(w(m, 0x6c));
        const f32 speed = half2(at<be<u16>>(data, 0)) * f32(f(tb, 4));
        const f32 blend = half2(at<be<u16>>(data, 2)) * f32(f(tb, 8));
        w(m, 4) = addr_of(anim_ctl_play_named2(speed, blend, 0.0f, ctl, w(data, 8)));
    }
    // off the set's list (the PS3 assumes it is there)
    u8* head = p8(w(m, 0)) + 0xa8;
    u8* nd = nullptr;
    for (u32 n = w(head, 0); n != addr_of(head); n = w(p8(n), 0)) {
        if (u32(w(p8(n), 8)) == addr_of(m)) {
            nd = p8(n);
            break;
        }
    }
    if (nd) {
        const u32 prev = w(nd, 4);
        w(p8(prev), 0) = w(nd, 0);
        const u32 next = w(nd, 0);
        w(nd, 0) = 0u;
        w(p8(next), 4) = prev;
        w(nd, 4) = 0u;
        mem::pool_free(mem::g_heaps.pool_12.get(), nd);
    }
    if (m[0x2bf] && w(m, 0x2b8)) mem::free_checked(p8(w(m, 0x2b8)));
    u8* ring = m + 0x48;
    for (u32 n = w(ring, 0); n != addr_of(ring);) {
        u8* x = p8(n);
        n = w(x, 0);
        mem::pool_free(mem::g_heaps.pool_12.get(), x);
    }
    w(ring, 4) = addr_of(ring);
    w(ring, 0) = addr_of(ring);
}

// @gow2 000e432c  a move back to the move pool (0x58bad0) of the heap holding it
void move_free2(u8* m) {
    if (mem::Pool* pool = engine::dyna_pool_find(g_0058bad0, mem::heap_of(addr_of(m)))) mem::pool_free(pool, m);
}

// @gow2 000e555c  the move `m` (none: nothing) taken off the set: ended and freed
void hit_volumes_off2(u8*, u32 m) {
    if (!m) return;
    move_end2(p8(m));
    move_free2(p8(m));
}


// @gow2 000e3afc  the move entry `set` queued (at `t`) on the set's ring (+0xb4 its 8-byte entries {set, t}, +0xb8
// the size, +0xb9 the first one (0xff: empty), +0xba the next free one); an entry with flag 0x10000 is not
void hit_volumes_queue2(f32 t, u8* hv, u8* set) {
    if (u32(w(set, 8)) & 0x10000) return;
    u8* e = p8(w(hv, 0xb4) + u32(hv[0xba]) * 8);
    w(e, 0) = addr_of(set);
    f(e, 4) = t;
    if (hv[0xb9] == 0xff) hv[0xb9] = hv[0xba];
    hv[0xba] = u8((hv[0xba] + 1) & (hv[0xb8] - 1));
}

}  // namespace gowc::game

namespace gowc::engine {
f32 obj_time_rate2(ObjHdr* o, s32 group);   // 0x24be88 (class3_track2.cpp)
}

namespace gowc::game {
namespace {
// the moves' events once this frame (the frame stamp at +0x50)
void hv_moves_events(u8* hv) {
    u8* head = hv + 0xa8;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
        u8* m = p8(w(n, 8));
        const u32 frame = u32(render::g_video.frame);   // (0x822664)
        if (u32(w(m, 0x50)) != frame) {
            w(m, 0x50) = frame;
            move_events2(m);
        }
    }
}
// fctiwz: toward zero, saturating (NaN the most negative)
s32 to_int(f32 v) {
    if (!(v == v) || v <= -2147483648.0f) return s32(0x80000000u);
    if (v >= 2147483648.0f) return 0x7fffffff;
    return s32(v);
}
// the moves' +0x2b0 flags ored onto `base`, masked
u32 hv_moves_flags(u8* hv, u32 base, u32 mask) {
    u32 v = base & mask;
    u8* head = hv + 0xa8;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) v |= u32(w(p8(w(n, 8)), 0x2b0)) & mask;
    return v;
}
// an 8-byte entry ring {set, t} (+0 the entries, +4 the size, +5 the first (0xff: empty), +6 the next free): the first
// entry's set taken off
u32 ring_pop(u8* r) {
    const u32 set = w(p8(u32(w(r, 0)) + u32(r[5]) * 8), 0);
    r[5] = u8((r[5] + 1) & (r[4] - 1));
    if (r[5] == r[6]) {
        r[5] = 0xff;
        r[6] = 0;
    }
    return set;
}
}  // namespace

// @gow2 000e35a0  the set's target: +0x4c while the volume data or a move has flags 0x600000 (and it is set), else
// +0x48; a handle (none with its top 3 bits set) looked up in the handle table (gone: none)
u8* hv_target2(u8* hv) {
    u32 h = w(hv, 0x48);
    if (hv_moves_flags(hv, w(p8(w(hv, 0x44)), 0x5c), 0x600000u) && u32(w(hv, 0x4c))) h = w(hv, 0x4c);
    if (h & 0xe0000000u) return nullptr;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    return u32(w(e, 0)) == h ? p8(w(e, 8)) : nullptr;
}

// @gow2 000e3c00  a choice entry (flag 0x20000) resolved: its condition (+0x28, none: passes) tested by the set's
// creature (+0x30) against the set's target picks +0x2c, else +0x30 (self-relative), until an entry that is no choice;
// a missing link gives none (the PS3 then reads address 8)
u8* hv_choice_pick2(u8* hv, u8* set) {
    u8* e = set;
    while (u32(w(e, 8)) & 0x20000u) {
        u8* cond = rel(e + 0x28);
        u8* c = p8(w(hv, 0x30));
        u8* next = ai_test2(cond, c, hv_target2(hv)) ? rel(e + 0x2c) : rel(e + 0x30);
        if (!next) return nullptr;
        e = next;
    }
    return e;
}

// @gow2 000e3650  the target's move number: the first of its set's moves with one (+0xc), else its volume data's +0xd;
// no target or no set: -2
s32 hv_target_move2(u8* hv) {
    u8* t = hv_target2(hv);
    if (!t) return -2;
    u8* thv = p8(w(t, 0x1c0));
    if (!thv) return -2;
    u8* head = thv + 0xa8;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0)))
        if (const s32 v = s32(u32(w(p8(w(n, 8)), 0xc)))) return v;
    return s8(p8(w(thv, 0x44))[0xd]);
}

// @gow2 00063e08  an object's class byte: its definition's (+8) self-relative block (+8), +0xc
s32 obj_def_class2(u8* o) {
    const u32 f8 = u32(w(o, 8)) + 8;
    const u32 r = w(p8(f8), 0);
    return s8(p8(r ? r + f8 : 0u)[0xc]);
}

// @gow2 000e3f00  the target's class byte (0x63e08); no target or no set: -2
s32 hv_target_class2(u8* hv) {
    u8* t = hv_target2(hv);
    if (!t || !u32(w(t, 0x1c0))) return -2;
    return obj_def_class2(t);
}

// @gow2 000e36ec  the target's health (+0x170) as a whole number; no target: -1
s32 hv_target_health2(u8* hv) {
    u8* t = hv_target2(hv);
    return t ? to_int(f(t, 0x170)) : -1;
}

// @gow2 000e3730  the creature's state bits for the move choice (+0x168 / +0x16c): 1 its flags 3; 2 / 0x20 (0x1000)
// while flags 0x104c are up without +0x16c bit 0, else 0x20 for 0x1000 alone; 0x40 for 0x4000, 0x80 for 0x800, 0x10
// for 0x380; 8 for 0x20 when +0x16c has neither 0x400 nor 0x300; 4 for 0x400 with +0x16c 0x20; 0x100 for 0x8000
u32 hv_state_bits2(u8* hv) {
    u8* c = p8(w(hv, 0x30));
    const u32 fl = w(c, 0x168);
    u32 r = (fl & 3) ? 1u : 0u;
    if ((fl & 0x104c) && !(u32(w(c, 0x16c)) & 1)) r |= (fl & 0x1000) ? 0x20u : 2u;
    else if (fl & 0x1000) r |= 0x20;
    if (fl & 0x4000) r |= 0x40;
    if (fl & 0x800) r |= 0x80;
    if (fl & 0x380) r |= 0x10;
    if (fl & 0x20) {
        const u32 x = w(c, 0x16c);
        if (!(x & 0x400) && !(x & 0x300)) r |= 8;
    }
    if ((fl & 0x400) && (u32(w(c, 0x16c)) & 0x20)) r |= 4;
    if (fl & 0x8000) r |= 0x100;
    return r;
}

// @gow2 000e3cfc  the hero has what the move entry `e` needs (+0x23): 0 nothing; 5 / 10 its item bit (hero state +0x54,
// bit k-1); 11 the same, not while the player's instance has +0x16c 0x400000; 7 bit 0x40; 14 / 15 / 17 the item bit and
// it is the item in hand (+0x94); 18 the screen object's +0x68c 0x400 with the hero's +0x60 at least GBL +0x228; any
// other the selected magic (+0x93) and it can be cast (0x904ec). No player: never
s32 move_entry_has_item2(const u8* e) {
    const u32 pa = g_00577968;
    if (!pa) return 0;
    u8* hs = g_005775b8;
    const u32 k = e[0x23];
    auto item_bit = [&] { return (u32(w(hs, 0x54)) & (1u << (k - 1))) != 0; };
    switch (k) {
    case 0: return 1;
    case 11:
        if (u32(w(p8(w(p8(pa), 4)), 0x16c)) & 0x400000) return 0;
        [[fallthrough]];
    case 5: case 10: return item_bit() ? 1 : 0;
    case 7: return s32(u32(w(hs, 0x54)) & 0x40);
    case 14: case 15: case 17:
        if (!item_bit()) return 0;
        return hs[0x94] == k ? 1 : 0;
    case 18: {
        u8* scr = screen_obj2();
        if (!scr || !(u32(w(scr, 0x68c)) & 0x400)) return 0;
        return f32(f(hs, 0x60)) < f32(f(p8(u32(g_00576790)), 0x228)) ? 0 : 1;
    }
    default: {
        if (k != hs[0x93]) return 0;
        be<u32> ready;
        return magic_ready2(p8(pa), &ready) != 0 ? 1 : 0;
    }
    }
}

// @gow2 000e3910  the move entry's item-in-hand rules (+0xc) against the held item `item` (`armed`: hero flags 0x7c00):
// unless 0x200, item 0xe must be held (0x100) or not; unless 0x800, item 0xf (0x400) or not; unless 0x2000, item 0x11
// (0x1000) or not
s32 move_entry_item_rules2(const u8* e, u32 item, s32 armed) {
    const u32 fl = at<be<u32>>(const_cast<u8*>(e), 0xc);
    auto rule = [&](u32 skip, u32 want, u32 which) {
        if (fl & skip) return true;
        const bool is = armed != 0 && item == which;
        return (fl & want) ? is : !is;
    };
    if (!rule(0x200, 0x100, 0xe)) return 0;
    if (!rule(0x800, 0x400, 0xf)) return 0;
    if (!rule(0x2000, 0x1000, 0x11)) return 0;
    return 1;
}

// @gow2 000e48e0  the move's queued set (+0x2b8: +0 the entries, 8 bytes each; +5 the queued one, 0xff none) dropped
// (+6 cleared, +5 0xff) when, with a player, its entry's item-in-hand rules no longer hold
void move_queue_check_item2(u8* m) {
    u8* q = m + 0x2b8;
    const u8 idx = q[5];
    if (idx == 0xff || u32(g_00577968) == 0) return;
    const u8* e = p8(w(p8(u32(w(q, 0)) + u32(idx) * 8), 0));
    if (move_entry_item_rules2(e, g_005775b8[0x94], s32(u32(g_00577658) & 0x7c00))) return;
    q[6] = 0;
    q[5] = 0xff;
}

// @gow2 000e63c8  may the move entry `e` be chosen (after the current move `cur`, 0 for none): `kind` (-1: any) its
// kind +0x20 must equal (14 / 15: the move's hit / block frame +0x5c / +0x60 is this frame, entry flag 0x400, and 14
// not with +0x21 4); its +8 flags against the creature's state bits; the hero's item (0xe3cfc, flag 0x2000 inverts);
// 0x4000 the set's +0x48 handle alive; 0x200 the current move's +0x2b4 bit 2; with a player: the hero level (+0x89, or
// the held item's 0x89a50 while armed) at least +0x24, the item rules (0xe3910), and +0xc flags: 0x10/0x20 god blades,
// 0x40/0x80 the player's +0x16c 0x400000; then 1/2 the creature's (its target's with +0x16c 0x200000) +0x1d8, 0x10000 /
// 0x20000 and 0x4000 / 0x8000 the screen object's +0x68c bits 4 / 8, 4/8 the creature's (or target's) +0x1b8 owner's
// +0x168 0x2000; the current move's time inside +0x10..+0x12 (half floats); the target's health inside +0x16..+0x18
// (thp -1: any), the creature's inside +0x1a..+0x1c; the self-relative +4 equal to `want`. `rank` (when given) gets
// how loosely it matched: 2 no item (+0x23 0), 4 the target's move (+0x1f) unknown, 8 its class (+0x1e) unknown, 1 for
// a null +4 against a nonzero `want`. Different known move numbers need flag 0x1000, equal ones must not have it
s32 move_entry_test2(u8* hv, u32 cur, u8* e, be<s32>* rank, s32 kind, u32 bits, u32 tgt, s32 tmove, s32 tcls, s32 thp,
                     u32 want) {
    u8* m = p8(cur);
    if (kind != -1) {
        const s32 k = e[0x20];
        if (k != kind) return 0;
        if (k == 0xe || k == 0xf) {
            const u32 frame = u32(render::g_video.frame);   // (0x822664)
            if (k == 0xe && e[0x21] == 4) return 0;
            if (u32(w(m, k == 0xe ? 0x5c : 0x60)) != frame) return 0;
            if (!(u32(w(e, 8)) & 0x400)) return 0;
        }
    }
    const u32 fl = w(e, 8);
    if (!(bits & fl)) return 0;
    const s32 has = move_entry_has_item2(e);
    if (fl & 0x2000) {
        if (has) return 0;
    } else if (!has) {
        return 0;
    }
    if (fl & 0x4000) {
        const u32 h = w(hv, 0x48);
        u8* slot = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
        if (u32(w(slot, 0)) != h || !u32(w(slot, 4))) return 0;
    }
    if ((fl & 0x200) && !(u32(w(m, 0x2b4)) & 2)) return 0;
    u8* c = p8(w(hv, 0x30));
    auto who = [&]() -> u8* { return (u32(w(c, 0x16c)) & 0x200000) ? p8(tgt) : c; };
    const u32 pa = g_00577968;
    const u32 fl2 = w(e, 0xc);
    if (pa) {
        const u32 heroflags = g_00577658;
        const u32 item = g_005775b8[0x94];
        const s32 armed = s32(heroflags & 0x7c00);
        const s32 level = armed ? s32(hero_item_byte2(item)) : s32(g_005775b8[0x89]);
        if (s32(s8(e[0x24])) > level) return 0;
        if (!move_entry_item_rules2(e, item, armed)) return 0;
        if (!(fl2 & 0x20)) {
            const bool god = (heroflags & 0x200) != 0;
            if ((fl2 & 0x10) ? !god : god) return 0;
        }
        if (!(fl2 & 0x80)) {
            const bool st = (u32(w(p8(w(p8(pa), 4)), 0x16c)) & 0x400000) != 0;
            if ((fl2 & 0x40) ? !st : st) return 0;
        }
    }
    if (!(fl2 & 2)) {
        u8* o = who();
        const bool set = o && s32(u32(w(o, 0x1d8))) != 0;
        if ((fl2 & 1) ? !set : set) return 0;
    }
    auto screen_bit = [](u32 bit) {
        u8* scr = screen_obj2();
        return scr && (u32(w(screen_obj2(), 0x68c)) & bit) != 0;
    };
    if (!(fl2 & 0x20000)) {
        const bool b = screen_bit(4);
        if ((fl2 & 0x10000) ? !b : b) return 0;
    }
    if (!(fl2 & 0x8000)) {
        const bool b = screen_bit(8);
        if ((fl2 & 0x4000) ? !b : b) return 0;
    }
    if (!(fl2 & 8)) {
        bool b = false;
        if (u8* o = who()) {
            const u32 h = w(o, 0x1b8);
            if (!(h & 0xe0000000u)) {
                u8* slot = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
                if (u32(w(slot, 0)) == h)
                    if (const u32 own = w(slot, 8)) b = (u32(w(p8(own), 0x168)) & 0x2000) != 0;
            }
        }
        if ((fl2 & 4) ? !b : b) return 0;
    }
    if (cur) {
        u8* ev = p8(w(m, 4));
        f32 len = 0.0f;
        if (const u32 clip = w(ev, 0x3c)) len = f(p8(clip), 0x14);
        f32 tt = f32(f(ev, 0xc)) / len;
        if (!(tt > 0.0f)) tt = 0.0f;
        else if (!(tt < 1.0f)) tt = 1.0f;
        if (half2(at<be<u16>>(e, 0x10)) > tt) return 0;
        if (half2(at<be<u16>>(e, 0x12)) < tt) return 0;
    }
    if (thp != -1) {
        if (s16(at<be<u16>>(e, 0x16)) > thp) return 0;
        if (s16(at<be<u16>>(e, 0x18)) < thp) return 0;
    }
    const s32 hp = to_int(f(c, 0x170));
    if (s16(at<be<u16>>(e, 0x1a)) > hp) return 0;
    if (s16(at<be<u16>>(e, 0x1c)) < hp) return 0;
    u32 rk;
    const u32 r4 = w(e, 4);
    const u32 t4 = r4 ? u32(addr_of(e) + 4 + r4) : 0u;
    if (t4 == want) rk = 0;
    else if (t4 == 0) rk = 1;
    else return 0;
    if (e[0x23] == 0) rk |= 2;
    const s32 k1f = s8(e[0x1f]);
    if (k1f == tmove) {
        if (k1f != -1 && (fl & 0x1000)) return 0;
    } else if (tmove == -1 || k1f == -1) {
        rk |= 4;
    } else if (!(fl & 0x1000)) {
        return 0;
    }
    const s32 k1e = s8(e[0x1e]);
    if (k1e != tcls) {
        if (tcls != -1 && k1e != -1) return 0;
        rk |= 8;
    }
    if (rank) *rank = s32(rk);
    return 1;
}

// @gow2 000e3828  the creature's guard is up: its slot-12 object has flag 1 at +0x38 and the creature's +0x16c byte
// has bit 0 clear
s32 hv_guard_up2(u8* c) {
    u8* o = vcall<u8*>(c, 12);
    if (!(u32(w(o, 0x38)) & 1)) return 0;
    return (c[0x16c] & 1) ? 0 : 1;
}

// @gow2 000e3898  either stick pushed past 0.8 (the left's length at +0xe4, the right's at +0xf4)
s32 sticks_pushed2(u8* s) { return (f32(f(s, 0xe4)) >= 0.8f || f32(f(s, 0xf4)) >= 0.8f) ? 1 : 0; }

// @gow2 000e38d4  an attack button down: 1 or 4 held, else one of 0xba just pressed
s32 attack_button2(u8* pad) {
    const u32 held = w(pad, 0x28), prev = w(pad, 0x2c);
    if (held & 5) return 1;
    return ((held ^ prev) & (held & 0xba)) ? 1 : 0;
}

// @gow2 0008a31c  the pad's stick `stick` (0 left, 1 right: x / y at +0x38 / +0x3c, then 0x20 on) as a direction by
// its larger axis: 1 up, 3 down, 2 right, 4 left; 0 while both axes stay under `thr`
s32 stick_direction2(f32 thr, u8* /*player*/, s32 stick, u8* pad) {
    u8* a = pad + 0x30 + u32(stick) * 0x20;
    const f32 x = f(a, 8), y = f(a, 0xc);
    s32 r;
    if (std::fabs(x) < std::fabs(y)) r = y > 0.0f ? 1 : 3;
    else r = x > 0.0f ? 2 : 4;
    if (std::fabs(x) < thr && std::fabs(y) < thr) r = 0;
    return r;
}

// the creature instance's matrix (local when it follows no joint, else its world one brought up to date)
const be<f32>* hv_matrix2(u8* hv) {
    auto* n = reinterpret_cast<engine::Instance*>(p8(w(p8(w(hv, 0x30)), 4)));
    if (s16(n->joint) == -1) return n->local.m;
    if (u64(n->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(n, engine::g_xform_stamp);
    return n->world.m;
}

// @gow2 000e6d60  may the move entry `e` follow the move `m` now (`pad_a` the controls, 0 without the player's input).
// Its kind (+0x20): 0 never; 1..10 a button (its bit from 0x4b9ae8; kind 9 only with hero byte +0x95) tested by +0x21:
// 1 pressed, 2 released, 3/4 held, 5 not held; 14 / 15 the move landed a hit (+0x21 4: any, +0x55) / was blocked the
// frame before; 23..27 attack button, guard or sticks; 11, 12 and 17 nothing more. Then the stick test +0x22 (0: none;
// 0xb..0x14 the right stick, only with 0x576c6c +2 == 1): 1/2 under/over 0.8, 3..6 a direction, 7/8 toward/away from
// the creature's facing (cos 0.707), 9/10 to its sides, 21..23 the player's +0x18 over GBL +0x24 / +0x28 / +0x2c
s32 move_entry_allowed2(u8* hv, u32 m, u8* e, u32 pad_a) {
    const u32 pa = g_00577968;
    if (!pa) return 0;
    u8* p = p8(pa);
    u8* pad = pad_a ? p8(pad_a) : nullptr;
    const u32 kind = e[0x20];
    if (kind == 0) return 0;
    bool to_kind = kind > 0xa && kind <= 0x20;
    if (kind <= 0xa) {
        if (kind == 9 && g_005775b8[0x95] == 0) return 0;
        static const s8 bits[10] = {6, 7, 4, 5, 2, 0, 9, 3, 1, 10};   // (0x4b9ae8)
        const s32 b = bits[kind - 1];
        if (b == -1) to_kind = true;
        else {
            const u32 cond = e[0x21];
            if (cond != 0 && cond <= 5) {
                if (!pad) return 0;
                const u32 bit = 1u << b, held = w(pad, 0x28), prev = w(pad, 0x2c);
                bool ok;
                if (cond == 1) ok = ((held & ~prev) & bit) != 0;
                else if (cond == 2) ok = (((held ^ prev) & ~held) & bit) != 0;
                else if (cond == 5) ok = !(held & bit);
                else ok = (held & bit) != 0;
                if (!ok) return 0;
            }
        }
    }
    if (to_kind) {
        const u32 frame = u32(render::g_video.frame);   // (0x822664)
        u8* mm = p8(m);
        u8* c = p8(w(hv, 0x30));
        switch (kind) {
        case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 11: case 12: case 17:
            break;
        case 14:
            if (u32(w(e, 8)) & 0x400) return 0;
            if (e[0x21] == 4) {
                if (mm[0x55] == 0) return 0;
            } else if (u32(w(mm, 0x5c)) + 1 != frame) return 0;
            break;
        case 15:
            if (u32(w(e, 8)) & 0x400) return 0;
            if (u32(w(mm, 0x60)) + 1 != frame) return 0;
            break;
        case 23:
            if (!pad) return 0;
            if (!attack_button2(pad) && !hv_guard_up2(c) && !sticks_pushed2(p8(w(p, 8)))) return 0;
            break;
        case 24:
            if (!pad || !sticks_pushed2(p8(w(p, 8)))) return 0;
            break;
        case 25:
            if (!pad || !attack_button2(pad)) return 0;
            break;
        case 26:
            if (!hv_guard_up2(c)) return 0;
            break;
        case 27: {
            u8* o = vcall<u8*>(c, 12);
            if (!(u32(w(o, 0x38)) & 0x4000)) return 0;
            if (u32(w(p8(w(c, 0x3bc)), 4)) == 0) return 0;
            break;
        }
        default:
            return 0;
        }
    }
    // the stick test
    u32 b = e[0x22];
    if (b == 0) return 1;
    u8* s = p8(w(p, 8));
    s32 stick;
    f32 sx, sy, sz, len;
    if (b - 0xb <= 9) {
        stick = 1;
        b -= 0xa;
        sx = f(s, 0xe8), sy = f(s, 0xec), sz = f(s, 0xf0), len = f(s, 0xf4);
        const u32 cs = g_follow_vols2.state;   // (the follow camera state +2 must be 1)
        if (!cs || u16(*reinterpret_cast<be<u16>*>(p8(cs) + 2)) != 1) return 0;
    } else {
        stick = 0;
        sx = f(s, 0xd8), sy = f(s, 0xdc), sz = f(s, 0xe0), len = f(s, 0xe4);
    }
    f32 p18 = f(p, 0x18);
    if (!pad) p18 = len = 0.0f;
    if (b > 0x17) return 0;
    const f32 k = 0.8f, cos45 = 0.707f;   // (0x53b6b0, 0x53b73c; 0x53b740 is -0.707)
    u8* gbl = p8(u32(g_00576790));
    switch (b) {
    case 1: return len < k;
    case 2: return len >= k;
    case 3: case 4: case 5: case 6: {
        if (!pad) return 0;
        static const s32 want[4] = {4, 2, 1, 3};
        return stick_direction2(k, p, stick, pad) == want[b - 3];
    }
    case 7: case 8: {
        if (!(len >= k)) return 0;
        const be<f32>* r = hv_matrix2(hv);
        const f32 d = sz * -f32(r[2]) + (-f32(r[1]) * sy - f32(r[0]) * sx);
        return b == 7 ? d >= cos45 : d <= -cos45;
    }
    case 9: case 10: {
        if (!(len >= k)) return 0;
        const be<f32>* r = hv_matrix2(hv);
        const f32 ax = -f32(r[0]), ay = -f32(r[1]), az = -f32(r[2]);
        const f32 tx = f(s, 0xb8), ty = f(s, 0xbc), tz = f(s, 0xc0);
        const f32 cy = az * tx - ax * tz, cx = ay * tz - az * ty, cz = ax * ty - ay * tx;
        const f32 d = cz * sz + (cx * sx + cy * sy);
        return b == 9 ? d >= cos45 : d <= -cos45;
    }
    case 21: return p18 > f32(f(gbl, 0x24));
    case 22: return p18 > f32(f(gbl, 0x28));
    case 23: return p18 > f32(f(gbl, 0x2c));
    default: return 0;
    }
}

// (n1 test aid GOWC_CHOICELOG=<move hashes, any separator>: the move choices that name one of them, below)
static bool choice_watch2(u32 h) {
    static const char* cl = std::getenv("GOWC_CHOICELOG");
    if (!cl || !h) return false;
    char b[12];
    std::snprintf(b, sizeof b, "%08x", h);
    return std::strstr(cl, b) != nullptr;
}

// @gow2 000ec850  the set's next move chosen (while the creature's slot 20 says it may and every move allows it: data +4
// flag 8): with the animation `anim` (only in play, state 0xb, without 0x576758) each of the template's move entries
// (+0x40 +0x18: a self-relative list << 12, the count in the low 12 bits) that may follow it (0xe6d60) is ranked
// (0xe63c8); one of the lowest rank, picked at random, is queued at 1; then, standing (+0x170 <= 0) with nothing
// queued, an idle (kind 0xd, 0xec504)
void hit_volumes_choose2(u8* hv, u32 anim) {
    if (u32(g_00576758) != 0 || s32(g_00577de8) != 0xb) anim = 0;
    if (!engine::vcall<u32>(p8(w(hv, 0x30)), 20)) return;
    const u32 a = hv_state_bits2(hv);
    const s32 b = s32(hv_target_move2(hv));
    const s32 c = s32(hv_target_class2(hv));
    const s32 d = s32(hv_target_health2(hv));
    const u32 e = addr_of(hv_target2(hv));
    u8* head = hv + 0xa8;
    if (p8(w(head, 0)) != head) {
        u8 allow = 8;
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) allow &= p8(w(p8(w(n, 8)), 0x6c))[4];
        if (!allow) return;
    }
    if (anim) {
        s32 best = 0x7fffffff, count = 0;
        u32 picks[35];
        const s32 cnt = s32(u32(w(p8(w(hv, 0x40)), 0x18)) & 0xfff);
        for (s32 i = 0; i < cnt; ++i) {
            const u32 lw = u32(w(hv, 0x40)) + 0x18;
            const s32 packed = s32(u32(w(p8(lw), 0)));
            const u32 list = packed ? u32(packed >> 12) + lw : 0u;
            const u32 at_ = list + u32(i) * 4;
            const u32 r = w(p8(at_), 0);
            u8* entry = p8(r ? r + at_ : 0u);
            if (u8* dd = rel(entry); dd && choice_watch2(u32(w(dd, 0xc)))) {   // (test aid, above)
                static char last[256];
                char buf[256];
                const u32 cm = w(hv, 0xb0);
                std::snprintf(buf, sizeof buf, "[setchoice] cur %08x -> %08x k%d c%d s%d a%d t%d", cm ? u32(w(p8(w(p8(cm), 0x6c)), 0xc)) : 0u,
                              u32(w(dd, 0xc)), entry[0x20], entry[0x21], entry[0x22], move_entry_allowed2(hv, w(hv, 0xb0), entry, anim),
                              move_entry_test2(hv, w(hv, 0xb0), entry, nullptr, -1, a, e, b, c, d, 0));
                if (std::strcmp(buf, last) != 0) {
                    std::fprintf(stderr, "%s\n", buf);
                    std::memcpy(last, buf, sizeof last);
                }
            }
            if (!move_entry_allowed2(hv, w(hv, 0xb0), entry, anim)) continue;
            be<s32> rank;
            if (!move_entry_test2(hv, w(hv, 0xb0), entry, &rank, -1, a, e, b, c, d, 0)) continue;
            if (best > s32(rank)) {
                best = rank;
                count = 1;
                picks[0] = addr_of(entry);
            } else if (best == s32(rank)) {
                picks[count++] = addr_of(entry);
            }
        }
        if (count > 0) {
            const f32 r = engine::rng_next(&engine::g_rng);
            const s32 k = s32(r * f32(count));
            hit_volumes_queue2(1.0f, hv, p8(picks[k]));
        }
    }
    if (f32(f(p8(w(hv, 0x30)), 0x170)) <= 0.0f && hv[0xb9] == 0xff) hv_move_event2(hv, 0xd, e, -1, -1, -1, 0);
}

}  // namespace gowc::game

namespace gowc::math {
void quat_slerp2(f32 t, f32 spins, be<f32>* out, const be<f32>* a, be<f32>* b);   // 0x2b77e0 (core/quat.cpp)
}

namespace gowc::game {
namespace {
// a hidden-return virtual call: (out, object, args...)
template <class... A>
void vcall_out2(void* o, u32 slot, be<f32>* out, A... a) {
    using VFn = void (*)();
    auto* vt = ptr<const VFn>(u32(w(o, 0)));
    reinterpret_cast<void (*)(be<f32>*, void*, A...)>(vt[slot])(out, o, a...);
}
}  // namespace

// @gow2 000e8c2c  the way the creature should face, flat (y 0, x / z normalized; w kept). The target (+0x48, a handle
// looked up in the handle table): a live object: with +0x58 0 its aim point (slot 32) goes to +0x20 and the way is
// from the creature's position (+0x80) to it; with +0x58 set the remembered point +0x20 chases the aim point: once the
// aim point's distance from it changes by more than 0.001 from the last one (+0x5c) the time left (+0x60) restarts at
// +0x58, else it runs down by the frame time; the point moves the frame time's share of the rest of the way (all of it
// with no time left), and the way is from the creature to the point as it was. Only an instance: to its model root
// matrix's position. Neither: the creature's backward row 2 negated (its forward), or its slot-12 object's vector
void hv_face_way2(be<f32>* out, u8* hv) {
    const u32 h = w(hv, 0x48);
    u8* c = p8(w(hv, 0x30));
    u8* m = c + 0x50;
    u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
    f32 vx, vy, vz, vw;
    auto from_pos = [&](f32 x, f32 y, f32 z, f32 ww) {
        vx = x - f32(f(m, 0x30));
        vy = y - f32(f(m, 0x34));
        vz = z - f32(f(m, 0x38));
        vw = ww - f32(f(m, 0x3c));
    };
    u8* o = (!(h & 0xe0000000u) && u32(w(e, 0)) == h) ? p8(w(e, 8)) : nullptr;
    if (o) {
        if (f32(f(hv, 0x58)) == 0.0f) {
            alignas(16) be<f32> a[4];
            vcall_out2(o, 32, a, 0u);
            for (int i = 0; i < 4; ++i) f(hv, 0x20 + 4 * i) = a[i];
            from_pos(a[0], a[1], a[2], a[3]);
        } else {
            const f32 ox = f(hv, 0x20), oy = f(hv, 0x24), oz = f(hv, 0x28), ow = f(hv, 0x2c);
            alignas(16) be<f32> a[4];
            vcall_out2(o, 32, a, 0u);
            f32 dx = f32(a[0]) - f32(f(hv, 0x20)), dy = f32(a[1]) - f32(f(hv, 0x24)),
                dz = f32(a[2]) - f32(f(hv, 0x28)), dw = f32(a[3]) - f32(f(hv, 0x2c));
            const f32 dist = std::sqrt(std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy)));
            const f32 rate = engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(o, 4))), 0);
            if (std::fabs(dist - f32(f(hv, 0x5c))) > 0.001f) {
                f(hv, 0x60) = f32(f(hv, 0x58));
            } else {
                const f32 t = f32(f(hv, 0x60)) - rate;
                f(hv, 0x60) = t < 0.0f ? 0.0f : t;
            }
            if (dist > 0.001f && f32(f(hv, 0x60)) > 0.001f) {
                const f32 k = rate / f32(f(hv, 0x60));
                dx *= k, dy *= k, dz *= k, dw *= k;
            }
            f(hv, 0x20) = f32(f(hv, 0x20)) + dx;
            f(hv, 0x24) = f32(f(hv, 0x24)) + dy;
            f(hv, 0x28) = f32(f(hv, 0x28)) + dz;
            f(hv, 0x2c) = f32(f(hv, 0x2c)) + dw;
            alignas(16) be<f32> r[4];
            vcall_out2(o, 32, r, 0u);
            const f32 ry = f32(r[1]) - f32(f(hv, 0x24)), rx = f32(r[0]) - f32(f(hv, 0x20)),
                      rz = f32(r[2]) - f32(f(hv, 0x28));
            f(hv, 0x5c) = std::sqrt(std::fmaf(rz, rz, std::fmaf(rx, rx, ry * ry)));
            from_pos(ox, oy, oz, ow);
        }
    } else if (u32(w(e, 0)) == h && u32(w(e, 4))) {
        engine::Mat4 mm;
        engine::instance_model_matrix(&mm, ptr<engine::Instance>(u32(w(e, 4))));
        from_pos(mm.m[12], mm.m[13], mm.m[14], mm.m[15]);
    } else {
        vx = -f32(f(m, 0x20)), vy = -f32(f(m, 0x24)), vz = -f32(f(m, 0x28)), vw = -f32(f(m, 0x2c));
        if (u8* v = engine::vcall<u8*>(c, 12)) vx = f(v, 0), vy = f(v, 4), vz = f(v, 8), vw = f(v, 0xc);
    }
    const f32 len = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, 0.0f)));
    f32 ox = vx, oy = 0.0f, oz = vz;
    if (len != 0.0f) {
        const f32 k = 1.0f / len;
        oz = k * vz, ox = k * vx, oy = k * 0.0f;
    }
    out[0] = ox;
    out[1] = oy;
    out[2] = oz;
    out[3] = vw;
}

// @gow2 000ed06c  the creature turned toward where it should face. Unless the volume data or a move has flag 0x200, or a
// move's data has flag 8 (+4) or there is no move: the turn: only while the creature's slot 21 says so; the moves'
// events first; not while the moves hold (0x600000) with the target its own (+0x4c == +0x48). The way to face
// (0xe8c2c) against the creature's forward (-row 2 of +0x50): +0x64 the turn left (the cross product's length, negative
// while it points up); none: nothing; with a move flagged 8 and the creature's +0x364 bit 0 the way goes to the slot-12
// object's +0x20 instead; otherwise the creature's matrix slerps (by its +0x68 rate, 60 a second, at most all of it)
// from its own rotation to the one looking down the way, upright, its position kept. Otherwise: no turn (+0x5c -1,
// +0x60 / +0x64 0) and +0x20 the target's (+0x48) aim point (slot 32)
void hit_volumes_face2(u8* hv) {
    u8* head = hv + 0xa8;
    const u32 own = w(p8(w(hv, 0x44)), 0x5c);
    bool turn = false;
    if (!hv_moves_flags(hv, own, 0x200u) && p8(w(head, 0)) != head) {
        u8 all = 8;
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) all &= p8(w(p8(w(n, 8)), 0x6c))[4];
        turn = all == 0;
    }
    if (!turn) {
        const u32 h = w(hv, 0x48);
        f(hv, 0x5c) = -1.0f;
        w(hv, 0x60) = 0u;
        w(hv, 0x64) = 0u;
        if (h & 0xe0000000u) return;
        u8* e = p8(u32(g_00577518) + 8 + (h & 0x1ff) * 12);
        if (u32(w(e, 0)) != h) return;
        u8* o = p8(w(e, 8));
        if (!o) return;
        alignas(16) be<f32> v[4];
        vcall_out2(o, 32, v, 0u);
        f(hv, 0x20) = v[0];
        f(hv, 0x2c) = v[3];
        f(hv, 0x24) = v[1];
        f(hv, 0x28) = v[2];
        return;
    }
    u8* c = p8(w(hv, 0x30));
    if (!engine::vcall<u32>(c, 21)) return;
    if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) hv_moves_events(hv);
    if (hv_moves_flags(hv, w(p8(w(hv, 0x44)), 0x5c), 0x600000u) && u32(w(hv, 0x4c)) == u32(w(hv, 0x48))) return;
    f32 M[16];
    for (int i = 0; i < 16; ++i) M[i] = f(c, 0x50 + 4 * i);
    alignas(16) be<f32> way[4];
    hv_face_way2(way, hv);
    const f32 vx = way[0], vy = way[1], vz = way[2], vw = way[3];
    const f32 ax = -M[8], ay = -M[9], az = -M[10];
    const f32 cy = std::fmaf(az, vx, -(ax * vz));
    const f32 cx = std::fmaf(ay, vz, -(az * vy));
    const f32 cz = std::fmaf(ax, vy, -(ay * vx));
    const f32 len = std::sqrt(std::fmaf(cz, cz, std::fmaf(cx, cx, cy * cy)));
    f(hv, 0x64) = len;
    if (cy > 0.0f) f(hv, 0x64) = -len;
    if (ax == vx && ay == vy && az == vz && -M[11] == vw) return;
    u8 any8 = 0;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) any8 |= p8(w(p8(w(n, 8)), 0x6c))[4] & 8;
    if (any8 && (u32(w(c, 0x364)) & 1)) {
        u8* o = engine::vcall<u8*>(c, 12);
        if (!o) return;
        w(o, 0x2c) = 0u;
        f(o, 0x20) = vx;
        f(o, 0x24) = vy;
        f(o, 0x28) = vz;
        return;
    }
    // the side: up x (-way), normalized
    const f32 nx = -vx, ny = -vy, nz = -vz;
    f32 sx = nz - ny * 0.0f, sy = std::fmaf(nx, 0.0f, -(nz * 0.0f)), sz = ny * 0.0f - nx;
    const f32 sl = std::sqrt(std::fmaf(sz, sz, std::fmaf(sx, sx, sy * sy)));
    if (sl != 0.0f) {
        const f32 k = 1.0f / sl;
        sz *= k;
        sx *= k;
        sy *= k;
    }
    const f32 blend = f(hv, 0x68);
    f32 r = engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(c, 4))), 0) * 60.0f;
    if (!(r > 0.0f)) r = 0.0f;
    else if (!(r < 1.0f)) r = 1.0f;
    const be<f32> to_rows[12] = {sx, sy, sz, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, nx, ny, nz, -vw};
    be<f32> q_to[4], q_from[4];
    math::mat3_to_quat(q_to, to_rows);
    be<f32> from_rows[12];
    for (int i = 0; i < 12; ++i) from_rows[i] = M[i];
    math::mat3_to_quat(q_from, from_rows);
    be<f32> qa[4] = {q_from[0], q_from[1], q_from[2], q_from[3]};
    be<f32> qb[4] = {q_to[0], q_to[1], q_to[2], q_to[3]};
    be<f32> q[4];
    math::quat_slerp2(engine::pc_share2(blend, r), 0.0f, q, qa, qb);   // (PC: r * blend at 60 FPS)
    f32 x = q[0], y = q[1], z = q[2], qw = q[3];
    const f32 ql = std::sqrt(std::fmaf(qw, qw, std::fmaf(z, z, std::fmaf(x, x, y * y))));
    if (ql != 0.0f) {
        y /= ql;
        z /= ql;
        qw /= ql;
        x /= ql;
    }
    const f32 z2 = z + z, y2 = y + y, x2 = x + x;
    const f32 zz = z2 * z, yy = y * y2, xx = x2 * x, zw = z2 * qw, xw = x2 * qw, zx = z2 * x, yw = y2 * qw,
              yz = y * z2, xy = y2 * x;
    const f32 rows[12] = {1.0f - (zz + yy), zw + xy, zx - yw, 0.0f, xy - zw, 1.0f - (zz + xx), yz + xw, 0.0f,
                          zx + yw, yz - xw, 1.0f - (yy + xx), 0.0f};
    for (int i = 0; i < 12; ++i) f(c, 0x50 + 4 * i) = rows[i];
    for (int i = 12; i < 16; ++i) f(c, 0x50 + 4 * i) = M[i];
}

void hand_trail_on2(u8* h, s32 which);    // 0xd12a4 (blades2.cpp)
void hand_trail_off2(u8* h, s32 which);   // 0xd14c4 (blades2.cpp)
void chained_chain_on2(u8* e);            // 0xd4ff4 (blades2.cpp)
void chained_chain_off2(u8* e);           // 0xd5f10 (blades2.cpp)
void trail_obj_set_on2(u8* o, u32 on);    // 0x23be40 (blades2.cpp)

// @gow2 000e4010  hand `side` of the creature's aura (slot 14; +4 / +8 its hands) by the moves' flags: shown (slot 6)
// or hidden (slot 7) by `shown`; its rings 0, 3 and 4 on or off by `on`; a chained hand (record +0x20 kind 1) draws
// its chain by `chain`
void hv_hand_state2(u8* hv, s32 side, u32 on, u32 shown, u32 chain) {
    u8* aura = engine::vcall<u8*>(p8(w(hv, 0x30)), 14);
    if (!aura) return;
    u8* h = p8(w(aura, 4 + u32(side) * 4));
    if (!h) return;
    engine::vcall<void>(h, shown ? 6 : 7);
    for (s32 k : {0, 3, 4}) {
        if (on) hand_trail_on2(h, k);
        else hand_trail_off2(h, k);
    }
    if (p8(w(h, 4))[0x20] != 1) return;
    if (chain) chained_chain_on2(h);
    else chained_chain_off2(h);
}

// @gow2 000e3f64  the creature's own trails (its instance's class 25 children of type 11) drawn by `on`
void hv_trails_on2(u8* hv, u32 on) {
    u8* in = p8(w(p8(w(hv, 0x30)), 4));
    for (u8* link = p8(w(in, 0xb0 + u32(g_007eec74[25]) * 4 + 8)); link; link = p8(w(link, 0))) {
        if (((u32(w(link - 0x14, 0)) >> 16) & 0xfff) != 0xb) continue;
        trail_obj_set_on2(link - 0x1c, on);
    }
}

// @gow2 000e3a40  a follow-up entry's rank for the move's choice: 5 with entry flag 0x800, 4 with 0x400; otherwise 1 for
// kind 0xb (+0x20), 2 for a +0x21 kind 3 entry whose bit is set (-1 when it is not), else 3
s32 move_entry_rank2(u8* /*m*/, const u8* e, u32 bit) {
    s32 r;
    if (e[0x20] == 0xb) r = 1;
    else if (e[0x21] != 3) r = 3;
    else if (!bit) return -1;
    else r = 2;
    const u32 fl = at<be<u32>>(const_cast<u8*>(e), 8);
    if (fl & 0x800) return 5;
    if (fl & 0x400) return 4;
    return r;
}

// @gow2 000e3aa8  the entry `e` queued (at `t`) on the move's ring (+0x2b8: its 8-byte entries {entry, t}, +0x2bc the
// size, +0x2bd the first (0xff: empty), +0x2be the next free)
void move_queue2(f32 t, u8* m, u8* e) {
    u8* r = m + 0x2b8;
    u8* slot = p8(u32(w(r, 0)) + u32(r[6]) * 8);
    w(slot, 0) = addr_of(e);
    f(slot, 4) = t;
    if (r[5] == 0xff) r[5] = r[6];
    r[6] = u8((r[6] + 1) & (r[4] - 1));
}

// @gow2 000e75cc  the move's next move chosen at its time `t` (with the animation `anim` only in play, state 0xb, and
// without 0x576758), while the creature's slot 20 allows it: each follow-up entry of its data (+0x10, a self-relative
// list << 12, the count in the low 12 bits) whose window (+0x10 / +0x12, half floats) holds the move's time and that
// may follow (0xe6d60, else its bit at +0x18 is cleared) is ranked (0xe63c8, then 0xe3a40 with its bit); one of the
// best, picked at random, is queued (the ring emptied first) at its window's end, unless that end is still ahead and
// it is a kind 0xb / +0x21 kind 3 entry (entry flag 0x400: at once, at 0). Nothing when what is queued already ranks
// higher
void move_choose_next2(f32 t, u8* m, u32 anim) {
    if (u32(g_00576758) != 0 || s32(g_00577de8) != 0xb) anim = 0;
    u8* hv = p8(w(m, 0));
    if (!vcall<s32>(p8(w(hv, 0x30)), 20)) return;
    const u32 bits = hv_state_bits2(hv);
    const s32 tmove = hv_target_move2(hv);
    const s32 tcls = hv_target_class2(hv);
    const s32 thp = hv_target_health2(hv);
    const u32 tgt = addr_of(hv_target2(hv));
    u8* data = p8(w(m, 0x6c));
    const s32 cnt = s32(u32(w(data, 0x10)) & 0xfff);
    s32 best = 0;
    s32 n = 0;
    u8* picks[0x40];
    for (s32 i = 0; i < cnt; ++i) {
        const u32 lw = addr_of(p8(w(m, 0x6c))) + 0x10;
        const s32 packed = s32(u32(w(p8(lw), 0)));
        const u32 list = packed != 0 ? u32(packed >> 12) + lw : 0u;
        const u32 slot = list + u32(i) * 4;
        const u32 r = w(p8(slot), 0);
        u8* e = p8(r != 0 ? r + slot : 0u);
        u8* ev = p8(w(m, 4));
        f32 len = 0.0f;
        if (const u32 clip = w(ev, 0x3c)) len = f(p8(clip), 0x14);
        f32 tt = f32(f(ev, 0xc)) / len;
        if (tt > 0.0f) {
            if (!(tt < 1.0f)) tt = 1.0f;
        } else {
            tt = 0.0f;
        }
        const f32 s = half2(at<be<u16>>(e, 0x10));
        if (!(s < tt || s == tt)) continue;
        const f32 en = half2(at<be<u16>>(e, 0x12));
        if (!(en > tt || en == tt)) continue;
        u8& flags = m[0x18 + i / 8];
        if (!move_entry_allowed2(hv, addr_of(m), e, anim)) {
            flags = u8(flags & ~(1u << (i & 7)));
            continue;
        }
        if (!move_entry_test2(hv, addr_of(m), e, nullptr, -1, bits, tgt, tmove, tcls, thp, 0)) {
            flags = u8(flags & ~(1u << (i & 7)));
            continue;
        }
        const s32 rank = move_entry_rank2(m, e, flags & (1u << (i & 7)));
        if (rank > best) {
            best = rank;
            n = 1;
            picks[0] = e;
        } else if (rank == best && n < 0x40) {
            picks[n++] = e;
        }
    }
    // (n1 test aid GOWC_CHOICELOG=<move hash>: each follow-up entry of that move, printed when the outcome changes:
    // the entry's move, window, kind / cond / stick test, allowed (0xe6d60) and test (0xe63c8))
    bool watch = choice_watch2(u32(w(data, 0xc)));
    for (s32 i = 0; i < cnt && !watch && std::getenv("GOWC_CHOICELOG"); ++i) {
        const u32 lw = addr_of(data) + 0x10;
        const s32 packed = s32(u32(w(p8(lw), 0)));
        const u32 slot = (packed != 0 ? u32(packed >> 12) + lw : 0u) + u32(i) * 4;
        const u32 r = w(p8(slot), 0);
        if (u8* d = r ? rel(p8(r + slot)) : nullptr) watch = choice_watch2(u32(w(d, 0xc)));
    }
    if (watch) {
        static char last[2048];
        char buf[2048];
        s32 o = std::snprintf(buf, sizeof buf, "[choice] %08x t %.2f anim %d:", u32(w(data, 0xc)), t, anim ? 1 : 0);
        o += std::snprintf(buf + o, sizeof buf - o, " inst %08x bits %x tmove %d tcls %d thp %d hp %.0f",
                           u32(w(p8(w(hv, 0x30)), 4)), bits, tmove, tcls, thp, f32(f(p8(w(hv, 0x30)), 0x170)));
        if (const u32 pa = g_00577968) {   // the stick-shake meter (player +0x18) against GBL +0x24, the left stick's length
            u8* gb = p8(u32(g_00576790));
            std::fprintf(stderr, "[shake] %.3f need %.3f len %.2f\n", f32(f(p8(pa), 0x18)), f32(f(gb, 0x24)),
                         f32(f(p8(w(p8(pa), 8)), 0xe4)));
        }
        for (s32 i = 0; i < cnt && o < 1900; ++i) {
            const u32 lw = addr_of(data) + 0x10;
            const s32 packed = s32(u32(w(p8(lw), 0)));
            const u32 slot = (packed != 0 ? u32(packed >> 12) + lw : 0u) + u32(i) * 4;
            const u32 r = w(p8(slot), 0);
            u8* e = p8(r != 0 ? r + slot : 0u);
            u8* d = rel(e);
            const s32 al = move_entry_allowed2(hv, addr_of(m), e, anim);
            const s32 te = move_entry_test2(hv, addr_of(m), e, nullptr, -1, bits, tgt, tmove, tcls, thp, 0);
            o += std::snprintf(buf + o, sizeof buf - o, " | %08x %.2f-%.2f k%d c%d s%d a%d t%d fl %x %x hp %d..%d own %d..%d mv %d cl %d it %d",
                               d ? u32(w(d, 0xc)) : 0u, half2(at<be<u16>>(e, 0x10)), half2(at<be<u16>>(e, 0x12)), e[0x20], e[0x21],
                               e[0x22], al, te, u32(w(e, 8)), u32(w(e, 0xc)), s16(at<be<u16>>(e, 0x16)), s16(at<be<u16>>(e, 0x18)),
                               s16(at<be<u16>>(e, 0x1a)), s16(at<be<u16>>(e, 0x1c)), s8(e[0x1f]), s8(e[0x1e]), e[0x23]);
        }
        if (std::strcmp(buf + 30, last + 30) != 0) {
            std::fprintf(stderr, "%s\n", buf);
            std::memcpy(last, buf, sizeof last);
        }
    }
    if (m[0x2bd] != 0xff) {
        u8* queued = p8(w(p8(u32(w(m, 0x2b8)) + u32(m[0x2bd]) * 8), 0));
        if (move_entry_rank2(m, queued, 1) > best) return;
    }
    if (n <= 0) return;
    const f32 r = engine::rng_next(&engine::g_rng);
    u8* pick = picks[to_int(r * f32(n))];
    m[0x2be] = 0;
    m[0x2bd] = 0xff;
    if (u32(w(pick, 8)) & 0x400) {
        move_queue2(0.0f, m, pick);
        return;
    }
    const f32 end = half2(at<be<u16>>(pick, 0x12));
    if (!(end < t || end == t) && (pick[0x20] == 0xb || pick[0x21] == 3)) return;
    move_queue2(end, m, pick);
}

// @gow2 000e7b00  a move's frame before the set's queues: its animation's time after this frame (+0xc plus the eval's
// step, over the clip's length, 0..1) against the queued entry's time (or 1 with none; the next move is chosen first,
// 0xe75cc, while short of it); once there it is chosen again if nothing is queued, and the move ends (+0x2b4 flag 4)
// unless it holds (data +4 bit 1, +0x2b0 0x400000 or a looping animation) with nothing queued
void move_frame2(u8* m) {
    u32 anim = 0;
    if (const u32 cur = w(p8(w(p8(w(p8(w(m, 0)), 0x30)), 0x1b0)), 8)) anim = w(p8(cur), 4);
    u8* ev = p8(w(m, 4));
    const f32 t0 = f(ev, 0xc);
    const f32 dt = engine::class3_eval_dt2(ev);
    f32 len = 0.0f;
    if (const u32 clip = w(p8(w(m, 4)), 0x3c)) len = f(p8(clip), 0x14);
    f32 t = (t0 + dt) / len;
    if (!(t > 0.0f)) t = 0.0f;
    else if (!(t < 1.0f)) t = 1.0f;
    auto limit = [&]() { return m[0x2bd] == 0xff ? 1.0f : f32(f(p8(u32(w(m, 0x2b8)) + u32(m[0x2bd]) * 8), 4)); };
    f32 lim = limit();
    if (!(t > lim || t == lim)) {
        move_choose_next2(t, m, anim);
        lim = limit();
    }
    if (!(t > lim || t == lim)) return;
    if (m[0x2bd] == 0xff) move_choose_next2(t, m, anim);
    const bool holds = (p8(w(m, 0x6c))[4] & 1) || (u32(w(m, 0x2b0)) & 0x400000) || (u32(w(p8(w(m, 4)), 0x30)) & 1);
    if (holds && m[0x2bd] == 0xff) return;
    w(m, 0x2b4) = u32(w(m, 0x2b4)) | 4u;
}

// @gow2 000e802c  (GOW2 only) the paired animation's alignment, run while a move of the set has flag 0x200000: the
// creature tied to the set (0xe4f54; none: the tie handle +0x4c dropped) is turned and pulled toward where its own
// paired joint should be. Once a frame (+0x74 against the frame counter). Each side's paired joint (its slot-13
// controller's +0xec) comes from its model's joints with the translation scaled by the creature's scale (+0x160) and
// the controller's (+0xf0). The target = (inverse(theirs) x ours) x our placement (its world matrix when attached,
// else its local one; orthonormalized). The tied creature's rotation is slerped from its own placement toward the
// target by its set's blend (+0x70) and written into its transform (+0x50 .. +0x8c, its own position kept); its
// set's +0x00 vector gets the blend x the move to the target's position, and its blend becomes min(blend x 1.1, 1).
void hv_pair_align2(u8* hv) {
    u8* tied = hit_volumes_tied2(hv);
    if (!tied) {
        w(hv, 0x4c) = 0u;
        return;
    }
    u8* tset = p8(w(tied, 0x1c0));
    if (u32(w(hv, 0x74)) == u32(::gowc::render::g_video.frame)) return;
    u8* c = p8(w(hv, 0x30));
    u8* tin = p8(w(tied, 4));
    u8* cin = p8(w(c, 4));
    u8* cctl = p8(vcall<u32>(c, 13));
    u8* tctl = p8(vcall<u32>(tied, 13));
    // a side's paired joint, its translation scaled
    auto joint = [](u8* in, u8* ctl, u8* cr) {
        const s32 j = s16(at<be<s16>>(ctl, 0xec));
        engine::Mat4 m = ptr<engine::Mat4>(u32(w(p8(w(in, 0xfc)), 0x50)))[j];
        const f32 s = f(cr, 0x160), k = f(ctl, 0xf0);
        m.m[13] = (s * f32(m.m[13])) * k;
        m.m[12] = (s * f32(m.m[12])) * k;
        m.m[14] = (s * f32(m.m[14])) * k;
        m.m[15] = 1.0f;
        return m;
    };
    const engine::Mat4 ours = joint(cin, cctl, c);
    const engine::Mat4 theirs = joint(tin, tctl, tied);
    // an instance's placement: its world matrix when it hangs from something (brought up to date), else its local one
    auto placement = [](u8* in) {
        auto* n = reinterpret_cast<engine::WorldNode*>(in);
        if (s16(at<be<s16>>(in, 0x60)) == -1) return *ptr<engine::Mat4>(addr_of(in) + 0x20);
        if (u64(at<be<u64>>(in, 0x68)) != u64(engine::g_xform_stamp)) engine::node_update_world(n, u64(engine::g_xform_stamp));
        return *ptr<engine::Mat4>(addr_of(in) + 0x70);
    };
    const engine::Mat4 cw = placement(cin);
    engine::Mat4 inv, rel, cwo, target;
    render::mat4_inverse_affine(&inv, &theirs);
    render::mat4_mul(&rel, &inv, &ours);
    engine::mat4_orthonormalize(&cwo, &cw);
    render::mat4_mul(&target, &rel, &cwo);
    const engine::Mat4 tw = placement(tin);
    const f32 blend = f(tset, 0x70);
    engine::Mat4 two;
    engine::mat4_orthonormalize(&two, &tw);
    be<f32> qa[4], qb[4], q[4];
    math::mat3_to_quat(qa, two.m);
    math::mat3_to_quat(qb, target.m);
    {   // (PC test aid GOWC_PAIRLOG=1: the four matrices, the joints and the blend)
        static const bool on = std::getenv("GOWC_PAIRLOG") != nullptr;
        if (on) {
            auto row = [](const char* nm, const engine::Mat4& m) {
                std::fprintf(stderr, " %s r0 %.3f %.3f %.3f r2 %.3f %.3f %.3f t %.1f %.1f %.1f", nm, f32(m.m[0]),
                             f32(m.m[1]), f32(m.m[2]), f32(m.m[8]), f32(m.m[9]), f32(m.m[10]), f32(m.m[12]),
                             f32(m.m[13]), f32(m.m[14]));
            };
            std::fprintf(stderr, "pairlog f %u blend %.3f cj %d tj %d k %.2f/%.2f", u32(::gowc::render::g_video.frame), blend,
                         s32(s16(at<be<s16>>(cctl, 0xec))), s32(s16(at<be<s16>>(tctl, 0xec))), f32(f(cctl, 0xf0)),
                         f32(f(tctl, 0xf0)));
            u8* cch = p8(w(cctl, 0xac));
            u8* tch = p8(w(tctl, 0xac));
            std::fprintf(stderr, " ctime %.4f %.3f ttime %.4f %.3f crate %.5f trate %.5f step %.5f", cch ? f32(f(cch, 0xc)) : -1.0f,
                         cch ? f32(f(cch, 0x10)) : -1.0f, tch ? f32(f(tch, 0xc)) : -1.0f, tch ? f32(f(tch, 0x10)) : -1.0f,
                         engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(c, 4))), 0),
                         engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(tied, 4))), 0), f32(g_0056baec));
            row("theirs", theirs);
            row("ours", ours);
            row("cw", cw);
            row("target", target);
            row("tw", tw);
            std::fprintf(stderr, "\n");
        }
    }
    // PC: the blend is a share a frame; at an unlocked frame rate the share for this frame's length
    const f32 share = engine::pc_ease2(blend);
    math::quat_slerp2(share, 0.0f, q, qa, qb);
    f32 x = q[0], y = q[1], z = q[2], qw = q[3];
    const f32 len = std::sqrt(std::fmaf(qw, qw, std::fmaf(z, z, std::fmaf(x, x, y * y))));
    if (len != 0.0f) {
        y = y / len;
        z = z / len;
        qw = qw / len;
        x = x / len;
    }
    const f32 z2 = z + z, y2 = y + y, x2 = x + x;
    const f32 zz = z2 * z, yy = y2 * y, xx = x2 * x, zx = z2 * x, zw = z2 * qw, yw = y2 * qw, yx = y2 * x, xw = x2 * qw,
              zy = z2 * y;
    f(tied, 0x50) = 1.0f - (zz + yy);
    f(tied, 0x54) = zw + yx;
    f(tied, 0x58) = zx - yw;
    w(tied, 0x5c) = 0u;
    f(tied, 0x60) = yx - zw;
    f(tied, 0x64) = 1.0f - (zz + xx);
    f(tied, 0x68) = zy + xw;
    w(tied, 0x6c) = 0u;
    f(tied, 0x70) = zx + yw;
    w(tied, 0x7c) = 0u;
    f(tied, 0x74) = zy - xw;
    f(tied, 0x78) = 1.0f - (yy + xx);
    f(tied, 0x80) = f32(tw.m[12]);
    f(tied, 0x8c) = f32(tw.m[15]);
    f(tied, 0x84) = f32(tw.m[13]);
    f(tied, 0x88) = f32(tw.m[14]);
    f(tset, 0x0c) = share * (f32(target.m[15]) - f32(tw.m[15]));
    f(tset, 0x04) = share * (f32(target.m[13]) - f32(tw.m[13]));
    f(tset, 0x08) = share * (f32(target.m[14]) - f32(tw.m[14]));
    f(tset, 0x00) = share * (f32(target.m[12]) - f32(tw.m[12]));
    f32 nb = blend * engine::pc_decay2(1.1f);
    if (nb > 1.0f) nb = 1.0f;
    f(tset, 0x70) = nb;
}

// @gow2 000ef69c  the set's frame (the creature's frame done, creature_move2.cpp): unless the creature is dying (+0x168
// 0x2000) its moves run their events and their frames; each move whose flag 4 (+0x2b4) is up turns it down and starts
// its own queue's next entry (+0x2b8; empty: the move taken off), and an entry of kind 0x17 / 0x1a (+0x20) counts a
// combo step on the creature's slot-12 object (+0x30, while its +0x38 flag 1 and the creature's +0x16c 0x1000000 are
// clear) or of kind 0x17 / 0x19 / 0x1b a step of +0x34 (its flag 0x4000, the creature's +0x3bc +4 set). With none of
// that, nothing held (+0x16c 0x800000) and no +0x168 flag 2: the next move chosen (0xec850) and the set's own queue
// (+0xb4) started while every move allows it (data +4 flag 8). Then the blends (+0x34 toward +0x38, +0x68 toward
// +0x6c by 0.1; +0x3c a countdown that puts +0x38 back to 1), the volumes (0xed06c), +0x54 the time any move has
// flag 1, the events again, the 0x200000 frame (0xe802c, unless 0x800000) and the hands' states by the flags
// (volume data +0x5c and the moves' +0x2b0: 1 / 4 a hand on, 8 / 0x10 and 0x20 / 0x40 off-switches)
void hit_volumes_frame2(u8* hv) {
    u8* c = p8(w(hv, 0x30));
    u32 anim = 0;
    if (const u32 cur = w(p8(w(c, 0x1b0)), 8)) anim = w(p8(cur), 4);
    const u32 dying = (u32(w(c, 0x168)) >> 13) & 1;
    u8* head = hv + 0xa8;
    if (!dying && p8(w(head, 0)) != head) {
        hv_moves_events(hv);
        for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) move_frame2(p8(w(n, 8)));
    }
    u32 stepped = 0;
    for (u8* n = p8(w(head, 0)); n != head;) {
        u8* m = p8(w(n, 8));
        u8* next = p8(w(n, 0));
        const u32 fl = w(m, 0x2b4);
        if (fl & 4) {
            w(m, 0x2b4) = std::rotl(fl >> 3, 3);   // flag 4 down
            u8* q = m + 0x2b8;
            if (q[5] == 0xff) {
                hit_volumes_drop2(hv, addr_of(m));
            } else {
                u8* set = p8(ring_pop(q));
                hit_volumes_start_now2(-1.0f, hv, addr_of(m), set);
                if (u8* o = engine::vcall<u8*>(c, 12)) {
                    const u8 kind = set[0x20];
                    if ((kind == 0x1a || kind == 0x17) && (u32(w(o, 0x38)) & 1) &&
                        !(u32(w(c, 0x16c)) & 0x1000000)) {
                        stepped = 1;
                        w(o, 0x30) = u32(w(o, 0x30)) + 1;
                    }
                    const u8 k2 = set[0x20];
                    if ((k2 == 0x1b || k2 == 0x17 || k2 == 0x19) && (u32(w(o, 0x38)) & 0x4000) &&
                        u32(w(p8(w(c, 0x3bc)), 4)) != 0) {
                        stepped = 1;
                        w(o, 0x34) = u32(w(o, 0x34)) + 1;
                    }
                }
            }
        }
        n = next;
    }
    if (!(dying | stepped) && !(u32(w(c, 0x16c)) & 0x800000) && !(u32(w(c, 0x168)) & 2)) {
        hit_volumes_choose2(hv, anim);
        u8* q = hv + 0xb4;
        if (q[5] != 0xff) {
            u8 allow = 8;
            bool any = false;
            for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
                any = true;
                allow &= p8(w(p8(w(n, 8)), 0x6c))[4];
            }
            if (!any || allow) hit_volumes_start_now2(-1.0f, hv, 0, p8(ring_pop(q)));
        }
    }
    static const bool old_blend = std::getenv("GOWC_OLD_HVBLEND") != nullptr;   // (PC test aid: the share unscaled)
    const f32 k = old_blend ? 0.100000001f : engine::pc_ease2(0.100000001f);   // (PC: a tenth of the way a 60 Hz frame)
    f(hv, 0x34) = std::fmaf(f32(f(hv, 0x38)) - f32(f(hv, 0x34)), k, f(hv, 0x34));
    const f32 left = f32(f(hv, 0x3c)) - engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(c, 4))), 0);
    f(hv, 0x3c) = left;
    if (left <= 0.0f) f(hv, 0x38) = 1.0f;
    f(hv, 0x68) = std::fmaf(f32(f(hv, 0x6c)) - f32(f(hv, 0x68)), k, f(hv, 0x68));
    f(hv, 0x6c) = f(p8(w(hv, 0x44)), 0x3c);
    hit_volumes_face2(hv);
    u32 timed = 0;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) timed |= u32(w(p8(w(n, 8)), 0x2b4)) & 1;
    if (timed) f(hv, 0x54) = f32(f(hv, 0x54)) + engine::obj_time_rate2(ptr<engine::ObjHdr>(u32(w(c, 4))), 0);
    else f(hv, 0x54) = 0.0f;
    if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) hv_moves_events(hv);
    if (hv_moves_flags(hv, w(p8(w(hv, 0x44)), 0x5c), 0x200000u)) {
        if (!(u32(w(p8(w(hv, 0x30)), 0x168)) & 0x2000)) hv_moves_events(hv);
        if (!hv_moves_flags(hv, w(p8(w(hv, 0x44)), 0x5c), 0x800000u)) hv_pair_align2(hv);
    }
    const u32 all = hv_moves_flags(hv, w(p8(w(hv, 0x44)), 0x5c), 0xffffffffu);
    hv_hand_state2(hv, 0, all & 1, ((all ^ 8) >> 3) & 1, ((all ^ 0x20) >> 5) & 1);
    hv_hand_state2(hv, 1, all & 4, ((all ^ 0x10) >> 4) & 1, ((all ^ 0x40) >> 6) & 1);
    hv_trails_on2(hv, all & 5);
}

// @gow2 000e6a78  the move `m`'s own entry for an event (its data +0x6c, list +0x10): among the entries whose time
// window (+0x10 .. +0x12, half floats) holds the move's time (its animation's +0xc over the clip's length, 0..1) and
// that pass the test (0xe63c8, against `m` as the current move) for `kind` and the target, the loosest-ranked ones
// (smallest rank) and of those one at random; null: none
u8* move_event_pick2(u8* m, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want) {
    u8* hv = p8(w(m, 0));
    const u32 bits = hv_state_bits2(hv);
    u8* data = p8(w(m, 0x6c));
    const s32 n = s32(u32(w(data, 0x10)) & 0xfff);
    s32 best = 0x7fffffff;
    s32 count = 0;
    u8* picks[0x40];
    for (s32 i = 0; i < n; ++i) {
        u8* lst = p8(w(m, 0x6c)) + 0x10;
        const s32 lv = s32(u32(w(lst, 0)));
        u8* list = lv ? ptr<u8>(addr_of(lst) + u32(lv >> 12)) : nullptr;
        u8* e = rel(list + u32(i) * 4);
        u8* ev = p8(w(m, 4));
        be<s32> rank = 0;
        f32 len = 0.0f;
        if (const u32 clip = w(ev, 0x3c)) len = f(p8(clip), 0x14);
        f32 t = f32(f(ev, 0xc)) / len;
        if (t > 0.0f) {
            if (!(t < 1.0f)) t = 1.0f;
        } else {
            t = 0.0f;
        }
        const f32 lo = half2(at<be<u16>>(e, 0x10));
        if (!(lo < t || lo == t)) continue;
        const f32 hi = half2(at<be<u16>>(e, 0x12));
        if (!(hi > t || hi == t)) continue;
        if (!move_entry_test2(hv, addr_of(m), e, &rank, kind, bits, tgt, tmove, tcls, thp, want)) continue;
        const s32 r = rank;
        if (best > r) {
            best = r;
            count = 1;
            picks[0] = e;
        } else if (best == r && count < 0x40) {
            picks[count++] = e;
        }
    }
    if (count <= 0) return nullptr;
    const f32 r = engine::rng_next(&engine::g_rng);
    return picks[to_int(r * f32(count))];
}

// @gow2 000ec504  (GOW1 combat_ctl_event) an event `kind` on the set (from `tgt`, with its move, class and health;
// `want` the entries' +4): the moves it plays (the current one +0xb0 first, then those on its ring without +0x2b4
// flag 8) are asked in turn for their own entry (0xe6a78), the first found started at once taking that move's place;
// with none, the set's default entries (+0x40, list +0x18) that pass the test against the current move, the
// loosest-ranked, one at random, started at once
void hv_move_event2(u8* hv, s32 kind, u32 tgt, s32 tmove, s32 tcls, s32 thp, u32 want) {
    // (n1 test aid, with GOWC_CHOICELOG set: each event on the hero's set, and the move it starts)
    bool hero_log = false;
    if (std::getenv("GOWC_CHOICELOG") && u32(g_00577968)) {
        u8* hc = p8(w(p8(u32(g_00577968)), 4));
        if (hc && u32(w(hc, 0x1c0)) == addr_of(hv)) {
            hero_log = true;
            const u32 cm = w(hv, 0xb0);
            std::fprintf(stderr, "[hevent] kind %x tgt %08x move %d cls %d hp %d want %08x cur %08x\n", u32(kind), tgt, tmove, tcls, thp,
                         want, cm ? u32(w(p8(w(p8(cm), 0x6c)), 0xc)) : 0u);
        }
    }
    u8* moves[0x40];
    s32 n = 0;
    if (const u32 cur = w(hv, 0xb0)) moves[n++] = p8(cur);
    u8* head = hv + 0xa8;
    for (u8* nd = p8(w(head, 0)); nd != head; nd = p8(w(nd, 0))) {
        u8* mv = p8(w(nd, 8));
        if (!(u32(w(mv, 0x2b4)) & 8) && n < 0x40) moves[n++] = mv;
    }
    for (s32 i = 0; i < n; ++i) {
        if (u8* e = move_event_pick2(moves[i], kind, tgt, tmove, tcls, thp, want)) {
            if (hero_log) std::fprintf(stderr, "[hevent] -> %08x (move entry)\n", rel(e) ? u32(w(rel(e), 0xc)) : 0u);
            hit_volumes_start_now2(-1.0f, hv, addr_of(moves[i]), e);
            return;
        }
    }
    const u32 bits = hv_state_bits2(hv);
    const s32 cnt = s32(u32(w(p8(w(hv, 0x40)), 0x18)) & 0xfff);
    s32 best = 0x7fffffff;
    s32 count = 0;
    u8* picks[0x40];
    for (s32 i = 0; i < cnt; ++i) {
        u8* lst = p8(w(hv, 0x40)) + 0x18;
        const s32 lv = s32(u32(w(lst, 0)));
        u8* list = lv ? ptr<u8>(addr_of(lst) + u32(lv >> 12)) : nullptr;
        u8* e = rel(list + u32(i) * 4);
        be<s32> rank = 0;
        // (b196: any set's watched entry, not only the hero's: the event kind, target and the entry's test)
        if (rel(e) && choice_watch2(u32(w(rel(e), 0xc))))
            std::fprintf(stderr, "[hevent] set entry %08x k%d c%d s%d fl %08x %08x cls %d move %d: test %d (event %x tgt %08x move %d cls %d hp %d want %08x cur %08x) bits %x thp %d..%d own %d..%d t %.2f-%.2f lvl %d it %d hpnow %.0f\n",
                         u32(w(rel(e), 0xc)), e[0x20], e[0x21], e[0x22], u32(w(e, 8)), u32(w(e, 0xc)), s8(e[0x1e]), s8(e[0x1f]),
                         move_entry_test2(hv, w(hv, 0xb0), e, nullptr, kind, bits, tgt, tmove, tcls, thp, want), u32(kind), tgt, tmove, tcls,
                         thp, want, w(hv, 0xb0) ? u32(w(p8(w(p8(w(hv, 0xb0)), 0x6c)), 0xc)) : 0u, bits, s16(at<be<u16>>(e, 0x16)),
                         s16(at<be<u16>>(e, 0x18)), s16(at<be<u16>>(e, 0x1a)), s16(at<be<u16>>(e, 0x1c)), f32(half2(at<be<u16>>(e, 0x10))),
                         f32(half2(at<be<u16>>(e, 0x12))), s8(e[0x24]), move_entry_has_item2(e), f32(f(p8(w(hv, 0x30)), 0x170)));
        if (!move_entry_test2(hv, w(hv, 0xb0), e, &rank, kind, bits, tgt, tmove, tcls, thp, want)) continue;
        const s32 r = rank;
        if (best > r) {
            best = r;
            count = 1;
            picks[0] = e;
        } else if (best == r && count < 0x40) {
            picks[count++] = e;
        }
    }
    if (count <= 0) return;
    const f32 r = engine::rng_next(&engine::g_rng);
    u8* pick = picks[to_int(r * f32(count))];
    if (hero_log) std::fprintf(stderr, "[hevent] -> %08x (set entry, %d)\n", rel(pick) ? u32(w(rel(pick), 0xc)) : 0u, count);
    hit_volumes_start_now2(-1.0f, hv, 0, pick);
}

// @gow2 000e7cdc  the hit volumes' (hv) moves played on again on their owner's (+0x30) animation controller (its slot
// 13): for each entry of the +0xa8 list, its move (+8): the data's (+0x6c) clip hash (+8) at the speed (+0 half) and
// blend (+2 half), from where its animation (+4) is now (+0xc over its clip's +0x3c length +0x14; no clip: / 0),
// clamped to 0..1. Checked against the asm.
void hv_anims_follow2(u32 hv_addr) {
    u8* hv = p8(hv_addr);
    u8* ctl = p8(vcall<u32>(p8(w(hv, 0x30)), 13));
    u8* head = hv + 0xa8;
    for (u8* n = p8(w(head, 0)); n != head; n = p8(w(n, 0))) {
        u8* mv = p8(w(n, 8));
        u8* data = p8(w(mv, 0x6c));
        u8* an = p8(w(mv, 4));
        const u32 clip = w(an, 0x3c);
        const f32 len = clip ? f32(*reinterpret_cast<const be<f32>*>(p8(clip) + 0x14)) : 0.0f;
        f32 t = f32(*reinterpret_cast<const be<f32>*>(an + 0xc)) / len;
        if (!(t > 0.0f)) t = 0.0f;
        if (!(t < 1.0f)) t = 1.0f;
        anim_ctl_play_others2(half2(at<be<u16>>(data, 0)), half2(at<be<u16>>(data, 2)), t, ctl, w(data, 8));
    }
}

}  // namespace gowc::game
