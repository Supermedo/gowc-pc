// SuperMedo God of War Collection PC - decompiled GOW1: the music player's script calls and its restore from
// a save (0xb8280, 0xb9d18-0xba024, 0xba338-0xba4ec, 0xba8b0; the rest of the music player is behaviours.cpp)
#include <cstring>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/level_set.h"
#include "gow1/game/statics.h"
#include "gow1/vfs/tweak_template.h"
#include "sdk/libc.h"

namespace gowc::engine {
struct C26Obj;
u8 c26_obj_paused(C26Obj* o);              // 0x1aeaec
void c26_obj_pause(C26Obj* o);             // 0x1b063c
void c26_obj_play(C26Obj* o, u32 sound);   // 0x1af2f0
s32 sound_groups_faded(u32 mask);          // 0x1b2a04
}  // namespace gowc::engine

namespace gowc::game {

// behaviours.cpp
struct MusicChannel;
struct MusicPlayer;
struct Tu000b71f8Statics;
extern Tu000b71f8Statics g_tu_000b71f8;
MusicPlayer* music_player();
void music_channel_set_state(f32 fade, MusicChannel* c, u32 state);   // 0xb9218
void music_mode_set(MusicPlayer* p, u32 mode);                        // 0xb8404
void music_track_start(f32 fade, MusicChannel* c, const char* track);  // 0xb9ae0
void music_player_stop(MusicPlayer* p, f32 fade);                     // 0xb9464
void music_play(f32 fade, MusicPlayer* p, const char* track, u32 cross);   // 0xba1dc
void music_master_reset(f32 fade, MusicChannel* c);                   // 0xb843c
void music_player_set_mix(f32 fade, MusicPlayer* p, u32 mix);         // 0xb86b4

namespace {

// views of behaviours.cpp's MusicChannel / MusicPlayer (the same layouts)
struct Fade {
    be<f32> target, time, value;
};
struct Channel {
    be<u32> mode;          // 0x00
    be<u32> state;         // 0x04
    be<u32> body;          // 0x08 the class 26 sound object
    Fade fades[4];         // 0x0c
    char track[0x18];      // 0x3c
    u8 special;            // 0x54
    u8 _55[3];
    be<u32> sound;         // 0x58 the sound found
    be<u32> level;         // 0x5c the level it was found in
};
GOWC_SIZE(Channel, 0x60);
struct Player {
    Channel channels[2];   // 0x000
    be<u32> cur;           // 0x0c0
    be<u32> state;         // 0x0c4
    be<u32> next_state;    // 0x0c8
    be<f32> switch_fade;   // 0x0cc
    be<f32> switch_wait;   // 0x0d0
    char playlist[0x18];   // 0x0d4
    be<f32> fade_in;       // 0x0ec
    be<f32> fade_out;      // 0x0f0
    be<u32> out_state;     // 0x0f4
    be<u32> list;          // 0x0f8 the PlayList instance
    be<u32> list_num;      // 0x0fc
    be<f32> list_wait;     // 0x100
    be<u32> mix;           // 0x104
};
GOWC_OFFSET(Player, mix, 0x104);

// the statics' fields used here (behaviours.cpp's Tu000b71f8Statics)
struct Statics {
    u8 _00[0x0c];
    u8 pending[0xec];      // +0x0c a music snapshot waiting for the music group to come back
    be<u32> mix;           // +0xf8
    be<u32> playlist;      // +0xfc the PlayList template
    u8 restore_pending;    // +0x100
};
GOWC_OFFSET(Statics, restore_pending, 0x100);

Player* view(MusicPlayer* p) { return reinterpret_cast<Player*>(p); }
MusicChannel* channel(Player* p, u32 i) { return reinterpret_cast<MusicChannel*>(&p->channels[i]); }
Statics& statics() { return reinterpret_cast<Statics&>(g_tu_000b71f8); }
engine::C26Obj* sound(Channel* c) { return ptr<engine::C26Obj>(u32(c->body)); }

// the save's snapshot of a channel (music_channel_snapshot 0xb847c)
struct ChannelSnap {
    char track[0x18];      // 0x00
    Fade fades[4];         // 0x18
    be<u32> mode;          // 0x48
    be<u32> state;         // 0x4c
    u8 special;            // 0x50
    u8 _51[3];
};
GOWC_SIZE(ChannelSnap, 0x54);
// the save's snapshot of the player (music_player_snapshot 0xb850c, 0xec bytes)
struct PlayerSnap {
    ChannelSnap channels[2];   // 0x00
    be<u32> cur;               // 0xa8
    be<u32> state;             // 0xac
    be<u32> next_state;        // 0xb0
    be<u32> list_num;          // 0xb4
    be<f32> list_wait;         // 0xb8
    be<f32> switch_fade;       // 0xbc
    be<f32> switch_wait;       // 0xc0
    u8 playlist[0x18];         // 0xc4
    be<f32> fade_in;           // 0xdc
    be<f32> fade_out;          // 0xe0
    be<u32> out_state;         // 0xe4
    be<u32> mix;               // 0xe8
};
GOWC_SIZE(PlayerSnap, 0xec);

// @gow1 000b9d18  a channel back from its snapshot: its track restarted (at once), the fades, mode, state and
// special flag copied; paused again when it was paused (state 1) or special and silenced
void music_channel_restore(Channel* c, const ChannelSnap* s) {
    if (s->track[0] != 0) music_track_start(0.0f, reinterpret_cast<MusicChannel*>(c), s->track);
    for (int i = 0; i < 4; ++i) {
        c->fades[i].target = f32(s->fades[i].target);
        c->fades[i].time = f32(s->fades[i].time);
        c->fades[i].value = f32(s->fades[i].value);
    }
    c->mode = u32(s->mode);
    const u32 state = s->state;
    c->state = state;
    c->special = s->special;
    if (!((s->special != 0 && f32(c->fades[3].value) == 0.0f) || state == 1)) return;
    if (engine::c26_obj_paused(sound(c))) return;
    engine::c26_obj_pause(sound(c));
}

}  // namespace

// @gow1 000b8280 @gow2-twin 000cb588  a channel fading (state 4) to `target` over `time`
void music_channel_fade_out(f32 target, f32 time, MusicChannel* mc) {
    auto* c = reinterpret_cast<Channel*>(mc);
    c->state = 4;
    c->fades[0].target = target;
    c->fades[0].time = time;
}

// @gow1 000b9e5c  the music player back from a save's snapshot (0xec bytes). While the music sound group is
// faded out the snapshot is kept (the statics' pending copy, the music frame restoring it later) instead.
void music_player_restore(MusicPlayer* mp, const u8* snap) {
    Statics& g = statics();
    if (engine::sound_groups_faded(2) != 0) {
        g.restore_pending = 1;
        std::memcpy(g.pending, snap, 0xec);
        return;
    }
    g.restore_pending = 0;
    music_player_stop(mp, 0.0f);
    Player* p = view(mp);
    const auto* s = reinterpret_cast<const PlayerSnap*>(snap);
    p->cur = u32(s->cur);
    music_channel_restore(&p->channels[0], &s->channels[0]);
    music_channel_restore(&p->channels[1], &s->channels[1]);
    std::memcpy(p->playlist, s->playlist, sizeof(p->playlist));
    const u32 state = s->state;
    p->state = state;
    if (state == 2) {
        p->next_state = u32(s->next_state);
        p->switch_fade = f32(s->switch_fade);
        p->switch_wait = f32(s->switch_wait);
    } else if (state == 3) {
        p->fade_in = f32(s->fade_in);
        p->fade_out = f32(s->fade_out);
        p->out_state = u32(s->out_state);
    } else if (state == 1) {
        const u32 n = s->list_num;
        p->list_num = n;
        p->list_wait = f32(s->list_wait);
        p->list = addr_of(vfs::template_instance(ptr<vfs::TweakTemplate>(u32(g.playlist)), u16(n), true));
    }
    music_player_set_mix(0.0f, mp, u32(s->mix));
}

// @gow1 000ba014 @gow2-open 000cd57c  the music player back from a snapshot
void music_restore(const u8* snap) { music_player_restore(music_player(), snap); }

// @gow1 000ba024  playlist `n` (its first track at +0x1f4) started over `fade`: kept on the channel that
// plays it already (the other one fading out to stop), else started on the other channel; an empty track
// stops the music. The player then runs the playlist (state 1).
void music_play_playlist(f32 fade, MusicPlayer* mp, s32 n) {
    Player* p = view(mp);
    auto* inst = reinterpret_cast<u8*>(
        vfs::template_instance(ptr<vfs::TweakTemplate>(u32(statics().playlist)), u16(n), true));
    if (!inst) return;
    const char* track = reinterpret_cast<const char*>(inst + 0x1f4);
    if (track[0] == 0) {
        music_player_stop(mp, fade);
    } else {
        const u32 cur = p->cur;
        const u32 other = cur ^ 1;
        if (std::strcmp(p->channels[cur].track, track) == 0) {
            music_channel_set_state(fade, channel(p, cur), 3);
            const u32 next = u32(p->cur) ^ 1;
            p->cur = next;
            music_channel_set_state(fade, channel(p, next), 5);   // (the PS3 makes the other channel current here)
        } else if (std::strcmp(p->channels[other].track, track) != 0) {
            music_track_start(fade, channel(p, other), track);
        } else {
            music_channel_set_state(fade, channel(p, other), 3);
            music_channel_set_state(fade, channel(p, u32(p->cur)), 5);
        }
    }
    p->list_num = u32(n);
    p->list = addr_of(inst);
    p->state = 1;
    p->list_wait = 0.0f;
}

// @gow1 000ba338  a track (name kept as the player's playlist name, at most 0x17 characters) with fades in /
// out: modes 0..2 play it at once (crossfading) in that channel mode; modes 3 / 4 / 5 hand it to the track
// state (3) with the channel to go to state 5 / 6 / 7 when the player is no longer engaged
void music_play_track(f32 fade_in, f32 fade_out, MusicPlayer* mp, const char* track, s32 mode) {
    Player* p = view(mp);
    char name[0x18];
    std::strncpy(name, track, sizeof(name));
    name[0x17] = 0;
    std::memcpy(p->playlist, name, sizeof(name));
    p->fade_out = fade_out;
    p->fade_in = fade_in;
    if (mode <= 2) {
        music_play(fade_in, mp, track, 1);
        music_mode_set(mp, u32(mode));
        p->state = 0;
        return;
    }
    music_master_reset(0.0f, channel(p, u32(p->cur)));
    p->state = 3;
    if (mode == 3)
        p->out_state = 5;
    else if (mode == 4)
        p->out_state = 6;
    else if (mode == 5)
        p->out_state = 7;
}

// @gow1 000ba4ec  a switch to `track` (unless one is under way): a playing current channel fades out over
// `fade` (n > 0: to n/1024 and state 4, else to state 6), the other one stopped first; the track starts on the
// channel then current; after `wait` (or once the current channel goes quiet) the player goes back to its
// state, the other channel faded in over `switch_fade` (music_frame's kMusicSwitch)
void music_switch(f32 fade, f32 wait, f32 switch_fade, MusicPlayer* mp, const char* track, s32 n) {
    Player* p = view(mp);
    if (u32(p->state) == 2) return;
    u32 cur = p->cur;
    if (u32(p->channels[cur].state) != 0) {
        if (u32(p->channels[cur ^ 1].state) != 0) {
            music_channel_set_state(0.0f, channel(p, cur ^ 1), 0);
            cur = p->cur;
        }
        if (n > 0)
            music_channel_fade_out(f32(n) * 0.0009765625f, fade, channel(p, cur));
        else
            music_channel_set_state(fade, channel(p, cur), 6);
        cur = u32(p->cur) ^ 1;
        p->cur = cur;
    }
    music_track_start(0.0f, channel(p, cur), track);
    const u32 state = p->state;
    p->switch_fade = switch_fade;
    p->switch_wait = wait;
    p->state = 2;
    p->next_state = state;
}

// @gow1 000ba8b0  a special channel's frame: its track looked for in the world's levels (first found) and
// played there, the master fade back to 1 over 3 seconds
void music_channel_special_frame(MusicChannel* mc) {
    auto* c = reinterpret_cast<Channel*>(mc);
    auto worlds = [] {
        engine::LevelSet* w = engine::lset(engine::world_class());
        return reinterpret_cast<engine::LevelClass*>(engine::sub_at(w, w->base_slot));
    };
    for (engine::ObjClass* l = engine::level_class_first(worlds()); l; l = engine::level_class_next(worlds())) {
        const u32 snd = engine::frame_find(ptr<void>(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(l) + 0x4c))),
                                           c->track);
        if (snd) {
            c->sound = snd;
            c->level = addr_of(l);
            engine::c26_obj_play(sound(c), snd);
            music_master_reset(3.0f, mc);
            return;
        }
    }
}

}  // namespace gowc::game

