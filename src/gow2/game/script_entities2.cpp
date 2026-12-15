// SuperMedo God of War Collection PC - decompiled GOW2: the script entity system's set-up (GOW1
// src/gow1/game/ai_scripts.cpp script_entities_init 0x2ac04 / script_counters_reset 0x15a60). GOW2 keeps the entity
// lists' fields as separate globals around 0x575200 and makes 19 pools (GOW1 16).
#include "gow1/engine/name_hash.h"
#include "engine/platform/movie.h"
#include <cstdlib>
#include <cstring>
#include <cstdio>

#include "gowc/arena.h"
#include "gow1/platform/media.h"
#include "sdk/libc.h"
#include "gow1/mem/heap.h"
#include "gow2/game/c4_handle2.h"
#include "gow2/game/level_system2.h"
#include "gow2/harness/harness_gow2.h"
#include "platform/harness/harness.h"

namespace gowc::harness {
// PC harness (no PS3 counterpart): runtime variable form of GOWC_MOVIE_SKIP
Var g_var_movie_skip("movie_skip", "GOWC_MOVIE_SKIP", "allow skipping any movie");
}  // namespace gowc::harness

namespace {
const bool g_var_movie_skip_env = [] {
    // PC harness (no PS3 counterpart): match old GOWC_MOVIE_SKIP predicate (first char == '1').
    if (const char* s = std::getenv("GOWC_MOVIE_SKIP"); s && *s)
        gowc::harness::g_var_movie_skip.set(s[0] == '1' ? 1 : 0);
    return true;
}();
}  // namespace

extern "C" {
// GOW2 globals (not named yet)
extern gowc::u8 g_00570588[0x364];          // the script variables block (0x570588)
extern gowc::u8 g_005706cc[];                // script variables: +0x8 four countdowns, +0x18 their totals,
                                              // +0x28 their flags, +0x2c..+0x2e the movie bytes (waiting, kind, name[0])
extern gowc::be<gowc::u32> g_00575200[15];    // the entity pools (GOW1 g_script_entity_lists.pools; [2] the entities)
extern gowc::be<gowc::u32> g_00575248, g_00575254, g_005752b4, g_005752b8;   // four more pools
extern gowc::be<gowc::u32> g_005751a8, g_005751ac, g_005751bc, g_005752c4, g_00575314;   // movie state words
extern gowc::u8 g_005761f8[0x638];            // the level system (through the 0x576758 block, see level_system.cpp): +0x554 its level-changed callback
// not decompiled yet (GOW2)

extern gowc::be<gowc::u32> g_008223e4;   // nonzero: no script requests (render_server.cpp)
extern gowc::be<gowc::u32> g_00575198;   // reset the script entities (GOW1 req_reset)
extern gowc::be<gowc::s32> g_00577de8;   // the game state (GOW1 0x53b080)
// the level-changed callback's (script_level_changed2) GOW2 words (GOW1 ScriptEntityLists _d8 / _dc / restart, ...)
extern gowc::be<gowc::u32> g_005752c0;   // the level start flag (GOW1 _d8)
extern gowc::be<gowc::u32> g_00575190;   // a waiting script call (GOW1 _dc)
extern gowc::be<gowc::u32> g_005752e4;   // the script time restarts (GOW1 restart)
extern gowc::be<gowc::s32> g_005753dc;   // the pair load's countdown (GOW1 0x53960c)
extern char g_0058cbb4[0x2c];            // the pair of level names (+0, +0x14), then +0x2c.. (GOW1 0x561e2c / 0x561e36)
extern gowc::u8 g_0058cbe0[2];           // the pair's activate flags (GOW1 0x561e40)
// the requests (script_requests_run2); GOW2 keeps them as separate words (GOW1 ScriptEntityLists +0x00..)
extern gowc::be<gowc::u32> g_00575194;   // the queued script call (GOW1 ScriptVariables script_call_request)
extern gowc::be<gowc::u32> g_0057519c;   // the front end asked for (GOW1 req_new_game)
extern gowc::be<gowc::u32> g_005751a0;   // GOW1 req_flow_e
extern gowc::be<gowc::s32> g_005751a4;   // a flow request with an argument (GOW2 only)
extern gowc::be<gowc::u32> g_005751b0;   // a checkpoint save (GOW1 req_checkpoint)
extern gowc::be<gowc::s32> g_005751b4;   // a checkpoint reached (GOW1 req_checkpoint_at)
extern gowc::be<gowc::s32> g_005751b8;   // GOW1 req_flow_f
extern gowc::be<gowc::f32> g_00575268;   // the checkpoint save's argument
extern gowc::be<gowc::u32> g_005752d4;   // nonzero: no checkpoint saves
extern gowc::be<gowc::u32> g_005708e4, g_005708e8;   // the movie's end stamp; now
extern char g_005753c8[0x14];            // the last movie's name (the event's argument)
extern gowc::be<gowc::u32> g_00577968;   // the player object (+4 its actor)
extern gowc::be<gowc::u32> g_0057623c;   // nonzero: IntroHUD is not started as a movie
extern gowc::be<gowc::u32> g_0057664c;   // an object whose +0x24 bits 2 / 8 give the movie's fifth argument
extern gowc::be<gowc::u32> g_00576860;   // WideScreen (1: on)
extern gowc::be<gowc::u32> g_0057678c;   // nonzero: every movie may be skipped
extern const gowc::be<gowc::s32> g_004b9930[];   // the movie kinds' start flags (GOW1 0x474570)
extern gowc::u8 g_00543398[0xa4];        // +0xa0 the value copied to 0x54ed08 before a checkpoint save
extern gowc::be<gowc::u32> g_0054ed08;
}

namespace gowc::game {
void game_flow_death_start2(s32 kind);   // 0xb71d4 (game_flow2.cpp)
void game_flow_save_ask2(s32 kind);      // 0xb6fd4 (GOW1 game_flow_save's place; game_flow2.cpp)
}  // namespace gowc::game
namespace gowc::engine {
struct C4Obj;
using C4Fn = void(C4Obj*);
void script_type_register_run(const char* name, C4Fn* run);   // 0x2504f0 (src/gow2/engine/script_types.cpp)
}

namespace gowc::game {

void script_time_set2(f32 t);   // 0x17980 (script_frame2.cpp)
void level_swap_request_run2();   // 0x2c224 (level_warp2.cpp; GOW1 level_swap_request_run 0x290fc)
void script_requests_clear2();   // 0x17c44 (save_snapshot2.cpp)
s32 checkpoint_save2();   // 0xcb2f4 (save_stream2.cpp)
void checkpoint_reach2(s32 id);   // 0xcb508 (save_stream2.cpp)

void scr_entities_run2(u8* o);   // 0x215d0 (scr_entities2.cpp)
void script_movie_cancel2();     // 0x18030 (script_entity_call2.cpp)
void game_flow_to_death2();      // 0xb7b20 (game_flow2.cpp)

void script_entities_frame2();   // 0x21f2c (script_frame2.cpp)

namespace {
be<u32>& word(u8* b, u32 off) { return *reinterpret_cast<be<u32>*>(b + off); }
u32 make_pool(u32 size, u32 count, u32 grow) { return addr_of(mem::pool_create(mem::heap_current(), size, count, grow, 8)); }
}  // namespace

// @gow2 00017e08  (GOW1 script_movie_seen 0x18b1c, the same code) 1: the movie was played before (the "Bonus" movies
// always count as played); add != 0 notes it when it was not. GOW2 keeps the seen list in the script variables block
// (0x570588): the count at +0x186, the name hashes from +0x188 (GOW1 ScriptVariables +0x38 / +0x3c).
s32 script_movie_seen2(const char* name, s32 add) {
    if (sdk::strnicmp(name, "Bonus", 5) == 0) return 1;
    const u32 h = engine::name_hash(name, 0);
    auto& count_word = *reinterpret_cast<be<u16>*>(g_00570588 + 0x186);
    auto* seen = reinterpret_cast<be<u32>*>(g_00570588 + 0x188);
    const u16 count = count_word;
    for (u32 i = 0; i < count; ++i)
        if (u32(seen[i]) == h) return 1;
    if (add == 0) return 0;
    count_word = u16(count + 1);
    seen[count] = h;
    return 0;
}

// @gow2 00014e58  GOW1 script_counters_reset 0x15a60 (data pair): the four countdowns, their totals and flags
void script_counters_reset2() {
    u8* v = g_005706cc;
    for (int i = 0; i < 4; ++i) {
        word(v, 0x8 + 4 * i) = 0;
        word(v, 0x18 + 4 * i) = 0;
        v[0x28 + i] = 0;
    }
}

void script_level_changed2(s32 slot, s32 arg);   // 0x2c7dc (below)
void visited_levels_reset2();   // 0xf4410 (records_save2.cpp)

// @gow2 0002db38  GOW1 script_entities_init 0x2ac04: the handle (flags 0x1000), the entity pools, SCR_Entities
void script_entities_init2() {
    c4_handle_spawn2(0x1000, reinterpret_cast<void*>(script_entities_frame2));   // (its name 0x4c0258 is empty)
    // in the order the PS3 code makes them
    g_00575200[2] = addr_of(mem::pool_create(mem::heap_current(), 0xa8, 0x20, 0x20, 0x10));
    g_00575200[1] = make_pool(0x1c, 0x10, 0x10);
    g_005752b8 = make_pool(0x0c, 0x10, 0x10);
    g_00575248 = make_pool(0x10, 0x20, 0x20);
    g_00575254 = make_pool(0x1c, 0x20, 0x10);
    g_00575200[14] = make_pool(0x20, 0x20, 0x20);
    g_005752b4 = make_pool(0x0c, 0x10, 0x10);
    g_00575200[0] = make_pool(0x40, 0x10, 0x10);
    g_00575200[13] = make_pool(0x40, 0x20, 0x20);
    g_00575200[12] = make_pool(0x40, 0x20, 0x20);
    g_00575200[11] = make_pool(0x28, 0x20, 0x20);
    g_00575200[10] = make_pool(0x18, 0x20, 0x20);
    g_00575200[9] = make_pool(0x18, 0x20, 0x20);
    g_00575200[8] = make_pool(0x10, 0x20, 0x20);
    g_00575200[7] = make_pool(0x10, 0x10, 0x10);
    g_00575200[6] = make_pool(0x24, 0x10, 0x10);
    g_00575200[5] = make_pool(0x20, 0x10, 0x10);
    g_00575200[4] = make_pool(0x1c, 0x10, 0x10);
    g_00575200[3] = make_pool(0x2c, 0x10, 0x10);
    engine::script_type_register_run("SCR_Entities", reinterpret_cast<engine::C4Fn*>(game::scr_entities_run2));
    g_005751ac = 0;          // (GOW1 movie_stage)
    g_005706cc[0x2c] = 0;    // (movie_waiting)
    g_00575314 = 0;
    g_005706cc[0x2d] = 0;    // (movie_kind)
    g_005706cc[0x2e] = 0;    // (movie_name[0])
    g_005751bc = 0;          // (movie_flags)
    g_005752c4 = 0;          // (_e0)
    g_005751a8 = 0;          // (movie_request)
    word(g_005761f8, 0x554) = addr_of(reinterpret_cast<void*>(script_level_changed2));
    script_counters_reset2();
}

void handler_list_reset2();   // 0x19ff8 (script_vars.cpp)

void front_end_start2();   // 0xb8904 (game_flow2.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);   // 0x1fc8c (script_frame2.cpp)

// @gow2 0002c3d8  (GOW1 script_requests_run 0x292b0) the scripts' requests at the frame start: none while 0x8223e4 is
// set; a reset request (GOW2: whatever the state, and without GOW1's level count check) resets the visited levels,
// the handlers and the requests and cancels the movie; outside the playing states (2..7, 0xb; GOW1 3..5, 0xb)
// nothing more. Then, as GOW1: two flow requests, the movie's stages (GOW2: IntroHUD is not started while 0x57623c is
// set, the start takes a fifth argument, and any movie may be skipped with 0x57678c), the checkpoint save (its
// player test reads other bits and +0x170 > 0), the front end (GOW1: the game flow start), a checkpoint reached,
// a flow save and the queued script call.
void script_requests_run2() {
    if (u32(g_008223e4) != 0) return;
    if (u32(g_00575198) != 0) {
        visited_levels_reset2();
        handler_list_reset2();
        script_requests_clear2();
        script_movie_cancel2();
        return;
    }
    const s32 state = g_00577de8;
    if (!(state == 0xb || u32(state - 2) <= 5)) return;
    u8* v = g_005706cc;
    char* name = reinterpret_cast<char*>(v + 0x2e);
    if (u32(g_005751a0) != 0) {
        gowc::game::game_flow_to_death2();
        script_requests_clear2();
    }
    if (const s32 arg = g_005751a4; arg != 0) {
        game_flow_death_start2(arg);
        script_requests_clear2();
    }
    if (u32(g_005751a8) != 0) {
        const u32 stage = g_005751ac;
        if (stage == 1) {
            if (u8(media::movie_reading()) != 0) g_005751ac = u32(g_005751ac) + 1;
        } else if (stage == 2) {
            if (v[0x2c] != 0) {   // waiting
                // (PC test option GOWC_MOVIE_SKIP=1 / harness var movie_skip: every movie may be skipped, as if seen before; off by default)
                const bool skippable = u32(g_005752c4) != 0 || u32(g_0057678c) != 0 || script_movie_seen2(name, 1) != 0 ||
                                       bool(gowc::harness::g_var_movie_skip);
                media::movie_set_skippable(skippable ? 1 : 0);
                media::movie_play(0);
                if (u32 player = g_00577968; player != 0) {
                    std::strncpy(g_005753c8, name, 0x13);
                    g_005753c8[0x13] = 0;
                    const u32 inst = *ptr<be<u32>>(u32(*ptr<be<u32>>(player + 4)) + 4);   // the actor's instance
                    script_event_post2(0x1f5, addr_of(g_005753c8), 0, 0, inst);
                }
                name[0] = 0;
                g_005751ac = 0;
                g_005708e4 = u32(g_005708e8);
                v[0x2c] = 0;
                v[0x2d] = 0;
                g_005751bc = 0;
                g_005751a8 = 0;
            }
        } else if (stage == 0) {
            if (sdk::stricmp(name, "IntroHUD") != 0 || u32(g_0057623c) == 0) {
                s32 e = 0;
                const u32 bits = *ptr<be<u32>>(u32(g_0057664c) + 0x24);
                if (bits & 2) e = ((bits ^ 8) >> 3) & 1;
                media::movie_start2(name, g_005751bc, u32(s32(g_004b9930[v[0x2d]])), u32(g_00576860) == 1 ? 1 : 0, u32(e));
                g_005751ac = u32(g_005751ac) + 1;
            }
        }
    }
    if (u32(g_005751b0) != 0) {
        // only once the player stands (none of its state bits 2, 4, 8, 0x10, 0x400, 0x1000, 0x8000) and +0x170 > 0
        if (u32 player = g_00577968; player != 0 && u32(g_005752d4) == 0) {
            const u32 actor = *ptr<be<u32>>(player + 4);
            const u32 st = *ptr<be<u32>>(actor + 0x168);
            if ((st & (2 | 4 | 8 | 0x1000 | 0x400 | 0x8000 | 0x10)) == 0 &&
                !(f32(*ptr<be<f32>>(actor + 0x170)) <= 0.0f)) {
                g_0054ed08 = u32(*reinterpret_cast<be<u32>*>(g_00543398 + 0xa0));
                checkpoint_save2();
                script_time_set2(g_00575268);
                g_005751b0 = 0;
            }
        }
    }
    if (u32(g_0057519c) != 0) {
        script_requests_clear2();
        front_end_start2();
    }
    if (const s32 id = g_005751b4; id != 0) {
        checkpoint_reach2(id);
        script_requests_clear2();
    }
    if (const s32 arg = g_005751b8; arg != 0) {
        game_flow_save_ask2(arg);
        g_005751b8 = 0;
    }
    if (u32(g_00575194) != 0) level_swap_request_run2();
}

void level_slot_activate2(s32 slot);   // 0x41c48 (level_queue2.cpp)
s32 level_load_pair2(const char* a, const char* b, s32 arg);   // 0x3f684 (level_queue2.cpp)

// @gow2 0002c7dc  (GOW1 script_level_changed 0x2971c, near) the level system's hook, told when a level slot changes:
//   0 the slot ended: the level start flag cleared, the slot activated again;
//   1 the slot started: the flag set, and a waiting script call (0x575190) run (0x2c224);
//   2 the pair of levels (0x58cbb4 / 0x58cbc8) came in: the pair's loads posted until the countdown runs out, then the
//     loaded slots activated by the pair's flags (0x58cbe0, swapped unless a loading slot holds its name);
//   3 the flag cleared, and with a movie waiting (0x5751bc) the movie asked for
void script_level_changed2(s32 slot, s32 arg) {
    if (arg == 1) {
        g_005752c0 = u32(arg);
        if (u32(g_00575190) == 0) return;
        level_swap_request_run2();
        return;
    }
    if (u32(arg) < 1) {
        g_005752c0 = 0;
        level_slot_activate2(slot);
        return;
    }
    if (arg == 3) {
        g_005752c0 = 0;
        if (u32(g_005751bc) != 0) g_005751a8 = 1;
        return;
    }
    if (arg != 2) return;
    const char* names[2] = {g_0058cbb4, g_0058cbb4 + 0x14};
    for (;;) {
        g_005753dc = s32(g_005753dc) - 1;
        if (s32(g_005753dc) <= 0) break;
        if (level_load_pair2(names[0], names[1], 2) == 0) return;
    }
    LevelSystem2& g = level_system2();
    bool held = false;   // a loading level slot holds the name meant for it
    for (u32 i = 0; i < 2 && !held; ++i) {
        const LevelSlot2* l = g.levels[i].get();
        if ((u32(l->flags) & kSlot2Loading) && l != nullptr && sdk::stricmp(names[i], l->name) == 0) held = true;   // @lib gow2 00373190 stricmp
    }
    u8 on[2];
    on[held ? 0 : 1] = g_0058cbe0[0];
    on[held ? 1 : 0] = g_0058cbe0[1];
    be<s32>& pick = *reinterpret_cast<be<s32>*>(g_00543398 + 0x50);   // (GOW1 g_pandora_00505028)
    if (s32 p = pick; p >= 0) {
        if (!held) pick = 1 - p;
        g_005752c0 = 1;
    }
    if ((u32(g.levels[0]->flags) & kSlot2Loaded) && on[0] != 0) level_slot_activate2(0);
    if ((u32(g.levels[1]->flags) & kSlot2Loaded) && on[1] != 0) level_slot_activate2(1);
    g_005752e4 = 1;
}

// @gow2 000f42d4  (GOW1 level_pair_restore 0xdbba8) the saved pair of levels brought in: the names (0x14 bytes each)
// and flags kept, the loads still to post (0x5753dc: 2 with both names, else 1), a requested movie dropped, then the
// first named level (else the second) loaded with argument 2; when nothing had to load, the level hook is told at
// once (arg 2). (The PS3 code also handles names == null after its strcpy; every caller passes a buffer.)
void level_pair_restore2(const char* names, const u8* on) {
    for (u32 i = 0; i < 2; ++i) {
        std::strcpy(g_0058cbb4 + 0x14 * i, names + 0x14 * i);   // @lib gow2 00372ad8 strcpy
        g_0058cbe0[i] = on[i];
    }
    g_005753dc = (names[0] == 0 || names[0x14] == 0) ? 1 : 2;
    script_movie_cancel2();
    const char* first = names[0] != 0 ? names : names + 0x14;
    if (level_load_pair2(first, nullptr, 2) != 0) script_level_changed2(0, 2);
}

}  // namespace gowc::game
