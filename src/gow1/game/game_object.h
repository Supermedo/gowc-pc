// SuperMedo God of War Collection PC - decompiled GOW1: the game object (0x15b0 bytes, g_00539730, made by
// game_init): the interface variables the menus and HUD read by name, the message text, the button prompts.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/flash_player.h"
#include "gow1/engine/object.h"

namespace gowc::game {

// one named interface variable: a word of the game object the menus read and write by name
struct GameVar {
    bep<const char> name;    // 0x00 (0: a free slot)
    be<u32> type;            // 0x04 0 string, 1 float, 7 integer
    bep<be<u32>> value;      // 0x08 the game object's word
    be<u32> saved;           // 0x0c 1: kept in the save data(?)
    bep<void> on_change;     // 0x10 (PS3: an OPD; native: a function pointer)
    be<u32> _14;             // 0x14
};
GOWC_SIZE(GameVar, 0x18);

constexpr u32 kGameVarCount = 170;
constexpr u32 kGameVarSlots = 0xbf;

struct Game {
    engine::FlashVarSource src;       // 0x0000 vtable 0x4d1358: the movies' "PS2_" variables
    be<u32> vars[kGameVarCount];      // 0x0014 HealthMeter_Value .. Sound4
    GameVar var_slots[kGameVarSlots]; // 0x02bc hashed by name
    be<u32> _14a4[6];                 // 0x14a4 (zeroed with the options); [1] the first memory card
                                      //        button's target, [2..5] MemoryCard_Image1..4 (0x2f428)
    // the move list (ids 700..): eight lines around `pos` go to MoveName1..8 / MoveButtons1..8
    be<s32> move_base;                // 0x14bc first id - 700 of the list shown
    be<s32> move_pos;                 // 0x14c0 the line in the middle (line 4)
    be<s32> move_speed;               // 0x14c4 scroll speed (lines per s^2); 0: still
    be<s32> move_start;               // 0x14c8 line the scroll started from
    be<s32> move_count;               // 0x14cc lines in the list shown
    be<u32> move_count_a;             // 0x14d0 ids 700..779 with text
    be<u32> move_count_b;             // 0x14d4 ids 780..794 with text
    be<u32> move_first_0;             // 0x14d8 id 797 (line 0 when Blades_Level is 5)
    be<s32> move_n_0;                 // 0x14dc
    be<s32> move_n_h;                 // 0x14e0 id 798 (a locked "..H" move)
    be<u32> move_first_h;             // 0x14e4
    be<s32> move_n_locked;            // 0x14e8 id 799 (a locked move)
    be<u32> move_first_locked;        // 0x14ec
    be<u32> move_redraw;              // 0x14f0 1: redraw every update
    be<f32> move_time;                // 0x14f4 seconds since the scroll started
    // the bonus list (ids 900..999): BonusName1..8 / BonusLocked1..8, BonusDesc1..3
    be<s32> bonus_count;              // 0x14f8 ids 900..999 with text
    be<s32> bonus_pos;                // 0x14fc
    be<s32> bonus_speed;              // 0x1500
    be<s32> bonus_start;              // 0x1504
    be<u32> bonus_redraw;             // 0x1508
    be<f32> bonus_time;               // 0x150c
    bep<const char> bonus_code;       // 0x1510 the middle line's unlock code after its letter ("" when locked)
    be<u32> credits_step;             // 0x1514 the credits movies (1..11, 0: none)
    bep<const char> bonus_movie;      // 0x1518 a bonus movie to start
    be<u32> bonus_pending;            // 0x151c handed to 0x53b12c
    be<u32> _1520;                    // 0x1520
    be<u32> movie_playing;            // 0x1524 a bonus movie runs
    be<u32> _1528[12];                // 0x1528 menu/event words; [9] (0x154c): the "GenericPickUp" button
                                      //        of the first level movie (flash_button_find)
    bep<engine::FlashInst> prompts[3];   // 0x1558 the levels' flash instances (game_level_movie_start)
    bep<engine::Obj> body;            // 0x1564 a class 26 object
    be<u32> prompt_anim;              // 0x1568 the prompt animation playing
    be<s32> prompt;                   // 0x156c the prompt shown (-1: none)
    u8 _1570[0x30];
    be<u32> timer_shown;              // 0x15a0 the HUD timer is up (copied to Timer_Event)
    be<u32> hit_mode;                 // 0x15a4 the hit counter's mode shown (game_hit_counter)
    u8 _15a8[0x08];
};
GOWC_OFFSET(Game, var_slots, 0x2bc);
GOWC_OFFSET(Game, move_base, 0x14bc);
GOWC_OFFSET(Game, bonus_count, 0x14f8);
GOWC_OFFSET(Game, movie_playing, 0x1524);
GOWC_OFFSET(Game, prompts, 0x1558);
GOWC_OFFSET(Game, timer_shown, 0x15a0);
GOWC_SIZE(Game, 0x15b0);

// indices into Game::vars
constexpr u32 kVarTimerValue = 9;      // 0x038 Timer_Value (percent run)
constexpr u32 kVarTimerSeconds = 10;   // 0x03c Timer_Seconds
constexpr u32 kVarTimerEvent = 141;    // 0x248 Timer_Event

void game_set_prompt(Game* g, s32 which);   // 0x2ce18
void game_construct(Game* g);                // 0x2ff4c
u32 game_level_movie_start(Game* g, const char* level);   // 0x2ef10
void game_level_movie_stop(Game* g, const char* name);    // 0x2edf0
void game_hud_movie_stop();                                // 0x35b50
void game_shell_movie_stop();                              // 0x35b80
void game_shell_movie_start();                             // 0x35bb0
void game_memory_card_buttons_find(Game* g, const char* name);   // 0x2f428
void game_events_reset(Game* g);                           // 0x2c7f4
void game_prompts_redraw(Game* g);           // 0x2de10 the three prompt instances redraw
void game_move_list_update(Game* g, u32 reset);   // 0x2d894
void game_bonus_update(Game* g, u32 reset);       // 0x2e5cc
void game_frame_begin(Game* g);                  // 0x34cfc (the source's vtable slot 4)
s32 game_src_get(Game* g, const char* name, u32* type, const void** val);   // 0x2f5b0 (slot 0)
void game_play_sound(Game* g, u32 slot, const char* sound);   // 0x2e3b4
void game_hit_counter(Game* g, u32 mode, s32 value, s32 amount, s32 msg);   // 0x2de70
void game_hud_off(Game* g, u32 all);         // 0x2fa04 the HUD meters / prompt taken down
void game_flash_stop(Game* g);               // 0x2cfa0
void game_prompt_show(Game* g, s32 prompt, f32 time);   // 0x3468c
void game_prompt_drop(Game* g, u32 post);   // 0x34798
void game_hud_drop();                        // 0xa2cac game_flow.cpp
void game_flow_death();                      // 0xa475c game_flow.cpp state 0xe
void game_flow_save(u32 arg);                // 0xa4824 game_flow.cpp state 0xf
void prompt_set(u32 slot, s32 id);           // 0xa4240 game_start.cpp a HUD icon (-1: none)
void prompts_reset();                        // 0xa2f64 game_start.cpp
void checkpoint_reach(s32 id);               // 0xb6c7c game_start.cpp a save altar used

// the message text: "*id*" lines name the message that follows; "//" lines are comments
struct MsgIndexEntry {
    be<s16> id;          // 0x00 (0: the end)
    be<u16> msg;         // 0x02 first message of the id
};
GOWC_SIZE(MsgIndexEntry, 4);

// the game object's statics (one anchor, 0x539648)
struct GameStatics {
    be<u32> buttons_wait;            // 0x00 (0x539648) updates until EnableButtons comes back
    u8 _04[0x44];
    be<u32> msg_index_count;         // 0x48
    bep<MsgIndexEntry> msg_index;    // 0x4c 641 entries
    bep<bep<char>> msgs;             // 0x50 1600 message pointers into the text
    be<u32> hit_shown;               // 0x54 the hit counter up: 1 hits, 2 a combo
    u8 _58[0x10];
    char sounds[4][0x20];            // 0x68 the sound each menu sound slot plays ("SND_..."; Sound1..4)
    bep<Game> game;                  // 0xe8 (0x539730) the game object
    be<u32> credits_music;           // 0xec 1: the credits music plays (Bonus20)
    bep<char> text;                  // 0xf0 msgs_en.txt (after its 4-byte size)
    be<u32> text_owned;              // 0xf4 1: text was allocated
    be<u32> msg_count;               // 0xf8
};
GOWC_OFFSET(GameStatics, game, 0xe8);
GOWC_SIZE(GameStatics, 0xfc);
extern GameStatics g_game_statics;   // 0x539648

}  // namespace gowc::game
