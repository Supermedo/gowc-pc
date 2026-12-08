// SuperMedo God of War Collection PC - decompiled GOW1: the game object's construction (0x2ff4c): the named
// interface variables (a hash table of 0xbf slots over 170 words of the object), the message text, the
// progress counts and the options' change handlers.
#include "gow1/platform/media.h"
#include "gow1/game/actor.h"
#include "gow1/game/game_object.h"
#include "gow1/game/player.h"
#include "gow1/mem/heap.h"
#include "gow1/platform/trophy.h"
#include "gow1/render/video.h"
#include "gow1/engine/flash_player.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/game/script_entities.h"
#include "sdk/libc.h"

#include <cstdlib>
#include <cstring>

namespace gowc::game {
void movie_play(const char* name, s32 mode, u32 wait);   // script_start.cpp 0x1ef44
void game_set_menu_state(u32 v);   // 0xa2690 (game_flow.cpp)
struct FeedbackConfig { be<u32> vibration; be<f32> rumble_volume, shake_volume; };
extern FeedbackConfig g_feedback_config;   // 0x50e808 force_feedback.cpp
}

namespace gowc::game {
struct MusicPlayer;
MusicPlayer* music_player();   // behaviours.cpp (0x56085c)
void music_play(f32 fade, MusicPlayer* p, const char* track, u32 cross);   // 0xba1dc (behaviours.cpp)
void music_player_stop(MusicPlayer* p, f32 fade);   // behaviours.cpp (0xb9464)
void game_bonus_init(Game* g);
void game_options_load(Game* g);
void game_events_reset(Game* g);
// game/game_object_b.cpp: the variables' change handlers, the prompt page, the pickup line
void game_progressive_scan_changed(Game* g, GameVar* v);
void game_deflicker_changed(Game* g, GameVar* v);
void game_zone_choice_changed(Game* g, GameVar* v);
void game_sound_mode_changed(Game* g, GameVar* v);
void game_widescreen_changed(Game* g, GameVar* v);
void game_vibration_changed(Game* g, GameVar* v);
void game_volume_changed(Game* g, GameVar* v);
void game_drop_shadow_color_changed(Game* g, GameVar* v);
void game_drop_shadow_offset_changed(Game* g, GameVar* v);
void game_prompt_page_show(Game* g);                        // 0x34164
void game_pickup_line_show(f32 fade, Game* g, s32 which);   // 0x2df88
}

namespace gowc::game { gowc::u32 rumble_one_shot(gowc::s32 ref); }   // 0xb5700 (B)
extern "C" {
// construction steps
extern gowc::be<gowc::f32> g_0052b74c;       // the frame time
// the frame begin's state and calls
extern gowc::be<gowc::s32> g_00539768;        // the video frame of the last frame begin
extern gowc::be<gowc::s32> g_0053b080;        // the game flow state (0xb: playing, 0xd: move list, 3..5 bonus)
extern gowc::be<gowc::u32> g_0053b0dc, g_0053b0e0, g_0053b0e8, g_0053b0d4;   // menus / pauses up
extern gowc::be<gowc::u32> g_player_obj;        // the player object
extern gowc::u8 g_006d074c[];                 // the pads (platform/pad_state.cpp)
// the bonus menu's sounds, music and movies
extern gowc::u8 g_0053aaa4[];                 // +0x50: a flags word (bit 12: the 'G' moves hidden)
extern gowc::be<gowc::u32> g_0053b1bc;        // the bonus unlock flags
extern gowc::be<gowc::u32> g_0053b12c;
extern gowc::u8 g_00563a08[];                 // four floats
// the options' saved values
extern gowc::be<gowc::u32> g_00539c64, g_00539c68, g_00505054, g_0052b5c4;
extern gowc::u8 g_00505050[0x10];             // the difficulty (globgame_vars.cpp)
}

namespace gowc::engine {
s32 sound_volume(s32 which);   // 0x1b29ac
bool pc_option_get(const char* name, u32* type, const void** val);   // engine/pc_options.cpp (PC)
bool pc_option_set(const char* name, u32 type, const void* val);
}

namespace gowc::engine {
struct C26Obj;
void c26_obj_play(C26Obj* o, u32 sound);                   // 0x1af2f0 level_sets.cpp
void c26_obj_stop_sound(C26Obj* o, const ObjDef* sound);   // 0x1aea30
void c26_obj_stop_named(C26Obj* o, const char* name);      // 0x1aef8c
bool sound_loops(const ObjDef* sound);                     // 0x1b34fc
void* c24_named_find_or_make(const char* name);            // 0x1b35a4 c26_record.cpp
}  // namespace gowc::engine

namespace gowc::game {

s32 game_src_set(Game* g, const char* name, u32 type, const void* v);
void game_sound_var_changed(Game* g, GameVar* var);
void game_move_scroll(Game* g, s32 how);
void game_bonus_scroll(Game* g, s32 how);
void save_status_select(s32 card);   // effects_misc.cpp
void game_flow_menu_back();          // game_flow.cpp
char g_bonus_movie_name[8] = "BonusXX";   // @gow1 00505030 the bonus movie a pick starts (XX: its number)
s32 game_src_command(Game* g, const char* cmd, const char* arg, s32 id);
s32 game_src_result(Game* g, s32 id);
void game_destruct(Game* g);
void game_destroy(Game* g);

namespace {

using Slot = void (*)();
const Slot k_game_vt[] = {reinterpret_cast<Slot>(game_src_get), reinterpret_cast<Slot>(game_src_set),
                          reinterpret_cast<Slot>(game_src_command), reinterpret_cast<Slot>(game_src_result),
                          reinterpret_cast<Slot>(game_frame_begin), reinterpret_cast<Slot>(game_destruct),
                          reinterpret_cast<Slot>(game_destroy)};   // @gow1 004d1358

// one of the variables the constructor registers, in its order: the word's initial value goes in after
// its registration
struct GameVarInit {
    u8 type;             // 0 string, 1 float, 7 integer
    const char* name;
    u8 saved;
    s32 init;
    void (*on_change)();
};

const GameVarInit k_game_vars[kGameVarCount] = {
    {7, "HealthMeter_Value", 1, 0, nullptr},   // +0x014
    {7, "MagicMeter_Value", 1, 0, nullptr},   // +0x018
    {7, "EnemyMeter_Value1", 1, 0, nullptr},   // +0x01c
    {7, "EnemyMeter_Value2", 1, 0, nullptr},   // +0x020
    {7, "EnemyMeter_Value3", 1, 0, nullptr},   // +0x024
    {7, "EnemyState_Value1", 1, 0, nullptr},   // +0x028
    {7, "EnemyState_Value2", 1, 0, nullptr},   // +0x02c
    {7, "EnemyState_Value3", 1, 0, nullptr},   // +0x030
    {7, "CoolMeter_Value", 1, 100, nullptr},   // +0x034
    {7, "Timer_Value", 1, 0, nullptr},   // +0x038
    {7, "Timer_Seconds", 1, 0, nullptr},   // +0x03c
    {0, "Commend_Value", 1, 0, nullptr},   // +0x040
    {0, "TestString_Value", 1, 0, nullptr},   // +0x044
    {7, "HitCounter_Value", 1, 0, nullptr},   // +0x048
    {7, "Combo_Amount", 1, 0, nullptr},   // +0x04c
    {0, "Combo_Message", 1, 0, nullptr},   // +0x050
    {7, "HealthMeter_Level", 1, 0, nullptr},   // +0x054
    {7, "MagicMeter_Level", 1, 0, nullptr},   // +0x058
    {7, "MeterBarGrow", 1, 0, nullptr},   // +0x05c
    {7, "HealthShard_Count", 1, 0, nullptr},   // +0x060
    {7, "MagicShard_Count", 1, 0, nullptr},   // +0x064
    {7, "SirenPiece_Count", 1, 0, nullptr},   // +0x068
    {7, "Trident_Status", 1, 0, nullptr},   // +0x06c
    {7, "Lightning_Status", 1, 0, nullptr},   // +0x070
    {7, "Medusa_Status", 1, 0, nullptr},   // +0x074
    {7, "Thunderbolt_Status", 1, 0, nullptr},   // +0x078
    {7, "RaiseDead_Status", 1, 0, nullptr},   // +0x07c
    {7, "BerserkBlade_Status", 1, 0, nullptr},   // +0x080
    {0, "ZoneReport_Title", 1, 0, nullptr},   // +0x084
    {0, "MessageTemplate_Line1", 1, 0, nullptr},   // +0x088
    {0, "MessageTemplate_Line2", 1, 0, nullptr},   // +0x08c
    {0, "MessageTemplate_Line3", 1, 0, nullptr},   // +0x090
    {0, "MessageTemplate_Line4", 1, 0, nullptr},   // +0x094
    {0, "MessageTemplate_Line5", 1, 0, nullptr},   // +0x098
    {7, "MessageTemplate_Style", 1, 0, nullptr},   // +0x09c
    {0, "MenuTemplate_Line1", 1, 0, nullptr},   // +0x0a0
    {0, "MenuTemplate_Line2", 1, 0, nullptr},   // +0x0a4
    {0, "MenuTemplate_Line3", 1, 0, nullptr},   // +0x0a8
    {0, "MenuTemplate_Menu1", 1, 0, nullptr},   // +0x0ac
    {0, "MenuTemplate_Menu2", 1, 0, nullptr},   // +0x0b0
    {0, "MenuTemplate_Menu3", 1, 0, nullptr},   // +0x0b4
    {0, "MenuTemplate_Menu4", 1, 0, nullptr},   // +0x0b8
    {0, "MenuTemplate_Menu5", 1, 0, nullptr},   // +0x0bc
    {7, "PowerOrb_Capacity", 1, 300, nullptr},   // +0x0c0
    {7, "LightningOrb_Capacity", 1, 100, nullptr},   // +0x0c4
    {7, "MedusaOrb_Capacity", 1, 100, nullptr},   // +0x0c8
    {7, "ThunderboltOrb_Capacity", 1, 100, nullptr},   // +0x0cc
    {7, "RaiseDeadOrb_Capacity", 1, 100, nullptr},   // +0x0d0
    {7, "BerserkBladeOrb_Capacity", 1, 100, nullptr},   // +0x0d4
    {7, "BladesOrb_Capacity", 1, 100, nullptr},   // +0x0d8
    {7, "MemoryCard_CardSlot", 1, 1, nullptr},   // +0x0dc
    {0, "MemoryCard_Name1", 1, 0, nullptr},   // +0x0e0
    {0, "MemoryCard_Name2", 1, 0, nullptr},   // +0x0e4
    {0, "MemoryCard_Name3", 1, 0, nullptr},   // +0x0e8
    {0, "MemoryCard_Name4", 1, 0, nullptr},   // +0x0ec
    {0, "MemoryCard_Date1", 1, 0, nullptr},   // +0x0f0
    {0, "MemoryCard_Date2", 1, 0, nullptr},   // +0x0f4
    {0, "MemoryCard_Date3", 1, 0, nullptr},   // +0x0f8
    {0, "MemoryCard_Date4", 1, 0, nullptr},   // +0x0fc
    {0, "MemoryCard_PlayTime1", 1, 0, nullptr},   // +0x100
    {0, "MemoryCard_PlayTime2", 1, 0, nullptr},   // +0x104
    {0, "MemoryCard_PlayTime3", 1, 0, nullptr},   // +0x108
    {0, "MemoryCard_PlayTime4", 1, 0, nullptr},   // +0x10c
    {0, "BonusName1", 1, 0, nullptr},   // +0x110
    {0, "BonusName2", 1, 0, nullptr},   // +0x114
    {0, "BonusName3", 1, 0, nullptr},   // +0x118
    {0, "BonusName4", 1, 0, nullptr},   // +0x11c
    {0, "BonusName5", 1, 0, nullptr},   // +0x120
    {0, "BonusName6", 1, 0, nullptr},   // +0x124
    {0, "BonusName7", 1, 0, nullptr},   // +0x128
    {0, "BonusName8", 1, 0, nullptr},   // +0x12c
    {7, "BonusLocked1", 1, 0, nullptr},   // +0x130
    {7, "BonusLocked2", 1, 0, nullptr},   // +0x134
    {7, "BonusLocked3", 1, 0, nullptr},   // +0x138
    {7, "BonusLocked4", 1, 0, nullptr},   // +0x13c
    {7, "BonusLocked5", 1, 0, nullptr},   // +0x140
    {7, "BonusLocked6", 1, 0, nullptr},   // +0x144
    {7, "BonusLocked7", 1, 0, nullptr},   // +0x148
    {7, "BonusLocked8", 1, 0, nullptr},   // +0x14c
    {0, "BonusDesc1", 1, 0, nullptr},   // +0x150
    {0, "BonusDesc2", 1, 0, nullptr},   // +0x154
    {0, "BonusDesc3", 1, 0, nullptr},   // +0x158
    {0, "MoveName1", 1, 0, nullptr},   // +0x15c
    {0, "MoveName2", 1, 0, nullptr},   // +0x160
    {0, "MoveName3", 1, 0, nullptr},   // +0x164
    {0, "MoveName4", 1, 0, nullptr},   // +0x168
    {0, "MoveName5", 1, 0, nullptr},   // +0x16c
    {0, "MoveName6", 1, 0, nullptr},   // +0x170
    {0, "MoveName7", 1, 0, nullptr},   // +0x174
    {0, "MoveName8", 1, 0, nullptr},   // +0x178
    {0, "MoveButtons1", 1, 0, nullptr},   // +0x17c
    {0, "MoveButtons2", 1, 0, nullptr},   // +0x180
    {0, "MoveButtons3", 1, 0, nullptr},   // +0x184
    {0, "MoveButtons4", 1, 0, nullptr},   // +0x188
    {0, "MoveButtons5", 1, 0, nullptr},   // +0x18c
    {0, "MoveButtons6", 1, 0, nullptr},   // +0x190
    {0, "MoveButtons7", 1, 0, nullptr},   // +0x194
    {0, "MoveButtons8", 1, 0, nullptr},   // +0x198
    {0, "MoveDesc1", 1, 0, nullptr},   // +0x19c
    {0, "MoveDesc2", 1, 0, nullptr},   // +0x1a0
    {0, "MoveDesc3", 1, 0, nullptr},   // +0x1a4
    {7, "ShellStartState", 1, 0, nullptr},   // +0x1a8
    {7, "Costumes_Unlocked", 1, 0, nullptr},   // +0x1ac
    {7, "HardMode_Unlocked", 1, 0, nullptr},   // +0x1b0
    {0, "GameVersion", 1, 0, nullptr},   // +0x1b4
    {7, "EndGame", 1, 0, nullptr},   // +0x1b8
    {7, "EnableButtons", 0, 1, nullptr},   // +0x1bc
    {7, "Difficulty_Level", 0, 0, nullptr},   // +0x1c0
    {7, "Costume_Choice", 0, 0, nullptr},   // +0x1c4
    {7, "PowerUp_FirstTime", 0, 1, nullptr},   // +0x1c8
    {7, "Zone_Choice", 0, 0, reinterpret_cast<void (*)()>(gowc::game::game_zone_choice_changed)},   // +0x1cc
    {7, "PowerOrb_Count", 0, 0, nullptr},   // +0x1d0
    {7, "LightningOrb_Count", 0, 0, nullptr},   // +0x1d4
    {7, "MedusaOrb_Count", 0, 0, nullptr},   // +0x1d8
    {7, "ThunderboltOrb_Count", 0, 0, nullptr},   // +0x1dc
    {7, "RaiseDeadOrb_Count", 0, 0, nullptr},   // +0x1e0
    {7, "BerserkBladeOrb_Count", 0, 0, nullptr},   // +0x1e4
    {7, "BladesOrb_Count", 0, 0, nullptr},   // +0x1e8
    {7, "Lightning_Level", 0, 0, nullptr},   // +0x1ec
    {7, "Medusa_Level", 0, 0, nullptr},   // +0x1f0
    {7, "Thunderbolt_Level", 0, 0, nullptr},   // +0x1f4
    {7, "RaiseDead_Level", 0, 0, nullptr},   // +0x1f8
    {7, "BerserkBlade_Level", 0, 0, nullptr},   // +0x1fc
    {7, "Blades_Level", 0, 0, nullptr},   // +0x200
    {7, "MessageTemplate_Event", 0, -1, nullptr},   // +0x204
    {7, "MenuTemplate_Event", 0, -1, nullptr},   // +0x208
    {7, "InterfaceStyle_Event", 0, -1, nullptr},   // +0x20c
    {7, "MeterBar_Event", 0, -1, nullptr},   // +0x210
    {7, "HealthMeter_Event", 0, -1, nullptr},   // +0x214
    {7, "MagicMeter_Event", 0, -1, nullptr},   // +0x218
    {7, "PowerOrb_Event", 0, -1, nullptr},   // +0x21c
    {7, "HitCounter_Event", 0, -1, nullptr},   // +0x220
    {7, "PickUp_Event", 0, -1, nullptr},   // +0x224
    {7, "PickUpInfo_Event", 0, -1, nullptr},   // +0x228
    {7, "EnemyMeter_Event1", 0, -1, nullptr},   // +0x22c
    {7, "EnemyMeter_Event2", 0, -1, nullptr},   // +0x230
    {7, "EnemyMeter_Event3", 0, -1, nullptr},   // +0x234
    {7, "EnemyState_Event1", 0, -1, nullptr},   // +0x238
    {7, "EnemyState_Event2", 0, -1, nullptr},   // +0x23c
    {7, "EnemyState_Event3", 0, -1, nullptr},   // +0x240
    {7, "CoolMeter_Event", 0, -1, nullptr},   // +0x244
    {7, "Timer_Event", 0, -1, nullptr},   // +0x248
    {7, "Commend_Event", 0, -1, nullptr},   // +0x24c
    {7, "TestString_Event", 0, -1, nullptr},   // +0x250
    {7, "PauseMenu_Event", 0, -1, nullptr},   // +0x254
    {7, "PSMMenu_Event", 0, -1, nullptr},   // +0x258
    {7, "DeadMenu_Event", 0, -1, nullptr},   // +0x25c
    {7, "FailedMenu_Event", 0, -1, nullptr},   // +0x260
    {7, "ZoneReport_Event", 0, -1, nullptr},   // +0x264
    {7, "SaveGame_Event", 0, -1, nullptr},   // +0x268
    {7, "DiscRemoved_Event", 0, -1, nullptr},   // +0x26c
    {7, "PadRemoved_Event", 0, -1, nullptr},   // +0x270
    {7, "MemoryCard_Event", 0, -1, nullptr},   // +0x274
    {7, "Menu_Choice", 0, 0, nullptr},   // +0x278
    {7, "Done", 0, 0, nullptr},   // +0x27c
    {7, "PauseDone", 0, 0, nullptr},   // +0x280
    {7, "PSMDone", 0, 0, nullptr},   // +0x284
    {7, "DropShadowColor", 0, 0, reinterpret_cast<void (*)()>(gowc::game::game_drop_shadow_color_changed)},   // +0x288
    {1, "DropShadowOffset", 0, 0, reinterpret_cast<void (*)()>(gowc::game::game_drop_shadow_offset_changed)},   // +0x28c
    {7, "MusicVolume", 0, 10, reinterpret_cast<void (*)()>(gowc::game::game_volume_changed)},   // +0x290
    {7, "SoundVolume", 0, 10, reinterpret_cast<void (*)()>(gowc::game::game_volume_changed)},   // +0x294
    {7, "Vibration", 0, 1, reinterpret_cast<void (*)()>(gowc::game::game_vibration_changed)},   // +0x298
    {7, "WideScreen", 0, 0, reinterpret_cast<void (*)()>(gowc::game::game_widescreen_changed)},   // +0x29c
    {7, "ProgressiveScan", 0, 0, reinterpret_cast<void (*)()>(gowc::game::game_progressive_scan_changed)},   // +0x2a0
    {7, "DeFlicker", 0, 0, reinterpret_cast<void (*)()>(gowc::game::game_deflicker_changed)},   // +0x2a4
    {7, "SoundMode", 0, 0, reinterpret_cast<void (*)()>(gowc::game::game_sound_mode_changed)},   // +0x2a8
    {0, "Sound1", 0, 0, reinterpret_cast<void (*)()>(game_sound_var_changed)},   // +0x2ac
    {0, "Sound2", 0, 0, reinterpret_cast<void (*)()>(game_sound_var_changed)},   // +0x2b0
    {0, "Sound3", 0, 0, reinterpret_cast<void (*)()>(game_sound_var_changed)},   // +0x2b4
    {0, "Sound4", 0, 0, reinterpret_cast<void (*)()>(game_sound_var_changed)},   // +0x2b8
};

be<u32>& var_at(Game* g, u32 off) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + off); }

const char k_no_text[] = "";        // 0x47bd10
const char k_code_locked[] = "L";   // 0x47bd08 a bonus without text: always locked
constexpr u32 kEnableButtons = 0x1bc;

// the credits movies (Bonus20), one per step
const char* const k_credits_movies[11] = {   // @gow1 004d0344
    "Semo01", "Semo02", "Semo03", "Semo04", "Semo05", "Semo06", "Semo07", "Semo08", "Semo09", "Semo10", "Semo13",
};

// message `first + k` of an id with `n` messages; "" past its end
const char* msg_or_empty(u32 first, s32 k, s32 n) {
    return n > k ? g_game_statics.msgs[first + u32(k)].get() : k_no_text;
}
void set_text(be<u32>& var, const char* s) { var = addr_of(s); }

}  // namespace

GameStatics g_game_statics;   // @gow1 00539648

// @gow1 0002fc38  (re)loads the message text: closes what the game object has open on the old text, then
// splits msgs_en.txt into lines in place and indexes the "*id*" lines
void game_load_messages() {
    GameStatics& st = g_game_statics;
    if (st.text && !u32(st.text_owned)) return;
    if (Game* g = st.game.get()) {
        u32 pending;
        bool go_on = true;
        if (!u32(var_at(g, 0x1528))) {
            pending = var_at(g, 0x152c);
        } else {
            var_at(g, 0x204) = 0;
            game_prompts_redraw(g);
            game_flash_stop(g);
            var_at(g, 0x1548) = 0;
            var_at(g, 0x1bc) = 1;   // EnableButtons
            var_at(g, 0x1528) = 0;
            go_on = st.game != nullptr;
            pending = go_on ? u32(var_at(st.game.get(), 0x152c)) : 0;
        }
        if (go_on && pending) {
            Game* gg = st.game.get();
            var_at(gg, 0x208) = 0;
            var_at(gg, 0x278) = 1;
            game_prompts_redraw(gg);
            var_at(gg, 0x1bc) = 1;
            var_at(gg, 0x152c) = 0;
        }
    }
    st.msg_index_count = 0;
    st.msg_count = 0;
    if (st.text && u32(st.text_owned)) {
        mem::free(st.text.get());
        st.text_owned = 0;
    }
    st.text = nullptr;
    st.text = static_cast<char*>(engine::find_named("msgs_en.txt")) + 4;
    if (!st.msg_index) st.msg_index = static_cast<MsgIndexEntry*>(mem::heap_alloc(mem::heap_current(), 0xa04, 8));
    if (!st.msgs) st.msgs = static_cast<bep<char>*>(mem::heap_alloc(mem::heap_current(), 0x1900, 8));
    const char* delim = "\r\n";
    s32 id = 0;
    for (char* tok = std::strtok(st.text.get(), delim); tok; tok = std::strtok(nullptr, delim)) {
        if (tok[0] == '/' && tok[1] == '/') continue;   // a comment line
        if (tok[0] == '*' && tok[std::strlen(tok) - 1] == '*') {
            char* end;
            id = s32(std::strtol(tok + 1, &end, 10));
            continue;
        }
        if (id) {
            MsgIndexEntry& e = st.msg_index[u32(st.msg_index_count)];
            e.id = s16(id);
            e.msg = u16(u32(st.msg_count));
            st.msg_index_count = u32(st.msg_index_count) + 1;
        }
        id = 0;
        const u32 n = st.msg_count;
        st.msg_count = n + 1;
        st.msgs[n] = tok;
    }
    MsgIndexEntry& last = st.msg_index[u32(st.msg_index_count)];
    last.id = 0;
    last.msg = u16(u32(st.msg_count));
}

// @gow1 0002ca9c @gow2-twin 0002f7ac @gow2-twin 0026c400  bsearch order of the message index (unsigned ids)
static int msg_index_compare(const void* a, const void* b) {
    return int(u16(static_cast<const MsgIndexEntry*>(a)->id)) - int(u16(static_cast<const MsgIndexEntry*>(b)->id));
}

// @gow1 0002d054  how many messages id `id` has (its first one in *first); 0 when it has none
s32 game_msg_lookup(u32 id, be<u32>* first) {
    GameStatics& st = g_game_statics;
    if (!u32(st.msg_index_count)) return 0;
    MsgIndexEntry key;
    key.id = s16(id);
    key.msg = 0;
    auto* e = static_cast<const MsgIndexEntry*>(
        std::bsearch(&key, st.msg_index.get(), u32(st.msg_index_count), sizeof(MsgIndexEntry), msg_index_compare));
    if (!e) return 0;
    if (first) *first = u16(e->msg);
    return s32(u16(e[1].msg)) - s32(u16(e->msg));
}

namespace {

// the scroll both lists share: the line moves from `start` by speed * t^2 (t^2 cut toward zero), clamped
// to 0..count-1; the clock advances two frames per update
s32 scroll_line(be<f32>& time, s32 speed, s32 start, s32 count) {
    const float t = time;
    const float frame = g_0052b74c;
    time = t + (frame + frame);
    s32 v = s32(u32(speed) * u32(s32(t * t)) + u32(start));
    if (v < 0) v = 0;
    return v < count - 1 ? v : count - 1;
}

// @gow1 0002d47c  move list line `line` into *name / *buttons (and MoveDesc1..3 for the middle line).
// The line's messages: name, buttons, a condition, then three description lines. A condition of two or
// more letters starting with B/W/T/S/R/M/L/G hides the move until it is learnt (the digit is the level it
// needs); a hidden move shows message 798 (third letter 'H') or 799 instead.
void move_list_line(Game* g, s32 line, be<u32>* name, be<u32>* buttons, bool middle) {
    be<u32> first = 0;
    s32 n = 0;
    const char* cond = k_no_text;
    if (line >= 0 && line < s32(g->move_count)) {
        n = game_msg_lookup(u32(line + s32(g->move_base)), &first);
        cond = msg_or_empty(first, 2, n);
    }
    const u32 len = u32(std::strlen(cond));
    bool hidden = false;
    if (len > 1) {
        const s32 level = s32(s8(cond[1])) - '1';
        auto needs = [&](u32 status_off, u32 level_off) {
            return !u32(var_at(g, status_off)) || level > s32(var_at(g, level_off));
        };
        switch (cond[0]) {
            case 'B': hidden = needs(0x080, 0x1fc); break;                   // BerserkBlade
            case 'W': hidden = level > s32(var_at(g, 0x200)); break;         // Blades_Level
            case 'T': hidden = needs(0x078, 0x1f4); break;                   // Thunderbolt
            case 'S': hidden = s32(var_at(g, 0x06c)) == 0; break;            // Trident_Status
            case 'R': hidden = needs(0x07c, 0x1f8); break;                   // RaiseDead
            case 'M': hidden = needs(0x074, 0x1f0); break;                   // Medusa
            case 'L': hidden = needs(0x070, 0x1ec); break;                   // Lightning
            case 'G': {
                const u32 flags = *reinterpret_cast<const be<u32>*>(g_0053aaa4 + 0x50);
                hidden = !((flags >> 12) & 1);
                break;
            }
            default: break;
        }
    }
    if (hidden) {
        if (len > 2 && cond[2] == 'H') {
            n = g->move_n_h;
            first = u32(g->move_first_h);
        } else {
            n = g->move_n_locked;
            first = u32(g->move_first_locked);
        }
    } else if (line == 0 && s32(var_at(g, 0x200)) == 5) {   // Blades_Level 5: its own first line
        first = u32(g->move_first_0);
        n = g->move_n_0;
    }
    set_text(*name, msg_or_empty(first, 0, n));
    set_text(*buttons, msg_or_empty(first, 1, n));
    if (!middle) return;
    set_text(var_at(g, 0x19c), msg_or_empty(first, 3, n));   // MoveDesc1..3
    set_text(var_at(g, 0x1a0), msg_or_empty(first, 4, n));
    set_text(var_at(g, 0x1a4), msg_or_empty(first, 5, n));
}

// @gow1 0002d108  bonus list line `line` (id 900 + line) into *name / *locked (and BonusDesc1..3 plus the
// unlock code for the middle line). Message 1 is the unlock code: a letter, then the code text. An unknown
// letter leaves *locked as it was.
void bonus_list_line(Game* g, s32 line, be<u32>* name, be<u32>* locked, bool middle) {
    be<u32> first = 0;
    s32 n = 0;
    const char* code = k_code_locked;
    if (line >= 0 && line < s32(g->bonus_count)) {
        n = game_msg_lookup(u32(line + 900), &first);
        if (n > 1) code = g_game_statics.msgs[u32(first) + 1].get();
    }
    const u32 flags = g_0053b1bc;
    switch (code[0]) {
        case 'A': *locked = !(flags & 8); break;
        case 'E': *locked = (flags & 7) == 0; break;
        case 'F': *locked = !(flags & 0x10); break;
        case 'G': *locked = !(flags & 4); break;
        case 'H': *locked = (flags & 6) == 0; break;
        case 'L': *locked = 1; break;
        case 'S': *locked = 0; break;
        default: break;
    }
    set_text(*name, msg_or_empty(first, 0, n));
    if (!middle) return;
    if (u32(*locked)) {
        set_text(var_at(g, 0x150), msg_or_empty(first, 5, n));   // BonusDesc1..3: the locked text
        set_text(var_at(g, 0x154), msg_or_empty(first, 6, n));
        g->bonus_code = k_no_text;
        set_text(var_at(g, 0x158), msg_or_empty(first, 7, n));
    } else {
        set_text(var_at(g, 0x150), msg_or_empty(first, 2, n));
        set_text(var_at(g, 0x154), msg_or_empty(first, 3, n));
        set_text(var_at(g, 0x158), msg_or_empty(first, 4, n));
        g->bonus_code = code + 1;
    }
}

}  // namespace

// @gow1 0002d894  the move list: `reset` stops the scroll and redraws; otherwise a scrolling list moves on
// and redraws when its line changed (every update while move_redraw is set)
void game_move_list_update(Game* g, u32 reset) {
    if (reset) {
        g->move_redraw = 0;
        g->move_time = 0.0f;
        g->move_speed = 0;
        g->move_start = 0;
    } else if (!u32(g->move_redraw)) {
        if (!s32(g->move_speed)) return;
        const s32 pos = scroll_line(g->move_time, g->move_speed, g->move_start, g->move_count);
        if (s32(g->move_pos) == pos) return;
        g->move_pos = pos;
    }
    for (u32 i = 0; i < 8; ++i)   // MoveName1..8, MoveButtons1..8; the fourth is the middle line
        move_list_line(g, s32(g->move_pos) + s32(i) - 3, &var_at(g, 0x15c + 4 * i), &var_at(g, 0x17c + 4 * i), i == 3);
}

// @gow1 0002e5cc  the bonus menu, once per update: the button delay, the credits movies, a bonus movie
// being started or ending, then the list scroll as in the move list
void game_bonus_update(Game* g, u32 reset) {
    GameStatics& st = g_game_statics;
    if (const u32 wait = st.buttons_wait) {
        st.buttons_wait = wait - 1;
        if (wait - 1 == 0) var_at(g, kEnableButtons) = 1;
    }
    if (u32(g->credits_step)) {
        auto* f = reinterpret_cast<be<f32>*>(g_00563a08);
        f[3] = 1.0f;
        f[0] = 0.0f;
        f[1] = 0.0f;
        f[2] = 0.0f;
        if (!media::movie_idle()) return;   // a movie still plays
        u32 step = g->credits_step;
        if (step == 1) {
            var_at(g, kEnableButtons) = 0;
            music_player_stop(music_player(), 2.0f);
            game_play_sound(st.game.get(), 0, "SND_MM_SELECT");
            step = g->credits_step;
        }
        if (step > 11 || (step > 1 && media::movie_take_skip())) {   // the last movie ended, or skipped
            music_play(0.0f, music_player(), "SND_M_TIT1E1_2", 1);
            g->_1520 = 0;
            g->credits_step = 0;
            st.buttons_wait = 60;
            return;
        }
        movie_play(k_credits_movies[u32(g->credits_step) - 1], 0, 1);
        g->credits_step = u32(g->credits_step) + 1;
        return;
    }
    if (u32(g->bonus_pending)) {
        var_at(g, kEnableButtons) = 0;
        game_play_sound(st.game.get(), 0, "SND_MM_SELECT");
        g_0053b12c = u32(g->bonus_pending);
        g->bonus_pending = 0;
        return;
    }
    if (g->bonus_movie) {
        var_at(g, kEnableButtons) = 0;
        game_play_sound(st.game.get(), 0, "SND_MM_SELECT");
        const char* movie = g->bonus_movie.get();
        if (sdk::stricmp(movie, "Bonus20") == 0) {   // the credits
            st.credits_music = 1;
            music_play(0.0f, music_player(), "SND_M_CREDITS1", 1);
            movie_play(g->bonus_movie.get(), 3, 1);
        } else {
            movie_play(movie, 0, 1);
        }
        g->bonus_movie = nullptr;
        g->movie_playing = 1;
        return;
    }
    if (u32(g->movie_playing) && media::movie_idle()) {   // the bonus movie ended
        if (u32(st.credits_music)) {
            music_play(0.0f, music_player(), "SND_M_TIT1E1_2", 1);
            st.credits_music = 0;
        }
        g->_1520 = 0;
        g->movie_playing = 0;
        st.buttons_wait = 60;
        return;
    }
    if (reset) {
        g->bonus_redraw = 0;
        g->bonus_time = 0.0f;
        g->bonus_speed = 0;
        g->bonus_start = 0;
    } else if (!u32(g->bonus_redraw)) {
        if (!s32(g->bonus_speed)) return;
        const s32 pos = scroll_line(g->bonus_time, g->bonus_speed, g->bonus_start, g->bonus_count);
        if (s32(g->bonus_pos) == pos) return;
        g->bonus_pos = pos;
    }
    for (u32 i = 0; i < 8; ++i)   // BonusName1..8, BonusLocked1..8
        bonus_list_line(g, s32(g->bonus_pos) + s32(i) - 3, &var_at(g, 0x110 + 4 * i), &var_at(g, 0x130 + 4 * i), i == 3);
}

// @gow1 0002ead8  the bonus list: ids 900..999 with text, then a reset of the menu state
void game_bonus_init(Game* g) {
    g->bonus_pos = 0;
    g->bonus_count = 0;
    be<u32> first;
    for (u32 id = 900; id <= 999; ++id)
        if (game_msg_lookup(id, &first) > 1) g->bonus_count = s32(g->bonus_count) + 1;
    GameStatics& st = g_game_statics;
    g->bonus_code = k_no_text;
    st.buttons_wait = 0;
    g->movie_playing = 0;
    g->credits_step = 0;
    g->bonus_movie = nullptr;
    g->bonus_pending = 0;
    g->_1520 = 0;
    st.credits_music = 0;
    game_bonus_update(g, 1);
}

// @gow1 0002f094  the options from their saved values; volumes 0..0x400 become steps 1..10
void game_options_load(Game* g) {
    var_at(g, 0x1ac) = 0;   // Costumes_Unlocked
    var_at(g, 0x1b0) = 0;   // HardMode_Unlocked
    var_at(g, 0x290) = u32((engine::sound_volume(0) * 10 + 10) / 1024);   // MusicVolume
    var_at(g, 0x294) = u32((engine::sound_volume(1) * 10 + 10) / 1024);   // SoundVolume
    var_at(g, 0x298) = u32(g_feedback_config.vibration);   // Vibration
    var_at(g, 0x29c) = u32(g_00539c64);   // WideScreen
    var_at(g, 0x2a0) = u32(g_00539c68);   // ProgressiveScan
    var_at(g, 0x2a4) = u32(g_00505054);   // DeFlicker
    var_at(g, 0x1c4) = 0;                 // Costume_Choice
    var_at(g, 0x2a8) = u32(g_0052b5c4);   // SoundMode
    g->_14a4[1] = 0;
    g->_14a4[0] = 0;
    var_at(g, 0x1c0) = u32(s32(s16(u16(*reinterpret_cast<const be<u16>*>(g_00505050)))));   // Difficulty_Level
    g->_14a4[5] = 0;
    g->_14a4[4] = 0;
    g->_14a4[3] = 0;
    g->_14a4[2] = 0;
}

// @gow1 0002c7f4  the interface events and menu state back to "none"
void game_events_reset(Game* g) {
    for (u32 i = 0; i < 12; ++i)
        if (i != 5) g->_1528[i] = 0;   // 0x1528..0x1554 (0x153c is left as it was)
    g->prompt_anim = 0;
    g->prompt = -1;
    var_at(g, 0x1570) = 0xffffffffu;
    var_at(g, 0x1574) = 0xffffffffu;
    for (u32 off = 0x1578; off < 0x15b0; off += 4) var_at(g, off) = 0;
    var_at(g, 0x040) = 0;   // Commend_Value
    var_at(g, 0x044) = 0;   // TestString_Value
    var_at(g, 0x1c8) = 1;   // PowerUp_FirstTime
    var_at(g, 0x1b8) = 0;   // EndGame
    var_at(g, 0x28c) = 0;   // DropShadowOffset
    var_at(g, kEnableButtons) = 1;
    var_at(g, 0x288) = 0;   // DropShadowColor
    for (u32 off = 0x204; off <= 0x244; off += 4) var_at(g, off) = 0xffffffffu;   // MessageTemplate..CoolMeter_Event
    for (u32 off = 0x254; off <= 0x274; off += 4) var_at(g, off) = 0xffffffffu;   // PauseMenu..MemoryCard_Event
    for (u32 off = 0x278; off <= 0x284; off += 4) var_at(g, off) = 0;   // Menu_Choice, Done, PauseDone, PSMDone
}

// @gow1 0002dacc  the progress counts: ids 700..779 and 780..794 with more than one message, the three
// message ranges 797..799, then the scroll state reset
void game_progress_init(Game* g) {
    g->move_count_b = 0;
    g->move_count = 0;
    g->move_pos = 0;
    g->move_base = 0;
    g->move_count_a = 0;
    be<u32> first;
    u32 id = 700;
    for (; id <= 0x30b; ++id)
        if (game_msg_lookup(id, &first) > 1) g->move_count_a = u32(g->move_count_a) + 1;
    for (; id <= 0x31a; ++id)
        if (game_msg_lookup(id, &first) > 1) g->move_count_b = u32(g->move_count_b) + 1;
    g->move_first_0 = 0xffffffffu;
    g->move_n_0 = game_msg_lookup(0x31d, &g->move_first_0);
    g->move_first_h = 0xffffffffu;
    g->move_n_h = game_msg_lookup(0x31e, &g->move_first_h);
    g->move_first_locked = 0xffffffffu;
    g->move_n_locked = game_msg_lookup(799, &g->move_first_locked);
    game_move_list_update(g, 1);
}

// @gow1 0002c638  the name's slot: h = h * 31 + c over its bytes, mod 0xbf
s32 game_var_hash(Game*, const char* name) {
    u32 h = 0;
    for (const u8* p = reinterpret_cast<const u8*>(name); *p; ++p) h = h * 31 + *p;
    return s32(h % kGameVarSlots);
}

// @gow1 0002c684  the first free slot from the name's hash on (linear probing); -1 when the table is full.
// (The slot just before the start is never looked at.)
u32 game_var_free_slot(Game* g, const char* name) {
    u32 i = u32(game_var_hash(g, name));
    const u32 end = i != 0 ? i - 1 : kGameVarSlots - 1;
    do {
        if (!g->var_slots[i].name) return i;
        i = i + 1 == kGameVarSlots ? 0 : i + 1;
    } while (end != i);
    return 0xffffffffu;
}

// @gow1 0002e15c  the variable's slot (from its hash on, as game_var_free_slot probes), -1: none
s32 game_var_find(Game* g, const char* name) {
    u32 i = u32(game_var_hash(g, name));
    const u32 end = i != 0 ? i - 1 : kGameVarSlots - 1;
    for (;;) {
        const GameVar& v = g->var_slots[i];
        if (!v.name) return -1;
        if (std::strcmp(v.name.get(), name) == 0) return s32(i);
        i = i + 1 == kGameVarSlots ? 0 : i + 1;
        if (end == i) return -1;
    }
}

// @gow1 0002e234
GameVar* game_var_of(Game* g, const char* name) {
    const s32 i = game_var_find(g, name);
    return i < 0 ? nullptr : &g->var_slots[i];
}

// @gow1 0002c744  `name` (of `type`) bound to the word at `value`; a full table writes the slot before the
// first one, as on the PS3
void game_var_add(Game* g, u32 type, const char* name, u32 saved, be<u32>* value, void (*on_change)()) {
    const u32 i = game_var_free_slot(g, name);
    auto* v = ptr<GameVar>(addr_of(g) + 0x2bcu + i * u32(sizeof(GameVar)));
    v->on_change = reinterpret_cast<void*>(on_change);
    v->name = name;
    v->type = type;
    v->saved = saved;
    v->value = value;
    v->_14 = 0;
}

// @gow1 0002f5b0  the "PS2_" source's read: a registered variable (a string variable's word is the
// text's address, else the word itself), or "WadName": the level name of the prompt movie whose
// actions are running (its player's +0xd30), else ""; 1: no such variable
s32 game_src_get(Game* g, const char* name, u32* type, const void** val) {
    if (engine::pc_option_get(name, type, val)) return 0;   // PC: the PC settings rows (engine/pc_options.cpp)
    if (GameVar* v = game_var_of(g, name)) {
        const u32 t = v->type;
        *type = t;
        if (t != 0) *val = v->value.get();
        else *val = ptr<const void>(u32(*v->value.get()));
        return 0;
    }
    const s32 r = std::strcmp(name, "WadName");
    if (r != 0) return 1;
    *type = u32(r);
    *val = "";
    for (auto& inst : g->prompts) {
        engine::FlashInst* f = inst.get();
        if (!f || !u32(f->player->_d30)) continue;
        engine::ObjClass* c = g_006cffd0[33].get();
        auto* lvl = static_cast<u8*>(c->vt->slot_50(c, f));
        const u8* a = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(lvl + 0x44)));
        *val = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(a + 0x34))) + 0x38;
    }
    return 0;
}

// @gow1 0002e3b4  sound slot `slot` plays `sound` ("SND_" added when missing) on the body; the slot's
// previous sound stops first when it loops; no name: the slot's sound stops
void game_play_sound(Game* g, u32 slot, const char* sound) {
    char* cur = g_game_statics.sounds[slot];
    auto* body = reinterpret_cast<engine::C26Obj*>(g->body.get());
    if (!sound || !sound[0]) {
        engine::c26_obj_stop_named(body, cur);
        return;
    }
    char name[0x40] = {};
    if (sdk::strnicmp("SND_", sound, 4) != 0) std::strcat(name, "SND_");
    std::strcat(name, sound);
    if (cur[0]) {
        auto* old = static_cast<const engine::ObjDef*>(engine::find_named(cur));
        if (!old) old = static_cast<const engine::ObjDef*>(engine::c24_named_find_or_make(cur));
        if (old && engine::sound_loops(old)) engine::c26_obj_stop_sound(body, old);
    }
    std::strcpy(cur, name);
    void* d = engine::find_named(name);
    if (!d) d = engine::c24_named_find_or_make(name);
    engine::c26_obj_play(body, addr_of(d));
}

// @gow1 0002eb94 @gow2-open 00032f7c  Sound1..Sound4 changed: that slot plays the new text
// @lib gow1 0031f048 strtoul
void game_sound_var_changed(Game* g, GameVar* var) {
    char* end;
    const u32 n = u32(std::strtoul(var->name.get() + 5, &end, 10));
    game_play_sound(g, n - 1, ptr<const char>(u32(*var->value.get())));
}

// @gow1 0002ebfc  the "PS2_" source's write: a registered variable that is not saved takes the value (a
// float, an int, or a copy of its text, the old text freed), then its change handler runs; 1: no such
// variable (or a saved one)
s32 game_src_set(Game* g, const char* name, u32 type, const void* v) {
    if (engine::pc_option_set(name, type, v)) return 0;   // PC: the PC settings rows (engine/pc_options.cpp)
    GameVar* var = game_var_of(g, name);
    if (!var || u32(var->saved) != 0) return 1;
    switch (u32(var->type)) {
    case 1: *reinterpret_cast<be<f32>*>(var->value.get()) = engine::value_float(type, v); break;
    case 7: *var->value.get() = u32(engine::value_int(type, v)); break;
    case 0:
        engine::flash_value_free(ptr<void>(u32(*var->value.get())));
        *var->value.get() = addr_of(engine::value_text(type, v));
        break;
    default: break;
    }
    // (a member function pointer on the PS3: never virtual here, the adjustment always 0)
    if (void* f = var->on_change.get())
        reinterpret_cast<void (*)(void*, GameVar*)>(f)(reinterpret_cast<u8*>(g) + u32(var->_14), var);
    return 0;
}

// @gow1 0002e288  the "PS2_" source's FSCommands: MemoryCard_Select n, MoveScroll n, BonusScroll n
// @lib gow1 0031f048 strtoul
s32 game_src_command(Game* g, const char* cmd, const char* arg, s32) {
    char* end;
    if (std::strcmp(cmd, "MemoryCard_Select") == 0) {
        save_status_select(s32(std::strtoul(arg, &end, 10)));
    } else if (std::strcmp(cmd, "MoveScroll") == 0) {
        game_move_scroll(g, s32(std::strtoul(arg, &end, 10)));
    } else if (std::strcmp(cmd, "BonusScroll") == 0) {
        game_bonus_scroll(g, s32(std::strtoul(arg, &end, 10)));
    }
    return 0;
}

// @gow1 0002ca94 @gow2-twin 0002f7a0  the source's command results: none
s32 game_src_result(Game*, s32) { return 0; }

// @gow1 0002f950 @gow1 0002f7dc  the level movies stopped, the class 26 body deactivated and destroyed
void game_destruct(Game* g) {
    g->src.vt = k_game_vt;
    game_level_movie_stop(g, nullptr);
    engine::Obj* b = g->body.get();
    engine::ObjClass* c = engine::obj_class_of(b);
    c->vt->deactivate(c, b);
    c = engine::obj_class_of(g->body.get());
    c->vt->destroy(c, g->body.get());
}

// @gow1 0002f890
void game_destroy(Game* g) {
    game_destruct(g);
    mem::free_checked(g);
}

// @gow1 0002cab0  the move list's scroll: 0 up, 2 down (from the line shown), 1 / 3 stop, 4 back to the
// list's top (ids 700.., after the game is beaten (EndGame 2) 780..)
void game_move_scroll(Game* g, s32 how) {
    switch (how) {
    case 0:
    case 2:
        g->move_speed = how == 0 ? -1 : 1;
        g->move_redraw = 0;
        g->move_time = 1.0f;
        g->move_start = s32(g->move_pos);
        return;
    case 1:
    case 3: g->move_speed = 0; return;
    case 4: break;
    default: return;
    }
    const u32 end_game = g->vars[(0x1b8 - 0x14) / 4];   // EndGame
    g->move_speed = 0;
    const s32 base = s32(g->move_base);
    g->move_redraw = 1;
    g->move_base = end_game == 2 ? 0x30c : 0x2bc;
    g->move_count = s32(end_game == 2 ? u32(g->move_count_b) : u32(g->move_count_a));
    if (s32(g->move_base) != base) g->move_pos = 0;
}

// @gow1 0002cba8  the bonus list's scroll (0 up, 2 down, 1 / 3 stop, 4 out) and its picks: 5 the middle
// line's unlock (G: Olymp04, A: Arena10, M: a "BonusXX" movie, S: the credits), 6 / 7 a costume's movie;
// while a pick or the button wait is pending only 4 is taken
void game_bonus_scroll(Game* g, s32 how) {
    if (u32(g->_1520) != 0 || u32(g_game_statics.buttons_wait) != 0) {
        if (how != 4) return;
    } else {
        if (u32(how) > 7) return;
        switch (how) {
        case 0:
        case 2:
            g->bonus_time = 1.0f;
            g->bonus_speed = how == 0 ? -1 : 1;
            g->bonus_redraw = 0;
            g->bonus_start = s32(g->bonus_pos);
            return;
        case 1:
        case 3: g->bonus_speed = 0; return;
        case 4: break;
        case 5: {
            if (s32(g->bonus_speed) != 0) return;
            const char* code = g->bonus_code.get();
            switch (code[0]) {
            case 'G':
                g->bonus_pending = addr_of("Olymp04");
                g->_1520 = 1;
                break;
            case 'A':
                g->bonus_pending = addr_of("Arena10");
                g->_1520 = 1;
                break;
            case 'M':
                g_bonus_movie_name[5] = code[1];
                g_bonus_movie_name[6] = g->bonus_code.get()[2];
                g->_1520 = 1;
                g->bonus_movie = g_bonus_movie_name;
                break;
            case 'S':
                g->_1520 = 1;
                g->credits_step = 1;
                break;
            default: break;
            }
            return;
        }
        case 6:
        case 7: {
            if (s32(g->bonus_speed) != 0) return;
            const char* code = g->bonus_code.get();
            const u32 at = how == 6 ? 4 : 7;
            if (std::strlen(code) <= at + 1 || code[0] != 'M') return;
            g_bonus_movie_name[5] = code[at];
            g_bonus_movie_name[6] = g->bonus_code.get()[at + 1];
            g->_1520 = 1;
            g->bonus_movie = g_bonus_movie_name;
            return;
        }
        }
    }
    // 4: out of the bonus menu
    g->bonus_speed = 0;
    g->bonus_redraw = 1;
    g_game_statics.buttons_wait = 0;
    g->movie_playing = 0;
    g->credits_step = 0;
    g->bonus_movie = nullptr;
    g->bonus_pending = 0;
    g->_1520 = 0;
    game_flow_menu_back();
}

// @gow1 0002ff4c @gow1 00031e24 @gow1-inline 0003024c
void game_construct(Game* g) {
    for (auto& p : g->prompts) p = nullptr;
    g->src.vt = k_game_vt;
    game_load_messages();
    for (auto& s : g->var_slots) s.name = nullptr;
    for (u32 i = 0; i < kGameVarCount; ++i) {
        const GameVarInit& v = k_game_vars[i];
        game_var_add(g, v.type, v.name, v.saved, &g->vars[i], v.on_change);
        g->vars[i] = u32(v.init);
    }
    game_progress_init(g);
    game_bonus_init(g);
    engine::C26Def def;
    engine::c26_def_init_empty(&def);
    engine::ObjClass* m = g_006cffd0[engine::obj_class(def.id)];
    auto* o = static_cast<engine::Obj*>(m->vt->create(m, &def));
    engine::ObjClass* m2 = engine::obj_class_of(o);
    m2->vt->activate(m2, o);
    g->body = o;
    game_options_load(g);
    game_events_reset(g);
}

// @gow1 0017b21c  a flash instance's movie is drawn again
void flash_instance_redraw(engine::FlashInst* inst) { inst->player->redraw = 1; }

// @gow1 0002ed90  the first "GenericPickUp" button found in a level movie is kept
void game_note_pickup_button(Game* g, engine::FlashInst* inst) {
    if (u32(g->_1528[9])) return;
    g->_1528[9] = addr_of(engine::flash_button_find(inst->player.get(), "GenericPickUp"));
}

// @gow1 0002ca7c  the movie sound variables Sound1..4 cleared
void game_sounds_clear(Game* g) {
    var_at(g, 0x2b8) = 0;
    var_at(g, 0x2ac) = 0;
    var_at(g, 0x2b0) = 0;
    var_at(g, 0x2b4) = 0;
}

// @gow1 0002edf0  the level movie playing on the instance `name` (null: the first one) stopped; the pickup button
// forgotten and, with a name, looked up again in the movies left
void game_level_movie_stop(Game* g, const char* name) {
    for (auto& f : g->prompts) {
        if (!f) continue;
        if (name && sdk::stricmp(name, engine::flash_inst_model_name(f.get())) != 0) continue;
        engine::flash_inst_stop(f.get());
        f = nullptr;
        game_sounds_clear(g);
        break;
    }
    g->_1528[9] = 0;
    if (!name) return;
    for (auto& f : g->prompts)
        if (f) game_note_pickup_button(g, f.get());
}

// @gow1 00035b50  the HUD movie stopped
void game_hud_movie_stop() { game_level_movie_stop(g_game_statics.game.get(), "HUD"); }

// @gow1 00035b80  the shell movie stopped
void game_shell_movie_stop() { game_level_movie_stop(g_game_statics.game.get(), "Shell"); }

// @gow1 00035bb0  the shell movie started
void game_shell_movie_start() { game_level_movie_start(g_game_statics.game.get(), "Shell"); }

// @gow1 0002c910  a button's first resolved name target (null: none)
u32 game_button_first_target(Game*, const u8* button) {
    const s32 n = s32(u16(*reinterpret_cast<const be<u16>*>(button + 2)));
    if (n <= 0) return 0;
    const u8* list = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(button + 4)));
    for (s32 i = 0; i < n; ++i) {
        if (const u32 t = u32(*reinterpret_cast<const be<u32>*>(list + u32(i) * 8 + 4))) return t;
    }
    return 0;
}

// @gow1 0002f428  the movie on the instance `name`: its four memory card image buttons kept (0x14ac..0x14b8)
// and the first one's target (0x14a8)
void game_memory_card_buttons_find(Game* g, const char* name) {
    for (auto& f : g->prompts) {
        if (!f || sdk::stricmp(name, engine::flash_inst_model_name(f.get())) != 0) continue;
        engine::FlashPlayer* p = f->player.get();
        g->_14a4[2] = addr_of(engine::flash_button_find(p, "MemoryCard_Image1"));
        g->_14a4[3] = addr_of(engine::flash_button_find(p, "MemoryCard_Image2"));
        g->_14a4[4] = addr_of(engine::flash_button_find(p, "MemoryCard_Image3"));
        g->_14a4[5] = addr_of(engine::flash_button_find(p, "MemoryCard_Image4"));
        g->_14a4[1] = game_button_first_target(g, ptr<u8>(u32(g->_14a4[2])));
        return;
    }
}

// @gow1 0002ef10  a level entered: unless one of the three flash slots already plays the movie of the
// instance named like the level, or all three are taken, "FLP_<level>" is started on it with the game object
// as its "PS2_" variable source; its level loses the new bit. 0: started
u32 game_level_movie_start(Game* g, const char* level) {
    for (auto& f : g->prompts) {
        if (f && sdk::stricmp(level, engine::flash_inst_model_name(f.get())) == 0) return 1;
    }
    u32 slot = 0;
    if (g->prompts[0]) {
        slot = 1;
        if (g->prompts[1]) {
            if (g->prompts[2]) return 1;
            slot = 2;
        }
    }
    engine::FlashInst* f = engine::flash_inst_start(level);
    g->prompts[slot] = f;
    if (!f) return 1;
    engine::flash_inst_set_source(f, "PS2_", &g->src);
    game_note_pickup_button(g, g->prompts[slot].get());
    engine::ObjClass* c = g_006cffd0[33].get();
    auto* lvl = static_cast<engine::ObjClass*>(c->vt->slot_50(c, g->prompts[slot].get()));
    lvl->hdr.state = u16(u16(lvl->hdr.state) & ~engine::kObjStateNew);
    return 0;
}

// @gow1 0002de10
void game_prompts_redraw(Game* g) {
    for (auto& inst : g->prompts)
        if (inst) flash_instance_redraw(inst.get());
}

// @gow1 0047bd10  the combo message when there is none
static const char k_no_combo_message[8] = "";

// @gow1 0002fa04  the HUD taken down (with `all`: the meter bar (+0x157c, MeterBar_Event 0), the cool meter
// (+0x159c, CoolMeter_Event 0), the hit counter and the timer (+0x15a0, Timer_Event, Timer_Value/Seconds 0)),
// then the prompt and the three enemy meters / states (+0x1584..+0x1598: their events 0; the values are put
// back after each redraw)
void game_hud_off(Game* g, u32 all) {
    if (all) {
        if (u32(var_at(g, 0x157c)) != 0) {
            var_at(g, 0x210) = 0u;   // MeterBar_Event
            var_at(g, 0x157c) = 0u;
            game_prompts_redraw(g);
            var_at(g, 0x1580) = 0u;
        }
        const u32 cool = var_at(g, 0x34);
        if (u32(var_at(g, 0x159c)) != 0) {
            var_at(g, 0x159c) = 0u;
            var_at(g, 0x244) = 0u;   // CoolMeter_Event
            var_at(g, 0x34) = cool;
            game_prompts_redraw(g);
        }
        game_hit_counter(g, 0, 0, 0, 0);
        if (u32(var_at(g, 0x15a0)) != 0 || u32(var_at(g, 0x38)) != 0 || u32(var_at(g, 0x3c)) != 0) {
            var_at(g, 0x15a0) = 0u;
            var_at(g, 0x248) = 0u;   // Timer_Event
            var_at(g, 0x38) = 0u;    // Timer_Value
            var_at(g, 0x3c) = 0u;    // Timer_Seconds
            game_prompts_redraw(g);
        }
    }
    game_set_prompt(g, -1);
    // EnemyMeter_Value1..3 (+0x1c..), EnemyState_Value1..3 (+0x28..): shown flags +0x1584.., events +0x22c..
    for (u32 i = 0; i < 6; ++i) {
        const u32 value = var_at(g, 0x1c + 4 * i);
        if (u32(var_at(g, 0x1584 + 4 * i)) != 0) {
            var_at(g, 0x1584 + 4 * i) = 0u;
            var_at(g, 0x22c + 4 * i) = 0u;
            game_prompts_redraw(g);
        }
        var_at(g, 0x1c + 4 * i) = value;
    }
}

// @gow1 0002de70 @gow1-inline 0002df14 @gow1-inline 0002df38  the hit counter on the HUD (HitCounter_Event = mode: 1 hits, 2 a combo; HitCounter_Value,
// Combo_Amount, Combo_Message = message `msg`'s text): a counter is not put up over a menu or event (+0x1528..
// +0x1530); a combo stays up until a 0 mode clears it; the same mode and count are not redrawn
void game_hit_counter(Game* g, u32 mode, s32 value, s32 amount, s32 msg) {
    if (mode != 0 && (u32(g->_1528[2]) != 0 || u32(g->_1528[0]) != 0 || u32(g->_1528[1]) != 0)) return;
    GameStatics& st = g_game_statics;
    be<u32>& shown = st.hit_shown;
    be<u32>& last_mode = g->hit_mode;
    if (u32(shown) == 2) {
        if (mode != 0) {
            shown = mode;
            return;
        }
        shown = 0u;
    } else {
        shown = mode;
        if (mode == 2) goto set;
    }
    if (u32(last_mode) == mode && s32(g->vars[(0x48 - 0x14) / 4]) == value) return;
set:
    g->vars[(0x220 - 0x14) / 4] = mode;     // HitCounter_Event
    g->vars[(0x48 - 0x14) / 4] = u32(value);    // HitCounter_Value
    g->vars[(0x4c - 0x14) / 4] = u32(amount);   // Combo_Amount
    g->vars[(0x50 - 0x14) / 4] = addr_of(k_no_combo_message);   // Combo_Message
    last_mode = mode;
    if (msg != 0) {
        be<u32> idx;
        if (game_msg_lookup(u32(msg), &idx) != 0) g->vars[(0x50 - 0x14) / 4] = addr_of(st.msgs.get()[u32(idx)].get());
    }
    game_prompts_redraw(g);
}

// @gow1 000a4e60  the interface set (+0x1574) to the front end's (3, menu != 0) or the game's (2): its event
// words cleared, var 0x20c told, the prompts redrawn; 0x6d09f4 tells which
void game_set_interface(u32 menu) {
    Game* g = g_game_statics.game.get();
    const u32 mode = menu != 0 ? 3 : 2;
    if (u32(var_at(g, 0x1574)) != mode) {
        var_at(g, 0x15a4) = 0;
        var_at(g, 0x20c) = mode;
        for (u32 off = 0x157c; off <= 0x15a0; off += 4) var_at(g, off) = 0;
        var_at(g, 0x1574) = mode;
        game_prompts_redraw(g);
    }
    render::g_video._4c = menu != 0 ? 0 : 1;
}

// @gow1 0002cf1c  the hero's controls locked (lock 1) for a timed prompt (+0x153c > 0), else the pause menu
// state set to `on` with the lock off
void game_prompt_controls(Game* g, u32 on) {
    if (f32(*reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(g) + 0x153c)) == 0.0f) {
        controls_lock_set(1, 0);
        game_set_menu_state(on);
        return;
    }
    controls_lock_set(1, s32(on));
    game_set_menu_state(0);
}

// @gow1 0002cfa0 @gow2-twin 000301c0 @gow2-open 0003e1c0 @gow2-open 00054348 @gow2-open 0008bcb8  the flash type-on text stopped
void game_flash_stop(Game*) { engine::flash_type_on_stop(); }

// @gow1 0003468c  the in-game prompt `prompt` (0: none) put up for `time` seconds (0: until answered): a held
// prompt (+0x1530) let go first, then its first step shown; 0 takes the prompt down
void game_prompt_show(Game* g, s32 prompt, f32 time) {
    var_at(g, 0x1540) = 0u;
    if (prompt == 0) {
        var_at(g, 0x204) = 0u;
        game_prompts_redraw(g);
        game_flash_stop(g);
        var_at(g, 0x1548) = 0u;
        var_at(g, 0x1bc) = 1u;
        var_at(g, 0x1528) = 0u;
        return;
    }
    if (u32(var_at(g, 0x1530)) != 0) {
        var_at(g, 0x5c) = 0u;
        var_at(g, 0x1530) = 0u;
        var_at(g, 0x228) = 0u;
        game_prompts_redraw(g);
    }
    *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(g) + 0x153c) = time;
    var_at(g, 0x1528) = u32(prompt);
    var_at(g, 0x1554) = 0u;
    var_at(g, 0x1534) = 0u;
    game_prompt_page_show(g);
}

// @gow1 00034798  the in-game prompt and the event prompt (+0x152c) taken down; an untimed prompt answers its
// event 0x410 to the scripts when `post`
void game_prompt_drop(Game* g, u32 post) {
    if (u32(var_at(g, 0x1530)) != 0) {
        var_at(g, 0x5c) = 0u;
        var_at(g, 0x1530) = 0u;
        var_at(g, 0x228) = 0u;
        game_prompts_redraw(g);
    }
    if (const u32 prompt = var_at(g, 0x1528); prompt != 0) {
        if (f32(*reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(g) + 0x153c)) <= 0.0f) {
            if (post) {
                const u8* pl = ptr<u8>(u32(g_player_obj));
                const u8* creature = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(pl + 4)));
                script_event_post(0x410, prompt, 0, 0,
                                  ptr<engine::Instance>(u32(*reinterpret_cast<const be<u32>*>(creature + 4))));
            }
            game_prompt_controls(g, 0);
        }
        game_prompt_show(g, 0, 0.0f);
    }
    if (u32(var_at(g, 0x152c)) != 0) {
        var_at(g, 0x208) = 0u;
        var_at(g, 0x278) = 1u;
        game_prompts_redraw(g);
        var_at(g, 0x152c) = 0u;
        var_at(g, 0x1bc) = 1u;
    }
    game_flash_stop(g);
    var_at(g, 0x1bc) = 1u;
}

namespace {
// the player's instance (the hero creature's +4)
engine::Instance* player_instance() {
    const u8* pl = ptr<u8>(u32(g_player_obj));
    const u8* creature = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(pl + 4)));
    return ptr<engine::Instance>(u32(*reinterpret_cast<const be<u32>*>(creature + 4)));
}
}  // namespace

// @gow1 000348b4  the in-game prompt's frame. A prompt up (+0x1528, its event's argument): the button prompts
// cleared once (+0x1584..0x1598: the vars they drove set to 0 and redrawn, the hint vars +0x1c..0x30 kept);
// timed (+0x153c > 0): after that long one step (+0x1534 of +0x1538, the last closes it: the prompt
// off, or for a held prompt +0x1530 its vars); untimed: a cross press (or a finished flash type, or the
// two flags +0x1548 / +0x154c) steps it, the last one posting event 0x410; the "press" hint +0x1578 shows
// (var 0x204 = 10) after 2.5 s. With no prompt up a held prompt (+0x1530) or a choice (+0x152c) is closed
// and its event posted (0x410 / 0x3fd).
void game_prompts_frame(Game* g) {
    auto V = [g](u32 off) -> be<u32>& { return var_at(g, off); };
    auto F = [g](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(g) + off); };
    V(0x15ac) = 0;
    if (u32(V(0x1528)) == 0) {
        if (u32(V(0x152c)) == 0) {
            if (u32(V(0x1530)) != 0 && u32(V(0x27c)) != 0) {
                game_prompt_controls(g, 0);
                if (const u32 ev = V(0x1554)) {
                    script_event_post(0x410, ev, 0, 0, player_instance());
                    V(0x1554) = 0;
                }
                V(0x1530) = 0;
                V(0x5c) = 0;
            }
        } else if (u32(V(0x27c)) != 0) {
            game_prompt_controls(g, 0);
            script_event_post(0x3fd, V(0x278), V(0x152c), 0, player_instance());
            V(0x152c) = 0;
        }
        return;
    }
    if (u32(V(0x1584)) != 0 || u32(V(0x1588)) != 0 || u32(V(0x158c)) != 0) {
        V(0x15ac) = 1;
        // the six button prompts: each one up is cleared (its var 0 and redrawn), its hint var kept
        for (u32 i = 0; i < 6; ++i) {
            const u32 keep = V(0x1c + 4 * i);
            if (u32(V(0x1584 + 4 * i)) != 0) {
                V(0x1584 + 4 * i) = 0;
                V(0x22c + 4 * i) = 0;
                game_prompts_redraw(g);
            }
            V(0x1c + 4 * i) = keep;
        }
    }
    const f32 t = F(0x1540) + f32(g_0052b74c);
    F(0x1540) = t;
    auto step = [&]() -> bool {   // true while steps are left (the next one shown)
        const s32 n = s32(V(0x1534)) + 1;
        V(0x1534) = n;
        if (n < s32(V(0x1538))) {
            game_prompt_page_show(g);
            return true;
        }
        return false;
    };
    if (f32(F(0x153c)) <= 0.0f) {
        const u32 held = *reinterpret_cast<const be<u32>*>(g_006d074c + 8 + 0x28);   // pad 0: held, held before
        const u32 prev = *reinterpret_cast<const be<u32>*>(g_006d074c + 8 + 0x2c);
        if (((held ^ prev) & ~held & 0x40) == 0) {   // cross not released
            if (u32(V(0x1578)) != 0 && 2.5f < t) {
                V(0x204) = 10;
                game_prompts_redraw(g);
                V(0x1578) = 0;
            }
            return;
        }
        if (!((u32(V(0x1548)) != 0 && u32(V(0x154c)) != 0) || engine::flash_type_on_finish() != 0)) return;
        if (u32(V(0x1578)) != 0) return;
        if (step()) return;
        const u32 ev = V(0x1528);
        if (u32(V(0x1530)) == 0) {
            game_prompt_controls(g, 0);
            V(0x5c) = 0;
            V(0x204) = 0;
            game_prompts_redraw(g);
            game_flash_stop(g);
            V(0x1528) = 0;
            V(0x1bc) = 1;
            V(0x1548) = 0;
        }
        script_event_post(0x410, ev, 0, 0, player_instance());
        V(0x1528) = 0;
        return;
    }
    if (f32(F(0x153c)) > t) return;
    if (step()) return;
    if (u32(V(0x1530)) == 0) {
        V(0x204) = 0;
        game_prompts_redraw(g);
        game_flash_stop(g);
        V(0x1548) = 0;
        V(0x1bc) = 1;
        V(0x1528) = 0;
    } else {
        V(0x1530) = 0;
        V(0x228) = 0;
        V(0x5c) = 0;
        game_prompts_redraw(g);
        game_prompt_controls(g, 0);
        V(0x1528) = 0;
        V(0x1bc) = 1;
    }
}

// @gow1 00034cfc  (the "PS2_" source's vtable slot 4) once per video frame, before the movies update: the
// in-game prompts while playing with nothing up (and the prompt timer at +0x1544: at 0 the prompt fades over
// 2 s), the move list and the bonus menu, and the trophy check
void game_frame_begin(Game* g) {
    if (s32(render::g_video.frame) == s32(g_00539768)) return;
    g_00539768 = s32(render::g_video.frame);
    auto& w15a8 = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + 0x15a8);
    if (u32(w15a8)) w15a8 = gowc::game::rumble_one_shot(0);
    if (s32(g_0053b080) == 0xb && !u32(g_0053b0dc) && !u32(g_0053b0e0) && !u32(g_0053b0e8) && !u32(g_0053b0d4)) {
        game_prompts_frame(g);
        auto& t = *reinterpret_cast<be<f32>*>(&g->_1528[7]);   // 0x1544
        const f32 t0 = t;
        if (t0 > 0.0f) {
            const f32 t1 = t0 - f32(g_0052b74c);
            t = t1;
            if (t1 <= 0.0f) game_pickup_line_show(2.0f, g, -1);
        }
    }
    if (s32(g_0053b080) == 0xd) game_move_list_update(g, 0);
    if (u32(s32(g_0053b080) - 3) <= 2) game_bonus_update(g, 0);
    if (const u32 pl = g_player_obj) {
        if (player_all_upgraded(ptr<PlayerCtl>(pl))) platform::trophy_unlock(0x1e);
    }
}

}  // namespace gowc::game
