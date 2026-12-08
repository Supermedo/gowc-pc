// SuperMedo God of War Collection PC - decompiled GOW1: the requests scripts leave for the next frame start
// (ScriptEntityLists +0x00..+0x20, ScriptVariables +0x4158), run by 0x292b0 from boot::game_frame_start:
// a script reset, back to the start, two game flow states, a movie to play, checkpoint saves and the queued
// script call. Also the movie's "seen" list.
#include <cstring>

#include "gow1/platform/media.h"
#include "gow1/game/script_entities.h"
#include "gow1/game/actor.h"
#include "gow1/game/game_object.h"
#include "gow1/game/level_system.h"
#include "gow1/engine/name_hash.h"
#include "sdk/libc.h"

namespace gowc::game { void level_swap_request_run(); }   // 0x290fc (B)
extern "C" {
// not decompiled yet



extern gowc::be<gowc::s32> g_0053b080;      // the game flow state (0xb: playing)
extern gowc::be<gowc::u32> g_006d03ec;      // nonzero: the frame start's requests wait
extern gowc::u8 g_005615d0[0x784];          // the script handler tables (+0: count)
extern gowc::be<gowc::u32> g_player_obj;      // the player object (+4 its actor)
extern gowc::be<gowc::u32> g_00539c64;      // WideScreen
extern const gowc::be<gowc::s32> g_00474570[4];   // the movie kinds' start flags
extern char g_00539600[10];                 // the last movie's name (the event's argument)
extern gowc::be<gowc::s32> g_0053960c;      // the pair loads still to post
}

namespace gowc::game {
void game_flow_to_death();   // 0xa2e04 game_flow_b.cpp: to state 0xe (playing only)
void visited_levels_reset();   // 0xdbce4 behaviours.cpp
extern be<s32> g_pandora_00505028;
}

namespace gowc::game {

void game_flow_start();   // game_flow.cpp (0xa5318)

void handler_list_reset();   // game_systems.cpp (0x1ac04)

namespace {

constexpr u32 kMovieDoneEvent = 0x1f5;

ScriptEntityLists& req() { return g_script_entity_lists; }

engine::Actor* player_actor() {
    return ptr<engine::Actor>(*ptr<be<u32>>(u32(g_player_obj) + 4));
}

}  // namespace

// @gow1 0001896c  every request but the movie's is dropped
void script_requests_clear() {
    g_script_variables.script_call_request = 0;
    req().req_reset = 0;
    req().req_new_game = 0;
    req().req_flow_e = 0;
    req().movie_request = 0;
    req().movie_stage = 0;
    req().req_checkpoint = 0;
    req().req_checkpoint_at = 0;
    req().req_flow_f = 0;
}

// @gow1 0001895c
void script_call_request() { g_script_variables.script_call_request = 1; }

// @gow1 00018c0c  the movie request is dropped (a playing movie is stopped)
void script_movie_cancel() {
    if (!media::movie_idle()) media::movie_stop();
    g_script_variables.movie_name[0] = 0;
    req().movie_stage = 0;
    g_script_variables.movie_waiting = 0;
    g_script_variables.movie_kind = 0;
    req().movie_flags = 0;
    req().movie_request = 0;
}

// @gow1 00018b1c  1: the movie was played before (the "Bonus" movies always count as played); add != 0
// notes it when it was not
s32 script_movie_seen(const char* name, s32 add) {
    if (sdk::strnicmp(name, "Bonus", 5) == 0) return 1;
    const u32 h = engine::name_hash(name, 0);
    ScriptVariables& v = g_script_variables;
    const u16 count = v.movies_seen_count;
    be<u32>* seen = v.movies_seen;
    for (u32 i = 0; i < count; ++i)
        if (u32(seen[i]) == h) return 1;
    if (add == 0) return 0;
    v.movies_seen_count = u16(count + 1);
    seen[count] = h;
    return 0;
}

// @gow1 000292b0  the scripts' requests, in the playing states (3..5, 0xb)
void script_requests_run() {
    const s32 state = g_0053b080;
    if (!(state == 0xb || u32(state - 3) <= 2)) return;
    if (u32(g_006d03ec) != 0) return;
    ScriptEntityLists& r = req();
    ScriptVariables& v = g_script_variables;
    if (u32(r.req_reset) != 0) {
        if (s32(*reinterpret_cast<be<s32>*>(g_005615d0)) <= 0) return;
        visited_levels_reset();
        handler_list_reset();
        script_requests_clear();
        script_movie_cancel();
        return;
    }
    if (u32(r.req_flow_e) != 0) {
        game_flow_to_death();
        script_requests_clear();
    }
    if (u32(r.movie_request) != 0) {
        const u32 stage = r.movie_stage;
        if (stage == 1) {
            if (media::movie_reading()) r.movie_stage = stage + 1;
        } else if (stage == 2) {
            if (v.movie_waiting != 0) {
                // a movie seen before (or any, with _e0) may be skipped
                const bool skippable = u32(r._e0) != 0 || script_movie_seen(v.movie_name, 1) != 0;
                media::movie_set_skippable(skippable ? 1 : 0);
                media::movie_play(0);
                if (u32(g_player_obj) != 0) {
                    std::strncpy(g_00539600, v.movie_name, 9);
                    g_00539600[9] = 0;
                    script_event_post(kMovieDoneEvent, addr_of(g_00539600), 0, 0, player_actor()->instance.get());
                }
                v.movie_name[0] = 0;
                r.movie_stage = 0;
                r.movie_end_stamp = u32(r.now);
                v.movie_waiting = 0;
                v.movie_kind = 0;
                r.movie_flags = 0;
                r.movie_request = 0;
            }
        } else if (stage == 0) {
            media::movie_start(v.movie_name, ptr<mem::Heap>(u32(r.movie_flags)), u32(s32(g_00474570[v.movie_kind])), u32(g_00539c64) == 1 ? 1 : 0);
            r.movie_stage = u32(r.movie_stage) + 1;
        }
    }
    if (u32(r.req_checkpoint) != 0) {
        // only once the player stands (no motion states 2, 4, 8, 0x400) and its +0x164 reached 1
        engine::Actor* a = player_actor();
        const u32 st = a->state;
        const u32 moving = st & 0x400;
        if ((st & 2) == 0 && (st & 4) == 0 && (st & 8) == 0 && moving == 0 && !(f32(a->_164) < 1.0f)) {
            std::memcpy(a->basis, &a->instance->local, sizeof(a->basis));
            checkpoint_save();
            r.req_checkpoint = moving;   // 0
        }
    }
    if (u32(r.req_new_game) != 0) {
        game_flow_start();
        script_requests_clear();
    }
    if (s32 id = r.req_checkpoint_at; id != 0) {
        checkpoint_reach(id);
        script_requests_clear();
    }
    if (s32 arg = r.req_flow_f; arg != 0) {
        game_flow_save(u32(arg));
        r.req_flow_f = 0;
    }
    if (u32(v.script_call_request) != 0) gowc::game::level_swap_request_run();
}

// @gow1 0002971c  the level system's hook (LevelSystem::on_level), told when a level slot changes:
//   0 the slot ended (activated again, the level start flag cleared),
//   1 the slot started: the level start flag set (and a waiting script call run),
//   2 the pair of levels (0x561e2c / 0x561e36) came in: the queued pair loads posted, then the loaded slots
//     activated by the pair's flags (0x561e40, swapped when neither slot holds the first name),
//   3 the level start flag cleared and a waiting movie requested
void script_level_changed(s32 slot, s32 arg) {
    ScriptEntityLists& r = req();
    if (arg == 1) {
        r._d8 = u32(arg);
        if (u32(r._dc) != 0) gowc::game::level_swap_request_run();
        return;
    }
    if (arg == 0) {
        r._d8 = 0;
        level_slot_activate(slot);
        return;
    }
    if (arg == 3) {
        r._d8 = 0;
        if (u32(r.movie_flags) != 0) r.movie_request = 1;
        return;
    }
    if (arg != 2) return;
    const char* names[2] = {g_level_pair_names[0], g_level_pair_names[1]};
    for (;;) {
        g_0053960c = s32(g_0053960c) - 1;
        if (s32(g_0053960c) <= 0) break;
        if (level_load_pair(names[0], names[1], 2) == 0) return;
    }
    bool held = false;   // a loading level slot holds one of the names
    LevelSystem& g = g_level_system;
    for (u32 i = 0; i < 2 && !held; ++i) {
        const LevelSlot* l = g.levels[i].get();
        if (l && (u32(l->flags) & kSlotLoading) && sdk::stricmp(names[i], l->name) == 0) held = true;
    }
    u8 on[2];
    on[held ? 0 : 1] = g_level_pair_on[0];
    on[held ? 1 : 0] = g_level_pair_on[1];
    if (s32 p = g_pandora_00505028; p >= 0) {
        if (!held) g_pandora_00505028 = 1 - p;
        r._d8 = 1;
    }
    if ((u32(g.levels[0]->flags) & kSlotLoaded) && on[0] != 0) level_slot_activate(0);
    if ((u32(g.levels[1]->flags) & kSlotLoaded) && on[1] != 0) level_slot_activate(1);
    r.restart = 1;
}

}  // namespace gowc::game
