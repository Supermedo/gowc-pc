// SuperMedo God of War Collection PC - decompiled GOW1: static initializers of packages P03-P08 (orbs, aim
// joints, camera filters, fog, grab animations, player stats, ropes, springs, water, weather, legal screen,
// sky, save files, arrows, health orbs, force feedback: 0x4e8f4-0xb71f8).
#include "gow1/savedata/save_data.h"
#include <cstring>

#include "gow1/game/bmi.h"
#include "gow1/game/statics.h"
#include "gow1/game/chest.h"
#include "gow1/engine/script_registry.h"
#include "gow1/core/log.h"
#include "gow1/game/game_object.h"
#include "gow1/platform/trophy.h"
#include "sdk/ps3_api.h"
#include "sdk/savedata.h"
#include "gow1/game/decision_tree.h"
#include "gow1/vfs/vfs.h"
#include "gow1/game/camera_target.h"

// not decompiled yet
extern "C" {
// script entity factories passed by address

// orb tuning values in initialized data (this file's tweak block at 0x505088)
extern gowc::be<gowc::f32> g_0050509c;   // 9.0
extern gowc::be<gowc::f32> g_005050fc;   // 0.52
extern gowc::be<gowc::f32> g_00505100;   // -3.0
// save data: the PNG icon (its size word, then the bytes) in initialized data
extern gowc::be<gowc::u32> g_00505744;   // 0x90bd
extern gowc::u8 g_00505748[];
extern gowc::be<gowc::u32> g_0053b1bc;   // the options the master holds (0xa8590)
extern gowc::be<gowc::u32> g_0053b5f0;   // 1: the master (MASTER.BIN) is in
}

namespace gowc::game {

// the script types' factories: each byte-swaps its object's data when it is in the file's order
// @gow1 00353edc @gow2-twin 003b5098  SCR_FarClip: words 0x0
void far_clip_setup(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0x0, 1);
}
// @gow1 00354060  SCR_Fog: words 0x0..0x20, 0x3c..0x40
void fog_setup(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0x0, 9);
    engine::script_data_swap(data, 0x3c, 2);
}
// @gow1 0035421c  SCR_LayeredFog: words 0x0..0x4c, 0x68..0x6c
void layered_fog_setup(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0x0, 20);
    engine::script_data_swap(data, 0x68, 2);
}
// @gow1 00356c04 @gow2-twin 003b6044  SCR_LensFlare: words 0x0..0x4
void lens_flare_setup(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0x0, 2);
}
// @gow1 003574e0  SCR_RopeSkinned: words 0x0..0x20
void rope_skinned_setup(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0x0, 9);
}
// @gow1 00359ca4  SCR_Water: words 0x0..0xc, 0x28..0x40
void water_setup(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0x0, 4);
    engine::script_data_swap(data, 0x28, 7);
}
// @gow1 0035a334 @gow2-twin 003b6d34  SCR_Weather: words 0x0..0x18
void weather_setup(void* data, u16 flags) {
    if (!(flags & engine::kScriptDataLittleEndian)) return;
    engine::script_data_swap(data, 0x0, 7);
}

void game_flow_start();   // game_flow.cpp (0xa5318)

// =========================================================================================================
// orbs (0x4e8f4-0x56834)

struct OrbTuning {
    u8 _unk_00[0x20];          // 0x53a1f8
    be<f32> scaled[4];         // +0x20 (0x53a218) the values below times 16
    u8 _unk_30[0x24];
    be<f32> base_0;            // +0x54 (0x53a24c)
};
GOWC_OFFSET(OrbTuning, scaled, 0x20);
GOWC_OFFSET(OrbTuning, base_0, 0x54);
GOWC_SIZE(OrbTuning, 0x58);
OrbTuning g_orb_tuning;   // @gow1 0053a1f8

struct OrbEmitterParams {
    be<f32> unk_00[4];        // +0x00 0
    be<f32> unk_10;           // +0x10 100
    be<f32> unk_14;           // +0x14 10
    be<f32> unk_18;           // +0x18 5
    u8 _unk_1c[8];
    be<f32> unk_24;           // +0x24 1
    be<f32> unk_28;           // +0x28 0
    be<f32> unk_2c;           // +0x2c 2
    u8 _unk_30[0xbc];         // up to 0x53a33c
};
GOWC_SIZE(OrbEmitterParams, 0xec);
OrbEmitterParams g_orb_emitter_params;   // @gow1 0053a250

// @gow1 0005601c @gow1 00055fd8
static void construct(OrbEmitterParams* p) {
    p->unk_2c = 2.0f;
    p->unk_14 = 10.0f;
    p->unk_18 = 5.0f;
    p->unk_10 = 100.0f;
    p->unk_24 = 1.0f;
    p->unk_28 = 0.0f;
    for (auto& v : p->unk_00) v = 0.0f;
}

// @gow1 000567c8 @gow1 00056824 @gow2-open 00071b58 @gow2-open 0005afd0
void orbs_static_init() {
    const f32 scale = 16.0f;   // single precision (fmuls)
    g_orb_tuning.scaled[0] = f32(g_orb_tuning.base_0) * scale;
    g_orb_tuning.scaled[3] = f32(g_0050509c) * scale;
    g_orb_tuning.scaled[1] = f32(g_005050fc) * scale;
    g_orb_tuning.scaled[2] = f32(g_00505100) * scale;
    construct(&g_orb_emitter_params);
}

// =========================================================================================================
// 0x56834-0x5dafc

// (the port's Tu00056834Statics at 0x53a66c was a split global: it is g_cam_focus +0x10, camera_target.cpp)
// @gow1 0005daac @gow1 0005daec @gow2-open 00060a70  g_cam_focus's constructor: off, joints -1
void tu_00056834_static_init() {
    g_cam_focus.width = 0xffff;
    g_cam_focus.instance = nullptr;
    g_cam_focus.blend = 0.0f;
    g_cam_focus.campos = 0xffff;
    g_cam_focus.aim = 0xffff;
}

// =========================================================================================================
// aim joints (0x5dafc-0x5eacc): four classes, one pool each

bep<mem::Pool> g_aim_joint_pools[4];   // @gow1 0053a680

// @gow1 0005e87c
static mem::Pool* aim_joint_no_pool_0() { return nullptr; }
// @gow1 0005e884
static mem::Pool* aim_joint_no_pool_1() { return nullptr; }
// @gow1 0005e88c
static mem::Pool* aim_joint_no_pool_2() { return nullptr; }
// @gow1 0005e894
static mem::Pool* aim_joint_no_pool_3() { return nullptr; }

// @gow1 0005ea48 @gow1 0005eabc @gow2-open 0010813c
void aim_joint_static_init() {
    g_aim_joint_pools[0] = aim_joint_no_pool_0();
    g_aim_joint_pools[1] = aim_joint_no_pool_1();
    g_aim_joint_pools[2] = aim_joint_no_pool_2();
    g_aim_joint_pools[3] = aim_joint_no_pool_3();
}

// =========================================================================================================
// camera filters / far clip (0x5eacc-0x6376c)

// @gow1 00063708 @gow2-twin 0010bf18 @gow1 0006375c @gow2-open 0010a448 @gow2-twin 0010bf6c @gow2-open 00115f08
void far_clip_static_init() { ::gowc::engine::register_script_type("SCR_FarClip", reinterpret_cast<void (*)()>(far_clip_setup)); }

// =========================================================================================================
// fog (0x6376c-0x6394c)

mem::Pool* g_fog_pool;   // @gow1 0053a6a8

// @gow1 00063820
static mem::Pool* fog_no_pool() { return nullptr; }

// @gow1 000638cc @gow1 0006393c @gow2-open 0011905c
void fog_static_init() {
    g_fog_pool = fog_no_pool();
    ::gowc::engine::register_script_type("SCR_Fog", reinterpret_cast<void (*)()>(fog_setup));
    ::gowc::engine::register_script_type("SCR_LayeredFog", reinterpret_cast<void (*)()>(layered_fog_setup));
}

// =========================================================================================================
// fog rendering (0x6394c-0x6bd94)

// =========================================================================================================
// the TAndF actor (0x6db5c-0x6dcbc; chest.h)

}  // namespace gowc::game
namespace gowc::engine {
TandfStatics g_tandf_statics;   // @gow1 0053a6f0
}  // namespace gowc::engine
namespace gowc::game {

// @gow1 0006db5c
static mem::Pool* tandf_no_pool() { return nullptr; }

// @gow1 0006dc5c @gow1 0006dcac @gow2-open 001125d8 @gow2-open 001220d8
void tandf_static_init() { engine::g_tandf_statics.tmpl_pool = tandf_no_pool(); }

// @gow1 0006dc2c  a TAndF actor's state for its level's saved state (4 bytes)
const u8* tandf_state(void* tandf) {
    auto& st = engine::g_tandf_statics;
    if (st.state_guard == 0) st.state_guard = 1;
    st.state = u32(*reinterpret_cast<const be<u32>*>(static_cast<const u8*>(tandf) + 0x1d0));
    return reinterpret_cast<const u8*>(&st.state);
}

// =========================================================================================================
// wind-up handles (0x6dcbc-0x70264)

mem::Pool* g_windup_pool;   // @gow1 0053a708

// @gow1 0007014c
static mem::Pool* windup_no_pool() { return nullptr; }

// @gow1 00070204 @gow1 00070254 @gow2-open 001144f4
void windup_static_init() { g_windup_pool = windup_no_pool(); }

// =========================================================================================================
// buoyancy / lens flare (0x70264-0x70a84)

// @gow1 00070a20 @gow2-twin 00115440 @gow1 00070a74 @gow2-twin 00115494
void lens_flare_static_init() { ::gowc::engine::register_script_type("SCR_LensFlare", reinterpret_cast<void (*)()>(lens_flare_setup)); }

// =========================================================================================================
// player stats, level-up cards, transformations (0x70a84-0x74874)

struct PlayerStatsTweaks {
    be<f32> unk_000[5];              // +0x000 100
    be<f32> unk_014[6];              // +0x014 40
    be<f32> unk_02c;                 // +0x02c 10
    be<f32> unk_030;                 // +0x030 50
    be<f32> unk_034;                 // +0x034 10
    be<f32> unk_038;                 // +0x038 2
    be<f32> unk_03c;                 // +0x03c 2
    be<s32> unk_040;                 // +0x040 5
    be<s32> unk_044;                 // +0x044 6
    be<f32> unk_048;                 // +0x048 0
    be<f32> unk_04c;                 // +0x04c 25
    be<f32> unk_050;                 // +0x050 12
    u8 _unk_054[0x270];
    be<f32> unk_2c4;                 // +0x2c4 50
    be<f32> unk_2c8;                 // +0x2c8 10
    char transform_loop_sound[0x18];   // +0x2cc "SND_TRANSFORM_LP"
    char transform_end_sound[0x18];    // +0x2e4 "SND_TRANSFORM_END"
    be<f32> unk_2fc;                 // +0x2fc 3
    be<f32> unk_300;                 // +0x300 20
    be<f32> unk_304;                 // +0x304 1
    be<f32> unk_308;                 // +0x308 256
    be<f32> unk_30c;                 // +0x30c 4
    be<f32> unk_310;                 // +0x310 0.7
    be<f32> unk_314;                 // +0x314 4
    u8 _unk_318[0x74];
    be<u32> levels_dirty;            // +0x38c  1 when max HP/magic or soldier tweaks change
    be<u16> unk_390;                 // +0x390 2000
    u8 _unk_392[2];
};
GOWC_OFFSET(PlayerStatsTweaks, unk_2c4, 0x2c4);
GOWC_OFFSET(PlayerStatsTweaks, transform_loop_sound, 0x2cc);
GOWC_OFFSET(PlayerStatsTweaks, unk_2fc, 0x2fc);
GOWC_OFFSET(PlayerStatsTweaks, levels_dirty, 0x38c);
GOWC_OFFSET(PlayerStatsTweaks, unk_390, 0x390);
GOWC_SIZE(PlayerStatsTweaks, 0x394);
PlayerStatsTweaks g_player_stats_tweaks;   // @gow1 0053a710

struct PlayerStatsState {
    u8 _unk_00[0x20];
    be<u32> unk_20[6];       // +0x20
    u8 _unk_38[0x0c];
    be<u16> unk_44[5];       // +0x44
    be<u16> unk_4e;          // +0x4e
    u8 _unk_50[0x50];        // up to 0x53ae10
};
GOWC_OFFSET(PlayerStatsState, unk_44, 0x44);
GOWC_SIZE(PlayerStatsState, 0xa0);
PlayerStatsState g_player_stats_state;   // @gow1 0053ad70

mem::Pool* g_player_stats_pool;   // @gow1 0053ad64

// @gow1 00071d64  the stats' timers counted down by `ms`: six at +0x20 (one ending clears its short at
// +0x44 + 2i and sets the one at +0x38 + 2i to -1) and four at +0x00 (+0x10 + 2i cleared, +0x18 + 2i -1)
void player_stats_timers_tick(u32 ms) {
    u8* st = reinterpret_cast<u8*>(&g_player_stats_state);
    auto w = [st](u32 off) -> be<s32>& { return *reinterpret_cast<be<s32>*>(st + off); };
    auto h = [st](u32 off) -> be<u16>& { return *reinterpret_cast<be<u16>*>(st + off); };
    for (u32 i = 0; i < 6; ++i) {
        be<s32>& t = w(0x20 + 4 * i);
        if (s32(t) != 0) {
            const s32 left = s32(t) - s32(ms);
            if (left <= 0) {
                t = 0;
                h(0x44 + 2 * i) = 0;
                h(0x38 + 2 * i) = 0xffff;
            } else {
                t = left;
            }
        }
        if (i < 4) {
            be<s32>& a = w(4 * i);
            if (s32(a) != 0) {
                const s32 left = s32(a) - s32(ms);
                if (left <= 0) {
                    a = 0;
                    h(0x10 + 2 * i) = 0;
                    h(0x18 + 2 * i) = 0xffff;
                } else {
                    a = left;
                }
            }
        }
    }
}

// @gow1 00071b60  a move the player used (its six recent-move slots): its slot, else the one with the
// smallest timer (each slot that is the smallest so far gets its count cleared on the way), gets the move,
// a fresh timer of 40000 ms and one more use
void player_move_used(PlayerStatsState* s, s16 move) {
    u8* st = reinterpret_cast<u8*>(s);
    auto id = [st](u32 i) -> be<u16>& { return *reinterpret_cast<be<u16>*>(st + 0x38 + 2 * i); };
    auto timer = [st](u32 i) -> be<u32>& { return *reinterpret_cast<be<u32>*>(st + 0x20 + 4 * i); };
    auto count = [st](u32 i) -> be<u16>& { return *reinterpret_cast<be<u16>*>(st + 0x44 + 2 * i); };
    u32 slot = 0;
    bool found = false;
    u32 least = 0xffffffffu;
    s32 pick = -1;
    for (u32 i = 0; i < 6; ++i) {
        if (s16(u16(id(i))) == move) {
            slot = i;
            found = true;
            break;
        }
        if (u32(timer(i)) < least) {
            least = timer(i);
            pick = s32(i);
            count(i) = 0;
        }
    }
    if (!found) slot = u8(pick);   // (all six at 0xffffffff: slot 255, as the PS3)
    id(slot) = u16(move);
    timer(slot) = 40000u;
    count(slot) = u16(count(slot) + 1);
}

// @gow1 000745d8 @gow1 00074874
static void construct(PlayerStatsTweaks* t) {
    t->unk_040 = 5;
    t->unk_000[4] = 100.0f;
    t->unk_014[5] = 40.0f;
    t->unk_048 = 0.0f;
    t->unk_04c = 25.0f;
    t->unk_050 = 12.0f;
    t->unk_2c4 = 50.0f;
    t->unk_2c8 = 10.0f;
    for (int i = 0; i < 4; ++i) t->unk_000[i] = 100.0f;
    for (int i = 0; i < 5; ++i) t->unk_014[i] = 40.0f;
    t->unk_02c = 10.0f;
    t->unk_030 = 50.0f;
    t->unk_044 = 6;
    t->unk_03c = 2.0f;
    t->unk_034 = 10.0f;
    t->unk_038 = 2.0f;
    std::strncpy(t->transform_loop_sound, "SND_TRANSFORM_LP", sizeof(t->transform_loop_sound));
    std::strncpy(t->transform_end_sound, "SND_TRANSFORM_END", sizeof(t->transform_end_sound));
    t->unk_2fc = 3.0f;
    t->unk_390 = 2000;
    t->unk_300 = 20.0f;
    t->unk_304 = 1.0f;
    t->unk_308 = 256.0f;
    t->unk_310 = 0.7f;
    t->unk_314 = 4.0f;
    t->unk_30c = 4.0f;
}

// @gow1 00071b28 @gow1 00071af0
static void construct(PlayerStatsState* s) {
    s->unk_4e = 0;
    for (auto& v : s->unk_20) v = 0;
    for (auto& v : s->unk_44) v = 0;
}

// @gow1 00071480
static mem::Pool* player_stats_no_pool() { return nullptr; }

// @gow1 000747f8 @gow1 00074864 @gow2-open 0012ca2c
void player_stats_static_init() {
    construct(&g_player_stats_tweaks);
    construct(&g_player_stats_state);
    g_player_stats_pool = player_stats_no_pool();
}

// =========================================================================================================
// skinned ropes (0x74874-0x7ca50)

mem::Pool* g_rope_skinned_pool;   // @gow1 0053ae14

// @gow1 0007c6e4
static mem::Pool* rope_skinned_no_pool() { return nullptr; }

// @gow1 0007c9e0 @gow1 0007ca40 @gow2-open 0008cc00 @gow2-open 0012fe6c @gow2-open 001314f0
void rope_skinned_static_init() {
    g_rope_skinned_pool = rope_skinned_no_pool();
    ::gowc::engine::register_script_type("SCR_RopeSkinned", reinterpret_cast<void (*)()>(rope_skinned_setup));
}

// =========================================================================================================
// springs / segments (0x7ca50-0x8c77c): four entries of animation ids (0xffff = none) and two weights

SpringAnimSet g_spring_anim_sets[4];   // @gow1 0053ae38

// @gow1 0008c6ac @gow1 0008c76c @gow2-open 00099008 @gow2-open 0009c98c
void springs_static_init() {
    static const u16 kIdsA[8] = {0x35, 0xffff, 0x32, 0x39, 0xffff, 0x39, 0x38, 0xffff};
    static const u16 kIdsB[4] = {0x66, 0x64, 0x65, 0x67};
    for (SpringAnimSet& s : g_spring_anim_sets) {
        s.weight_20 = 0.5f;
        for (int i = 0; i < 8; ++i) s.ids_a[i] = kIdsA[i];
        s.id_10 = 0x38;
        s.weight_14 = 0.5f;
        for (int i = 0; i < 4; ++i) s.ids_b[i] = kIdsB[i];
    }
}

// @gow1 00090760
void bmi_static_init() {}

// =========================================================================================================
// water / weather (0x90764-0xa2ae0)

// @gow1 00092ef8
void tu_00090764_static_init() {}

mem::Pool* g_tu_00092efc_pool;   // @gow1 0053af9c

// @gow1 00099b08
static mem::Pool* tu_00092efc_no_pool() { return nullptr; }

// @gow1 00099b24 @gow1 00099b74 @gow2-open 00136ce4
void tu_00092efc_static_init() { g_tu_00092efc_pool = tu_00092efc_no_pool(); }

// @gow1 0009abd4 @gow1 0009ac28
void water_static_init() { ::gowc::engine::register_script_type("SCR_Water", reinterpret_cast<void (*)()>(water_setup)); }

// @gow1 0009db0c @gow2-twin 00141170 @gow1 0009db60 @gow2-open 0013fe24 @gow2-open 00141154 @gow2-twin 001411c4 @gow2-open 000b3690 @gow2-open 000b4680
void weather_static_init() { ::gowc::engine::register_script_type("SCR_Weather", reinterpret_cast<void (*)()>(weather_setup)); }

// @gow1 000a2adc
void legal_screen_static_init() {}

// =========================================================================================================
// sky (0xa2ae0-0xa6cf0)

mem::Pool* g_sky_pool;   // @gow1 0053b17c

// @gow1 000a6c2c
static mem::Pool* sky_no_pool() { return nullptr; }

// @gow1 000a6c90 @gow1 000a6ce0 @gow2-open 000bb9b0
void sky_static_init() { g_sky_pool = sky_no_pool(); }

// @gow1 000a6dcc  frees a sky (or MFX) instance back to the sky pool (game_templates.cpp allocates it)
void sky_instance_free(void* p) { mem::pool_free(g_sky_pool, p); }

// =========================================================================================================
// save files (0xa6cf0-0xa9104): the files of the save data directory and the save manager state

u8 g_save_data_buffer[0x14000];   // @gow1 0054c840 one buffer for the four DATA files
u8 g_save_master[0x44];           // @gow1 0053b588 MASTER.BIN

SaveFile g_save_files[6] = {   // @gow1 0052ce48
    {"DATA00.BIN", nullptr, 0x14000, 0, -1},
    {"DATA01.BIN", nullptr, 0x14000, 0, -1},
    {"DATA02.BIN", nullptr, 0x14000, 0, -1},
    {"DATA03.BIN", nullptr, 0x14000, 0, -1},
    {"MASTER.BIN", g_save_master, 0x44, 1, -1},
    {"ICON0.PNG", g_00505748, 0, 2, -1},   // size filled by the static initializer
};

SaveManager g_save_manager;   // @gow1 0053b188 @gow2-twin 00577ea8

SaveStatus g_save_status = {-1, -1, -2, -1};   // @gow1 00505730 @gow2-twin 00543718

// @gow1 000a84d4
u32 save_status_reset() {
    g_save_status._8 = -2;
    g_save_status._4 = 0;
    g_save_status._0 = 0;
    return 0;
}

// @gow1 000a8518  the memory card the menu picked (FSCommand MemoryCard_Select)
void save_status_select(s32 card) { g_save_status._8 = card; }

be<s32> g_save_slot_wanted = -1;   // @gow1 00505740

// @gow1 000a8678 @gow2-open 000badb4  the save status words reset for a load
u32 save_status_reset_for_load() {
    save_status_reset();
    g_save_slot_wanted = -1;
    g_save_status._c = 0;
    return 0;
}

// @gow1 000a8524
u32 save_reset() {
    save_status_reset();
    g_save_manager.bound_notice = 0;
    g_save_status._c = 0;
    g_save_manager.no_space_notice = 0;
    return 0;
}


// @gow1 000a9074 @gow1 000a90f4 @gow2-open 000bd09c
void save_files_static_init() {
    SaveManager& m = g_save_manager;
    m.bound_elsewhere = 0;
    g_save_files[5].size = g_00505744;
    g_save_files[3].buffer = g_save_data_buffer;
    m.thread_state = 0;
    m.files = g_save_files;
    m.result = 1;
    m.file_count = 6;
    m.slot = -1;
    g_save_files[0].buffer = g_save_data_buffer;
    g_save_files[1].buffer = g_save_data_buffer;
    g_save_files[2].buffer = g_save_data_buffer;
    m.files_ok = 0;
    m.files_bad = 0;
    m.file_cursor = 0;
    m.sdk_result = 0;
    m.need_kb = 0;
}

// @gow1 000a8560 @gow2-open 000badec  the start's save check again (from its first step)
u32 save_check_restart() {
    save_status_reset();
    g_save_status._c = 0;
    return 0;
}

// @gow1 000a8590  the master's options word applied to the game (bits 0..2: var 103 on; bit 3: var 102 = 3)
void save_apply_options(u32 options) {
    g_0053b1bc = options;
    Game* g = g_game_statics.game.get();
    g->vars[102] = 0;   // 0x1ac
    g->vars[103] = 0;   // 0x1b0
    if (options & 7) g->vars[103] = 1;
    if (options & 8) g->vars[102] = 3;
}

namespace {

constexpr u32 kSlotMagic = 0xcafebad1;   // a master slot entry in use

// the four slot entries of MASTER.BIN (0x10 bytes from +4; +0 the magic)
u32 master_slot_magic(s32 i) { return *reinterpret_cast<const be<u32>*>(g_save_master + 4 + 0x10 * i); }

}  // namespace

// @gow1 000a8c10  each slot the master marks is checked (always 0)
s32 save_check_slots() {
    for (s32 i = 0; i < 4; ++i)
        if (master_slot_magic(i) == kSlotMagic) savedata::save_slot_describe(i);
    return 0;
}

// save_set_result (0xfc6bc), save_auto_load_stat (0xfd5ec) and save_auto_load_file (0xfcd38) moved to
// src/gow1/savedata/save_load_cb.cpp (shared with GOW2)

// @gow1 000fca6c  the AUTO_LOAD thread: the save data directory read by the utility, its answer kept
void save_auto_load_thread(u64 arg) {
    auto* m = reinterpret_cast<SaveManager*>(static_cast<std::uintptr_t>(arg));
    core::log_printf("thr_auto_load() start\n");
    static CellSaveDataSetBuf buf;               // PS3: on the thread's stack, the file list after it
    static CellSaveDataFileStat list[16];
    std::memset(&buf, 0, sizeof(buf));
    buf.fileListMax = u32(m->file_count);
    std::memset(list, 0, sizeof(list));
    buf.bufSize = u32(m->file_count) * u32(sizeof(CellSaveDataFileStat));
    buf.buf = list;
    const s32 ret = cellSaveDataAutoLoad2(0, "BCUS98229_GOW1", 0, &buf, save_auto_load_stat, save_auto_load_file,
                                          0xffffffffu, m);
    core::log_printf("cellSaveDataAutoLoad2() : 0x%x\n", ret);
    save_set_result(m, ret);
    core::log_printf("thr_auto_load() end\n");
    m->thread_state = 2;
    sys_ppu_thread_exit(0);
}

// @gow1 000fc6ec @gow2-open 00146ccc  the AUTO_LOAD thread started (0: started, -1: not)
s32 save_auto_load_start(SaveManager* m) {
    m->thread_state = 1;
    be<u64> id;
    const s32 r = sys_ppu_thread_create(&id, save_auto_load_thread, u64(addr_of(m)), 0x3e9, 0x4000, 0, "AUTO_LOAD");
    if (r == 0) return 0;
    core::log_printf("sys_ppu_thread_create() failed: 0x%x\n", r);
    return -1;
}

// @gow1 000a8de8  the start's auto-load, one step a frame (1: done)
s32 save_auto_load_step() {
    SaveManager& m = g_save_manager;
    switch (s32(g_save_status._0)) {
    case 0:
        if (u32(g_0053b5f0) != 0) {
            g_save_status._0 = 0;
            return 1;
        }
        m.slot = -1;
        m.thread_state = 0;
        m.bound_elsewhere = 0;
        m.result = 1;
        m.files_ok = 0;
        m.files_bad = 0;
        m.file_cursor = 0;
        m.sdk_result = 0;
        m.need_kb = 0;
        save_auto_load_start(&m);
        g_save_status._0 = s32(g_save_status._0) + 1;
        return 0;
    case 1:
        if (u32(m.thread_state) == 2) g_save_status._0 = 2;
        return 0;
    case 2:
        if (u32(m.result) == 0 && save_check_slots() == 0) {
            g_save_status._0 = s32(g_save_status._0) + 1;
            return 0;
        }
        g_0053b5f0 = 0;
        g_save_status._0 = 0;
        return 1;
    case 3:
        g_0053b5f0 = 1;
        g_save_status._0 = 0;
        return 1;
    default:
        return 0;
    }
}

// @gow1 000a8f5c  the start's save check (0 while it runs; then 1 the master is in, -1 not)
s32 save_start_check() {
    switch (s32(g_save_status._c)) {
    case 0:
        g_save_status._c = 1;
        return 0;
    case 1:
        if (save_auto_load_step() == 0) return 0;
        g_save_status._c = s32(g_save_status._c) + 1;
        return 0;
    case 2: {
        SaveManager& m = g_save_manager;
        s32 r = -1;
        if (u32(g_0053b5f0) != 0) {
            m.bound_notice = m.bound_elsewhere;
            r = 1;
            save_apply_options(*reinterpret_cast<const be<u32>*>(g_save_master + 0x40));
        } else if (u32(m.result) == 2) {
            m.no_space_notice = 1;
        }
        g_save_status._c = -1;
        return r;
    }
    default:
        return 0;
    }
}

// (inline in 0xa53e8 / 0xa61a0) a save notice waits: no room, or save data made elsewhere
u32 save_notices_pending() {
    return u32(g_save_manager.no_space_notice) != 0 || u32(g_save_manager.bound_notice) != 0 ? 1 : 0;
}

// @gow1 000a53e8  the game flow's state 0: the start's save check, then the flow's start (var 101 = 3 first when
// a notice waits: no room for the save data, or save data made elsewhere)
void game_flow_boot_frame() {
    if (save_start_check() == 0) return;
    if (save_notices_pending() != 0)
        g_game_statics.game->vars[101] = 3;   // 0x1a8
    game_flow_start();
}

// =========================================================================================================
// 0xa9104-0xaa1d0

bep<mem::Pool> g_tu_000a9104_pools[2];   // @gow1 0053b608

// @gow1 000aa060
static mem::Pool* tu_000a9104_no_pool_0() { return nullptr; }
// @gow1 000aa068
static mem::Pool* tu_000a9104_no_pool_1() { return nullptr; }

// @gow1 000aa15c @gow1 000aa1c0
void tu_000a9104_static_init() {
    g_tu_000a9104_pools[0] = tu_000a9104_no_pool_0();
    g_tu_000a9104_pools[1] = tu_000a9104_no_pool_1();
}

// =========================================================================================================
// arrows (0xaa1d0-0xaf790)

bep<mem::Pool> g_arrow_pools[3];   // @gow1 0053b620 [0] Translate, [1] OrbEmitter (0xac), [2] Orb (0x70) instances

// @gow1 000af594
static mem::Pool* arrows_no_pool_0() { return nullptr; }
// @gow1 000af59c
static mem::Pool* arrows_no_pool_1() { return nullptr; }
// @gow1 000af5a4
static mem::Pool* arrows_no_pool_2() { return nullptr; }

// @gow1 000af714 @gow1 000af780 @gow2-open 000c4138
void arrows_static_init() {
    g_arrow_pools[0] = arrows_no_pool_0();
    g_arrow_pools[1] = arrows_no_pool_1();
    g_arrow_pools[2] = arrows_no_pool_2();
}

// =========================================================================================================
// the last static init before the force feedback code (0xaf790-0xb5404): the ForceFeedback instance pool
// 0x53b648 (game_templates.cpp; the rumble functions 0xb5404.. share its TOC slot)

extern bep<mem::Pool> g_force_feedback_pool;   // 0x53b648

// @gow1 000b5318
static mem::Pool* force_feedback_pool_none() { return nullptr; }

// @gow1 000b53a4 @gow1 000b53f4 @gow2-open 000c6fe4 @gow2-open 000c9dd0
void force_feedback_pool_static_init() { g_force_feedback_pool = force_feedback_pool_none(); }

// =========================================================================================================
// force feedback (0xb5404-0xb71f8)

bep<mem::Pool> g_force_feedback_pools[3];   // @gow1 00560850

// @gow1 000b7164
static mem::Pool* force_feedback_no_pool_0() { return nullptr; }
// @gow1 000b716c
static mem::Pool* force_feedback_no_pool_1() { return nullptr; }
// @gow1 000b7174
static mem::Pool* force_feedback_no_pool_2() { return nullptr; }

// @gow1 000b717c @gow1 000b71e8
void force_feedback_static_init() {
    g_force_feedback_pools[0] = force_feedback_no_pool_0();
    g_force_feedback_pools[1] = force_feedback_no_pool_1();
    g_force_feedback_pools[2] = force_feedback_no_pool_2();
}

// ---- the decision trees' script objects (pools 0x560850 / 54 / 58: 0x2c, 0x1c and 0x10 bytes)
namespace {
void* ff_pool_alloc(u32 i, u32 size) {
    if (!g_force_feedback_pools[i]) g_force_feedback_pools[i] = vfs::pool_for(size);
    return mem::pool_alloc(g_force_feedback_pools[i].get());
}
// @gow1 000b742c
DtStep* dt_step_alloc() { return static_cast<DtStep*>(ff_pool_alloc(1, sizeof(DtStep))); }
// @gow1 000b73b0
DtLink* dt_link_alloc() { return static_cast<DtLink*>(ff_pool_alloc(2, sizeof(DtLink))); }
// @gow1 000b7228
void dt_step_free(void* p) { mem::pool_free(g_force_feedback_pools[1].get(), p); }
// @gow1 000b71f8
void dt_link_free(void* p) { mem::pool_free(g_force_feedback_pools[2].get(), p); }
// @gow1 000b7328
void dt_script_free(void* p) { mem::pool_free(g_force_feedback_pools[0].get(), p); }

template <class N>
void ring_free(bep<N>& next, bep<N>& prev, void (*fn)(void*)) {
    auto* head = reinterpret_cast<N*>(&next);
    for (N* n = next.get(); n != head;) {
        N* nx = n->next.get();
        fn(n);
        n = nx;
    }
    next = head;
    prev = head;
}
template <class N>
void ring_push_back(bep<N>& next, bep<N>& prev, N* n) {
    auto* head = reinterpret_cast<N*>(&next);
    N* tail = prev.get();
    n->next = head;
    prev = n;
    n->prev = tail;
    tail->next = n;
}
template <class N>
void ring_init(bep<N>& next, bep<N>& prev) {
    next = reinterpret_cast<N*>(&next);
    prev = reinterpret_cast<N*>(&next);
}

// @gow1 000b7258  the three rings freed
void dt_script_clear(DtScript* s) {
    ring_free(s->steps_next, s->steps_prev, dt_step_free);
    ring_free(s->a_next, s->a_prev, dt_link_free);
    ring_free(s->b_next, s->b_prev, dt_link_free);
}

extern const DtScriptVt g_dt_script_vt;
// @gow1 000b7390  @gow1 000b73a0
void dt_script_dtor(DtScript* s) {
    s->vt = &g_dt_script_vt;
    dt_script_clear(s);
}
// @gow1 000b7358
void dt_script_destroy(DtScript* s) {
    s->vt = &g_dt_script_vt;
    dt_script_clear(s);
    dt_script_free(s);
}
const DtScriptVt g_dt_script_vt = {dt_script_dtor, dt_script_destroy};   // @gow1 004d27a8

// the stream's little-endian u16 / u32 into a big-endian field
void read16(vfs::Stream* st, be<u16>& x) {
    st->vt->read(st, &x, 2);
    x = bswap(u16(x));
}
void read32(vfs::Stream* st, be<u32>& x) {
    st->vt->read(st, &x, 4);
    x = bswap(u32(x));
}

DtLink* read_link(vfs::Stream* st) {
    DtLink* l = dt_link_alloc();
    l->next = nullptr;
    l->prev = nullptr;
    read16(st, l->h0c);
    read32(st, l->w08);
    return l;
}
}  // namespace

// @gow1 000b74a8
DtScript* dt_script_alloc() { return static_cast<DtScript*>(ff_pool_alloc(0, sizeof(DtScript))); }

// @gow1 000b7524 @gow1 000b755c
void dt_script_construct(DtScript* s) {
    s->vt = &g_dt_script_vt;
    ring_init(s->steps_next, s->steps_prev);
    ring_init(s->a_next, s->a_prev);
    ring_init(s->b_next, s->b_prev);
    s->name[0] = 0;
}

// @gow1 000b78e8  from a read stream (a written one: nothing): the name (up to 16 bytes, 0-ended), then
// three counted lists (u8 counts): steps (a u16, a u32, five u16s, a sixth in '#' streams), and two lists
// of {u16, u32}
void dt_script_load(DtScript* s, vfs::Stream* st, u32 tagged) {
    if (u32(st->writing)) return;
    for (u32 i = 0; i < 16; ++i) {
        char c;
        st->vt->read(st, &c, 1);
        s->name[i] = c;
        if (c == 0) break;
    }
    s->name[15] = 0;
    u8 n;
    st->vt->read(st, &n, 1);
    for (u32 i = 0; i < n; ++i) {
        DtStep* p = dt_step_alloc();
        p->next = nullptr;
        p->prev = nullptr;
        read16(st, p->h[0]);
        read32(st, p->w08);
        for (u32 k = 1; k < 6; ++k) read16(st, p->h[k]);
        if (tagged) read16(st, p->h[6]);
        ring_push_back(s->steps_next, s->steps_prev, p);
    }
    st->vt->read(st, &n, 1);
    for (u32 i = 0; i < n; ++i) ring_push_back(s->a_next, s->a_prev, read_link(st));
    st->vt->read(st, &n, 1);
    for (u32 i = 0; i < n; ++i) ring_push_back(s->b_next, s->b_prev, read_link(st));
}

}  // namespace gowc::game
