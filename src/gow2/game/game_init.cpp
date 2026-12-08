// SuperMedo God of War Collection PC - decompiled GOW2: game_init (0xb775c), the last step of the subsystems'
// init (GOW1: src/gow1/game/game_init.cpp game_init 0xa42ec). GOW2 registers its script types as descriptors
// (src/gow2/engine/script_types.cpp), builds its class-4 handles from a 0x50-byte definition, and leaves the
// viewport / game object to later functions.
#include <cstring>
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/video.h"
#include "gow2/game/c4_handle2.h"

namespace gowc::engine { struct C4Obj; }
namespace gowc::game {
void scr_shield2(engine::C4Obj* co);   // 0x13a5d4 SCR_Shield (shield_c8.cpp)
void scr_ares_sky_first_run2(engine::C4Obj* o);   // 0x3b6b20 (scr_first_runs2.cpp)
void scr_weather_first_run2(engine::C4Obj* o);   // 0x3b6eac (scr_first_runs2.cpp)
void scr_lens_flare_first_run2(engine::C4Obj* o);   // 0x3b610c (scr_first_runs2.cpp)
void scr_grid_run2(engine::C4Obj* o);   // 0x7165c (reactive2.cpp)
}

namespace gowc::engine { struct C4Obj; }
namespace gowc::rope { void scr_rope_skinned_first_run2(engine::C4Obj* obj); }   // 0x3b663c (rope2.cpp)
namespace gowc::engine {
struct C4Obj;
}

namespace gowc::snd { void sound_mode_init(); }   // gow2/sound/sound_mode.cpp

extern "C" {
// GOW2 globals (not named yet)
extern gowc::u8 g_005436a0[0x70];          // +0x50 a name (filled once from the 0x576790 block), +0x64 set at the end
extern gowc::be<gowc::u32> g_00576790;     // a block with a self-relative offset at +0x408 (a name)
extern gowc::be<gowc::u32> g_005761f4;     // the 0x2024-byte object game_init makes (0x393c8)
extern gowc::be<gowc::u32> g_00576864;     // cleared after the class-4 handle is made

// not decompiled yet (GOW2)



extern gowc::u8 g_00577c30[0x278];          // the game flow's block (+0x79, +0x7a bytes; +0x7c the eight prompt ids)
// the script types' callbacks (GOW2 shapes of the GOW1 first-run functions)


}

namespace gowc::engine {
using C4Fn = void(C4Obj*);
void script_type_register_run(const char* name, C4Fn* run);   // 0x2504f0 (src/gow2/engine/script_types.cpp)
void record_types_init2();    // 0x2b9f70 (src/gow2/engine/record_types.cpp)
void record_type_set(u32 type, void (*loader)(void*, void*));   // 0x2b970c
void servers_init();          // 0x2b66fc (src/gow1/engine/server_setup.cpp, GOWC_PICK)
}

namespace gowc::game {

void scr_break2(engine::C4Obj* obj);   // 0xfe97c (src/gow2/game/break_b178.cpp)
void rumble_handle_first_run2(u8* o);   // 0x3a66b0 (src/gow2/game/rumble2.cpp)
void scr_shadow_first_run2(engine::C4Obj* o);   // 0x3b679c (src/gow2/game/script_objects2.cpp)
void modulate_run2(engine::C4Obj* co);   // 0x11decc (src/gow2/game/modulate2.cpp)
void scr_virtual_wind_c10(engine::C4Obj* co);   // 0x140d90 (src/gow2/game/virtual_wind_c10.cpp)
void scr_sky_first_run2(engine::C4Obj* o);      // 0x3b6a00 (src/gow2/game/script_objects2.cpp)
void scr_far_clip_first_run2(engine::C4Obj* o);   // 0x3b5120 (src/gow2/game/script_objects2.cpp)
void scr_ghost_trail_first_run2(engine::C4Obj* o);   // 0x3b5960 (src/gow2/game/ghost_trail2.cpp)
void game_handles_frame2();   // 0xb7730 (src/gow2/game/game_frame2.cpp)
void game_construct2(void* g);   // 0x393c8 (src/gow2/game/game_object2.cpp)
void game_set_prompt2(void* g, u32 hash);   // 0x2fdd4 (src/gow2/game/game_object2.cpp)

// @gow2 000b3ef4  two bytes of the game flow's block: +0x7a 0, +0x79 -1
void flow_bytes_reset2() {
    g_00577c30[0x7a] = 0;
    g_00577c30[0x79] = 0xff;
}

// @gow2 000b62b4  GOW1 prompts_reset 0xa2f64: the eight prompt ids cleared (0 in GOW2) and no prompt animation
void prompts_reset2() {
    auto* ids = reinterpret_cast<be<u32>*>(g_00577c30 + 0x7c);
    for (int i = 0; i < 8; ++i) ids[i] = 0;
    game_set_prompt2(ptr<void>(u32(g_005761f4)), 0);
}
void level_system_init2();   // 0x41d44 (src/gow2/game/level_system.cpp)
void tmove_init2();          // 0xe4964 (src/gow2/game/tmove2.cpp)
void grapple_points_init2(); // 0x10f5fc (src/gow2/game/game_systems2.cpp)
void c26_root_node_init2();  // 0x2a621c (src/gow2/game/game_systems2.cpp)
void music_player_create2();
void viewport_init2();   // 0xb7654 (src/gow2/game/game_view2.cpp)
void fullscreen_effect_register2();   // 0x10c038 (src/gow2/game/game_systems2.cpp)
void blood_spots_create2();   // 0xd3fc0 (src/gow2/game/blood_spots2.cpp)
void hermes_effects_init2();   // 0x112cd8 (src/gow2/game/game_systems2.cpp)
void music_statics_clear2();   // 0xce12c (src/gow2/game/music2.cpp)
void save_stream_reset2();   // 0xca448 (src/gow2/game/game_systems2.cpp)
void script_entities_init2();   // 0x2db38 (src/gow2/game/script_entities2.cpp)
void follow_init2();   // 0x582f8 (src/gow2/game/game_systems2.cpp)
void player_controls_create2();   // 0x97800 (src/gow2/game/player_controls2.cpp)
void sound_group_init2();   // 0x13ef0c (src/gow2/game/game_systems2.cpp)

// (C4HandleParams / C4HandleDef2: src/gow2/game/c4_handle2.h)

namespace {
const char kDefaultName[0x18] = {};   // 0x4c8f18
}

// @gow2 00250e3c @gow2 00250f1c
void c4_handle_def_init2(C4HandleDef2* d, const C4HandleParams* p, void* cb) {
    d->_04 = 0;
    d->id = 4;
    d->_20 = u16(p->_1e);
    d->_22 = u16(p->_1c);
    d->_42 = u16(p->_20);
    d->_40 = u16(p->_22);
    char name[0x18];
    std::strncpy(name, kDefaultName, 0x18);
    name[0x17] = 0;
    d->_4c = 0;
    std::memcpy(d->name, name, 0x18);
    d->cb = cb;
    d->_24 = 0;
    d->_28 = 0;
    d->_2c = 0;
    d->_34 = 0;
    d->_38 = 0;
    d->_3c = 0;
    d->buf = nullptr;
    d->_48 = 0;
}

// A class-4 handle (flags `f1e`, params +0x1e) running `cb` every frame, made (+0x1c cleared, the definition's buffer
// freed) but not yet activated (the systems' inits inline this: 0xb775c, 0xe4964, 0xc9ec8, 0x582f8, ...)
engine::ObjHdr* c4_handle_create2(u16 f1e, void* cb) {
    C4HandleParams params;
    params.id = 4;
    std::strncpy(params.name, "", 0x18);
    params.name[0x17] = 0;
    params._1e = f1e;
    params._22 = 0;
    params._1c = 0;
    params._20 = 0;
    C4HandleDef2 def;
    c4_handle_def_init2(&def, &params, cb);
    engine::ObjClass* c4 = engine::class_by_type(4);
    engine::ObjHdr* h = c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def));
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(h) + 0x1c) = 0;
    if (def.buf) mem::free_checked(def.buf.get());
    return h;
}

// c4_handle_create2, then activated
engine::ObjHdr* c4_handle_spawn2(u16 f1e, void* cb) {
    engine::ObjHdr* h = c4_handle_create2(f1e, cb);
    engine::ObjClass* m = engine::obj_class_of(h);
    m->vt->activate(m, h);
    return h;
}

// @gow2 000c9ec8  the rumble handle (0x3e8, first run 0x3a66b0), made and activated. Checked against the asm.
void rumble_handle_spawn2() { c4_handle_spawn2(0x3e8, reinterpret_cast<void*>(rumble_handle_first_run2)); }


// the hfsm behaviour types (unit_inits.cpp)
void player_type_register();
void enemy1_type_register();
void hero_break_type_register();
void balance_geom_type_register();
void arrow_emitter_type_register();
void save_point_type_register();
void pegasus_type_register();
void reactive_type_register();
void pegasus_enemy_type_register();
void io_misc_type_register();
void io_tandf_type_register();
void io_csm_type_register();
void breakable_type_register();
void handlers_init2();   // script_vars.cpp
void group_list_init2();
void pendulum_scripts_register();   // camera_scripts.cpp
void camera_sway_register();
void camera_shake_register();

void level_neighbours_record2(void* record, void* payload);   // 0x3fc3c (level_queue2.cpp)

// @gow2 00040078  GOW1 level_loader_init 0x369e4: GOW2 registers only the neighbours record (type 0x12)
void level_loader_init2() { engine::record_type_set(0x12, level_neighbours_record2); }

// @gow2 000b775c
void game_init2() {
    engine::record_types_init2();
    engine::servers_init();
    render::video_arenas_init2();
    snd::sound_mode_init();
    level_loader_init2();
    engine::script_type_register_run("SCR_Sky", scr_sky_first_run2);
    engine::script_type_register_run("SCR_AresSky", game::scr_ares_sky_first_run2);
    engine::script_type_register_run("SCR_FarClip", scr_far_clip_first_run2);
    engine::script_type_register_run("SCR_RopeSkinned", rope::scr_rope_skinned_first_run2);
    engine::script_type_register_run("SCR_Weather", game::scr_weather_first_run2);
    engine::script_type_register_run("SCR_LensFlare", game::scr_lens_flare_first_run2);
    engine::script_type_register_run("SCR_GhostTrail", scr_ghost_trail_first_run2);
    engine::script_type_register_run("SCR_Shadow", scr_shadow_first_run2);
    engine::script_type_register_run("SCR_Break", game::scr_break2);
    engine::script_type_register_run("SCR_Shield", gowc::game::scr_shield2);
    engine::script_type_register_run("SCR_Modulate", modulate_run2);
    engine::script_type_register_run("SCR_Grid", game::scr_grid_run2);
    engine::script_type_register_run("SCR_VirtualWind", scr_virtual_wind_c10);
    pendulum_scripts_register();
    camera_sway_register();
    camera_shake_register();
    player_type_register();
    enemy1_type_register();
    hero_break_type_register();
    balance_geom_type_register();
    arrow_emitter_type_register();
    save_point_type_register();
    pegasus_type_register();
    reactive_type_register();
    pegasus_enemy_type_register();
    io_misc_type_register();
    io_tandf_type_register();
    io_csm_type_register();
    breakable_type_register();
    handlers_init2();
    group_list_init2();
    level_system_init2();   // 0x41d44 (src/gow2/game/level_system.cpp)
    char* name = reinterpret_cast<char*>(g_005436a0 + 0x50);
    if (name[0] == 0) {
        const u32 base = g_00576790;
        const u32 at = base + 0x408;
        const u32 off = *ptr<be<u32>>(at);
        std::strcpy(name, ptr<const char>(off ? off + at : 0));
    }
    tmove_init2();
    grapple_points_init2();
    rumble_handle_spawn2();   // 0xc9ec8
    c26_root_node_init2();
    music_player_create2();   // 0xcc1bc (src/gow2/game/music2.cpp)
    sound_group_init2();   // 0x13ef0c
    player_controls_create2();   // 0x97800
    follow_init2();   // 0x582f8
    script_entities_init2();   // 0x2db38
    save_stream_reset2();   // 0xca448
    music_statics_clear2();   // 0xce12c
    hermes_effects_init2();   // 0x112cd8
    blood_spots_create2();   // 0xd3fc0
    fullscreen_effect_register2();   // 0x10c038
    viewport_init2();   // 0xb7654
    void* o = mem::alloc(0x2024);
    game_construct2(o);   // 0x393c8 (src/gow2/game/game_object2.cpp)
    g_005761f4 = addr_of(o);

    // the class-4 handle running 0xb7730 every frame
    C4HandleParams params;
    params.id = 4;
    std::strncpy(params.name, "", 0x18);
    params.name[0x17] = 0;
    params._1e = 0x500;
    params._22 = 0;
    params._1c = 0;
    params._20 = 0;
    C4HandleDef2 def;
    c4_handle_def_init2(&def, &params, reinterpret_cast<void*>(game_handles_frame2));
    engine::ObjClass* c4 = engine::class_by_type(4);
    engine::ObjHdr* h = c4->vt->create(c4, reinterpret_cast<const engine::ObjDef*>(&def));
    *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(h) + 0x1c) = 0;
    if (def.buf) mem::free_checked(def.buf.get());
    engine::ObjClass* m = engine::obj_class_of(h);
    m->vt->activate(m, h);
    g_00576864 = 0;
    flow_bytes_reset2();   // 0xb3ef4
    prompts_reset2();   // 0xb62b4
    *reinterpret_cast<be<u32>*>(g_005436a0 + 0x64) = 1;
}

}  // namespace gowc::game
