// SuperMedo God of War Collection PC - decompiled GOW1: the Internal3 variable table's functions (its vtable
// 0x4d0fb0 slot 0x0c, 0x29974): the level scripts' calls into the game. A 59-way switch over the function's
// index; the arguments are popped from the script value stack (the last argument on top), the result goes to
// `out` (0 unless the function gives one). Level changes, checkpoints, camera volumes, the countdown timers,
// the music and the SMPD sound plugin are reached from here.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gow1//engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/game_object.h"
#include "gow1/game/hero_camera.h"
#include "gow1/game/level_system.h"
#include "gow1/game/player.h"
#include "gow1/game/script_handlers.h"
#include "gow1/scream/plugin.h"
#include "sdk/libc.h"

// not decompiled yet
namespace gowc::game { void prompt_queue_choice(gowc::s32 n); }   // 0xa2820 (B)
extern "C" {
extern gowc::be<gowc::u32> g_player_obj;    // the player object (+4 its actor; player.cpp)
extern gowc::u8 g_0053aaa4[0x294];          // the player's state (+0x4c the play time, +0x64)
extern gowc::u8 g_00505050[0x10];           // the difficulty (globgame_vars.cpp; s16 at +0)
extern gowc::be<gowc::u32> g_0053b1bc;      // the master's options word (0xa8590)
extern gowc::bep<void> g_0053a6b4;          // the object handle table (level_loader.cpp)
}

namespace gowc::game {
void game_zone_name_show(Game* g, s32 zone);   // game_object_b.cpp 0x2dc54
s32 player_health_level_up(PlayerCtl* p);      // player_stats_b.cpp 0x74b64
void prompt_queue_show(s32 id, f32 time, u32 flag, u32 arg);   // 0xa286c game_start.cpp

struct MusicPlayer;
void level_wait_for(const char* level);   // 0x36f30 level_queue.cpp
MusicPlayer* music_player();
void music_play_playlist(f32 fade, MusicPlayer* mp, s32 n);                                    // 0xba024 behaviours_b2.cpp
void music_play_track(f32 fade_in, f32 fade_out, MusicPlayer* mp, const char* track, s32 mode);   // 0xba338
void music_switch(f32 fade, f32 wait, f32 switch_fade, MusicPlayer* mp, const char* track, s32 n); // 0xba4ec
void music_mode_set(MusicPlayer* p, u32 mode);                     // 0xb8404 behaviours.cpp
void music_fades_set(MusicPlayer* p, s32 mask, s32 level, f32 time);   // 0xb88f4 behaviours.cpp                                       // behaviours.cpp (0x56085c)
void music_play(f32 fade, MusicPlayer* p, const char* track, u32 cross);   // 0xba1dc
void music_player_set_mix(f32 fade, MusicPlayer* p, u32 mix);     // 0xb86b4
void music_player_stop(MusicPlayer* p, f32 fade);                 // 0xb9464
void script_movie_cancel();                                       // script_requests.cpp 0x18c0c
void script_call_request();                                       // script_requests.cpp 0x1895c
const char* handler_level_name(LevelScriptObj* o);                // script_start.cpp 0x1f7ec
LevelScriptObj* handler_find(const char* name, const char* level);   // script_start.cpp 0x1f984
void handler_camera_select(LevelScriptObj* o, const char* volume);   // script_start.cpp 0x2163c
void player_place_at(LevelScriptObj* o, const char* volume);      // script_start.cpp 0x282a8
void save_apply_options(u32 options);                             // effects_misc.cpp 0xa8590
const char* hero_cam_volume_name();                               // hero_camera.cpp 0x51984
const char* hero_cam_last_volume_name();                          // hero_camera.cpp 0x51970
void trophy_checkpoint(const char* handler, const char* level);   // trophy_watch.cpp 0xfe830
void trophy_camera(const char* volume);                           // trophy_watch.cpp 0xfe52c
void trophy_game_end(s32 how, s32 difficulty, s32 play_time);     // trophy_watch.cpp 0xfe430
void trophy_hook_place(void* player, const char* name);           // trophy_watch.cpp 0xfe350
void trophy_hook_flash(s32 mat, f32 v);                           // trophy_watch.cpp 0xfe358
void trophy_hook_a2820(s32 n);                                    // trophy_watch.cpp 0xfe35c
void trophy_hook_flash3(s32 mat, f32 v, s32 mode);                // trophy_watch.cpp 0xfe360
void music_hook_b8294(MusicPlayer* p, u32 a);                     // behaviours.cpp 0xb8294
extern be<s32> g_pandora_00505028;                                // behaviours.cpp

char g_cam_volume_now[0x18];    // @gow1 00539610 a copy of the hero camera's volume name (function 13)
char g_cam_volume_last[0x20];   // @gow1 00539628 ... of its last volume name (function 14)

namespace {

constexpr u32 kSmpd = 0x534d5044;   // 'SMPD', the sound plugin

// the arguments on the value stack, popped from the top
struct Args {
    engine::ScriptStack* s;
    u32 pop() { return u32(s->v[--s->n]); }
    s32 pops() { return s32(pop()); }
    f32 popf() {
        const u32 v = pop();
        f32 f;
        std::memcpy(&f, &v, 4);
        return f;
    }
    const char* popstr() { return ptr<const char>(pop()); }
};

u8* player_actor() { return ptr<u8>(u32(*ptr<be<u32>>(u32(g_player_obj) + 4))); }

// the player is there and alive (its actor's +0x164 at least 1)
bool player_alive() {
    if (u32(g_player_obj) == 0) return false;
    u8* a = player_actor();
    if (!a) return false;
    return !(f32(*reinterpret_cast<be<f32>*>(a + 0x164)) < 1.0f);
}

LevelScriptObj* running() { return reinterpret_cast<LevelScriptObj*>(g_script_variables.eval_obj.get()); }
Game* game() { return g_game_statics.game.get(); }
be<u32>& player_word(u32 off) { return *reinterpret_cast<be<u32>*>(g_0053aaa4 + off); }
s16 difficulty() { return s16(u16(*reinterpret_cast<be<u16>*>(g_00505050))); }

// what a level change leaves behind
void level_change_done() {
    ScriptEntityLists& l = g_script_entity_lists;
    l._dc = 0;
    l._d8 = 0;
    g_pandora_00505028 = -1;
}

// the countdown flags are 1-based by timer (the byte before countdown_flags[0] is countdown_total[3]'s last)
u8& countdown_flag(s32 timer) { return reinterpret_cast<u8*>(&g_script_variables)[0x27 + timer]; }

}  // namespace

// @gow1 0002174c  a flash prompt (Internal3 calls 10 / 31): prompt n is queued with the material
// "MAT_FLASHMAT<n>" (looked up while the running object's level is entered; 0 when not found) and a kind:
// 2 a magic level up and 1 a health level up (each given to the hero first; a level already at the top
// queues kind 0), 3 as is, anything else 0
void flash_prompt_show(s32 n, f32 time, s32 kind) {
    char name[32];
    std::sprintf(name, "MAT_FLASHMAT%d", n);
    engine::ObjClass* level = g_visited_records[s16(running()->record)].level.get();
    engine::ObjHdr* lh = reinterpret_cast<engine::ObjHdr*>(reinterpret_cast<u8*>(level) + 4);
    engine::ObjClass* lcls = g_006cffd0[engine::obj_class(u32(lh->id))].get();   // the id's low half (level +6)
    lcls->vt->slot_40(lcls, lh);
    u32 mat = 0;
    if (u8* d = static_cast<u8*>(engine::find_named(name)))
        mat = u32(*ptr<be<u32>>(u32(*reinterpret_cast<be<u32>*>(d + 0x64)) + 0x38));
    engine::ObjClass* c27 = g_006cffd0[27].get();
    c27->vt->slot_44(c27);
    PlayerCtl* player = ptr<PlayerCtl>(u32(g_player_obj));
    u32 shown = 0;
    if (kind == 2) shown = player_magic_level_up(player) ? 2u : 0u;
    else if (kind == 3) shown = 3;
    else if (kind == 1) shown = player_health_level_up(player) != 0 ? 1u : 0u;
    prompt_queue_show(n, time, mat, shown);
}

// @gow1 00029974
void internal3_call(engine::ScriptVarTable*, u16 index, be<u32>* out, be<u32>* stack) {
    Args a{reinterpret_cast<engine::ScriptStack*>(stack)};
    ScriptVariables& v = g_script_variables;
    ScriptEntityLists& l = g_script_entity_lists;
    *out = 0;
    {   // port debug aid (GOWC_LVLLOG=1): the level functions 2..7 a script calls
        static const bool lvllog = std::getenv("GOWC_LVLLOG") != nullptr;
        if (lvllog && ((index >= 2 && index <= 7) || (index >= 20 && index <= 25))) {
            LevelScriptObj* o = running();
            std::fprintf(stderr, "lvlfn %u by %s\n", u32(index), o && o->name ? o->name.get() : "-");
        }
    }
    switch (index) {
    case 0: {   // a checkpoint here (once per object every 5 s of script time)
        if (!player_alive()) return;
        const f32 now = f32(l.time);
        LevelScriptObj* o = running();
        if (now - f32(l.restart_time) < 1.0f) return;
        if (u32(v._4150) == addr_of(o) && !(f32(v._4154) <= now - 5.0f)) return;
        trophy_checkpoint(o->name.get(), handler_level_name(o));
        v._4154 = now;
        v._4150 = addr_of(o);
        l.req_checkpoint = 1;
        return;
    }
    case 1:   // the play time (0 without a player)
        *out = u32(g_player_obj) != 0 ? u32(player_word(0x4c)) : 0u;
        return;
    case 2: {   // go to whichever of two levels is not this one
        const char* lv_a = a.popstr();
        const char* lv_b = a.popstr();
        if (!player_alive()) return;
        const char* here = handler_level_name(running());
        const bool a_here = sdk::stricmp(lv_a, here) == 0;
        const bool b_here = sdk::stricmp(lv_b, here) == 0;
        if (a_here == b_here) return;   // both or neither
        script_movie_cancel();
        level_load_pair(a_here ? lv_b : lv_a, here, 0);
        level_change_done();
        return;
    }
    case 3: {   // go to a level
        const char* lv = a.popstr();
        if (!player_alive()) return;
        const char* here = handler_level_name(running());
        if (std::getenv("GOWC_LVLLOG")) std::fprintf(stderr, "lvlfn %u level %s here %s%c", u32(index), lv, here, 10);   // port debug aid
        if (sdk::stricmp(lv, here) == 0) return;
        script_movie_cancel();
        level_load_pair(lv, here, 0);
        level_change_done();
        return;
    }
    case 4: {   // load a level next to this one (kept until function 5 says go)
        const char* lv = a.popstr();
        if (!player_alive()) return;
        const char* here = handler_level_name(running());
        if (std::getenv("GOWC_LVLLOG")) std::fprintf(stderr, "lvlfn %u level %s here %s%c", u32(index), lv, here, 10);   // port debug aid
        if (sdk::stricmp(lv, here) == 0) return;
        script_movie_cancel();
        const s32 slot = level_slot_find(here);
        l._dc = 0;
        l._d8 = 0;
        g_pandora_00505028 = 1 - slot;
        if (level_load_pair(lv, here, 1) == 0) return;
        const s32 s2 = level_slot_find(lv);
        if (u32(g_level_system.levels[s2]->flags) & kSlotActive) l._d8 = 1;
        return;
    }
    case 5:   // the level loaded by function 4 may be entered
        if (!player_alive()) return;
        l._dc = 1;
        if (u32(l._d8) != 0) script_call_request();
        return;
    case 6: {
        const char* lv = a.popstr();
        if (std::getenv("GOWC_LVLLOG")) std::fprintf(stderr, "lvlfn 6 level %s%c", lv, 10);   // port debug aid
        if (!player_alive()) return;
        level_wait_for(lv);
        return;
    }
    case 7: {   // the player put at a named handler (a start point) of a visited level
        const char* name = a.popstr();
        if (!player_alive()) return;
        void* player = ptr<void>(u32(g_player_obj));
        LevelScriptObj* o = handler_find(name, nullptr);
        if (!o) return;
        VisitedRecord& r = g_visited_records[s16(o->record)];
        if ((u16(*reinterpret_cast<be<u16>*>(reinterpret_cast<u8*>(r.level.get()) + 8)) & 4) == 0) return;
        trophy_hook_place(player, name);
        ScriptParam& p = reinterpret_cast<ScriptParam*>(o + 1)[1];   // 0xb0 its camera volume (a string)
        if (s32(p.code) != -1) {
            v.eval_obj = reinterpret_cast<ScriptObj*>(o);
            p.value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p.code)), engine::kScriptString);
        }
        player_place_at(o, ptr<const char>(u32(p.value)));
        return;
    }
    case 8: {   // a camera volume
        const char* vol = a.popstr();
        trophy_camera(vol);
        handler_camera_select(running(), vol);
        return;
    }
    case 9:   // the camera volumes looked up at the hero (1) or not
        hero_cam_set_volumes(a.pop() == 1 ? 1u : 0u);
        return;
    case 10: {
        const f32 f = a.popf();
        const s32 mat = a.pops();
        trophy_hook_flash(mat, f);
        flash_prompt_show(mat, f, 0);
        return;
    }
    case 11: {
        const s32 n = a.pops();
        trophy_hook_a2820(n);
        gowc::game::prompt_queue_choice(n);
        return;
    }
    case 12:   // control lock 0
        controls_lock_set(0, a.pops());
        return;
    case 13: {   // the hero camera's volume name (a copy)
        const char* s = hero_cam_volume_name();
        if (s) std::strcpy(g_cam_volume_now, s);
        else g_cam_volume_now[0] = 0;
        *out = addr_of(g_cam_volume_now);
        return;
    }
    case 14: {   // its last volume name (a copy)
        const char* s = hero_cam_last_volume_name();
        if (s) std::strcpy(g_cam_volume_last, s);
        else g_cam_volume_last[0] = 0;
        *out = addr_of(g_cam_volume_last);
        return;
    }
    case 15:   // the checkpoint id to save with
        l.req_checkpoint_at = a.pops();
        return;
    case 16: {   // the zone name shown
        const s32 zone = a.pops();
        game_zone_name_show(game(), zone);
        Game* g = game();
        g->vars[148] = 1;   // 0x264
        game_prompts_redraw(g);
        return;
    }
    case 17: {   // a float (+0x170) of the current entity's first kind-0 linked object, else of the player
        const f32 f = a.popf();
        u8* target = nullptr;
        bool to_player = true;
        if (ScriptEntity* e = l.current.get()) {
            const u32 head = u32(*ptr<be<u32>>(addr_of(e->instance.get()) + 0xf4));
            u32 h = 0;
            if (head != 0) {
                for (u32 n = u32(*ptr<be<u32>>(head)); n != head; n = u32(*ptr<be<u32>>(n))) {
                    const u32 hv = u32(*ptr<be<u32>>(n + 8));
                    if ((hv & 0xe0000000) == 0) {
                        h = hv;
                        break;
                    }
                }
            }
            if ((h & 0xe0000000) == 0) {
                const auto* entry = ptr<be<u32>>(addr_of(g_0053a6b4.get()) + 8 + (h & 0x1ff) * 12);
                if (u32(entry[0]) == h && u32(entry[2]) != 0) {
                    target = ptr<u8>(u32(entry[2]));
                    to_player = false;
                }
            }
        }
        if (to_player) target = player_actor();
        *reinterpret_cast<be<f32>*>(target + 0x170) = f;
        return;
    }
    case 18:
        *reinterpret_cast<be<f32>*>(g_0053aaa4 + 0x64) = a.popf();
        return;
    case 19:   // game flow state 0xe
        l.req_flow_e = 1;
        return;
    case 20: {   // a countdown started (the first free of four); its number (1..4)
        const f32 secs = a.popf();
        u32 i = 0;
        for (; i < 4; ++i)
            if (v.countdown_flags[i] == 0) break;
        // (all four running: the PS3 writes past them, i == 4)
        reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(&v) + 8)[i] = secs;
        reinterpret_cast<u8*>(&v)[0x28 + i] = 1;
        reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(&v) + 0x18)[i] = secs;
        *out = i + 1;
        return;
    }
    case 21: {   // a countdown paused
        u8& fl = countdown_flag(a.pops());
        if (fl) fl = u8(fl | 2);
        return;
    }
    case 22: {   // a countdown stopped
        u8& fl = countdown_flag(a.pops());
        if (fl) fl = u8(fl & ~3);
        return;
    }
    case 23: {   // a countdown dropped
        u8& fl = countdown_flag(a.pops());
        if (fl) fl = 0;
        return;
    }
    case 24: {   // the seconds left of a countdown
        const s32 t = a.pops();
        *out = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(&v) + 8 + u32(4 * t - 4)));
        return;
    }
    case 25: {   // the countdown shown on the HUD: bit 2 (PS3: cleared on the bytes 0x27..0x2a, off by one)
        const s32 t = a.pops();
        u8* b = reinterpret_cast<u8*>(&v);
        // s77: only the shown bit 4 is cleared (0x2a3b4: rlwinm 29,1,31 + rotlwi 3); ~7 also dropped the on bit,
        // so a countdown shown on the HUD (God Challenges, timed doors) stopped at once
        for (u32 off = 0x27; off <= 0x2a; ++off) b[off] = u8(b[off] & ~4u);
        if (t == 0) return;
        u8& fl = countdown_flag(t);
        if (fl) fl = u8(fl | 4);
        return;
    }
    case 26:
        music_hook_b8294(music_player(), a.pop());
        return;
    case 27: {   // a music track, crossfaded
        const f32 fade = a.popf();
        const char* track = a.popstr();
        music_play(fade, music_player(), track, 1);
        return;
    }
    case 56: {   // a music track, not crossfaded
        const f32 fade = a.popf();
        const char* track = a.popstr();
        music_play(fade, music_player(), track, 0);
        return;
    }
    case 28:   // the music off
        music_player_stop(music_player(), a.popf());
        return;
    case 29: {
        const f32 f = a.popf();
        const s32 y = a.pops();
        const s32 x = a.pops();
        music_fades_set(music_player(), x, y, f);
        return;
    }
    case 30:
        music_mode_set(music_player(), u32(a.pops()));
        return;
    case 31: {
        const s32 mode = a.pops();
        const f32 f = a.popf();
        const s32 mat = a.pops();
        trophy_hook_flash3(mat, f, mode);
        flash_prompt_show(mat, f, mode);
        return;
    }
    case 32: {   // the other level slot unloaded (the one this object's level is not in)
        if (!player_alive()) return;
        engine::ObjClass* c1 = g_006cffd0[1].get();
        auto* lvl = static_cast<u8*>(c1->vt->slot_50(c1, running()->instance.get()));
        const u32 mine = u32(*reinterpret_cast<be<u32>*>(lvl + 0x88));
        s32 slot = 0;
        if (addr_of(g_level_system.levels[0]->level.get()) != mine) {
            slot = addr_of(g_level_system.levels[1]->level.get()) == mine ? 1 : 2;
        }
        level_slot_post_activate(1 - slot, 0);
        level_change_done();
        return;
    }
    case 46:   // an argument dropped
        a.pop();
        return;
    case 47: {   // the game's end: trophies, the bonus options by how it ended and the difficulty
        const s32 how = a.pops();
        if (u32(g_player_obj) != 0) {
            const f32 t = f32(*reinterpret_cast<be<f32>*>(g_0053aaa4 + 0x4c));
            trophy_game_end(how, difficulty(), s32(t));
        }
        u32 bits, flow;
        if (how == 1) {
            bits = 8;
            flow = 4;
        } else if (how == 2) {
            bits = 0x10;
            flow = 5;
        } else {
            const s16 d = difficulty();
            if (d == 2) {
                bits = 2;
                flow = 2;
            } else if (d > 2) {
                if (d == 3) {
                    bits = 4;
                    flow = 3;
                } else {
                    bits = 0;
                    flow = 0;
                }
            } else if (d < 0) {
                bits = 0;
                flow = 0;
            } else {
                bits = 1;
                flow = 2;
            }
        }
        save_apply_options(bits | u32(g_0053b1bc));
        l.req_flow_f = s32(flow);
        return;
    }
    case 49: {   // a music mix
        const f32 fade = a.popf();
        const s32 mix = a.pops();
        music_player_set_mix(fade, music_player(), u32(mix));
        return;
    }
    case 51: {
        const f32 f = a.popf();
        const s32 x = a.pops();
        music_play_playlist(f, music_player(), x);
        return;
    }
    case 52: {
        const f32 f3 = a.popf();
        const f32 f1 = a.popf();
        const s32 b = a.pops();
        const u32 x = a.pop();
        music_switch(f1, -1.0f, f3, music_player(), ptr<const char>(u32(x)), b);
        return;
    }
    case 53: {
        const f32 f2 = a.popf();
        const f32 f1 = a.popf();
        const s32 b = a.pops();
        const u32 x = a.pop();
        music_play_track(f1, f2, music_player(), ptr<const char>(u32(x)), b);
        return;
    }
    case 54: {   // the SMPD plugin's function 0x1b: a name (0x18) and a value
        const u32 value = a.pop();
        const char* name = a.popstr();
        struct {
            char name[0x18];
            be<u32> value;
            be<u32> _1c;
            be<u32> _20;
        } msg;
        std::memset(&msg, 0xed, sizeof msg);
        std::strncpy(msg.name, name, 0x18);
        msg.value = value;
        msg._20 = 0;
        msg._1c = 0;
        snd::plugin_call(kSmpd, 0x1b, 0x24, addr_of(&msg));
        return;
    }
    case 55: {
        const f32 f2 = a.popf();
        const f32 f3 = a.popf();
        const f32 f1 = a.popf();
        const s32 b = a.pops();
        const u32 x = a.pop();
        music_switch(f1, f2, f3, music_player(), ptr<const char>(u32(x)), b);
        return;
    }
    case 58:
        game()->vars[105] = a.pop();   // 0x1b8
        return;
    default:   // 33..45, 48, 50, 57 and above 58: nothing
        return;
    }
}

}  // namespace gowc::game
