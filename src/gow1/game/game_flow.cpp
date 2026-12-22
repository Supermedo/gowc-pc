// SuperMedo God of War Collection PC - decompiled GOW1: the game's update (the frame's step after the class
// managers): the music, then the game flow's state machine run inside the permanent (or innermost) level.
// While a button prompt is up its handlers come first; they can take the frame.
#include <cstdlib>
#include <cstring>
#include <cstdio>

#include "engine/platform/movie.h"
#include "gow1/render/video.h"
#include "gow1/render/screen_fade.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/game/game_object.h"
#include "gow1/game/player.h"
#include "platform/pc_camera.h"
#include "gow1/platform/media.h"
#include "gow1/sound/sound_init.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/world_level.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"
#include "gow1/engine/script_vm.h"
#include "gow1/game/game_object.h"
#include "gow1/game/level_system.h"
#include "gow1/game/script_entities.h"
#include "gow1/platform/sysutil_manager.h"
#include "gow1/render/view.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"
#include "gow1/platform/trophy.h"
#include "platform/pc_assist.h"
#include "gow1/harness/harness_gow1.h"

extern "C" {
extern gowc::be<gowc::f32> g_00505718;                    // the death fade's length
extern gowc::be<gowc::f32> g_0052b74c;                    // the frame time (s)
extern gowc::bep<gowc::vfs::TweakTemplate> g_0053a6a0;    // the TimeWarpBlur template
extern gowc::u8 g_0053b060[0x118];
extern char g_00505720[8];
extern gowc::u8 g_00505050[0x10];             // the difficulty (globgame_vars.cpp)
extern gowc::be<gowc::u32> g_006d03ec;     // nonzero: the game is paused (the pause menu)
extern gowc::be<gowc::u32> g_00505054;     // the DeFlicker option
extern gowc::be<gowc::u16> g_0052b284;     // the deflicker filter on
extern gowc::be<gowc::u32> g_00563a1c;     // the light target (+0xf8 its light set)
extern gowc::be<gowc::u32> g_0050571c;     // 1 until the shell came up the first time
extern gowc::be<gowc::u32> g_0053b0c4;                 // the level the game starts in ("Athn01A")
extern gowc::be<gowc::u32> g_0053b070, g_0053b074, g_0053b118, g_0053b11c, g_0053b128;   // the game flow (+0x20 the state, +0x70 cleared every frame)
// not decompiled yet
extern gowc::u8 g_006d074c[];     // the pads (platform/pad_state.cpp): pad 0's status at +0x10
extern gowc::be<gowc::u32> g_00539c64;     // WideScreen
// the states' frames
// the prompt queue and the prompts
extern gowc::be<gowc::f32> g_0052b750;   // the frame time (s)
}  // extern "C"
namespace gowc::game { void player_to_start(const char* level); struct LevelScriptObj; }
namespace gowc::game { const char* handler_level_name(LevelScriptObj* o); void player_place_at(LevelScriptObj* o, const char* volume); }   // script_start.cpp 0x1f7ec / 0x282a8
namespace gowc::game { struct LevelScriptObj; LevelScriptObj* start_point_find(const char* level); }   // script_start.cpp 0x1f884   // script_start.cpp 0x285c8
namespace gowc::game { struct Game; void game_choice_open(Game* g, s32 choice); }   // game_object_b.cpp 0x33cfc
extern "C" {

extern gowc::u8 g_0053aaa4[];          // the player's state (player.cpp)
extern gowc::be<gowc::u32> g_player_obj; // the player object (+4 its actor)
}
namespace gowc::game { struct PlayerCtl; void player_stats_refill(PlayerCtl* p, u32 all); }   // 0x74be0 player_stats_b.cpp
namespace gowc::game { void game_flow_pause_frame(); }   // 0xa5624 below

namespace gowc::engine {
void sound_groups_fade(s32 in, u32 mask);   // level_sets.cpp (0x1b40fc)
}

namespace gowc::game {
void game_flow_save_check_frame();   // 0xa3c98 game_flow_b.cpp
void game_flow_load_frame();   // 0xa6744 game_flow_b.cpp
void game_flow_fade_out_frame();   // 0xa3bc0 game_flow_b.cpp
void game_flow_load_back_frame();   // 0xa66cc game_flow_b.cpp
void game_flow_menu_over_game_frame();   // 0xa38d8 game_flow_b.cpp
void game_flow_save_question_frame();   // 0xa3798 game_flow_b.cpp
void game_flow_save_screens_frame();   // 0xa35dc game_flow_b.cpp
void game_flow_after_save_frame();   // 0xa34f8 game_flow_b.cpp
u32 shell_camera_slide(s32 out);   // 0xa62f0 game_flow_b.cpp
void game_flow_menu_frame();     // state 3 (0xa67f4)
void game_flow_new_game_frame(); // state 4 (0xa51b0)
void game_flow_level_in_frame(); // state 9 (0xa577c)
void game_flow_level_wait_frame();   // state 10 (0xa4f64)
void game_flow_playing();        // state 11 (0xa3954)
void pc_photo_camera_frame();    // PC feature: hero_camera.cpp
void game_flow_death_frame();    // state 14 (0xa5478)
void game_flow_saved_game_frame();   // state 8 (0xa50d0)
}
namespace gowc::media { u32 pad_code_entered(void* pad, u32 code); }   // 0x1c06a0 (pad_state.cpp)

namespace gowc::game {

struct MusicPlayer;
MusicPlayer* music_player();   // behaviours.cpp (0x56085c)
void music_play(f32 fade, MusicPlayer* p, const char* track, u32 cross);   // behaviours.cpp (0xba1dc)
void music_frame(MusicPlayer* p);   // behaviours.cpp (0xbadb0)
u8* level_perm_or_innermost();   // level_loader.cpp
void game_flow_boot_frame();     // effects_misc.cpp (0xa53e8, state 0)
void game_flow_shell_frame();    // state 1 (0xa61a0)
u32 save_check_restart();        // effects_misc.cpp (0xa8560)
u32 save_status_reset();         // effects_misc.cpp (0xa84d4)
void save_apply_options(u32 options);   // effects_misc.cpp (0xa8590)
u32 level_savept_loaded();       // level_queue.cpp (0x35374)
u32 save_status_reset_for_load();   // effects_misc.cpp (0xa8678)
u32 save_notices_pending();      // effects_misc.cpp
void game_set_interface(u32 menu);   // game_object.cpp (0xa4e60)
void page_stack_reset();         // game_start.cpp (0xa2fb8)
void prompts_reset();            // game_start.cpp (0xa2f64)
void music_player_stop(MusicPlayer* p, f32 fade);   // behaviours.cpp (0xb9464)
void music_player_set_mix(f32 fade, MusicPlayer* p, u32 mix);   // behaviours.cpp (0xb86b4)
void game_prompt_controls(Game* g, u32 on);   // game_object.cpp (0x2cf1c)
void player_stats_timers_tick(u32 ms);        // effects_misc.cpp (0x71d64)
extern be<s32> g_prompt_ids[8];              // game_start.cpp (0x53b098)
u32 page_queue_take(void* out);              // game_start.cpp (0xa28c4)

namespace {

be<s32>& flow_state() { return *reinterpret_cast<be<s32>*>(g_0053b060 + 0x20); }
be<u32>& flow_70() { return *reinterpret_cast<be<u32>*>(g_0053b060 + 0x70); }

// what the state machine runs per state (16: nothing; the jump table at 0xa69d0)
void (*const kStateFrame[19])() = {
    game_flow_boot_frame, game_flow_shell_frame, game_flow_save_check_frame, game_flow_menu_frame, game_flow_new_game_frame, game_flow_load_frame, game_flow_fade_out_frame,
    game_flow_load_back_frame, game_flow_saved_game_frame, game_flow_level_in_frame, game_flow_level_wait_frame, game_flow_playing, game_flow_pause_frame, game_flow_menu_over_game_frame,
    game_flow_death_frame, game_flow_save_question_frame, nullptr,     game_flow_save_screens_frame, game_flow_after_save_frame,
};

}  // namespace

// @gow1 000a269c
void deflicker_set(s32 on) { g_0052b284 = u16(on != 0 ? 1 : 0); }

// @gow1 00064398  the light target's light set takes the word at 0x6d09ac (when its +0x88 is set)
void light_target_sync() {
    if (u32(g_00563a1c) == 0) return;
    u8* set = ptr<u8>(*ptr<be<u32>>(u32(g_00563a1c) + 0xf8));
    if (u32(*reinterpret_cast<be<u32>*>(set + 0x88)) == 0) return;
    *reinterpret_cast<be<u32>*>(set + 0x80) = u32(s32(render::g_video.frame));   // 0x6d09ac
}

namespace {
engine::ClassRegistry* registry() { return static_cast<engine::ClassRegistry*>(g_006cffd0[0].get()); }
}

// @gow1 000a2690  the pause menu state (0x53b060) set
void game_set_menu_state(u32 v) { *reinterpret_cast<be<u32>*>(g_0053b060) = v; }

// @gow1 000a3268  the world paused / resumed for a mode: 0 playing (the pause menu's state: 0x53b060), 1 and
// 2 menus over the game (2: the deflicker off but in state 10), 3 the front end; with the sound groups faded
void game_set_pause(s32 mode) {
    be<u32>& menu = *reinterpret_cast<be<u32>*>(g_0053b060);
    switch (mode) {
    case 0: {
        if (u32(menu) == 0) {
            if (u32(g_006d03ec) != 0) {
                registry()->resume_requested = 1;
                music_player_set_mix(1.0f, music_player(), 0);
            }
        } else if (u32(g_006d03ec) == 0) {
            registry()->pause_requested = 1;
        }
        if (u32(menu) != 0)
            engine::sound_groups_fade(1, 1);
        else if (u32(media::g_movie.stage) != 0xb)   // 0x6d12e4 (s74: was an unwritten stub)
            engine::sound_groups_fade(0, 0x7fff);
        level_queue_resume();
        deflicker_set(s32(u32(g_00505054)));
        if (u32(menu) != 0 || u32(g_006d03ec) != 0) light_target_sync();
        return;
    }
    case 1:
        if (u32(g_006d03ec) == 0) registry()->pause_requested = 1;
        engine::sound_groups_fade(1, 0x7ebf);
        deflicker_set(0);
        light_target_sync();
        return;
    case 2:
        if (u32(g_006d03ec) == 0) {
            registry()->pause_requested = 1;
            engine::sound_groups_fade(1, 0x7cbd);
            if (s32(flow_state()) == 0xd) music_player_set_mix(0.6f, music_player(), 1);
        }
        deflicker_set(s32(flow_state()) == 10 ? 1 : 0);
        light_target_sync();
        return;
    case 3:
        if (u32(g_006d03ec) != 0) registry()->resume_requested = 1;
        engine::sound_groups_fade(1, 0x7fff);
        level_queue_resume();
        deflicker_set(0);
        light_target_sync();
        return;
    default:
        return;
    }
}

// @gow1 0006376c @gow2-twin 0010bf7c  The_Viewport's (and The_Viewport2's, when there is one) far plane set
void viewports_set_far(f32 far_plane) {
    auto* v = static_cast<render::View*>(engine::find_named("The_Viewport"));
    v->far_plane = far_plane;
    v->dirty = 1;
    if (auto* v2 = static_cast<render::View*>(engine::find_named("The_Viewport2"))) {
        v2->dirty = 1;
        v2->far_plane = far_plane;
    }
}

// the shell's 3D scene, kept in the game flow (0x53b060 +0x98)
struct ShellScene {
    bep<engine::Obj> mai_anim;     // 0x98 "gomai"'s animation player (clip 1 started)
    bep<engine::Obj> cam_anim;     // 0x9c the viewport camera's instance's animation player (stopped)
    be<u32> extra_count;           // 0xa0
    bep<engine::Obj> extras[3];    // 0xa4 goBirds / goDustRocks / goDustPuff animation players (stopped)
    bep<engine::Obj> fireplane;    // 0xb0 "gofireplane"'s model (its colours reset)
    be<u32> _b4;                   // 0xb4
    u8 _b8[0x18];
    bep<engine::Instance> mai;     // 0xd0
    engine::Mat4 mai_local;        // 0xd4 its local matrix when the shell came up
    bep<void> camera;              // 0x114 The_Viewport's first camera
};
GOWC_SIZE(ShellScene, 0x80);
static ShellScene& shell_scene() { return *reinterpret_cast<ShellScene*>(g_0053b060 + 0x98); }

static engine::Obj* first_child(engine::Instance* in, u32 cls) {
    void* l = in->children[engine::child_slot(cls)].get();
    return l ? engine::obj_from_link(l) : nullptr;
}

static void deactivate_if_active(engine::Obj* o) {
    if (u16(o->state) & engine::kObjStateActive) {
        engine::ObjClass* c = engine::obj_class_of(o);
        c->vt->deactivate(c, o);
    }
}

static engine::ObjClass* base_level(u32 cls) {
    engine::LevelSet* s = engine::lset(g_006cffd0[cls].get());
    return engine::sub_at(s, s->base_slot);
}

// @gow1 000a5a58  the shell's scene set up: the title music; of the shell's instances "gofireplane" (its model's
// colours back to white), "gomai" (its matrix kept, its animation clip 1 started) and the birds and dust (their
// animations stopped); every light's intensity from its flag; The_Viewport's camera's animation stopped
void shell_scene_start() {
    music_play(0.0f, music_player(), "SND_M_TIT1E1_2", 1);
    ShellScene& sc = shell_scene();
    *reinterpret_cast<be<u32>*>(g_0053b060 + 0xac) = 0;   // (extras[2])
    *reinterpret_cast<be<u32>*>(g_0053b060 + 0x14) = 0;
    sc.fireplane = nullptr;
    sc.mai = nullptr;
    sc.mai_anim = nullptr;
    sc.extra_count = 0;
    sc.extras[0] = nullptr;
    sc.extras[1] = nullptr;
    s32 total = 0;
    for (engine::ObjLink* l = base_level(1)->active.get(); l; l = l->next.get())
        total += s32(*reinterpret_cast<be<s32>*>(reinterpret_cast<u8*>(engine::sub_of_hdr(engine::obj_from_active_link(l))) + 0x70));
    for (s32 i = 0; i < total; ++i) {
        engine::Instance* in = engine::instance_set_nth(g_006cffd0[1].get(), u32(i));
        const char* name = reinterpret_cast<const char*>(in->def.get()) + 0xc;
        if (sdk::stricmp(name, "gofireplane") == 0) {
            engine::Obj* m = first_child(in, 15);
            sc.fireplane = m;
            engine::c13_part_reset_colours(reinterpret_cast<engine::C13Part*>(m));
            sc._b4 = 0;
        } else if (sdk::stricmp(name, "gomai") == 0) {
            sc.mai = in;
            sc.mai_local = in->local;
            sc.mai_anim = first_child(in, 3);
        } else if (sdk::stricmp(name, "goBirds") == 0 || sdk::stricmp(name, "goDustRocks") == 0 ||
                   sdk::stricmp(name, "goDustPuff") == 0) {
            const u32 k = u32(sc.extra_count);
            sc.extras[k] = first_child(in, 3);
            deactivate_if_active(sc.extras[k].get());   // (the PS3 reads a missing one's state at 4 too)
            sc.extra_count = u32(sc.extra_count) + 1;
        }
    }
    if (sc.mai_anim) engine::anim_play_clip(sc.mai_anim.get(), 1, nullptr, 0, 1, 0);
    // the lights (class 6): +0xe0 the intensity, 1 with +0xe8 set, else 0
    u32 lights = 0;
    for (engine::ObjLink* l = base_level(6)->active.get(); l; l = l->next.get())
        lights += u32(engine::sub_of_hdr(engine::obj_from_active_link(l))->active_count);
    for (u32 j = 0; j < lights; ++j) {
        u32 k = j;
        engine::ObjLink* found = nullptr;
        for (engine::ObjLink* l = base_level(6)->active.get(); l; l = l->next.get()) {
            engine::ObjClass* lv = engine::sub_of_hdr(engine::obj_from_active_link(l));
            if (k < u32(lv->active_count)) {
                found = lv->active.get();
                for (; found && k; --k) found = found->next.get();
                break;
            }
            k -= u32(lv->active_count);
        }
        u8* light = reinterpret_cast<u8*>(engine::obj_from_active_link(found));   // (null: the PS3 writes at 0xe0)
        *reinterpret_cast<be<f32>*>(light + 0xe0) = u32(*reinterpret_cast<be<u32>*>(light + 0xe8)) ? 1.0f : 0.0f;
    }
    sc.cam_anim = nullptr;
    sc.camera = nullptr;
    auto* view = static_cast<u8*>(engine::find_named("The_Viewport"));
    if (!view) return;
    auto* ring = reinterpret_cast<bep<u8>*>(view + 0x360);   // {next, prev, camera}
    u8* first = ring->get();
    if (first == view + 0x360) {
        sc.camera = nullptr;
        return;
    }
    auto* cam = ptr<engine::Obj>(u32(*reinterpret_cast<be<u32>*>(first + 8)));
    sc.camera = cam;
    if (!cam || !cam->owner) return;
    engine::Obj* anim = first_child(cam->owner.get(), 3);
    sc.cam_anim = anim;
    deactivate_if_active(anim);
}

// @gow1 000a61a0  state 1: the front end paused in; once R_Shell is in, the shell set up; the first time (or
// with no save notice waiting) on to state 3, else the save check again (state 2)
void game_flow_shell_frame() {
    game_set_pause(3);
    if (u32(g_level_system.shell_loaded) == 0) return;   // 0x35340
    level_unload_areas();
    level_items_forget();
    script_player_drop();
    game::g_script_entity_lists.req_reset = 1;
    game_hud_movie_stop();
    level_shell_enter(1);
    level_savept_reload();
    if (u32(g_0050571c) != 0) level_hero_load(0);
    render::g_video._50 = 1;
    viewports_set_far(-10000.0f);
    shell_scene_start();
    engine::sound_groups_fade(0, 0x7fff);
    if (u32(g_0050571c) != 0 && save_notices_pending() != 0) {
        save_check_restart();
        flow_state() = 2;
        g_0053b0c4 = 0;
    } else {
        flow_state() = 3;
        render::g_video._4c = 1;
    }
    g_0050571c = 0;
}

// @gow1 000a5318 @gow1 000a5474  the game flow to its start (state 1): the front end's interface, back to the shell, the start
// level "Athn01A", the flow's words cleared, the pages and prompts reset, the music faded out
void game_flow_start() {
    // PC harness (no PS3 counterpart): drop any pending level_load or warp/glide when returning to the shell.
    harness::gow1_level_load_clear();
    harness::gow1_clear_pending_motion();
    game_set_interface(1);
    level_back_to_shell();
    std::memcpy(g_00505720, "Athn01A", 8);
    g_0053b128 = 0;
    g_0053b074 = 0;
    g_0053b070 = 0;
    g_0053b11c = 0;
    *reinterpret_cast<be<u32>*>(g_0053b060) = 0;
    g_0053b118 = 1;
    page_stack_reset();
    prompts_reset();
    music_player_stop(music_player(), 0.0f);
    flow_state() = 1;
}

// @gow1 0002ca2c  how many of the three button prompt instances are up
s32 game_prompt_count(const Game* g) {
    s32 n = 0;
    for (const auto& p : g->prompts) n += p ? 1 : 0;
    return n;
}

// @gow1 000a3d50  the pad-removed pause (in the playing states, or the game's interface with no style
// event): when pad 0 is gone (its status not 7; the PS3 also tests for 0, which is covered) and four frames
// passed since the last change, the game pauses with PadRemoved_Event; once it is back, the pause ends
// (unless a menu, +0x7c / +0x80, holds it). Nonzero: the frame was taken.
u32 pad_removed_frame() {
    u8* f = g_0053b060;
    auto var_at = [](Game* g, u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + off); };
    auto word = [f](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(f + off); };
    Game* g = g_game_statics.game.get();
    if (!(u32(s32(flow_state()) - 3) <= 2)) {
        if (s32(var_at(g, 0x20c)) != -1) return 0;
        if (s32(var_at(g, 0x1574)) != 2) return 0;
    }
    const s32 status = *reinterpret_cast<be<s32>*>(g_006d074c + 0x10);
    const s32 now = s32(render::g_video.frame);
    const u32 gone_0 = status == 0 ? 1 : 0;   // (|status| - 1) >> 31
    const u32 not_7 = (status ^ 7) != 0 ? 1 : 0;
    if (u32(word(0x88)) != 0 || u32(word(0x74)) != 0) {
        const u32 gone = gone_0 | not_7;
        if (gone != 0 || !(now - 4 > s32(word(0x78)))) return 1;
        g = g_game_statics.game.get();
        var_at(g, 0x270) = gone;
        game_prompts_redraw(g);
        if (u32(word(0x7c)) == 0 && u32(word(0x80)) == 0) {
            word(0x74) = 0;
            word(0x88) = 0;
            render::g_video._4c = u32(word(0x84));
            game_set_pause(0);
            word(0x70) = 1;
        } else {
            word(0x74) = 0;
            word(0x88) = 0;
        }
        word(0x78) = u32(now);
        return 0;
    }
    if ((gone_0 | not_7) == 0) return 0;
    if (!(now - 4 > s32(word(0x78)))) return 0;
    game_set_pause(1);
    g = g_game_statics.game.get();
    var_at(g, 0x270) = 1;
    game_prompts_redraw(g);
    game_hud_off(g_game_statics.game.get(), 0);
    if (u32(word(0x7c)) == 0 && u32(word(0x80)) == 0) {
        word(0x84) = u32(render::g_video._4c);
        render::g_video._4c = 0;
    }
    word(0x78) = u32(now);
    word(0x88) = gone_0;
    word(0x74) = not_7;
    return 1;
}

// @gow1 000a3f90  the disc-removed pause (same states as the pad's): SMPD's disc state (+0x54c of its
// mirrored state) 2 pauses with DiscRemoved_Event 1, above 2 with 2 (once, four frames after the last
// change); back at 0 the pause ends unless the pad's pause or a menu holds it. Nonzero: the frame was taken.
u32 disc_removed_frame() {
    u8* f = g_0053b060;
    auto word = [f](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(f + off); };
    auto var_at = [](Game* g, u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + off); };
    Game* g = g_game_statics.game.get();
    if (!(u32(s32(flow_state()) - 3) <= 2)) {
        if (s32(var_at(g, 0x20c)) != -1) return 0;
        if (s32(var_at(g, 0x1574)) != 2) return 0;
    }
    const s32 now = s32(render::g_video.frame);
    const u32 disc = *reinterpret_cast<const be<u32>*>(sound::g_smpd_shared.state_ptr.get() + 0x54c);
    if (disc == 0) {
        if (u32(word(0x7c)) == 0 && u32(word(0x80)) == 0) return 0;
        if (!(now - 4 > s32(word(0x8c)))) return 0;
        g = g_game_statics.game.get();
        var_at(g, 0x26c) = 0;
        game_prompts_redraw(g);
        if (u32(word(0x88)) != 0 || u32(word(0x74)) != 0) {
            word(0x80) = 0;
            word(0x7c) = 0;
        } else {
            render::g_video._4c = u32(word(0x84));
            word(0x80) = 0;
            word(0x7c) = 0;
            game_set_pause(0);
            word(0x70) = 1;
        }
        word(0x8c) = u32(now);
        return 0;
    }
    if (disc == 1) return 0;
    const bool open = disc == 2;   // 2: event 1 (flag +0x7c), above: event 2 (flag +0x80)
    if (u32(word(open ? 0x7c : 0x80)) != 0) return 1;
    if (!(now - 4 > s32(word(0x8c)))) return 1;
    game_set_pause(1);
    g = g_game_statics.game.get();
    var_at(g, 0x26c) = open ? 1 : 2;
    game_prompts_redraw(g);
    game_hud_off(g_game_statics.game.get(), 0);
    if (u32(word(0x88)) == 0 && u32(word(0x74)) == 0 && u32(word(open ? 0x80 : 0x7c)) == 0) {
        word(0x84) = u32(render::g_video._4c);
        render::g_video._4c = 0;
    }
    word(0x8c) = u32(now);
    word(0x7c) = open ? 1 : 0;
    word(0x80) = open ? 0 : 1;
    return 1;
}

// @gow1 000a29b4
void game_flow_clear_08() { *reinterpret_cast<be<u32>*>(g_0053b060 + 8) = 0; }

// @gow1 000a29c4  the menu's "back" toggle: taken at most once every 4 frames, it flips word 0x14 and
// raises word 0x10
void game_flow_menu_back() {
    auto word = [](u32 o) -> be<u32>& { return *reinterpret_cast<be<u32>*>(g_0053b060 + o); };
    const u32 now = u32(s32(render::g_video.frame));
    if (now - 4 <= u32(word(0xc))) return;
    const u32 was = word(0x14);
    word(0xc) = now;
    word(0x10) = 1;
    word(0x14) = was == 0 ? 1 : 0;
    game_flow_clear_08();
}

// @gow1 000a2db8  a bonus level started from the menu: the music out, state 6
void game_flow_start_bonus() {
    *reinterpret_cast<be<f32>*>(g_0053b060 + 0x34) = 1.1f;   // TOC 0x4fcf88
    music_player_stop(music_player(), 1.0f);
    flow_state() = 6;
}

// @gow1 000a67d8
void game_flow_menu_pending() {
    if (u32(g_0053b070) == 0) return;
    shell_camera_slide(s32(g_0053b074));
}

// @gow1 000a48dc  a new game was chosen: the hero level of the chosen costume loads, the shell's Kratos plays
// clip 2 and the camera / birds / dust players stopped by the shell set-up run again
static void game_flow_new_game_scene() {
    *reinterpret_cast<be<u32>*>(g_0053b060 + 0x94) = 0;
    *reinterpret_cast<be<u32>*>(g_0053b060 + 0x90) = 0;
    Game* g = g_game_statics.game.get();
    // PC feature (request #87, platform/pc_assist.h): the costume PC Settings chose (r_hero1..5), also outside
    // the bonus menu and in God mode
    if (const int c = platform::pc_assist::costume()) *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + 0x1c4) = u32(c);
    level_hero_load(s32(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + 0x1c4))));   // Costume_Choice
    ShellScene& sc = shell_scene();
    if (sc.mai_anim) engine::anim_play_clip(sc.mai_anim.get(), 2, nullptr, 0, 1, 0);
    if (engine::Obj* cam = sc.cam_anim.get()) {
        engine::ObjClass* c = engine::obj_class_of(cam);
        c->vt->activate(c, cam);
    }
    for (s32 i = 0; i < s32(u32(sc.extra_count)); ++i) {
        engine::Obj* o = sc.extras[i].get();
        engine::ObjClass* c = engine::obj_class_of(o);
        c->vt->activate(c, o);
    }
}

// @gow1 000a67f4  state 3, the main menu: the pause off (the second pad's code test applies all options);
// a bonus level asked for (0x53b12c names it) starts at once; then the menu's choice when it is done:
// 1 a new game (difficulty from Difficulty_Level, state 4), 2 a load once a save point's level is in
// (state 5)
void game_flow_menu_frame() {
    if (media::pad_code_entered(g_006d074c + 8 + 0x7c, 0x8b044410u)) save_apply_options(0x1f);
    game_set_pause(0);
    auto var_at = [](Game* g, u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + off); };
    if (const u32 bonus = *reinterpret_cast<be<u32>*>(g_0053b060 + 0xcc)) {
        std::strcpy(g_00505720, ptr<const char>(bonus));
        var_at(g_game_statics.game.get(), 0x1c4) = 0;   // Costume_Choice
        var_at(g_game_statics.game.get(), 0x1c0) = 1;   // Difficulty_Level
        *reinterpret_cast<be<u16>*>(g_00505050) = 1;
        game_flow_start_bonus();
    }
    game_flow_menu_pending();
    Game* g = g_game_statics.game.get();
    if (u32(var_at(g, 0x27c)) == 0) return;   // Done
    var_at(g, 0x1a8) = 0;                     // ShellStartState
    const s32 choice = s32(var_at(g_game_statics.game.get(), 0x278));   // Menu_Choice
    if (choice == 1) {
        *reinterpret_cast<be<u16>*>(g_00505050) = u16(u32(var_at(g_game_statics.game.get(), 0x1c0)));
        game_flow_new_game_scene();
        music_player_stop(music_player(), 4.0f);   // TOC 0x4fd100
        flow_state() = 4;
    } else if (choice == 2) {
        if (!level_savept_loaded()) return;
        save_status_reset_for_load();
        game_flow_clear_08();
        flow_state() = 5;
    }
}

// @gow1 000a2ad0  the movie player's "end now" test (never in this build)
u8 movie_cancel_check() { return 0; }

// the j-th light (class 6) of the base level's sub-levels (null past the end; the PS3 then writes at +0xe0
// of address 0)
static u8* nth_light(u32 j) {
    u32 k = j;
    for (engine::ObjLink* l = base_level(6)->active.get(); l; l = l->next.get()) {
        engine::ObjClass* lv = engine::sub_of_hdr(engine::obj_from_active_link(l));
        if (k < u32(lv->active_count)) {
            engine::ObjLink* found = lv->active.get();
            for (; found && k; --k) found = found->next.get();
            return reinterpret_cast<u8*>(engine::obj_from_active_link(found));
        }
        k -= u32(lv->active_count);
    }
    return nullptr;
}

// @gow1 000a4a18  the new game's wait (state 4 until it gives 0): once the hero level of the chosen costume
// is in, the HUD's movie, the hero spawned and "Athn01A" loaded next to the shell; once that level is in,
// the intro movie "Semo01" starts. Meanwhile the shell scene fades: the fire plane out from frame 30, the
// lights from frame 60 (both over 2 s), and the camera's animation plays to its end. 1: still waiting
static u32 game_flow_new_game_wait() {
    auto word = [](u32 o) -> be<u32>& { return *reinterpret_cast<be<u32>*>(g_0053b060 + o); };
    ShellScene& sc = shell_scene();
    if (u32(word(0x90)) == 0) {   // the hero not spawned yet
        HeroSlot* h = g_level_system.hero.get();
        Game* g = g_game_statics.game.get();
        if ((u32(h->flags) & kSlotLoaded) &&
            s32(h->index) == s32(u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + 0x1c4)))) {   // Costume_Choice
            hud_movie_start();
            hero_spawn();
            word(0x90) = 1;
            std::memcpy(g_00505720, "Athn01A", 8);
            // port debug aid: GOWC_START_LEVEL=<name> (up to 7 chars, e.g. athn02a) starts the new
            // game in that level instead of Athn01A (testing later levels without the route)
            if (const char* sl = std::getenv("GOWC_START_LEVEL"); sl && *sl && std::strlen(sl) < 8)
                std::strcpy(g_00505720, sl);
            word(0x94) = 0;
            level_load_with_shell(g_00505720);
        }
    } else if (u32(word(0x94)) == 0) {   // the movie not started yet
        const s32 slot = level_slot_find(g_00505720);
        if (slot >= 0 && (u32(g_level_system.levels[slot]->flags) & kSlotActive)) {
            word(0x94) = 1;
            media::movie_start("Semo01", g_level_system.levels_heap.get(), 0x7eff, u32(g_00539c64) == 1 ? 1 : 0);
        }
    }
    if (sc.fireplane) {
        const s32 t = s32(u32(sc._b4));
        if (t > 30) {
            const f32 a = f32(t - 30) / 120.0f;
            auto* part = reinterpret_cast<engine::C13Part*>(sc.fireplane.get());
            if (!(a < 1.0f)) engine::c13_part_set_alpha(part, 0.0f);
            else if (a > 0.0f) engine::c13_part_set_alpha(part, 1.0f - a);
        }
        if (s32(u32(sc._b4)) > 60) {
            f32 v = f32(s32(u32(sc._b4)) - 60) / 120.0f;
            if (!(v < 1.0f)) v = 1.0f;
            u32 lights = 0;
            for (engine::ObjLink* l = base_level(6)->active.get(); l; l = l->next.get())
                lights += u32(engine::sub_of_hdr(engine::obj_from_active_link(l))->active_count);
            for (s32 j = 0; j < s32(lights); ++j) {
                u8* light = nth_light(u32(j));
                *reinterpret_cast<be<f32>*>(light + 0xe0) = u32(*reinterpret_cast<be<u32>*>(light + 0xe8)) ? 1.0f - v : v;
            }
        }
        sc._b4 = u32(sc._b4) + 1;
    }
    if (engine::Obj* cam = sc.cam_anim.get()) {
        if (engine::anim_player_time(cam) < engine::anim_player_length(cam)) return 1;
    }
    return u32(word(0x94)) == 0 ? 1 : 0;
}

// @gow1 000a4fb0  the game flow to a level's start (state 9 for 60 frames, `arg` kept at +0xbc): the first
// control lock on; with `menu` the front end's interface, else the "none" interface (1) and the game's
// pause flag 0x6d09f4 cleared
void game_flow_level_start(s32 arg, u32 menu) {
    // PC harness (no PS3 counterpart): drop any queued hero_warp / hero_glide when a level entry begins.
    harness::gow1_clear_pending_motion();
    controls_lock_set(1, 0);
    if (menu != 0) {
        game_set_interface(1);
    } else {
        Game* g = g_game_statics.game.get();
        auto var_at = [g](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + off); };
        if (u32(var_at(0x1574)) != 1) {
            var_at(0x20c) = 1;
            for (u32 off = 0x157c; off <= 0x15a4; off += 4) var_at(off) = 0;
            var_at(0x1574) = 1;
            game_prompts_redraw(g);
        }
        render::g_video._4c = menu;
    }
    flow_state() = 9;
    *reinterpret_cast<be<s32>*>(g_0053b060 + 0xbc) = arg;
    *reinterpret_cast<be<u32>*>(g_0053b060 + 0xc0) = 60;
    *reinterpret_cast<be<u32>*>(g_0053b060 + 0x64) = 1;
    *reinterpret_cast<be<u32>*>(g_0053b060 + 0xb8) = 1;
}

// @gow1 000a2a0c  the save point slot is in, holds the player's save point (its state +0x7d) and is active
u32 save_point_ready() {
    const ItemSlot* s = g_level_system.items[0].get();
    u32 r = (u32(s->flags) >> 2) & 1;
    if ((u32(s->flags) & kSlotLoaded) == 0 || s32(g_0053aaa4[0x7d]) != s32(s16(u16(s->number)))) r = 0;
    return r;
}

// @gow1 000a577c  state 9, the level comes in: the world paused for the front end until the player stands
// in it (its actor's +0x164 at 1) at a ready save point and the waits (+0xc0 while the actor's flag 8,
// +0x64) are over; then the actor's place is noted from its node (and a checkpoint kept, +0xbc), the
// interface goes and the game plays (state 11). (+0x90: the Athn01A start script asked for first.)
void game_flow_level_in_frame() {
    game_set_pause(3);
    u8* f = g_0053b060;
    auto word = [f](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(f + off); };
    if (u32(word(0xb8)) != 0) return;
    const u32 player = u32(g_player_obj);
    if (player == 0) return;
    if (u32(word(0x90)) != 0) {
        if (u32(word(0xc4)) == 0) {
            // port debug aid: a GOWC_START_LEVEL sub-level without a start point of its own
            // (pand04z) takes any loaded level's start; with none at all the hero stays where it is. The
            // game itself only starts levels that have one (0x285c8 does not check).
            const char* lv = g_00505720;
            // port debug aid: a level the game only enters from another one (athn08a: from
            // atret01c by its WarpFrmRet06C entry point) is entered as the slot swap 0x290fc does it: the
            // hero put at the level's entry point (kind 2; GOWC_START_FROM=<level> picks the one whose "from"
            // parameter names it; also used when the level has a start point) with that point's camera volume (its parameter at +0xb0).
            // PC harness (no PS3 counterpart): apply the same entry-point / missing-start-point guard for level_load;
            // an explicit level_load `from` takes precedence over GOWC_START_FROM.
            const bool custom_start = std::getenv("GOWC_START_LEVEL") != nullptr || harness::gow1_level_load_active();
            const char* custom_from = harness::gow1_level_load_from();
            if (!custom_from) custom_from = std::getenv("GOWC_START_FROM");
            if (custom_start && (custom_from || !start_point_find(lv))) {
                const char* from = custom_from;
                LevelScriptObj* entry = nullptr;
                ListHead& list = g_script_entity_lists.list_539518;
                for (ListHead* n = list.next.get(); n != &list && !entry; n = n->next.get()) {
                    auto* o = static_cast<LevelScriptObj*>(reinterpret_cast<ValueNode*>(n)->value.get());
                    if (u16(o->rec_4c) != 2 || sdk::stricmp(handler_level_name(o), lv) != 0) continue;
                    ScriptParam* p = reinterpret_cast<ScriptParam*>(o + 1);   // +0xa8 from, +0xb0 volume
                    for (int i = 0; i < 2; ++i)
                        if (s32(p[i].code) != -1) {
                            g_script_variables.eval_obj = reinterpret_cast<ScriptObj*>(o);
                            p[i].value = engine::script_eval(&o->code, u32(o->code) + u32(s32(p[i].code)),
                                                             engine::kScriptString);
                        }
                    const char* f = ptr<const char>(u32(p[0].value));
                    std::fprintf(stderr, "start: entry point %s of %s from %s, camera %s\n", o->name.get(), lv,
                                 f ? f : "-", u32(p[1].value) ? ptr<const char>(u32(p[1].value)) : "-");
                    if (!from || (f && sdk::stricmp(from, f) == 0)) entry = o;
                }
                if (entry) {
                    ScriptEntity* pe = script_entity_of(g_script_entity_lists.player.get());
                    pe->flags = u32(pe->flags) & ~u32(kEntityFrozen);
                    player_place_at(entry, ptr<const char>(u32(reinterpret_cast<ScriptParam*>(entry + 1)[1].value)));
                    harness::gow1_level_load_clear();
                    word(0x90) = 0;
                    return;
                }
            }
            if (custom_start && !start_point_find(lv)) {
                lv = nullptr;
                std::fprintf(stderr, "start: no start point in %s, %s\n", g_00505720,
                             start_point_find(nullptr) ? "taking the first loaded one" : "none loaded");
            }
            if (lv || start_point_find(nullptr)) player_to_start(lv);
        }
        // PC harness (no PS3 counterpart): clear unconditionally before word(0x90) = 0 so a load-game
        // path (word(0xc4) != 0) cannot leak the level_load flag into a later normal level entry.
        harness::gow1_level_load_clear();
        word(0x90) = 0;
        return;
    }
    if (u32(word(0xcc)) != 0) {
        word(0xcc) = 0;
        *reinterpret_cast<be<s32>*>(g_0053aaa4 + 0x50) = -1;
    }
    word(0x24) = 1;
    u8* actor = ptr<u8>(*ptr<be<u32>>(player + 4));
    if (f32(*reinterpret_cast<be<f32>*>(actor + 0x164)) < 1.0f) return;
    if (save_point_ready() == 0) return;
    if (u32(word(0xc0)) != 0 && (u32(*reinterpret_cast<be<u32>*>(actor + 0x160)) & 8) != 0) {
        word(0xc0) = u32(word(0xc0)) - 1;
        return;
    }
    if (u32(word(0x64)) != 0) {
        word(0x64) = u32(word(0x64)) - 1;
        return;
    }
    word(0x24) = 0;
    if (u32(word(0xbc)) != 0) {
        word(0xbc) = 0;
        const u8* node = ptr<u8>(*reinterpret_cast<be<u32>*>(actor + 4));
        std::memcpy(actor + 8, node + 0x20, 0x40);   // its node's local matrix
        checkpoint_save();
    }
    game_set_interface(0);
    if (u32(word(0xc4)) != 0) word(0xc4) = 0;
    engine::sound_groups_fade(0, 0x7fff);
    flow_state() = 0xb;
}

// @gow1 000a573c  the game flow waits for a level (state 10; a script asked for a level that is not in yet,
// level_wait_for 0x36f30): the front end's interface, the wait flag +0xb8 set, the game's pause flag set
void game_flow_level_wait() {
    game_set_interface(1);
    g_0053b118 = 1;
    flow_state() = 10;
    render::g_video._4c = 1;
}

// @gow1 000a4f64  state 10: paused (mode 2) until the wait flag +0xb8 is cleared (the level is in), then the
// game's interface and playing (state 11)
void game_flow_level_wait_frame() {
    game_set_pause(2);
    if (u32(g_0053b118) != 0) return;
    game_set_interface(0);
    flow_state() = 0xb;
}

// @gow1 000a51b0  state 4, the new game: the world runs; when the wait is over, the shell is left and the
// intro movie plays (inside the next frame's end hook); two frames later, once the movie is over
// (0x539574 set), the level start: "Athn01A" activated
void game_flow_new_game_frame() {
    game_set_pause(0);
    auto& delay = *reinterpret_cast<be<s32>*>(g_0053b060 + 0x64);
    const s32 n = delay;
    if (n == 0) {
        if (game_flow_new_game_wait() != 0) return;
        render::g_video._4c = 0;
        level_shell_leave();
        media::movie_set_skippable(0);
        media::movie_play(1);
    } else {
        delay = n - 1;
        if (n - 1 != 0) return;
        if (u32(g_script_entity_lists._d8) != 0) {   // (0x539574) the level slot started
            game_flow_level_start(1, 0);
            // (port debug aid s72: with GOWC_START_LEVEL the lock is left off; only Athn01A's start script
            // clears it)
            controls_lock_set(0, std::getenv("GOWC_START_LEVEL") ? 0 : 1);
            level_slot_activate(level_slot_find(g_00505720));
            g_0053b118 = 0;
            return;
        }
    }
    delay = 2;
}

// @gow1 000a5624  state 12, the pause menu over the game: the second pad's code test applies all options and
// refills the hero; paused (mode 1); once the menu is done (game +0x280) the game's +0x1bc takes the flow's
// +0x28 and the choice (+0x278) runs: 0 the flow's +0x2c becomes the choice and the game plays (state 11),
// 1 continue, 2 / 3 a new start (+0x1a8 = 0 / 1)
void game_flow_continue();   // 0xa52a8 below
void game_flow_pause_frame() {
    if (media::pad_code_entered(g_006d074c + 8 + 0x7c, 0x8b044410u)) {
        save_apply_options(0x1f);
        player_stats_refill(ptr<PlayerCtl>(u32(g_player_obj)), 1);
    }
    game_set_pause(1);
    auto var_at = [](u32 off) -> be<u32>& {
        return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g_game_statics.game.get()) + off);
    };
    if (u32(var_at(0x280)) == 0) return;
    var_at(0x1bc) = u32(*reinterpret_cast<be<u32>*>(g_0053b060 + 0x28));
    const s32 choice = s32(u32(var_at(0x278)));
    if (choice == 1) {
        game_flow_continue();
    } else if (choice < 2) {
        if (choice == 0) {
            var_at(0x278) = u32(*reinterpret_cast<be<u32>*>(g_0053b060 + 0x2c));
            flow_state() = 0xb;
        }
    } else if (choice == 2) {
        var_at(0x1a8) = 0u;
        game_flow_start();
    } else if (choice == 3) {
        var_at(0x1a8) = 1u;
        game_flow_start();
    }
}

// @gow1 000a6948  the game flow's frame
}  // namespace gowc::game
extern "C" unsigned char g_00505040[];   // the level name the game waits for (level_queue.cpp)
namespace gowc::game {
namespace { const char* g_00505040_name() { return reinterpret_cast<const char*>(g_00505040); } }
void game_flow_frame() {
    {   // port debug aid: GOWC_FLOWLOG=n / harness var "flow_log" prints the flow state every n-th frame
        const int flow_ev = harness::g_var_flow_log.get();
        const u32 every = flow_ev > 0 ? u32(flow_ev) : 0u;
        static u32 n = 0;
        if (every && (n++ % every) == 0) {
            const LevelSystem& l = g_level_system;
            std::fprintf(stderr, "flowlog %u: state %u b8 %u 64 %u c0 %u c4 %u player %08x wait '%s' q cmd %u count %d slots '%s' %x '%s' %x paused %u\n", n,
                      u32(flow_state()), u32(*reinterpret_cast<be<u32>*>(g_0053b060 + 0xb8)),
                      u32(*reinterpret_cast<be<u32>*>(g_0053b060 + 0x64)), u32(*reinterpret_cast<be<u32>*>(g_0053b060 + 0xc0)),
                      u32(*reinterpret_cast<be<u32>*>(g_0053b060 + 0xc4)), u32(g_player_obj), g_00505040_name(),
                      u32(l.command), s32(l.count), l.levels[0]->name, u32(l.levels[0]->flags), l.levels[1]->name,
                      u32(l.levels[1]->flags), u32(l.paused));
            const ScriptEntityLists& s = g_script_entity_lists;
            auto lstate = [](const LevelSlot* sl) { return sl->level ? u32(u16(sl->level->hdr.state)) : 0xffffu; };
            std::fprintf(stderr, "flowlog-script: restart %u gone %u d8 %u step %d lvl state %x %x\n", u32(s.restart),
                         s.gone_levels.next.get() != &s.gone_levels ? 1u : 0u, u32(s._d8), s32(g_checkpoint_load_step),
                         lstate(l.levels[0].get()), lstate(l.levels[1].get()));
        }
    }
    flow_70() = 0;
    if (game_prompt_count(g_game_statics.game.get()) > 0) {
        if (pad_removed_frame() != 0) return;
        if (disc_removed_frame() != 0) return;
    }
    const u32 state = u32(flow_state());
    // PC feature: in play (11) or a menu over it (pause 12, the menus over the game 13): exact flow state for
    // Start / Select swap, Circle-back, presets, and safe photo-mode entry/abort (platform/pc_camera.h)
    const bool in_play = state == 11;
    const bool movie = s32(media::g_movie.stage) != 0;
    const u8* game_obj = reinterpret_cast<const u8*>(g_game_statics.game.get());
    const bool popup = game_obj && (u32(*reinterpret_cast<const be<u32>*>(game_obj + 0x1530)) != 0 ||
                                    u32(*reinterpret_cast<const be<u32>*>(game_obj + 0x152c)) != 0);
    const bool can_photo = in_play && !movie && !popup && u32(g_level_system.command) == 0 && s32(g_level_system.count) == 0;
    platform::pc_camera::note_flow(state >= 11 && state <= 13, in_play, can_photo);
    if (state > 18) return;
    if (void (*f)() = kStateFrame[state]) f();
}

// @gow1 000a6b84  (always 0)
u32 game_update() {
    mem::heap_watch_frame();   // port debug aid (GOWC_HEAPWATCH)
    music_frame(music_player());
    auto* level = reinterpret_cast<engine::ObjClass*>(level_perm_or_innermost());
    engine::ObjClass* m = g_006cffd0[engine::obj_class(level->hdr.id)];
    m->vt->slot_40(m, &level->hdr);
    game_flow_frame();
    engine::ObjClass* world = engine::world_class();
    world->vt->slot_44(world);
    return 0;
}

namespace {
be<u32>& game_word(u32 off) { return *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g_game_statics.game.get()) + off); }
be<u32>& flow_word(u32 off) { return *reinterpret_cast<be<u32>*>(g_0053b060 + off); }

// what the prompt queue (page_queue_take 0xa28c4) hands the frame
struct PromptRequest {
    be<s32> prompt;     // 0x00 a prompt to show (>= 0)
    be<s32> choice;     // 0x04 a choice to open (>= 0)
    be<s32> held;       // 0x08 a held prompt (>= 0; 0 closes one)
    be<f32> time;       // 0x0c the prompt's time
    be<u32> flag;       // 0x10 -> Game +0x1548
    be<u32> arg;        // 0x14 -> Game +0x1550 / +0x5c
    be<s32> hint_a;     // 0x18 -> Game var +0x14 (its state var +0x214 = 2)
    be<s32> hint_b;     // 0x1c -> Game var +0x18 (+0x218 = 2)
};
}  // namespace

// @gow1 000a2c58  the death fade: the flow's +0x18 set to the fade length (0x505718), the TimeWarpBlur
// template's entry 999 started as a screen fade
void game_death_fade() {
    *reinterpret_cast<be<f32>*>(g_0053b060 + 0x18) = f32(g_00505718);
    u8* t = reinterpret_cast<u8*>(vfs::template_instance(g_0053a6a0.get(), 0x3e7, true));
    render::fade_start(reinterpret_cast<const render::FadeKeys*>(t + 0x14));
}

// @gow1 000a2cac @gow2-open 000b46dc  the in-game prompts (answered to the scripts) and the whole HUD taken down
void game_hud_drop() {
    game_prompt_drop(g_game_statics.game.get(), 1);
    game_hud_off(g_game_statics.game.get(), 1);
}

// @gow1 000a475c  the hero died (only while playing, state 0xb): the HUD down, the music faded out (0.5 s)
// and its mix 1 over 3 s, the death screen's vars (+0x278 0, +0x25c 1, +0x27c 0), the fade, state 0xe
void game_flow_death() {
    if (s32(flow_state()) != 0xb) return;
    game_hud_drop();
    music_player_stop(music_player(), 0.5f);
    music_player_set_mix(3.0f, music_player(), 1);
    game_word(0x278) = 0u;
    game_word(0x25c) = 1u;
    game_prompts_redraw(g_game_statics.game.get());
    game_word(0x27c) = 0u;
    game_death_fade();
    flow_state() = 0xe;
}

// @gow1 000a2a50  the death timer (+0x18) cleared, the game's pause flag 0x6d09f4 too
void death_timer_clear() {
    render::g_video._4c = 0u;
    *reinterpret_cast<be<u32>*>(g_0053b060 + 0x18) = 0u;   // (a word store: 0.0f)
}

// @gow1 000a2a6c @gow2-twin 000b4538  1 while the death timer (+0x18) runs (> 0)
s32 death_timer_running() { return *reinterpret_cast<be<f32>*>(g_0053b060 + 0x18) > 0.0f ? 1 : 0; }

// @gow1 000a2a90 @gow2-twin 000b455c  the death timer counted down by the frame time; 1 when it is over (<= 0)
s32 death_timer_tick() {
    be<f32>& t = *reinterpret_cast<be<f32>*>(g_0053b060 + 0x18);
    const f32 left = f32(t) - f32(g_0052b74c);
    t = left;
    return left <= 0.0f ? 1 : 0;
}

void checkpoint_restart();   // game_start.cpp (0xb6aec)

// @gow1 000a52a8  continue from the checkpoint: the pages, prompts and in-game prompts reset, the music
// stopped, the flow's +0xc4 cleared, the checkpoint queued, the level start with the front end's interface
void game_flow_continue() {
    // PC harness (no PS3 counterpart): drop any pending level_load or warp/glide when continuing from a checkpoint.
    harness::gow1_level_load_clear();
    harness::gow1_clear_pending_motion();
    page_stack_reset();
    prompts_reset();
    game_prompt_drop(g_game_statics.game.get(), 0);
    music_player_stop(music_player(), 0.0f);
    flow_word(0xc4) = 0u;
    checkpoint_restart();
    game_flow_level_start(0, 1);
}

u32 player_death_offer(u32 player);   // player.cpp (0x71aa0)

// @gow1 000a50d0  state 8, a game comes in (the front end's world held): once the chosen costume's hero level
// is in, the HUD's movie and the hero spawned (+0x90); then with +0xc4 the checkpoint is read back, else
// the start level (0x505720) loaded alone; the level start (arg 1 without +0xc4) with the flow's +0x30 as menu
void game_flow_saved_game_frame() {
    game_set_pause(3);
    HeroSlot* h = g_level_system.hero.get();
    const u32 costume = game_word(0x1c4);
    if (!(u32(h->flags) & kSlotLoaded) || s32(h->index) != s32(costume)) return;
    hud_movie_start();
    hero_spawn();
    flow_word(0x90) = 1u;
    if (u32(flow_word(0xc4)) != 0) checkpoint_restart();
    else level_load_fresh(g_00505720, nullptr, 0);
    game_flow_level_start(u32(flow_word(0xc4)) == 0 ? 1 : 0, flow_word(0x30));
}

// @gow1 000a5478  state 14, the hero died: while the death fade runs the world plays on; when it ends the
// death screen comes up (+0x25c 2, or 3 with the easier difficulty offered, which also unlocks trophy 0x14
// unless an "Arena" level is in), its answer cleared. Then the world is paused until it is answered
// (+0x27c): the music's mix 0 over 1 s, and by the choice (+0x278) 0 continue, 2 continue with the flow's
// +0xc8 set, 1 quit to the front end (+0x1a8 cleared)
void game_flow_death_frame() {
    const s32 running = death_timer_running();
    if (running != 0) {
        game_set_pause(0);
        if (death_timer_tick() == 0) return;
        u32 screen = 2;
        if (player_death_offer(u32(g_player_obj)) != 0) {
            bool arena = false;
            for (const auto& slot : g_level_system.levels) {
                const LevelSlot* l = slot.get();
                if (l && (u32(l->flags) & 1) && sdk::strnicmp(l->name, "Arena", 5) == 0) {
                    arena = true;
                    break;
                }
            }
            if (!arena) {
                platform::trophy_unlock(0x14);
                screen = 3;
            }
        }
        game_word(0x278) = 0u;
        game_word(0x25c) = screen;
        game_prompts_redraw(g_game_statics.game.get());
        game_word(0x27c) = 0u;
        death_timer_clear();
        return;
    }
    game_set_pause(1);
    if (u32(game_word(0x27c)) == 0) return;
    music_player_set_mix(1.0f, music_player(), 0);
    const u32 choice = game_word(0x278);
    if (choice == 1) {
        game_word(0x1a8) = u32(running);
        game_flow_start();
        return;
    }
    if (choice == 2) {
        flow_word(0xc8) = 1u;
    } else if (choice != 0) {
        return;
    }
    game_flow_continue();
}

// @gow1 000a4824  the save screen (only while playing): the HUD down, `arg` kept in the flow's +0x5c and shown
// (+0x268), state 0xf
void game_flow_save(u32 arg) {
    if (s32(flow_state()) != 0xb) return;
    game_hud_drop();
    flow_word(0x5c) = arg;
    game_word(0x278) = 0u;
    game_word(0x268) = u32(flow_word(0x5c));
    game_prompts_redraw(g_game_statics.game.get());
    game_word(0x27c) = 0u;
    render::g_video._4c = 0u;
    flow_state() = 0xf;
}

// @gow1 000a2cf4  before a menu over the game: the hint vars +0x280 / +0x284 cleared, +0x1bc (saved to the
// flow's +0x28, then 1) and +0x278 (saved to +0x2c, then 0), the prompts' page off, the in-game interface off
void game_menu_hud_off() {
    game_word(0x280) = 0;
    game_word(0x284) = 0;
    flow_word(0x28) = u32(game_word(0x1bc));
    game_word(0x1bc) = 1;
    flow_word(0x2c) = u32(game_word(0x278));
    game_word(0x278) = 0;
    game_hud_off(g_game_statics.game.get(), 0);
    render::g_video._4c = 0;
}

// @gow1 000a2ee0  with no prompt up, the newest queued prompt id (the last of the eight not -1) set
void game_prompt_show_queued() {
    Game* g = g_game_statics.game.get();
    if (u32(game_word(0x1528)) != 0 || u32(game_word(0x152c)) != 0 || u32(game_word(0x1530)) != 0) return;
    s32 id = -1;
    for (s32 i = 7; i >= 0; --i) {
        id = g_prompt_ids[i];
        if (id != -1) break;
    }
    // PC test aid (env only, not PS3 behaviour): GOWC_PROMPT_TEST=<a>[-<b>] shows HUD prompt a (or a..b,
    // a new one every 120 frames of this call) when the game shows none, to check the PC icons of every prompt
    static const char* const test = std::getenv("GOWC_PROMPT_TEST");
    if (test && id == -1) {
        static u32 calls = 0;
        const s32 a = std::atoi(test);
        const char* dash = std::strchr(test, '-');
        const s32 b = dash ? std::atoi(dash + 1) : a;
        id = a + s32((calls++ / 120) % u32(b - a + 1));
    }
    game_set_prompt(g, id);
}

// @gow1 000a3090  with the prompts idle (var +0x20c -1, mode +0x1574 2, nothing up) the next queued request
// (0xa28c4) started: a prompt (with its time), a choice, or a held prompt (the hint vars first); 1 when one
// was taken
u32 game_prompt_take_request() {
    Game* g = g_game_statics.game.get();
    if (s32(game_word(0x20c)) != -1 || u32(game_word(0x1574)) != 2 || u32(game_word(0x1528)) != 0 ||
        u32(game_word(0x152c)) != 0 || u32(game_word(0x1530)) != 0)
        return 0;
    PromptRequest r;
    if (page_queue_take(&r) == 0) return 0;
    if (s32(r.prompt) >= 0) {
        game_word(0x1548) = u32(r.flag);
        game_word(0x1550) = u32(r.arg);
        game_prompt_show(g, s32(r.prompt), r.time);
        return 1;
    }
    if (s32(r.choice) >= 0) {
        game_choice_open(g, s32(r.choice));
        return 1;
    }
    const s32 held = r.held;
    if (held < 0) return 1;
    if (s32(r.hint_a) != 0) {
        if (s32(game_word(0x14)) != s32(r.hint_a)) {
            game_word(0x14) = u32(r.hint_a);
            game_word(0x214) = 2;
            game_prompts_redraw(g);
        }
    } else if (s32(r.hint_b) != 0 && s32(game_word(0x18)) != s32(r.hint_b)) {
        game_word(0x18) = u32(r.hint_b);
        game_word(0x218) = 2;
        game_prompts_redraw(g);
    }
    game_word(0x5c) = u32(r.arg);
    game_word(0x1530) = u32(held);
    game_word(0x228) = u32(held);
    game_prompts_redraw(g);
    if (held == 0) return 1;
    game_hud_off(g, 1);
    *reinterpret_cast<be<f32>*>(reinterpret_cast<u8*>(g) + 0x153c) = -1.0f;
    game_prompt_controls(g, 1);
    game_word(0x27c) = 0;
    return 1;
}

// @gow1 000a3954  state 0xb (playing): the world running (pause 0, the in-game interface on), the stat
// timers counted down by the frame (ms); start (0x100) pressed and released opens the pause menu (state 0xc;
// its page 2 in the arena or Olymp04, else 1), select (0x800) the move list (state 0xd); so do a menu request
// (flow +0x70) and the system taking the pads. Otherwise a queued prompt request is taken, else the newest
// queued prompt shown.
void game_flow_playing() {
    // PC feature (no PS3 counterpart): photo mode (platform/pc_camera.h) holds the world as the pause menu does,
    // without the menu, and flies the camera
    if (platform::pc_camera::photo_active()) {
        game_set_pause(1);
        pc_photo_camera_frame();
        return;
    }
    platform::pc_camera::note_play_frame();
    game_set_pause(0);
    if (u32(render::g_video._4c) == 0) render::g_video._4c = 1;
    player_stats_timers_tick(u32(s64(f32(g_0052b750) * 1000.0f)));
    const auto* pad = reinterpret_cast<const be<u32>*>(g_006d074c + 8 + 0x28);   // pad 0: held, held before
    const u32 held = pad[0];
    const u32 changed = held ^ u32(pad[1]);
    const u32 pressed = held & changed;
    if (pressed & 0x100) flow_word(0x68) = 1;
    if (pressed & 0x800) flow_word(0x6c) = 1;
    const u32 released = changed & ~held;
    bool menu = u32(flow_word(0x70)) != 0;
    const u32 start_down = flow_word(0x68);
    if (!menu && start_down != 0 && u32(flow_word(0x6c)) == 0 && (released & 0x100)) menu = true;
    if (!menu && platform::g_sysutil->pads_intercepted != 0) menu = true;
    if (menu) {
        u32 page = 1;
        for (s32 i = 0; i < 2; ++i) {
            LevelSlot* s = g_level_system.levels[i].get();
            if (!s || !(u32(s->flags) & 1)) continue;   // (the PS3 reads the flags before the null test)
            if (sdk::strnicmp(s->name, "Arena", 5) == 0 || sdk::stricmp(s->name, "Olymp04") == 0) {
                page = 2;
                break;
            }
        }
        game_menu_hud_off();
        game_word(0x254) = page;
        game_prompts_redraw(g_game_statics.game.get());
        flow_word(0x68) = 0;
        flow_word(0x20) = 0xc;
        flow_word(0x6c) = 0;
        return;
    }
    if (u32(flow_word(0x6c)) != 0 && start_down == 0 && (released & 0x800)) {
        game_menu_hud_off();
        game_word(0x258) = 1;
        game_prompts_redraw(g_game_statics.game.get());
        flow_word(0x68) = 0;
        flow_word(0x20) = 0xd;
        flow_word(0x6c) = 0;
        return;
    }
    if (released & 0x100) flow_word(0x68) = 0;
    if (released & 0x800) flow_word(0x6c) = 0;
    if (game_prompt_take_request() != 0) return;
    game_prompt_show_queued();
}

}  // namespace gowc::game
