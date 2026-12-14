// SuperMedo God of War Collection PC - PC harness (no PS3 counterpart): GOW1 game commands and variables.
//
// Registers GOW1-specific commands (docs/AGENT_HARNESS_PROTOCOL.md section 4) on Where::kGameThread so every
// read and write runs on the game's main thread inside game_tick(). Every offset and function used below is
// traced to its decompiled GOW1 source file in comments.
#include "gow1/harness/harness_gow1.h"
#include "gow1/harness/snapshot_gow1.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "engine/mem/heap.h"
#include "engine/platform/movie.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/engine/world_level.h"
#include "gow1/foe/enemy_ai.h"
#include "gow1/game/actor.h"
#include "gow1/game/game_object.h"
#include "gow1/game/level_system.h"
#include "gow1/game/player.h"
#include "gow1/game/script_entities.h"
#include "gow1/platform/media.h"
#include "gow1/render/screen_fade.h"
#include "gow1/rope/creature.h"
#include "gowc/types.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::be<gowc::u32> g_player_obj;   // src/gow1/game/player.cpp 0x53ad38 (PlayerCtl*)
extern gowc::be<gowc::u32> g_hero_cam;     // src/gow1/game/hero_camera.cpp 0x53a1ac (hero camera state*)
extern gowc::be<gowc::u32> g_006d03ec;     // src/gow1/engine/class_registry.cpp (nonzero: world paused)
extern gowc::u8 g_0053b060[0x118];         // src/gow1/game/game_flow.cpp (+0x20 state, +0x90, +0xc4, +0xcc)
extern gowc::u8 g_00505050[0x10];          // src/gow1/game/globgame_vars.cpp (+0 s16 difficulty)
extern char g_00505720[];                  // src/gow1/game/game_flow.cpp (start level name; 0x10 bytes in stubs.cpp)
extern unsigned char g_00505040[];         // src/gow1/game/level_queue.cpp (level name waited for)
extern gowc::u8 g_005615d0[0x784];         // src/gow1/game/visited_levels_b.cpp (+0 count, +4 VisitedEntry[0x78])
extern gowc::u8 g_0069e5f4[0x60];          // src/gow1/render/screen_fade.cpp (live FadeKeys)
extern gowc::u8 g_00563a08[0x10];          // src/gow1/render/draw_system.cpp (pending screen fill RGBA)
}

namespace gowc::game {
struct HeroStatics;
extern HeroStatics g_hero_statics;         // src/gow1/game/hero_viewport.cpp 0x539c70 (+0x38c EnemyAi list)
extern be<s32> g_checkpoint_id;            // src/gow1/game/game_start.cpp 0x560840 (last save altar id)
struct MusicPlayer;
MusicPlayer* music_player();                                   // src/gow1/game/behaviours.cpp 0x56085c
void music_player_stop(MusicPlayer* p, f32 fade);              // src/gow1/game/behaviours.cpp 0xb9464
void music_player_set_mix(f32 fade, MusicPlayer* p, u32 mix);  // src/gow1/game/behaviours.cpp 0xb86b4
void page_stack_reset();                                       // src/gow1/game/game_start.cpp 0xa2fb8
void script_movie_cancel();                                    // src/gow1/game/script_requests.cpp 0x18c0c
void game_flow_level_start(s32 arg, u32 menu);                 // src/gow1/game/game_flow.cpp 0xa4fb0
void game_flow_continue();                                     // src/gow1/game/game_flow.cpp 0xa52a8
void death_timer_clear();                                      // src/gow1/game/game_flow.cpp 0xa2a50
void movie_play(const char* name, s32 mode, u32 wait);         // src/gow1/game/script_start.cpp 0x1ef44
u8 player_stat_get(PlayerCtl* p, u32 stat);                    // src/gow1/game/player_stats_b.cpp 0x71560
u32 player_stat_max(PlayerCtl* p, u32 stat);                   // src/gow1/game/player_stats_b.cpp 0x7161c
void player_hud_sync(PlayerCtl* p);                            // src/gow1/game/player.cpp 0x714ac
}  // namespace gowc::game

namespace gowc::harness {

// ---------------------------------------------------------------------------------------------------------
// PC harness (no PS3 counterpart): GOW1 run-time debug variables
//
// Defined at namespace scope so every variable is registered with var_list from startup and shared cleanly
// across files that previously checked the same GOWC_* env var.

Var g_var_god("god", "GOWC_GOD", "keep the hero's health filled up (player_brain_after)");
Var g_var_magic("magic", "GOWC_MAGIC", "keep the hero's magic filled up (player_brain_after)");
Var g_var_hero_log("hero_log", "GOWC_HEROLOG", "log hero state to stderr every N frames (0 = off)");
Var g_var_auto_qte("auto_qte", "GOWC_AUTOQTE", "auto-complete QTE button and stick-shake prompts");
Var g_var_player_dmg("player_dmg", "GOWC_PLAYER_DMG", "player hit damage scale in percent (100 = normal)", 100);
Var g_var_flow_log("flow_log", "GOWC_FLOWLOG", "log game flow state to stderr every N frames (0 = off)");
Var g_var_var_log("var_log", "GOWC_VARGET", "log LevelData script variable reads and writes to stderr");
Var g_var_countdown_hold("countdown_hold", "GOWC_CD_HOLD", "freeze script countdown timers");

namespace {

// Preserve the exact pre-harness env syntax:
// - GOWC_PLAYER_DMG is a floating-point multiplier (e.g. "2.5" -> 250%), whereas Var parses plain integers.
// - GOWC_HEROLOG with a non-numeric or < 1 value historically defaulted to every 30 frames (player.cpp:500).
// - GOWC_FLOWLOG historically used atoi (non-numeric or <= 0 -> 0 = off; Var turns non-numeric into 1).
const bool g_var_env_fixup = [] {
    if (const char* s = std::getenv("GOWC_PLAYER_DMG"); s && *s) {
        const double mult = std::atof(s);
        if (std::isfinite(mult)) g_var_player_dmg.set(static_cast<int>(std::lround(mult * 100.0)));
    }
    if (const char* e = std::getenv("GOWC_HEROLOG"); e && *e) {
        const int n = std::atoi(e);
        g_var_hero_log.set(n >= 1 ? n : 30);
    }
    if (const char* e = std::getenv("GOWC_FLOWLOG")) {
        const int n = std::atoi(e);
        g_var_flow_log.set(n > 0 ? n : 0);
    }
    return true;
}();

// Queued warp / glide requests (written on game thread by commands, consumed inside player_brain_after).
struct PendingWarp {
    bool active = false;
    f32 x = 0.0f, y = 0.0f, z = 0.0f;
};
struct PendingGlide {
    bool active = false;
    f32 pts[6] = {};
    int frames = 0;
};
PendingWarp g_pending_warp;
PendingGlide g_pending_glide;
u32 g_motion_cancel_gen = 0;

// Level-load request state (consumed by game_flow_level_in_frame in src/gow1/game/game_flow.cpp).
// g_bonus_level_name lives in the exe below 4 GB so addr_of() can be stored in game flow +0xcc.
bool g_level_load_pending = false;
char g_level_load_from_buf[16] = {};
char g_bonus_level_name[16] = {};

// PC harness (no PS3 counterpart): movie loop check. While media::g_movie.stage != 0 (movie.cpp:364-510),
// pads_update() can be called from inside movie_run() on the frame_end_hook stack; flow transitions or
// script_movie_cancel() -> movie_stop() would free buffers movie_run() still uses.
bool movie_active() { return s32(media::g_movie.stage) != 0; }

// PC harness (no PS3 counterpart): all non-resource (non-r_*) GOW1 level WADs from the PS3 WAD table
// k_wad_names (0x4d055c, src/gow1/platform/media_file.cpp:31-86). Validating against this table avoids
// calling media::media_file_exists (which blocks on fios::op_sync_wait inside cellPadGetData and calls
// gowc::fatal on unexpected FIOS errors) and guarantees resource WADs (r_*) are never queued as levels.
const char* const kKnownLevelWads[] = {
    "arena06",  "arena08",  "arena09",  "arena10",  "arena12",  "arena14",  "arena19",  "arena20",
    "arena26",  "arena27",  "athn01a",  "athn01b",  "athn01c",  "athn01d",  "athn01e",  "athn01ee",
    "athn01f",  "athn02a",  "athn02b",  "athn02c",  "athn02d",  "athn03a",  "athn03aa", "athn03c",
    "athn03d",  "athn03e",  "athn04a",  "athn04b",  "athn04c",  "athn04d",  "athn05a",  "athn05aa",
    "athn05b",  "athn05bb", "athn05c",  "athn05d",  "athn06a",  "athn06b",  "athn06c",  "athn07",
    "athn07b",  "athn08a",  "athn08b",  "athn08c",  "atret01a", "atret01b", "atret01c", "dest00",
    "dest01",   "dest02",   "dest03",   "grab",     "hdes01a",  "hdes01b",  "hdes01c",  "hdes01d",
    "hdes01e",  "hdes01f",  "hdes01g",  "level_01", "mv_01",    "olymp01",  "olymp02",  "olymp04",
    "pand00a",  "pand00b",  "pand00c",  "pand00d",  "pand00e",  "pand01a",  "pand01b",  "pand01bb",
    "pand01c",  "pand01cc", "pand01d",  "pand02a",  "pand02aa", "pand02b",  "pand02c",  "pand02d",
    "pand02dd", "pand02f",  "pand02g",  "pand02h",  "pand02i",  "pand03a",  "pand03b",  "pand03c",
    "pand03d",  "pand03e",  "pand03f",  "pand03g",  "pand03gg", "pand03h",  "pand03i",  "pand03j",
    "pand04aa", "pand04c",  "pand04d",  "pand04e",  "pand04ee", "pand04f",  "pand04g",  "pand04h",
    "pand04ib", "pand04j",  "pand04z",  "pand05a",  "pand05b",  "sewr01",   "sewr02",
};

bool is_known_level_wad(const char* name) {
    for (const char* w : kKnownLevelWads) {
        if (sdk::stricmp(name, w) == 0) return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------
// Low-level read helpers (all offsets cited to decompiled code)

template <class T>
const T& at_c(const void* base, u32 off) {
    return *reinterpret_cast<const T*>(static_cast<const u8*>(base) + off);
}
template <class T>
T& at(void* base, u32 off) {
    return *reinterpret_cast<T*>(static_cast<u8*>(base) + off);
}

std::string bounded_str(const char* s, size_t cap) {
    if (!s) return {};
    size_t n = 0;
    while (n < cap && s[n] != '\0') ++n;
    return std::string(s, n);
}

std::string json_num(double v) {
    if (!std::isfinite(v)) return "null";
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.9g", v);
    return buf;
}

std::string json_hex32(u32 v) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "\"0x%08x\"", v);
    return buf;
}

bool icontains(const std::string& hay, const std::string& needle) {
    if (needle.empty()) return true;
    auto it = std::search(hay.begin(), hay.end(), needle.begin(), needle.end(), [](char a, char b) {
        return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
    });
    return it != hay.end();
}

// Hero lookup: g_player_obj (0x53ad38) is set in player_ctl_construct (player.cpp:1058) and cleared in
// player_ctl_destruct (player_b.cpp:78). PlayerCtl::creature (+0x04) is set in player_bind (player.cpp:1616).
struct HeroRef {
    game::PlayerCtl* ctl = nullptr;
    rope::Creature* creature = nullptr;
    engine::Instance* instance = nullptr;
    bool valid() const { return ctl && creature && instance; }
};

HeroRef find_hero() {
    HeroRef h;
    h.ctl = ptr<game::PlayerCtl>(u32(g_player_obj));
    if (!h.ctl) return h;
    h.creature = h.ctl->creature.get();
    if (!h.creature) return h;
    h.instance = h.creature->instance.get();
    return h;
}

// Magic max for current magic level (player block +0x40b, levels 0..5 -> stats table +0x14 + 4*level):
// proven by player.cpp:521, player_stats_b.cpp:41, player_vars.cpp:152-153.
f32 hero_magic_max_val() {
    u32 lvl = *game::player_block_at(0x40b);
    if (lvl > 5u) lvl = 5u;
    return f32(*reinterpret_cast<const be<f32>*>(game::player_block_at(0x14u + 4u * lvl)));
}

// Game flow state (g_0053b060 + 0x20 == g_0053b080): proven by game_flow.cpp:115-123 and game_flow_b.cpp:3-10.
s32 current_flow_state() { return s32(at_c<be<s32>>(g_0053b060, 0x20)); }

const char* flow_state_name(s32 st) {
    static const char* const kNames[19] = {
        "boot",          "shell",     "save_check", "menu",           "new_game",
        "load",          "fade_out",  "load_back",  "saved_game",     "level_in",
        "level_wait",    "playing",   "pause",      "menu_over_game", "death",
        "save_question", "state_16",  "save_screens", "after_save",
    };
    if (st >= 0 && st < 19) return kNames[st];
    return "unknown";
}

// Instance definition name: Instance::def (+0x1c) -> name at +0x0c (24 bytes), proven by player.cpp:453-457
// (port_inst_name) and game_flow.cpp:258.
std::string instance_def_name(const engine::Instance* in) {
    if (!in) return {};
    const u32 def = u32(at_c<be<u32>>(in, 0x1c));
    if (!def) return {};
    return bounded_str(ptr<const char>(def + 0xc), 0x18);
}

// Level slot helpers over g_level_system (src/gow1/game/level_system.h, level_loader.cpp:213-227).
bool slot_world_active(const game::LevelSlot* s) {
    if (!s || !s->level) return false;
    return (u16(s->level->hdr.state) & engine::kObjStateActive) != 0;
}

// Current level name: prefer a world-active level slot (non-"R_Shell" if both are active), falling back to an
// active or loaded slot. Returns "" before level_system_init() or when no level is loaded.
std::string current_level_name() {
    const game::LevelSystem& ls = game::g_level_system;
    std::string active_shell;
    std::string fallback_active;
    std::string fallback_loaded;
    for (int i = 0; i < 2; ++i) {
        const game::LevelSlot* s = ls.levels[i].get();
        if (!s) continue;
        const u32 fl = u32(s->flags);
        if (!(fl & game::kSlotLoading)) continue;
        const std::string nm = bounded_str(s->name, sizeof(s->name));
        if (nm.empty()) continue;
        if (slot_world_active(s)) {
            if (sdk::stricmp(nm.c_str(), "R_Shell") != 0) return nm;
            if (active_shell.empty()) active_shell = nm;
        } else if ((fl & game::kSlotActive) && fallback_active.empty()) {
            fallback_active = nm;
        } else if ((fl & game::kSlotLoaded) && fallback_loaded.empty()) {
            fallback_loaded = nm;
        }
    }
    if (!active_shell.empty()) return active_shell;
    if (!fallback_active.empty()) return fallback_active;
    return fallback_loaded;
}

std::string build_level_slots_json() {
    const game::LevelSystem& ls = game::g_level_system;
    std::string out = "[";
    bool first = true;
    for (int i = 0; i < 2; ++i) {
        const game::LevelSlot* s = ls.levels[i].get();
        if (!s) continue;
        const u32 fl = u32(s->flags);
        const std::string nm = bounded_str(s->name, sizeof(s->name));
        const bool wact = slot_world_active(s);
        if (!first) out += ',';
        first = false;
        out += "{\"slot\":" + std::to_string(i);
        out += ",\"name\":" + json_quote(nm);
        out += ",\"flags\":" + std::to_string(fl);
        out += ",\"loading\":";
        out += (fl & game::kSlotLoading) ? "true" : "false";
        out += ",\"loaded\":";
        out += (fl & game::kSlotLoaded) ? "true" : "false";
        out += ",\"active\":";
        out += (fl & game::kSlotActive) ? "true" : "false";
        out += ",\"world_active\":";
        out += wact ? "true" : "false";
        std::vector<std::string> nbrs;
        for (int k = 0; k < 4; ++k) {
            std::string an = bounded_str(s->names_a[k], sizeof(s->names_a[k]));
            if (!an.empty()) nbrs.push_back(std::move(an));
        }
        out += ",\"areas\":" + json_array(nbrs) + "}";
    }
    out += "]";
    return out;
}

std::vector<std::string> loaded_area_names() {
    std::vector<std::string> res;
    const game::LevelSystem& ls = game::g_level_system;
    for (int i = 0; i < 4; ++i) {
        const game::AreaSlot* a = ls.areas[i].get();
        if (!a || !(u32(a->flags) & game::kSlotLoading)) continue;
        std::string nm = bounded_str(a->name, sizeof(a->name));
        if (!nm.empty()) res.push_back(std::move(nm));
    }
    return res;
}

const char* script_type_name(u8 t) {
    switch (t) {
    case engine::kScriptFloat:  return "float";
    case engine::kScriptInt:    return "int";
    case engine::kScriptBool:   return "bool";
    case engine::kScriptString: return "string";
    default:                    return "unknown";
    }
}

std::string format_script_value_json(u8 type, u32 raw, const char* str_base) {
    switch (type) {
    case engine::kScriptFloat: {
        f32 f = 0.0f;
        std::memcpy(&f, &raw, 4);
        return json_num(static_cast<double>(f));
    }
    case engine::kScriptInt:
        return std::to_string(static_cast<s32>(raw));
    case engine::kScriptBool:
        return raw != 0 ? "true" : "false";
    case engine::kScriptString:
        if (str_base && raw <= 0xf0u) return json_quote(bounded_str(str_base + raw, 0x10));
        return "\"\"";
    default:
        return std::to_string(raw);
    }
}

// ---------------------------------------------------------------------------------------------------------
// Commands (all registered with Where::kGameThread)

// 1. game_state
void cmd_game_state(const Args&, Reply& out) {
    out.set_str("game", "gow1");
    out.set_str("level", current_level_name());

    const s32 flow = current_flow_state();
    const bool game_paused = u32(g_006d03ec) != 0;
    const bool controls_locked = game::game_var0() != 0;
    out.set_int("flow_state", flow);
    out.set_str("flow_state_name", flow_state_name(flow));
    out.set_bool("game_paused", game_paused);
    // controls_locked: global game var 0 (g_00539bec[0], player.cpp:1169,1193).
    out.set_bool("controls_locked", controls_locked);
    // movie_playing: MoviePlayer::stage (0 none, 1..10 starting, 11 playing; movie.h:44).
    const s32 mstage = s32(media::g_movie.stage);
    out.set_bool("movie_playing", mstage != 0);
    out.set_int("movie_stage", mstage);
    out.set_str("movie_name", mstage != 0 ? bounded_str(media::g_movie.name, sizeof(media::g_movie.name)) : "");
    out.set_bool("movie_skippable", mstage != 0 && media::g_movie.skippable != 0);

    // PC harness (no PS3 counterpart): menu and info-popup state from flow state + Game vars
    // (game_object.cpp:173 PowerUp_FirstTime at +0x1c8; player_frame.cpp:530-531 interface +0x1574 / +0x20c;
    // game_object.cpp PickUpInfo / choice prompts at +0x1530 / +0x152c).
    const char* menu_name = "";
    switch (flow) {
    case 3:  menu_name = "title"; break;
    case 5:  menu_name = "load"; break;
    case 12: menu_name = "pause"; break;
    case 13: menu_name = "power_up"; break;
    case 14: if (game_paused) menu_name = "death"; break;
    case 15:
    case 17: menu_name = "save"; break;
    default: break;
    }
    const bool menu_open = menu_name[0] != '\0';
    const game::Game* game_obj = game::g_game_statics.game.get();
    const bool iface_ready = game_obj && s32(at_c<be<s32>>(game_obj, 0x1574)) == 2 &&
                             s32(at_c<be<s32>>(game_obj, 0x20c)) == -1;
    const bool info_popup =
        game_obj && ((flow == 13 && u32(at_c<be<u32>>(game_obj, 0x1c8)) != 0) ||
                     (flow == 11 && (u32(at_c<be<u32>>(game_obj, 0x1530)) != 0 ||
                                     u32(at_c<be<u32>>(game_obj, 0x152c)) != 0)));
    out.set_bool("menu_open", menu_open);
    out.set_str("menu_name", menu_name);
    out.set_bool("info_popup", info_popup);
    // difficulty: s16 at g_00505050 (0=Easy, 1=Normal, 2=Hard, 3=Very Hard; player.cpp:1292, globgame_vars.cpp:50).
    out.set_int("difficulty", s16(at_c<be<s16>>(g_00505050, 0)));
    // checkpoint info: g_checkpoint_id (0x560840, game_start.cpp:586), g_checkpoint_load_step (0x50e814, game_start.cpp:494).
    out.set_int("checkpoint_id", s32(game::g_checkpoint_id));
    out.set_int("checkpoint_load_step", s32(game::g_checkpoint_load_step));
    out.set_bool("checkpoint_valid", u32(*reinterpret_cast<const be<u32>*>(game::g_save_data_buffer)) == 0xcafebad1u);
    // level streaming summary (g_level_system, level_system.h)
    out.set_raw("levels", build_level_slots_json());
    out.set_raw("areas", json_array(loaded_area_names()));
    out.set_int("level_queue_cmd", u32(game::g_level_system.command));
    out.set_int("level_queue_count", s32(game::g_level_system.count));

    // What covers the picture (0 nothing .. 1 a solid colour), so a tool knows when a shot shows the level.
    // The engine's colour fade (screen_fade.cpp fade_frame): state 2 draws its colour at opacity 1 - alpha/128,
    // the live keys' total is the fade time left. The level script's fade (script_frame.cpp
    // script_fade_update): fade_frame / fade_frames, mode 1 rising, other modes falling from 1.
    const render::FadeOutput& fo = render::fade_output();
    const f32 engine_left = f32(reinterpret_cast<const render::FadeKeys*>(g_0069e5f4)->total);
    double engine_cover = 0.0;
    if (u32(fo.state) == 2u) engine_cover = std::clamp(1.0 - s32(fo.alpha) / 128.0, 0.0, 1.0);
    const game::ScriptVariables& fsv = game::g_script_variables;
    double script_cover = 0.0;
    if (u32(fsv.fade_mode) != 0) {
        const s32 frames = s32(fsv.fade_frames);
        double a = frames <= 0 ? 1.0 : std::clamp(double(s32(fsv.fade_frame)) / frames, 0.0, 1.0);
        if (u32(fsv.fade_mode) != 1) a = 1.0 - a;
        script_cover = a;
    }
    double fill_cover = 0.0;
    const f32 fill_a = f32(at_c<be<f32>>(g_00563a08, 0xc));
    if (fill_a > 0.0f) fill_cover = std::clamp(double(fill_a), 0.0, 1.0);
    const double cover = std::max({engine_cover, script_cover, fill_cover});
    out.set_num("screen_cover", cover);
    out.set_num("fade_engine", engine_cover);
    out.set_num("fade_engine_left", engine_left);
    out.set_num("fade_script", script_cover);

    // PC harness (no PS3 counterpart): hero camera ring blend or animated/scripted camera check
    // (hero_camera.cpp:75-77, 466-473, 907: state at +2, mode ring at +0x178 stride 0x164, head +0x708, tail +0x70c).
    bool camera_blending = false;
    if (u8* cam = ptr<u8>(u32(g_hero_cam))) {
        const u16 cam_state = u16(at_c<be<u16>>(cam, 2));
        const s32 head = s32(at_c<be<s32>>(cam, 0x708));
        const s32 tail = s32(at_c<be<s32>>(cam, 0x70c));
        if (cam_state > 1u || head != tail) {
            camera_blending = true;
        } else if (head >= 0 && head < 4) {
            const u8* m = cam + 0x178 + u32(head) * 0x164;
            if (m[0x54] != 0) {
                if (const auto* def = ptr<engine::Obj>(u32(at_c<be<u32>>(m, 0x40)))) {
                    if (engine::Obj* a = engine::camera_owner_anim(def)) {
                        const f32 len = engine::anim_player_length(a);
                        if (len > 0.0f && engine::anim_player_time(a) < len) camera_blending = true;
                    }
                }
            }
        }
    }
    out.set_bool("camera_blending", camera_blending);

    const HeroRef h = find_hero();
    const bool hero_ctl_locked = h.valid() && u32(at_c<be<u32>>(h.ctl, 0x10)) != 0;
    const bool hero_alive = h.valid() && f32(h.creature->_164) >= 1.0f;
    // ready: in play with the hero, HUD interface settled (Game +0x1574 == 2, +0x20c == -1), no movie,
    // nothing streaming in and no fade over the picture.
    const bool ready = flow == 11 && h.valid() && mstage == 0 && u32(game::g_level_system.command) == 0 &&
                       s32(game::g_level_system.count) == 0 && iface_ready && engine_left <= 0.0f && cover < 0.02;
    // playable: ready, hero alive, neither script nor hero controls locked, no info popup, and no camera
    // blend/fly-in active.
    const bool playable =
        ready && hero_alive && !controls_locked && !hero_ctl_locked && !info_popup && !camera_blending;
    out.set_bool("ready", ready);
    out.set_bool("playable", playable);
    out.set_bool("hero_present", h.valid());
    if (h.valid()) {
        const engine::Mat4& loc = h.instance->local;
        const double pos[3] = {f32(loc.m[12]), f32(loc.m[13]), f32(loc.m[14])};
        out.set_raw("hero_pos", json_array(pos, 3));
        // Creature forward is -row 2 of xf (player.cpp:1700-1703, creature.h:72).
        const double fwd[3] = {-f32(h.creature->xf.m[8]), -f32(h.creature->xf.m[9]), -f32(h.creature->xf.m[10])};
        out.set_raw("hero_facing", json_array(fwd, 3));
        const double vel[3] = {f32(h.creature->vel.x), f32(h.creature->vel.y), f32(h.creature->vel.z)};
        out.set_raw("hero_vel", json_array(vel, 3));

        // Health at Actor::_164 / _168 (actor.h:49-50, player.cpp:508,515, script_vars_b.cpp:44-45).
        out.set_num("hero_health", f32(h.creature->_164));
        out.set_num("hero_health_max", f32(h.creature->_168));
        // Magic at player block +0x3f0 (g_0053aaa4 + 0x5c; player.cpp:520, player_stats_b.cpp:40).
        out.set_num("hero_magic", f32(*reinterpret_cast<const be<f32>*>(game::player_block_at(0x3f0))));
        out.set_num("hero_magic_max", hero_magic_max_val());
        // Red orbs at player block +0x3fc (g_0053aaa4 + 0x68; player_frame.cpp:344,539, script_vars_b.cpp:54).
        out.set_int("red_orbs", u16(*reinterpret_cast<const be<u16>*>(game::player_block_at(0x3fc))));
        // Rage meter at player block +0x3f4 (player.cpp:1211), active bit 2 of PlayerCtl::_0c (player.cpp:1209).
        out.set_num("hero_rage", f32(*reinterpret_cast<const be<f32>*>(game::player_block_at(0x3f4))));
        out.set_bool("rage_active", (u32(h.ctl->_0c) & 2u) != 0);

        // Creature state & flags (actor.h:48, creature.h:29-30, player.cpp:495-496,909).
        out.set_hex("hero_state", u32(h.creature->state));
        out.set_hex("hero_flags", u32(h.creature->flags));
        out.set_hex("hero_flags2", u32(h.creature->flags2));
        out.set_hex("hero_ctl_flags", u32(h.ctl->_0c));
        // PlayerCtl +0x10: hero controls disabled by HFSM messages 0x3f9/0x3fa (player.cpp:1724,1880).
        out.set_bool("hero_ctl_locked", u32(at_c<be<u32>>(h.ctl, 0x10)) != 0);

        // Upgrade / item levels (player.cpp:1280-1284,1365,1392,2040-2046, player_frame.cpp:638-646).
        out.set_int("health_level", *game::player_block_at(0x40a));
        out.set_int("magic_level", *game::player_block_at(0x40b));
        out.set_int("blades_level", *game::player_block_at(0x411));
        out.set_int("selected_magic", *game::player_block_at(0x412));
        std::string mlv = "{";
        mlv += "\"lightning\":" + std::to_string(*game::player_block_at(0x40c));
        mlv += ",\"medusa\":" + std::to_string(*game::player_block_at(0x40d));
        mlv += ",\"thunderbolt\":" + std::to_string(*game::player_block_at(0x40e));
        mlv += ",\"raise_dead\":" + std::to_string(*game::player_block_at(0x40f));
        mlv += ",\"berserk\":" + std::to_string(*game::player_block_at(0x410));
        mlv += "}";
        out.set_raw("magic_levels", mlv);
        out.set_hex("items_owned", u16(*reinterpret_cast<const be<u16>*>(game::player_block_at(0x416))));
        out.set_int("gorgon_eyes", *game::player_block_at(0x413));
        out.set_int("phoenix_feathers", *game::player_block_at(0x414));
        out.set_int("muse_keys", *game::player_block_at(0x415));
        // Play time (+0x3e0), deaths (+0x3dc), combo hit counter (PlayerCtl +0x64): player.cpp:1275,1676, player_frame.cpp:391.
        out.set_num("play_time", f32(*reinterpret_cast<const be<f32>*>(game::player_block_at(0x3e0))));
        out.set_int("deaths", u32(*reinterpret_cast<const be<u32>*>(game::player_block_at(0x3dc))));
        out.set_int("hit_count", s32(at_c<be<s32>>(h.ctl, 0x64)));
    } else {
        const double zero[3] = {0.0, 0.0, 0.0};
        out.set_raw("hero_pos", json_array(zero, 3));
        out.set_num("hero_health", 0.0);
        out.set_num("hero_health_max", 0.0);
        out.set_num("hero_magic", 0.0);
        out.set_num("hero_magic_max", 0.0);
        out.set_int("red_orbs", 0);
    }

    // Hero camera (g_hero_cam 0x53a1ac: +8 engine::Camera*, +0x7a8 volume name; hero_camera.cpp:210,596,625,886).
    if (u8* cam = ptr<u8>(u32(g_hero_cam))) {
        if (engine::Camera* gc = at_c<bep<engine::Camera>>(cam, 8).get()) {
            const double cpos[3] = {f32(gc->local.m[12]), f32(gc->local.m[13]), f32(gc->local.m[14])};
            // PC harness (no PS3 counterpart): cameras look down -row 2 (src/engine/game/cam_look.cpp:40-45,114-116).
            const double cfwd[3] = {-f32(gc->local.m[8]), -f32(gc->local.m[9]), -f32(gc->local.m[10])};
            out.set_raw("camera_pos", json_array(cpos, 3));
            out.set_raw("camera_fwd", json_array(cfwd, 3));
            out.set_num("camera_fov", f32(gc->fov));
        }
        out.set_str("camera_volume", bounded_str(reinterpret_cast<const char*>(cam + 0x7a8), 0x18));
    }
}

// 2. hero_warp {x, y, z}
void cmd_hero_warp(const Args& in, Reply& out) {
    if (!in.has("x") || !in.has("y") || !in.has("z")) {
        out.fail("hero_warp requires x, y, and z");
        return;
    }
    const double x = in.f64("x", NAN);
    const double y = in.f64("y", NAN);
    const double z = in.f64("z", NAN);
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
        out.fail("hero_warp coordinates must be finite numbers");
        return;
    }
    const HeroRef h = find_hero();
    if (!h.valid()) {
        out.fail("no hero present");
        return;
    }
    // Queue for player_brain_after (player.cpp) so the placement runs inside the hero's frame with
    // g_warp_landing_skip and water-state recovery, reusing the GOWC_WARP code path.
    g_pending_glide.active = false;
    g_pending_warp = {true, static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)};
    const double pos[3] = {x, y, z};
    out.set_raw("hero_pos", json_array(pos, 3));
    out.set_bool("queued", true);
}

// 3. hero_glide {x, y, z, x0?, y0?, z0?, frames?}
void cmd_hero_glide(const Args& in, Reply& out) {
    if (!in.has("x") || !in.has("y") || !in.has("z")) {
        out.fail("hero_glide requires destination x, y, and z");
        return;
    }
    const HeroRef h = find_hero();
    if (!h.valid()) {
        out.fail("no hero present");
        return;
    }
    const engine::Mat4& loc = h.instance->local;
    const double x0 = in.has("x0") ? in.f64("x0", NAN) : static_cast<double>(f32(loc.m[12]));
    const double y0 = in.has("y0") ? in.f64("y0", NAN) : static_cast<double>(f32(loc.m[13]));
    const double z0 = in.has("z0") ? in.f64("z0", NAN) : static_cast<double>(f32(loc.m[14]));
    const double x1 = in.f64("x", NAN);
    const double y1 = in.f64("y", NAN);
    const double z1 = in.f64("z", NAN);
    const int64_t frames = in.i64("frames", 60);
    if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(z0) ||
        !std::isfinite(x1) || !std::isfinite(y1) || !std::isfinite(z1)) {
        out.fail("hero_glide coordinates must be finite numbers");
        return;
    }
    if (frames < 1 || frames > 6000) {
        out.fail("hero_glide frames must be in 1..6000");
        return;
    }
    g_pending_warp.active = false;
    g_pending_glide.active = true;
    g_pending_glide.pts[0] = static_cast<f32>(x0);
    g_pending_glide.pts[1] = static_cast<f32>(y0);
    g_pending_glide.pts[2] = static_cast<f32>(z0);
    g_pending_glide.pts[3] = static_cast<f32>(x1);
    g_pending_glide.pts[4] = static_cast<f32>(y1);
    g_pending_glide.pts[5] = static_cast<f32>(z1);
    g_pending_glide.frames = static_cast<int>(frames);
    const double from[3] = {x0, y0, z0};
    const double to[3] = {x1, y1, z1};
    out.set_raw("from", json_array(from, 3));
    out.set_raw("to", json_array(to, 3));
    out.set_int("frames", frames);
}

// 4. hero_set {health?, magic?, red_orbs?, rage?}
void cmd_hero_set(const Args& in, Reply& out) {
    const HeroRef h = find_hero();
    if (!h.valid()) {
        out.fail("no hero present");
        return;
    }
    const bool set_hp = in.has("health");
    const bool set_mp = in.has("magic");
    const bool set_orbs = in.has("red_orbs");
    const bool set_rage = in.has("rage");
    if (!set_hp && !set_mp && !set_orbs && !set_rage) {
        out.fail("hero_set requires at least one of health, magic, red_orbs, rage");
        return;
    }
    // PC harness (no PS3 counterpart): validate all arguments before applying any mutation.
    const double hp = set_hp ? in.f64("health", NAN) : 0.0;
    if (set_hp && !std::isfinite(hp)) {
        out.fail("health must be a finite number");
        return;
    }
    const double mp = set_mp ? in.f64("magic", NAN) : 0.0;
    if (set_mp && !std::isfinite(mp)) {
        out.fail("magic must be a finite number");
        return;
    }
    const double rage = set_rage ? in.f64("rage", NAN) : 0.0;
    if (set_rage && !std::isfinite(rage)) {
        out.fail("rage must be a finite number");
        return;
    }
    if (set_orbs && !game::g_game_statics.game) {
        out.fail("game object not initialized");
        return;
    }

    if (set_hp) {
        // actor_set_164 clamps to 0.._168 (actor.h:230, script_vars_b.cpp:69).
        engine::actor_set_164(h.creature, static_cast<f32>(hp));
    }
    if (set_mp) {
        // Clamped to 0..magic_top as in script_vars_b.cpp:70-76 and player_stats_b.cpp:52-58.
        const f32 top = hero_magic_max_val();
        f32 v = static_cast<f32>(mp);
        if (v < 0.0f) v = 0.0f;
        if (v > top) v = top;
        *reinterpret_cast<be<f32>*>(game::player_block_at(0x3f0)) = v;
    }
    if (set_orbs) {
        int64_t orbs = in.i64("red_orbs", 0);
        if (orbs < 0) orbs = 0;
        if (orbs > 60000) orbs = 60000;
        // player_set_orbs sets player block +0x3fc (player_frame.cpp:342, script_vars_b.cpp:84).
        game::player_set_orbs(h.ctl, static_cast<s32>(orbs));
    }
    if (set_rage) {
        // Rage meter at player block +0x3f4 is kept in 0..100; mirror player_rage_add (player.cpp:1225-1231)
        // by setting the rage-ready flag (ctl->_0c |= 0x40) when crossing the threshold at player block +0x2c4.
        f32 v = static_cast<f32>(rage);
        if (v < 0.0f) v = 0.0f;
        if (v > 100.0f) v = 100.0f;
        const f32 old_rage = f32(*reinterpret_cast<const be<f32>*>(game::player_block_at(0x3f4)));
        const f32 ready = f32(*reinterpret_cast<const be<f32>*>(game::player_block_at(0x2c4)));
        if (old_rage < ready && v >= ready) h.ctl->_0c = u32(h.ctl->_0c) | 0x40u;
        *reinterpret_cast<be<f32>*>(game::player_block_at(0x3f4)) = v;
    }
    // Ask player_hud to redraw the bars on the next frame (PlayerCtl +0x1b0; player_stats_b.cpp:61).
    at<be<u32>>(h.ctl, 0x1b0) = 1u;

    out.set_num("hero_health", f32(h.creature->_164));
    out.set_num("hero_health_max", f32(h.creature->_168));
    out.set_num("hero_magic", f32(*reinterpret_cast<const be<f32>*>(game::player_block_at(0x3f0))));
    out.set_num("hero_magic_max", hero_magic_max_val());
    out.set_int("red_orbs", u16(*reinterpret_cast<const be<u16>*>(game::player_block_at(0x3fc))));
    out.set_num("hero_rage", f32(*reinterpret_cast<const be<f32>*>(game::player_block_at(0x3f4))));
}

// 5. kill_hero
void cmd_kill_hero(const Args&, Reply& out) {
    const HeroRef h = find_hero();
    if (!h.valid()) {
        out.fail("no hero present");
        return;
    }
    // Same death path as GOWC_KILLHERO (player.cpp:508) and player_move_die (player.cpp:1817).
    engine::actor_set_164(h.creature, 0.0f);
    out.set_num("hero_health", f32(h.creature->_164));
}

// 6. give_orbs {amount}
void cmd_give_orbs(const Args& in, Reply& out) {
    if (!in.has("amount")) {
        out.fail("give_orbs requires amount");
        return;
    }
    const HeroRef h = find_hero();
    if (!h.valid()) {
        out.fail("no hero present");
        return;
    }
    if (!game::g_game_statics.game) {
        out.fail("game object not initialized");
        return;
    }
    const int64_t amount = in.i64("amount", 0);
    const int64_t cur = u16(*reinterpret_cast<const be<u16>*>(game::player_block_at(0x3fc)));
    int64_t next = cur + amount;
    if (next < 0) next = 0;
    if (next > 60000) next = 60000;
    game::player_set_orbs(h.ctl, static_cast<s32>(next));
    at<be<u32>>(h.ctl, 0x1b0) = 1u;
    const int64_t actual = u16(*reinterpret_cast<const be<u16>*>(game::player_block_at(0x3fc)));
    out.set_int("red_orbs", actual);
    out.set_int("added", actual - cur);
}

// 7. give_item {item, count?}
// Valid item/stat numbers from player_stat_get / player_item_add (player.cpp:1325-1445, player_stats_b.cpp:211-223).
bool parse_item_id(const Args& in, u32& stat_out) {
    const std::string s = in.str("item");
    if (!s.empty() && std::isalpha(static_cast<unsigned char>(s[0]))) {
        struct NamedItem {
            const char* name;
            u32 id;
        };
        static const NamedItem kItems[] = {
            {"lightning", 3}, {"poseidon", 3},   {"medusa", 4},          {"thunderbolt", 5},
            {"zeus", 5},      {"raise_dead", 6}, {"hades", 6},           {"berserk", 7},
            {"artemis", 7},   {"trident", 9},    {"gorgon_eye", 10},     {"health_orb", 10},
            {"phoenix_feather", 11}, {"magic_orb", 11}, {"muse_key", 14},
        };
        for (const auto& it : kItems) {
            if (sdk::stricmp(s.c_str(), it.name) == 0) {
                stat_out = it.id;
                return true;
            }
        }
        return false;
    }
    const int64_t v = in.i64("item", -1);
    switch (v) {
    case 3: case 4: case 5: case 6: case 7: case 9: case 10: case 11: case 14:
        stat_out = static_cast<u32>(v);
        return true;
    default:
        return false;
    }
}

void cmd_give_item(const Args& in, Reply& out) {
    if (!in.has("item")) {
        out.fail("give_item requires item (name or stat id 3..7, 9, 10, 11, 14)");
        return;
    }
    u32 stat = 0;
    if (!parse_item_id(in, stat)) {
        out.fail("unknown item (expected 3..7, 9, 10, 11, 14 or lightning/medusa/thunderbolt/raise_dead/berserk/trident/gorgon_eye/phoenix_feather/muse_key)");
        return;
    }
    const int64_t count = in.i64("count", 1);
    if (count < 1 || count > 100) {
        out.fail("count must be in 1..100");
        return;
    }
    const HeroRef h = find_hero();
    if (!h.valid()) {
        out.fail("no hero present");
        return;
    }
    if (!game::g_game_statics.game) {
        out.fail("game object not initialized");
        return;
    }
    // PC harness (no PS3 counterpart): clamp added count to player_stat_max (player_stats_b.cpp:226-233) so
    // muse_key (stat 14, cap 2) cannot wrap its u8 counter in player_item_add (player.cpp:1432-1435), and
    // reply `count` via player_stat_get (player_stats_b.cpp:211-223) alongside `level` (magics 3..7 only).
    const u32 cur = game::player_stat_get(h.ctl, stat);
    const u32 cap = game::player_stat_max(h.ctl, stat);
    const u32 room = (cur < cap) ? (cap - cur) : 0u;
    const s32 add = static_cast<s32>(std::min<int64_t>(count, static_cast<int64_t>(room)));
    const bool quiet = in.boolean("quiet", false);
    if (add > 0) {
        // Same path as GOWC_WARP "give STAT N" (player.cpp:603-609).
        game::player_item_add(h.ctl, stat, add, 0);
        // PC harness (no PS3 counterpart): when quiet=true, drop the held pickup banner queued into
        // g_page_stack by player_item_add (Gorgon Eye / Phoenix Feather / Muse Key) before the next frame
        // opens it and locks controls.
        if (quiet) {
            game::page_stack_reset();
        }
    }
    out.set_int("item", stat);
    out.set_int("level", game::player_item_level(h.ctl, stat));
    out.set_int("count", game::player_stat_get(h.ctl, stat));
    out.set_hex("items_owned", u16(*reinterpret_cast<const be<u16>*>(game::player_block_at(0x416))));
}

// 7b. hero_upgrade {blades?, lightning|poseidon?, medusa?, thunderbolt|zeus?, raise_dead|hades?, berserk|artemis?}
// PC harness (no PS3 counterpart): set weapon/magic upgrade levels (0-based, matching game_state and Game vars
// +0x1ec..+0x200) the same way the Power Up menu does: update player state bytes (+0x40c..+0x411), clear partial
// invested orb counts (+0x3fe..+0x408), sync to the Game object via player_hud_sync(), mark HUD redraw, and trigger
// player_items_frame() when playing so blade/magic WADs (R_Wpn*, R_Lghtn*, R_Medhd*, R_Thblt*, R_Rdead*, R_Brsrk*)
// reload to match.
void cmd_hero_upgrade(const Args& in, Reply& out) {
    if (movie_active()) {
        out.fail("cannot run while a movie is playing");
        return;
    }
    const s32 flow = current_flow_state();
    if ((flow != 11 && flow != 12 && flow != 13) || s32(game::g_checkpoint_load_step) >= 0) {
        out.fail("cannot upgrade hero while loading or outside gameplay (flow_state " + std::to_string(flow) + ")");
        return;
    }
    const HeroRef h = find_hero();
    if (!h.valid()) {
        out.fail("no hero present");
        return;
    }
    if (!game::g_game_statics.game) {
        out.fail("game object not initialized");
        return;
    }
    if (!game::g_level_system.levels[0] || !game::g_level_system.items[0]) {
        out.fail("level system not initialized");
        return;
    }

    struct SlotSpec {
        const char* key;
        const char* alias;
        u32 level_off;   // player_block_at offset (0x40c..0x411)
        u32 orb_off;     // partial invested orbs u16 (0x3fe..0x408)
        int64_t max_lv;  // 5 for blades (0..4 Chaos Lv1..5, 5 Athena), 2 for magics/Artemis (Lv1..3)
    };
    static const SlotSpec kSpecs[] = {
        {"lightning",   "poseidon", 0x40c, 0x3fe, 2},
        {"medusa",      nullptr,    0x40d, 0x400, 2},
        {"thunderbolt", "zeus",     0x40e, 0x402, 2},
        {"raise_dead",  "hades",    0x40f, 0x404, 2},
        {"berserk",     "artemis",  0x410, 0x406, 2},
        {"blades",      nullptr,    0x411, 0x408, 5},
    };

    bool present[6] = {};
    u8 target[6] = {};
    bool any = false;
    bool clamped = false;
    for (size_t i = 0; i < 6; ++i) {
        const bool has_k = in.has(kSpecs[i].key);
        const bool has_a = kSpecs[i].alias && in.has(kSpecs[i].alias);
        if (has_k && has_a) {
            out.fail(std::string("specify only one of ") + kSpecs[i].key + " or " + kSpecs[i].alias);
            return;
        }
        if (!has_k && !has_a) continue;
        const char* used = has_k ? kSpecs[i].key : kSpecs[i].alias;
        const int64_t raw = in.i64(used, INT64_MIN);
        if (raw == INT64_MIN) {
            out.fail(std::string(used) + " must be an integer");
            return;
        }
        int64_t v = raw;
        if (v < 0) {
            v = 0;
            clamped = true;
        } else if (v > kSpecs[i].max_lv) {
            v = kSpecs[i].max_lv;
            clamped = true;
        }
        present[i] = true;
        target[i] = static_cast<u8>(v);
        any = true;
    }
    if (!any) {
        out.fail("hero_upgrade requires at least one of blades, lightning/poseidon, medusa, thunderbolt/zeus, "
                 "raise_dead/hades, berserk/artemis");
        return;
    }

    for (size_t i = 0; i < 6; ++i) {
        if (!present[i]) continue;
        *game::player_block_at(kSpecs[i].level_off) = target[i];
        *reinterpret_cast<be<u16>*>(game::player_block_at(kSpecs[i].orb_off)) = 0u;
    }
    // Sync to Game object variables (+0x1d4..+0x200) so Power Up menu, move list, and player_items_frame agree.
    game::player_hud_sync(h.ctl);
    at<be<u32>>(h.ctl, 0x1b0) = 1u;
    if (flow == 11) {
        game::player_items_frame(h.ctl);
    }

    out.set_int("blades_level", *game::player_block_at(0x411));
    std::string mlv = "{";
    mlv += "\"lightning\":" + std::to_string(*game::player_block_at(0x40c));
    mlv += ",\"medusa\":" + std::to_string(*game::player_block_at(0x40d));
    mlv += ",\"thunderbolt\":" + std::to_string(*game::player_block_at(0x40e));
    mlv += ",\"raise_dead\":" + std::to_string(*game::player_block_at(0x40f));
    mlv += ",\"berserk\":" + std::to_string(*game::player_block_at(0x410));
    mlv += "}";
    out.set_raw("magic_levels", mlv);
    out.set_bool("clamped", clamped);
}

// 8. creatures {filter?, include_dead?, alive_only?, limit?}
// Walks g_hero_statics + 0x38c, the doubly-linked list of every live EnemyAi (hero_viewport.cpp:54,80,
// enemy_ai.cpp:286,327,1322, player_targets.cpp:233).
void cmd_creatures(const Args& in, Reply& out) {
    const std::string filter = in.str("filter");
    // PC harness (no PS3 counterpart): default include_dead=false; keep accepting legacy alive_only when
    // include_dead is omitted.
    bool include_dead = false;
    if (in.has("include_dead")) {
        include_dead = in.boolean("include_dead", false);
    } else if (in.has("alive_only")) {
        include_dead = !in.boolean("alive_only", true);
    }
    int64_t limit = in.i64("limit", 100);
    if (limit < 1) limit = 1;
    if (limit > 256) limit = 256;

    auto* head = reinterpret_cast<game::ListHead*>(reinterpret_cast<u8*>(&game::g_hero_statics) + 0x38c);
    if (!head->next) {
        out.set_int("total", 0);
        out.set_int("count", 0);
        out.set_raw("creatures", "[]");
        return;
    }

    const HeroRef hero = find_hero();
    const f32 hx = hero.valid() ? f32(hero.instance->local.m[12]) : 0.0f;
    const f32 hy = hero.valid() ? f32(hero.instance->local.m[13]) : 0.0f;
    const f32 hz = hero.valid() ? f32(hero.instance->local.m[14]) : 0.0f;

    std::string arr = "[";
    int total = 0;
    int shown = 0;
    int walked = 0;
    for (game::ListHead* n = head->next.get(); n && n != head && walked < 512; n = n->next.get(), ++walked) {
        auto* ai = ptr<foe::EnemyAi>(u32(at_c<be<u32>>(n, 8)));
        if (!ai) continue;
        rope::Creature* c = ai->creature.get();
        if (!c) continue;
        engine::Instance* inst = c->instance.get();
        if (!inst) continue;

        const f32 hp = f32(c->_164);
        const f32 hp_max = f32(c->_168);
        if (!include_dead && hp <= 0.0f) continue;

        const std::string name = instance_def_name(inst);
        if (!icontains(name, filter)) continue;

        ++total;
        if (shown >= limit) continue;
        if (shown > 0) arr += ',';
        const double pos[3] = {f32(inst->local.m[12]), f32(inst->local.m[13]), f32(inst->local.m[14])};
        arr += "{\"name\":" + json_quote(name);
        arr += ",\"addr\":" + json_hex32(addr_of(c));
        arr += ",\"instance\":" + json_hex32(addr_of(inst));
        arr += ",\"ai\":" + json_hex32(addr_of(ai));
        arr += ",\"pos\":" + json_array(pos, 3);
        arr += ",\"health\":" + json_num(hp);
        arr += ",\"health_max\":" + json_num(hp_max);
        arr += ",\"state\":" + json_hex32(u32(c->state));
        arr += ",\"flags\":" + json_hex32(u32(c->flags));
        arr += ",\"ai_mode\":" + std::to_string(u16(ai->mode));
        arr += ",\"team\":" + std::to_string(u32(ai->team));
        arr += ",\"active\":";
        arr += (u16(inst->state) & engine::kObjStateActive) ? "true" : "false";
        if (hero.valid()) {
            const double dx = pos[0] - hx, dy = pos[1] - hy, dz = pos[2] - hz;
            arr += ",\"dist\":" + json_num(std::sqrt(dx * dx + dy * dy + dz * dz));
        }
        arr += "}";
        ++shown;
    }
    arr += "]";
    out.set_int("total", total);
    out.set_int("count", shown);
    out.set_raw("creatures", arr);
}

// 9. instances {filter?, limit?, near_hero?}
// PC harness (no PS3 counterpart): walks class 1's active InstanceLevel trees once in pre-order (mirroring
// NodeWalk / instance_set_nth in src/gow1/engine/world_class.cpp:1008-1069) with a hard iteration cap.
void cmd_instances(const Args& in, Reply& out) {
    engine::ObjClass* c1 = g_006cffd0[engine::kClassInstance].get();
    if (!c1) {
        out.fail("instance manager not initialized");
        return;
    }
    engine::LevelSet* ls = engine::lset(c1);
    if (!ls->banks || u32(ls->bank) >= u32(ls->bank_count)) {
        out.fail("instance level set not ready");
        return;
    }
    const engine::Bank& bk = ls->banks.get()[u32(ls->bank)];
    if (!bk.items || u32(ls->base_slot) >= u32(bk.cap) || !bk.items.get()[u32(ls->base_slot)]) {
        out.fail("instance base level not ready");
        return;
    }

    const std::string filter = in.str("filter");
    int64_t limit = in.i64("limit", 50);
    if (limit < 1) limit = 1;
    if (limit > 200) limit = 200;
    const bool has_near = in.has("near_hero");
    const double near_radius = has_near ? in.f64("near_hero", NAN) : 0.0;
    if (has_near && (!std::isfinite(near_radius) || near_radius < 0.0)) {
        out.fail("near_hero must be a non-negative finite number (radius)");
        return;
    }

    const HeroRef hero = find_hero();
    if (has_near && !hero.valid()) {
        out.fail("near_hero requires hero to be present");
        return;
    }
    const f32 hx = hero.valid() ? f32(hero.instance->local.m[12]) : 0.0f;
    const f32 hy = hero.valid() ? f32(hero.instance->local.m[13]) : 0.0f;
    const f32 hz = hero.valid() ? f32(hero.instance->local.m[14]) : 0.0f;

    struct Row {
        engine::Instance* inst;
        std::string name;
        double wpos[3];
        double dist;
    };
    struct WalkFrame {
        engine::LevelNodeRing* head;
        engine::LevelNodeRing* cursor;
    };

    constexpr int kMaxWalk = 16384;
    constexpr int kMaxLevels = 1024;
    engine::ObjClass* base = engine::sub_at(ls, ls->base_slot);
    std::vector<Row> rows;
    rows.reserve(64);
    int64_t total_matching = 0;
    int walked = 0;
    int levels_walked = 0;

    for (engine::ObjLink* k = base ? base->active.get() : nullptr;
         k && walked < kMaxWalk && levels_walked < kMaxLevels;
         k = k->next.get(), ++levels_walked) {
        auto* il = reinterpret_cast<engine::InstanceLevel*>(engine::sub_of_hdr(engine::obj_from_active_link(k)));
        if (!il || !il->root) continue;
        auto* root = reinterpret_cast<engine::LevelNode*>(il->root.get());
        engine::LevelNodeRing* ring = root->children.get();
        if (!ring || !ring->next || ring->next.get() == ring) continue;

        WalkFrame stack[32];
        int top = 0;
        stack[0] = {ring, ring->next.get()};
        while (top >= 0 && walked < kMaxWalk) {
            engine::LevelNodeRing* cur = stack[top].cursor;
            if (!cur || cur == stack[top].head) {
                --top;
                if (top >= 0 && stack[top].cursor) stack[top].cursor = stack[top].cursor->next.get();
                continue;
            }
            ++walked;
            engine::Instance* inst = cur->node.get();
            if (inst) {
                std::string nm = instance_def_name(inst);
                if (icontains(nm, filter)) {
                    // PC harness (no PS3 counterpart): Instance::world is stale when unparented
                    // (s16(joint) == kJointNone) or never stamped (stamp == 0); fall back to local
                    // (src/engine/engine/object.cpp:54-107, src/gow1/engine/object.h:113-122).
                    const bool has_world = (s16(inst->joint) != engine::kJointNone) && (u64(inst->stamp) != 0);
                    const engine::Mat4& wm = has_world ? inst->world : inst->local;
                    const double wx = f32(wm.m[12]);
                    const double wy = f32(wm.m[13]);
                    const double wz = f32(wm.m[14]);
                    double d = 0.0;
                    if (hero.valid()) {
                        const double dx = wx - hx;
                        const double dy = wy - hy;
                        const double dz = wz - hz;
                        d = std::sqrt(dx * dx + dy * dy + dz * dz);
                    }
                    if (!has_near || d <= near_radius) {
                        ++total_matching;
                        if (has_near || static_cast<int64_t>(rows.size()) < limit) {
                            rows.push_back({inst, std::move(nm), {wx, wy, wz}, d});
                        }
                    }
                }
            }
            auto* child = inst ? reinterpret_cast<engine::LevelNodeRing*>(inst->scene_list.get()) : nullptr;
            if (child && child->next && child->next.get() != child && top + 1 < 32) {
                ++top;
                stack[top] = {child, child->next.get()};
            } else {
                stack[top].cursor = cur->next.get();
                while (top >= 0 && (!stack[top].cursor || stack[top].cursor == stack[top].head)) {
                    --top;
                    if (top >= 0 && stack[top].cursor) stack[top].cursor = stack[top].cursor->next.get();
                }
            }
        }
    }

    if (has_near) {
        std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.dist < b.dist; });
        if (static_cast<int64_t>(rows.size()) > limit) rows.resize(static_cast<size_t>(limit));
    }

    std::string arr = "[";
    for (size_t i = 0; i < rows.size(); ++i) {
        const engine::Instance* inst = rows[i].inst;
        const double lpos[3] = {f32(inst->local.m[12]), f32(inst->local.m[13]), f32(inst->local.m[14])};
        if (i > 0) arr += ',';
        arr += "{\"name\":" + json_quote(rows[i].name);
        arr += ",\"addr\":" + json_hex32(addr_of(inst));
        arr += ",\"active\":";
        arr += (u16(inst->state) & engine::kObjStateActive) ? "true" : "false";
        arr += ",\"flags\":" + json_hex32(u32(inst->flags));
        // +0xec: instance kind flags (player.cpp:663,666).
        arr += ",\"kflags\":" + json_hex32(u32(at_c<be<u32>>(inst, 0xec)));
        arr += ",\"pos\":" + json_array(lpos, 3);
        arr += ",\"world\":" + json_array(rows[i].wpos, 3);
        if (hero.valid()) arr += ",\"dist\":" + json_num(rows[i].dist);
        arr += "}";
    }
    arr += "]";
    out.set_int("total", total_matching);
    out.set_int("shown", static_cast<int64_t>(rows.size()));
    out.set_raw("instances", arr);
}

// 10. script_vars {include_level?}
// Lists named GlobalData variables (g_script_variables.globals[0..0x7f]; player.cpp:855-858, script_vars.cpp:67-92)
// and optionally active LevelData slots (g_script_variables.levels[0..level_next-1]; script_vars.cpp:56-63,144-171).
void cmd_script_vars(const Args& in, Reply& out) {
    const game::ScriptVariables& sv = game::g_script_variables;
    const bool include_level = in.boolean("include_level", false);

    std::string gjson = "[";
    bool first = true;
    for (u32 i = 0; i < 0x80u; ++i) {
        const game::GlobalVar& g = sv.globals[i];
        if (g.name[0] == '\0') continue;
        if (!first) gjson += ',';
        first = false;
        gjson += "{\"index\":" + std::to_string(i);
        gjson += ",\"name\":" + json_quote(bounded_str(g.name, sizeof(g.name)));
        gjson += ",\"type\":" + json_quote(script_type_name(g.type));
        gjson += ",\"value\":" + format_script_value_json(g.type, u32(g.value), &sv.global_strings[0][0]);
        gjson += ",\"raw\":" + std::to_string(u32(g.value)) + "}";
    }
    gjson += "]";
    out.set_int("global_count", s32(sv.global_count));
    out.set_raw("globals", gjson);

    // Visited records' LevelData ranges (words[6] = base slot, words[7] = count; script_vars.cpp:56-60).
    const s32 lnext = std::clamp<s32>(s32(sv.level_next), 0, 0x500);
    out.set_int("level_next", lnext);
    std::string rjson = "[";
    for (int r = 0; r < 2; ++r) {
        const game::VisitedRecord& rec = game::g_visited_records[r];
        std::string lname;
        if (const engine::ObjClass* lv = rec.level.get()) {
            const auto* wl = reinterpret_cast<const engine::WorldLevel*>(lv);
            if (wl->def) {
                const char* nm = wl->def->name;
                // LevelObjDef::name is 0x18 bytes (level_set.h:95); skipping "WAD_" leaves 0x14 bytes.
                size_t cap = sizeof(wl->def->name);
                if (std::strncmp(nm, "WAD_", 4) == 0) {
                    nm += 4;
                    cap -= 4;
                }
                lname = bounded_str(nm, cap);
            }
        }
        if (r > 0) rjson += ',';
        rjson += "{\"record\":" + std::to_string(r);
        rjson += ",\"level\":" + json_quote(lname);
        rjson += ",\"base\":" + std::to_string(u32(rec.words[6]));
        rjson += ",\"count\":" + std::to_string(u32(rec.words[7])) + "}";
    }
    rjson += "]";
    out.set_raw("level_records", rjson);

    if (include_level) {
        std::string ljson = "[";
        for (s32 i = 0; i < lnext; ++i) {
            const game::LevelVar& lv = sv.levels[i];
            // Only the low 2 bits (type) of name_type are read safely: the upper 30 bits shift out the top 2 bits
            // of the pointer (script_vars.cpp:96) and may point into an unloaded level.
            const u8 type = static_cast<u8>(u32(lv.name_type) & 3u);
            if (i > 0) ljson += ',';
            ljson += "{\"slot\":" + std::to_string(i);
            ljson += ",\"type\":" + json_quote(script_type_name(type));
            ljson += ",\"value\":" + format_script_value_json(type, u32(lv.value), nullptr);
            ljson += ",\"raw\":" + std::to_string(u32(lv.value)) + "}";
        }
        ljson += "]";
        out.set_raw("levels", ljson);
    }
}

// 11. script_var_get {name? | slot?}
void cmd_script_var_get(const Args& in, Reply& out) {
    const game::ScriptVariables& sv = game::g_script_variables;
    if (in.has("slot")) {
        const int64_t slot = in.i64("slot", -1);
        if (slot < 0 || slot >= 0x500) {
            out.fail("LevelData slot must be in 0..1279");
            return;
        }
        const game::LevelVar& lv = sv.levels[slot];
        const u8 type = static_cast<u8>(u32(lv.name_type) & 3u);
        out.set_str("scope", "level");
        out.set_int("slot", slot);
        out.set_str("type", script_type_name(type));
        out.set_raw("value", format_script_value_json(type, u32(lv.value), nullptr));
        out.set_int("raw", u32(lv.value));
        return;
    }
    if (!in.has("name")) {
        out.fail("script_var_get requires name (GlobalData) or slot (LevelData)");
        return;
    }
    const std::string name = in.str("name");
    for (u32 i = 0; i < 0x80u; ++i) {
        const game::GlobalVar& g = sv.globals[i];
        if (g.name[0] == '\0') continue;
        const std::string gname = bounded_str(g.name, sizeof(g.name));
        if (gname == name) {
            out.set_str("scope", "global");
            out.set_int("index", i);
            out.set_str("name", gname);
            out.set_str("type", script_type_name(g.type));
            out.set_raw("value", format_script_value_json(g.type, u32(g.value), &sv.global_strings[0][0]));
            out.set_int("raw", u32(g.value));
            return;
        }
    }
    out.fail("no GlobalData variable named '" + name + "'");
}

// 12. script_var_set {name? | slot?, value}
void cmd_script_var_set(const Args& in, Reply& out) {
    if (!in.has("value")) {
        out.fail("script_var_set requires value");
        return;
    }
    game::ScriptVariables& sv = game::g_script_variables;
    if (in.has("slot")) {
        // PC harness (no PS3 counterpart): reject slots >= sv.level_next (script_vars.cpp:58-62) and
        // kScriptString LevelData slots, whose value is a raw 32-bit pointer read by script_vm.cpp:164,256.
        const s32 lnext = std::clamp<s32>(s32(sv.level_next), 0, 0x500);
        const int64_t slot = in.i64("slot", -1);
        if (lnext <= 0) {
            out.fail("no active LevelData slots");
            return;
        }
        if (slot < 0 || slot >= lnext) {
            out.fail("LevelData slot must be in 0.." + std::to_string(lnext - 1));
            return;
        }
        game::LevelVar& lv = sv.levels[slot];
        const u8 type = static_cast<u8>(u32(lv.name_type) & 3u);
        if (type == engine::kScriptString) {
            out.fail("cannot write string-typed LevelData slot (holds a 32-bit string pointer)");
            return;
        }
        u32 raw = 0;
        if (type == engine::kScriptFloat) {
            const double d = in.f64("value", NAN);
            if (!std::isfinite(d)) {
                out.fail("float value must be finite");
                return;
            }
            const f32 f = static_cast<f32>(d);
            std::memcpy(&raw, &f, 4);
        } else if (type == engine::kScriptBool) {
            raw = in.boolean("value", false) ? 1u : 0u;
        } else {
            raw = static_cast<u32>(static_cast<s32>(in.i64("value", 0)));
        }
        // Same store as GOWC_WARP "lset SLOT V" (player.cpp:875) and level_data_write (script_vars.cpp:166).
        lv.value = raw;
        out.set_str("scope", "level");
        out.set_int("slot", slot);
        out.set_str("type", script_type_name(type));
        out.set_raw("value", format_script_value_json(type, raw, nullptr));
        out.set_int("raw", raw);
        return;
    }
    if (!in.has("name")) {
        out.fail("script_var_set requires name (GlobalData) or slot (LevelData)");
        return;
    }
    const std::string name = in.str("name");
    for (u32 i = 0; i < 0x80u; ++i) {
        game::GlobalVar& g = sv.globals[i];
        if (g.name[0] == '\0') continue;
        const std::string gname = bounded_str(g.name, sizeof(g.name));
        if (gname != name) continue;
        // Same write rules as global_data_write (script_vars.cpp:130-140) and GOWC_WARP "gset" (player.cpp:867).
        if (g.type == engine::kScriptString) {
            const u32 off = u32(g.value);
            if (off > 0xf0u) {
                out.fail("GlobalData string offset out of range");
                return;
            }
            const std::string val = in.str("value");
            char* dst = &sv.global_strings[0][0] + off;
            std::strncpy(dst, val.c_str(), 0x0f);
            dst[0x0f] = '\0';
        } else if (g.type == engine::kScriptFloat) {
            const double d = in.f64("value", NAN);
            if (!std::isfinite(d)) {
                out.fail("float value must be finite");
                return;
            }
            const f32 f = static_cast<f32>(d);
            u32 raw = 0;
            std::memcpy(&raw, &f, 4);
            g.value = raw;
        } else if (g.type == engine::kScriptBool) {
            g.value = in.boolean("value", false) ? 1u : 0u;
        } else {
            g.value = static_cast<u32>(static_cast<s32>(in.i64("value", 0)));
        }
        out.set_str("scope", "global");
        out.set_int("index", i);
        out.set_str("name", bounded_str(g.name, sizeof(g.name)));
        out.set_str("type", script_type_name(g.type));
        out.set_raw("value", format_script_value_json(g.type, u32(g.value), &sv.global_strings[0][0]));
        out.set_int("raw", u32(g.value));
        return;
    }
    out.fail("no GlobalData variable named '" + name + "'");
}

// 13. levels
void cmd_levels(const Args&, Reply& out) {
    const game::LevelSystem& ls = game::g_level_system;
    out.set_str("current", current_level_name());
    out.set_raw("slots", build_level_slots_json());

    std::string ajson = "[";
    bool afirst = true;
    for (int i = 0; i < 4; ++i) {
        const game::AreaSlot* a = ls.areas[i].get();
        if (!a) continue;
        const u32 fl = u32(a->flags);
        if (!afirst) ajson += ',';
        afirst = false;
        ajson += "{\"slot\":" + std::to_string(i);
        ajson += ",\"name\":" + json_quote(bounded_str(a->name, sizeof(a->name)));
        ajson += ",\"flags\":" + std::to_string(fl);
        ajson += ",\"loading\":";
        ajson += (fl & game::kSlotLoading) ? "true" : "false";
        ajson += ",\"loaded\":";
        ajson += (fl & game::kSlotLoaded) ? "true" : "false";
        ajson += "}";
    }
    ajson += "]";
    out.set_raw("areas", ajson);

    if (const game::HeroSlot* hs = ls.hero.get()) {
        const u32 fl = u32(hs->flags);
        std::string hjson = "{\"index\":" + std::to_string(s32(hs->index));
        hjson += ",\"flags\":" + std::to_string(fl);
        hjson += ",\"loading\":";
        hjson += (fl & game::kSlotLoading) ? "true" : "false";
        hjson += ",\"loaded\":";
        hjson += (fl & game::kSlotLoaded) ? "true" : "false";
        hjson += "}";
        out.set_raw("hero", hjson);
    }

    out.set_bool("shell_loaded", u32(ls.shell_loaded) != 0);
    out.set_int("queue_cmd", u32(ls.command));
    out.set_int("queue_count", s32(ls.count));
    out.set_bool("queue_paused", u32(ls.paused) != 0);
    out.set_str("waiting_for", bounded_str(reinterpret_cast<const char*>(g_00505040), 0x10));

    // Visited levels table at g_005615d0 (+0 count, +4 {char name[12], be<s32> id}[0x78]; visited_levels_b.cpp:16-31).
    const u32 vcount = std::min<u32>(u32(at_c<be<u32>>(g_005615d0, 0)), 0x78u);
    std::vector<std::string> visited;
    visited.reserve(vcount);
    for (u32 i = 0; i < vcount; ++i) {
        const char* nm = reinterpret_cast<const char*>(g_005615d0 + 4 + i * 0x10);
        std::string s = bounded_str(nm, 0x0c);
        if (!s.empty()) visited.push_back(std::move(s));
    }
    out.set_raw("visited", json_array(visited));
}

// 14. level_load {name, from?}
void cmd_level_load(const Args& in, Reply& out) {
    if (movie_active()) {
        out.fail("cannot run while a movie is playing");
        return;
    }
    if (!in.has("name")) {
        out.fail("level_load requires name (e.g. athn02a)");
        return;
    }
    const std::string name = in.str("name");
    if (name.empty() || name.size() >= 10) {
        out.fail("level name must be 1..9 characters");
        return;
    }
    for (char ch : name) {
        if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '_') {
            out.fail("level name may only contain letters, digits, and '_'");
            return;
        }
    }
    // PC harness (no PS3 counterpart): resource WADs (R_Shell, R_Perm, R_Hero*, area WADs...) have no level
    // script to clear flow+0xb8 (game_flow.cpp:653,672), so loading one wedges state 9 forever.
    if (name.size() >= 2 && (name[0] == 'r' || name[0] == 'R') && name[1] == '_') {
        out.fail("resource WADs (R_*) cannot be loaded as levels: " + name);
        return;
    }
    if (!is_known_level_wad(name.c_str())) {
        out.fail("unknown level WAD: " + name);
        return;
    }
    if (!game::g_game_statics.game || !game::g_level_system.levels[0] || !game::g_level_system.levels[1]) {
        out.fail("level system not initialized");
        return;
    }
    // PC harness (no PS3 counterpart): LevelSystem::queue holds 32 entries and level_post (level_queue.cpp:313)
    // does not check capacity; require room before posting load/unload/area commands.
    if (s32(game::g_level_system.count) > 24) {
        out.fail("level queue is full (count " + std::to_string(s32(game::g_level_system.count)) + ")");
        return;
    }

    const std::string from = in.str("from");
    const s32 flow = current_flow_state();
    if (flow == 3) {
        // Main menu (game_flow_menu_frame, game_flow.cpp:529-535): writing a pointer to the level name into
        // g_0053b060 + 0xcc runs the game's built-in bonus-level start (fade out -> hero load -> level load).
        // Clear flow+0xc4 so state 8 (game_flow.cpp:975) runs level_load_fresh rather than checkpoint_restart.
        gow1_clear_pending_motion();
        std::strncpy(g_bonus_level_name, name.c_str(), sizeof(g_bonus_level_name) - 1);
        g_bonus_level_name[sizeof(g_bonus_level_name) - 1] = '\0';
        std::strncpy(g_level_load_from_buf, from.c_str(), sizeof(g_level_load_from_buf) - 1);
        g_level_load_from_buf[sizeof(g_level_load_from_buf) - 1] = '\0';
        g_level_load_pending = true;
        at<be<u32>>(g_0053b060, 0xc4) = 0u;
        at<be<u32>>(g_0053b060, 0xcc) = addr_of(g_bonus_level_name);
        out.set_str("level", name);
        out.set_str("mode", "menu_bonus");
        return;
    }
    if (flow == 11) {
        // Playing (state 0xb): verify hero exists, is alive, and no non-level queue command is running.
        const HeroRef h = find_hero();
        if (!h.valid()) {
            out.fail("no hero present");
            return;
        }
        // PC harness (no PS3 counterpart): game_flow_level_in_frame (game_flow.cpp:734) returns early while
        // actor->_164 < 1.0f, and game_flow_death (game_flow.cpp:919) only runs in state 11 -> state 9 hangs.
        if (f32(h.creature->_164) < 1.0f) {
            out.fail("cannot load level while hero is dead (health < 1)");
            return;
        }
        const u32 qcmd = u32(game::g_level_system.command);
        if (qcmd != 0 && qcmd != game::kLevelCmdLoadPump && qcmd != game::kLevelCmdLoadAreaPump) {
            out.fail("level queue is busy (command " + std::to_string(qcmd) + ")");
            return;
        }
        // Same teardown and load transition used by game_flow_continue / game_flow_saved_game_frame
        // (game_flow.cpp:945-969): unload both slots, load `name` fresh into slot 0, enter state 9.
        gow1_clear_pending_motion();
        game::page_stack_reset();
        game::prompts_reset();
        game::game_prompt_drop(game::g_game_statics.game.get(), 0);
        if (auto* mp = game::music_player()) game::music_player_stop(mp, 0.0f);
        game::script_movie_cancel();
        game::controls_lock_set(0, 0);
        std::strncpy(g_00505720, name.c_str(), 9);
        g_00505720[9] = '\0';
        std::strncpy(g_level_load_from_buf, from.c_str(), sizeof(g_level_load_from_buf) - 1);
        g_level_load_from_buf[sizeof(g_level_load_from_buf) - 1] = '\0';
        g_level_load_pending = true;
        at<be<u32>>(g_0053b060, 0xc4) = 0u;
        at<be<u32>>(g_0053b060, 0x90) = 1u;
        game::level_load_fresh(g_00505720, nullptr, 0);
        game::game_flow_level_start(1, 0);
        out.set_str("level", name);
        out.set_str("mode", "playing_fresh");
        return;
    }
    out.fail("level_load only supported in menu (flow_state 3) or playing (flow_state 11), currently " +
             std::to_string(flow) + " (" + flow_state_name(flow) + ")");
}

// 15. checkpoint_save
void cmd_checkpoint_save(const Args&, Reply& out) {
    if (movie_active()) {
        out.fail("cannot run while a movie is playing");
        return;
    }
    if (current_flow_state() != 11) {
        out.fail("checkpoint_save requires playing state (flow_state 11)");
        return;
    }
    const HeroRef h = find_hero();
    if (!h.valid()) {
        out.fail("no hero present");
        return;
    }
    // PC harness (no PS3 counterpart): game_save_write (game_start.cpp:457-471) -> save_snapshot_write
    // (game_start.cpp:380-404) -> hero_cam_snapshot (hero_camera.cpp:1019-1027) and music_snapshot
    // (behaviours.cpp:132) dereference g_game_statics.game, music_player(), g_hero_cam, and *(g_hero_cam+0x50)
    // unchecked; verify all of them before calling checkpoint_save().
    if (!game::g_game_statics.game) {
        out.fail("game object not initialized");
        return;
    }
    if (!game::music_player()) {
        out.fail("music player not initialized");
        return;
    }
    if (!game::g_level_system.levels[0] || !game::g_level_system.levels[1]) {
        out.fail("level system not initialized");
        return;
    }
    u8* cam = ptr<u8>(u32(g_hero_cam));
    const u32 cam_def = cam ? u32(at_c<be<u32>>(cam, 0x50)) : 0u;
    if (!cam || cam_def == 0u || !g_006cffd0[engine::kClassInstance] ||
        u32(at_c<be<u32>>(ptr<u8>(cam_def), 0x18)) == 0u) {
        out.fail("hero camera not ready for checkpoint save");
        return;
    }
    // Mirror checkpoint_reach (game_start.cpp:594-599): update hero start transform (creature +8) before saving.
    const engine::Mat4 m = h.instance->local;
    std::memcpy(reinterpret_cast<u8*>(h.creature) + 8, &m, sizeof(m));
    const s32 bytes = game::checkpoint_save();
    if (bytes < 0) {
        out.fail("checkpoint_save failed (save buffer full)");
        return;
    }
    out.set_int("bytes", bytes);
    out.set_str("level", current_level_name());
}

// 17. movie_play {name}: a full-motion movie through the level script's own path (script_start.cpp movie_play,
// the one a script's PlayMovie takes): the script entity frame starts it, the game waits on it, and play goes on
// after it ends or is skipped (start). {skippable=true}: start skips it even when it was not seen before.
// The movies on the disc (gow1.psarc /_movies/*.m2v)
const char* const kKnownMovies[] = {
    "a01mp01", "a01mp02",  "a01mp03",  "a01mp04", "a01mp05",  "a02mp02", "a03mp01", "a03mp02",  "a04mp01",
    "a04mp04", "a06mp01",  "a06mp02",  "a06mp03", "a06mp04",  "a06mp05", "a06mp05b", "a07mp01", "a07mp04",
    "a07mp05", "ballway",  "bonus01",  "bonus03", "bonus06",  "bonus10", "bonus12", "bonus14",  "bonus16",
    "bonus17", "bonus18",  "bonus19",  "bonus20", "bonus21",  "bonus24", "bonus25", "d01mp01",  "d01mp02",
    "d01mp03", "h01mp03",  "ma360",    "magicbzk", "magicrtd", "matbolt", "mewintro", "p00mp02", "p00mp03",
    "p00mp04", "p01mp01",  "p02mp01",  "p02mp02", "p03mp06",  "p03mp07", "p03mp98", "p04mp05",  "p06mp01",
    "satintro", "semo01",  "semo02",   "semo03",  "semo04",   "semo05",  "semo06",  "semo07",   "semo08",
    "semo09",  "semo10",   "semo13",   "skdintro",
};
void cmd_movie_play(const Args& in, Reply& out) {
    const std::string name = in.str("name");
    const char* known = nullptr;
    for (const char* m : kKnownMovies)
        if (sdk::stricmp(m, name.c_str()) == 0) known = m;
    if (!known) {
        out.fail("unknown movie: " + name + " (a01mp01..a07mp05, d01mp01..03, p00mp02..p06mp01, h01mp03, bonus01..25, "
                 "semo01..13, ...)");
        return;
    }
    if (movie_active() || game::g_script_variables.movie_name[0] != 0) {
        out.fail("a movie is already playing or queued");
        return;
    }
    const s32 flow = current_flow_state();
    if (flow != 3 && flow != 11) {
        out.fail("movie_play only supported in menu (flow_state 3) or playing (flow_state 11), currently " +
                 std::to_string(flow) + " (" + flow_state_name(flow) + ")");
        return;
    }
    // movie_request (script_start.cpp:54) makes room by unloading the level slot the running script object is
    // not in when the Levels heap is short; there is no running script object here, so only play with room.
    mem::Heap* heap = game::g_level_system.levels_heap.get();
    if (!heap || s32(mem::heap_largest_free(heap, 8)) <= 0x31e417) {
        out.fail("not enough free memory in the Levels heap to stream a movie here");
        return;
    }
    // the third argument (ScriptEntityLists::_e0) only makes the movie skippable (script_requests.cpp:124); without
    // it only a movie seen before may be skipped
    const bool skippable = in.boolean("skippable", true);
    game::movie_play(known, 0, skippable ? 1u : 0u);
    out.set_str("movie", known);
    out.set_bool("skippable", skippable);
}

// 16. checkpoint_reload
void cmd_checkpoint_reload(const Args&, Reply& out) {
    if (movie_active()) {
        out.fail("cannot run while a movie is playing");
        return;
    }
    const s32 flow = current_flow_state();
    if (flow != 11 && flow != 12 && flow != 14) {
        out.fail("checkpoint_reload requires playing, pause, or death state (11/12/14), currently " +
                 std::to_string(flow));
        return;
    }
    // game_save_write writes magic 0xcafebad1 at byte 0 of g_save_data_buffer (game_start.cpp:458,515).
    if (u32(*reinterpret_cast<const be<u32>*>(game::g_save_data_buffer)) != 0xcafebad1u) {
        out.fail("no valid checkpoint in memory");
        return;
    }
    if (!game::g_game_statics.game || !game::music_player() ||
        !game::g_level_system.levels[0] || !game::g_level_system.levels[1]) {
        out.fail("game systems not initialized");
        return;
    }
    if (s32(game::g_level_system.count) > 24) {
        out.fail("level queue is full (count " + std::to_string(s32(game::g_level_system.count)) + ")");
        return;
    }
    // PC harness (no PS3 counterpart): mirror the state-specific exit work before game_flow_continue().
    if (flow == 12) {
        // game_flow_pause_frame (game_flow.cpp:819): restore game+0x1bc from flow+0x28.
        at<be<u32>>(game::g_game_statics.game.get(), 0x1bc) = u32(at_c<be<u32>>(g_0053b060, 0x28));
    } else if (flow == 14) {
        // game_flow_death_frame (game_flow.cpp:1009,1014): clear the death timer/pause flag, restore the
        // music mix, and stop any active death screen fade (screen_fade.cpp:173-204; there is no fade_stop()).
        game::death_timer_clear();
        auto& fade_keys = *reinterpret_cast<render::FadeKeys*>(g_0069e5f4);
        fade_keys.total = 0.0f;
        render::FadeOutput& fo = render::fade_output();
        fo.time = -1.0f;
        fo.state = 0u;
        fo.request = 0;
        fo.dirty = 1u;
        if (auto* mp = game::music_player()) game::music_player_set_mix(1.0f, mp, 0);
    }
    gow1_clear_pending_motion();
    game::game_flow_continue();
    out.set_bool("reloading", true);
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------
// Internal hooks called by GOW1 game code

bool gow1_take_warp(float& x, float& y, float& z) {
    if (!g_pending_warp.active) return false;
    g_pending_warp.active = false;
    x = g_pending_warp.x;
    y = g_pending_warp.y;
    z = g_pending_warp.z;
    return true;
}

bool gow1_take_glide(float out[6], int& frames) {
    if (!g_pending_glide.active) return false;
    g_pending_glide.active = false;
    for (int i = 0; i < 6; ++i) out[i] = g_pending_glide.pts[i];
    frames = g_pending_glide.frames;
    return true;
}

void gow1_clear_pending_motion() {
    g_pending_warp.active = false;
    g_pending_glide.active = false;
    ++g_motion_cancel_gen;
}

uint32_t gow1_motion_cancel_gen() { return g_motion_cancel_gen; }

bool gow1_level_load_active() { return g_level_load_pending; }

const char* gow1_level_load_from() {
    return g_level_load_from_buf[0] != '\0' ? g_level_load_from_buf : nullptr;
}

void gow1_level_load_clear() {
    g_level_load_pending = false;
    g_level_load_from_buf[0] = '\0';
}

// ---------------------------------------------------------------------------------------------------------
// Registration entry point (called from src/gow1/main_pc.cpp just before harness::start(1), so the commands are there when the server answers)

// loading_now's probe (harness.h): a flow state on the way into a level or the menu (every state below playing
// but the menu itself), or a level load / area stream in the level queue
static bool gow1_loading() {
    const s32 flow = current_flow_state();
    if (flow != 3 && flow >= 0 && flow < 11) return true;
    return u32(game::g_level_system.command) != 0;
}

void register_game_commands() {
    set_loading_probe(gow1_loading);
    add_command("game_state", Where::kGameThread, cmd_game_state,
                "inspect GOW1 level, flow state, hero position/stats, camera, and loaded levels");
    add_command("hero_warp", Where::kGameThread, cmd_hero_warp,
                "warp hero to {x, y, z} on the next hero brain frame");
    add_command("hero_glide", Where::kGameThread, cmd_hero_glide,
                "move hero along a line to {x, y, z} over {frames=60} frames, firing triggers along the way");
    add_command("hero_set", Where::kGameThread, cmd_hero_set,
                "set hero stats: any of {health, magic, red_orbs, rage}");
    add_command("kill_hero", Where::kGameThread, cmd_kill_hero,
                "set the hero's health to 0");
    add_command("give_orbs", Where::kGameThread, cmd_give_orbs,
                "add {amount} red orbs to the hero (clamped to 0..60000)");
    add_command("give_item", Where::kGameThread, cmd_give_item,
                "grant {item} (name or stat id 3..7,9,10,11,14) with optional {count=1, quiet=false}");
    add_command("hero_upgrade", Where::kGameThread, cmd_hero_upgrade,
                "set 0-based upgrade levels: {blades(0..5), lightning|poseidon, medusa, thunderbolt|zeus, "
                "raise_dead|hades, berserk|artemis (0..2)}");
    add_command("creatures", Where::kGameThread, cmd_creatures,
                "list AI enemies matching optional {filter, include_dead=false, limit=100}");
    add_command("instances", Where::kGameThread, cmd_instances,
                "list scene instances matching optional {filter, limit=50, near_hero=radius}");
    add_command("script_vars", Where::kGameThread, cmd_script_vars,
                "list GlobalData script variables and LevelData ranges ({include_level=false})");
    add_command("script_var_get", Where::kGameThread, cmd_script_var_get,
                "read one GlobalData variable by {name} or LevelData variable by {slot}");
    add_command("script_var_set", Where::kGameThread, cmd_script_var_set,
                "write {value} to one GlobalData variable by {name} or LevelData variable by {slot}");
    add_command("levels", Where::kGameThread, cmd_levels,
                "list level slots, area slots, hero slot, load queue state, and visited levels");
    add_command("level_load", Where::kGameThread, cmd_level_load,
                "load level {name} (optional {from} entry point) from menu (state 3) or playing (state 11)");
    add_command("checkpoint_save", Where::kGameThread, cmd_checkpoint_save,
                "save a checkpoint at the hero's current position into the in-memory checkpoint buffer");
    add_command("checkpoint_reload", Where::kGameThread, cmd_checkpoint_reload,
                "restart from the in-memory checkpoint (same path as Death/Pause Continue)");
    add_command("movie_play", Where::kGameThread, cmd_movie_play,
                "play the full-motion movie {name} (e.g. a01mp01, d01mp01, p00mp02, h01mp03, bonus01; skippable=true) "
                "from menu or play");
    register_snapshot_commands();
}

}  // namespace gowc::harness
