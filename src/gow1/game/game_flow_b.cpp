// SuperMedo God of War Collection PC - decompiled GOW1: more of the game flow's states,
// next to A's game_flow.cpp (the state machine 0xa6948 and its table kStateFrame):
//   state 2  0xa3c98  the save check on the way to the main menu
//   state 5  0xa6744  Load Game: the shell camera slides in, then the load screens
//   state 6  0xa3bc0  the screen fades to black, then the shell goes and the hero's level loads (state 8)
//   state 7  0xa66cc  back from Load Game: the camera slides back, then the main menu (state 3)
//   state 13 0xa38d8  a menu over the game (pause 2) until the game's +0x284 asks to go on
//   state 15 0xa3798  the save point's question (save / don't save)
//   state 17 0xa35dc  the save screens at a save point
//   state 18 0xa34f8  after the save: wait, then back to playing
// and 0xa62f0 (the shell camera slide), 0xa2d70 (the hero's level load, state 8), 0xa2e04 (the death state).
//
// The game flow (0x53b060, A's g_0053b060): +0x08 slide time, +0x20 state, +0x28/+0x2c values for the game's
// +0x1bc/+0x278 (state 13), +0x30 the level load's argument, +0x34 the fade's time, +0x58 the save point's
// wait flag, +0x5c save kind (1: the save point's level must be loaded), +0x60 the save screens' state,
// +0x64 a frame counter, +0xc4 the bonus flag, +0xd0 the shell's "gomai" instance and +0xd4 its matrix
// when the shell came up; 0x53b178 (just past it): the slide moved last frame.
#include <cstring>

#include "gow1/render/video.h"
#include "gow1/engine/object.h"
#include "gow1/game/actor.h"
#include "gow1/game/creature_aura.h"
#include "gow1/game/game_object.h"
#include "gow1/game/level_system.h"
#include "gow1/game/player.h"
#include "gow1/game/player_aim_b.h"
#include "gow1/savedata/save_data.h"

extern "C" {
extern gowc::u8 g_0053b060[0x118];
extern gowc::be<gowc::f32> g_0052b74c;   // the frame time (s)
extern gowc::be<gowc::u32> g_player_obj; // the player object (PlayerCtl)
extern gowc::u8 g_00563a08[];            // the screen fade colour (four floats; alpha at +0xc)
extern gowc::be<gowc::u32> g_0053b178;   // the shell camera slide moved last frame (right after the flow)
}

namespace gowc::game {

struct MusicPlayer;
MusicPlayer* music_player();                                          // behaviours.cpp (0x56085c)
void music_player_stop(MusicPlayer* p, f32 fade);                    // behaviours.cpp (0xb9464)
void music_player_set_mix(f32 fade, MusicPlayer* p, u32 mix);         // behaviours.cpp (0xb86b4)
void game_set_pause(s32 mode);                                        // game_flow.cpp (0xa3268)
u32 save_point_ready();                                               // game_flow.cpp (0xa2a0c)
void game_flow_clear_08();                                            // game_flow.cpp (0xa29b4)
void game_flow_start_bonus();                                         // game_flow.cpp (0xa2db8)
u32 level_savept_loaded();                                            // level_queue.cpp (0x35374)
void game_memory_card_targets_reset(Game* g);                         // game_object_b.cpp (0x2c9bc)

namespace {

be<u32>& fw(u32 off) { return *reinterpret_cast<be<u32>*>(g_0053b060 + off); }
be<f32>& ff(u32 off) { return *reinterpret_cast<be<f32>*>(g_0053b060 + off); }
be<s32>& flow_state() { return *reinterpret_cast<be<s32>*>(g_0053b060 + 0x20); }
Game* game() { return g_game_statics.game.get(); }
be<u32>& gw(u32 off) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(game()) + off); }

// the matrix rows as kept in the flow: +0xd4 .. +0x113
const be<f32>* kept_row(u32 row) { return &ff(0xd4 + row * 0x10); }

}  // namespace

// The shell camera's slide for the Load Game screens: the "gomai" instance moves 6.5 units along x over two
// seconds (from its kept place with `out` set, back to it with `out` clear). While it moves the game's +0x1bc
// is 0 and the result is 1; once over (0x53b178 set: +0x1bc back to 1), a slide back puts the kept matrix in
// place. Result 0: no slide (or it is over).
// @gow1 000a62f0
u32 shell_camera_slide(s32 out) {
    auto* mai = reinterpret_cast<engine::Instance*>(reinterpret_cast<bep<engine::Instance>*>(g_0053b060 + 0xd0)->get());
    if (!mai) return 0;
    const f32 elapsed = f32(g_0052b74c) + f32(ff(8));
    ff(8) = elapsed;
    f32 t = elapsed * 0.5f;
    if (t <= 1.0f) {
        if (out == 0) t = 1.0f - t;
        for (u32 r = 0; r < 3; ++r)
            for (u32 c = 0; c < 4; ++c) mai->local.m[r * 4 + c] = f32(kept_row(r)[c]);
        // the position row: x slides, the others as kept (+0: a -0 becomes 0)
        mai->local.m[12] = t * 6.5f + f32(kept_row(3)[0]);
        mai->local.m[13] = f32(kept_row(3)[1]) + 0.0f;
        mai->local.m[14] = f32(kept_row(3)[2]) + 0.0f;
        mai->local.m[15] = f32(kept_row(3)[3]) + 0.0f;
        engine::node_touch(mai);
        gw(0x1bc) = 0;
        g_0053b178 = 1;
        return 1;
    }
    if (u32(g_0053b178) != 0) {
        gw(0x1bc) = 1;
        g_0053b178 = 0;
    }
    if (out != 0) return 0;
    std::memcpy(&mai->local, g_0053b060 + 0xd4, sizeof(engine::Mat4));
    engine::node_touch(mai);
    return 0;
}

// The hero's level loads (with `arg` kept at +0x30): state 8.
// @gow1 000a2d70
void game_flow_hero_load(s32 arg) {
    fw(0x30) = u32(arg);
    level_hero_load(s32(gw(0x1c4)));
    flow_state() = 8;
}

// The flow to the death state (14), only while playing: the HUD goes, the music stops (0.5 s) and mixes to
// set 1 (3 s), the controls unlock, the game's death screen (+0x260) comes up and the pause flag clears.
// @gow1 000a2e04
void game_flow_to_death() {
    if (s32(flow_state()) != 0xb) return;
    game_hud_drop();
    music_player_stop(music_player(), 0.5f);
    music_player_set_mix(3.0f, music_player(), 1);
    controls_lock_set(0, 1);
    gw(0x278) = 0;
    gw(0x260) = 1;
    game_prompts_redraw(game());
    gw(0x27c) = 0;
    render::g_video._4c = 0;
    flow_state() = 0xe;
}

// State 18, after the save at a save point: the world paused for a menu. With the wait flag (+0x58) set: once
// the save point is ready (save kind 1 only) the flag clears, and with no save screens state (+0x60) the
// game's +0x274 clears. Else the counter (+0x64) runs down; at 0 the game's +0x268 clears and play goes on.
// @gow1 000a34f8
void game_flow_after_save_frame() {
    game_set_pause(1);
    if (u32(fw(0x58)) != 0) {
        if (s32(fw(0x5c)) == 1 && save_point_ready() == 0) return;
        if (u32(fw(0x60)) == 0) {
            Game* g = game();
            gw(0x274) = 0;
            game_prompts_redraw(g);
        }
        fw(0x58) = 0;
        return;
    }
    const u32 n = fw(0x64);
    if (n != 0) {
        fw(0x64) = n - 1;
        return;
    }
    Game* g = game();
    gw(0x268) = 0;
    game_prompts_redraw(g);
    flow_state() = 0xb;
}

// State 17, the save screens at a save point. With the counter (+0x64) running: at 0, after screens that
// ended in a save (+0x60) the question comes back (state 15, the game's +0x268 = the save kind), else the
// memory card buttons reset and on to state 18 in 10 frames. Without it (and the save point's level in, for
// kind 1): the screens start once (+0x60), then step; when they end (+0x60 = they returned -1, which also
// clears the game's +0x274) the counter restarts at 10.
// @gow1 000a35dc
void game_flow_save_screens_frame() {
    game_set_pause(1);
    const u32 n = fw(0x64);
    if (n != 0) {
        const u32 left = n - 1;
        fw(0x64) = left;
        if (left != 0) return;
        if (u32(fw(0x60)) != 0) {
            gw(0x278) = left;
            Game* g = game();
            gw(0x268) = u32(fw(0x5c));
            game_prompts_redraw(g);
            gw(0x27c) = left;
            flow_state() = 0xf;
            return;
        }
        game_memory_card_targets_reset(game());
        fw(0x64) = 10;
        flow_state() = 0x12;
        fw(0x58) = 1;
        return;
    }
    if (s32(fw(0x5c)) == 1 && level_savept_loaded() == 0) return;
    if (u32(fw(0x60)) != 0) {
        savedata::save_screens_begin(s32(fw(0x5c)) == 1 ? 1 : 0);
        fw(0x60) = 0;
    }
    const s32 r = savedata::save_screen_step();
    if (r == 0) return;
    const u32 done = r == -1 ? 1 : 0;
    fw(0x60) = done;
    if (done != 0) {
        Game* g = game();
        gw(0x274) = 0;
        game_prompts_redraw(g);
    }
    fw(0x64) = 10;
}

// State 15, the save point's question, once answered (the game's +0x27c): "no" (+0x278 = 0) resets the
// memory card buttons and goes on as after a save (state 18, 10 frames, wait flag); "yes" (1) locks the
// controls and, for kind 1 with the save point's level not in yet, puts the hero's weapons away (all at
// once when they are out; once they are, they are released and the save point's level reloads), then the
// save screens (state 17).
// @gow1 000a3798
void game_flow_save_question_frame() {
    game_set_pause(1);
    Game* g = game();
    if (u32(gw(0x27c)) == 0) return;
    const u32 answer = gw(0x278);
    if (answer == 0) {
        game_memory_card_targets_reset(g);
        flow_state() = 0x12;
        fw(0x64) = 10;
        fw(0x58) = 1;
        return;
    }
    if (answer != 1) return;
    controls_lock_set(1, 0);
    if (s32(fw(0x5c)) == 1 && level_savept_loaded() == 0) {
        auto* pc = ptr<PlayerCtl>(u32(g_player_obj));
        auto* actor = reinterpret_cast<engine::Actor*>(pc->creature.get());
        auto* aura = reinterpret_cast<CreatureAura* (*)(engine::Actor*)>(actor->vt.get()[13])(actor);   // slot 0x34
        if (aura_put_away(aura) == 0) {
            aura_put_away_all(aura);
            return;
        }
        aura_release(aura);
        level_savept_reload();
    }
    fw(0x60) = 1;
    flow_state() = 0x11;
    fw(0x64) = 0;
    fw(0x58) = 0;
}

// State 13, a menu over the game (pause 2): once the game's +0x284 is set, its +0x1bc / +0x278 take the
// flow's +0x28 / +0x2c, the hero's stats are taken from the game again and play goes on.
// @gow1 000a38d8
void game_flow_menu_over_game_frame() {
    game_set_pause(2);
    if (u32(gw(0x284)) == 0) return;
    gw(0x1bc) = u32(fw(0x28));
    gw(0x278) = u32(fw(0x2c));
    if (u32(g_player_obj) != 0) player_stats_from_game(ptr<PlayerCtl>(u32(g_player_obj)));
    flow_state() = 0xb;
}

// State 6: the world runs while the screen fades to black over the time left at +0x34 (alpha 1 - t below one
// second); when it is up the shell goes and the hero's level loads (state 8 with 1).
// @gow1 000a3bc0
void game_flow_fade_out_frame() {
    game_set_pause(0);
    const f32 t = f32(ff(0x34)) - f32(g_0052b74c);
    ff(0x34) = t;
    f32 alpha = 1.0f;
    if (!(t <= 0.0f)) alpha = t < 1.0f ? 1.0f - t : 0.0f;
    auto* fade = reinterpret_cast<be<f32>*>(g_00563a08);
    fade[0] = 0.0f;
    fade[1] = 0.0f;
    fade[2] = 0.0f;
    fade[3] = alpha;
    if (!(t <= 0.0f)) return;
    level_shell_leave();
    game_flow_hero_load(1);
}

// State 2, the save check on the way to the main menu: the check runs until it gives an answer, then 10
// frames later the game's +0x274 clears, the main menu comes (state 3) and the pause flag is set.
// @gow1 000a3c98
void game_flow_save_check_frame() {
    game_set_pause(0);
    const u32 n = fw(0x64);
    if (n == 0) {
        if (savedata::save_start_check() != 0) fw(0x64) = 10;
        return;
    }
    fw(0x64) = n - 1;
    if (n - 1 != 0) return;
    Game* g = game();
    gw(0x274) = 0;
    game_prompts_redraw(g);
    flow_state() = 3;
    render::g_video._4c = 1;
}

// State 7, back from Load Game: once the camera slid back, the game's +0x1a8 = 2, the shell's buttons come
// back, +0x27c clears and the main menu comes (state 3).
// @gow1 000a66cc
void game_flow_load_back_frame() {
    game_set_pause(0);
    const u32 moving = shell_camera_slide(0);
    if (moving != 0) return;
    gw(0x1a8) = 2;
    level_shell_enter(0);
    gw(0x27c) = moving;
    flow_state() = 3;
}

// State 5, Load Game: the camera slides out, then the load screens step: 1 = a game was loaded (the bonus
// flag +0xc4 and the bonus start), any other answer (but 0, still running) = back (state 7).
// @gow1 000a6744
void game_flow_load_frame() {
    game_set_pause(0);
    if (shell_camera_slide(1) != 0) return;
    const s32 r = savedata::load_screen_step();
    if (r == 0) return;
    if (r == 1) {
        fw(0xc4) = u32(r);
        game_flow_start_bonus();
        return;
    }
    game_flow_clear_08();
    flow_state() = 7;
}

}  // namespace gowc::game

