// SuperMedo God of War Collection PC - decompiled GOW2: the game's update in the main loop (0xb9ab8, GOW1
// game_update 0xa6b84 in src/gow1/game/game_flow.cpp) and the game flow's frame (0xb97a0, GOW1 game_flow_frame
// 0xa6948). GOW2's flow has 21 states (GOW1 19); state 0xc runs its own frame before the frame-step work, state 0xb
// can take a pending one-off (0xb3e9c) instead, and the pad / disc checks only run while the game object's
// prompt count (+0xdc -> +0xc84) is above 1.
#include "engine/platform/movie.h"
#include "gow1/render/video.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/name_hash.h"
#include "gow1/engine/util_rng.h"
#include "gow1/platform/media.h"
#include "gow1/platform/sysutil_manager.h"
#include "gow1/sound/sound_init.h"
#include "gow2/game/follow_cam2.h"
#include "gow2/game/level_system2.h"
#include "platform/pc_camera.h"
#include "gow2/harness/harness_gow2.h"
#include "platform/harness/harness.h"
#include "sdk/libc.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <algorithm>

#include "platform/pc_assist.h"

extern "C" {
extern gowc::be<gowc::u32> g_005761f4;   // the game object (game_init.cpp)
extern gowc::be<gowc::u32> g_0058b930;   // the music player (music2.cpp)
extern gowc::u8 g_00577c30[];   // the game flow block (+0x1b8 its state 0x577de8)
extern gowc::be<gowc::u32> g_0054ecf8;   // set on a continue: 1 with the game's +0x3ac, else 0
extern gowc::be<gowc::u16> g_005434a0;   // the difficulty
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block (+0x14 a byte: deaths per offer)
extern gowc::u8 g_005775b8[];            // the hero state (+0x58 the deaths)
extern gowc::be<gowc::u32> g_00576830, g_00576834;   // the play state's two switches
extern gowc::be<gowc::s32> g_00577de8;   // the game flow's state (GOW1 0x53b080)
extern gowc::u8 g_005775b8[0x3b4];        // the hero state (hero_stats2.cpp): +0x89 the start point's number
extern gowc::be<gowc::u32> g_00577e9c;   // (flow +0x26c)
extern gowc::be<gowc::u32> g_005752c0;   // the level start flag (GOW1 _d8)
extern gowc::be<gowc::u32> g_00577e24;   // set: state 0xb has a one-off to run
extern gowc::be<gowc::u32> g_00577e48;   // cleared every frame (GOW1 flow +0x70)
extern gowc::be<gowc::f32> g_0056baec;   // the frame's step in seconds (GOW1 0x52b750)
extern gowc::be<gowc::u32> g_008223e4;   // nonzero: the world is paused (GOW1 0x6d03ec)
extern gowc::be<gowc::u32> g_00821fc8;   // the frame registry (GOW1 registry()): +0x30 pause asked, +0x34 resume asked
extern gowc::be<gowc::u32> g_00577e1c;   // (flow +0x1ec) nonzero: the game goes on from the checkpoint
extern gowc::be<gowc::u32> g_00577e28;   // (flow +0x1f8)
extern gowc::be<gowc::u32> g_00577e8c;   // (flow +0x25c) set once the hero is in
extern gowc::u8 g_00543448[0x58];        // +0x48 the hero number asked for last (level_queue2.cpp)
extern gowc::u8 g_005436a0[0x78];        // +0x50 the level name the game starts in
extern gowc::be<gowc::f32> g_00577e0c[3];   // the flow's fade colour (save2.cpp)
extern gowc::be<gowc::u32> g_007f0790;   // the shadow camera switch (shadow_volume.cpp)
extern gowc::be<gowc::u32> g_00577e20;   // (flow +0x1f0) save2.cpp
extern gowc::be<gowc::u32> g_00576790;   // the "GBL_Global" block: +0x408 a self-relative offset (the start level's name)
extern gowc::be<gowc::u32> g_00577e94;   // (flow +0x264; GOW1 0x53b118)
extern gowc::u8 g_0058c6d0[0x4e4];       // +0: the script handlers there are (script_vars.cpp)
extern gowc::be<gowc::u32> g_00575198;   // reset the script entities (script_entities2.cpp)
extern gowc::be<gowc::u32> g_00577ea0;   // (flow +0x270)
extern gowc::be<gowc::u32> g_00577e54;   // (flow +0x224)
extern gowc::be<gowc::u32> g_00577e50;   // (flow +0x220) the death's kind (0xb71d4's argument)
extern gowc::be<gowc::u32> g_00577e58;   // (flow +0x228) a death asked for (kind kept)
extern gowc::be<gowc::u32> g_00577e60;   // (flow +0x230) with +0x22c: the restart asked for
extern gowc::be<gowc::u32> g_00577e64;   // (flow +0x234) start pressed (GOW1 flow +0x68)
extern gowc::be<gowc::u32> g_00577e68;   // (flow +0x238) select pressed (GOW1 flow +0x6c)
extern gowc::u8 g_0057796c[0xb8];        // the stats' timers (GOW1 g_player_stats_state)
extern gowc::u8 g_0056bc90[0x30];         // the player vars (+0x28 the far distance)
extern gowc::be<gowc::f32> g_0056bafc;   // time-scale group 0's rate
extern gowc::be<gowc::f32> g_0056baf0;   // the frame step (60ths)
extern gowc::be<gowc::u32> g_00577e04, g_00577e08;   // (flow +0x1d4 / +0x1d8) the game's +0x21c / +0x390 kept over a menu
extern gowc::be<gowc::u32> g_00576830;
extern gowc::be<gowc::u32> g_00576834;
extern gowc::be<gowc::u32> g_0057678c;
extern gowc::be<gowc::u32> g_00577e5c;   // (flow +0x22c)
extern gowc::be<gowc::u32> g_00577cdc;   // (flow +0xac)
extern gowc::be<gowc::u32> g_00577ce0;   // (flow +0xb0)
extern gowc::be<gowc::u32> g_00577e98;   // (flow +0x268) the level start's argument: a checkpoint is kept once it is in
extern gowc::be<gowc::u32> g_00577e70;   // (flow +0x240) set while the level comes in (GOW1 flow +0x24)
extern gowc::u8 g_005753f8[0xd90];       // the game object's prompt block: +0xd28.. four bytes of 0x20
extern gowc::be<gowc::u32> g_007f2e44;  // the game view
extern gowc::be<gowc::u32> g_00577968;  // the player's actor
extern gowc::be<gowc::u32> g_00577dec;   // (flow +0x1bc) set: the front end leaves the sound groups faded
// not decompiled yet (GOW2)
extern gowc::be<gowc::u32> g_0056b914;   // set: the display mode changed (frame_start2.cpp; GOW1 0x52b280)
extern gowc::be<gowc::u32> g_007f0c40;   // (fn_00267bc4's word)
// the pad-removed / disc-removed pauses' words (flow +0x1fc..+0x214; GOW1 flow +0x74..+0x88)
extern gowc::be<gowc::u32> g_00577e2c;   // +0x1fc pad 0 not ready (GOW1 +0x74)
extern gowc::be<gowc::u32> g_00577e30;   // +0x200 the frame of the last change (GOW1 +0x78)
extern gowc::be<gowc::u32> g_00577e34;   // +0x204 frames left before the pause ends
extern gowc::be<gowc::u32> g_00577e38;   // +0x208 the disc's pause (GOW1 +0x7c)
extern gowc::be<gowc::u32> g_00577e3c;   // +0x20c the disc's other pause (GOW1 +0x80)
extern gowc::be<gowc::u32> g_00577e40;   // +0x210 the game's mode was on when paused
extern gowc::be<gowc::u32> g_00577e44;   // +0x214 pad 0 gone (GOW1 +0x88)
extern gowc::be<gowc::u32> g_00577e4c;   // +0x21c the disc's last change (GOW1 +0x8c)
extern gowc::u8 g_00577c30[0x278];       // the game flow's block (game_init.cpp): +0x9c the second being counted
extern gowc::be<gowc::u32> g_00577d8c;   // (flow +0x15c) prompts closed after a start from the saves
extern gowc::be<gowc::u32> g_00576768;  // whole seconds played
// the states' frames

extern gowc::be<gowc::u32> g_0057676c, g_00576770, g_00576774, g_00576778, g_0057677c, g_00576780, g_00576784;
extern gowc::be<gowc::u32> g_00577df0;   // (flow +0x1c0)
extern gowc::be<gowc::u32> g_00577dfc;   // (flow +0x1cc)
extern gowc::be<gowc::f32> g_00577e18;   // (flow +0x1e8) the fade's alpha
extern gowc::be<gowc::u32> g_00578170, g_00578174;   // nonzero: a save notice waits
// the main menu (game_flow_menu_frame2)
extern gowc::u8 g_008225c0[];   // (no size: inside the pads block, not 16-byte aligned) the second pad (its code test)
extern gowc::u8 g_00822544[];   // (no size: at 0x82253c + 8, not 16-byte aligned) +0xac, +0xb0 cleared by the pad codes
extern gowc::be<gowc::u32> g_00577e90;   // (flow +0x260)
extern gowc::be<gowc::u32> g_00576788;   // the bonus bits of the chosen difficulty (from 0x578158)
extern gowc::be<gowc::u32> g_00578158;   // the bonus bits earned
extern gowc::be<gowc::u16> g_005434a0;   // the difficulty (GOW1 0x505050)
extern gowc::be<gowc::u32> g_00576670;   // nonzero: a save point's level is in (GOW1 level_savept_loaded)
}
namespace gowc::game { gowc::s32 save_screen_step2(); }   // 0xbc364 the save screen (1 saved, -1 left, 0 running; save_screen_b179.cpp)

namespace gowc::engine {
u32 flash_button_find2(u32 player, const char* sprite_name);               // 0x276538 (flash_player2.cpp)
u32 flash_sprite_find2(u32 player, const char* name, u32 sprite);          // 0x276290
void flash_inst_set_source2(u32 inst, const char* prefix, u32 src);          // 0x2767f8
u32 flash_inst_start2(const char* name);                                     // 0x2773a0
}  // namespace gowc::engine

namespace gowc::render { void fade_start2(const u8* rec); }   // 0x267c0c (screen_fade2.cpp)
namespace gowc::render { void fade_stop2(); }   // 0x267bdc (screen_fade2.cpp)
namespace gowc::engine { void* find_named2(const char* name, u8* level); }   // 0x23301c (named_find.cpp)
namespace gowc::game {
void game_levels_start2(const char* a, const char* b, s32 arg);   // 0x40418 (level_queue2.cpp)
void hero_stats_fill2(u8* p, u32 full);   // 0x8db88 (hero_stats2.cpp)
void checkpoint_restart2();   // 0xcb2cc (save_stream2.cpp)
void blood_pools_reset2();   // 0x1087c (blood_pools2.cpp)
void game_prompt_sounds_stop2(u32 game);   // 0x32084 (game_object2.cpp)
void game_play_sound2(void* gv, s32 slot, const char* sound);   // 0x320c4 (game_object2.cpp)
void game_prompt_drop2(u8* g, u32 post);   // 0x3d3d0 (game_object2.cpp)
void stat_add2(u32 which, s32 n);   // 0xce150 (rage_titans2.cpp)
void music_stop_all2(void* player, f32 fade);   // 0xcd318 (music2.cpp)
void music_player_set_mix2(f32 fade, void* player, u32 mix);   // 0xcb810 (music2.cpp)
void game_prompts_redraw2(u32 g);   // 0x31bc0 (game_object2.cpp)
void game_hud_off2(u8* g, u32 all);   // 0x3c3b8 (player_hud2.cpp)
void actor_sleep_tree2(u8* a);   // 0x65c4c (creature2.cpp)
void hero_reset2(u8* p);   // 0x8c3f4 the hero reset (hero_stats2.cpp)
}  // namespace gowc::game

namespace gowc::game {
void game_menu_hud_off2();   // 0xb65f4 (below)
struct GameView;
void game_view_list(GameView* g);     // 0x235d90 (src/engine/game/game_view_list.cpp)
void game_view_unlist(GameView* g);   // 0x23662c (gow1/game/game_view.cpp)
void game_prompts_redraw2(u32 g);   // 0x31bc0 (game_object2.cpp)

u8* level_perm_or_innermost2();         // 0x40cbc (level_system.cpp)
void music_frame2(void* player);        // 0xcd58c (music2.cpp)
void music_player_set_mix2(f32 fade, void* player, u32 mix);   // 0xcb810 (music2.cpp)
}  // namespace gowc::game
namespace gowc::engine {
void c26_obj_stop2(u8* o);   // 0x2a4280 (c26_server2.cpp)
// PC feature (src/engine/engine/pc_button_icons.cpp): a level movie's button sprite by its name
void pc_button_named_sprite2(u32 def, const char* name);
}  // namespace gowc::engine
namespace gowc::snd {
void sound_groups_fade2(s32 in, u32 mask);   // 0x2a7b90 (sound_banks.cpp)
}  // namespace gowc::snd
namespace gowc::game {
void game_flow_boot_frame2();           // 0xb6158 (save2.cpp)
void game_flow_hero_wait_frame2();      // 0xb8a40
void game_flow_level_in_frame2();       // 0xb94ec
void game_flow_fade_out_frame2();       // 0xb84f4 (below, state 6)
void game_flow_start2(s32 v);           // 0xb5f74 (save2.cpp)
s32 checkpoint_save2();                 // 0xcb2f4 (save_stream2.cpp)
void story_flags_set_all2(u8* player);  // 0x89e74 (hero_stats2.cpp)
u32 save_point_is_start2();             // 0xb422c (below)
void game_set_pause2(s32 mode);         // 0xb5838
void fade_colour_set2(f32 r, f32 g, f32 b, f32 a);   // 0xb3df8 (save2.cpp)
void front_end_start2();                // 0xb8904
void game_flow_death_frame2();          // 0xb91a8 (below)
void music_statics_clear2();            // 0xce12c (music2.cpp)
void music_stop_all2(void* player, f32 fade);   // 0xcd318 (music2.cpp)
void flow_bytes_reset2();               // 0xb3ef4 (game_init.cpp)
void prompts_reset2();                  // 0xb62b4 (game_init.cpp)
void rage_counters_clear();             // 0x442e4 (gow1/game/player.cpp)
void game_flow_shell_frame2();          // 0xb67cc (state 1)
void level_areas_unload2();             // 0x3f218 (level_queue2.cpp)
void hero_items_drop2();                // 0x40330 (level_queue2.cpp)
void player_entity_thaw2(const char* name);   // 0x2c110 (script_spawn2.cpp)
void hero_stats_start2(u8* p);          // 0x8e9dc (hero_stats2.cpp)
void game_hud_page_stop2();             // 0x40250 (level_queue2.cpp)
void level_shell_enter2();              // 0x413cc (level_queue2.cpp)
void level_savept_reload2();            // 0x3f19c (level_queue2.cpp)
void level_load_with_shell2(const char* name);   // 0x401e4 (level_queue2.cpp)
u32 save_check_restart2();              // 0xbadec (save2.cpp)
u32 save_status_reset_for_load2();       // 0xbadb4 (save2.cpp)
u32 save_status_reset_for2(s32 mode);    // 0xbad38 (save2.cpp)
void game_flow_save_frame2();            // 0xb5b70 below (state 19)
void game_flow_death_start2(s32 kind);   // 0xb71d4 below
void game_flow_save_ask2(s32 kind);      // 0xb6fd4 below
void flow_level_row_fill2();             // 0xb48ec (save2.cpp)
void save_player_to_record2(s32 d);      // 0xbae58 (save2.cpp)
void level_rating_set2();                // 0xb53d8 (save2.cpp)
void save_hero_to_record2(u8* player);   // 0x8c814 (save2.cpp)
void game_hud_drop2();                   // 0xb46dc (below)
void game_flow_menu_frame2();           // 0xb7e24 (state 3)
void game_flow_new_game_frame2();       // 0xb85e0 (state 4)
void level_start2(u32 arg, u32 front_end);   // 0xb8380
void game_hud_page_start2();            // 0x4029c (level_queue2.cpp)
void level_shell_leave2();              // 0x40124
s32 level_slot_find2(const char* name); // 0x40d44
void level_slot_switch2(s32 slot);      // 0x41b54
void controls_lock_set2(s32 which, s32 on);   // 0x4475c (follow_cam2.cpp)
void game_flow_play_frame2();          // 0xb72e0 below (state 0xb)
void game_flow_restart_start2();       // 0xb7120 below: the restart started
const char* level_name_variant2(const char* name);   // 0xb7d70 below
void game_flow_state20_frame2();       // 0xb5a64 below (state 20)
void game_flow_state7_frame2();        // 0xb5f10 below (state 7)
void game_flow_restore_frame2();      // 0xb5e68 below (state 13)
void game_flow_state17_frame2();      // 0xb5d08 below (state 17)
void game_button_targets_all2(u8* g); // 0x2f670 (game_object2.cpp)
void aura_release2(u8* a);                         // 0xd01a8 (creature2.cpp)
u32 aura_put_away2(const u8* a);                   // 0xd0254
void aura_put_away_all2(u8* a);                    // 0xd1100
u32 aura_attached_to2(u8* a, const char* name);    // 0xd1188
void hero_state_restore2(u8* p);      // 0x90290 (hero_stats2.cpp)
void game_flow_state10_frame2();       // 0xb8334 below (state 10)
void game_flow_quit_to_fade2();        // 0xb5fc0 below
void game_flow_paused_frame2();        // 0xb9344 below (state 0xc)
void game_flow_continue2();            // 0xb87f0 below
void game_flow_quit2();                // 0xb8b80 below
void save_unlocks_set2(u32 v);         // 0xbaa98 (save2.cpp)
s32 load_screen_step2();              // 0xbbc10 (save2.cpp)
s32 save_shell_check2();              // 0xbb9c0 (save2.cpp)
void game_flow_save_check_frame2();    // 0xb66f4 below (state 2)
void game_flow_load_frame2();          // 0xb60ec below (state 5)
void game_flow_results_frame2();       // 0xb8f14 below (state 15)
void game_flow_alt_frame2();           // 0xb8bc0 below (state 16)

namespace {

// PC harness (no PS3 counterpart): runtime variable forms of GOWC_NO_CHECKPOINT and GOWC_NO_LOAD
gowc::harness::Var g_var_no_checkpoint("no_checkpoint", "GOWC_NO_CHECKPOINT", "skip saving a checkpoint on level entry");
const bool g_var_no_checkpoint_env = [] {
    // PC harness (no PS3 counterpart): match old GOWC_NO_CHECKPOINT predicate (first char == '1').
    if (const char* s = std::getenv("GOWC_NO_CHECKPOINT"); s && *s)
        g_var_no_checkpoint.set(s[0] == '1' ? 1 : 0);
    return true;
}();
gowc::harness::Var g_var_no_load("no_load", "GOWC_NO_LOAD", "treat menu Load choice as New Game");

// the flow's frame by state (the jump table at 0xb9868; 18: nothing)
void (*const kStateFrame2[21])() = {
    game_flow_boot_frame2, game_flow_shell_frame2, game_flow_save_check_frame2, game_flow_menu_frame2, game_flow_new_game_frame2, game_flow_load_frame2, game_flow_fade_out_frame2,
    game_flow_state7_frame2, game_flow_hero_wait_frame2, game_flow_level_in_frame2, game_flow_state10_frame2, game_flow_play_frame2, game_flow_paused_frame2, game_flow_restore_frame2,
    game_flow_death_frame2, game_flow_results_frame2, game_flow_alt_frame2, game_flow_state17_frame2, nullptr,     game_flow_save_frame2, game_flow_state20_frame2,
};

u32 word(u32 a, u32 off) { return *ptr<be<u32>>(a + off); }

}  // namespace

// @gow2 00270940  an object's name: its +0xdc -> +0xc64 -> +0x18 -> +0x1c record, past its 8-byte header
const char* object_name2(u32 o) {
    return ptr<const char>(word(word(word(word(o, 0xdc), 0xc64), 0x18), 0x1c) + 8);
}

// @gow2 000338b4  GOW1 game_note_pickup_button 0x2ed90: the first "GenericPickUp" button found in a level movie is
// kept (+0x1fc0)
void game_note_pickup_button2(u32 game, u32 inst) {
    auto& kept = *ptr<be<u32>>(game + 0x1fc0);
    if (u32(kept)) return;
    kept = engine::flash_button_find2(word(inst, 0xdc), "GenericPickUp");
}

// @gow2 0002ff08  (new in GOW2) a level movie's "FlashSprite" sprite: every sprite (character kind 7) placed with
// a name in any of its frames is registered in the current frame as "PB_<name>" (its sprite definition; set again
// when the name is there already)
void game_movie_sprites_register2(u32, u32 inst) {
    const u32 player = word(inst, 0xdc);
    const u32 holder = engine::flash_sprite_find2(player, "FlashSprite", 0);
    if (!holder) return;
    const u32 movie = word(player, 0xc50);
    auto h16 = [](u32 a) -> u16 { return *ptr<be<u16>>(a); };
    for (u16 f = 0; f < h16(holder + 0xa); ++f) {
        const u32 frame = word(holder, 0) + 8 * u32(f);
        for (u16 i = 0; i < h16(frame + 6); ++i) {
            const u32 place = word(frame, 0) + 10 * u32(i);
            const u32 ch = word(movie, 4) + 4 * u32(h16(place + 2));
            if (h16(ch) != 7) continue;
            const u16 name_off = h16(place + 8);
            if (name_off == 0xffff) continue;
            const u32 name = u32(name_off) + word(movie, 0x2c);
            if (name == 0) continue;
            char buf[0x20] = {'P', 'B', '_', 0};
            std::strcat(buf, ptr<const char>(name));   // @lib gow2 0037264c strcat
            const u32 def = word(movie, 0x1c) + 0x18 * u32(h16(ch + 2));
            if (engine::frame_has(engine::current_frame(), buf)) engine::frame_set(engine::current_frame(), buf, def);
            else engine::frame_register(engine::current_frame(), buf, def);
            engine::pc_button_named_sprite2(def, ptr<const char>(name));   // PC feature: button icons
        }
    }
}

// @gow2 00033f08  GOW1 game_level_movie_start 0x2ef10: a level entered: unless one of the three flash slots (+0x1fcc)
// already plays the movie of the instance named like the level, or all three are taken, "FLP_<level>" is started on
// it with the game object as its "PS2_" variable source; its level loses the new bit. 0: started
u32 game_level_movie_start2(u32 game, const char* level) {
    auto* slots = ptr<be<u32>>(game + 0x1fcc);
    for (s32 i = 0; i < 3; ++i) {
        if (u32(slots[i]) && sdk::stricmp(level, object_name2(slots[i])) == 0) return 1;
    }
    u32 slot = 0;
    if (u32(slots[0])) {
        slot = 1;
        if (u32(slots[1])) {
            if (u32(slots[2])) return 1;
            slot = 2;
        }
    }
    const u32 f = engine::flash_inst_start2(level);
    slots[slot] = f;
    if (!f) return 1;
    engine::flash_inst_set_source2(f, "PS2_", game);
    game_note_pickup_button2(game, f);
    game_movie_sprites_register2(game, f);
    engine::ObjClass* c = engine::obj_class_by_index(27);
    auto* lvl = static_cast<engine::ObjClass*>(c->vt->slot_50(c, ptr<engine::ObjHdr>(f)));
    lvl->hdr.state = u16(u16(lvl->hdr.state) & ~engine::kObjStateNew);
    return 0;
}

// @gow2 0002f5c4  (GOW1 game_button_first_target 0x2c910 over GOW2's button: count +6, list +0) a button's first
// resolved name target (0: none)
u32 game_button_first_target2(u32, u32 button) {
    const s32 n = s32(u32(*ptr<be<u16>>(button + 6)));
    if (n <= 0) return 0;
    const u32 list = *ptr<be<u32>>(button);
    for (s32 i = 0; i < n; ++i) {
        if (const u32 t = *ptr<be<u32>>(list + u32(i) * 8 + 4)) return t;
    }
    return 0;
}

// @gow2 0003377c  (GOW1 game_memory_card_buttons_find 0x2f428, ten images) the movie on the game object's object
// called `name` (+0x1fcc): its "MemoryCard_Image1".."10" buttons kept (+0x1e94..) and the first one's target (+0x1e90)
void game_memory_card_buttons_find2(u32 game, const char* name) {
    const auto* objs = ptr<be<u32>>(game + 0x1fcc);
    for (s32 i = 0; i < 3; ++i) {
        if (!u32(objs[i]) || sdk::stricmp(name, object_name2(objs[i])) != 0) continue;
        const u32 player = word(objs[i], 0xdc);
        auto* kept = ptr<be<u32>>(game + 0x1e94);
        char buf[0x28];
        for (s32 k = 1; k <= 10; ++k) {
            std::sprintf(buf, "MemoryCard_Image%d", int(k));   // @lib gow2 00373638 sprintf
            kept[k - 1] = engine::flash_button_find2(player, buf);
        }
        *ptr<be<u32>>(game + 0x1e90) = game_button_first_target2(game, kept[0]);
        return;
    }
}

// @gow2 000336c0  of the game object's three objects (+0x1fcc) the one called `name` (0: none, or no name)
u32 game_object_find2(u32 game, const char* name) {
    const auto* objs = ptr<be<u32>>(game + 0x1fcc);
    for (s32 i = 0; i < 3; ++i) {
        if (name && u32(objs[i]) != 0 && sdk::stricmp(name, object_name2(objs[i])) == 0) return objs[i];
    }
    return 0;
}

namespace {
be<f32>& second_part() { return *reinterpret_cast<be<f32>*>(g_00577c30 + 0x9c); }
}  // namespace

// @gow2 000b3e54  the play time: the frame step added to the second being counted, whole seconds carried
void play_time_add2(f32 step) {
    constexpr f32 kSecond = 1.0f;
    f32 t = f32(second_part()) + step;
    second_part() = t;
    if (!(t >= kSecond)) return;
    u32 n = g_00576768;
    do {
        t -= kSecond;
        ++n;
    } while (t >= kSecond);
    second_part() = t;
    g_00576768 = n;
}

// @gow2 000b4594  (GOW1 movie_cancel_check 0xa2ad0, which takes nothing) a movie's frame: its clock's step added to the
// play time; never cancels it (0)
u8 movie_tick2(f32 step) {
    play_time_add2(step);
    return 0;
}

// @gow2 000b3e9c  (GOW1 0xa2a50's place) the play time cleared
void play_time_clear2() {
    second_part() = 0.0f;
    g_00576768 = 0;
}

// @gow2 000b44f4  the flow's prompt count (0x577d8c) up; the first one clears the play time
void flow_prompt_count2() {
    if (u32(g_00577d8c) == 0) play_time_clear2();
    g_00577d8c = u32(g_00577d8c) + 1;
}

void game_set_prompt2(void* g, u32 hash);   // 0x2fdd4 (game_object2.cpp)
void game_prompt_controls2(u8* g, s32 on);   // 0x3013c (game_object2.cpp)
void game_prompts_redraw2(u32 g);            // 0x31bc0 (game_object2.cpp)
u32 flow_game_mode_bit2();                   // 0xb3eb8 below
void game_play_mode2();                      // 0xb6680 below

// @gow2 0008a1d8  (GOW1 player_stats_timers_tick 0x71d64, in seconds) the stats' timers: twelve at +0x40 run down by
// `dt` (one below 0 clears its word at +0x88), eight at +0 run up by it (one still below 0 sets its short at +0x30 to
// -1)
void stats_timers_tick2(u8* st, f32 dt) {
    auto fl = [st](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(st + off); };
    for (u32 i = 0; i < 12; ++i) {
        const f32 t = f32(fl(0x40 + 4 * i)) - dt;
        fl(0x40 + 4 * i) = t;
        if (t < 0.0f) *reinterpret_cast<be<u32>*>(st + 0x88 + 4 * i) = 0u;   // (the float at 0x53a758)
    }
    for (u32 i = 0; i < 8; ++i) {
        const f32 t = dt + f32(fl(4 * i));
        fl(4 * i) = t;
        if (!(t >= 0.0f)) *reinterpret_cast<be<u16>*>(st + 0x30 + 2 * i) = 0xffff;
    }
}

// @gow2 00089fb0  a move noted in the stats' twelve recent-move slots (+0x88 the move's data, +0x40 its timer, +0x70 its
// count): its own slot, else the one whose timer is lowest (below the player vars' +0x28, the float max; each new
// lowest has its count cleared; none: slot -1, as the PS3 code does) counts it up and its timer is set to 20
void stats_move_note2(u8* st, const u8* data) {
    auto fl = [st](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(st + off); };
    auto h = [st](u32 off) -> be<u16>& { return *reinterpret_cast<be<u16>*>(st + off); };
    f32 best = *reinterpret_cast<const be<f32>*>(g_0056bc90 + 0x28);
    s32 at = -1;
    for (s32 i = 0; i < 12; ++i) {
        if (u32(*reinterpret_cast<be<u32>*>(st + 0x88 + 4 * i)) == addr_of(data)) {
            at = i;
            break;
        }
        const f32 t = fl(0x40 + 4 * i);
        if (t < best) {
            best = t;
            at = i;
            h(0x70 + 2 * i) = 0;
        }
    }
    h(0x70 + 2 * at) = u16(u16(h(0x70 + 2 * at)) + 1);
    fl(0x40 + 4 * at) = 20.0f;   // (the float at 0x53a770)
    *reinterpret_cast<be<u32>*>(st + 0x88 + 4 * at) = addr_of(data);
}

// @gow2 000b623c  GOW1 game_prompt_show_queued 0xa2ee0: with nothing up (+0x1f9c / +0x1fa0 / +0x1fa4) the game's
// prompt set to the last of the flow's eight prompt ids (+0x7c..+0x98) that is set (none: 0)
void game_prompt_show_queued2() {
    u8* g = ptr<u8>(u32(g_005761f4));
    auto gw = [g](u32 off) { return u32(*reinterpret_cast<be<u32>*>(g + off)); };
    if (gw(0x1f9c) || gw(0x1fa0) || gw(0x1fa4)) return;
    u32 id = 0;
    for (s32 i = 7; i >= 0; --i) {
        id = *reinterpret_cast<be<u32>*>(g_00577c30 + 0x7c + 4 * u32(i));
        if (id) break;
    }
    // PC test aid (env only, not PS3 behaviour): GOWC_PROMPT_TEST=<name>[,<name>...] (without "PB_") shows
    // those button sprites in turn (a new one every 120 frames of this call) when the game shows none
    static const char* const test = std::getenv("GOWC_PROMPT_TEST");
    if (test && !id) {
        static u32 calls = 0;
        u32 n = 1;
        for (const char* c = test; *c; ++c) n += *c == ',';
        u32 k = (calls++ / 120) % n;
        const char* s = test;
        while (k--) s = std::strchr(s, ',') + 1;
        char buf[0x28] = "PB_";
        std::strncat(buf, s, std::min<size_t>(std::strcspn(s, ","), 0x20));
        id = engine::name_hash(buf, 0);
    }
    game_set_prompt2(g, id);
}

// @gow2 000b3f0c  (GOW1 page_queue_push 0xa26b8; GOW2's ring is in the flow block) a 0x1c-byte prompt request queued
// at the tail (flow +0x7a); dropped when the ring is full (head == tail). The first one also becomes the head
void prompt_queue_add2(const void* req) {
    u8* q = g_00577c30;
    const u8 tail = q[0x7a];
    if (q[0x79] == tail) return;
    std::memcpy(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(q + 0x74)) + u32(tail) * 0x1c), req, 0x1c);
    if (q[0x79] == 0xff) q[0x79] = tail;
    q[0x7a] = u8((tail + 1) & (q[0x78] - 1));
}

// @gow2 000b3ffc  (GOW1 0xa27c8) held prompt `id` queued with its three arguments, unless it is the one up (game
// +0x1fa4)
void prompt_queue_held2(s32 id, s32 a, s32 b, s32 c) {
    if (s32(*reinterpret_cast<be<u32>*>(ptr<u8>(u32(g_005761f4)) + 0x1fa4)) == id) return;
    u8 q[0x20] = {};
    auto* w = reinterpret_cast<be<u32>*>(q);
    w[0] = 0xffffffffu;
    w[1] = 0xffffffffu;
    w[2] = u32(id);
    w[3] = u32(a);
    w[4] = u32(b);
    w[5] = u32(c);
    prompt_queue_add2(q);
}

// @gow2 000b4054  note `id` of `kind` queued, unless it is the one up (game +0x1fa0)
void prompt_queue_note2(s32 id, s32 kind) {
    if (s32(*reinterpret_cast<be<u32>*>(ptr<u8>(u32(g_005761f4)) + 0x1fa0)) == id) return;
    u8 q[0x20] = {};
    auto* w = reinterpret_cast<be<u32>*>(q);
    w[0] = 0xffffffffu;
    w[1] = u32(id);
    w[2] = 0xffffffffu;
    w[3] = u32(kind);
    prompt_queue_add2(q);
}

// @gow2 000b4118  (GOW1 page_queue_take 0xa28c4; GOW2 keeps the queue in the flow block) the next queued prompt
// request taken: a ring of 0x1c-byte requests at flow +0x74 (+0x78 its size, a power of two; +0x79 the head, 0xff
// empty; +0x7a the tail). The head's request is copied out and the head moves on; once it meets the tail the ring is
// empty again (tail 0, head 0xff). 0: nothing queued
void game_prompt_show2(u8* g, s32 prompt, f32 time, s32 kind);   // 0x3d184 (game_object2.cpp)
void game_choice_open2(u8* g, s32 choice, s32 kind);   // 0x3c5ec (choice_b178.cpp)

u32 prompt_queue_take2(void* out) {
    u8* q = g_00577c30;
    const u8 head = q[0x79];
    if (head == 0xff) return 0;
    const u8* e = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(q + 0x74)) + u32(head) * 0x1c);
    std::memcpy(out, e, 0x1c);
    const u8 next = u8((head + 1) & (q[0x78] - 1));
    q[0x79] = next;
    if (q[0x7a] == next) {
        q[0x7a] = 0;
        q[0x79] = 0xff;
    }
    return 1;
}

// @gow2 000b63c0  GOW1 game_prompt_take_request 0xa3090: with the prompts idle (+0x304 -1, mode +0x1fe8 2) the next
// queued request (0xb4118) started: a prompt (with its flag and time, 0x3d184), a choice (0x3c5ec), or a held prompt
// (the hint vars first; a held one takes the HUD down, untimed, the controls locked, +0x394 cleared). 1 when one was
// taken
u32 game_prompt_take_request2() {
    u8* g = ptr<u8>(u32(g_005761f4));
    auto gw = [&g](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(g + off); };
    if (s32(u32(gw(0x304))) != -1) return 0;
    if (u32(gw(0x1fe8)) != 2) return 0;
    struct Request {
        be<s32> prompt;   // 0x00
        be<s32> choice;   // 0x04
        be<s32> held;     // 0x08
        be<s32> flag;     // 0x0c
        be<s32> hint_a;   // 0x10
        be<s32> hint_b;   // 0x14
        be<f32> time;     // 0x18
    } r;
    if (prompt_queue_take2(&r) == 0) return 0;
    if (s32(r.prompt) >= 0) {
        game_prompt_show2(g, s32(r.prompt), f32(r.time), s32(r.flag));
        return 1;
    }
    if (s32(r.choice) >= 0) {
        game_choice_open2(g, s32(r.choice), s32(r.flag));
        return 1;
    }
    const s32 held = r.held;
    if (held < 0) return 1;
    if (s32(r.hint_a) != 0) {
        if (s32(u32(gw(0x14))) != s32(r.hint_a)) {
            gw(0x14) = u32(s32(r.hint_a));
            gw(0x30c) = 2;
            game_prompts_redraw2(addr_of(g));
        }
    } else if (s32(r.hint_b) != 0 && s32(u32(gw(0x18))) != s32(r.hint_b)) {
        gw(0x18) = u32(s32(r.hint_b));
        gw(0x310) = 2;
        game_prompts_redraw2(addr_of(g));
    }
    g = ptr<u8>(u32(g_005761f4));
    gw(0x6c) = u32(s32(r.flag));
    gw(0x1fa4) = u32(held);
    gw(0x324) = u32(held);
    game_prompts_redraw2(addr_of(g));
    if (held == 0) return 1;
    game_hud_off2(g, 1);
    *reinterpret_cast<be<f32>*>(g + 0x1fb0) = 0.0f;
    game_prompt_controls2(g, 1);
    gw(0x394) = 0;
    return 1;
}

// @gow2 000b72e0  GOW1 game_flow_playing 0xa3954 (state 0xb). A death asked for (flow +0x224: kind 1; +0x228: the kind
// kept) or the restart (+0x22c / +0x230) takes the HUD down and starts it (0xb71d4 / 0xb7120). Else the world runs
// (unpaused when the game's mode was on), display flag 6 off; a fade going (+0x1e8 > 0) only fades. Then the stats'
// timers, start (pad bit 8) / select (bit 11) pressed noted: start released alone (or a menu asked for, +0x218, or the
// pads intercepted) opens the pause menu (state 0xc, the game's +0x364 the page: 3 from the saves, 2 a bonus start, else
// 1), select released alone the move list (state 0xd, +0x368 1); otherwise the queued prompts. The shadow camera goes
// on with flow +0x1f0
void game_flow_play_frame2() {
    u8* game = ptr<u8>(u32(g_005761f4));
    if (u32(g_00577e54)) {
        platform::pc_camera::photo_abort();   // PC feature: never enter death flow with photo mode stuck active
        g_00577e50 = 1;
        g_00577e54 = 0;
        g_00577e58 = 0;
        game_hud_off2(game, 1);
        game_flow_death_start2(s32(u32(g_00577e50)));
        return;
    }
    if (u32(g_00577e58)) {
        platform::pc_camera::photo_abort();   // PC feature
        g_00577e54 = 0;
        g_00577e58 = 0;
        game_hud_off2(game, 1);
        game_flow_death_start2(s32(u32(g_00577e50)));
        return;
    }
    if (u32(g_00577e5c) || u32(g_00577e60)) {
        platform::pc_camera::photo_abort();   // PC feature
        g_00577e5c = 0;
        g_00577e60 = 0;
        game_hud_off2(game, 1);
        game_flow_restart_start2();
        return;
    }
    // PC feature (no PS3 counterpart): photo mode (platform/pc_camera.h) holds the world as the pause menu does,
    // without the menu, and flies the camera
    if (platform::pc_camera::photo_active()) {
        game_set_pause2(1);
        pc_photo_camera_frame2();
        return;
    }
    platform::pc_camera::note_play_frame();
    if (flow_game_mode_bit2()) game_set_pause2(0);
    game_play_mode2();
    gowc::render::g_video.mode = u32(gowc::render::g_video.mode) & ~0x40u;   // (0x82268c; was a separate stub)
    if (!u32(g_00577e48) && f32(g_00577e18) > 0.0f) {   // (the float at 0x53ae94)
        const f32 a = f32(g_00577e18) - f32(g_0056baec);
        g_00577e18 = a;
        fade_colour_set2(g_00577e0c[0], g_00577e0c[1], g_00577e0c[2], a);
        return;
    }
    stats_timers_tick2(g_0057796c, f32(g_0056bafc) * f32(g_0056baf0));
    const u32 held = *reinterpret_cast<const be<u32>*>(g_00822544 + 0x28);   // pad 0: held, held before
    const u32 changed = held ^ u32(*reinterpret_cast<const be<u32>*>(g_00822544 + 0x2c));
    const u32 pressed = held & changed;
    const u32 released = changed & ~held;
    if (pressed & 0x100) g_00577e64 = 1;
    if (pressed & 0x800) g_00577e68 = 1;
    bool menu = u32(g_00577e48) != 0;
    const bool start_down = u32(g_00577e64) != 0;
    if (!menu && start_down && !u32(g_00577e68) && (released & 0x100)) menu = true;
    if (!menu && platform::g_sysutil->pads_intercepted != 0) menu = true;   // (0x6b8720)
    if (menu) {
        game_menu_hud_off2();
        u32 page = 3;
        if (!u32(g_00576830)) page = u32(g_00576834) ? 2u : 1u;
        game = ptr<u8>(u32(g_005761f4));
        *reinterpret_cast<be<u32>*>(game + 0x364) = page;
        game_prompts_redraw2(addr_of(game));
        g_00577e64 = 0;
        g_00577de8 = 0xc;
        g_00577e68 = 0;
    } else if (u32(g_00577e68) && !start_down && (released & 0x800)) {
        game_menu_hud_off2();
        game = ptr<u8>(u32(g_005761f4));
        auto& w22c = *reinterpret_cast<be<u32>*>(game + 0x22c);
        if (u32(w22c) && !(u32(*reinterpret_cast<be<u32>*>(game + 0x3c0)) & 2)) w22c = 0u;
        *reinterpret_cast<be<u32>*>(game + 0x368) = 1u;
        game_prompts_redraw2(addr_of(game));
        g_00577e64 = 0;
        g_00577de8 = 0xd;
        g_00577e68 = 0;
    } else {
        if (released & 0x100) g_00577e64 = 0;
        if (released & 0x800) g_00577e68 = 0;
        if (game_prompt_take_request2() == 0) game_prompt_show_queued2();
    }
    if (u32(g_00577e20)) g_007f0790 = 1;
}

// @gow2 000b5838  GOW1 game_set_pause 0xa3268 without the deflicker and the lights: the world paused / resumed for
// a mode (0 playing, 1 and 2 menus over the game, 3 the front end), the sound groups faded with it
void game_set_pause2(s32 mode) {
    const u32 menu = word(addr_of(g_00577c30), 0);   // the pause menu's state (flow +0)
    auto& registry = *ptr<u8>(u32(g_00821fc8));
    auto pause_asked = [&] { *reinterpret_cast<be<u32>*>(&registry + 0x30) = 1; };
    auto resume_asked = [&] { *reinterpret_cast<be<u32>*>(&registry + 0x34) = 1; };
    void* const player = ptr<void>(u32(g_0058b930));
    switch (mode) {
    case 0:
        if (menu == 0) {
            if (u32(g_008223e4) != 0) {
                resume_asked();
                music_player_set_mix2(1.0f, player, 0);
            }
        } else if (u32(g_008223e4) == 0) {
            pause_asked();
        }
        if (menu != 0)
            snd::sound_groups_fade2(1, 1);
        else if (s32(g_00577de8) == 0xf)
            snd::sound_groups_fade2(1, 0x7ebf);
        else if (s32(media::g_movie.stage) != 0xb)   // (0x822f74) playing: the groups are left as they are
            snd::sound_groups_fade2(0, 0x7fff);
        level_system2().paused = 0;
        return;
    case 1:
        if (u32(g_008223e4) == 0) pause_asked();
        snd::sound_groups_fade2(1, 0x7ebf);
        return;
    case 2:
        if (u32(g_008223e4) != 0) return;
        pause_asked();
        snd::sound_groups_fade2(1, 0x7cbd);
        if (s32(g_00577de8) == 0xd) music_player_set_mix2(0.6f, player, 1);
        return;
    case 3:
        if (u32(g_008223e4) != 0) resume_asked();
        if (u32(g_00577dec) == 0) snd::sound_groups_fade2(1, 0x7fff);
        level_system2().paused = 0;
        return;
    default:
        return;
    }
}

// the first object on the flow's list at (+0xa0)->+0x360 (none: 0, as the PS3 code reads it anyway)
static u32 flow_first_listed2() {
    const u32 head = u32(*reinterpret_cast<be<u32>*>(g_00577c30 + 0xa0)) + 0x360;
    const u32 first = *ptr<be<u32>>(head);
    return first != head ? u32(*ptr<be<u32>>(first + 8)) : 0u;
}

void front_end_mode2();
void display_hold2(u32 v);

// @gow2 000b65f4  (GOW1 game_menu_hud_off) the HUD put away for a menu: the game's +0x398 / +0x39c cleared, +0x21c
// (kept at 0x577e04) set and +0x390 (kept at 0x577e08) cleared, the HUD taken down, the front end's mode, display bit
// 6 set and the display held
void game_menu_hud_off2() {
    u8* g = ptr<u8>(u32(g_005761f4));
    auto gw = [](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(ptr<u8>(u32(g_005761f4)) + off); };
    gw(0x398) = 0u;
    gw(0x39c) = 0u;
    g_00577e04 = u32(gw(0x21c));
    gw(0x21c) = 1u;
    g_00577e08 = u32(gw(0x390));
    gw(0x390) = 0u;
    game_hud_off2(g, 0);
    front_end_mode2();
    gowc::render::g_video.mode = u32(gowc::render::g_video.mode) | 0x40u;   // (0x82268c)
    display_hold2(1);
}

// @gow2 000b6568  the front end's mode: bit 4 of 0x82268c and bit 3 of the listed object's +0x100 cleared, the game
// view taken off the viewport list
void front_end_mode2() {
    gowc::render::g_video.mode = u32(gowc::render::g_video.mode) & ~0x10u;   // (0x82268c: g_video.mode)
    auto& w = *ptr<be<u32>>(flow_first_listed2() + 0x100);
    w = u32(w) & ~8u;
    game_view_unlist(ptr<GameView>(u32(g_007f2e44)));
}

// @gow2 000b6680  the game's mode: the same bits set, the game view put on the viewport list
void game_play_mode2() {
    gowc::render::g_video.mode = u32(gowc::render::g_video.mode) | 0x10u;
    auto& w = *ptr<be<u32>>(flow_first_listed2() + 0x100);
    w = u32(w) | 8u;
    game_view_list(ptr<GameView>(u32(g_007f2e44)));
}

// @gow2 000b8210  the game object's mode: 1 the front end (3), 0 the game (2); a change clears the object's mode
// words and applies it, then the mode's own set-up runs and bit 6 of 0x82268c is cleared
void game_mode_set2(u32 front_end) {
    const u32 g = u32(g_005761f4);
    const u32 mode = front_end ? 3u : 2u;
    auto at = [g](u32 off) -> be<u32>& { return *ptr<be<u32>>(g + off); };
    if (u32(at(0x1fe8)) != mode) {
        at(0x2018) = 0;
        at(0x304) = mode;
        for (u32 off = 0x1ff0; off <= 0x2014; off += 4) at(off) = 0;
        at(0x424) = 0;
        at(0x1fe8) = mode;
        game_prompts_redraw2(g);
    }
    if (front_end)
        front_end_mode2();
    else
        game_play_mode2();
    gowc::render::g_video.mode = u32(gowc::render::g_video.mode) & ~0x40u;
}

// @gow2 000b8334  state 10: the game paused in mode 2; unless the flow's +0x264 is set, the game mode (not the front
// end) and state 11 (play)
void game_flow_state10_frame2() {
    game_set_pause2(2);
    if (*reinterpret_cast<be<u32>*>(g_00577c30 + 0x264) != 0u) return;
    game_mode_set2(0);
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 0xbu;
}

// @gow2 000b5fc0  (near GOW1 0xa2db8) the flow's +0x1c0 cleared and the fade's alpha (+0x1e8) 1.1, the music stopped
// over 1 s; then state 6 (the fade out)
void game_flow_quit_to_fade2() {
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1c0) = 0u;
    *reinterpret_cast<be<f32>*>(g_00577c30 + 0x1e8) = 1.1f;
    music_stop_all2(ptr<void>(u32(g_0058b930)), 1.0f);
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 6u;
}

// @gow2 000b5b70  the flow's state 19 (a save point's save screen): the world paused (mode 1). With a save point's
// level in, a start asked (+0x1c8) clears the status for the save kind (+0x1d0), then the save screen (0xbc364) runs;
// once it ends (-1 left: +0x1c8 set and the page cleared) a 10-frame count (+0x1cc), then: left, the game's +0x390 0,
// +0x380 the kind, its prompts drawn, +0x394 0 and state 0x11; saved, the buttons pointed back, stat 1 counted, +0x1c4 1
// and state 0x14. Checked against the asm.
void game_flow_save_frame2() {
    game_set_pause2(1);
    be<s32>& count = *reinterpret_cast<be<s32>*>(g_00577c30 + 0x1cc);
    be<u32>& asked = *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1c8);
    const s32 kind = s32(*reinterpret_cast<be<s32>*>(g_00577c30 + 0x1d0));
    u8* g = ptr<u8>(u32(g_005761f4));
    const s32 n = count;
    if (n == 0) {
        if (u32(g_00576670) == 0) return;
        if (u32(asked) != 0) {
            save_status_reset_for2(kind);
            asked = 0u;
        }
        const s32 r = save_screen_step2();
        if (r == 0) return;
        asked = r == -1 ? 1u : 0u;
        if (r == -1) {
            *reinterpret_cast<be<u32>*>(g + 0x38c) = 0u;
            game_prompts_redraw2(addr_of(g));
        }
        count = 10;
        return;
    }
    count = n - 1;
    if (n - 1 != 0) return;
    if (u32(asked) != 0) {
        *reinterpret_cast<be<u32>*>(g + 0x390) = 0u;
        *reinterpret_cast<be<s32>*>(g + 0x380) = kind;
        game_prompts_redraw2(addr_of(g));
        *reinterpret_cast<be<u32>*>(g + 0x394) = 0u;
        *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 0x11u;
        return;
    }
    game_button_targets_all2(g);
    count = 10;
    stat_add2(1, 1);
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1c4) = 1u;
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 0x14u;
}

// @gow2 000b6fd4  (GOW1 game_flow_save's place) a save point asked for, kind `kind`, while playing (states 0xb, 0xf
// and 0x10): the prompts dropped, the kind kept (+0x1d0; kinds 2..4 first score the level, 0xb53d8), the game's
// +0x390 0, +0x380 the kind, its prompts drawn, +0x394 0, the front end's mode; with 0x57678c set the player taken into
// the record of the difficulty (0xbae58); then state 0x11. Checked against the asm.
void game_flow_save_ask2(s32 kind) {
    const u32 st = *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8);
    if (st != 0xb && st != 0xf && st != 0x10) return;
    game_hud_drop2();
    *reinterpret_cast<be<s32>*>(g_00577c30 + 0x1d0) = kind;
    if (u32(kind - 2) <= 2) level_rating_set2();
    u8* g = ptr<u8>(u32(g_005761f4));
    *reinterpret_cast<be<u32>*>(g + 0x390) = 0u;
    *reinterpret_cast<be<s32>*>(g + 0x380) = s32(*reinterpret_cast<be<s32>*>(g_00577c30 + 0x1d0));
    game_prompts_redraw2(addr_of(g));
    *reinterpret_cast<be<u32>*>(g + 0x394) = 0u;
    front_end_mode2();
    if (u32(g_0057678c) != 0) save_player_to_record2(s32(s16(u16(g_005434a0))));
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 0x11u;
}

// @gow2 000b71d4  (GOW1 0xa3954's death branch) the hero's death (kind 1) or a level's end, while playing (state 0xb):
// the prompts dropped, the game's +0x390 / +0x394 0, 0x5436a0 +0x68 -1; not a death: the game's +0x158 raised to the
// next level (+0x29c + 1, at most 7) unless already past it, the level row filled (0xb48ec) and the hero kept in the
// save record (0x8c814); then the flow's +0x220 and the game's +0x374 the kind, the prompts drawn, the front end's
// mode, +0x1cc 0 and state 0xf. Checked against the asm.
void game_flow_death_start2(s32 kind) {
    if (*reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) != 0xbu) return;
    game_hud_drop2();
    u8* g = ptr<u8>(u32(g_005761f4));
    *reinterpret_cast<be<u32>*>(g + 0x390) = 0u;
    *reinterpret_cast<be<u32>*>(g + 0x394) = 0u;
    *reinterpret_cast<be<s32>*>(g_005436a0 + 0x68) = -1;
    if (kind != 1) {
        const s32 cur = *reinterpret_cast<be<s32>*>(g + 0x29c);
        be<s32>& top = *reinterpret_cast<be<s32>*>(g + 0x158);
        if (!(s32(top) > cur)) top = cur + 1 > 7 ? 7 : cur + 1;
        flow_level_row_fill2();
        if (const u32 pl = u32(g_00577968)) save_hero_to_record2(ptr<u8>(pl));
    }
    *reinterpret_cast<be<s32>*>(g_00577c30 + 0x220) = kind;
    *reinterpret_cast<be<s32>*>(g + 0x374) = kind;
    game_prompts_redraw2(addr_of(g));
    front_end_mode2();
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1cc) = 0u;
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 0xfu;
}

// @gow2 000b66f4  the flow's state 2: the world unpaused; the save check (0xbb9c0) runs until it ends, then a 10-frame
// count (+0x1cc); at its end the page cleared (game +0x38c 0, prompts drawn again), the game's mode, its +0x394 0 and
// state 3 (the menu). Checked against the asm.
void game_flow_save_check_frame2() {
    game_set_pause2(0);
    be<s32>& count = *reinterpret_cast<be<s32>*>(g_00577c30 + 0x1cc);
    const s32 n = count;
    if (n == 0) {
        if (save_shell_check2() != 0) count = 10;
        return;
    }
    count = n - 1;
    if (n - 1 != 0) return;
    u8* g = ptr<u8>(u32(g_005761f4));
    *reinterpret_cast<be<u32>*>(g + 0x38c) = 0u;
    game_prompts_redraw2(addr_of(g));
    game_play_mode2();
    *reinterpret_cast<be<u32>*>(g + 0x394) = 0u;
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 3u;
}

// @gow2 000b60ec  the flow's state 5 (the load screen): the world unpaused, the screen's step run; loaded: the flow's
// +0x1ec 1 and the quit to the fade (state 6); left: state 7. Checked against the asm.
void game_flow_load_frame2() {
    game_set_pause2(0);
    const s32 r = load_screen_step2();
    if (r == 0) return;
    if (r == 1) {
        *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1ec) = 1u;
        game_flow_quit_to_fade2();
        return;
    }
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 7u;
}

// @gow2 00040bf0  the levels dropped for the shell: the player's actor let go, the queued level work cleared, both
// level slots unloaded (when loaded), the shell level loaded
void shell_load2() {
    if (const u32 actor = u32(g_00577968)) hero_reset2(ptr<u8>(actor));
    level_load_cancel_except2(nullptr, nullptr);
    level_zone_load2(nullptr, 0);
    LevelSystem2& l = level_system2();
    if (u32(l.levels[0]->flags) & kSlot2Started) level_post2(kLvl2Activate, 0, 0, nullptr);
    if (u32(l.levels[1]->flags) & kSlot2Started) level_post2(kLvl2Activate, 1, 0, nullptr);
    level_post2(kLvl2LoadShell, 0, 0, nullptr);
    l.shell_loaded = 0;
}

// @gow2 00032084  the game object's prompt sound stopped (+0x1fd8) and its four prompt bytes cleared
void game_prompt_sounds_stop2(u32 game) {
    engine::c26_obj_stop2(ptr<u8>(u32(*ptr<be<u32>>(game + 0x1fd8))));
    g_005753f8[0xd88] = 0;
    g_005753f8[0xd28] = 0;
    g_005753f8[0xd48] = 0;
    g_005753f8[0xd68] = 0;
}

// @gow2 000b8904  the front end started (flow state 1): the front end's mode, the shell loaded, the start level's
// name taken from GBL_Global, the flow's words cleared, the music stopped at once
void front_end_start2() {
    g_007f0790 = 0;
    g_00577e20 = 0;
    game_mode_set2(1);
    shell_load2();
    const u32 rel = u32(g_00576790) + 0x408;
    const u32 off = *ptr<be<u32>>(rel);
    std::strcpy(reinterpret_cast<char*>(g_005436a0 + 0x50), ptr<const char>(off ? rel + off : 0));
    g_00577e94 = 1;
    if (s32(*reinterpret_cast<be<s32>*>(g_0058c6d0)) > 0) g_00575198 = 1;
    g_00577ea0 = 0;
    g_00577e54 = 0;
    g_00576830 = 0;
    g_00576834 = 0;
    g_0057678c = 0;
    g_00577e5c = 0;
    g_00577ce0 = 0;
    g_00577cdc = 0;
    g_00577e98 = 0;
    *reinterpret_cast<be<u32>*>(g_00577c30) = 0;
    music_statics_clear2();
    flow_bytes_reset2();
    prompts_reset2();
    rage_counters_clear();
    if (const u32 r = u32(g_follow_vols2.state)) *ptr<be<u16>>(r + 2) = 1;   // the follow camera told to reset
    music_stop_all2(ptr<void>(u32(g_0058b930)), 0.0f);
    game_prompt_sounds_stop2(u32(g_005761f4));
    g_00577de8 = 1;
}

// @gow2 0010bf7c  (GOW1 viewports_set_far 0x6376c, the same View offsets) The_Viewport's (and The_Viewport2's, when
// there is one) far plane set (+0x38c) and marked dirty (+0x3a0)
void viewports_set_far2(f32 far_plane) {
    auto* v = static_cast<u8*>(engine::find_named("The_Viewport"));
    *reinterpret_cast<be<f32>*>(v + 0x38c) = far_plane;
    *reinterpret_cast<be<u32>*>(v + 0x3a0) = 1u;
    if (auto* v2 = static_cast<u8*>(engine::find_named("The_Viewport2"))) {
        *reinterpret_cast<be<u32>*>(v2 + 0x3a0) = 1u;
        *reinterpret_cast<be<f32>*>(v2 + 0x38c) = far_plane;
    }
}

// (PC test aid, not PS3 code: GOWC_START_LEVEL=<name> (up to 15 chars, e.g. pega10) replaces the
// GBL_Global start level (+0x408) for the shell's preload and the new game, to test later levels without the route)
static void start_level_override2(char* start) {
    const char* sl = std::getenv("GOWC_START_LEVEL");
    if (!sl || !*sl || std::strlen(sl) >= 16) return;
    std::fprintf(stderr, "start: level %s instead of %s\n", sl, start);
    std::strcpy(start, sl);
}

// @gow2 000b67cc  state 1 (GOW1 game_flow_shell_frame 0xa61a0, rewritten): the front end paused in; once the shell
// is loaded: the areas unloaded, the hero's items dropped and the player thawed with its stats new, the unlock words
// cleared, the HUD page stopped, the shell entered, the save point loaded again, the far plane pushed out, the start
// level (GBL_Global +0x408) loaded beside the shell. The first time with a save notice waiting: the save check
// (state 2); else the play mode, black, the menu (state 3)
void game_flow_shell_frame2() {
    game_set_pause2(3);
    if (u32(level_system2().shell_loaded) == 0) return;
    level_areas_unload2();
    hero_items_drop2();
    player_entity_thaw2(nullptr);
    hero_stats_start2(ptr<u8>(u32(g_00577968)));
    for (auto* g : {&g_0057676c, &g_00576770, &g_00576774, &g_00576778, &g_0057677c, &g_00576780, &g_00576784})
        *g = 0u;
    actor_sleep_tree2(ptr<u8>(word(u32(g_00577968), 4)));
    game_hud_page_stop2();
    level_shell_enter2();
    level_savept_reload2();
    g_00577df0 = 1;
    gowc::render::g_video.mode = u32(gowc::render::g_video.mode) | 0x20u;
    g_00577e28 = 0;
    gowc::harness::gow2_clear_level_load_flags();   // PC harness (no PS3 counterpart): clear any stale menu level_load flags
    viewports_set_far2(-10000.0f);   // TOC 0x53af30
    g_00577ce0 = 0;
    const u32 rel = u32(g_00576790) + 0x408;
    const u32 off = *ptr<be<u32>>(rel);
    char* start = reinterpret_cast<char*>(g_005436a0 + 0x50);
    std::strcpy(start, ptr<const char>(off ? rel + off : 0));
    start_level_override2(start);
    level_load_with_shell2(start);
    snd::sound_groups_fade2(0, 0x7fff);
    auto& first = *reinterpret_cast<be<u32>*>(g_005436a0 + 0x64);
    if (u32(first) && (u32(g_00578170) || u32(g_00578174))) {
        save_check_restart2();
        g_00577dfc = 0;
        g_00577de8 = 2;
    } else {
        game_play_mode2();
        fade_colour_set2(0.0f, 0.0f, 0.0f, 1.0f);   // TOC 0x53ae94, 0x53ae8c
        g_00577e18 = 1.0f;
        *ptr<be<u32>>(u32(g_005761f4) + 0x394) = 0u;
        g_00577de8 = 3;
    }
    first = 0u;
}

// @gow2 000b8a40  flow state 8: the front end's pause and the fade held while the hero asked for loads; then the
// front end (nothing to go on from), the checkpoint, or the start level
void game_flow_hero_wait_frame2() {
    game_set_pause2(3);
    fade_colour_set2(g_00577e0c[0], g_00577e0c[1], g_00577e0c[2], 1.0f);
    const HeroSlot* hero = level_system2().hero.get();
    if (!(u32(hero->flags) & kSlot2Loaded)) return;
    if (s32(hero->index) != s32(*reinterpret_cast<be<s32>*>(g_00543448 + 0x48))) return;
    if (u32(g_00577e1c) == 0 && u32(g_00577e28) == 0) {
        front_end_start2();
        return;
    }
    game_hud_page_start2();
    g_00577e8c = 1;
    if (u32(g_00577e1c) != 0)
        checkpoint_restart2();
    else
        game_levels_start2(reinterpret_cast<const char*>(g_005436a0 + 0x50), nullptr, 0);
    level_start2(u32(g_00577e1c) == 0 ? 1u : 0u, 1);
    // PC harness (no PS3 counterpart): clear g_00577e28 once a harness menu level_load has launched so later
    // state-9 entries (checkpoint_reload) do not re-run story_flags_set_all2/rage_counters_clear (game_flow2.cpp:1243)
    // and death does not suppress the easy-mode offer (game_flow2.cpp:1845). PS3 uses of g_00577e28 are untouched.
    if (gowc::harness::gow2_consume_menu_level_load()) g_00577e28 = 0u;
}

// @gow2 000b5f10  state 7: the game unpaused, the game object's +0x38c cleared and its prompts redrawn, +0x394
// cleared; then state 3 (the main menu)
// @gow2 000b5d08  flow state 17: paused (mode 1); once the game's +0x394 is set: with +0x390 0 the buttons'
// targets reset (0x2f670) and the flow to state 20 (countdown 10, +0x1c4 = 1); with +0x390 1 the controls locked
// (1, 0) and, unless a save point's level is in: a hero holding the "ATT_Chains" aura puts it away (put away
// already: all put away, and the flow stays; else the aura released); then the save point reloaded and the flow
// to state 19 (+0x1c0 = 1, +0x1c8 = 1, +0x1cc / +0x1c4 = 0). Checked against the asm.
void game_flow_state17_frame2() {
    game_set_pause2(1);
    u8* g = ptr<u8>(u32(g_005761f4));
    auto fw = [](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(g_00577c30 + off); };
    if (*reinterpret_cast<be<u32>*>(g + 0x394) == 0u) return;
    const u32 kind = *reinterpret_cast<be<u32>*>(g + 0x390);
    if (kind == 0) {
        game_button_targets_all2(g);
        fw(0x1b8) = 0x14u;
        fw(0x1cc) = 0xau;
        fw(0x1c4) = 1u;
        return;
    }
    if (kind != 1) return;
    controls_lock_set2(1, 0);
    if (u32(g_00576670) == 0) {
        if (const u32 pl = u32(g_00577968)) {
            u8* a = engine::vcall<u8*>(ptr<u8>(word(pl, 4)), 14);
            if (aura_attached_to2(a, "ATT_Chains")) {
                if (!aura_put_away2(a)) {
                    aura_put_away_all2(a);
                    return;
                }
                aura_release2(a);
            }
        }
        level_savept_reload2();
        fw(0x1c0) = 1u;
        fw(0x1c8) = 1u;
        fw(0x1b8) = 0x13u;
    }
    fw(0x1cc) = 0u;
    fw(0x1c4) = 0u;
}

// @gow2 000b5e68  flow state 13: paused (mode 2); once the game's +0x39c is set, flow +0x1d4 / +0x1d8 go to the game's
// +0x21c / +0x390, the hero's state is read back (0x90290, with a player), the game's +0x344 = 1000, the prompts
// redrawn, the display hold off and the flow back to play (state 0xb). Checked against the asm.
void game_flow_restore_frame2() {
    game_set_pause2(2);
    u8* g = ptr<u8>(u32(g_005761f4));
    if (*reinterpret_cast<be<u32>*>(g + 0x39c) == 0u) return;
    *reinterpret_cast<be<u32>*>(g + 0x21c) = u32(*reinterpret_cast<be<u32>*>(g_00577c30 + 0x1d4));
    g = ptr<u8>(u32(g_005761f4));
    *reinterpret_cast<be<u32>*>(g + 0x390) = u32(*reinterpret_cast<be<u32>*>(g_00577c30 + 0x1d8));
    if (const u32 pl = u32(g_00577968)) hero_state_restore2(ptr<u8>(pl));
    g = ptr<u8>(u32(g_005761f4));
    *reinterpret_cast<be<u32>*>(g + 0x344) = 1000u;
    game_prompts_redraw2(addr_of(g));
    display_hold2(0);
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 0xbu;
}

void game_flow_state7_frame2() {
    game_set_pause2(0);
    u8* g = ptr<u8>(u32(g_005761f4));
    *reinterpret_cast<be<u32>*>(g + 0x38c) = 0u;
    game_prompts_redraw2(addr_of(g));
    g = ptr<u8>(u32(g_005761f4));
    *reinterpret_cast<be<u32>*>(g + 0x394) = 0u;
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1b8) = 3u;
}

// @gow2 000b5a64  flow state 20: paused (mode 1), the world's pause word (0x576744) and flow +0x1c0 cleared. Without
// +0x1c4: a countdown (+0x1cc) runs down; at 0 the game's +0x380 is cleared and +0x344 set to 1000 (each with a prompt
// redraw) and the flow goes back to play (state 0xb). With +0x1c4, once the save point is the start one: +0x1c4
// cleared (unless +0x1c8, the game's +0x38c cleared and the prompts redrawn first). Checked against the asm.
void game_flow_state20_frame2() {
    game_set_pause2(1);
    auto fw = [](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(g_00577c30 + off); };
    auto gw = [](u32 off) -> be<u32>& { return *ptr<be<u32>>(u32(g_005761f4) + off); };
    level_system2().paused = 0;
    fw(0x1c0) = 0u;
    if (u32(fw(0x1c4)) == 0) {
        const u32 left = fw(0x1cc);
        if (left != 0) {
            fw(0x1cc) = left - 1;
            return;
        }
        gw(0x380) = 0u;
        game_prompts_redraw2(u32(g_005761f4));
        gw(0x344) = 1000u;
        game_prompts_redraw2(u32(g_005761f4));
        fw(0x1b8) = 0xbu;
        return;
    }
    if (!save_point_is_start2()) return;
    if (u32(fw(0x1c8)) == 0) {
        gw(0x38c) = 0u;
        game_prompts_redraw2(u32(g_005761f4));
    }
    fw(0x1c4) = 0u;
}

void save_hero_to_record2(u8* player);   // 0x8c814 (save2.cpp)
void game_hud_drop2();                   // 0xb46dc (below)
void game_hud_drop2();                   // 0xb46dc (below)

// @gow2 000b7120  the restart started (only while playing, state 0xb): the HUD taken down, the game's +0x390 / +0x394
// cleared and +0x378 set (prompts redrawn), the front end's mode, flow +0x1cc cleared, the hero state saved into its
// record when there is a player; then state 0x10. Checked against the asm.
void game_flow_restart_start2() {
    if (s32(g_00577de8) != 0xb) return;
    game_hud_drop2();
    *ptr<be<u32>>(u32(g_005761f4) + 0x390) = 0u;
    *ptr<be<u32>>(u32(g_005761f4) + 0x394) = 0u;
    *ptr<be<u32>>(u32(g_005761f4) + 0x378) = 1u;
    game_prompts_redraw2(u32(g_005761f4));
    front_end_mode2();
    *reinterpret_cast<be<u32>*>(g_00577c30 + 0x1cc) = 0u;
    if (const u32 pl = g_00577968) save_hero_to_record2(ptr<u8>(pl));
    g_00577de8 = 0x10;
}

// @gow2 000b7d70  (GOW2 only) a level name with a random variant: the name (at most 15 characters) copied to flow
// +0x248, its sixth character made '1'..'3', a different digit than last time (+0x258). Checked against the asm.
// @lib gow2 00372eec strncpy
const char* level_name_variant2(const char* name) {
    char* buf = reinterpret_cast<char*>(g_00577c30 + 0x248);
    std::strncpy(buf, name, 0xf);
    buf[0xf] = 0;
    auto& last = *reinterpret_cast<be<s32>*>(g_00577c30 + 0x258);
    s32 r;
    do {
        r = s32(std::fmaf(engine::rng_next(&engine::g_rng), 3.0f, 1.0f));
    } while (r == s32(last) || r <= 0 || r > 3);
    last = r;
    buf[5] = char(r + '0');
    return buf;
}

// @gow2 000b84f4  flow state 6, the fade out: unpaused (mode 0), the flow's colour made black and its alpha (+0x1e8)
// counted down by the frame's step, the screen faded to 1 - alpha; once it is down the shell is left and the game
// goes on from the checkpoint (+0x1ec: the HUD page started, +0x25c set, the checkpoint restarted, the level
// started (0, 1)) or the flow starts over (hero 0). Checked against the asm.
void game_flow_fade_out_frame2() {
    game_set_pause2(0);
    const f32 a = f32(g_00577e18) - f32(g_0056baec);
    g_00577e0c[0] = 0.0f;
    g_00577e0c[1] = 0.0f;
    g_00577e0c[2] = 0.0f;
    g_00577e18 = a;
    fade_colour_set2(0.0f, 0.0f, 0.0f, 1.0f - a);   // TOC 0x53ae94, 0x53ae8c
    if (!(f32(g_00577e18) <= 0.0f)) return;
    level_shell_leave2();
    if (u32(g_00577e1c) == 0) {
        game_flow_start2(0);
        return;
    }
    game_hud_page_start2();
    g_00577e8c = 1;
    checkpoint_restart2();
    level_start2(0, 1);
}

// @gow2 000b94ec  (GOW1 game_flow_level_in_frame 0xa577c) state 9, the level comes in: the world paused for the front
// end until the player's creature stands in it (+0x170 above 0) at the hero's start save point and the waits (+0x26c
// while the creature's flag 8, +0x1cc) are over; meanwhile the fade is held (+0x1bc), the start level's entities
// thawed once (+0x25c, not when going on from the checkpoint) and a new game's story flags reset (+0x1f8). Then a
// checkpoint is kept (+0x268, the level start's argument), the sound groups fade in and the game plays (state 0xb);
// with a pending mode change (+0x224 / +0x22c) the game object's mode is made 2 first (controls on), one more frame.
void game_flow_level_in_frame2() {
    game_set_pause2(3);
    if (u32(g_00577e94) != 0) return;
    if (u32(g_00577968) == 0) return;
    if (u32(g_00577dec) != 0) {
        g_00577e18 = 1.0f;
        fade_colour_set2(g_00577e0c[0], g_00577e0c[1], g_00577e0c[2], 1.0f);
    }
    if (u32(g_00577e8c) != 0) {
        if (u32(g_00577e1c) == 0) player_entity_thaw2(reinterpret_cast<const char*>(g_005436a0 + 0x50));
        g_00577e8c = 0;
        return;
    }
    if (u32(g_00577e28) != 0 && u32(g_00577e54) == 0 && u32(g_00577e5c) == 0) {
        story_flags_set_all2(ptr<u8>(u32(g_00577968)));
        rage_counters_clear();
    }
    g_00577e70 = 1;
    u8* cr = ptr<u8>(word(u32(g_00577968), 4));
    if (f32(*reinterpret_cast<be<f32>*>(cr + 0x170)) <= 0.0f) return;
    if (save_point_is_start2() == 0) return;
    if (u32(g_00577e9c) != 0 && (word(addr_of(cr), 0x168) & 8) != 0) {
        g_00577e9c = u32(g_00577e9c) - 1;
        return;
    }
    if (u32(g_00577dfc) != 0) {
        g_00577dfc = u32(g_00577dfc) - 1;
        return;
    }
    g_00577e70 = 0;
    if (u32(g_00577e98) != 0) {
        g_00577e98 = 0;
        if (u32(g_00577dec) != 0) play_time_clear2();
        // (PC test option GOWC_NO_CHECKPOINT=1 / harness var no_checkpoint: skip the checkpoint save; off by default)
        if (!g_var_no_checkpoint) {
            checkpoint_save2();
            extern bool g_gowc_start_save2;   // (save_stream2.cpp; PC test aid, n1)
            g_gowc_start_save2 = true;
        }
    }
    if (u32(g_00577e1c) != 0) g_00577e1c = 0;
    snd::sound_groups_fade2(0, 0x7fff);
    g_00577dec = 0;
    if (u32(g_00577e54) == 0 && u32(g_00577e5c) == 0) {
        game_mode_set2(0);
        g_00577de8 = 0xb;
        return;
    }
    const u32 g = u32(g_005761f4);
    auto at = [g](u32 off) -> be<u32>& { return *ptr<be<u32>>(g + off); };
    if (s32(u32(at(0x304))) == -1 && u32(at(0x1fe8)) == 2) {
        g_00577de8 = 0xb;
        return;
    }
    controls_lock_set2(0, 1);
    if (u32(at(0x1fe8)) != 2) {
        at(0x2018) = 0;
        at(0x304) = 2;
        for (u32 off = 0x1ff0; off <= 0x2014; off += 4) at(off) = 0;
        at(0x424) = 0;
        at(0x1fe8) = 2;
        game_prompts_redraw2(g);
    }
    g_00577dfc = 1;
}

// @gow2 000b422c  1: the save point's level (item slot 0) is the hero's start: loaded, started (bit 8), and its argument is
// the hero state's +0x89 with, when the GBL_Global start entry of the hero's number (+0xc0 list, 0x24 bytes each)
// has bit 2 at +0x20, the number in the top half
u32 save_point_is_start2() {
    const u32 list_at = u32(g_00576790) + 0xc0;
    const s32 off = s32(*ptr<be<u32>>(list_at));
    const u32 data = off != 0 ? list_at + u32(off >> 12) : 0u;
    const s32 idx = s32(level_system2().hero->index);
    const u32 entry = data + u32(idx) * 0x24;
    u32 key = 0;
    if (*ptr<u8>(entry + 0x20) & 2) key = u32(idx) << 16;
    key |= g_005775b8[0x89];
    const NamedSlot2* sp = level_system2().items[0].get();
    const u32 bits = sp->flags;
    if (!(bits & kSlot2Loaded) || s32(key) != s32(sp->arg)) return 0;
    return (bits >> 3) & 1;
}

// @gow2 000b8380  (GOW1 game_flow_level_start's place) a level start: the first control lock on; with `front_end` the
// game object in the front end mode (game_mode_set2(1)); without it the game object's mode 1 (applied when it
// changes) and, unless the flow's +0x1bc is set, the front end's mode bits. Then flow state 9 with +0x264 = 1,
// +0x268 = arg, +0x26c = 60, and the flow's counter (+0x1cc) at 16
void level_start2(u32 arg, u32 front_end) {
    controls_lock_set2(1, 0);
    if (front_end != 0) {
        game_mode_set2(1);
    } else {
        const u32 g = u32(g_005761f4);
        auto at = [g](u32 off) -> be<u32>& { return *ptr<be<u32>>(g + off); };
        if (u32(at(0x1fe8)) != 1) {
            at(0x2018) = 0;
            at(0x304) = 1;
            for (u32 off = 0x1ff0; off <= 0x2014; off += 4) at(off) = 0;
            at(0x424) = 0;
            at(0x1fe8) = 1;
            game_prompts_redraw2(g);
        }
        if (u32(g_00577dec) == 0) front_end_mode2();
    }
    g_00577de8 = 9;
    g_00577e94 = 1;
    g_00577e98 = arg;
    g_00577e9c = 0x3c;
    g_00577dfc = 0x10;
}

// @gow2 000b85e0  state 4, the new game (GOW1 game_flow_new_game_frame 0xa51b0, rewritten): unpaused, the fade black
// and clear. While the flow's counter (+0x1cc) is 0: once the hero is in (its number the one asked for) the start
// level is loaded with the shell beside it (+0x25c set); once that level's slot has started (+0x260) the shell page
// goes, the HUD page comes and the counter is 2. When the counter runs out (two frames later) and the level start
// flag (0x5752c0) is set and the save point is the hero's start, the level starts (front end off) and its slot
// becomes the active one; otherwise the counter is 2 again.
void game_flow_new_game_frame2() {
    game_set_pause2(0);
    const f32 z = 0.0f;
    g_00577e0c[2] = z;
    g_00577e0c[1] = z;
    g_00577e0c[0] = z;
    fade_colour_set2(z, z, z, 1.0f);
    const s32 n = s32(u32(g_00577dfc));
    if (n != 0) {
        const s32 left = n - 1;
        g_00577dfc = u32(left);
        if (left != 0) return;
        if (u32(g_005752c0) != 0 && save_point_is_start2() != 0) {
            g_00577dec = 1;
            level_start2(1, 0);
            const s32 slot = level_slot_find2(reinterpret_cast<const char*>(g_005436a0 + 0x50));
            level_slot_switch2(slot);
            g_00577e94 = u32(left);   // (0)
            return;
        }
        g_00577dfc = 2;
        return;
    }
    if (u32(g_00577e8c) != 0) {
        if (u32(g_00577e90) == 0) {
            const s32 slot = level_slot_find2(reinterpret_cast<const char*>(g_005436a0 + 0x50));
            if (slot < 0 || !(u32(level_system2().levels[slot]->flags) & kSlot2Started)) return;
            g_00577e90 = 1;
        }
    } else {
        const HeroSlot* hero = level_system2().hero.get();
        if ((u32(hero->flags) & kSlot2Loaded) && s32(hero->index) == s32(*reinterpret_cast<be<s32>*>(g_00543448 + 0x48))) {
            g_00577e90 = 0;
            g_00577e8c = 1;
            const u32 rel = u32(g_00576790) + 0x408;
            const u32 off = *ptr<be<u32>>(rel);
            char* start = reinterpret_cast<char*>(g_005436a0 + 0x50);
            std::strcpy(start, ptr<const char>(off ? rel + off : 0));
            start_level_override2(start);
            level_load_with_shell2(start);
        }
        if (u32(g_00577e90) == 0) return;
    }
    level_shell_leave2();
    game_hud_page_start2();
    g_00577dfc = 2;
}

// @gow2 000b7e24  state 3, the main menu (GOW1 game_flow_menu_frame 0xa67f4, rewritten): while the fade's alpha
// (+0x1e8) is above 0 it falls by the frame step and the fade is black at that alpha; then the second pad's codes
// (0x8b044410: every unlock; 0x24840410: +0x1f0 toggled), the pause off and the video's option bit 0x40 cleared.
// A level asked for (+0x1f8, e.g. a bonus) starts at once (the RNG seeded from the video frame, the start level's
// name, difficulty 1). Else, once the game object's menu is done (+0x394): 1 a new game at the chosen difficulty
// (+0x220; hero +0x224 or 1) with the difficulty's bonus bits, state 4; 2 a load once a save point's level is in,
// state 5.
void game_flow_menu_frame2() {
    if (!(f32(g_00577e18) <= 0.0f)) {
        const f32 a = f32(g_00577e18) - f32(g_0056baec);
        g_00577e18 = a;
        fade_colour_set2(0.0f, 0.0f, 0.0f, a);
        return;
    }
    auto at = [](u8* b, u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(b + off); };
    if (media::pad_code_entered(g_008225c0, 0x8b044410u)) {
        save_unlocks_set2(0xffffffffu);
        at(g_00822544, 0xb0) = 0;
        at(g_00822544, 0xac) = 0;
    }
    if (media::pad_code_entered(g_008225c0, 0x24840410u)) {
        g_00577e20 = u32(g_00577e20) == 0 ? 1u : 0u;
        at(g_00822544, 0xb0) = 0;
        at(g_00822544, 0xac) = 0;
    }
    game_set_pause2(0);
    const u32 asked = g_00577e28;
    render::g_video.mode = u32(render::g_video.mode) & ~0x40u;
    if (asked != 0) {
        engine::rng_seed(&engine::g_rng, u32(render::g_video.frame) * 0x25);
        char* start = reinterpret_cast<char*>(g_005436a0 + 0x50);
        if (u32(g_00576830) != 0) std::strcpy(start, level_name_variant2(ptr<const char>(u32(g_00577e28))));
        else std::strcpy(start, ptr<const char>(u32(g_00577e28)));
        const u32 g = g_005761f4;
        at(ptr<u8>(g), 0x20c) = u32(g_00576834);
        at(ptr<u8>(u32(g_005761f4)), 0x224) = 0;
        at(ptr<u8>(u32(g_005761f4)), 0x220) = 1;
        g_005434a0 = 1;
        at(ptr<u8>(u32(g_005761f4)), 0x3c0) = 0;
        g_00577e24 = 1;
        g_00577e5c = u32(g_00576834);
        g_00577e54 = u32(g_00576830);
        game_flow_quit_to_fade2();
        return;
    }
    u8* g = ptr<u8>(u32(g_005761f4));
    if (u32(at(g, 0x394)) == 0) return;   // the menu is not done
    at(g, 0x1d8) = 0;
    g = ptr<u8>(u32(g_005761f4));
    s32 choice = s32(u32(at(g, 0x390)));
    // (PC test aid GOWC_NO_LOAD=1 / harness var no_load, not PS3 code: takes a Load pick as New Game)
    if (choice == 2 && g_var_no_load) choice = 1;
    if (choice == 2) {
        if (u32(g_00576670) == 0) return;
        save_status_reset_for_load2();
        g_00577de8 = 5;
        return;
    }
    if (choice != 1) return;
    g_00577e8c = 0;
    g_00577e90 = 0;
    g_005434a0 = u16(u32(at(g, 0x220)));
    // PC feature (request #87, platform/pc_assist.h): the costume PC Settings chose (r_hero10..16), also outside
    // the bonus menu; kept in Costume_Choice as the bonus menu's choice is
    if (const int c = platform::pc_assist::costume()) at(g, 0x224) = u32(9 + c);
    s32 hero = s32(u32(at(g, 0x224)));
    if (hero == 0) hero = 1;
    hero_load2(hero);
    const s32 diff = s16(u16(g_005434a0));
    g_00577e24 = 1;
    g_00577df0 = 0;
    g_00576788 = 0;
    const u32 bits = g_00578158;
    // the bonus bits of this difficulty and those above it (0: bit 1 too)
    switch (diff) {
    case 0: g_00576788 = bits & 1; [[fallthrough]];
    case 1: g_00576788 = u32(g_00576788) | (bits & 2); [[fallthrough]];
    case 2: g_00576788 = u32(g_00576788) | (bits & 4); [[fallthrough]];
    case 3: g_00576788 = u32(g_00576788) | (bits & 8); break;
    default: break;
    }
    g = ptr<u8>(u32(g_005761f4));
    u32 on = 0;
    bool test = true;
    if (s32(u32(at(g, 0x3c0))) == 3) {
        if (u32(g_00576788) != 0 || diff == 3) {
            at(g, 0x3c0) = 0;
        } else if (diff == 2) {
            at(g, 0x3c0) = u32(diff);
        } else {
            g_0057678c = u32(at(g, 0x228));
            test = false;
        }
    }
    if (test) {
        g = ptr<u8>(u32(g_005761f4));
        g_0057678c = u32(at(g, 0x228));
        if (u32(g_00576788) != 0 && u32(at(g, 0x228)) != 0) on = 1;
    }
    at(g, 0x20c) = on;
    g_00577de8 = 4;
}

// @gow2 00267bc4  the display mode marked changed, with v kept at 0x7f0c40
void display_hold2(u32 v) {
    g_0056b914 = 1;
    g_007f0c40 = v;
}

// @gow2 000b3eb8  the listed object's +0x100 bit 3 (set: the game's mode, game_play_mode2)
u32 flow_game_mode_bit2() { return *ptr<be<u32>>(flow_first_listed2() + 0x100) & 8u; }

// @gow2 000b69e4  GOW1 pad_removed_frame 0xa3d50: the pad-removed pause (in states 2..7, or in the front end with the
// game object's mode word -1): when pad 0 is gone (status not 7) four frames after the last change the game pauses
// (the game object's +0x388 1, its prompts redrawn, the display held; from the game's mode it goes to the front
// end's, remembered at flow +0x210); once it is back, six frames later the pause ends (unless the disc's pause,
// flow +0x208 / +0x20c, holds it) and the mode is put back. Nonzero: the frame was taken.
u32 pad_removed_frame2() {
    // the flow's words (GOW1 flow +0x70..+0x88): separate globals here
    auto word = [](u32 off) -> be<u32>& {
        switch (off) {
        case 0x1fc: return g_00577e2c;
        case 0x200: return g_00577e30;
        case 0x204: return g_00577e34;
        case 0x208: return g_00577e38;
        case 0x20c: return g_00577e3c;
        case 0x210: return g_00577e40;
        case 0x214: return g_00577e44;
        default: return g_00577e48;   // 0x218
        }
    };
    auto gw = [](u32 off) -> be<u32>& { return *ptr<be<u32>>(u32(g_005761f4) + off); };
    if (!(u32(s32(g_00577de8) - 2) <= 5)) {
        if (s32(u32(gw(0x304))) != -1) return 0;
        if (u32(gw(0x1fe8)) != 2) return 0;
    }
    const s32 status = *reinterpret_cast<const be<s32>*>(g_00822544 + 8);
    const s32 now = s32(gowc::render::g_video.frame);
    const u32 gone_0 = status == 0 ? 1u : 0u;
    const u32 not_7 = (status ^ 7) != 0 ? 1u : 0u;
    const u32 held = u32(word(0x1fc));
    if (u32(word(0x214)) != 0 || held != 0) {
        const u32 gone = gone_0 | not_7;
        if (gone != 0 || !(now - 4 > s32(u32(word(0x200))))) return 1;
        gw(0x388) = gone;
        game_prompts_redraw2(u32(g_005761f4));
        word(0x204) = 6;
        if (u32(word(0x208)) == 0 && u32(word(0x20c)) == 0) {
            if (u32(word(0x210)) != 0) game_play_mode2();
            else front_end_mode2();
            word(0x1fc) = 0;
            word(0x214) = 0;
            if (u32(word(0x208)) == 0 && u32(word(0x20c)) == 0) {
                game_set_pause2(0);
                word(0x218) = 1;
                gw(0x21c) = 1;
            }
        } else {
            word(0x1fc) = 0;
            word(0x214) = 0;
        }
        word(0x200) = u32(now);
        return 1;
    }
    if ((gone_0 | not_7) != 0 && now - 4 > s32(u32(word(0x200)))) {
        game_set_pause2(1);
        display_hold2(1);
        gw(0x388) = 1;
        game_prompts_redraw2(u32(g_005761f4));
        game_hud_off2(ptr<u8>(u32(g_005761f4)), 0);
        gw(0x21c) = held;
        if (u32(word(0x208)) == 0 && u32(word(0x20c)) == 0) {
            word(0x210) = flow_game_mode_bit2();
            front_end_mode2();
        }
        word(0x200) = u32(now);
        word(0x214) = gone_0;
        word(0x1fc) = not_7;
        return 1;
    }
    const u32 wait = word(0x204);
    if (wait == 0) return 0;
    word(0x204) = wait - 1;
    if (wait - 1 != 0) return 1;
    word(0x218) = 1;
    display_hold2(0);
    return 0;
}

// @gow2 000b6cb8  GOW1 disc_removed_frame 0xa3f90: the disc-removed pause (the pad's states): SMPD's disc state
// (+0x5ac of its mirrored state; GOW1 +0x54c) 2 pauses with the game object's +0x384 1 (flow +0x208), above 2 with
// 2 (flow +0x20c), four frames after the last change; back at 0 the pause ends unless the pad's holds it. Nonzero:
// the frame was taken.
u32 disc_removed_frame2() {
    auto gw = [](u32 off) -> be<u32>& { return *ptr<be<u32>>(u32(g_005761f4) + off); };
    if (!(u32(s32(g_00577de8) - 2) <= 5)) {
        if (s32(u32(gw(0x304))) != -1) return 0;
        if (u32(gw(0x1fe8)) != 2) return 0;
    }
    const s32 now = s32(gowc::render::g_video.frame);
    const u32 disc = *reinterpret_cast<const be<u32>*>(sound::g_smpd_shared.state_ptr.get() + 0x5ac);
    if (disc == 0) {
        if (u32(g_00577e38) == 0 && u32(g_00577e3c) == 0) return 0;
        if (!(now - 4 > s32(u32(g_00577e4c)))) return 0;
        gw(0x384) = 0;
        game_prompts_redraw2(u32(g_005761f4));
        if (u32(g_00577e44) == 0 && u32(g_00577e2c) == 0) {
            if (u32(g_00577e40) != 0) game_play_mode2();
            else front_end_mode2();
            g_00577e3c = 0;
            g_00577e38 = 0;
            if (u32(g_00577e44) == 0 && u32(g_00577e2c) == 0) {
                game_set_pause2(0);
                display_hold2(0);
                g_00577e48 = 1;
                gw(0x21c) = 1;
            }
        } else {
            g_00577e3c = 0;
            g_00577e38 = 0;
        }
        g_00577e4c = u32(now);
        return 0;
    }
    if (disc == 1) return 0;
    const bool open = disc == 2;   // 2: +0x384 1 (flag +0x208), above: 2 (flag +0x20c)
    const u32 mine = open ? u32(g_00577e38) : u32(g_00577e3c);
    if (mine != 0 || !(now - 4 > s32(u32(g_00577e4c)))) return 1;
    game_set_pause2(1);
    display_hold2(1);
    gw(0x384) = open ? 1u : 2u;
    game_prompts_redraw2(u32(g_005761f4));
    game_hud_off2(ptr<u8>(u32(g_005761f4)), 0);
    gw(0x21c) = 0;
    if (u32(g_00577e44) == 0 && u32(g_00577e2c) == 0 && (open ? u32(g_00577e3c) : u32(g_00577e38)) == 0) {
        g_00577e40 = flow_game_mode_bit2();
        front_end_mode2();
    }
    g_00577e4c = u32(now);
    g_00577e38 = open ? 1u : 0u;
    g_00577e3c = open ? 0u : 1u;
    return 1;
}

// @gow2 000b9344  state 0xc, the pause menu's frame: the pad code (full unlocks, and a player's stats filled) as in
// play; the world kept paused; while the game's menu is up (+0x398) its +0x21c gets back the value kept when the menu
// opened (0x577e04), and the menu's choice (+0x390) is acted on: 0 (closed) the kept +0x390 (0x577e08) back, +0x344
// 1000, the prompts drawn again, the display let go and back to play (state 0xb); 1 continue from the checkpoint (the
// prompt count 0x577d8c cleared when the first play switch is on); 2 quit to the front end (+0x1d8 cleared); 3 back to
// play with the two play switches kept (0x577e5c / 0x577e54)
void game_flow_paused_frame2() {
    if (media::pad_code_entered(g_008225c0, 0x8b044410u)) {
        save_unlocks_set2(0xffffffffu);
        if (const u32 pl = g_00577968) hero_stats_fill2(ptr<u8>(pl), 1u);
    }
    game_set_pause2(1);
    auto gw = [](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(ptr<u8>(u32(g_005761f4)) + off); };
    if (u32(gw(0x398)) == 0) return;
    gw(0x21c) = u32(g_00577e04);
    const s32 choice = s32(u32(gw(0x390)));
    if (choice == 1) {
        if (u32(g_00576830) != 0) g_00577d8c = 0;
        game_flow_continue2();
    } else if (choice == 2) {
        gw(0x1d8) = 0u;
        game_flow_quit2();
    } else if (choice == 3) {
        g_00577de8 = 0xb;
        g_00577e5c = u32(g_00576834);
        g_00577e54 = u32(g_00576830);
    } else if (choice == 0) {
        gw(0x390) = u32(g_00577e08);
        gw(0x344) = 1000u;
        game_prompts_redraw2(u32(g_005761f4));
        display_hold2(0);
        g_00577de8 = 0xb;
    }
}

// @gow2 000b97a0  GOW1 game_flow_frame 0xa6948
void game_flow_frame2() {
    g_00577e48 = 0;
    if (const u32 page = game_object_find2(u32(g_005761f4), ptr<const char>(u32(level_system2()._488)))) {
        if (s32(*ptr<be<s32>>(u32(*ptr<be<u32>>(page + 0xdc)) + 0xc84)) > 1) {
            const u32 pad = pad_removed_frame2();
            if ((pad | disc_removed_frame2()) != 0) return;
        }
    }
    // PC feature: in play (0xb) or a menu over it (paused 0xc, 0xd): exact flow state for Start / Select swap,
    // Circle-back, presets, and safe photo-mode entry/abort (platform/pc_camera.h)
    {
        const s32 st = s32(g_00577de8);
        const bool in_play = st == 0xb;
        const bool movie = s32(media::g_movie.stage) != 0;
        const u8* game_obj = ptr<u8>(u32(g_005761f4));
        const bool popup = game_obj && (u32(*reinterpret_cast<const be<u32>*>(game_obj + 0x1fa4)) != 0 ||
                                        u32(*reinterpret_cast<const be<u32>*>(game_obj + 0x1fa0)) != 0);
        const bool dying = u32(g_00577e54) != 0 || u32(g_00577e58) != 0 || u32(g_00577e5c) != 0 || u32(g_00577e60) != 0;
        const bool fading = !u32(g_00577e48) && f32(g_00577e18) > 0.0f;
        const LevelSystem2& ls = level_system2();
        const bool can_photo = in_play && !movie && !popup && !dying && !fading && u32(ls.command) == 0 && s32(ls.count) == 0;
        platform::pc_camera::note_flow(st >= 0xb && st <= 0xd, in_play, can_photo);
    }
    if (s32(g_00577de8) == 0xc) {
        game_flow_paused_frame2();
        return;
    }
    if (s32(g_00577de8) == 0xb && u32(g_00577e24) != 0) {
        play_time_clear2();
        g_00577e24 = 0;
    } else {
        play_time_add2(g_0056baec);
    }
    const u32 state = u32(s32(g_00577de8));
    if (state > 0x14) return;
    if (void (*f)() = kStateFrame2[state]) f();
}

// @gow2 000b9ab8  GOW1 game_update 0xa6b84 (always 0): the music, the current level's manager told (slot 0x40), the
// flow's frame, the world's slot 0x44
u32 game_update2() {
    music_frame2(ptr<void>(u32(g_0058b930)));
    auto* level = reinterpret_cast<engine::ObjClass*>(level_perm_or_innermost2());
    engine::ObjClass* m = engine::obj_class_of(&level->hdr);
    m->vt->slot_40(m, &level->hdr);
    game_flow_frame2();
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
    return 0;
}

// @gow2 000b46dc  (GOW1 game_hud_drop 0xa2cac) the in-game prompts (answered to the scripts) and the whole HUD taken down
void game_hud_drop2() {
    game_prompt_drop2(ptr<u8>(u32(g_005761f4)), 1);
    game_hud_off2(ptr<u8>(u32(g_005761f4)), 1);
}

// @gow2 000b7b20  (GOW1 game_flow_to_death 0xa2e04) the flow to the death state (0xe), only while playing (0xb): the
// HUD goes, the music stops (0.5 s) and mixes to set 1 (3 s), the controls unlock, the game's +0x390 cleared and its
// death screen (+0x370) up, the prompts redrawn, +0x394 cleared, the front end's mode
void game_flow_to_death2() {
    if (s32(g_00577de8) != 0xb) return;
    game_hud_drop2();
    music_stop_all2(ptr<void>(u32(g_0058b930)), 0.5f);   // TOC 0x53aeb8
    music_player_set_mix2(3.0f, ptr<void>(u32(g_0058b930)), 1);   // TOC 0x53aefc
    controls_lock_set2(0, 1);
    auto gw = [](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(ptr<u8>(u32(g_005761f4)) + off); };
    gw(0x390) = 0u;
    gw(0x370) = 1u;
    game_prompts_redraw2(u32(g_005761f4));
    gw(0x394) = 0u;
    front_end_mode2();
    g_00577de8 = 0xe;
}

// @gow2 000b4690  (GOW1 game_death_fade 0xa2c58) the death fade: the flow's +0x160 set to the fade length (0x5436a0),
// the "TWRP_DeathEffect" fade record started
void game_death_fade2() {
    *reinterpret_cast<be<f32>*>(g_00577c30 + 0x160) = f32(*reinterpret_cast<be<f32>*>(g_005436a0));
    render::fade_start2(static_cast<const u8*>(engine::find_named2("TWRP_DeathEffect", nullptr)));
}

// @gow2 000b6014  (GOW1 game_flow_death 0xa475c) the hero died (only while playing, state 0xb): the HUD down, a
// death counted (statistic 0), the music faded out (0.5 s) and its mix 1 over 3 s, the death screen's words (+0x390
// 0, +0x36c 1, +0x394 0), the fade, state 0xe
void game_flow_death2() {
    if (s32(g_00577de8) != 0xb) return;
    game_hud_drop2();
    stat_add2(0, 1);
    music_stop_all2(ptr<void>(u32(g_0058b930)), 0.5f);
    music_player_set_mix2(3.0f, ptr<void>(u32(g_0058b930)), 1);
    u8* g = ptr<u8>(u32(g_005761f4));
    *reinterpret_cast<be<u32>*>(g + 0x390) = 0u;
    *reinterpret_cast<be<u32>*>(g + 0x36c) = 1u;
    game_prompts_redraw2(addr_of(g));
    *ptr<be<u32>>(u32(g_005761f4) + 0x394) = 0u;
    game_death_fade2();
    g_00577de8 = 0xe;
}

namespace {
be<u32>& flow_w(u32 off) { return *reinterpret_cast<be<u32>*>(g_00577c30 + off); }
be<u32>& game_w(u32 off) { return *ptr<be<u32>>(u32(g_005761f4) + off); }
}  // namespace

// @gow2 000c9d2c  (the code of GOW1 ares_sky_set, storing to its own global) the continue word 0x54ecf8 set
void continue_word_set2(u32 v) { g_0054ecf8 = v; }

// @gow2 000b4538  (GOW1 death_timer_running 0xa2a6c) 1 while the death timer (flow +0x160) runs (> 0)
s32 death_timer_running2() { return f32(*reinterpret_cast<be<f32>*>(g_00577c30 + 0x160)) > 0.0f ? 1 : 0; }

// @gow2 000b455c  (GOW1 death_timer_tick 0xa2a90) the death timer counted down by the frame time; 1 when it is over
s32 death_timer_tick2() {
    be<f32>& t = *reinterpret_cast<be<f32>*>(g_00577c30 + 0x160);
    const f32 left = f32(t) - f32(g_0056baec);
    t = left;
    return left <= 0.0f ? 1 : 0;
}

// @gow2 000b65e4  (GOW1 death_timer_clear 0xa2a50) the death timer cleared (a word store), then the front end mode
void death_timer_clear2() {
    flow_w(0x160) = 0u;
    front_end_mode2();
}

// @gow2 0008cc10  (GOW1 player_death_offer 0x71aa0) on the two easier difficulties (1, 2) the easier mode is offered
// every GBL_Global +0x14'th death (the hero state +0x58 counts them): 1 then
s32 player_death_offer2(u32) {
    if (u32(u16(u16(g_005434a0) - 1)) > 1) return 0;
    const u32 deaths = *reinterpret_cast<be<u32>*>(g_005775b8 + 0x58);
    const s32 k = s8(*ptr<u8>(u32(g_00576790) + 0x14));
    const u32 r = deaths - (deaths / u32(k)) * u32(k);
    const s32 sr = s32(r);
    const s32 sgn = sr >> 31;
    const s32 abs_r = (sgn ^ sr) - sgn;
    return s32(u32(abs_r - 1) >> 31);
}

// @gow2 000b87f0  (GOW1 game_flow_continue 0xa52a8) continue from the checkpoint: the flow bytes, prompts, blood pools
// and in-game prompts reset, the continue word set (1 with the game's +0x3ac), the fade stopped and the fade colour
// put to the flow's colour with alpha 1 (also kept at +0x1e8), the music stopped, the prompt sounds stopped and
// "SND_MM_RESTART_YES" played; with the play switch 0x576830 the flow's +0xa4 / +0x180 cleared and +0x1f4 set; +0x1ec
// cleared, the checkpoint queued, the level start with the front end's interface
void game_flow_continue2() {
    flow_bytes_reset2();
    prompts_reset2();
    blood_pools_reset2();
    game_prompt_drop2(ptr<u8>(u32(g_005761f4)), 0);
    continue_word_set2(0);
    if (u32(game_w(0x3ac)) != 0) continue_word_set2(1);
    render::fade_stop2();
    const f32 one = 1.0f;
    *reinterpret_cast<be<f32>*>(g_00577c30 + 0x1e8) = one;
    fade_colour_set2(f32(*reinterpret_cast<be<f32>*>(g_00577c30 + 0x1dc)), f32(*reinterpret_cast<be<f32>*>(g_00577c30 + 0x1e0)),
                     f32(*reinterpret_cast<be<f32>*>(g_00577c30 + 0x1e4)), one);
    music_stop_all2(ptr<void>(u32(g_0058b930)), 0.0f);
    game_prompt_sounds_stop2(u32(g_005761f4));
    game_play_sound2(ptr<void>(u32(g_005761f4)), 0, "SND_MM_RESTART_YES");
    if (u32(g_00576830) != 0) {
        flow_w(0xa4) = 0u;
        flow_w(0x1f4) = 1u;
        flow_w(0x180) = 0u;
    }
    flow_w(0x1ec) = 0u;
    checkpoint_restart2();
    level_start2(0, 1);
}

// @gow2 000b8b80  quit to the front end from the death screen: the fade stopped, the front end started,
// "SND_MM_QUIT_YES" played
void game_flow_quit2() {
    render::fade_stop2();
    front_end_start2();
    game_play_sound2(ptr<void>(u32(g_005761f4)), 0, "SND_MM_QUIT_YES");
}

// @gow2 000b91a8  (GOW1 game_flow_death_frame 0xa5478) state 14, the hero died: while the death fade runs the world
// plays on; when it ends the death screen comes up (+0x36c 2, or 3 with the easier mode offered, not while the flow's
// +0x1f8 is set), its answer cleared. Then the world is paused until it is answered (+0x394): the music's mix 0 over
// 1 s, and by the choice (+0x390) 0 continue, 2 continue with the flow's +0x270 set, 1 quit to the front end (+0x1d8
// cleared), 3 back to play (state 0xb, the play switches into the flow's +0x224 / +0x22c)
void game_flow_death_frame2() {
    const s32 running = death_timer_running2();
    if (running != 0) {
        game_set_pause2(0);
        if (death_timer_tick2() == 0) return;
        u32 screen = 2;
        if (u32(flow_w(0x1f8)) == 0) {
            if (const u32 pl = u32(g_00577968); pl && player_death_offer2(pl) != 0) screen = 3;
        }
        game_w(0x390) = 0u;
        game_w(0x36c) = screen;
        game_prompts_redraw2(u32(g_005761f4));
        game_w(0x394) = 0u;
        death_timer_clear2();
        return;
    }
    game_set_pause2(1);
    if (u32(game_w(0x394)) == 0) return;
    music_player_set_mix2(1.0f, ptr<void>(u32(g_0058b930)), 0);
    const s32 choice = s32(u32(game_w(0x390)));
    if (choice == 1) {
        flow_w(0x1d8) = u32(running);
        game_flow_quit2();
        return;
    }
    if (choice == 2) {
        flow_w(0x270) = 1u;
    } else if (choice == 3) {
        g_00577de8 = 0xb;
        flow_w(0x224) = u32(g_00576830);
        flow_w(0x22c) = u32(g_00576834);
        return;
    } else if (choice != 0) {
        return;
    }
    game_flow_continue2();
}

void flow_level_results2();             // 0xb5028 (save2.cpp)
void script_start_reset2(u32 v);        // 0x1a04c (vslots_b173.cpp)
}  // namespace gowc::game
namespace gowc::engine { void c13_global_parts_release2(); }   // 0x28eacc (c13_frame2.cpp)
namespace gowc::game {

// @gow2 000b6308  the level's restart from its results: the player's stats new (when there is one), the music words
// cleared, the flow's +0x15c / +0x180 / +0xa4 0 and +0x1f4 1, the flow bytes and prompts reset, the blood pools
// reset, the game's prompt dropped, the continue word 0 (1 with the game's +0x3ac), the global C13 parts let go.
// Checked against the asm.
void game_flow_level_restart2() {
    if (const u32 pl = u32(g_00577968)) hero_stats_start2(ptr<u8>(pl));
    music_statics_clear2();
    flow_w(0x15c) = 0u;
    flow_w(0x1f4) = 1u;
    flow_w(0x180) = 0u;
    flow_w(0xa4) = 0u;
    flow_bytes_reset2();
    prompts_reset2();
    blood_pools_reset2();
    game_prompt_drop2(ptr<u8>(u32(g_005761f4)), 0);
    continue_word_set2(0);
    if (game_w(0x3ac) != 0u) continue_word_set2(1);
    engine::c13_global_parts_release2();
}

// @gow2 000b8f14  the flow's state 15 (a level's results page): the front end's mode first when the game mode bit is
// set; control lock 0 on, the world unpaused, bit 6 of 0x82268c cleared. A count (+0x1cc) running: at its end black
// (the flow colour +0x1dc..+0x1e8 0, 0, 0, 1 and the fade), the script start word 0, and the level "Cmbt<n>1" (n the
// game's +0x29c) in a random variant started (0x40418, then 0xb8380 (1, 1)). Else the results filled once for this
// level (0xb5028; 0x5436a0 +0x68 the level done) and, with a choice made (game +0x394), by the choice (+0x390): 0 the
// next level (+0x29c + 1, at most 8) and 5 this one again (0xb6308, a 2-frame count); 6 a save point (flow +0x228 1,
// kind 5); 1 the music words cleared, flow +0x15c 0 and continue; 2 / 3 quit (game +0x1d8 0 / 1); 4 the page again
// (game +0x390 / +0x394 0, flow +0x220 1, +0x68 -1, game +0x374 1, prompts drawn). Checked against the asm.
void game_flow_results_frame2() {
    if (flow_game_mode_bit2()) front_end_mode2();
    controls_lock_set2(0, 1);
    game_set_pause2(0);
    gowc::render::g_video.mode = u32(gowc::render::g_video.mode) & ~0x40u;   // (0x82268c)
    be<s32>& count = *reinterpret_cast<be<s32>*>(g_00577c30 + 0x1cc);
    if (s32(count) != 0) {
        const s32 n = s32(count) - 1;
        count = n;
        if (n != 0) return;
        script_start_reset2(0);
        for (u32 off : {0x1dcu, 0x1e4u, 0x1e0u}) *reinterpret_cast<be<f32>*>(g_00577c30 + off) = 0.0f;
        *reinterpret_cast<be<f32>*>(g_00577c30 + 0x1e8) = 1.0f;
        fade_colour_set2(0.0f, 0.0f, 0.0f, 1.0f);
        char name[0x10] = {'C', 'm', 'b', 't', '1', '1', 0};
        name[4] = char(s32(game_w(0x29c)) + 0x30);
        game_levels_start2(level_name_variant2(name), nullptr, 0);
        level_start2(1, 1);
        return;
    }
    be<s32>& done = *reinterpret_cast<be<s32>*>(g_005436a0 + 0x68);
    if (s32(game_w(0x29c)) != s32(done)) {
        flow_level_results2();
        done = s32(game_w(0x29c));
    }
    if (game_w(0x394) == 0u) return;
    const u32 sel = game_w(0x390);
    switch (sel) {
    case 0:
        if (s32(game_w(0x29c)) <= 7) game_w(0x29c) = u32(s32(game_w(0x29c)) + 1);
        [[fallthrough]];
    case 5:
        game_flow_level_restart2();
        flow_w(0x1cc) = 2u;
        return;
    case 6:
        flow_w(0x228) = 1u;
        game_flow_save_ask2(5);
        return;
    case 1:
        music_statics_clear2();
        flow_w(0x15c) = 0u;
        game_flow_continue2();
        return;
    case 2:
    case 3:
        game_w(0x1d8) = sel == 3 ? 1u : 0u;
        game_flow_quit2();
        return;
    case 4: {
        game_w(0x390) = 0u;
        game_w(0x394) = 0u;
        flow_w(0x220) = 1u;
        done = -1;
        game_w(0x374) = 1u;
        game_prompts_redraw2(u32(g_005761f4));
        return;
    }
    default:
        return;
    }
}

s32 game_msg_number2(void*, s32 n);     // 0x303d8 (game_object2.cpp)
void game_alt_levels_pick2(u8* g);      // 0x3062c (game_object2.cpp)

// @gow2 000b8bc0  the flow's state 16 (the alternative levels' page, "Free<n>1"): the world paused (mode 1). A count
// (+0x1cc) running: at its end the script start word 1, the level's restart (0xb6308), black (flow colour 0, 0, 0, 1
// and the fade), the level "Free<k>1" started: k the game's +0x2b0, else a random 1..3 other than the last (flow
// +0x274); the game's +0x2a0 / +0x2a4 / +0x2a8 into 0x57676c / 0x576770 / 0x576774 and +0x2ac the difficulty; then
// 0xb8380 (1, 1). Else each of the three choices' messages (game +0x2c4 / +0x2d4 / +0x2e4) changed since last seen
// (0x5436a0 +0x6c / +0x70 / +0x74) gives its number (0x303d8) to +0x2bc.. and +0x2b8.. (that number, 1 for 0); with
// a choice made (+0x394), by +0x390: 0 the picks (0x3062c) and a 2-frame count; 2 / 3 quit (game +0x1d8 0 / 1); 6 a
// save point (flow +0x230 1, kind 6). Checked against the asm.
void game_flow_alt_frame2() {
    game_set_pause2(1);
    be<s32>& count = *reinterpret_cast<be<s32>*>(g_00577c30 + 0x1cc);
    if (s32(count) != 0) {
        const s32 n = s32(count) - 1;
        count = n;
        if (n != 0) return;
        script_start_reset2(1);
        game_flow_level_restart2();
        for (u32 off : {0x1e4u, 0x1e0u, 0x1dcu}) *reinterpret_cast<be<f32>*>(g_00577c30 + off) = 0.0f;
        *reinterpret_cast<be<f32>*>(g_00577c30 + 0x1e8) = 1.0f;
        fade_colour_set2(0.0f, 0.0f, 0.0f, 1.0f);
        char name[0x10] = {'F', 'r', 'e', 'e', '1', '1', 0};
        const s32 k = s32(game_w(0x2b0));
        if (k != 0) {
            name[5] = char(k + 0x30);
        } else {
            be<s32>& last = *reinterpret_cast<be<s32>*>(g_00577c30 + 0x274);
            s32 r;
            do {
                r = s32(std::fmaf(engine::rng_next(&engine::g_rng), 3.0f, 1.0f));   // (0x53aefc 3, 0x53ae8c 1)
            } while (s32(last) == r || r <= 0 || r > 3);
            last = r;
            name[5] = char(r + 0x30);
        }
        game_levels_start2(name, nullptr, 0);
        g_0057676c = u32(game_w(0x2a0));
        g_00576770 = u32(game_w(0x2a4));
        g_00576774 = u32(game_w(0x2a8));
        g_005434a0 = u16(u32(game_w(0x2ac)));
        level_start2(1, 1);
        return;
    }
    for (u32 k = 0; k < 3; ++k) {
        be<s32>& seen = *reinterpret_cast<be<s32>*>(g_005436a0 + 0x6c + k * 4);
        const s32 msg = s32(game_w(0x2c4 + k * 0x10));
        if (s32(seen) == msg) continue;
        seen = msg;
        const s32 v = game_msg_number2(ptr<u8>(u32(g_005761f4)), msg);
        game_w(0x2bc + k * 0x10) = u32(v);
        game_w(0x2b8 + k * 0x10) = v == 0 ? 1u : u32(v);
    }
    if (game_w(0x394) == 0u) return;
    switch (s32(game_w(0x390))) {
    case 0:
        game_alt_levels_pick2(ptr<u8>(u32(g_005761f4)));
        flow_w(0x1cc) = 2u;
        return;
    case 2:
    case 3:
        game_w(0x1d8) = s32(game_w(0x390)) == 3 ? 1u : 0u;
        game_flow_quit2();
        return;
    case 6:
        flow_w(0x230) = 1u;
        game_flow_save_ask2(6);
        return;
    default:
        return;
    }
}

}  // namespace gowc::game
