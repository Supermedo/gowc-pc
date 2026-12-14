// SuperMedo God of War Collection PC - decompiled GOW2: the game object's construction (0x393c8; GOW1
// src/gow1/game/game_object.cpp game_construct 0x2ff4c). GOW2's object is 0x2024 bytes: 260 named interface
// variables (words +0x14..+0x420) in a hash table of 0x119 slots at +0x434 (GOW1: 170 in 0xbf), then the
// options, the progress state and a class 26 sound body at +0x1fd8. It also makes its own camera on the main view
// and wakes the "CXT_ScreenGO" instance.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include "gow1/core/trig.h"
#include "gow1/engine/c13_part.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/name_hash.h"
#include "gow1/mem/heap.h"
#include "gow1/engine/object.h"
#include "gow1/game/game_object.h"
#include "gow1/platform/media.h"
#include "gow1/platform/trophy.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow2/engine/flash_player2.h"
#include "sdk/libc.h"
#include "gow1/engine/util_rng.h"

extern "C" {
// GOW2 globals (not named yet)
extern gowc::be<gowc::u32> g_007f0e58;    // the main view (its cameras)
extern gowc::u8 g_007f06e0[0xb0];         // the null camera definition
extern gowc::be<gowc::u32> g_0054ecf8;    // Vibration's saved setting (1)
extern gowc::be<gowc::u32> g_00576860;    // WideScreen's setting
extern gowc::be<gowc::u32> g_00576864;    // ProgressiveScan's setting
extern gowc::be<gowc::s16> g_005434a0;    // +0x220's start value
extern gowc::be<gowc::u32> g_00576764;    // +0x218's start value
extern gowc::be<gowc::u32> g_00576768;    // whole seconds played (game_flow2.cpp)
extern gowc::be<gowc::u32> g_007eec74[];   // the instances' child-list slots by class
extern gowc::be<gowc::u32> g_007f2e4c;    // the view being drawn
extern gowc::be<gowc::f32> g_00543444;    // the screen objects' field of view (radians)
extern gowc::u8 g_00543440[4];            // the last move code letter (game_move_info2)
extern gowc::be<gowc::s32> g_0056ba4c[2];  // [0] set: the sound volumes changed (sound_banks.cpp)
extern gowc::be<gowc::u32> g_0057678c;
extern gowc::u8 g_00821cd4[0xb8];         // the sound settings (+0x90 the volumes, 0..0x400; GOW1 0x6cfe0c + 0x80)
extern gowc::be<gowc::f32> g_0056baec;    // the frame time
extern char g_00575488[8][0x80];          // the movie list's eight lines
extern gowc::be<gowc::u32> g_00578158;    // the unlocks (0x0f: by 'G' level, 0xf0: by 'C' level, 0x100: 'CE')
extern char g_00575888[8][0x80];          // the move list's eight name lines
extern char g_00575c88[8][0x80];          // their button lines
extern char g_00576088[0x80];             // the selected move's line
extern gowc::u8 g_005710f4[];             // the "EV_" variables (0x1c each: +0 value, +8 name, +0x18 type; ends at an empty name)
extern gowc::u8 g_0058b934[];             // the statistics (words)
extern gowc::u8 g_00575450[0x28];         // the message text's two banks (0x14 each: +4 index, +8 messages, +0xc count)
// not decompiled yet (GOW2): the game object's table 0x511320
// the variables' change handlers
// the move list's ids (not decompiled yet)
// the movie list's (not decompiled yet)
extern gowc::u8 g_006b9f0c[0x10];         // three words and a float (1)
extern gowc::be<gowc::u32> g_00577e28;    // the movie list's pick
extern gowc::be<gowc::u32> g_0058b930;    // the music player
extern gowc::u8 g_005753f8[0xe00];        // +0xdf8 the video frame game_frame_begin2 last ran in
extern gowc::be<gowc::s32> g_00577de8;    // the game flow's state (GOW1 0x53b080)
extern gowc::be<gowc::u32> g_00577e38, g_00577e3c, g_00577e44, g_00577e2c;   // menus up (GOW1 0x53b0dc..)
extern gowc::be<gowc::u32> g_00577ce0;    // the movie list is up
extern gowc::be<gowc::u32> g_00577968;    // the player
extern gowc::be<gowc::f32> g_005395b8;    // 0.0
extern gowc::u8 g_005775b8[0x3b4];         // the hero state (+0x60 magic, +0x64 the third meter, +0x70 the orbs)
extern gowc::be<gowc::u32> g_0057664c[2];  // the level system's two level slots
extern gowc::be<gowc::f32> g_00539648;    // the prompt's fade time
// not decompiled yet (GOW2)
extern gowc::u8 g_00577c30[0x278];          // the game flow's block: +0 the menu state
extern gowc::u8 g_00822544[];              // (no size: at 0x82253c + 8) the two pads
extern gowc::be<gowc::u32> g_00576830;     // set: a start from the saves
extern gowc::be<gowc::u32> g_00576834;     // (set by the bonus menu's free play)
extern gowc::be<gowc::u32> g_00577cd4[];   // +4 (flow +0xa8): the frame the movie list was last switched
extern gowc::be<gowc::u32> g_00577cdc;     // (flow +0xac) set when the movie list is switched
}
namespace gowc::engine { void flash_inst_stop2(gowc::u32 f); }
namespace gowc::engine {   // engine/pc_options.cpp (PC)
bool pc_option_get(const char* name, gowc::u32* type, const void** val);
bool pc_option_set(const char* name, gowc::u32 type, const void* val);
}   // 0x2772b0 (flash_player2.cpp; GOW1 flash_inst_stop 0x181e50)

namespace gowc::engine {
void anim_player_seek2(void* anim, f32 time);          // 0x20e36c (class3_track2.cpp)
f32 anim_player_length2(void* anim);                  // 0x20ea10 (class3_track2.cpp)
void c13_part_set_layer_mode2(u8* o, s32 mode);       // 0x27c3e4 (trail2.cpp)
Instance* instance_from_def2(const ObjDef* def);      // 0x24ec34 (instance2.cpp)
void instance_def_release2(Instance* in);             // 0x24ea98 (instance_put2.cpp)
void instance_set_time_group2(Instance* in, s16 group);   // 0x24c484
void level_class_collect_def2(ObjClass* c, const ObjDef* def, be<u32>* list);   // 0x255504 (instance_level2.cpp)
u32 anim_play_clip2(f32 blend, Obj* anim, u32 clip, be<u32>* out, u32 max, s32 a, s32 b);   // 0x20f384 (model2.cpp)
Camera* camera_alloc();                                  // 0x2647b4 (src/engine/engine/camera_alloc.cpp)
void camera_construct2(void* cam, const ObjDef* def);   // 0x264594 (src/gow2/engine/camera_server2.cpp)
void c26_def_init_empty2(void* d);                      // 0x2a45d0 (src/gow2/engine/c26_server2.cpp)
void c26_obj_play2(void* emitter, u32 sound);           // 0x2a3f68 (c26_server2.cpp)
void c26_obj_stop_sound2(void* emitter, u32 sound);     // 0x2a35b0
void c26_obj_stop_named2(void* emitter, const char* name);   // 0x2a3bb0
u32 named_sound_find2(const char* name);                // 0x2a91ac
}

namespace gowc::render {
void set_screen_aa(u8 mode);   // 0x23fe8c (screen_targets.cpp)
void view_add_camera(View* v, engine::Camera* cam, u32 priority);   // 0x298d80 (src/engine/render/view_cameras.cpp)
}

namespace gowc::engine {
bool uw_hud_anchored2();   // src/gow2/engine/flash_display2.cpp
}

namespace gowc::game {
void game_flash_stop2(u8* g);   // 0x301c0 (twins_b173.cpp)
void game_pickup_line_show2(f32 t, u8* g, s32 id);   // 0x31d20
s32 game_msg_line2(u32 game, s32 id, s32 i, bep<const char>* out);   // 0x31a70 (messages2.cpp)
void game_zone_choice_changed2(void* g, GameVar* v);       // 0x31b40
void game_volume_changed2(void* g, GameVar* v);            // 0x33ea0
void game_widescreen_changed2(void* g, GameVar* v);        // 0x33bf8
void game_progressive_scan_changed2(void* g, GameVar* v);  // 0x2f3c8
void game_sound_mode_changed2(void* g, GameVar* v);        // 0x33b90
s32 game_move_info2(void* g, s32 id, be<u32>* a, be<u32>* b, be<u32>* c);   // 0x30b50
s32 game_move_listed2(void* g, s32 id);   // 0x30e38
s32 game_move_new2(void* g, s32 id);      // 0x3103c
u32 rumble_named_hold2(const char* name);   // 0xc9fd4 (rumble2.cpp)
void rumble_named_play2(const char* name);  // 0xc9e9c (rumble2.cpp)
void game_destruct2(u8* g);                      // 0x344bc
void game_destroy2(u8* g);                       // 0x34624
void vibration_changed2(void* g, GameVar* var);  // 0x33c34
void game_move_seen_set2(void* g, s32 id);       // 0x2f8a4
s32 game_move_entry_find2(void* g, s32 id);      // 0x2f8d8
void continue_word_set2(u32 v);                  // 0xc9d2c (game_flow2.cpp)
s32 anim_player_clip2(engine::Obj* anim);   // 0x183bc (script_handlers2.cpp)
void movie_play2(const char* name, s32 mode, u32 wait);   // 0x1efcc (script_entity_call2.cpp)
void music_play2(f32 fade, u32 player, const char* track, s32 cross, s32 flag, s32 sync);   // 0xcdd50 (music2.cpp)
void game_note_pickup_button2(u32 game, u32 inst);   // 0x338b4 (game_flow2.cpp)
void music_stop_all2(void* player, f32 fade);   // 0xcd318 (music2.cpp)

u32 slot_ret0_b173(void*);   // 0x2f7a0 "return 0" (vslots_b173.cpp; c19: was GOW1 game_src_result, a link stub in gow2)
const char* object_name2(u32 o);        // 0x270940 (game_flow2.cpp)
void game_frame_begin2(u8* g);
s32 hero_all_upgraded2(u32 player);   // 0x89d8c (hero_stats2.cpp)

s32 game_src_get2(void* g, const char* name, u32* type, const void** val);
s32 game_src_set2(void* g, const char* name, u32 type, const void* v);
const char* pc_option_text2(s32 id, s32 idx);   // pc_options2.cpp (the PC settings rows' labels)
s32 game_src_command2(void* g, const char* cmd, const char* arg, s32 id);
void save_status_select2(s32 slot);   // 0xbaa1c (save2.cpp)
void script_event_post2(u32 event, u32 arg, u32 a, u32 b, u32 instance);   // 0x1fc8c (script_frame2.cpp)
void follow_volume_add_named2(const char* name, s32 kind, f32 w);           // 0x59704 (follow_cam2.cpp)
void hero_cam_set_volumes2(u32 on);                                         // 0x56650 (follow_cam2.cpp)

namespace {

constexpr u32 kVarCount2 = 260;
constexpr u32 kVarSlots2 = 0x119;
constexpr u32 kVarSlotsAt = 0x434;

be<u32>& word(u8* g, u32 off) { return *reinterpret_cast<be<u32>*>(g + off); }
GameVar* slot(u8* g, u32 i) { return reinterpret_cast<GameVar*>(g + kVarSlotsAt + i * u32(sizeof(GameVar))); }


using Slot = void (*)();
const Slot k_game_vt2[] = {reinterpret_cast<Slot>(game_src_get2), reinterpret_cast<Slot>(game_src_set2), reinterpret_cast<Slot>(game_src_command2), reinterpret_cast<Slot>(slot_ret0_b173),
                           reinterpret_cast<Slot>(game_frame_begin2), reinterpret_cast<Slot>(game_destruct2), reinterpret_cast<Slot>(game_destroy2)};   // @gow2 00511320

// one of the variables the constructor registers, in its order (the word's initial value goes in after it)
struct GameVarInit2 {
    u8 type;             // 0 string, 1 float, 7 integer, 42 a statistic
    const char* name;
    u8 saved;
    s32 init;
    void (*on_change)();
};

}  // namespace

// @gow2 000320c4  (GOW1 game_play_sound 0x2e3b4) sound slot `slot` (its name: 0x5753f8 + 0xd28, 0x20 each) plays
// `sound` ("SND_" added when missing) on the game's sound emitter (+0x1fd8); the slot's previous sound stops first when
// it loops; no name: the slot's sound stops and the slot is emptied
void game_play_sound2(void* gv, s32 slot, const char* sound) {
    const u32 body = *ptr<be<u32>>(addr_of(gv) + 0x1fd8);
    char* cur = reinterpret_cast<char*>(g_005753f8 + 0xd28 + slot * 0x20);
    if (!sound || !sound[0]) {
        if (!cur[0]) return;
        engine::c26_obj_stop_named2(ptr<void>(body), cur);
        cur[0] = 0;
        return;
    }
    char name[0x40] = {};
    if (sdk::strnicmp("SND_", sound, 4) != 0) std::strcpy(name + std::strlen(name), "SND_");
    std::strcat(name, sound);
    if (cur[0]) {
        u32 old = addr_of(engine::find_named(cur));
        if (!old) old = engine::named_sound_find2(cur);
        if (old && engine::sound_loops(ptr<engine::ObjDef>(old))) engine::c26_obj_stop_sound2(ptr<void>(body), old);
    }
    std::strcpy(cur, name);
    u32 d = addr_of(engine::find_named(name));
    if (!d) d = engine::named_sound_find2(name);
    engine::c26_obj_play2(ptr<void>(body), d);
}

namespace {

// @gow2 00032f7c  (GOW1 game_sound_var_changed 0x2eb94) Sound1..Sound4 changed: that slot plays the new text
void sound_var_changed2(void* g, GameVar* var) {
    char* end;
    const u32 n = u32(std::strtoul(var->name.get() + 5, &end, 10));
    game_play_sound2(g, s32(n - 1), ptr<const char>(u32(*var->value.get())));
}

// @gow2 0003424c  the sprite the flash player is setting a variable in now (class 27's level: +0x50 its flash
// instance, +0xdc its player, +0xcb4 that sprite; 0: none)
u32 flash_setting_sprite2() {
    const u32 lvl = vcall<u32>(engine::obj_class_by_index(27), 18);
    if (!lvl) return 0;
    const u32 inst = *ptr<be<u32>>(lvl + 0x50);
    if (!inst) return 0;
    return *ptr<be<u32>>(u32(*ptr<be<u32>>(inst + 0xdc)) + 0xcb4);
}

// ---- the screen objects (ScreenGO / AddSO / RemSO): a "go<name>" instance drawn on the flash
// player's setting sprite through its matrix hook (+0x5c; the instance in +0x60).
namespace {
be<u32>& sw(u32 a) { return *ptr<be<u32>>(a); }
be<f32>& sf(u32 a) { return *ptr<be<f32>>(a); }
u16 sh(u32 a) { return *ptr<be<u16>>(a); }
// the world matrix's stamp moved on; the node's +0x68 takes it when it has no parent (+0x60 -1)
void touch_world(u32 n) {
    const u64 stamp = u64(engine::g_xform_stamp) + 1;
    engine::g_xform_stamp = stamp;
    *ptr<be<u64>>(n + 0x68) = s16(sh(n + 0x60)) == -1 ? stamp : 0ull;
}
}  // namespace

// @gow2 00034098  a screen object's model part (node: a class 15 or 17 child): layer mode 4, flags +0xc0 |= 0x100000
// and +0xc8 &= ~0x100000, its position zeroed, mask 0x40000000, and the entry of its level's list (+0x80, the entry's
// +6 equal to the node's low id) gets +0x48 bit 0x40000000 (none: the PS3 writes address 0x48; skipped here).
// Checked against the asm.
void screen_go_part2(u32 /*game*/, u32 node) {
    sw(node + 0xd4) = 4u;
    engine::c13_part_set_layer_mode2(ptr<u8>(node), 4);
    sw(node + 0xc0) = u32(sw(node + 0xc0)) | 0x100000u;
    sw(node + 0xc8) = u32(sw(node + 0xc8)) & ~0x100000u;
    sf(node + 0x50) = 0.0f;
    sf(node + 0x5c) = 1.0f;
    sf(node + 0x58) = 0.0f;
    sf(node + 0x54) = 0.0f;
    touch_world(node);
    engine::c13_part_mask(ptr<engine::C13Part>(node), 0x40000000u);
    engine::ObjClass* c1 = engine::obj_class_by_index(1);
    const u32 lvl = addr_of(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(u32(sw(node + 0x18)))));
    const u32 head = lvl + 0x80;
    const u16 key = u16(u32(sw(node)));
    for (u32 n = sw(head); n != head; n = sw(n)) {
        const u32 e = sw(n + 8);
        if (sh(e + 6) == key) {
            sw(e + 0x48) = u32(sw(e + 0x48)) | 0x40000000u;
            return;
        }
    }
}

// @gow2 00037a38  the screen object's matrix hook (sprite +0x5c). Mode 0 (drawn, m the sprite's matrix): the field of
// view (once per sprite: the first of it and its parents that is visible with +0x34 > 0, in degrees; else 1 degree)
// goes to the drawn view's camera (+0x360's first, +0xf8, +0x100 bit 0), the view's +0x388 / +0x38c / +0x3a0 get
// the depth (the player's +0xc50 +0x34 / 20 over tan(fov / 2)) x -0.1 / x -100 / 1, the instance's matrix becomes m
// scaled (10, -10, 10), at m's x, y / 2 and -depth / 2, and the instance is activated (when not active, +4 bit 4).
// Mode 1: the instance deactivated (when active). Mode 2: the instance released. Checked against the asm.
void screen_go_draw2(u32 sprite, u32 mode, engine::Mat4* m) {
    const u32 inst = sw(sprite + 0x60);
    if (!inst) return;
    engine::ObjClass* ic = engine::obj_class_by_index(sh(inst + 2));
    if (mode == 1) {
        if (sh(inst + 4) & 4) ic->vt->deactivate(ic, ptr<engine::ObjHdr>(inst));
        return;
    }
    if (mode == 2) {
        engine::instance_def_release2(ptr<engine::Instance>(inst));
        return;
    }
    if (mode != 0) return;
    if (engine::uw_hud_anchored2()) render::uw_uncropped_inst_mark(inst);
    const u32 view = g_007f2e4c;
    const u32 vhead = view + 0x360;
    const u32 cam = u32(sw(vhead)) != vhead ? u32(sw(u32(sw(vhead)) + 8)) : 0u;
    const u32 last = addr_of(g_005753f8) + 0xdd4;   // the sprite whose field of view g_00543444 holds
    if (u32(sw(last)) != sprite) {
        sw(last) = sprite;
        g_00543444 = 0.0174532942f;   // TOC 0x539b20
        for (u32 s = sprite; s; s = sw(s + 4)) {
            if (engine::vcall<u32>(ptr<void>(s), 2) && f32(sf(s + 0x34)) > 0.0f) {
                g_00543444 = f32(sf(s + 0x34)) / 180.0f * 3.14159274f;
                break;
            }
        }
    }
    const f32 fov = g_00543444;
    const f32 half = fov * 0.5f;
    if (cam) {   // (port guard: the PS3 writes address 0x100 / 0xf8)
        sw(cam + 0x100) = u32(sw(cam + 0x100)) | 1u;
        sf(cam + 0xf8) = fov;
    }
    f32 d = f32(sh(u32(sw(u32(sw(sprite + 0x20)) + 0xc50)) + 0x34)) * 0.05f;
    const f32 c = math::sin_cos(half, 1);
    const f32 t = math::sin_cos(half, 0) / c;
    d = d / t;
    sw(view + 0x3a0) = 1u;
    sf(view + 0x388) = d * -0.1f;
    sf(view + 0x38c) = d * -100.0f;
    static const f32 kScale[3] = {10.0f, -10.0f, 10.0f};
    for (u32 r = 0; r < 3; ++r)
        for (u32 k = 0; k < 4; ++k) sf(inst + 0x20 + r * 0x10 + k * 4) = f32(m->m[r * 4 + k]) * kScale[r];
    sf(inst + 0x50) = f32(m->m[12]) * 0.5f;
    sf(inst + 0x54) = f32(m->m[13]) * 0.5f;
    sf(inst + 0x58) = d * -0.5f;
    sf(inst + 0x5c) = 1.0f;
    touch_world(inst);
    if (!(sh(inst + 4) & 4)) ic->vt->activate(ic, ptr<engine::ObjHdr>(inst));
}

// @gow2 00037e18  RemSO: the screen object of the sprite (0: the setting sprite) released (the hook's mode 2).
// Checked against the asm.
void screen_go_remove2(u32 /*game*/, u32 sprite) {
    if (!sprite) sprite = flash_setting_sprite2();
    if (sprite) screen_go_draw2(sprite, 2, nullptr);
}

// @gow2 00038bf8  AddSO / ScreenGO: the setting sprite's screen object (any old one released) made from "go<name>":
// found by name in the "CXT_ScreenGO" instance's level (entered around the build), else in the two levels' (+0x14)
// own (entered, then the world left). Its class 15 and 17 children become screen parts, its position is zeroed, its
// time group 2, and the sprite's hook set. Checked against the asm.
void screen_go_add2(u32 game, const char* name) {
    const u32 sprite = flash_setting_sprite2();
    if (!sprite) return;
    if (sw(sprite + 0x60)) screen_go_remove2(game, sprite);
    char buf[0x40] = {'g', 'o', 0};
    std::strncat(buf, name, sizeof buf - 3);
    u32 lvl = 0;   // the level entered for the CXT_ScreenGO build (left again after it)
    engine::Instance* in = nullptr;
    if (void* dp = engine::find_named(buf)) {
        const u32 def = addr_of(dp);
        if (const u32 cxt = engine::frame_find(engine::current_frame(), "CXT_ScreenGO")) {
            const u32 a = sw(cxt + 0x18);
            if (a && a != 4) {
                lvl = a - 4;
                engine::ObjClass* lc = engine::obj_class_by_index(sh(lvl + 6));
                lc->vt->slot_40(lc, ptr<engine::ObjHdr>(a));
            }
        }
        in = engine::instance_from_def2(ptr<engine::ObjDef>(def));
    } else {
        u32 lv = 0, d = 0;
        for (u32 i = 0; i < 2 && !d; ++i) {
            lv = sw(u32(g_0057664c[i]) + 0x14);
            if (lv) d = engine::level_find(ptr<u8>(lv), buf);
        }
        if (!d) return;
        engine::ObjClass* lc = engine::obj_class_by_index(sh(lv + 6));
        lc->vt->slot_40(lc, ptr<engine::ObjHdr>(lv + 4));
        in = engine::instance_from_def2(ptr<engine::ObjDef>(d));
        engine::ObjClass* world = engine::obj_class_by_index(22);
        world->vt->slot_44(world);
    }
    engine::ObjClass* c1 = engine::obj_class_by_index(1);
    if (!in) {
        if (lvl) c1->vt->slot_44(c1);
        return;
    }
    const u32 inst = addr_of(in);
    for (u32 cls : {15u, 17u}) {
        for (u32 n = sw(inst + u32(g_007eec74[cls]) * 4 + 0xb0 + 8); n; n = sw(n)) screen_go_part2(game, n - 0x14);
    }
    if (lvl) c1->vt->slot_44(c1);
    sf(inst + 0x50) = 0.0f;
    sf(inst + 0x5c) = 1.0f;
    sf(inst + 0x58) = 0.0f;
    sf(inst + 0x54) = 0.0f;
    touch_world(inst);
    engine::instance_set_time_group2(in, 2);
    sw(sprite + 0x60) = inst;
    *ptr<bfn<void(u32, u32, engine::Mat4*)>>(sprite + 0x5c) = screen_go_draw2;
}

// @gow2 00038480  AnimSO / ScreenGO's clip: the setting sprite's screen object plays a clip on its animation (class 3
// child): by name, "!n" by index, "" stops it (time 0, rate 0); "$name" plays clip 0 of the "MAT_name" material's
// animation (+0x4c of the material in its class 15 child's list +0xd0, its +0x28 bit 2 cleared). Mode: 0x10 only
// deactivates it, 0x11 only activates it; else it is activated, the clip started (blend -1; again when the clip runs
// already but its loop mode differs or bit 8 is clear; flags 0x108: started twice), and its started tracks told
// (slot 7). Then 0x12: time y, rate 0; else the rate x (minus with bit 0), the time y (bit 8 keeps it; bit 0 and y
// <= 0: the clip's length) and the loop mode 4 (bit 4), 1 (bit 2) or 2. Checked against the asm.
void screen_go_animate2(u32 /*game*/, const char* name, s32 mode, f32 x, f32 y) {
    const u32 sprite = flash_setting_sprite2();
    if (!sprite) return;
    const u32 inst = sw(sprite + 0x60);
    if (!inst) return;
    u32 anim = 0;
    s32 want = -1;   // the clip index wanted (-1: by name)
    if (name[0] == '$') {
        char mat[0x20] = {'M', 'A', 'T', '_', 0};
        const char* p = name + 1;
        while (*p == ' ' || *p == '\t') ++p;
        if (*p) {
            std::strncpy(mat + 4, p, 0x1c);
            mat[0x1f] = 0;
        }
        engine::ObjClass* c1 = engine::obj_class_by_index(1);
        const u32 lvl = addr_of(c1->vt->slot_50(c1, ptr<engine::ObjHdr>(inst)));
        const u32 ls = sw(lvl + 0x88);
        engine::ObjClass* lc = engine::obj_class_by_index(sh(ls + 6));
        lc->vt->slot_40(lc, ptr<engine::ObjHdr>(ls + 4));
        void* mp = engine::find_named(mat);
        engine::ObjClass* world = engine::obj_class_by_index(22);
        world->vt->slot_44(world);
        if (!mp) return;
        const u32 m = addr_of(mp);
        const u32 n = sw(inst + u32(g_007eec74[15]) * 4 + 0xb0 + 8);
        if (!n) return;   // (port guard: the PS3 reads address 0xd0)
        const u32 list = sw(n - 0x14 + 0xd0);
        const s32 cnt = s32(u32(sw(list + 4)));
        if (cnt <= 0) return;
        const u32 arr = sw(list + 8);
        s32 k = 0;
        while (k < cnt && u32(sw(arr + u32(k) * 4)) != m) ++k;
        if (k == cnt) return;
        anim = sw(m + 0x4c);
        if (!anim) return;
        want = 0;
        *ptr<be<u16>>(anim + 0x28) = u16(sh(anim + 0x28) & ~2u);
    } else {
        const u32 n = sw(inst + u32(g_007eec74[3]) * 4 + 0xb0 + 8);
        if (!n || n == 0x14) return;
        anim = n - 0x14;
        if (name[0] == 0) {
            engine::anim_player_seek2(ptr<void>(anim), 0.0f);
            sf(anim + 0x2c) = 0.0f;
            return;
        }
        if (name[0] == '!') {
            char* end;
            want = s32(std::strtol(name + 1, &end, 10));
        }
    }
    auto* a = ptr<engine::Obj>(anim);
    const u32 set = sw(anim + 0x1c);
    const u32 h = engine::name_hash(name, 0);
    const u32 groups = sh(set + 0x12);
    u32 idx = 0;
    bool found = false;
    for (u32 j = 0; j < groups && !found; ++j) {
        const u32 grp = set + u32(sw(set + 0x18 + j * 4));
        const u32 cn = sw(grp + 0xc);
        for (u32 i = 0; i < cn; ++i, ++idx) {
            if (s32(s16(want)) == s32(idx) || u32(sw(grp + u32(sw(grp + 0x34 + i * 4)) + 0x20)) == h) {
                found = true;
                break;
            }
        }
    }
    if (!found) return;
    engine::ObjClass* ac = engine::obj_class_by_index(sh(anim + 2));
    if (mode == 0x10) {
        if (sh(anim + 4) & 4) ac->vt->deactivate(ac, ptr<engine::ObjHdr>(anim));
        return;
    }
    if (!(sh(anim + 4) & 4)) ac->vt->activate(ac, ptr<engine::ObjHdr>(anim));
    if (mode == 0x11) return;
    const u32 loop = (mode & 4) ? 4u : ((mode & 2) ? 1u : 2u);
    bool start = true;
    if (s32(idx) == anim_player_clip2(a)) {
        start = (engine::anim_player_flags(a) & 7) != loop || !(mode & 8);
    }
    if (start) {
        if (engine::anim_player_flags(a) & 0x108) engine::anim_play_clip2(-1.0f, a, idx, nullptr, 0, 1, 0);
        be<u32> tracks[0x80];
        const u32 cnt = engine::anim_play_clip2(-1.0f, a, idx, tracks, 0x80, 1, 0);   // TOC 0x539b50
        for (u32 i = 0; i < cnt; ++i) {
            if (const u32 t = tracks[i]) engine::vcall<void>(ptr<void>(t), 7);
        }
    }
    if (mode == 0x12) {
        engine::anim_player_seek2(ptr<void>(anim), y);
        sw(anim + 0x2c) = 0u;
        return;
    }
    const bool back = mode & 1;
    sf(anim + 0x2c) = back ? -x : x;
    if (!(mode & 8)) {
        f32 t = y;
        if (back && !(y > 0.0f)) t = engine::anim_player_length2(ptr<void>(anim));
        engine::anim_player_seek2(ptr<void>(anim), t);
    }
    engine::anim_player_clear_eval_flags(a, 7);
    engine::anim_player_set_eval_flags(a, 0x8000000u | loop);
}

// @gow2 000342d4  FOV's change: the sprite's +0x34 (a float)
void fov_changed2(void*, GameVar* v) {
    if (const u32 s = flash_setting_sprite2()) *ptr<be<f32>>(s + 0x34) = *reinterpret_cast<be<f32>*>(v->value.get());
}
// @gow2 00034314  OverUnder's change: the sprite's forced timeline flag (+0x1a, 16 bits)
void over_under_changed2(void*, GameVar* v) {
    if (const u32 s = flash_setting_sprite2()) *ptr<be<u16>>(s + 0x1a) = u16(u32(*v->value.get()));
}
// @gow2 00034354  DropShadowOffset's change: the sprite's drop shadow offset (+0x30, a float)
void drop_shadow_offset_changed2(void*, GameVar* v) {
    if (const u32 s = flash_setting_sprite2()) *ptr<be<f32>>(s + 0x30) = *reinterpret_cast<be<f32>*>(v->value.get());
}
// @gow2 00034394  DropShadowColor's change: the sprite's drop shadow colour (+0x2c, a r g b)
void drop_shadow_color_changed2(void*, GameVar* v) {
    if (const u32 s = flash_setting_sprite2()) *ptr<be<u32>>(s + 0x2c) = u32(*v->value.get());
}

const GameVarInit2 k_game_vars2[kVarCount2] = {
    {7, "HealthMeter_Value", 1, 0, nullptr},   // +0x014
    {7, "MagicMeter_Value", 1, 0, nullptr},   // +0x018
    {7, "HermesMeter_Value", 1, 0, nullptr},   // +0x01c
    {7, "EnemyMeter_Value1", 1, 0, nullptr},   // +0x020
    {7, "EnemyMeter_Value2", 1, 0, nullptr},   // +0x024
    {7, "EnemyMeter_Value3", 1, 0, nullptr},   // +0x028
    {7, "EnemyState_Value1", 1, 0, nullptr},   // +0x02c
    {7, "EnemyState_Value2", 1, 0, nullptr},   // +0x030
    {7, "EnemyState_Value3", 1, 0, nullptr},   // +0x034
    {7, "GodMeter_Value", 1, 100, nullptr},   // +0x038
    {7, "ComboBlastLevel_Value", 1, 0, nullptr},   // +0x03c
    {7, "ComboBlastFraction_Value", 1, 0, nullptr},   // +0x040
    {7, "Timer_Value", 1, 0, nullptr},   // +0x044
    {7, "Timer_Seconds", 1, 0, nullptr},   // +0x048
    {0, "Commend_Value", 1, 0, nullptr},   // +0x04c
    {0, "TestString_Value", 1, 0, nullptr},   // +0x050
    {7, "HitCounter_Value", 1, 0, nullptr},   // +0x054
    {7, "Combo_Amount", 1, 0, nullptr},   // +0x058
    {0, "Combo_Message", 1, 0, nullptr},   // +0x05c
    {7, "HealthMeter_Level", 1, 0, nullptr},   // +0x060
    {7, "MagicMeter_Level", 1, 0, nullptr},   // +0x064
    {7, "HermesMeter_Level", 1, 0, nullptr},   // +0x068
    {7, "MeterBarGrow", 1, 0, nullptr},   // +0x06c
    {7, "HealthShard_Count", 1, 0, nullptr},   // +0x070
    {7, "MagicShard_Count", 1, 0, nullptr},   // +0x074
    {7, "CyclopsEye_Count", 1, 0, nullptr},   // +0x078
    {7, "Earth_Status", 1, 0, nullptr},   // +0x07c
    {7, "Electric_Status", 1, 0, nullptr},   // +0x080
    {7, "Lightning_Status", 1, 0, nullptr},   // +0x084
    {7, "Medusa_Status", 1, 0, nullptr},   // +0x088
    {7, "Wind_Status", 1, 0, nullptr},   // +0x08c
    {7, "Bone_Status", 1, 0, nullptr},   // +0x090
    {7, "Hammer_Status", 1, 0, nullptr},   // +0x094
    {7, "Olympus_Status", 1, 0, nullptr},   // +0x098
    {7, "Hermes_Status", 1, 0, nullptr},   // +0x09c
    {7, "IcarusWings_Status", 1, 0, nullptr},   // +0x0a0
    {7, "GoldenFleece_Status", 1, 0, nullptr},   // +0x0a4
    {7, "GodMode_Status", 1, 0, nullptr},   // +0x0a8
    {0, "ZoneReport_Title", 1, 0, nullptr},   // +0x0ac
    {0, "MessageTemplate_Line1", 1, 0, nullptr},   // +0x0b0
    {0, "MessageTemplate_Line2", 1, 0, nullptr},   // +0x0b4
    {0, "MessageTemplate_Line3", 1, 0, nullptr},   // +0x0b8
    {0, "MessageTemplate_Line4", 1, 0, nullptr},   // +0x0bc
    {0, "MessageTemplate_Line5", 1, 0, nullptr},   // +0x0c0
    {7, "MessageTemplate_Style", 1, 0, nullptr},   // +0x0c4
    {7, "MTemplate_Opacity", 1, 100, nullptr},   // +0x0c8
    {0, "MenuTemplate_Line1", 1, 0, nullptr},   // +0x0cc
    {0, "MenuTemplate_Line2", 1, 0, nullptr},   // +0x0d0
    {0, "MenuTemplate_Line3", 1, 0, nullptr},   // +0x0d4
    {0, "MenuTemplate_Menu1", 1, 0, nullptr},   // +0x0d8
    {0, "MenuTemplate_Menu2", 1, 0, nullptr},   // +0x0dc
    {0, "MenuTemplate_Menu3", 1, 0, nullptr},   // +0x0e0
    {0, "MenuTemplate_Menu4", 1, 0, nullptr},   // +0x0e4
    {0, "MenuTemplate_Menu5", 1, 0, nullptr},   // +0x0e8
    {0, "MemoryCard_Name", 1, 0, nullptr},   // +0x0ec
    {0, "MemoryCard_Date", 1, 0, nullptr},   // +0x0f0
    {0, "MemoryCard_PlayTime", 1, 0, nullptr},   // +0x0f4
    {0, "MemoryCard_Difficulty", 1, 0, nullptr},   // +0x0f8
    {0, "ListName1", 1, 0, nullptr},   // +0x0fc
    {0, "ListName2", 1, 0, nullptr},   // +0x100
    {0, "ListName3", 1, 0, nullptr},   // +0x104
    {0, "ListName4", 1, 0, nullptr},   // +0x108
    {0, "ListName5", 1, 0, nullptr},   // +0x10c
    {0, "ListName6", 1, 0, nullptr},   // +0x110
    {0, "ListName7", 1, 0, nullptr},   // +0x114
    {0, "ListName8", 1, 0, nullptr},   // +0x118
    {0, "ListButtons1", 1, 0, nullptr},   // +0x11c
    {0, "ListButtons2", 1, 0, nullptr},   // +0x120
    {0, "ListButtons3", 1, 0, nullptr},   // +0x124
    {0, "ListButtons4", 1, 0, nullptr},   // +0x128
    {0, "ListButtons5", 1, 0, nullptr},   // +0x12c
    {0, "ListButtons6", 1, 0, nullptr},   // +0x130
    {0, "ListButtons7", 1, 0, nullptr},   // +0x134
    {0, "ListButtons8", 1, 0, nullptr},   // +0x138
    {0, "ListDesc1", 1, 0, nullptr},   // +0x13c
    {0, "ListDesc2", 1, 0, nullptr},   // +0x140
    {0, "ListDesc3", 1, 0, nullptr},   // +0x144
    {0, "ListHelp", 1, 0, nullptr},   // +0x148
    {0, "ListMoreUp", 1, 0, nullptr},   // +0x14c
    {0, "ListMoreDown", 1, 0, nullptr},   // +0x150
    {0, "PlayerGrade", 1, 0, nullptr},   // +0x154
    {7, "ChallengeUnlocked", 1, 1, nullptr},   // +0x158
    {7, "ChallengeReward", 1, 0, nullptr},   // +0x15c
    {0, "ChallengeTime", 1, 0, nullptr},   // +0x160
    {0, "ChallengeTimeGrade", 1, 0, nullptr},   // +0x164
    {7, "ChallengeOrbs", 1, 0, nullptr},   // +0x168
    {0, "ChallengeOrbsGrade", 1, 0, nullptr},   // +0x16c
    {7, "ChallengeDamage", 1, 0, nullptr},   // +0x170
    {0, "ChallengeDamageGrade", 1, 0, nullptr},   // +0x174
    {7, "ChallengeKill", 1, 0, nullptr},   // +0x178
    {0, "ChallengeKillGrade", 1, 0, nullptr},   // +0x17c
    {7, "ChallengeMeter", 1, 0, nullptr},   // +0x180
    {0, "ChallengeMeterGrade", 1, 0, nullptr},   // +0x184
    {7, "ChallengeBonus", 1, 0, nullptr},   // +0x188
    {0, "ChallengeBonusGrade", 1, 0, nullptr},   // +0x18c
    {7, "ChallengeStage", 1, 0, nullptr},   // +0x190
    {0, "ChallengeStageGrade", 1, 0, nullptr},   // +0x194
    {7, "ChallengeStage1", 1, 0, nullptr},   // +0x198
    {0, "ChallengeStage1Grade", 1, 0, nullptr},   // +0x19c
    {7, "ChallengeStage2", 1, 0, nullptr},   // +0x1a0
    {0, "ChallengeStage2Grade", 1, 0, nullptr},   // +0x1a4
    {7, "ChallengeStage3", 1, 0, nullptr},   // +0x1a8
    {0, "ChallengeStage3Grade", 1, 0, nullptr},   // +0x1ac
    {7, "ChallengeStage4", 1, 0, nullptr},   // +0x1b0
    {0, "ChallengeStage4Grade", 1, 0, nullptr},   // +0x1b4
    {7, "ChallengeStage5", 1, 0, nullptr},   // +0x1b8
    {0, "ChallengeStage5Grade", 1, 0, nullptr},   // +0x1bc
    {7, "ChallengeStage6", 1, 0, nullptr},   // +0x1c0
    {0, "ChallengeStage6Grade", 1, 0, nullptr},   // +0x1c4
    {7, "ChallengeStage7", 1, 0, nullptr},   // +0x1c8
    {0, "ChallengeStage7Grade", 1, 0, nullptr},   // +0x1cc
    {7, "ChallengeOverall", 1, 0, nullptr},   // +0x1d0
    {0, "ChallengeOverallGrade", 1, 0, nullptr},   // +0x1d4
    {7, "ShellStartState", 1, 0, nullptr},   // +0x1d8
    {7, "BootUp_WideScreen", 1, 0, nullptr},   // +0x1dc
    {7, "BootUp_ProgressiveScan", 1, 0, nullptr},   // +0x1e0
    {7, "Costume1", 1, 0, nullptr},   // +0x1e4
    {7, "Costume2", 1, 0, nullptr},   // +0x1e8
    {7, "Costume3", 1, 0, nullptr},   // +0x1ec
    {7, "Costume4", 1, 0, nullptr},   // +0x1f0
    {7, "Costume5", 1, 0, nullptr},   // +0x1f4
    {7, "Costume6", 1, 0, nullptr},   // +0x1f8
    {7, "Costume7", 1, 0, nullptr},   // +0x1fc
    {7, "DifficultyBeaten", 1, -1, nullptr},   // +0x200
    {0, "GameVersion", 1, 0, nullptr},   // +0x204
    {7, "SpecialLevel", 1, 0, nullptr},   // +0x208
    {7, "UrnsAvailable", 1, 0, nullptr},   // +0x20c
    {7, "Cheat", 1, 0, nullptr},   // +0x210
    {7, "Demo", 1, 0, nullptr},   // +0x214
    {7, "Language", 0, 0, nullptr},   // +0x218
    {7, "EnableButtons", 0, 1, nullptr},   // +0x21c
    {7, "Difficulty_Level", 0, 0, nullptr},   // +0x220
    {7, "Costume_Choice", 0, 0, nullptr},   // +0x224
    {7, "LoadSavedMagic", 0, 0, nullptr},   // +0x228
    {7, "PowerUp_FirstTime", 0, 1, nullptr},   // +0x22c
    {7, "Zone_Choice", 0, 0, reinterpret_cast<void (*)()>(game_zone_choice_changed2)},   // +0x230
    {7, "PowerOrb_Count", 0, 0, nullptr},   // +0x234
    {7, "BladesOrb_Count", 0, 0, nullptr},   // +0x238
    {7, "EarthOrb_Count", 0, 0, nullptr},   // +0x23c
    {7, "ElectricOrb_Count", 0, 0, nullptr},   // +0x240
    {7, "LightningOrb_Count", 0, 0, nullptr},   // +0x244
    {7, "MedusaOrb_Count", 0, 0, nullptr},   // +0x248
    {7, "WindOrb_Count", 0, 0, nullptr},   // +0x24c
    {7, "BoneOrb_Count", 0, 0, nullptr},   // +0x250
    {7, "HammerOrb_Count", 0, 0, nullptr},   // +0x254
    {7, "OlympusOrb_Count", 0, 0, nullptr},   // +0x258
    {7, "Blades_Level", 0, 0, nullptr},   // +0x25c
    {7, "Earth_Level", 0, 0, nullptr},   // +0x260
    {7, "Electric_Level", 0, 0, nullptr},   // +0x264
    {7, "Lightning_Level", 0, 0, nullptr},   // +0x268
    {7, "Medusa_Level", 0, 0, nullptr},   // +0x26c
    {7, "Wind_Level", 0, 0, nullptr},   // +0x270
    {7, "Bone_Level", 0, 0, nullptr},   // +0x274
    {7, "Hammer_Level", 0, 0, nullptr},   // +0x278
    {7, "Olympus_Level", 0, 0, nullptr},   // +0x27c
    {7, "UrnStatus1", 0, 0, nullptr},   // +0x280
    {7, "UrnStatus2", 0, 0, nullptr},   // +0x284
    {7, "UrnStatus3", 0, 0, nullptr},   // +0x288
    {7, "UrnStatus4", 0, 0, nullptr},   // +0x28c
    {7, "UrnStatus5", 0, 0, nullptr},   // +0x290
    {7, "UrnStatus6", 0, 0, nullptr},   // +0x294
    {7, "SubWeapon_Choice", 0, 0, nullptr},   // +0x298
    {7, "ChallengeSelected", 0, 1, nullptr},   // +0x29c
    {7, "FreeCombat_InfiniteHealth", 0, 0, nullptr},   // +0x2a0
    {7, "FreeCombat_InfiniteMagic", 0, 0, nullptr},   // +0x2a4
    {7, "FreeCombat_InfiniteGodMode", 0, 0, nullptr},   // +0x2a8
    {7, "FreeCombat_Difficulty", 0, 0, nullptr},   // +0x2ac
    {7, "FreeCombat_Arena", 0, 0, nullptr},   // +0x2b0
    {7, "FreeCombat_TotalCreatures", 1, 0, nullptr},   // +0x2b4
    {7, "FreeCombat_Creature1Count", 0, 0, nullptr},   // +0x2b8
    {7, "FreeCombat_Creature1Max", 1, 0, nullptr},   // +0x2bc
    {7, "FreeCombat_Creature1State", 0, 3, nullptr},   // +0x2c0
    {7, "FreeCombat_Creature1Type", 0, 0, nullptr},   // +0x2c4
    {7, "FreeCombat_Creature2Count", 0, 0, nullptr},   // +0x2c8
    {7, "FreeCombat_Creature2Max", 1, 0, nullptr},   // +0x2cc
    {7, "FreeCombat_Creature2State", 0, 3, nullptr},   // +0x2d0
    {7, "FreeCombat_Creature2Type", 0, 0, nullptr},   // +0x2d4
    {7, "FreeCombat_Creature3Count", 0, 0, nullptr},   // +0x2d8
    {7, "FreeCombat_Creature3Max", 1, 0, nullptr},   // +0x2dc
    {7, "FreeCombat_Creature3State", 0, 3, nullptr},   // +0x2e0
    {7, "FreeCombat_Creature3Type", 0, 0, nullptr},   // +0x2e4
    {7, "MemoryCard_CardSlot", 0, 1, nullptr},   // +0x2e8
    {7, "MemoryCard1_Save", 0, 1, nullptr},   // +0x2ec
    {7, "MemoryCard2_Save", 0, 1, nullptr},   // +0x2f0
    {7, "MemoryCard1_SaveSlot", 0, 0, nullptr},   // +0x2f4
    {7, "MemoryCard2_SaveSlot", 0, 0, nullptr},   // +0x2f8
    {7, "MessageTemplate_Event", 0, -1, nullptr},   // +0x2fc
    {7, "MenuTemplate_Event", 0, -1, nullptr},   // +0x300
    {7, "InterfaceStyle_Event", 0, -1, nullptr},   // +0x304
    {7, "MeterBar_Event", 0, -1, nullptr},   // +0x308
    {7, "HealthMeter_Event", 0, -1, nullptr},   // +0x30c
    {7, "MagicMeter_Event", 0, -1, nullptr},   // +0x310
    {7, "HermesMeter_Event", 0, -1, nullptr},   // +0x314
    {7, "PowerOrb_Event", 0, -1, nullptr},   // +0x318
    {7, "HitCounter_Event", 0, -1, nullptr},   // +0x31c
    {7, "PickUp_Event", 0, -1, nullptr},   // +0x320
    {7, "PickUpInfo_Event", 0, -1, nullptr},   // +0x324
    {7, "SubWeaponEnable_Event", 0, -1, nullptr},   // +0x328
    {7, "EnemyMeter_Event1", 0, -1, nullptr},   // +0x32c
    {7, "EnemyMeter_Event2", 0, -1, nullptr},   // +0x330
    {7, "EnemyMeter_Event3", 0, -1, nullptr},   // +0x334
    {7, "EnemyState_Event1", 0, -1, nullptr},   // +0x338
    {7, "EnemyState_Event2", 0, -1, nullptr},   // +0x33c
    {7, "EnemyState_Event3", 0, -1, nullptr},   // +0x340
    {7, "Control_Event", 0, -1, nullptr},   // +0x344
    {7, "GodMeter_Event", 0, -1, nullptr},   // +0x348
    {7, "GodMeterEffect_Event", 0, -1, nullptr},   // +0x34c
    {7, "GodState_Event", 0, -1, nullptr},   // +0x350
    {7, "ComboBlast_Event", 0, -1, nullptr},   // +0x354
    {7, "Timer_Event", 0, -1, nullptr},   // +0x358
    {7, "Commend_Event", 0, -1, nullptr},   // +0x35c
    {7, "TestString_Event", 0, -1, nullptr},   // +0x360
    {7, "PauseMenu_Event", 0, -1, nullptr},   // +0x364
    {7, "PSMMenu_Event", 0, -1, nullptr},   // +0x368
    {7, "DeadMenu_Event", 0, -1, nullptr},   // +0x36c
    {7, "FailedMenu_Event", 0, -1, nullptr},   // +0x370
    {7, "ChallengeMenu_Event", 0, -1, nullptr},   // +0x374
    {7, "FreeCombatMenu_Event", 0, -1, nullptr},   // +0x378
    {7, "ZoneReport_Event", 0, -1, nullptr},   // +0x37c
    {7, "SaveGame_Event", 0, -1, nullptr},   // +0x380
    {7, "DiscRemoved_Event", 0, -1, nullptr},   // +0x384
    {7, "PadRemoved_Event", 0, -1, nullptr},   // +0x388
    {7, "MemoryCard_Event", 0, -1, nullptr},   // +0x38c
    {7, "Menu_Choice", 0, 0, nullptr},   // +0x390
    {7, "Done", 0, 0, nullptr},   // +0x394
    {7, "PauseDone", 0, 0, nullptr},   // +0x398
    {7, "PSMDone", 0, 0, nullptr},   // +0x39c
    {7, "ShellPhase", 0, 0, nullptr},   // +0x3a0
    {7, "MusicVolume", 0, 10, reinterpret_cast<void (*)()>(game_volume_changed2)},   // +0x3a4
    {7, "SoundVolume", 0, 10, reinterpret_cast<void (*)()>(game_volume_changed2)},   // +0x3a8
    {7, "Vibration", 0, 1, reinterpret_cast<void (*)()>(vibration_changed2)},   // +0x3ac
    {7, "InvertPegasus", 0, 1, nullptr},   // +0x3b0
    {7, "WideScreen", 0, 0, reinterpret_cast<void (*)()>(game_widescreen_changed2)},   // +0x3b4
    {7, "ProgressiveScan", 0, 0, reinterpret_cast<void (*)()>(game_progressive_scan_changed2)},   // +0x3b8
    {7, "SoundMode", 0, 0, reinterpret_cast<void (*)()>(game_sound_mode_changed2)},   // +0x3bc
    {7, "ShowMsgTips", 0, 3, nullptr},   // +0x3c0
    {0, "Sound1", 0, 0, reinterpret_cast<void (*)()>(sound_var_changed2)},   // +0x3c4
    {0, "Sound2", 0, 0, reinterpret_cast<void (*)()>(sound_var_changed2)},   // +0x3c8
    {0, "Sound3", 0, 0, reinterpret_cast<void (*)()>(sound_var_changed2)},   // +0x3cc
    {0, "Sound4", 0, 0, reinterpret_cast<void (*)()>(sound_var_changed2)},   // +0x3d0
    {7, "DropShadowColor", 0, 0, reinterpret_cast<void (*)()>(drop_shadow_color_changed2)},   // +0x3d4
    {1, "DropShadowOffset", 0, 0, reinterpret_cast<void (*)()>(drop_shadow_offset_changed2)},   // +0x3d8
    {7, "OverUnder", 0, 0, reinterpret_cast<void (*)()>(over_under_changed2)},   // +0x3dc
    {1, "FOV", 0, 0, reinterpret_cast<void (*)()>(fov_changed2)},   // +0x3e0
    {42, "Stat_PlayerDeaths", 1, 0, nullptr},   // +0x3e4
    {42, "Stat_PlayerSaves", 1, 1, nullptr},   // +0x3e8
    {42, "Stat_PowerOrbs", 1, 4, nullptr},   // +0x3ec
    {42, "Stat_HealthOrbs", 1, 5, nullptr},   // +0x3f0
    {42, "Stat_MagicOrbs", 1, 6, nullptr},   // +0x3f4
    {42, "Stat_GodModeOrbs", 1, 7, nullptr},   // +0x3f8
    {42, "Stat_TotalChests", 1, 8, nullptr},   // +0x3fc
    {42, "Stat_BreakablesBroken", 1, 10, nullptr},   // +0x400
    {42, "Stat_MaxHitCounter", 1, 11, nullptr},   // +0x404
    {42, "Stat_EnemySpawns", 1, 15, nullptr},   // +0x408
    {42, "Stat_EnemyKills", 1, 16, nullptr},   // +0x40c
    {42, "Stat_CSKills", 1, 17, nullptr},   // +0x410
    {42, "Stat_MiniGameWins", 1, 18, nullptr},   // +0x414
    {42, "Stat_DeathDecaps", 1, 19, nullptr},   // +0x418
    {42, "Stat_StoneShatters", 1, 20, nullptr},   // +0x41c
    {42, "Stat_AirShatters", 1, 21, nullptr},   // +0x420
};

// @gow2 0002f7ac @gow2 0026c400  GOW1 msg_index_compare (closed pair 0x2ca9c)
int msg_index_compare2(const void* a, const void* b) {
    return int(u16(*static_cast<const be<u16>*>(a))) - int(u16(*static_cast<const be<u16>*>(b)));
}

// @gow2 002a6734  GOW1 sound_volume 0x1b29ac: a volume of the sound settings (0 music, 1 effects; 0..0x400)
s32 sound_volume2(s32 which) { return s32(*reinterpret_cast<const be<u32>*>(g_00821cd4 + 0x90 + 4 * which)); }

// a 0..0x400 volume as the options' 0..10
s32 volume_tenths(s32 v) { return (v * 10 + 10) / 1024; }

}  // namespace

// @gow2 0002f3d8  GOW1 game_var_hash 0x2c638: h = h * 31 + c over the name's bytes, mod 0x119
s32 game_var_hash2(void*, const char* name) {
    u32 h = 0;
    for (const u8* p = reinterpret_cast<const u8*>(name); *p; ++p) h = h * 31 + *p;
    return s32(h % kVarSlots2);
}

// @gow2 0002f424  GOW1 game_var_free_slot 0x2c684: the first free slot from the name's hash on; -1: full
u32 game_var_free_slot2(void* g, const char* name) {
    u32 i = u32(game_var_hash2(g, name));
    const u32 end = i != 0 ? i - 1 : kVarSlots2 - 1;
    do {
        if (!slot(static_cast<u8*>(g), i)->name) return i;
        i = i + 1 == kVarSlots2 ? 0 : i + 1;
    } while (end != i);
    return 0xffffffffu;
}

// @gow2 0002f4e4  GOW1 game_var_add 0x2c744: `name` bound to the word at `value` (a full table writes the slot
// before the first one, as on the PS3)
void game_var_add2(void* g, u32 type, const char* name, u32 saved, be<u32>* value, void (*on_change)()) {
    const u32 i = game_var_free_slot2(g, name);
    auto* v = ptr<GameVar>(addr_of(g) + kVarSlotsAt + i * u32(sizeof(GameVar)));
    v->on_change = reinterpret_cast<void*>(on_change);
    v->name = name;
    v->type = type;
    v->saved = saved;
    v->value = value;
    v->_14 = 0;
}

// @gow2 00018c30  an "EV_" variable: 1 and its type (0 float, 1 int, 2 bool, 3 text) and value word, or 0
s32 ev_var_get2(const char* name, u32* type, be<u32>* val) {
    for (u8* e = g_005710f4; e[8]; e += 0x1c) {
        if (std::strcmp(reinterpret_cast<const char*>(e + 8), name) == 0) {
            *type = e[0x18];
            *val = word(e, 0);
            return 1;
        }
    }
    return 0;
}

// @gow2 00018b60  an "EV_" variable's value word set; 0: no such variable
s32 ev_var_set2(const char* name, u32, u32 val) {
    for (u8* e = g_005710f4; e[8]; e += 0x1c) {
        if (std::strcmp(reinterpret_cast<const char*>(e + 8), name) == 0) {
            word(e, 0) = val;
            return 1;
        }
    }
    return 0;
}

// @gow2 00018d18 @gow2 00018c2c  (two branches to the above)

// @gow2 00031e84  GOW1 game_var_find 0x2e1d4: the slot of a registered variable from the name's hash on (-1: none)
s32 game_var_find2(void* g, const char* name) {
    u32 i = u32(game_var_hash2(g, name));
    const u32 end = i != 0 ? i - 1 : kVarSlots2 - 1;
    for (;;) {
        const GameVar* v = slot(static_cast<u8*>(g), i);
        if (!v->name) return -1;
        if (std::strcmp(v->name.get(), name) == 0) return s32(i);
        i = i + 1 == kVarSlots2 ? 0 : i + 1;
        if (end == i) return -1;
    }
}

// @gow2 00031f5c  GOW1 game_var_of 0x2e234
GameVar* game_var_of2(void* g, const char* name) {
    const s32 i = game_var_find2(g, name);
    return i < 0 ? nullptr : slot(static_cast<u8*>(g), u32(i));
}

// @gow2 00030274  GOW1 game_msg_lookup 0x2d054 over GOW2's two message banks: how many messages id `id` has
// (0: none); *first gets the address of its first message's pointer, and then *kind 1 when the third character
// before that message's text is 'H', 2 when 'T', else 0
s32 game_msg_lookup2(s32 id, be<u32>* first, be<u32>* kind) {
    for (u32 b = 0; b < 2; ++b) {
        u8* bank = g_00575450 + b * 0x14;
        const u32 count = word(bank, 0xc);
        if (!count) continue;
        be<u32> key_word = 0;
        *reinterpret_cast<be<s16>*>(&key_word) = s16(id);
        auto* e = static_cast<const u8*>(
            std::bsearch(&key_word, ptr<void>(u32(word(bank, 4))), count, 4, msg_index_compare2));
        if (!e) continue;
        const u16 msg = *reinterpret_cast<const be<u16>*>(e + 2);
        if (first) {
            const u32 at = u32(msg) * 4 + u32(word(bank, 8));
            *first = at;
            if (kind) {
                const char c = *ptr<const char>(u32(*ptr<be<u32>>(at)) - 3);
                *kind = c == 'H' ? 1u : c == 'T' ? 2u : 0u;
            }
        }
        return s32(u16(*reinterpret_cast<const be<u16>*>(e + 6))) - s32(msg);
    }
    return 0;
}

// @gow2 000303d8  a number read from message n + 1499: its third text as a decimal (only when the message has
// exactly three texts; else 3; 0 for n <= 0)
s32 game_msg_number2(void*, s32 n) {
    if (n <= 0) return 0;
    be<u32> first = 0;
    if (game_msg_lookup2(n + 0x5db, &first, nullptr) != 3) return 3;
    char* end;
    return s32(std::strtoul(ptr<const char>(u32(*ptr<be<u32>>(u32(first) + 8))), &end, 10));
}

// @gow2 00030458  an alternative level's message: message n + 1499 (n >= 1), or for n < 0 a random one in 0..the
// game's +0x2b4 count (rng; at least 5 away from each one picked since 0x3062c cleared the list at the prompt block's
// +0x80, the picks kept from +0x84). With `num` its number (*num 3, or the message's third text as a decimal when it
// has exactly three texts). Its second text (+4). Checked against the asm.
u32 game_alt_level_text2(u8* g, s32 n, be<u32>* num) {
    s32 id = n - 1;
    if (n < 0) {
        be<s32>& cnt = *reinterpret_cast<be<s32>*>(g_005753f8 + 0x80);
        auto pick = [](s32 k) -> be<s32>& { return *reinterpret_cast<be<s32>*>(g_005753f8 + 0x84 + u32(k) * 4); };
        for (;;) {
            const s32 total = s32(*reinterpret_cast<be<s32>*>(g + 0x2b4));
            const s32 r = s32(engine::rng_next(&engine::g_rng) * f32(total));
            const s32 c = cnt;
            if (c < 0) continue;   // (as the asm: a negative count never takes a pick)
            bool near = false;
            for (s32 k = 0; k < c && !near; ++k) near = u32(r - s32(pick(k)) + 4) <= 8u;
            if (near) continue;
            cnt = c + 1;
            pick(c) = r;
            id = r;
            break;
        }
    }
    if (num) *num = 3u;
    be<u32> first = 0;
    if (game_msg_lookup2(id + 0x5dc, &first, nullptr) == 3) {
        char* end;
        const u32 v = u32(std::strtoul(ptr<const char>(u32(*ptr<be<u32>>(u32(first) + 8))), &end, 10));
        if (num) *num = v;
    }
    return u32(*ptr<be<u32>>(u32(first) + 4));
}

// @gow2 0003062c  the three alternative levels' texts (the prompt block's +0xc / +0x10 / +0x14, numbers at +0 / +4 /
// +8) from the game's (+0x2b8 on, +0x2c4 the message), (+0x2c8, +0x2d4), (+0x2d8, +0x2e4); the random picks list
// (+0x80) and the texts cleared first. Checked against the asm.
void game_alt_levels_pick2(u8* g) {
    auto bw = [](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(g_005753f8 + off); };
    bw(0x80) = 0u;
    bw(0x14) = 0u;
    bw(0x10) = 0u;
    bw(0xc) = 0u;
    for (u32 k = 0; k < 3; ++k) {
        if (*reinterpret_cast<be<u32>*>(g + 0x2b8 + k * 0x10) == 0u) continue;
        const s32 n = s32(*reinterpret_cast<be<s32>*>(g + 0x2c4 + k * 0x10));
        if (n == 0) continue;
        bw(0xc + k * 4) = game_alt_level_text2(g, n, &bw(k * 4));
    }
}

// @gow2 00032fe4  (GOW1 game_src_get 0x2f5b0) the "PS2_" source's read: a name starting with a digit is a message
// ("<id>" its first text, "<id>a".."<id>z" / "<id>A".. the next ones); "EV_<name>" an EV_ variable (an int 0 when
// there is none) in the block's +0xda8; a registered variable (a statistic (42) as an int from the statistics; a
// string's word is its text's address); "WadName": the current level's name from the world class (entry 22, vtable
// slot 0x48); "Stat_PlayTime": the time played as h:mm:ss; 1: none of these
s32 game_src_get2(void* g, const char* name, u32* type, const void** val) {
    if (u8(name[0] - '0') <= 9) {
        char* end;
        const s32 id = s32(std::strtoul(name, &end, 10));
        const char c = *end;
        s32 idx = 0;
        if (u8(c - 'a') <= 25) idx = c - 'a';
        else if (u8(c - 'A') <= 25) idx = c - 'A';
        if (const char* t = pc_option_text2(id, idx)) {   // PC: the Options rows relabelled for PC settings
            *type = 0;
            *val = t;
            return 0;
        }
        be<u32> first = 0;
        const s32 n = game_msg_lookup2(id, &first, nullptr);
        if (idx < 0 || n <= idx) return 1;
        *type = 0;
        *val = ptr<const void>(u32(*ptr<be<u32>>(u32(first) + u32(idx) * 4)));
        return 0;
    }
    if (engine::pc_option_get(name, type, val)) return 0;   // PC: the PC settings rows (engine/pc_options.cpp)
    if (std::strncmp(name, "EV_", 3) == 0) {
        auto* w = reinterpret_cast<be<u32>*>(g_005753f8 + 0xda8);
        u32 kind = 0;
        if (!ev_var_get2(name + 3, &kind, w)) {
            *w = 0u;
            *type = 7;
        } else if (kind == 1) {
            *type = 7;
        } else if (kind == 0) {
            *type = 1;
        } else if (kind == 2) {
            *type = 5;
        } else if (kind == 3) {
            *type = 0;   // (the word holding the text's address handed out as the text)
        }
        *val = w;
        return 0;
    }
    if (GameVar* v = game_var_of2(g, name)) {
        const u32 t = v->type;
        if (t == 0x2a) {
            *type = 7;
            *val = g_0058b934 + u32(*v->value.get()) * 4;
            return 0;
        }
        *type = t;
        if (t == 0) *val = ptr<const void>(u32(*v->value.get()));
        else *val = v->value.get();
        return 0;
    }
    if (std::strcmp(name, "WadName") == 0) {
        *type = 0;
        *val = "";
        if (const u32 lvl = vcall<u32>(engine::obj_class_by_index(22), 18))
            *val = ptr<const char>(u32(*ptr<be<u32>>(lvl + 0x34)) + 0x38);
        return 0;
    }
    if (std::strcmp(name, "Stat_PlayTime") != 0) return 1;
    *type = 0;
    char* buf = reinterpret_cast<char*>(g_005753f8 + 0xdb0);
    *val = buf;
    const s32 t = s32(u32(g_00576768));
    std::sprintf(buf, "%d:%02d:%02d", t / 3600, (t % 3600) / 60, t % 60);
    return 0;
}

// @gow2 000333d0  (GOW1 game_src_set 0x2ebfc) the "PS2_" source's write: "EV_<name>" an EV_ variable (its value
// converted to its type: 0 float, 1 int, 2 bool, 3 a text copy); else a registered variable that is not saved
// takes the value (a float, an int, or a copy of its text, the old text freed), then its change handler runs;
// 1: no such variable (or a saved one)
s32 game_src_set2(void* g, const char* name, u32 type, const void* v) {
    if (engine::pc_option_set(name, type, v)) return 0;   // PC: the PC settings rows (engine/pc_options.cpp)
    if (std::strncmp(name, "EV_", 3) == 0) {
        u32 kind = 0;
        be<u32> w = 0;
        if (!ev_var_get2(name + 3, &kind, &w)) return 0;
        if (kind == 1) w = u32(engine::value_int(type, v));
        else if (kind == 0) *reinterpret_cast<be<f32>*>(&w) = engine::value_float2(type, v);
        else if (kind == 2) w = u32(engine::value_bool2(type, v));
        else if (kind == 3) w = addr_of(engine::value_text(type, v));
        ev_var_set2(name + 3, kind, w);
        return 0;
    }
    GameVar* var = game_var_of2(g, name);
    if (!var || u32(var->saved) != 0) return 1;
    switch (u32(var->type)) {
    case 1: *reinterpret_cast<be<f32>*>(var->value.get()) = engine::value_float2(type, v); break;
    case 7: *var->value.get() = u32(engine::value_int(type, v)); break;
    case 0:
        engine::flash_value_free(ptr<void>(u32(*var->value.get())));
        *var->value.get() = addr_of(engine::value_text(type, v));
        break;
    default: break;
    }
    // (a member function pointer on the PS3: never virtual here, the adjustment always 0)
    if (void* f = var->on_change.get())
        reinterpret_cast<void (*)(void*, GameVar*)>(f)(static_cast<u8*>(g) + u32(var->_14), var);
    return 0;
}

// @gow2 0002fb7c  an FSCommand argument's next number (decimal; dflt when the text has ended), the cursor past it
s32 cmd_next_int2(const char** cur, s32 dflt) {
    const char* p = *cur;
    while (*p == ' ') *cur = ++p;
    if (*p == 0) return dflt;
    char* end;
    const s32 v = s32(std::strtoul(p, &end, 10));
    while (**cur != ' ' && **cur != 0) ++*cur;
    return v;
}

// @gow2 00031fb0  the next number as a float (strtod; dflt when the text has ended), the cursor past it
f32 cmd_next_float2(const char** cur, f32 dflt) {
    const char* p = *cur;
    while (*p == ' ') *cur = ++p;
    if (*p == 0) return dflt;
    char* end;
    const f32 v = f32(std::strtod(p, &end));
    while (**cur != ' ' && **cur != 0) ++*cur;
    return v;
}

// @gow2 0002f6f8  the next word copied out (up to a space or the end), the cursor past it
void cmd_next_word2(const char** cur, char* out) {
    while (**cur == ' ') ++*cur;
    char* o = out;
    if (**cur != 0) {
        *o++ = *(*cur)++;
        while (**cur != ' ' && **cur != 0) *o++ = *(*cur)++;
    }
    *o = 0;
}

// @gow2 000343d4  "SetCamera <name>": the camera manager (class 27, slot 0x48) drops its current camera (the camera's
// class, slot 0x40), the camera volumes off, the follow camera definition named taken at once, then the world
// class (22) told (slot 0x44)
void game_set_camera2(void*, const char* name) {
    const u32 mgr = vcall<u32>(engine::obj_class_by_index(27), 18);
    const u32 cam = u32(*ptr<be<u32>>(mgr + 0x44));
    auto* hdr = ptr<engine::ObjHdr>(cam + 4);
    vcall<void>(engine::obj_class_of(hdr), 16, hdr);
    hero_cam_set_volumes2(0);
    follow_volume_add_named2(name, 1, 0.0f);
    vcall<u32>(engine::obj_class_by_index(22), 17);
}

// @gow2 00037e78  "AnimateGO <object> <clip>": the instance of the level's "go<object>" (the first one class 1's
// levels hold) plays the clip named on its animation (class 3 child) at once, which is woken when asleep
void game_animate_go2(void*, const char* obj, const char* clip) {
    const u32 lvl = vcall<u32>(engine::obj_class_by_index(27), 18);
    char name[0x20] = {'g', 'o'};
    std::strcpy(name + 2, obj);
    const u32 def = engine::level_find(ptr<u8>(u32(*ptr<be<u32>>(lvl + 0x44))), name);
    if (!def) return;
    // class 1's level class for the current level set (its +0x44th 12-byte entry at +0x24, slot +0xd4)
    const u32 c1 = addr_of(engine::obj_class_by_index(1));
    const u32 e = u32(*ptr<be<u32>>(c1 + 0x24)) + u32(*ptr<be<u32>>(c1 + 0x44)) * 12;
    const u32 link = *ptr<be<u32>>(u32(*ptr<be<u32>>(e)) + u32(*ptr<be<u32>>(c1 + 0xd4)) * 4);
    be<u32> list[2];
    list[0] = addr_of(list);
    list[1] = addr_of(list);
    engine::level_class_collect_def2(link ? ptr<engine::ObjClass>(link - 4) : nullptr, ptr<engine::ObjDef>(def),
                                     list);
    u32 inst = 0;
    if (u32(list[0]) != addr_of(list)) inst = *ptr<be<u32>>(u32(list[0]) + 8);
    for (u32 n = list[0]; n != addr_of(list);) {
        const u32 next = *ptr<be<u32>>(n);
        mem::pool_free(mem::g_heaps.pool_12, ptr<void>(n));
        n = next;
    }
    if (!inst) return;
    const u32 child = *ptr<be<u32>>(inst + 0xb0 + u32(g_007eec74[3]) * 4 + 8);
    if (!child || child == 0x14) return;
    const u32 anim = child - 0x14;
    const u32 set = *ptr<be<u32>>(anim + 0x1c);
    const u32 h = engine::name_hash(clip, 0);
    const u32 groups = *ptr<be<u16>>(set + 0x12);
    u32 idx = 0;
    for (u32 j = 0; j < groups; ++j) {
        const u32 grp = set + u32(*ptr<be<u32>>(set + 0x18 + j * 4));
        const u32 n = *ptr<be<u32>>(grp + 0xc);
        for (u32 i = 0; i < n; ++i, ++idx) {
            const u32 clip_at = grp + u32(*ptr<be<u32>>(grp + 0x34 + i * 4));
            if (u32(*ptr<be<u32>>(clip_at + 0x20)) != h) continue;
            engine::anim_play_clip2(-1.0f, ptr<engine::Obj>(anim), idx, nullptr, 0, 1, 0);
            if (*ptr<be<u16>>(anim + 4) & 4) return;
            auto* hdr = ptr<engine::ObjHdr>(anim);
            vcall<void>(engine::obj_class_of(hdr), 6, hdr);
            return;
        }
    }
}

// @gow2 000b41e4  the flow's movie list switched on or off (0x577ce0), at most once in 4 frames; 0x577cdc set
void flow_movie_list_toggle2() {
    const u32 now = ::gowc::render::g_video.frame;
    if (now - 4 <= u32(g_00577cd4[1])) return;
    g_00577cd4[1] = now;
    g_00577cdc = 1;
    g_00577ce0 = u32(g_00577ce0) == 0 ? 1u : 0u;
}

// @gow2 00030b50  a move list id's facts from its message (id within +0x1efc..+0x1f00, at least 3 lines; else 0):
// its third line's code: *b its first letter is 'S'; with 2+ letters *a the third is 'H' and *c the move is still
// locked: by its letter (kept in 0x543440) the unlock word it needs (A +0x9c, G +0xa4, I +0xa0, R +0xa8) or the
// weapon it needs (B: level 1 + the digit above +0x25c; C +0x90 / +0x274, E +0x7c / +0x260, H +0x94 / +0x278,
// L +0x84 / +0x268, M +0x88 / +0x26c, O +0x98 / +0x27c, T +0x80 / +0x264, W +0x8c / +0x270: not owned, or the
// level above its level). Checked against the asm.
s32 game_move_info2(void* gv, s32 id, be<u32>* a, be<u32>* b, be<u32>* c) {
    u8* g = static_cast<u8*>(gv);
    if (s32(u32(word(g, 0x1efc))) > id || s32(u32(word(g, 0x1f00))) < id) return 0;
    be<u32> first;
    if (game_msg_lookup2(id, &first, nullptr) <= 2) return 0;
    const char* code = ptr<const char>(u32(*ptr<be<u32>>(u32(first) + 8)));
    *a = 0u;
    *b = code[0] == 'S' ? 1u : 0u;
    *c = 0u;
    if (std::strlen(code) <= 1) return 1;
    *a = code[2] == 'H' ? 1u : 0u;
    g_00543440[0] = u8(code[0]);
    const s32 lvl = s32(s8(code[1])) - 0x31;
    auto owned = [&](u32 have, u32 level) {
        *c = (!u32(word(g, have)) || lvl > s32(u32(word(g, level)))) ? 1u : 0u;
    };
    switch (code[0]) {
    case 'A': *c = u32(word(g, 0x9c)) == 0 ? 1u : 0u; break;
    case 'B': *c = lvl > s32(u32(word(g, 0x25c))) ? 1u : 0u; break;
    case 'C': owned(0x90, 0x274); break;
    case 'E': owned(0x7c, 0x260); break;
    case 'G': *c = u32(word(g, 0xa4)) == 0 ? 1u : 0u; break;
    case 'H': owned(0x94, 0x278); break;
    case 'I': *c = u32(word(g, 0xa0)) == 0 ? 1u : 0u; break;
    case 'L': owned(0x84, 0x268); break;
    case 'M': owned(0x88, 0x26c); break;
    case 'O': owned(0x98, 0x27c); break;
    case 'R': *c = u32(word(g, 0xa8)) == 0 ? 1u : 0u; break;
    case 'T': owned(0x80, 0x264); break;
    case 'W': owned(0x8c, 0x270); break;
    default: break;
    }
    return 1;
}

// @gow2 00030e38  1 when the move list shows the id: a 'S' one always; an 'H' one by the letter kept (E, M, W: not
// +0x84 or the word 0x57678c set; L: +0x84 is 1; T: +0x84 is 0; others always); else an unlocked one whose entry is
// marked (+0x1ebe), id 726 / 730 only with +0x90 1 and +0x274 at most 1 / exactly 2. Checked against the asm.
s32 game_move_listed2(void* gv, s32 id) {
    u8* g = static_cast<u8*>(gv);
    be<u32> a, b, c;
    if (!game_move_info2(g, id, &a, &b, &c)) return 0;
    if (u32(b)) return 1;
    if (u32(a)) {
        switch (g_00543440[0]) {
        case 'E':
        case 'M':
        case 'W': return !u32(word(g, 0x84)) ? 1 : (u32(g_0057678c) != 0 ? 1 : 0);
        case 'L': return u32(word(g, 0x84)) == 1 ? 1 : 0;
        case 'T': return u32(word(g, 0x84)) == 0 ? 1 : 0;
        default: return 1;
        }
    }
    if (u32(c)) return 0;
    const s32 k = game_move_entry_find2(g, id);
    if (!*reinterpret_cast<be<u16>*>(g + 0x1ebe + k * 4)) return 0;
    if (id == 0x2d6) return (u32(word(g, 0x90)) == 1 && s32(u32(word(g, 0x274))) <= 1) ? 1 : 0;
    if (id != 0x2da) return 1;
    return (u32(word(g, 0x90)) == 1 && u32(word(g, 0x274)) == 2) ? 1 : 0;
}

// @gow2 0003103c  1 when the id is a new move: a non-'H' one not seen yet (+0x1f3c bits; an unseen 726 only with
// +0x90 1 and +0x274 at most 1), or an unlocked 'H' header whose following moves (up to the first 'H' or 'S' one,
// skipping locked ones) hold a new one. Checked against the asm.
s32 game_move_new2(void* gv, s32 id) {
    u8* g = static_cast<u8*>(gv);
    be<u32> a, b, c;
    if (!game_move_info2(g, id, &a, &b, &c) || u32(b)) return 0;
    if (u32(a)) {
        if (u32(c)) return 0;
        for (;;) {
            ++id;
            if (s32(u32(word(g, 0x1f00))) < id) return 0;
            if (!game_move_info2(g, id, &a, &b, &c) || u32(a) || u32(b)) return 0;
            if (u32(c)) continue;
            if (game_move_new2(g, id)) return 1;
        }
    }
    const s32 k = id - 0x2bc;
    const u32 seen = u32(word(g, u32(0x1f3c + (k >> 5) * 4))) & (1u << (u32(k) & 31));
    if (id == 0x2d6 && !seen) return (u32(word(g, 0x90)) == 1 && s32(u32(word(g, 0x274))) <= 1) ? 1 : 0;
    return seen == 0 ? 1 : 0;
}

// @gow2 00032ba4  (GOW1 game_move_scroll's GOW2 form) "MoveScroll n": 0 / 2 scroll up / down (+0x1f10 -1 / 1, the
// nav sound, +0x1f50 1, +0x1f0c the selection), 1 / 3 stop; 4 rebuilds the list (from 700, after the game is beaten
// (+0x208 2) 790, to 789 / 798: the plain moves (0x30b50) listed with their ids at +0x1ebc, the end at the first id it
// does not know, the selection at the top) and takes the move list's six title lines (message 799) once; 5 picks the
// selection: one neither locked nor hidden toggles its entry's mark (+0x1ebe) and, when not plain, its entry's id
// becomes the selection (the top moved up to it); else the negative sound. Checked against the asm.
void game_move_scroll2(u32 game, s32 how) {
    u8* g = ptr<u8>(game);
    void* gv = g;
    switch (how) {
    case 0:
    case 2:
        game_play_sound2(gv, 0, "SND_MM_NAV_UPDN");
        *reinterpret_cast<be<f32>*>(g + 0x1f50) = 1.0f;
        word(g, 0x1f0c) = u32(word(g, 0x1f08));
        word(g, 0x1f4c) = 0u;
        word(g, 0x1f10) = how == 0 ? 0xffffffffu : 1u;
        return;
    case 1:
    case 3:
        word(g, 0x1f10) = 0u;
        word(g, 0x1f4c) = 1u;
        return;
    case 4: {
        const bool beaten = u32(word(g, 0x208)) == 2;
        word(g, 0x1f10) = 0u;
        word(g, 0x1f4c) = 1u;
        const s32 base = beaten ? 0x316 : 0x2bc;
        const s32 old = s32(u32(word(g, 0x1efc)));
        word(g, 0x1efc) = u32(base);
        if (base != old) {
            const s32 last = beaten ? 0x31e : 0x315;
            word(g, 0x1f14) = 0u;
            word(g, 0x1f04) = u32(base);
            word(g, 0x1f00) = u32(last);
            word(g, 0x1f08) = u32(base);
            s32 i = base;
            if (last >= base) {
                be<u32> plain, locked, hidden;
                while (game_move_info2(g, i, &plain, &locked, &hidden)) {
                    if (u32(plain)) {
                        const u32 n = word(g, 0x1f14);
                        *reinterpret_cast<be<u16>*>(g + 0x1ebc + n * 4) = u16(i);
                        *reinterpret_cast<be<u16>*>(g + 0x1ebe + n * 4) = 0;
                        word(g, 0x1f14) = n + 1;
                    }
                    ++i;
                    if (s32(u32(word(g, 0x1f00))) < i) break;
                }
            }
            word(g, 0x1f00) = u32(i - 1);
        }
        const u32 t = word(g, 0x1f24);
        if (t && *ptr<char>(t)) return;   // (port guard: the PS3 reads address 0 without titles)
        be<u32> first;
        const s32 n = game_msg_lookup2(0x31f, &first, nullptr);
        for (s32 k = 0; k < n && k < 6; ++k) word(g, 0x1f24 + k * 4) = u32(*ptr<be<u32>>(u32(first) + k * 4));
        return;
    }
    case 5: {
        be<u32> plain, locked, hidden;
        const s32 sel = s32(u32(word(g, 0x1f08)));
        if (!game_move_info2(g, sel, &plain, &locked, &hidden) || u32(locked) || u32(hidden)) {
            game_play_sound2(gv, 0, "SND_MM_NEGATIVE");
            return;
        }
        game_play_sound2(gv, 0, "SND_MM_SELECT");
        const s32 k = game_move_entry_find2(g, s32(u32(word(g, 0x1f08))));
        u8* e = g + 0x1eb0 + k * 4;
        auto& mark = *reinterpret_cast<be<u16>*>(e + 0xe);
        mark = u16(u16(mark) == 0 ? 1 : 0);
        if (!u32(plain)) {
            const u32 v = *reinterpret_cast<be<u16>*>(e + 0xc);
            word(g, 0x1f08) = v;
            if (s32(u32(word(g, 0x1f04))) > s32(v)) word(g, 0x1f04) = v;
        }
        word(g, 0x1f4c) = 1u;
        return;
    }
    default: return;
    }
}

// @gow2 000329b0  (GOW1 game_bonus_scroll) the bonus menu's FSCommand "BonusScroll n": 4 closes it (its words
// cleared, the movie list switched); otherwise only in the menu (state 3) with the movie list up and nothing chosen
// (+0x1f94, +0x1f7c): 0 / 2 move up / down (the sound, +0x1f98 1, +0x1f64 the current +0x1f60, +0x1f68 -1 / 1,
// +0x1f90 0), 1 / 3 stop (+0x1f68 0, +0x1f90 1), 5 picks the entry when it is still (+0x1f68 0) by its kind (the
// first character of +0x1f84): 'C' the combat arena ("Cmbt11", 0x576830 set), 'F' free play ("Free11", 0x576834
// set), 'P' a page of messages (+0x1f80 1, the message lookup of +0x1f60 into +0x1f8c, which then moves on 0x20)
void game_bonus_scroll2(u32 ga, s32 n) {
    u8* g = ptr<u8>(ga);
    if (n == 4) {
        word(g, 0x1f94) = 0u;
        word(g, 0x1f90) = 1u;
        word(g, 0x1f7c) = 0u;
        word(g, 0x1f80) = 0u;
        word(g, 0x1f8c) = 0u;
        word(g, 0x1f78) = 0u;
        word(g, 0x1f88) = 0u;
        flow_movie_list_toggle2();
        return;
    }
    if (u32(word(g, 0x1f94)) != 0 || u32(word(g, 0x1f7c)) != 0 || s32(g_00577de8) != 3) return;
    if (u32(g_00577ce0) == 0) return;
    switch (n) {
    case 0:
    case 2:
        game_play_sound2(g, 0, "SND_MM_NAV_UPDN");
        *reinterpret_cast<be<f32>*>(g + 0x1f98) = 1.0f;
        word(g, 0x1f64) = u32(word(g, 0x1f60));
        word(g, 0x1f90) = 0u;
        word(g, 0x1f68) = n == 0 ? 0xffffffffu : 1u;
        return;
    case 1:
    case 3:
        word(g, 0x1f68) = 0u;
        word(g, 0x1f90) = 1u;
        return;
    case 5: {
        if (u32(word(g, 0x1f68)) != 0) return;
        const s8 kind = s8(*ptr<u8>(u32(word(g, 0x1f84))));
        if (kind == 'F') {
            word(g, 0x1f94) = 1u;
            word(g, 0x1f88) = addr_of("Free11");
            g_00576834 = 1;
        } else if (kind == 'P') {
            word(g, 0x1f80) = 1u;
            const s32 r = game_msg_lookup2(s32(word(g, 0x1f60)), &word(g, 0x1f8c), nullptr);
            word(g, 0x1f94) = 1u;
            word(g, 0x1f78) = u32(r - 8);
            word(g, 0x1f8c) = u32(word(g, 0x1f8c)) + 0x20;
        } else if (kind == 'C') {
            word(g, 0x1f94) = 1u;
            word(g, 0x1f88) = addr_of("Cmbt11");
            g_00576830 = 1;
        }
        return;
    }
    default:
        return;
    }
}

// @gow2 00039008  (GOW1 game_src_command 0x2e288) the "PS2_" source's FSCommands: GOW1's three, and EntityEvent n
// (script event 0x425), the screen objects' AnimateGO / ScreenGO / AddSO / AnimSO / RemSO, and SetCamera
s32 game_src_command2(void* g, const char* cmd, const char* arg, s32) {
    const u32 ga = addr_of(g);
    const char* cur = arg;
    char a[0x20], b[0x20];
    if (std::strcmp(cmd, "MemoryCard_Select") == 0) {
        save_status_select2(cmd_next_int2(&cur, 0));
    } else if (std::strcmp(cmd, "MoveScroll") == 0) {
        game_move_scroll2(ga, cmd_next_int2(&cur, 0));
    } else if (std::strcmp(cmd, "BonusScroll") == 0) {
        game_bonus_scroll2(ga, cmd_next_int2(&cur, 0));
    } else if (std::strcmp(cmd, "EntityEvent") == 0) {
        script_event_post2(0x425, u32(cmd_next_int2(&cur, 0)), 0, 0, 0);
    } else if (std::strcmp(cmd, "AnimateGO") == 0) {
        cmd_next_word2(&cur, a);
        cmd_next_word2(&cur, b);
        game_animate_go2(g, a, b);
    } else if (std::strcmp(cmd, "ScreenGO") == 0) {
        cmd_next_word2(&cur, a);
        cmd_next_word2(&cur, b);
        screen_go_add2(ga, a);
        if (b[0] != 0) screen_go_animate2(ga, b, 0, 0.0f, 0.0f);
    } else if (std::strcmp(cmd, "AddSO") == 0) {
        cmd_next_word2(&cur, a);
        screen_go_add2(ga, a);
    } else if (std::strcmp(cmd, "AnimSO") == 0) {
        cmd_next_word2(&cur, a);
        const s32 n = cmd_next_int2(&cur, 0);
        const f32 x = cmd_next_float2(&cur, 1.0f);
        const f32 y = cmd_next_float2(&cur, 0.0f);
        screen_go_animate2(ga, a, n, x, y);
    } else if (std::strcmp(cmd, "RemSO") == 0) {
        screen_go_remove2(ga, 0);
    } else if (std::strcmp(cmd, "SetCamera") == 0) {
        cmd_next_word2(&cur, a);
        game_set_camera2(g, a);
    }
    return 0;
}

// @gow2 00033a34  the options from the sound settings and the saved settings; the counters cleared
void game_options_reset2(void* gv) {
    auto* g = static_cast<u8*>(gv);
    word(g, 0x200) = 0xffffffffu;
    for (u32 off = 0x1e4; off <= 0x1fc; off += 4) word(g, off) = 0;
    word(g, 0x3a4) = u32(volume_tenths(sound_volume2(0)));          // MusicVolume
    word(g, 0x3a8) = u32(volume_tenths(sound_volume2(1)));          // SoundVolume
    word(g, 0x3ac) = u32(g_0054ecf8);                                // Vibration
    word(g, 0x3b4) = u32(g_00576860);                                // WideScreen
    word(g, 0x3b8) = u32(g_00576864);                                // ProgressiveScan
    word(g, 0x3bc) = 0xffffffffu;   // SoundMode: GOW2's listener_slot_5_copy 0x2a669c (just -1)
    word(g, 0x3c0) = 3;                                              // ShowMsgTips
    word(g, 0x224) = 0;
    word(g, 0x220) = u32(s32(s16(g_005434a0)));
    word(g, 0x1e8c) = 0;
    for (u32 i = 0; i < 10; ++i) word(g, 0x1e94 + 4 * i) = 0;
    word(g, 0x1e90) = 0;
}

// @gow2 00031218  the move list's line `row` from the cursor id (+0x1f18) into *name / *buttons (and, for the
// selected id, the description words +0x13c..+0x148); then the cursor moves on to the next listed id
// @lib gow2 00373638 sprintf @lib gow2 00372ad8 strcpy @lib gow2 0036d884 strlen @lib gow2 0037264c strcat
void game_move_line2(void* gv, s32 row, be<u32>* name, be<u32>* buttons) {
    auto* g = static_cast<u8*>(gv);
    const u32 empty = addr_of("");
    *buttons = empty;
    *name = empty;
    const s32 id = s32(u32(word(g, 0x1f18)));
    if (s32(u32(word(g, 0x1f00))) < id) return;
    const s32 selected = s32(u32(word(g, 0x1f08)));
    be<u32> plain, locked, hidden;   // (sp+0x70 / 0x74 / 0x78)
    if (!game_move_info2(g, id, &plain, &locked, &hidden)) return;
    const bool is_sel = id == selected;
    const s32 marked = game_move_new2(g, s32(u32(word(g, 0x1f18))));
    be<u32> msgs_at;
    const s32 n = game_msg_lookup2(s32(u32(word(g, 0x1f18))), &msgs_at, nullptr);
    auto msg = [&](u32 i) { return ptr<const char>(u32(*ptr<be<u32>>(u32(msgs_at) + 4 * i))); };
    auto str = [](u32 a) { return ptr<const char>(a); };
    const char* prefix = is_sel ? "[MovesSelector]" : "[MovesSpacer]";
    *name = empty;
    if (n > 0) {
        char* buf = g_00575888[row];
        if (u32(plain) == 0) {
            if (u32(locked) != 0)
                std::snprintf(buf, 0x80, "%s%s", prefix, msg(0));
            else
                std::snprintf(buf, 0x80, "%s%s%s%s", prefix, "      ", marked ? "[*2]" : "", msg(0));
        } else {
            const char* text = u32(hidden) ? str(word(g, 0x1f24)) : msg(0);
            std::snprintf(buf, 0x80, "%s%s%s", prefix, text, marked ? str(word(g, 0x1f2c)) : "");
        }
        *name = addr_of(buf);
    }
    *buttons = empty;
    if (n > 1) {
        char* buf = g_00575c88[row];
        std::snprintf(buf, 0x80, "%s%s", u32(hidden) ? "" : msg(1), prefix);
        *buttons = addr_of(buf);
    }
    if (is_sel) {
        word(g, 0x13c) = n > 3 ? (u32(hidden) ? u32(word(g, 0x1f28)) : addr_of(msg(3))) : empty;
        word(g, 0x140) = n > 4 && !u32(hidden) ? addr_of(msg(4)) : empty;
        word(g, 0x144) = n > 5 && !u32(hidden) ? addr_of(msg(5)) : empty;
        word(g, 0x148) = addr_of(g_00576088);
        std::strcpy(g_00576088, str(word(g, 0x1f30)));
        if (!u32(locked) && !u32(hidden)) {
            std::strcat(g_00576088, "    ");
            u32 tail = word(g, 0x1f34);
            if (u32(plain)) {
                const s32 k = game_move_entry_find2(g, s32(u32(word(g, 0x1f18))));
                if (!u16(*reinterpret_cast<be<u16>*>(g + 0x1eb0 + 4 * k + 0xe))) tail = word(g, 0x1f38);
            }
            std::strcat(g_00576088, str(tail));
        }
    }
    // on to the next listed id
    for (;;) {
        const s32 next = s32(u32(word(g, 0x1f18))) + 1;
        word(g, 0x1f18) = u32(next);
        if (s32(u32(word(g, 0x1f00))) < next) return;
        if (game_move_listed2(g, next)) return;
    }
}

// @gow2 00031654  the move list's eight lines (from the top id +0x1f04) and its arrows; without `reset`, the
// list scrolls first (speed +0x1f10 from +0x1f0c over the time t: t * t ids, the clock two frames per call) and
// the selection follows
void game_move_list_refresh2(void* gv, s32 reset) {
    auto* g = static_cast<u8*>(gv);
    auto s = [&](u32 off) { return s32(u32(word(g, off))); };
    if (reset) {
        word(g, 0x1f50) = 0;
        word(g, 0x1f4c) = 0;
        word(g, 0x1f10) = 0;
    } else if (!u32(word(g, 0x1f4c))) {
        if (!u32(word(g, 0x1f10))) return;
        auto& time = *reinterpret_cast<be<f32>*>(g + 0x1f50);
        const f32 t = time;
        const s32 start = s(0x1f0c);
        const f32 frame = g_0056baec;
        time = t + (frame + frame);
        s32 steps = s32(t * t);
        s32 at = start, found = 0;
        while (s(0x1efc) <= at && at <= s(0x1f00) && steps != 0) {
            at += s(0x1f10);
            if (game_move_listed2(g, at)) {
                --steps;
                found = at;
            }
        }
        if (found == 0 || s(0x1f08) == found) return;
        word(g, 0x1f08) = u32(at);
        if (s(0x1f04) > at)
            word(g, 0x1f04) = u32(at);
        else if (s(0x1f20) < at)
            word(g, 0x1f04) = word(g, 0x1f1c);
    }
    if (const s32 sel = s(0x1f08); sel != 0 && !u32(word(g, 0x1f10))) game_move_seen_set2(g, sel);
    word(g, 0x1f18) = word(g, 0x1f04);
    game_move_line2(g, 0, &word(g, 0xfc), &word(g, 0x11c));
    word(g, 0x1f1c) = word(g, 0x1f18);
    for (s32 i = 1; i < 7; ++i) game_move_line2(g, i, &word(g, 0xfc + 4 * i), &word(g, 0x11c + 4 * i));
    word(g, 0x1f20) = word(g, 0x1f18);
    game_move_line2(g, 7, &word(g, 0x118), &word(g, 0x138));
    u32 top = word(g, 0x1f04);
    if (u32(word(g, 0x1f4c))) {
        // the selection kept on the page (else the top id, and the lines made again)
        const s32 sel = s(0x1f08);
        if (!game_move_listed2(g, sel) || s(0x1f04) > sel || s(0x1f20) < sel) {
            word(g, 0x1f08) = word(g, 0x1f04);
            word(g, 0x1f4c) = 1;
            return;
        }
        top = word(g, 0x1f04);
    }
    word(g, 0x1f4c) = 0;
    word(g, 0x14c) = s32(top) == s(0x1efc) ? addr_of("") : addr_of("[UpArrow]");
    const char* last = ptr<const char>(u32(word(g, 0x118)));
    const u8* e = g + 0x1eac + 4 * u32(word(g, 0x1f14));
    const bool more = last[0] && s(0x1f00) != s(0x1f20) &&
                      (s32(u16(*reinterpret_cast<const be<u16>*>(e + 0xc))) != s(0x1f20) ||
                       u16(*reinterpret_cast<const be<u16>*>(e + 0xe)) != 0);
    word(g, 0x150) = more ? addr_of("[DownArrow]") : addr_of("");
}

// @gow2 00030724  the movie list's line `row` from its cursor id (+0x1f6c) into *name; for the selected id the
// description words +0x13c..+0x144 (lines 2..4 of the id's messages, or 5..7 while it is locked) and +0x1f84 (the
// rest of the condition). The condition (message 1): "C<d>" locked until one of the unlock bits 0x10 << d.. 0x80 is
// set ("CE": 0x100), "G<d>" likewise with 1 << d..8, "A" open, "S" a header, anything else locked.
// @lib gow2 00373638 sprintf
void game_movie_line2(void* gv, s32 row, be<u32>* name) {
    auto* g = static_cast<u8*>(gv);
    const u32 empty = addr_of("");
    *name = empty;
    const s32 id = s32(u32(word(g, 0x1f6c)));
    if (s32(u32(word(g, 0x1f58))) < id) return;
    be<u32> msgs_at;
    const s32 n = game_msg_lookup2(id, &msgs_at, nullptr);
    if (n == 0) return;
    auto msg = [&](u32 i) { return u32(*ptr<be<u32>>(u32(msgs_at) + 4 * i)); };
    const u32 cond = n > 1 ? msg(1) : empty;
    const char* c = ptr<const char>(cond);
    const u32 flags = g_00578158;
    bool locked = true, header = false;
    switch (c[0]) {
    case 'A': locked = false; break;
    case 'S':
        locked = false;
        header = true;
        break;
    case 'C': {
        const u8 d = u8(c[1] - '0');
        if (d <= 3) locked = (flags & ((0xf0u << d) & 0xf0u)) == 0;
        else if (d == 0x15) locked = (flags & 0x100u) == 0;   // 'E'
        break;
    }
    case 'G': {
        const u8 d = u8(c[1] - '0');
        if (d <= 3) locked = (flags & ((0xfu << d) & 0xfu)) == 0;
        break;
    }
    default: break;
    }
    const bool is_sel = id == s32(u32(word(g, 0x1f60)));
    const char* arrow = is_sel ? "[IconArrowL]" : "[IconSpacerL]";
    const char* icon = header ? "" : locked ? "[IconLock][*3]" : "[IconUnlock][*4]";
    const char* tail = header ? "[IconTRHeader]" : "";
    *name = empty;
    if (n > 0) {
        char* buf = g_00575488[row];
        std::snprintf(buf, 0x80, "%s%s%s%s", arrow, icon, ptr<const char>(msg(0)), tail);
        *name = addr_of(buf);
    }
    if (is_sel) {
        const u32 first = locked && !header ? 5 : 2;
        word(g, 0x13c) = n > s32(first) ? msg(first) : empty;
        word(g, 0x140) = n > s32(first + 1) ? msg(first + 1) : empty;
        word(g, 0x144) = n > s32(first + 2) ? msg(first + 2) : empty;
        word(g, 0x1f84) = locked && !header ? empty : cond + 2;
    }
    word(g, 0x1f6c) = u32(word(g, 0x1f6c)) + 1;
}

// @gow2 0003231c  the movie list (ids 900..999): a picked entry's movies played one after the other (+0x1f80 the
// next, +0x1f8c their table, +0x1f78 how many), with the menu music back after them; else the list's eight lines
// and arrows (made again on `reset`, after a scroll, or when +0x1f90 asks)
void game_movie_list_update2(void* gv, s32 reset) {
    auto* g = static_cast<u8*>(gv);
    auto s = [&](u32 off) { return s32(u32(word(g, off))); };
    if (u32 n = word(g, 0x1f7c)) {
        word(g, 0x1f7c) = --n;
        if (n == 0) word(g, 0x21c) = 1;
    }
    if (u32(word(g, 0x1f80))) {
        auto* m = g_006b9f0c;
        *reinterpret_cast<be<f32>*>(m + 0xc) = 1.0f;
        word(m, 0) = 0;
        word(m, 4) = 0;
        word(m, 8) = 0;
        if (!media::movie_idle()) return;
        u32 at = word(g, 0x1f80);
        if (at == 1) {
            word(g, 0x21c) = 0;
            music_stop_all2(ptr<void>(u32(g_0058b930)), 2.0f);
            game_play_sound2(g, 0, "SND_MM_SELECT");
            at = word(g, 0x1f80);
        }
        if (s32(at) > s(0x1f78) || (at > 1 && media::movie_take_skip())) {
            music_play2(0.0f, u32(g_0058b930), "SND_M_HD1001Q", 1, 1, 1);
            word(g, 0x1f94) = 0;
            word(g, 0x1f7c) = 0x1e;
            word(g, 0x1f80) = 0;
            return;
        }
        at = word(g, 0x1f80);
        movie_play2(ptr<const char>(u32(*ptr<be<u32>>(u32(word(g, 0x1f8c)) + at * 4 - 4))), 0, 1);
        word(g, 0x1f80) = u32(word(g, 0x1f80)) + 1;
        return;
    }
    if (u32 pick = word(g, 0x1f88)) {
        word(g, 0x21c) = 0;
        game_play_sound2(g, 0, "SND_MM_SELECT");
        g_00577e28 = pick;
        word(g, 0x1f88) = 0;
        return;
    }
    if (reset) {
        word(g, 0x1f90) = 0;
        word(g, 0x1f98) = 0;
        word(g, 0x1f68) = 0;
    } else if (!u32(word(g, 0x1f90))) {
        if (!u32(word(g, 0x1f68))) return;
        auto& time = *reinterpret_cast<be<f32>*>(g + 0x1f98);
        const f32 t = time;
        s32 at = s(0x1f64);
        const f32 frame = g_0056baec;
        time = t + (frame + frame);
        s32 steps = s32(t * t);
        s32 found = 0;
        while (s(0x1f54) <= at && at <= s(0x1f58) && steps != 0) {
            at += s(0x1f68);
            if (s(0x1f54) <= at && at <= s(0x1f58) && game_msg_lookup2(at, nullptr, nullptr)) {
                --steps;
                found = at;
            }
        }
        if (found == 0 || s(0x1f60) == found) return;
        word(g, 0x1f60) = u32(at);
        if (s(0x1f5c) > at)
            word(g, 0x1f5c) = u32(at);
        else if (s(0x1f74) < at)
            word(g, 0x1f5c) = word(g, 0x1f70);
    }
    word(g, 0x1f6c) = word(g, 0x1f5c);
    game_movie_line2(g, 0, &word(g, 0xfc));
    word(g, 0x1f70) = word(g, 0x1f6c);
    for (s32 i = 1; i < 7; ++i) game_movie_line2(g, i, &word(g, 0xfc + 4 * i));
    word(g, 0x1f74) = word(g, 0x1f6c);
    game_movie_line2(g, 7, &word(g, 0x118));
    word(g, 0x14c) = s(0x1f5c) == s(0x1f54) ? addr_of("") : addr_of("[UpArrow]");
    word(g, 0x150) = s(0x1f74) == s(0x1f58) ? addr_of("") : addr_of("[DownArrow]");
}

// @gow2 000319fc  the move list's state cleared (its texts ""), then its lines made cleared (its texts ""), then 0x31654
void game_move_list_reset2(void* gv) {
    auto* g = static_cast<u8*>(gv);
    const u32 empty = addr_of("");
    word(g, 0x1efc) = 0xffffffffu;
    word(g, 0x1f00) = 0xffffffffu;
    for (u32 off : {0x1f50u, 0x1f3cu, 0x1f08u, 0x1f04u, 0x1f20u, 0x1f1cu, 0x1f18u, 0x1f10u, 0x1f0cu, 0x1f4cu, 0x1f14u,
                    0x1f48u, 0x1f44u, 0x1f40u})
        word(g, off) = 0;
    for (u32 off : {0x1f38u, 0x1f24u, 0x1f28u, 0x1f2cu, 0x1f30u, 0x1f34u}) word(g, off) = empty;
    game_move_list_refresh2(g, 1);
}

// @gow2 0003275c  the movie list's state: its range from message 0x384 on (as far as the ids have messages, at
// most to +0x1f58's 999), then its lines made
void game_movie_list_reset2(void* gv) {
    auto* g = static_cast<u8*>(gv);
    word(g, 0x1f58) = 0x3e7;
    word(g, 0x1f60) = 0x384;
    word(g, 0x1f90) = 0;
    word(g, 0x1f98) = 0;
    word(g, 0x1f54) = 0x384;
    word(g, 0x1f5c) = 0x384;
    for (u32 off = 0x1f64; off <= 0x1f74; off += 4) word(g, off) = 0;
    s32 id = 0x384;
    while (game_msg_lookup2(id, nullptr, nullptr) > 0) {
        ++id;
        if (s32(u32(word(g, 0x1f58))) < id) break;
    }
    word(g, 0x1f94) = 0;
    word(g, 0x1f58) = u32(id - 1);
    word(g, 0x1f84) = addr_of("");
    word(g, 0x1f7c) = 0;
    word(g, 0x1f80) = 0;
    word(g, 0x1f8c) = 0;
    word(g, 0x1f78) = 0;
    word(g, 0x1f88) = 0;
    game_movie_list_update2(g, 1);
}

// @gow2 0002f6e0  GOW1 game_sounds_clear 0x2ca7c (shape: the game object's fields moved): the movie sound
// variables Sound1..4 (+0x3c4..+0x3d0) cleared, the last one first
void game_sounds_clear2(u32 game) {
    auto* s = ptr<be<u32>>(game + 0x3c4);
    s[3] = 0u;
    s[0] = 0u;
    s[1] = 0u;
    s[2] = 0u;
}

// @gow2 00033914  GOW1 game_level_movie_stop 0x2edf0 (shape pair): of the game's three objects (+0x1fcc) the one
// called `name` (null: the first one) stopped and dropped, the sounds cleared; +0x1fc0 cleared and, with a name, the
// pickup button looked up again in the ones left
void game_level_movie_stop2(u32 game, const char* name) {
    auto* objs = ptr<be<u32>>(game + 0x1fcc);
    for (u32 i = 0; i < 3; i++) {
        if (!u32(objs[i])) continue;
        if (name && sdk::stricmp(name, object_name2(objs[i])) != 0) continue;
        engine::flash_inst_stop2(objs[i]);
        objs[i] = 0u;
        game_sounds_clear2(game);
        break;
    }
    *ptr<be<u32>>(game + 0x1fc0) = 0u;
    if (!name) return;
    for (u32 i = 0; i < 3; i++)
        if (u32(objs[i])) game_note_pickup_button2(game, objs[i]);
}

// @gow2 002a681c  a sound category's volume (0..0x400) set (0x56ba4c marks the change); category 2 takes the larger of
// the first two. Checked against the asm.
void sound_category_volume_set2(u32 category, s32 v) {
    g_0056ba4c[0] = 1;
    auto* vols = reinterpret_cast<be<s32>*>(g_00821cd4 + 0x90);
    vols[category] = v;
    vols[2] = s32(vols[0]) < s32(vols[1]) ? s32(vols[1]) : s32(vols[0]);
}

// @gow2 0002f3b8  ProgressiveScan (+0x3b8), kept at 0x576864. Checked against the asm.
void game_progressive_scan_set2(u8* g, s32 v) {
    word(g, 0x3b8) = u32(v);
    g_00576864 = u32(v);
}
// @gow2 0002f3c8
void game_progressive_scan_changed2(void* g, GameVar* v) {
    game_progressive_scan_set2(static_cast<u8*>(g), s32(u32(*v->value.get())));
}

// @gow2 00031ad8  Zone_Choice: the zone's name (+0xac) from message 800 + v's first line, else "Unknown zone".
// Checked against the asm.
void game_zone_choice_set2(u8* g, s32 v) {
    bep<const char> line;
    if (game_msg_line2(addr_of(g), v + 0x320, 0, &line) > 0) word(g, 0xac) = addr_of(line.get());
    else word(g, 0xac) = addr_of("Unknown zone");
}
// @gow2 00031b40
void game_zone_choice_changed2(void* g, GameVar* v) {
    game_zone_choice_set2(static_cast<u8*>(g), s32(u32(*v->value.get())));
}

// @gow2 00033b64  SoundMode (+0x3bc); GOW2 passes it to an empty function (0x2a66a4). Checked against the asm.
void game_sound_mode_set2(u8* g, s32 v) { word(g, 0x3bc) = u32(v); }
// @gow2 00033b90
void game_sound_mode_changed2(void* g, GameVar* v) {
    game_sound_mode_set2(static_cast<u8*>(g), s32(u32(*v->value.get())));
}

// @gow2 00033ba0  WideScreen (+0x3b4): the screen targets' mode 1 for 1, else 0. Checked against the asm.
void game_widescreen_set2(u8* g, s32 on) {
    render::set_screen_aa(on == 1 ? 1 : 0);
    word(g, 0x3b4) = u32(on);
}
// @gow2 00033bf8
void game_widescreen_changed2(void* g, GameVar* v) {
    game_widescreen_set2(static_cast<u8*>(g), s32(u32(*v->value.get())));
}

// @gow2 00033c84  SoundVolume (+0x3a8, 0..10): sound category 1 at v * 1024 / 10. Checked against the asm.
void game_sound_volume_set2(u8* g, s32 v) {
    word(g, 0x3a8) = u32(v);
    sound_category_volume_set2(1, s32(u32(v) << 10) / 10);
}

// @gow2 00033cd4  MusicVolume (+0x3a4): category 0. Checked against the asm.
void game_music_volume_set2(u8* g, s32 v) {
    word(g, 0x3a4) = u32(v);
    sound_category_volume_set2(0, s32(u32(v) << 10) / 10);
}

// @gow2 00033ea0  (GOW1 game_volume_changed) MusicVolume / SoundVolume by the name's first letter, clamped to 0..10.
// Checked against the asm.
void game_volume_changed2(void* gv, GameVar* v) {
    u8* g = static_cast<u8*>(gv);
    s32 level = s32(u32(*v->value.get()));
    if (level <= 0) level = 0;
    else if (level > 9) level = 10;
    if (v->name.get()[0] == 'M') game_music_volume_set2(g, level);
    else game_sound_volume_set2(g, level);
}

// @gow2 00033c08  the vibration setting (+0x3ac) and the continue word set to v. Checked against the asm.
void game_vibration_set2(u8* g, s32 v) {
    word(g, 0x3ac) = u32(v);
    continue_word_set2(u32(v));
}

// @gow2 00033c34  Vibration's change: the setting taken; on, +0x201c set. Checked against the asm.
void vibration_changed2(void* g, GameVar* var) {
    const s32 v = s32(u32(*var->value.get()));
    game_vibration_set2(static_cast<u8*>(g), v);
    if (v) word(static_cast<u8*>(g), 0x201c) = 1u;
}

// @gow2 0002f8a4  the move id's bit (id - 700) set in the seen-move bits (+0x1f3c). Checked against the asm.
void game_move_seen_set2(void* g, s32 id) {
    const s32 k = id - 0x2bc;
    be<u32>& w = word(static_cast<u8*>(g), u32(0x1f3c + (k >> 5) * 4));
    w = u32(w) | (1u << (u32(k) & 31));
}

// @gow2 0002f8d8  the move list's entry for an id (u16 ids at +0x1ebc, 4 bytes each, +0x1f14 of them, in order): the
// first one equal to it, else the last one not above it (the last entry at most); -1 with none listed. Checked against
// the asm.
s32 game_move_entry_find2(void* g, s32 id) {
    u8* gb = static_cast<u8*>(g);
    const s32 n = s32(u32(word(gb, 0x1f14)));
    if (n <= 0) return -1;
    for (s32 i = 0;; ++i) {
        if (s32(u32(*reinterpret_cast<be<u16>*>(gb + 0x1ebc + i * 4))) == id || i == n - 1) return i;
        if (s32(u32(*reinterpret_cast<be<u16>*>(gb + 0x1ebc + (i + 1) * 4))) > id) return i;
    }
}

// @gow2 000344bc  the game object's destructor (vt slot 5): its sound body (+0x1fd8) deactivated and destroyed after
// the level movies stop. Checked against the asm.
// @gow2 00034570  an identical second copy (tools/gow2_dups.py --toc).
void game_destruct2(u8* g) {
    word(g, 0) = 0x511320u;
    game_level_movie_stop2(addr_of(g), nullptr);
    auto* body = ptr<engine::ObjHdr>(u32(word(g, 0x1fd8)));
    engine::ObjClass* c = engine::obj_class_of(body);
    c->vt->deactivate(c, body);
    body = ptr<engine::ObjHdr>(u32(word(g, 0x1fd8)));
    c = engine::obj_class_of(body);
    c->vt->destroy(c, body);
}

// @gow2 00034624  the game object's deleting destructor (vt slot 6). Checked against the asm.
void game_destroy2(u8* g) {
    game_destruct2(g);
    mem::free_checked(g);
}

// @gow2 00032838  the game's state reset
void game_state_reset2(void* gv) {
    auto* g = static_cast<u8*>(gv);
    game_move_list_reset2(g);
    game_movie_list_reset2(g);
    for (u32 off : {0x1fa0u, 0x1f9cu, 0x1fa4u, 0x1facu, 0x1fa8u, 0x1fbcu, 0x1fc0u, 0x1fc4u, 0x1fc8u, 0x1fdcu, 0x1fe0u,
                    0x1fecu, 0x1ff0u, 0x1ff4u, 0x1ff8u, 0x2004u, 0x2000u, 0x1ffcu, 0x2010u, 0x200cu, 0x2008u, 0x2014u,
                    0x2018u, 0x201cu, 0x2020u, 0x4cu, 0x50u, 0x1fb4u, 0x1fb0u, 0x1fb8u, 0x228u, 0x208u, 0x210u, 0x214u})
        word(g, off) = 0;
    word(g, 0x1fe4) = 0xffffffffu;
    word(g, 0x1fe8) = 0xffffffffu;
    word(g, 0x22c) = 1;
    word(g, 0x29c) = 1;
    word(g, 0xc8) = 100;
    word(g, 0x218) = u32(g_00576764);
    for (u32 off = 0x2fc; off <= 0x324; off += 4) word(g, off) = 0xffffffffu;
    for (u32 off = 0x32c; off <= 0x340; off += 4) word(g, off) = 0xffffffffu;
    for (u32 off = 0x364; off <= 0x374; off += 4) word(g, off) = 0xffffffffu;
    for (u32 off = 0x37c; off <= 0x38c; off += 4) word(g, off) = 0xffffffffu;
    word(g, 0x3d8) = 0;
    word(g, 0x21c) = 1;
    for (u32 off : {0x3d4u, 0x390u, 0x394u, 0x398u, 0x39cu}) word(g, off) = 0;
}

// @gow2 0002fdd4  GOW1 game_set_prompt 0x2ce18: the prompt animation shown, by the hash of its name in the current
// frame (0: none); the old one removed from the first of the three movies (+0x1fcc..) that has it, the new one added
// to the first that takes it
void game_set_prompt2(void* gv, u32 hash) {
    auto* g = static_cast<u8*>(gv);
    if (u32(word(g, 0x1fe0)) == hash) return;
    const u32 playing = word(g, 0x1fdc);
    word(g, 0x1fe0) = hash;
    if (playing) {
        for (u32 i = 0; i < 3; ++i) {
            const u32 inst = word(g, 0x1fcc + 4 * i);
            if (inst && engine::flash_inst_remove_sprite2(inst, u32(word(g, 0x1fdc)))) break;
        }
        word(g, 0x1fdc) = 0;
    }
    if (!hash) return;
    const u32 def = engine::frame_find_hash(engine::current_frame(), hash);
    if (!def) return;
    for (u32 i = 0; i < 3; ++i) {
        const u32 inst = word(g, 0x1fcc + 4 * i);
        if (!inst) continue;
        const u32 a = engine::flash_inst_add_sprite2(inst, def);
        word(g, 0x1fdc) = a;
        if (a) return;
    }
}

// @gow2 000393c8 @gow2 00034a48  GOW1 game_construct 0x2ff4c
void game_construct2(void* gv) {
    auto* g = static_cast<u8*>(gv);
    *reinterpret_cast<bep<const Slot>*>(g) = k_game_vt2;
    word(g, 0x1fd4) = 0;
    word(g, 0x1fcc) = 0;
    word(g, 0x1fd0) = 0;
    for (u32 i = 0; i < kVarSlots2; ++i) slot(g, i)->name = nullptr;
    for (u32 i = 0; i < kVarCount2; ++i) {
        const GameVarInit2& v = k_game_vars2[i];
        be<u32>* w = &word(g, 0x14 + 4 * i);
        game_var_add2(g, v.type, v.name, v.saved, w, v.on_change);
        *w = u32(v.init);
    }
    // the game's own camera on the main view
    auto* view = ptr<render::View>(u32(g_007f0e58));
    engine::Camera* cam = engine::camera_alloc();
    engine::camera_construct2(cam, reinterpret_cast<const engine::ObjDef*>(g_007f06e0));
    auto& cflags = *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(cam) + 0x100);
    cflags = u32(cflags) & ~0x10u;
    render::view_add_camera(view, cam, 0x200);
    // its sound body
    u8 def[0x58];
    engine::c26_def_init_empty2(def);
    engine::ObjClass* m = engine::class_by_type(engine::obj_class(*reinterpret_cast<be<u16>*>(def + 2)));
    engine::ObjHdr* o = m->vt->create(m, reinterpret_cast<engine::ObjDef*>(def));
    engine::ObjClass* m2 = engine::obj_class_of(o);
    m2->vt->activate(m2, o);
    word(g, 0x1fd8) = addr_of(o);
    game_options_reset2(g);
    game_state_reset2(g);
    // the screen instance woken: it and its listed objects lose state bit 0x20, and it is activated
    const u32 found = engine::frame_find(engine::current_frame(), "CXT_ScreenGO");
    if (!found) return;
    const u32 inst = *ptr<be<u32>>(found + 0x18);
    if (inst == 0 || inst == 4) return;
    auto* in = ptr<engine::ObjHdr>(inst);
    in->state = u16(u16(in->state) & ~0x20u);
    const u32 head = inst + 0x7c;
    for (u32 l = *ptr<be<u32>>(head); l != head; l = *ptr<be<u32>>(l)) {
        const u32 o2 = *ptr<be<u32>>(l + 8);
        if (!o2) continue;
        auto& s = *ptr<be<u16>>(o2 + 8);
        s = u16(u16(s) & ~0x20u);
    }
    if (u16(in->state) & 4) return;
    engine::ObjClass* c = engine::obj_class_of(in);
    c->vt->activate(c, in);
}

// @gow2 00270930  GOW1 flash_instance_redraw 0x17b21c: the flash instance's movie drawn again (its +0xdc player's
// redraw word is at +0xc7c in GOW2, +0xd00 in GOW1)
void flash_instance_redraw2(u32 inst) {
    const u32 player = *ptr<be<u32>>(inst + 0xdc);
    *ptr<be<u32>>(player + 0xc7c) = 1u;
}

// @gow2 0002f594  the hero's HUD state on the game object reset (a hero reset): the shown values -1, +0x430 2
void game_hero_hud_reset2(u32 g) {
    u8* o = ptr<u8>(g);
    auto w = [o](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(o + off); };
    w(0x354) = 0xffffffffu;
    w(0x42c) = 0u;
    w(0x430) = 2u;
    w(0x424) = 0u;
    w(0x428) = 0u;
    w(0x348) = 0xffffffffu;
    w(0x34c) = 0xffffffffu;
    w(0x350) = 0xffffffffu;
}

// @gow2 00031bc0  GOW1 game_prompts_redraw 0x2de10: the game object's three flash movies (+0x1fcc..) drawn again
void game_prompts_redraw2(u32 g) {
    for (u32 i = 0; i < 3; ++i) {
        const u32 inst = *ptr<be<u32>>(g + 0x1fcc + 4 * i);
        if (inst) flash_instance_redraw2(inst);
    }
}

// @gow2 00031d20  (GOW1 game_pickup_line_show) the PickUp line (+0x4c, +0x35c 1) put up with fade `t` (+0x1fb8) from
// message `id`; a negative id takes it down. (A message with no text only prints "Msg <id>" into 0x576110: +0x4c keeps
// its old text.) Checked against the asm.
void game_pickup_line_show2(f32 t, u8* g, s32 id) {
    if (id < 0) {
        word(g, 0x1fb8) = 0u;
        word(g, 0x35c) = 0u;
        game_prompts_redraw2(addr_of(g));
        return;
    }
    be<u32> first;
    if (game_msg_lookup2(id, &first, nullptr) == 0)
        std::sprintf(reinterpret_cast<char*>(g_005753f8 + 0xd18), "Msg %d", id);
    else
        word(g, 0x4c) = u32(*ptr<be<u32>>(u32(first)));
    *reinterpret_cast<be<f32>*>(g + 0x1fb8) = t;
    word(g, 0x35c) = 1u;
    game_prompts_redraw2(addr_of(g));
}

// @gow2 0002f668  (GOW1 game_set_savept_level 0x2c9b4, the field at +0x14a4 there) the save point's level
void game_set_savept_level2(u32 game, engine::ObjClass* level) {
    *ptr<be<u32>>(game + 0x1e8c) = addr_of(level);
}

void controls_lock_set2(s32 which, s32 on);   // 0x4475c (follow_cam2.cpp)
void flow_prompt_count2();                     // 0xb44f4 (game_flow2.cpp)
void player_hint2(void* p, u32 n);             // 0x8a91c (player_steps2.cpp)

// @gow2 0003013c  GOW1 game_prompt_controls 0x2c5e8: the controls locked (lock 1) for a prompt: an untimed prompt
// (+0x1fb0 0) leaves lock 1 off and puts `on` in the game flow's menu state (0x577c30, the ares_sky_set 0xb3e2c
// copy); a timed one locks with `on` and clears the menu state
void game_prompt_controls2(u8* g, s32 on) {
    if (f32(*reinterpret_cast<be<f32>*>(g + 0x1fb0)) == f32(g_005395b8)) {
        controls_lock_set2(1, 0);
        *reinterpret_cast<be<u32>*>(g_00577c30) = u32(on);
    } else {
        controls_lock_set2(1, on);
        *reinterpret_cast<be<u32>*>(g_00577c30) = 0u;
    }
}

// @gow2 00031b50  the prompt's closing event (0x410, its argument `ev`) posted on the player's instance; started from
// the saves (0x576830), the flow's prompt count (0xb44f4) goes up
void game_prompt_event2(u8*, s32 ev) {
    u32 inst = 0;
    if (const u32 pl = g_00577968) inst = *ptr<be<u32>>(u32(*ptr<be<u32>>(pl + 4)) + 4);
    script_event_post2(0x410, u32(ev), 0, 0, inst);
    if (u32(g_00576830)) flow_prompt_count2();
}

// the prompt closed (GOW2 0x3d8dc / 0x3d9d0's shared tail): the press hint (+0x2fc) off, the type-on stopped, the
// prompt (+0x1f9c) and its "can step" flag (+0x1fbc) cleared, +0x21c set; the two extra hints +0x1ff8 (+0x314) and
// +0x1ff0 (+0x308) taken down; with hints on (0x5761c8) tutorial hint 0x10 (0x8a91c)
static void prompt_close2(u8* g) {
    word(g, 0x2fc) = 0;
    game_prompts_redraw2(addr_of(g));
    game_flash_stop2(g);   // 0x301c0
    word(g, 0x21c) = 1;
    word(g, 0x1f9c) = 0;
    word(g, 0x1fbc) = 0;
    if (u32(word(g, 0x1ff8))) {
        word(g, 0x314) = 0;
        word(g, 0x1ff8) = 0;
        game_prompts_redraw2(addr_of(g));
        if (u32(word(g, 0x1ff0))) {
            word(g, 0x308) = 0;
            word(g, 0x1ff0) = 0;
            game_prompts_redraw2(addr_of(g));
            word(g, 0x1ff8) = 0;
            word(g, 0x1ff4) = 0;
        }
    }
    if (u32(*reinterpret_cast<be<u32>*>(g_005753f8 + 0xdd0))) {
        if (const u32 pl = g_00577968) player_hint2(ptr<void>(pl), 0x10);
    }
}

void game_hud_off2(u8* g, u32 all);   // 0x3c3b8 (player_hud2.cpp)
u32 story_flag_test2(void*, u32 bit);  // 0x89e88 (trophy_watch2.cpp)
void story_flag_set2(void*, u32 bit);  // 0x89e9c

// @gow2 000301e4  (GOW1 game_message_type_on 0x2cfc4; GOW2's name buffers at 0x575410 / 0x575430) the flash text
// types on from MessageTemplate line `from` to line `to`
void game_message_type_on2(u8*, s32 from, s32 to) {
    char* first = reinterpret_cast<char*>(g_005753f8 + 0x18);
    char* last = reinterpret_cast<char*>(g_005753f8 + 0x38);
    std::sprintf(first, "PS2_MessageTemplate_Line%d", from);   // @lib gow2 00373638 sprintf
    std::sprintf(last, "PS2_MessageTemplate_Line%d", to);
    engine::flash_type_on_start(first, last);
}

// @gow2 0002f620  (GOW1 game_button_targets_set 0x2c96c; GOW2's button: +0 the actions, 8 bytes each, +6 their
// count) every action of `button` that has a target gets `target`
void game_button_targets_set2(u8*, u32 button, u32 target) {
    u8* b = ptr<u8>(button);
    for (u32 i = 0; i < u32(*reinterpret_cast<be<u16>*>(b + 6)); ++i) {
        auto& t = *ptr<be<u32>>(u32(word(b, 0)) + i * 8 + 4);
        if (u32(t) != 0) t = target;
    }
}

// @gow2 0002f670  every one of the game's ten buttons (+0x1e94..) has its actions' targets set to +0x1e90. Checked
// against the asm.
void game_button_targets_all2(u8* g) {
    for (u32 i = 0; i < 10; ++i)
        game_button_targets_set2(g, u32(word(g, 0x1e94 + 4 * i)), u32(word(g, 0x1e90)));
}

namespace {
// the two extra hints taken down: +0x1ff8 (its var +0x314) and then +0x1ff0 (+0x308)
void prompt_extras_off2(u8* g) {
    if (!u32(word(g, 0x1ff8))) return;
    word(g, 0x314) = 0;
    word(g, 0x1ff8) = 0;
    game_prompts_redraw2(addr_of(g));
    if (!u32(word(g, 0x1ff0))) return;
    word(g, 0x308) = 0;
    word(g, 0x1ff0) = 0;
    game_prompts_redraw2(addr_of(g));
    word(g, 0x1ff8) = 0;
    word(g, 0x1ff4) = 0;
}

// the prompt taken down without its event: the press hint (+0x2fc) off, the type-on stopped, +0x21c set, the
// prompt (+0x1f9c) and its button (+0x1fbc) cleared, the extra hints down
void prompt_down2(u8* g) {
    word(g, 0x2fc) = 0;
    game_prompts_redraw2(addr_of(g));
    game_flash_stop2(g);   // 0x301c0
    word(g, 0x21c) = 1;
    word(g, 0x1f9c) = 0;
    word(g, 0x1fbc) = 0;
    prompt_extras_off2(g);
}

s32 to_int(f32 v) { return s32(v); }   // fctiwz
}  // namespace

// @gow2 0003ca7c  GOW1 game_prompt_page_show 0x34164 (GOW1 offsets + 0xa74; lines at +0xb0..+0xb8). The prompt's
// (+0x1f9c) page +0x1fa8 shown; +0x1fac counts the pages. A message of kind 1 or 2 (game_msg_lookup2's third
// character 'H' / 'T') that the game's mask +0x3c0 does not take is closed at once with its event (0x31b50); a kind 1
// one sets the hints flag 0x5761c8. A page of 1..3 lines goes to the MessageTemplate lines and types on (any other
// count closes the prompt); a one-page prompt without a pick-up button (+0x1fbc / +0x1fc0) shows its line count as
// the event (+0x2fc). More pages (or the button) keep the lines from Line2 on; the first page puts up event 3, or with
// the button points its actions at +0x1fbc and, with an argument (+0x1fc4), refreshes the health / magic / third /
// orb meters and turns into the held pick-up info (+0x1fa4 = 8, event +0x1fc8). Argument 4 instead shows the two extra
// hints. A prompt with no text shows "Msg <id>". Untimed prompts (+0x1fb0 <= 0) take the controls; ids 500..599 use
// style 0 (+0xc4) and set the press hint +0x1fec
void game_prompt_page_show2(u8* g) {
    be<u32> first_be = 0, kind_be = 0;
    const s32 n = game_msg_lookup2(s32(word(g, 0x1f9c)), &first_be, &kind_be);
    if (n == 0) {
        char* name = reinterpret_cast<char*>(g_005753f8 + 0xde8);
        word(g, 0x1fac) = 1;
        std::sprintf(name, "Msg %d", s32(word(g, 0x1f9c)));
        word(g, 0xb0) = addr_of(name);
        game_message_type_on2(g, 1, 1);
        word(g, 0x2fc) = 1;
        game_prompts_redraw2(addr_of(g));
        game_hud_off2(g, 1);
        word(g, 0x21c) = 1;
        prompt_extras_off2(g);
    } else {
        const u32 kind = kind_be;
        if (kind != 0 && (kind & u32(word(g, 0x3c0))) == 0) {
            game_prompt_controls2(g, 0);
            game_prompt_event2(g, s32(word(g, 0x1f9c)));
            prompt_down2(g);
            word(g, 0x1fa8) = 0;
            word(g, 0x6c) = 0;
            word(g, 0x1fac) = 0;
            return;
        }
        *reinterpret_cast<be<u32>*>(g_005753f8 + 0xdd0) = kind == 1 ? 1u : 0u;
        s32 pages = 1;
        word(g, 0x1fac) = 1;
        if (n <= 0) {
            prompt_down2(g);
            return;
        }
        const u32 first = first_be;
        s32 lines = 0;
        u32 start = 0;   // the entry (message pointer) of the page's first line
        for (s32 i = 0; i < n; ++i) {
            const u32 entry = first + 4 * u32(i);
            const char* t = ptr<const char>(u32(*ptr<be<u32>>(entry)));
            if (t[0] == '-' && t[1] == '-') {
                ++pages;
                word(g, 0x1fac) = u32(pages);
                continue;
            }
            if (pages == s32(word(g, 0x1fa8)) + 1) {
                if (lines == 0) start = entry;
                ++lines;
            }
        }
        if (u32(lines - 1) > 2) {
            prompt_down2(g);
            return;
        }
        auto line = [start](u32 k) -> u32 { return *ptr<be<u32>>(start + 4 * k); };
        const bool button = u32(word(g, 0x1fbc)) != 0 && u32(word(g, 0x1fc0)) != 0;
        if (pages <= 1 && !button) {
            word(g, 0xb0) = line(0);
            if (lines > 1) word(g, 0xb4) = line(1);
            if (lines > 2) word(g, 0xb8) = line(2);
            game_message_type_on2(g, 1, lines);
            word(g, 0x2fc) = u32(lines);
            game_prompts_redraw2(addr_of(g));
            game_hud_off2(g, 1);   // (lines is 1..3 here; the PS3 code stops the type-on for 0)
            word(g, 0x21c) = 1;
            prompt_extras_off2(g);
        } else {
            if (lines == 1) {
                word(g, 0xb0) = 0;
                word(g, 0xb8) = 0;
                word(g, 0xb4) = line(0);
                if (u32(word(g, 0x1fc4)) == 0 && !button) game_message_type_on2(g, 2, 2);
            } else {
                word(g, 0xb0) = line(0);
                word(g, 0xb4) = line(1);
                word(g, 0xb8) = lines > 2 ? line(2) : 0u;
                if (u32(word(g, 0x1fc4)) == 0 && !button) game_message_type_on2(g, 1, lines);
            }
            if (u32(word(g, 0x1fa8)) == 0) {
                if (!button) {
                    word(g, 0x2fc) = 3;
                    game_prompts_redraw2(addr_of(g));
                    game_hud_off2(g, 1);
                    word(g, 0x21c) = 1;
                    prompt_extras_off2(g);
                } else {
                    game_button_targets_set2(g, word(g, 0x1fc0), word(g, 0x1fbc));
                    if (u32(word(g, 0x1fc4)) != 0) {
                        if (const u32 pl = g_00577968) {
                            const u8* hero = ptr<u8>(u32(*ptr<be<u32>>(pl + 4)));
                            auto meter = [g](u32 off, u32 ev, s32 v) {
                                if (s32(word(g, off)) == v) return;
                                word(g, off) = u32(v);
                                word(g, ev) = 2;
                                game_prompts_redraw2(addr_of(g));
                            };
                            meter(0x14, 0x30c, to_int(f32(*reinterpret_cast<const be<f32>*>(hero + 0x170))));
                            meter(0x18, 0x310, to_int(f32(*reinterpret_cast<const be<f32>*>(g_005775b8 + 0x60))));
                            meter(0x1c, 0x314, to_int(f32(*reinterpret_cast<const be<f32>*>(g_005775b8 + 0x64))));
                            meter(0x234, 0x318, s32(u32(*reinterpret_cast<const be<u32>*>(g_005775b8 + 0x70))));
                        }
                        word(g, 0x1fc8) = u32(word(g, 0x1f9c));
                        word(g, 0x394) = 0;
                        word(g, 0x1f9c) = 0;
                    }
                    word(g, 0x6c) = u32(word(g, 0x1fc4));
                    word(g, 0x324) = 8;
                    word(g, 0x1fa4) = 8;
                    game_prompts_redraw2(addr_of(g));
                    game_hud_off2(g, 1);
                    word(g, 0x1fc4) = 0;
                    goto shown;
                }
            }
        }
    }
    if (u32(word(g, 0x1fc4)) == 4) {
        if (u32(word(g, 0x1ff0)) != 1) {
            word(g, 0x1ff0) = 1;
            word(g, 0x308) = 1;
            game_prompts_redraw2(addr_of(g));
            word(g, 0x1ff8) = 0;
            word(g, 0x1ff4) = 0;
        }
        if (u32(word(g, 0x1ff8)) != 1) {
            word(g, 0x1ff8) = 1;
            word(g, 0x314) = 1;
            game_prompts_redraw2(addr_of(g));
        }
        word(g, 0x1fc4) = 0;
    }
shown:
    word(g, 0x394) = 0;
    word(g, 0x1fec) = 0;
    if (f32(*reinterpret_cast<be<f32>*>(g + 0x1fb0)) > f32(g_005395b8)) {
        *reinterpret_cast<be<f32>*>(g + 0x1fb4) = f32(g_005395b8);
        word(g, 0xc4) = 0;
    } else {
        game_prompt_controls2(g, 1);
        if (u32(word(g, 0x1f9c)) - 500u <= 99u) {
            word(g, 0xc4) = 0;
            word(g, 0x1fec) = 1;
        } else {
            word(g, 0xc4) = 1;
        }
    }
    if (u32(word(g, 0x1fa4)) == 0) word(g, 0x21c) = 0;
}

// @gow2 0003d184  GOW1 game_prompt_show 0x3468c: prompt `prompt` (0: none) put up for `time` s (0: until answered).
// Ids 0x214..0x233 are tutorial prompts shown once (story flag id - 500). A held prompt (+0x1fa4) is let go first.
// `kind` 0x19..0x64 is the message style (+0xc8), any other is kept as the prompt's argument (+0x1fc4, style 0x4b).
// Ids 0x457..0x45a use the flash material of id - 10. The pick-up button (+0x1fbc) is the first level's
// "MAT_FLASHMAT<id>" object's (+0x54 -> +0x44). 0 takes the prompt down
void game_prompt_show2(u8* g, s32 prompt, f32 time, s32 kind) {
    const u32 player = g_00577968;
    if (player != 0 && prompt > 0x213 && prompt <= 0x233) {
        const u32 bit = u32(prompt - 500);
        if (story_flag_test2(ptr<void>(player), bit)) return;
        story_flag_set2(ptr<void>(player), bit);
    }
    word(g, 0x1fb4) = 0;
    if (prompt == 0) {
        prompt_down2(g);
        return;
    }
    if (u32(word(g, 0x1fa4)) != 0) {
        word(g, 0x6c) = 0;
        word(g, 0x1fa4) = 0;
        word(g, 0x324) = 0;
        game_prompts_redraw2(addr_of(g));
    }
    if (u32(kind - 0x19) > 0x4b) {
        word(g, 0x1fc4) = u32(kind);
        word(g, 0xc8) = 0x4b;
    } else {
        word(g, 0xc8) = u32(kind);
        word(g, 0x1fc4) = 0;
    }
    *reinterpret_cast<be<f32>*>(g + 0x1fb0) = time;
    word(g, 0x1fa8) = 0;
    word(g, 0x1f9c) = u32(prompt);
    *reinterpret_cast<be<u32>*>(g_005753f8 + 0xdd0) = 0;
    word(g, 0x1fc8) = 0;
    s32 mat = prompt;
    if (u32(prompt - 0x457) <= 3) mat = prompt - 10;
    word(g, 0x1fbc) = 0;
    char name[0x40];
    std::sprintf(name, "MAT_FLASHMAT%d", mat);   // @lib gow2 00373638 sprintf
    for (u32 i = 0; i < 2; ++i) {
        const u32 lvl = *ptr<be<u32>>(u32(g_0057664c[i]) + 0x14);
        if (!lvl) continue;
        if (const u32 o = engine::level_find(ptr<u8>(lvl), name)) {
            word(g, 0x1fbc) = u32(*ptr<be<u32>>(u32(*ptr<be<u32>>(o + 0x54)) + 0x44));
            break;
        }
    }
    game_prompt_page_show2(g);
}

// @gow2 0003d4d4  GOW1 game_prompts_frame 0x348b4 (GOW1 offsets + 0xa74; the confirm button is pad bit 5 for start
// modes 4 / 5, else 6). A prompt up (+0x1f9c, its event's argument): the six button prompts cleared once
// (+0x1ffc..0x2010 and their vars +0x32c.., the hint vars +0x20..0x34 kept); timed (+0x1fb0 > 0): after that long one
// step (+0x1fa8 of +0x1fac; 0x3ca7c shows the next), the last closes it (a held prompt +0x1fa4 only its vars);
// untimed: a confirm press (with both +0x1fbc / +0x1fc0, else a finished type-on) steps it, the last one closing it
// and posting its event (0x31b50); the press hint +0x1fec shows (+0x2fc = 10) after 2.5 s. With no prompt up a held
// prompt or a choice (+0x1fa0) is closed once +0x394 is set: its event (+0x1fc8, 0x31b50) or 0x3fd posted
void game_prompts_frame2(u8* g) {
    auto F = [g](u32 off) -> be<f32>& { return *reinterpret_cast<be<f32>*>(g + off); };
    const s32 mode = s32(u32(g_00576764));
    const u32 confirm = (mode == 4 || mode == 5) ? 5u : 6u;
    word(g, 0x2020) = 0;
    if (!u32(word(g, 0x1f9c))) {
        if (const u32 choice = word(g, 0x1fa0)) {
            if (!u32(word(g, 0x394))) return;
            game_prompt_controls2(g, 0);
            u32 inst = 0;
            if (const u32 pl = g_00577968) inst = *ptr<be<u32>>(u32(*ptr<be<u32>>(pl + 4)) + 4);
            script_event_post2(0x3fd, word(g, 0x390), choice, 0, inst);
            word(g, 0x344) = 0x3e8;
            game_prompts_redraw2(addr_of(g));
            word(g, 0x1fa0) = 0;
            return;
        }
        if (!u32(word(g, 0x1fa4)) || !u32(word(g, 0x394))) return;
        game_prompt_controls2(g, 0);
        if (const u32 ev = word(g, 0x1fc8)) {
            game_prompt_event2(g, s32(ev));
            word(g, 0x1fc8) = 0;
        }
        word(g, 0x344) = 0x3e8;
        word(g, 0x6c) = 0;
        game_prompts_redraw2(addr_of(g));
        word(g, 0x1fa4) = 0;
        return;
    }
    if (u32(word(g, 0x1ffc)) || u32(word(g, 0x2000)) || u32(word(g, 0x2004))) {
        word(g, 0x2020) = 1;
        for (u32 i = 0; i < 6; ++i) {
            const u32 keep = word(g, 0x20 + 4 * i);
            if (u32(word(g, 0x1ffc + 4 * i))) {
                word(g, 0x1ffc + 4 * i) = 0;
                word(g, 0x32c + 4 * i) = 0;
                game_prompts_redraw2(addr_of(g));
            }
            word(g, 0x20 + 4 * i) = keep;
        }
    }
    const f32 t = f32(F(0x1fb4)) + f32(g_0056baec);
    F(0x1fb4) = t;
    const f32 timeout = F(0x1fb0);
    if (timeout > f32(g_005395b8)) {   // timed
        if (!(t >= timeout)) return;
        const s32 n = s32(u32(word(g, 0x1fa8))) + 1;
        word(g, 0x1fa8) = u32(n);
        if (s32(u32(word(g, 0x1fac))) > n) {
            game_prompt_page_show2(g);
            return;
        }
        if (u32(word(g, 0x1fa4))) {
            word(g, 0x1fa4) = 0;
            word(g, 0x324) = 0;
            word(g, 0x6c) = 0;
            game_prompts_redraw2(addr_of(g));
            game_prompt_controls2(g, 0);
            word(g, 0x1f9c) = 0;
            word(g, 0x21c) = 1;
        } else {
            prompt_close2(g);
        }
        word(g, 0x344) = 0x3e8;
        game_prompts_redraw2(addr_of(g));
        return;
    }
    const u32 held = *reinterpret_cast<const be<u32>*>(g_00822544 + 0x28);   // pad 0: held, held before
    const u32 prev = *reinterpret_cast<const be<u32>*>(g_00822544 + 0x2c);
    if ((((held ^ prev) & ~held) & (1u << confirm)) == 0) {   // the confirm button not released
        if (u32(word(g, 0x1fec)) && t > 2.5f) {   // (the float at 0x539ba0)
            word(g, 0x2fc) = 0xa;
            game_prompts_redraw2(addr_of(g));
            word(g, 0x1fec) = 0;
        }
        return;
    }
    if (!(u32(word(g, 0x1fbc)) && u32(word(g, 0x1fc0))) && engine::flash_type_on_finish() == 0) return;
    if (u32(word(g, 0x1fec))) return;
    const s32 n = s32(u32(word(g, 0x1fa8))) + 1;
    word(g, 0x1fa8) = u32(n);
    if (s32(u32(word(g, 0x1fac))) > n) {
        game_prompt_page_show2(g);
        return;
    }
    const u32 ev = word(g, 0x1f9c);
    if (!u32(word(g, 0x1fa4))) {
        game_prompt_controls2(g, 0);
        word(g, 0x6c) = 0;
        prompt_close2(g);
    }
    word(g, 0x344) = 0x3e8;
    game_prompts_redraw2(addr_of(g));
    game_prompt_event2(g, s32(ev));
    word(g, 0x1f9c) = 0;
}

// @gow2 0003da7c  (the "PS2_" source's vtable slot 4; GOW1 game_frame_begin 0x34cfc) once per video frame, before the
// movies update: the "FFB_BUZZSMALL" rumble kept going while the state is 12 (+0x201c its handle, stopped otherwise),
// the in-game prompts while playing with nothing up (the prompt timer +0x1fb8: at 0 the pickup line fades), the
// move list (state 13), the movie list (state 3, when up) and the upgrades trophy
void game_frame_begin2(u8* g) {
    auto& last = *reinterpret_cast<be<s32>*>(g_005753f8 + 0xdf8);
    const s32 frame = s32(render::g_video.frame);
    if (frame == s32(last)) return;
    last = frame;
    static const char kBuzz[] = "FFB_BUZZSMALL";
    if (u32(word(g, 0x201c))) {
        if (s32(g_00577de8) == 0xc) {
            word(g, 0x201c) = rumble_named_hold2(kBuzz) & 0xff;
        } else {
            rumble_named_play2(kBuzz);
            word(g, 0x201c) = 0;
        }
    }
    if (s32(g_00577de8) == 0xb) {
        if (!u32(g_00577e38) && !u32(g_00577e3c) && !u32(g_00577e44) && !u32(g_00577e2c)) {
            game_prompts_frame2(g);
            auto& t = *reinterpret_cast<be<f32>*>(g + 0x1fb8);
            if (f32(t) > f32(g_005395b8)) {
                const f32 t1 = f32(t) - f32(g_0056baec);
                t = t1;
                if (t1 <= f32(g_005395b8)) game_pickup_line_show2(f32(g_00539648), g, -1);
            }
        }
    } else if (s32(g_00577de8) == 0xd) {
        game_move_list_refresh2(g, 0);
    }
    if (s32(g_00577de8) == 3 && u32(g_00577ce0)) game_movie_list_update2(g, 0);
    if (const u32 pl = g_00577968) {
        if (hero_all_upgraded2(pl)) platform::trophy_unlock(0x1d);
    }
}

// the combo message when the reward has none (0x4c0300: an empty text)
static const char k_no_combo_message2[8] = "";

// @gow2 00031c20  (GOW1 game_hit_counter 0x2dd30) the HUD's hit counter: `mode` (0 off, 1 the hits, 2 the orbs given)
// with the count `value`, the reward `amount` and its message `msg` (0: none) into HitCounter_Event (+0x31c) /
// HitCounter_Value (+0x54) / Combo_Amount (+0x58) / Combo_Message (+0x5c), unless nothing changed; nothing while a
// prompt is up (+0x1f9c..+0x1fa4). Mode 2 shown (0x5753f8 + 0xd10) holds until mode 0 comes.
void game_hit_counter2(u8* g, u32 mode, s32 value, s32 amount, s32 msg) {
    auto gw = [&](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(g + off); };
    if (mode != 0 && (u32(gw(0x1fa4)) != 0 || u32(gw(0x1f9c)) != 0 || u32(gw(0x1fa0)) != 0)) return;
    auto& shown = *reinterpret_cast<be<u32>*>(g_005753f8 + 0xd10);
    bool set = false;
    if (u32(shown) == 2) {
        if (mode != 0) {
            shown = mode;
            return;
        }
        shown = 0u;
    } else {
        shown = mode;
        set = mode == 2;
    }
    if (!set && u32(gw(0x2018)) == mode && s32(u32(gw(0x54))) == value) return;
    gw(0x31c) = mode;
    gw(0x54) = u32(value);
    gw(0x58) = u32(amount);
    gw(0x5c) = addr_of(k_no_combo_message2);
    gw(0x2018) = mode;
    if (msg != 0) {
        be<u32> first = 0;
        if (game_msg_lookup2(msg, &first, nullptr) != 0) gw(0x5c) = u32(*ptr<be<u32>>(u32(first)));
    }
    game_prompts_redraw2(addr_of(g));
}

// @gow2 0003d3d0  (GOW1 game_prompt_drop 0x34798) the in-game prompt and the event prompt (+0x1fa0) taken down: a
// shown hint (+0x1fa4) cleared; an untimed prompt (+0x1f9c, its time +0x1fb0 not above 0) answers its closing event
// to the scripts when `post` and gives the controls back; the prompt hidden; then the type-on stopped (+0x21c set)
void game_prompt_drop2(u8* g, u32 post) {
    if (u32(word(g, 0x1fa4)) != 0) {
        word(g, 0x6c) = 0;
        word(g, 0x1fa4) = 0;
        word(g, 0x324) = 0;
        game_prompts_redraw2(addr_of(g));
    }
    if (const u32 prompt = word(g, 0x1f9c); prompt != 0) {
        if (f32(*reinterpret_cast<be<f32>*>(g + 0x1fb0)) <= 0.0f) {
            if (post) game_prompt_event2(g, s32(prompt));
            game_prompt_controls2(g, 0);
        }
        game_prompt_show2(g, 0, 0.0f, 0);
    }
    if (u32(word(g, 0x1fa0)) != 0) {
        word(g, 0x300) = 0;
        word(g, 0x390) = 1;
        game_prompts_redraw2(addr_of(g));
        word(g, 0x1fa0) = 0;
        word(g, 0x21c) = 1;
    }
    game_flash_stop2(g);   // 0x301c0
    word(g, 0x21c) = 1;
}

}  // namespace gowc::game
