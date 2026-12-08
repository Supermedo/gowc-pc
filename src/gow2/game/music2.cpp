// SuperMedo God of War Collection PC - decompiled GOW2: the music player (GOW1 src/gow1/game/behaviours.cpp
// music_player_create 0xb8f18 / music_player_construct 0xb8e20 / music_channel_init 0xb8b04 / music_player_set_mix
// 0xb86b4). GOW2's channels are 0x6c bytes (a flag at +0x55, three more words and a float), the player 0x19c, and
// the Mix volumes come from a table of 0x44-byte entries (the block at 0x821e50) instead of the "Mix" tweak template.
#include <cstring>
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow2/game/level_system2.h"
#include "gow1/mem/heap.h"
#include "gow1/scream/plugin.h"
#include "gow1/sound/sound_init.h"

extern "C" {
// GOW2 globals (not named yet)
extern gowc::u8 g_0058b930[0x5c];   // the music unit's statics: +0 the player, then 0x16 words (0xce12c)
extern gowc::be<gowc::u32> g_00821e50;   // the Mix table's block: +4 a word, its top 20 bits the entries' offset from +4
extern gowc::be<gowc::f32> g_0056baf0;      // the frame step (60ths)
extern gowc::be<gowc::f32> g_0056bafc[];    // the time-scale groups' rates
// not decompiled yet (GOW2)
extern gowc::be<gowc::u32> g_00577968;      // the player
extern gowc::be<gowc::f32> g_0056baec;      // the frame step in seconds
}

namespace gowc::engine {
void c26_obj_play2(void* emitter, u32 sound);     // 0x2a3f68 (src/gow2/engine/c26_server2.cpp)
u32 c26_obj_find_sound2(void* emitter, u32 sound);   // 0x2a34bc (src/gow2/engine/c26_server2.cpp)
u32 name_hash_or0(const char* name);              // 0x232dc0 (src/gow2/engine/named_find.cpp)
void* find_named_hash2(u32 hash, u8* level);      // 0x232f44
void c26_def_init_empty2(void* d);   // 0x2a45d0 (src/gow2/engine/c26_server2.cpp)
void c26_obj_mark_fixed2(ObjHdr* o);   // 0x2a4bf8 (src/gow2/engine/c26_server2.cpp)
void c26_obj_set_send2(u8* o, s32 volume, u32 send);   // 0x2a36b8
void c26_obj_pause2(u8* o);                            // 0x2a41b0
void c26_obj_stop2(u8* o);                             // 0x2a4280
void c26_obj_resume2(u8* o);                           // 0x2a42d0
struct ObjHdr;
void c26_obj_kill_all2(ObjHdr* o);                     // 0x2a4b10
struct C26Obj;
u8 c26_obj_paused(C26Obj* o);                          // 0x2a3648 (src/gow1/engine/level_sets.cpp)
}

namespace gowc::snd::stream { gowc::f32 play_time_sec(gowc::u32 handle); }   // 0x45ac70 (src/gow1/scream/stream.cpp)
namespace gowc::snd {
s32 plugin_call5(u32 id, s32 func, u32 a, u32 b, u32 c, u32 d, u32 e);   // (gow1/scream/plugin.h)
void music_volumes_set2(const be<f32>* volumes);   // 0x2a676c (src/gow2/sound/sound_banks.cpp)
s32 sound_groups_faded2(u32 mask);                 // 0x2a6750
}

namespace gowc::game {

namespace {

struct MusicFade2 {
    be<f32> target;
    be<f32> time;
    be<f32> value;
};

// one of the player's two channels (GOW1 MusicChannel, 0x60 bytes there)
struct MusicChannel2 {
    be<u32> mode;            // 0x00
    be<u32> state;           // 0x04
    be<u32> body;            // 0x08 the class 0x15 sound object
    MusicFade2 fades[4];     // 0x0c [3] the master (1)
    char track[0x18];        // 0x3c
    u8 special;              // 0x54
    u8 _55;                  // 0x55 1
    u8 _56[2];
    be<u32> _58;             // 0x58 0
    be<u32> _5c;             // 0x5c 0
    be<u32> _60;             // 0x60 0
    be<s32> _64;             // 0x64 -4
    be<f32> _68;             // 0x68 -1
};
GOWC_SIZE(MusicChannel2, 0x6c);

struct MusicPlayer2 {
    MusicChannel2 channels[2];   // 0x000
    be<u32> _0d8;                // 0x0d8
    be<u32> _0dc;                // 0x0dc
    be<u32> _0e0;                // 0x0e0
    be<f32> _0e4;                // 0x0e4
    be<f32> _0e8;                // 0x0e8
    be<f32> _0ec;                // 0x0ec -1
    char playlist[0x18];         // 0x0f0
    be<f32> _108;                // 0x108
    be<f32> _10c;                // 0x10c
    be<u32> _110;                // 0x110
    be<u32> mix;                 // 0x114 the Mix entry in use
    be<f32> volumes[16];         // 0x118 its volumes
    be<f32> current[16];         // 0x158 the volumes now
    be<f32> mix_fade;            // 0x198
};
GOWC_SIZE(MusicPlayer2, 0x19c);

// @gow2 000cb8fc  a channel's play position in seconds: -1 with no sound (+0x58 clear); else its sound's (+0x5c on the
// body) stream time, 0 when the body has no such sound
f32 music_channel_time2(MusicChannel2* c) {
    if (u32(c->_58) == 0) return -1.0f;
    const u32 snd = engine::c26_obj_find_sound2(ptr<void>(u32(c->body)), u32(c->_5c));
    if (snd == 0) return 0.0f;
    return snd::stream::play_time_sec(u32(*ptr<be<u32>>(snd + 0x10)));
}

// @gow2 000cbb08 @gow2 000cc1f0  GOW1 music_channel_init 0xb8b04: an idle channel with its own class 0x15 object (made with flag
// 0x4000, then marked fixed)
void music_channel_init2(MusicChannel2* c) {
    c->body = 0;
    c->mode = 0;
    for (MusicFade2& f : c->fades) {
        f.value = 0.0f;
        f.target = 0.0f;
        f.time = 0.0f;
    }
    c->_55 = 1;
    c->_68 = -1.0f;
    c->track[0] = 0;
    c->_58 = 0;
    c->_64 = -4;
    c->_5c = 0;
    c->_60 = 0;
    c->special = 0;
    c->fades[3].target = 1.0f;
    c->fades[3].value = 1.0f;
    c->fades[3].time = 0;
    u8 def[0x58];
    engine::c26_def_init_empty2(def);
    auto& flags = *reinterpret_cast<be<u16>*>(def + 0x46);
    flags = u16(flags) | 0x4000;
    auto* d = reinterpret_cast<engine::ObjDef*>(def);
    engine::ObjClass* m = engine::class_by_type(engine::obj_class(*reinterpret_cast<be<u16>*>(def + 2)));
    engine::ObjHdr* o = m->vt->create(m, d);
    engine::ObjClass* m2 = engine::obj_class_of(o);
    m2->vt->activate(m2, o);
    c->body = addr_of(o);
    engine::c26_obj_mark_fixed2(o);
}

// @gow2 002a6388  a Mix entry's volumes: the 15 at +4..+0x3c times 1024, then +0x40 as it is
void mix_entry_volumes2(const u8* e, be<f32>* out) {
    const f32 scale = 1024.0f;
    for (int i = 0; i < 15; ++i) out[i] = f32(*reinterpret_cast<const be<f32>*>(e + 4 + 4 * i)) * scale;
    out[15] = f32(*reinterpret_cast<const be<f32>*>(e + 0x40));
}

}  // namespace

// @gow2 000cb810  GOW1 music_player_set_mix 0xb86b4: switches to Mix entry `mix` and copies its volumes
void music_player_set_mix2(f32 fade, void* player, u32 mix) {
    auto* p = static_cast<MusicPlayer2*>(player);
    p->mix = mix;
    const u32 at = u32(g_00821e50) + 4;
    const s32 off = *ptr<be<s32>>(at);
    const u32 base = off ? u32(off >> 12) + at : 0;
    mix_entry_volumes2(ptr<const u8>(base + mix * 0x44), p->volumes);
    p->mix_fade = fade;
}

// @gow2 000cc0c8 @gow2 000cbd2c  GOW1 music_player_construct 0xb8e20
void music_player_construct2(void* player) {
    auto* p = static_cast<MusicPlayer2*>(player);
    for (MusicChannel2& c : p->channels) music_channel_init2(&c);
    const f32 zero_f = 0.0f;
    *reinterpret_cast<be<u32>*>(g_0058b930) = addr_of(p);
    p->_0d8 = 0;
    p->_0e0 = 0;
    p->_0e4 = zero_f;
    p->_0e8 = zero_f;
    char name[0x18];
    std::strncpy(name, "", sizeof(name));
    name[0x17] = 0;
    p->_110 = 0;
    p->_108 = zero_f;
    p->_10c = zero_f;
    p->_0ec = -1.0f;
    std::memcpy(p->playlist, name, sizeof(name));
    music_player_set_mix2(zero_f, p, 0);
}

// @gow2 000cc1bc  GOW1 music_player_create 0xb8f18
void music_player_create2() {
    void* p = mem::alloc(sizeof(MusicPlayer2));
    music_player_construct2(p);
}

u32 hero_engaged2(u32 player);   // 0x8d110 (hero_stats2.cpp)

// @gow2 000cb960  GOW1 music_player_engaged 0xb8180: GOW2 asks the player (0x8d110)
u8 music_player_engaged2() {
    u8 r = 0;
    if (const u32 player = g_00577968) r = u8(hero_engaged2(player));
    return r;
}

namespace {

enum : u32 {
    kChannel2Combat = 1,   // layer 2 (send 1) up while the player is engaged
    kChannel2Swap = 2,     // layer 1 (send 0) while not engaged, layer 2 while engaged
};

u8* emitter(MusicChannel2* c) { return ptr<u8>(u32(c->body)); }

void fade_to(MusicFade2& f, f32 target) {
    f.target = target;
    f.time = 2.0f;
}

s32 send_volume(f32 v) {
    const s32 r = s32(v * 1024.0f);
    return r != 0 ? r : (0.0f < v ? 1 : 0);
}

void clear_track(MusicChannel2* c) {
    char name[0x18];
    std::strncpy(name, "", sizeof(name));
    name[0x17] = 0;
    std::memcpy(c->track, name, sizeof(name));
    c->_58 = 0;
}

}  // namespace

// @gow2 000cb898  the channel's SMPD stream (+0x64, -4: none) stopped (SMPD 7) and let go
void music_channel_stream_stop2(void* channel) {
    auto* c = static_cast<MusicChannel2*>(channel);
    if (s32(c->_64) >= 0) snd::plugin_call5(0x534d5044, 7, u32(s32(c->_64)), 0, 0, 0, 0);
    c->_64 = -4;
}

void slot64_claim_b173(u32 v, u8* o);   // 0xcb59c (vslots_b173.cpp)

// @gow2 000cc354  the channel's SMPD stream (+0x64) ready to play: -2 (asked): the request made now (SMPD 0x1b, 0x24
// bytes (0xed-filled): the track's name (its record +0x58: +0 the name's offset), 0x18 at most; the kind from the
// record's +8 byte (2 -> 2, 4 -> 3, 1 -> 1, else -1); -1; 0), +0x64 -3 until the answer claims it (0xcb59c), 0. Any
// other negative: 0. A stream: 1 once SMPD's entry (state +0x3c4 + 0x38 * n) has buffered (+0x14) at least its size
// (+0, at most 0x10000). Checked against the asm.
u8 music_channel_stream_ready2(void* channel) {
    auto* c = static_cast<MusicChannel2*>(channel);
    const s32 s = c->_64;
    if (s == -2) {
        u8* rec = ptr<u8>(u32(c->_58));
        const s8 k = s8(rec[8]);
        const s32 kind = k == 2 ? 2 : k == 4 ? 3 : k == 1 ? 1 : -1;
        c->_64 = -3;
        const u32 off = *reinterpret_cast<be<u32>*>(rec);
        const char* name = off ? reinterpret_cast<const char*>(rec + off) : nullptr;
        u8 req[0x24];
        std::memset(req, 0xed, sizeof req);
        std::strncpy(reinterpret_cast<char*>(req), name ? name : "", 0x18);   // (PS3: a null name reads address 0)
        *reinterpret_cast<be<s32>*>(req + 0x18) = kind;
        *reinterpret_cast<be<s32>*>(req + 0x1c) = -1;
        *reinterpret_cast<be<s32>*>(req + 0x20) = 0;
        slot64_claim_b173(u32(snd::plugin_call(0x534d5044, 0x1b, 0x24, addr_of(req))), reinterpret_cast<u8*>(c));
        return 0;
    }
    if (s < 0) return 0;
    u8* e = sound::g_smpd_shared.state_ptr.get() + 0x3c4 + u32(s) * 0x38;
    const u32 size = *reinterpret_cast<be<u32>*>(e);
    const s32 need = size <= 0xffffu ? s32(size) : 0x10000;
    return need > s32(*reinterpret_cast<be<s32>*>(e + 0x14)) ? 0 : 1;
}

// @gow2 000cbe20  GOW1 music_channel_set_state 0xb9218: the channel's state (0 off now, 1 paused, 2 silent, 3 fading
// in, 5..7 fading out over `fade`); the same state again only shortens the fade. GOW2's state 5 never stops at once
// (GOW1 stops with no fade), and its state 0 clears only the track name.
void music_channel_set_state2(f32 fade, void* channel, u32 state) {
    auto* c = static_cast<MusicChannel2*>(channel);
    MusicFade2& f = c->fades[0];
    if (u32(c->state) == state) {
        if (f32(f.time) > fade) f.time = fade;
        c->state = state;
        return;
    }
    switch (state) {
    case 0: {
        engine::c26_obj_stop2(emitter(c));
        f.target = 0.0f;
        f.value = 0.0f;
        f.time = 0.0f;
        char name[0x18];
        std::strncpy(name, "", sizeof(name));
        name[0x17] = 0;
        std::memcpy(c->track, name, sizeof(name));
        break;
    }
    case 1:
        engine::c26_obj_pause2(emitter(c));
        [[fallthrough]];
    case 2:
        f.target = 0.0f;
        f.value = 0.0f;
        f.time = 0.0f;
        break;
    case 3:
        f.target = 1.0f;
        f.time = fade;
        if (u32(c->state) == 1) engine::c26_obj_resume2(emitter(c));
        break;
    case 5:
    case 6:
    case 7:
        f.target = 0.0f;
        f.time = fade;
        break;
    default:
        break;
    }
    c->state = state;
}

// @gow2 000cb5b4 (GOW1 music_fade_set 0xb8298)  one of a channel's fades: to `target` over `time`
void music_fade_set2(f32 target, f32 time, void* channel, u32 i) {
    auto* c = static_cast<MusicChannel2*>(channel);
    c->fades[i].time = time;
    c->fades[i].target = target;
}

// @gow2 000cbfd4  a channel's loaded track played again (the beat switch): its sound (+0x5c) started on the body, the
// flag at +0x55, fading in (state 3) over `fade`, fades 1 and 2 at 1 at once, +0x64 -4 (the PS3 leaves r4 unset)
void music_channel_replay2(f32 fade, void* channel, u32 /*r4_unused*/, u32 flag) {
    auto* c = static_cast<MusicChannel2*>(channel);
    engine::c26_obj_play2(emitter(c), u32(c->_5c));
    c->_55 = u8(flag);
    music_channel_set_state2(fade, c, 3);
    music_fade_set2(1.0f, 0.0f, c, 1);   // TOC 0x53b294, 0x53b290
    music_fade_set2(1.0f, 0.0f, c, 2);
    c->_64 = -4;
}

// @gow2 000cb5f0 (GOW1 music_master_reset 0xb843c)  the master fade back to 1 (over `fade` when the channel was
// special, which it stops being)
void music_master_reset2(f32 fade, void* channel) {
    auto* c = static_cast<MusicChannel2*>(channel);
    if (c->special) {
        c->special = 0;
        c->fades[3].target = 1.0f;
        c->fades[3].time = fade;
        return;
    }
    c->fades[3].target = 1.0f;
    c->fades[3].time = 0.0f;
}

// @gow2 000cc078 (GOW1 music_channel_stop_now 0xb94f4)  a channel stopped at once, its SMPD stream too
void music_channel_stop_now2(void* channel) {
    music_master_reset2(0.0f, channel);
    music_channel_set_state2(0.0f, channel, 0);
    music_channel_stream_stop2(channel);
}

// @gow2 000cb9a4 (GOW1 music_channel_mode_set 0xb82bc)  a channel's mode set, and its two sends faded at once to what
// the mode wants now: plain (0) both full; combat layer 1 full and layer 2 full only while the player is engaged;
// swap layer 1 while not engaged, layer 2 while engaged (another mode: the sends are left as they are)
void music_channel_mode_set2(void* channel, u32 mode) {
    auto* c = static_cast<MusicChannel2*>(channel);
    c->mode = mode;
    const f32 engaged = music_player_engaged2() != 0 ? 1.0f : 0.0f;
    if (mode == kChannel2Combat) {
        music_fade_set2(1.0f, 0.0f, c, 1);
        music_fade_set2(engaged, 0.0f, c, 2);
    } else if (mode == kChannel2Swap) {
        music_fade_set2(1.0f - engaged, 0.0f, c, 1);
        music_fade_set2(engaged, 0.0f, c, 2);
    } else if (mode == 0) {
        music_fade_set2(1.0f, 0.0f, c, 1);
        music_fade_set2(1.0f, 0.0f, c, 2);
    }
}

namespace {
// the world's default level (re-read for every step, as the PS3 does)
engine::LevelClass* music_worlds() {
    engine::ObjClass* w = engine::obj_class_by_index(22);
    return reinterpret_cast<engine::LevelClass*>(engine::sub_at(engine::set(w), engine::lset(w)->base_slot));
}
u32 level_frame_find(engine::ObjClass* l, const char* track) {
    return engine::frame_find(ptr<void>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(l) + 0x4c))), track);
}
}  // namespace

// @gow2 000cc520 (GOW1 music_track_start 0xb9ae0)  `track` on a channel: unless it plays already, the channel's stream
// stopped (and its voices, when it has any), the sound looked up in the world's levels' frames (first found), else in
// the level slots' levels that are in (flag 4) but not active; none: nothing more (not even the fade in). Found: the
// named object of the channel's old track name (+0x58) looked up in that level, the sound started on the channel's
// object and the new name kept. Then `flag` at +0x55, faded in over `fade` with both sends full. (The PS3 leaves r5
// unset.)
void music_track_start2(f32 fade, void* channel, const char* track, u32, u32 flag) {
    auto* c = static_cast<MusicChannel2*>(channel);
    music_master_reset2(0.0f, c);
    if (std::strncmp(track, c->track, 0x18) != 0) {
        music_channel_stream_stop2(c);
        if (s8(emitter(c)[0xce]) > 0) music_channel_stop_now2(c);   // voices playing
        c->_5c = 0;
        for (engine::ObjClass* l = engine::level_class_first(music_worlds()); l;
             l = engine::level_class_next(music_worlds())) {
            const u32 snd = level_frame_find(l, track);
            c->_5c = snd;
            if (snd) {
                c->_60 = addr_of(l);
                break;
            }
        }
        if (!u32(c->_5c)) {
            for (auto& slot : level_system2().levels) {
                LevelSlot2* s = slot.get();
                if (!(u32(s->flags) & 4)) continue;
                engine::ObjClass* l = s->level.get();
                if (u16(l->hdr.state) & engine::kObjStateActive) continue;
                const u32 snd = level_frame_find(l, track);
                c->_5c = snd;
                if (snd) {
                    c->_60 = addr_of(l);
                    break;
                }
            }
            if (!u32(c->_5c)) {
                // (the PS3 then walks the world's levels once more and does nothing with them)
                for (engine::ObjClass* l = engine::level_class_first(music_worlds()); l;
                     l = engine::level_class_next(music_worlds())) {
                }
                return;
            }
        }
        c->_58 = addr_of(engine::find_named_hash2(engine::name_hash_or0(c->track), ptr<u8>(u32(c->_60))));
        engine::c26_obj_play2(emitter(c), u32(c->_5c));
        char name[0x18];
        std::strncpy(name, track, sizeof(name));
        name[0x17] = 0;
        std::memcpy(c->track, name, sizeof(name));
    }
    c->_55 = u8(flag);
    music_channel_set_state2(fade, c, 3);
    music_fade_set2(1.0f, 0.0f, c, 1);
    music_fade_set2(1.0f, 0.0f, c, 2);
}

// @gow2 000cda34  can the channel take `track` in step: the sound looked up in the world's
// levels' frames (first found: +0x5c, its level +0x60; none: 0), the named object of the channel's old track name
// (+0x58) in that level (none, or its name empty: 0). Then the channel's voices stopped (when it has any), state 9
// and the new name kept; the record's +8 kind (2 -> 2, 4 -> 3, 1 -> 1, else 0 at once) and the SMPD stream asked
// for as in 0xcc354 (+0x64 -3, request 0x1b of 0x24 bytes, 0xcb59c claims the answer): 1. Checked against the asm.
s32 music_channel_take_in_step_b177(void* channel, const char* track) {
    auto* c = static_cast<MusicChannel2*>(channel);
    for (engine::ObjClass* l = engine::level_class_first(music_worlds()); l;
         l = engine::level_class_next(music_worlds())) {
        const u32 snd = level_frame_find(l, track);
        c->_5c = snd;
        if (snd) {
            c->_60 = addr_of(l);
            break;
        }
    }
    if (!u32(c->_5c)) return 0;
    c->_58 = addr_of(engine::find_named_hash2(engine::name_hash_or0(c->track), ptr<u8>(u32(c->_60))));
    u8* rec = ptr<u8>(u32(c->_58));
    if (!rec) return 0;
    {
        const u32 off = *reinterpret_cast<be<u32>*>(rec);
        if (!off || *reinterpret_cast<const char*>(rec + off) == 0) return 0;   // (PS3: no name reads address 0)
    }
    if (s8(emitter(c)[0xce]) > 0) music_channel_stop_now2(c);
    c->state = 9;
    char name[0x18];
    std::strncpy(name, track, sizeof(name));
    name[0x17] = 0;
    std::memcpy(c->track, name, sizeof(name));
    rec = ptr<u8>(u32(c->_58));
    const s8 k = s8(rec[8]);
    const s32 kind = k == 2 ? 2 : k == 4 ? 3 : k == 1 ? 1 : 0;
    if (!kind) return 0;
    c->_64 = -3;
    const u32 off = *reinterpret_cast<be<u32>*>(rec);
    const char* nm = off ? reinterpret_cast<const char*>(rec + off) : nullptr;
    u8 req[0x24];
    std::memset(req, 0xed, sizeof req);
    std::strncpy(reinterpret_cast<char*>(req), nm ? nm : "", 0x18);
    *reinterpret_cast<be<s32>*>(req + 0x18) = kind;
    *reinterpret_cast<be<s32>*>(req + 0x1c) = -1;
    *reinterpret_cast<be<s32>*>(req + 0x20) = 0;
    slot64_claim_b173(u32(snd::plugin_call(0x534d5044, 0x1b, 0x24, addr_of(req))), reinterpret_cast<u8*>(c));
    return 1;
}

// @gow2 000cdd50 (GOW1 music_play 0xba1dc)  a track on the music player: the current channel fades back in if it plays
// it already; else with `sync`, when the current channel's named track object has frames (+0xc low 12 bits) and is
// not fading out, the other channel may take the track in step (0xcda34): then the switch waits (state 3, over
// `fade`). Otherwise the other channel starts it (`flag` its +0x55) in the plain mode; with `cross` the old channel
// fades out to stop. (The PS3 leaves r5 unset.)
void music_play2(f32 fade, u32 player, const char* track, s32 cross, s32 flag, s32 sync) {
    auto* p = ptr<MusicPlayer2>(player);
    u32 cur = p->_0d8;
    MusicChannel2* c = &p->channels[cur];
    if (std::strncmp(track, c->track, 0x18) == 0) {
        music_channel_set_state2(fade, c, 3);
        p->_0dc = 0;
        return;
    }
    if (sync && u32(c->_58) && (u32(*ptr<be<u32>>(u32(c->_58) + 0xc)) & 0xfff) > 0 && u32(c->state) != 5) {
        if (music_channel_take_in_step_b177(&p->channels[cur ^ 1], track) != 0) {
            p->_0ec = -1.0f;
            p->_0dc = 3;
            p->_10c = fade;
            p->_108 = fade;
            return;
        }
        cur = p->_0d8;
    }
    p->_0d8 = cur ^ 1;
    music_track_start2(fade, &p->channels[cur ^ 1], track, 0, u32(u8(flag)));
    music_channel_mode_set2(&p->channels[u32(p->_0d8)], 0);
    if (cross) {
        MusicChannel2* old = &p->channels[u32(p->_0d8) ^ 1];
        if (u32(old->state) != 5) music_channel_set_state2(fade, old, 5);
    }
    p->_0dc = 0;
}

// @gow2 000ccdc0 (GOW1 music_channel_special_frame 0xba8b0)  a special channel's frame: its track looked for in the
// world's levels (first found) and played there, with its beat object (+0x58) from that level; the master fade back
// to 1 over 3 seconds
void music_channel_special_frame2(void* channel) {
    auto* c = static_cast<MusicChannel2*>(channel);
    for (engine::ObjClass* l = engine::level_class_first(music_worlds()); l;
         l = engine::level_class_next(music_worlds())) {
        const u32 snd = level_frame_find(l, c->track);
        if (!snd) continue;
        c->_5c = snd;
        c->_60 = addr_of(l);
        c->_58 = addr_of(engine::find_named_hash2(engine::name_hash_or0(c->track), reinterpret_cast<u8*>(l)));
        engine::c26_obj_play2(emitter(c), u32(c->_5c));
        music_master_reset2(3.0f, c);
        return;
    }
}

// @gow2 000ccf6c  GOW1 music_channel_frame 0xbaa28: its state, the sends' targets from the player being engaged,
// the fades (over the frame step in seconds), then both sends' volumes to its emitter. GOW2 leaves state 9 alone
// when the sound ends, forgets the track's beat object (+0x58) with its name, and stops a state-5 channel one frame
// later (state 8).
void music_channel_frame2(void* channel) {
    auto* c = static_cast<MusicChannel2*>(channel);
    const f32 step = g_0056baec;
    if (c->special != 0) {
        music_channel_special_frame2(c);
    } else {
        if (u32(c->state) == 1 && !(s8(emitter(c)[0xcf]) > 0)) engine::c26_obj_pause2(emitter(c));   // (0x2a3648 paused)
        const u32 st = c->state;
        if (st != 0 && st != 9 && !(s8(emitter(c)[0xce]) > 0)) {   // the sound ended
            c->state = 0;
            clear_track(c);
        }
        const u32 mode = c->mode;
        if (mode == kChannel2Combat || mode == kChannel2Swap) {
            const bool engaged = music_player_engaged2() != 0;
            if (mode == kChannel2Swap) {
                if (engaged) {
                    if (f32(c->fades[1].target) > 0.0f) fade_to(c->fades[1], 0.0f);
                } else {
                    if (f32(c->fades[1].target) < 1.0f) fade_to(c->fades[1], 1.0f);
                }
            }
            if (engaged) {
                if (f32(c->fades[2].target) < 1.0f) fade_to(c->fades[2], 1.0f);
            } else {
                if (f32(c->fades[2].target) > 0.0f) fade_to(c->fades[2], 0.0f);
            }
        }
    }
    for (MusicFade2& f : c->fades) {
        const f32 t = f.time;
        if (step < t) {
            const f32 v = f.value;
            f.time = t - step;
            f.value = (step / t) * (f32(f.target) - v) + v;
        } else {
            f.time = 0.0f;
            f.value = f32(f.target);
        }
    }
    const f32 v0 = f32(c->fades[0].value) * f32(c->fades[1].value) * f32(c->fades[3].value);
    const s32 send0 = send_volume(v0);
    const f32 v1 = f32(c->fades[3].value) * (f32(c->fades[0].value) * f32(c->fades[2].value));
    const s32 send1 = send_volume(v1);
    if (c->special == 0 && (send0 | send1) == 0) {
        switch (u32(c->state)) {
        case 6:   // paused once silent
            engine::c26_obj_pause2(emitter(c));
            c->state = 1;
            break;
        case 5:   // stopped the next frame
            c->state = 8;
            break;
        case 7:
            c->state = 2;
            break;
        case 8:
            engine::c26_obj_stop2(emitter(c));
            clear_track(c);
            c->state = 0;
            break;
        default:
            break;
        }
    }
    engine::c26_obj_set_send2(emitter(c), send0, 0);
    engine::c26_obj_set_send2(emitter(c), send1, 1);
}

namespace {
enum : u32 {
    kMusic2Idle = 0,
    kMusic2Switch = 1,   // after _0e8 runs out (or the current channel goes quiet) the other channel takes over
    kMusic2Track = 2,    // one track on the current channel
    kMusic2OnBeat = 3,   // the other channel takes over at the current track's next beat mark
};
f32 frame_step2() { return f32(g_0056bafc[0]) * f32(g_0056baf0); }
}  // namespace

// @gow2 000cd58c  GOW1 music_frame 0xbadb0: the mix fade, the volumes handed to the sound settings, then the
// channels and the state. GOW2 has no playlist state; its third state switches channels on a beat mark of the
// playing track (a self-relative float list at +0xc of the channel's _58 object).
void music_frame2(void* player) {
    auto* p = static_cast<MusicPlayer2*>(player);
    if (const f32 fade = p->mix_fade; fade >= 0.0f) {
        const f32 left = fade - frame_step2();
        if (left <= 0.0f) {
            p->mix_fade = -1.0f;
            std::memcpy(p->current, p->volumes, sizeof(p->current));
        } else {
            const f32 k = left / fade;
            for (int i = 0; i < 16; ++i) {
                const f32 to = p->volumes[i];
                p->current[i] = k * (f32(p->current[i]) - to) + to;
            }
            p->mix_fade = left;
        }
    }
    snd::music_volumes_set2(p->current);
    if (snd::sound_groups_faded2(2) != 0) return;   // the music group faded out
    const u8 engaged = music_player_engaged2();
    music_channel_frame2(&p->channels[u32(p->_0d8)]);
    music_channel_frame2(&p->channels[u32(p->_0d8) ^ 1]);
    switch (u32(p->_0dc)) {
    case kMusic2Track: {
        MusicChannel2* c = &p->channels[u32(p->_0d8)];
        const u32 st = c->state;
        if (st > 2 && engaged == 0) {
            music_channel_set_state2(p->_10c, c, p->_110);
        } else if (st == 0) {
            if (engaged != 0) music_track_start2(0.0f, c, p->playlist, 0, 1);
        } else if (engaged != 0) {
            music_channel_set_state2(p->_108, c, 3);
        }
        return;
    }
    case kMusic2OnBeat: {
        const f32 pos = music_channel_time2(&p->channels[u32(p->_0d8)]);
        const f32 last = p->_0ec;
        if (last < 0.0f) {
            if (music_channel_stream_ready2(&p->channels[u32(p->_0d8) ^ 1]) != 0) p->_0ec = pos;
            return;
        }
        if (pos == last) return;
        const u32 cur = p->_0d8;
        u8* track = ptr<u8>(u32(p->channels[cur]._58));
        auto* list = reinterpret_cast<be<u32>*>(track + 0xc);
        const s32 w = s32(u32(*list));
        const auto* beats = w ? reinterpret_cast<const be<f32>*>(reinterpret_cast<u8*>(list) + (w >> 12)) : nullptr;
        const s32 n = s32(u32(*list) & 0xfff);
        for (s32 i = 0; i < n; ++i) {
            const f32 b = beats[i];
            if (last < b && pos >= b) {
                p->_0d8 = cur ^ 1;
                music_channel_set_state2(p->_10c, &p->channels[cur], 5);
                music_channel_replay2(p->_108, &p->channels[u32(p->_0d8)], 0, 0);
                p->_0ec = pos;
                p->_0dc = kMusic2Idle;
                return;
            }
            if (!(pos >= b)) break;
        }
        p->_0ec = pos;
        return;
    }
    case kMusic2Switch: {
        if (f32(p->_0e8) > 0.0f) {
            const f32 t = f32(p->_0e8) - frame_step2();
            p->_0e8 = t;
            if (!(t <= 0.0f)) return;
            p->_0e8 = 0.0f;
        } else if (u32(p->channels[u32(p->_0d8)].state) != 0) {
            return;
        }
        const u32 other = u32(p->_0d8) ^ 1;
        if (u32(p->channels[other].state) != 0) {
            music_channel_set_state2(p->_0e4, &p->channels[other], 3);
            p->_0dc = u32(p->_0e0);
        } else {
            p->_0dc = kMusic2Idle;
        }
        p->_0d8 = u32(p->_0d8) ^ 1;
        return;
    }
    default:
        return;
    }
}

// @gow2 000ce12c  the 0x16 words after the player cleared
void music_statics_clear2() {
    auto* w = reinterpret_cast<be<u32>*>(g_0058b930 + 4);
    for (int i = 0; i < 0x16; ++i) w[i] = 0;
}

// @gow2 000cd318  both channels stopped (a playing one fades out over `fade`, an idle one at once); with no fade
// each is stepped twice so it is quiet now; the player's +0xdc cleared
void music_stop_all2(void* player, f32 fade) {
    auto* p = static_cast<MusicPlayer2*>(player);
    for (MusicChannel2& c : p->channels) {
        if (u32(c.state) > 2)
            music_channel_set_state2(fade, &c, 5);
        else
            music_channel_set_state2(0.0f, &c, 0);
        music_channel_stream_stop2(&c);
        if (fade <= 0.0f) {
            music_channel_frame2(&c);
            music_channel_frame2(&c);
        }
    }
    p->_0dc = 0;
}

// @gow2 000ccb70  (GOW1 music_channel_level_gone 0xba66c) a level goes: a channel playing a track from it (+0x60;
// with a track and not special) looks for the track in the world's other levels: found, the sound (+0x5c), its level
// (+0x60) and the named object of the track (+0x58) are taken there and the sound started; none: the channel is
// orphaned (0xcb5d8). Either way its object's voices are then killed
void music_channel_level_gone2(MusicChannel2* c, u32 level) {
    if (u32(c->_60) != level || c->track[0] == 0 || c->special != 0) return;
    u32 snd = 0;
    for (engine::ObjClass* l = engine::level_class_first(music_worlds()); l;
         l = engine::level_class_next(music_worlds())) {
        if (addr_of(l) == level) continue;
        snd = level_frame_find(l, c->track);
        if (snd) {
            c->_5c = snd;
            c->_60 = addr_of(l);
            c->_58 = addr_of(engine::find_named_hash2(engine::name_hash_or0(c->track), reinterpret_cast<u8*>(l)));
            break;
        }
    }
    if (snd) {
        engine::c26_obj_play2(emitter(c), snd);
    } else {
        c->special = 1;   // (0xcb5d8 music_channel_orphan: the master fade's target and time 0)
        c->fades[3].target = 0.0f;
        c->fades[3].time = 0.0f;
    }
    engine::c26_obj_kill_all2(reinterpret_cast<engine::ObjHdr*>(emitter(c)));
}

// @gow2 000ccd58  (GOW1 music_level_gone 0xba838) both channels (the current one first)
void music_level_gone2(u32 player, engine::ObjClass* level) {
    auto* p = ptr<MusicPlayer2>(player);
    music_channel_level_gone2(&p->channels[u32(p->_0d8)], addr_of(level));
    music_channel_level_gone2(&p->channels[u32(p->_0d8) ^ 1], addr_of(level));
}

void sound_group_stop2();   // 0x13f3f4 (sound_group2.cpp)

// @gow2 000cc8f0  (GOW1 music_channel_restore 0xb9d74) a channel back from its snapshot (0x54 bytes: the track at +0,
// the fades at +0x18, mode +0x48, state +0x4c, special +0x50): a named track is started at once (flag 1), the fades,
// mode, state and special copied, +0x55 set; a channel held (state 1) has its sounds paused
void music_channel_restore2(void* channel, const u8* s) {
    auto* c = static_cast<MusicChannel2*>(channel);
    if (s[0] != 0) music_track_start2(0.0f, c, reinterpret_cast<const char*>(s), 0, 1);
    for (u32 i = 0; i < 4; ++i) {
        const auto* fs = reinterpret_cast<const be<f32>*>(s + 0x18 + i * 0xc);
        c->fades[i].target = f32(fs[0]);
        c->fades[i].time = f32(fs[1]);
        c->fades[i].value = f32(fs[2]);
    }
    c->mode = u32(*reinterpret_cast<const be<u32>*>(s + 0x48));
    const u32 state = *reinterpret_cast<const be<u32>*>(s + 0x4c);
    c->state = state;
    c->_55 = 1;
    c->special = s[0x50];
    if (state != 1) return;
    auto* body = ptr<engine::C26Obj>(u32(c->body));
    if (engine::c26_obj_paused(body)) return;
    engine::c26_obj_pause2(ptr<u8>(u32(c->body)));
}

// @gow2 000cd3e0  (GOW1 music_player_restore 0xb9e5c; GOW2 keeps no pending copy) the music player back from a save's
// snapshot (0xe4 bytes): stopped, +0xd8, both channels and the playlist name restored, the state (+0xdc) and its
// words (1: +0xe0..+0xe8; 2 / 3: +0x108..+0x110), the Mix entry set and the sound group's fade stopped
void music_player_restore2(void* player, const u8* s) {
    auto* p = static_cast<MusicPlayer2*>(player);
    auto rw = [s](u32 off) { return u32(*reinterpret_cast<const be<u32>*>(s + off)); };
    auto rf = [s](u32 off) { return f32(*reinterpret_cast<const be<f32>*>(s + off)); };
    music_stop_all2(p, 0.0f);
    p->_0d8 = rw(0xa8);
    music_channel_restore2(&p->channels[0], s);
    music_channel_restore2(&p->channels[1], s + 0x54);
    std::memcpy(p->playlist, s + 0xbc, sizeof(p->playlist));
    const s32 state = s32(rw(0xac));
    p->_0dc = u32(state);
    if (state == 1) {
        p->_0e0 = rw(0xb0);
        p->_0e4 = rf(0xb4);
        *reinterpret_cast<be<u32>*>(&p->_0e8) = rw(0xb8);
    } else if (state == 2 || state == 3) {
        p->_108 = rf(0xd4);
        p->_10c = rf(0xd8);
        p->_110 = rw(0xdc);
    }
    music_player_set_mix2(0.0f, p, u32(s32(rw(0xe0))));
    sound_group_stop2();
}

// @gow2 000cd57c  (GOW1 music_restore 0xba014) the music player back from a snapshot
void music_restore2(const u8* snap) { music_player_restore2(ptr<void>(u32(*reinterpret_cast<be<u32>*>(g_0058b930))), snap); }

// @gow2 000cbaec  the music player's current channel's (+0xd8) mode set (0xcb9a4)
void music_player_mode_set2(void* player, u32 mode) {
    auto* p = static_cast<MusicPlayer2*>(player);
    music_channel_mode_set2(&p->channels[u32(p->_0d8)], mode);
}

void music_channel_fade_out2(f32 target, f32 time, u8* c);   // 0xcb588 (twins_b173.cpp)

// @gow2 000cbc6c  (GOW1 music_fades_set 0xb88f4; Internal3 0x1d) fades of the current channel: for each of fades 0..2
// whose bit is set in `mask`, to `level` / 1024 over `time`
void music_fades_set2(f32 time, void* player, s32 mask, s32 level) {
    auto* p = static_cast<MusicPlayer2*>(player);
    for (u32 i = 0; i <= 2; ++i)
        if ((mask >> i) & 1) music_fade_set2(f32(s64(level)) * 0.0009765625f, time, &p->channels[u32(p->_0d8)], i);
}

// @gow2 000cca08  (GOW1 music_switch 0xba4ec; Internal3 0x33 / 0x36) a switch to `track` unless one is under way
// (state 1): a playing current channel fades out over `fade` (n > 0: to n / 1024, else to state 6), the other one
// stopped first; the track starts on the channel then current; after `wait` (or once the current channel goes quiet)
// the player goes back to its state, the other channel faded in over `switch_fade`
void music_switch2(f32 fade, f32 wait, f32 switch_fade, void* player, const char* track, s32 n) {
    auto* p = static_cast<MusicPlayer2*>(player);
    if (u32(p->_0dc) == 1) return;
    u32 cur = p->_0d8;
    if (u32(p->channels[cur].state) != 0) {
        if (u32(p->channels[cur ^ 1].state) != 0) {
            music_channel_set_state2(0.0f, &p->channels[cur ^ 1], 0);
            cur = p->_0d8;
        }
        if (n > 0)
            music_channel_fade_out2(f32(s64(n)) * 0.0009765625f, fade, reinterpret_cast<u8*>(&p->channels[cur]));
        else
            music_channel_set_state2(fade, &p->channels[cur], 6);
        cur = u32(p->_0d8) ^ 1;
        p->_0d8 = cur;
    }
    music_track_start2(0.0f, &p->channels[cur], track, 0, 1);   // (the PS3 leaves r5 as it is)
    const u32 state = p->_0dc;
    p->_0e4 = switch_fade;
    p->_0e8 = wait;
    p->_0dc = 1;
    p->_0e0 = state;
}

// @gow2 000cdf78  (GOW1 music_play_track 0xba338; Internal3 0x34) a track (its name kept as the playlist name, at
// most 0x17 characters) with fades in / out: modes 0..2 play it at once (crossfading, 0xcdd50) in that channel mode
// (state 0); modes 3 / 4 / 5 wait for it (state 2), the channel to go to state 5 / 6 / 7 once the player is no
// longer engaged
void music_play_track2(f32 fade_in, f32 fade_out, void* player, const char* track, s32 mode) {
    auto* p = static_cast<MusicPlayer2*>(player);
    char name[0x18];
    std::strncpy(name, track, sizeof(name));   // @lib gow2 00372eec strncpy
    name[0x17] = 0;
    p->_10c = fade_out;
    std::memcpy(p->playlist, name, sizeof(name));
    p->_108 = fade_in;
    if (mode <= 2) {
        music_play2(fade_in, addr_of(p), track, 1, 1, 1);
        music_player_mode_set2(p, u32(mode));
        p->_0dc = 0;
        return;
    }
    music_master_reset2(0.0f, &p->channels[u32(p->_0d8)]);
    p->_0dc = 2;
    if (mode == 3)
        p->_110 = 5;
    else if (mode == 4)
        p->_110 = 6;
    else if (mode == 5)
        p->_110 = 7;
}

}  // namespace gowc::game
