// SuperMedo God of War Collection PC - decompiled GOW1: the game's start-up (0xa42ec), the last subsystem
// main() starts: the game's systems in order, the script object types the levels name, the "DTre" tree, the
// viewport and the game's top-level objects.
#include "gow1/vfs/vfs.h"   // g_vfs.heap (0x6d0954; s74: was an unwritten stub g_006d0954)
#include "gow1/render/view.h"
#include "gow1/game/game_object.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/record_types.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/game/fog.h"
#include "gow1/game/decision_tree.h"
#include "gow1/fx/thing_on_a_spring.h"
#include "gow1/fx/water.h"
#include "gow1/fx/weather.h"
#include "gow1/vfs/variables.h"
#include <cstdio>
#include <cstring>
// B's functions (relinked from their fn_ bridges)
namespace gowc::game {
void game_template_destroy(gowc::vfs::TweakTemplate* t);   // game_templates_b.cpp
void game_template_dtor(gowc::vfs::TweakTemplate* t);   // game_templates_b.cpp
void game_template_free_instance(gowc::vfs::TweakTemplate* t, gowc::vfs::TemplateInstance* i);   // game_templates_b.cpp
}

namespace gowc::engine { struct C4Obj; }
namespace gowc::rope { void scr_rope_skinned_first_run(engine::C4Obj* o); }   // rope.cpp
namespace gowc::game { void scr_lens_flare_first_run(engine::C4Obj* o); }   // lens_flare_b.cpp
namespace gowc::game { void scr_far_clip_first_run(gowc::engine::C4Obj* o); }   // 0x353f64 (B)
extern "C" {
// not decompiled yet
namespace gowc::vfs { void tweak_template_construct(void* obj, const char* name); }
namespace gowc::vfs { void template_add_instance_name(void* obj); }
// the script types' factories

extern gowc::bep<void> g_0053533c;      // the DTre object
extern gowc::be<gowc::u32> g_00563984;
extern gowc::be<gowc::u32> g_00539c38;
extern gowc::be<gowc::u32> g_00563a00;
extern gowc::u8 g_006a0fe4[8];           // a list head {next, prev}
extern gowc::bep<void> g_006a0fec;
extern gowc::be<gowc::u32> g_00539c68;
extern gowc::u8 g_00505718[8];
}
namespace gowc::game {
// game_templates.cpp: every template's slot 0x08 (the same code in each)
void template_instance_drop(vfs::TweakTemplate* t, vfs::TemplateInstance* inst);
}


namespace gowc::engine {
void servers_init();   // server_setup.cpp
}
namespace gowc::engine {
u32 level_take_id(void* level);   // level_sets.cpp
}

namespace gowc::engine { struct C4Obj; }
namespace gowc::game {
void scr_shadow_first_run(engine::C4Obj* o);   // script_objects.cpp 0x357ed8
void scr_sky_first_run(engine::C4Obj* o);        // 0x357fac
void scr_ares_sky_first_run(engine::C4Obj* o);   // 0x3580cc
void scr_ghost_trail_first_run(engine::C4Obj* o);   // ghost_trail_b.cpp 0x3555cc
// (scr_fog_first_run / scr_layered_fog_first_run: gow1/game/fog.h)
// game_view.cpp
struct GameView;
void game_view_construct(GameView* g, render::View* viewport);
// game_start.cpp
void time_scale_init();
void camera_handle_init();
void tu_000b6060_reset();
void frame_register_current(const char* name, void* value);
void page_stack_reset();
void prompts_reset();
// effects_misc.cpp
u32 save_reset();
// ai_scripts.cpp
void script_entities_init();
// behaviours.cpp
void music_player_create();
void music_templates_init();
// level_loader.cpp
void level_system_init();
// game_templates.cpp
void force_feedback_template_init();
void combat_templates_init();
void wad_info_template_init();
void wad_info_group_template_init();
void cloth_template_init();
void sold_template_init();
void ai1_template_init();
void translate_template_init();
void bonus_template_init();
void camera_shake_template_init();
void fog_template_init();
void camera_filter_template_init();
void time_warp_blur_template_init();
void camera_dof_template_init();
void orb_template_init();
void orb_emitter_template_init();
void arrow_template_init();
void arrow_emitter_template_init();
void attachment_template_init();
void balance_meter_template_init();
void mfx_template_init();
void rope_template_init();
}  // namespace gowc::game

namespace gowc::game {

void level_loader_init();   // level_loader.cpp
void player_vars_init(void* stats);   // player_vars.cpp
void globgame_vars_init();            // globgame_vars.cpp
void script_commands_init();          // script_commands.cpp
void blood_spots_vars_init();         // blood_spots.cpp
void balance_geom_type_init();
void creator_type_init();
void enemy1_type_init();
void hero_break_type_init();
void player_type_init();
void animation_init();   // game_systems.cpp
void systems_e06c8();   // game_systems.cpp
void systems_e01b0();   // game_systems.cpp
void systems_dfed8();   // game_systems.cpp
void systems_5056c();   // game_systems.cpp
void handlers_init();   // game_systems.cpp
void systems_2bbcc();   // game_systems.cpp
void save_point_type_init();
struct PlayerStatsTweaks;
extern PlayerStatsTweaks g_player_stats_tweaks;   // effects_misc.cpp

namespace {

// a doubly linked list's link: {next, prev, object}
struct ListLink {
    bep<ListLink> next;   // 0x00
    bep<ListLink> prev;   // 0x04
    bep<void> object;     // 0x08
};

// ---- DTre instances (0x24 bytes): a decision tree at +0x14, shown as the variable "DecisionTree"
struct DtreInstance : vfs::TemplateInstance {
    DecisionTree tree;   // 0x14
};
GOWC_SIZE(DtreInstance, 0x24);

extern const vfs::TemplateInstanceVt k_dtre_instance_vt;
// @gow1 0035a6e8
void dtre_inst_destruct(vfs::TemplateInstance* i) {
    i->vt = &k_dtre_instance_vt;
    decision_tree_destruct(&static_cast<DtreInstance*>(i)->tree);
    vfs::instance_destruct(i);
}
// @gow1 0035a5f4
void dtre_inst_destroy(vfs::TemplateInstance* i) {
    dtre_inst_destruct(i);
    dtre_instance_free(i);
}
const vfs::TemplateInstanceVt k_dtre_instance_vt = {dtre_inst_destruct, dtre_inst_destroy,
    vfs::instance_nothing};   // @gow1 004d2370

// @gow1 0035a5f0
void dtre_dir_changed(vfs::InstanceDir*) {}
// @gow1 0035ab8c
void dtre_dir_destruct(vfs::Object* o) { vfs::instance_dir_destruct(o); }
// @gow1 0035aab0
void dtre_dir_destroy(vfs::Object* o) { vfs::instance_dir_destroy(o); }
const vfs::InstanceDirVt k_dtre_dir_vt = {{dtre_dir_destruct, dtre_dir_destroy, vfs::object_set_name,
    vfs::object_set_hash, vfs::instance_dir_remove_at, vfs::instance_dir_remove, vfs::instance_dir_open,
    vfs::instance_dir_child, vfs::instance_dir_count, vfs::instance_dir_erase_at, vfs::dir_erase_quiet},
    dtre_dir_changed};   // @gow1 004d2338

// @gow1 0035a750  slot 0x10: the instance (its tree empty) in its directory, the tree's variable
// "DecisionTree" (kind 0xb, change handler 0x13bac) in "<path>/<name>"
vfs::TemplateInstance* dtre_make(vfs::TweakTemplate* t, const char* path, const char* name, u32 ref_num) {
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    auto* inst = static_cast<DtreInstance*>(dtre_instance_alloc());
    inst->vt = &k_dtre_instance_vt;
    std::memset(inst->_04, 0, sizeof inst->_04);
    inst->dir_block = nullptr;   // the base instance's +8 / +0xc cleared too (PS3 zeroes +4..+0xc)
    inst->dir_pool = nullptr;
    inst->uses = 0;
    decision_tree_construct(&inst->tree);
    inst->ref_num = u16(ref_num);
    vfs::instance_dir_create(path, name, t, inst, &k_dtre_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    vfs::Var* v = decision_tree_var_alloc();
    vfs::object_construct(v, "DecisionTree", 4);
    v->vt = reinterpret_cast<const vfs::ObjectVt*>(&g_decision_tree_var_vt);
    v->kind = 0;
    v->_10 = 0;
    v->value = &inst->tree;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0xb0000000;
    vfs::add_object(full, v);
    vfs::set_handler(v, decision_tree_changed);
    mem::heap_pop();
    inst->uses = u16(u16(inst->uses) + 1);
    return inst;
}

// @gow1 0035ac38  slot 0x14: an existing instance gets one more use, a directory and a new "DecisionTree"
// variable on its tree (no heap push here)
void dtre_add_dir(vfs::TweakTemplate* t, const char* path, const char* name, vfs::TemplateInstance* i) {
    auto* inst = static_cast<DtreInstance*>(i);
    inst->uses = u16(u16(inst->uses) + 1);
    vfs::instance_dir_create(path, name, t, inst, &k_dtre_dir_vt);
    char full[0x80];
    std::snprintf(full, sizeof full, "%s/%s", path, name);
    vfs::Var* v = decision_tree_var_alloc();
    vfs::object_construct(v, "DecisionTree", 4);
    v->vt = reinterpret_cast<const vfs::ObjectVt*>(&g_decision_tree_var_vt);
    v->kind = 0;
    v->_10 = 0;
    v->value = &inst->tree;
    v->kind = (u32(v->kind) & 0x0fffffff) | 0xb0000000;
    vfs::add_object(full, v);
    vfs::set_handler(v, decision_tree_changed);
}

void dtre_slot_0c(vfs::TweakTemplate*) { vfs::template_slot_nothing(); }
const vfs::TweakTemplateVt k_dtre_vt = {gowc::game::game_template_dtor, gowc::game::game_template_destroy, reinterpret_cast<void (*)(::gowc::vfs::TweakTemplate*)>(::gowc::game::template_instance_drop), dtre_slot_0c,
                                        reinterpret_cast<void (*)(vfs::TweakTemplate*)>(dtre_make), reinterpret_cast<void (*)(vfs::TweakTemplate*)>(dtre_add_dir), reinterpret_cast<void (*)(gowc::vfs::TweakTemplate* t)>(gowc::game::game_template_free_instance)};   // @gow1 004d2310

// the "DTre" tweak template
vfs::TweakTemplate* dtre_create() {
    auto* t = static_cast<vfs::TweakTemplate*>(mem::pool_alloc(vfs::pool_for(0x3c)));
    vfs::tweak_template_construct(t, "DTre");
    t->vt = &k_dtre_vt;
    vfs::template_add_instance_name(t);
    return t;
}

}  // namespace

// @gow1 000a42ec
void game_init() {
    engine::record_types_init();
    engine::servers_init();
    level_loader_init();
    player_vars_init(&g_player_stats_tweaks);
    globgame_vars_init();
    script_commands_init();
    blood_spots_vars_init();
    {
        // each value is read through a data word holding the factory's OPD
        void* frame = engine::current_frame();
        const auto add = [frame](const char* name, void (*factory)()) {
            engine::frame_register(frame, name, bfn<void()>::to_addr(factory));
        };
        add("SCR_Sky", reinterpret_cast<void (*)()>(scr_sky_first_run));
        add("SCR_Fog", reinterpret_cast<void (*)()>(scr_fog_first_run));
        add("SCR_LayeredFog", reinterpret_cast<void (*)()>(scr_layered_fog_first_run));
        add("SCR_AresSky", reinterpret_cast<void (*)()>(scr_ares_sky_first_run));
        add("SCR_FarClip", reinterpret_cast<void (*)()>(gowc::game::scr_far_clip_first_run));
        add("SCR_RopeSkinned", reinterpret_cast<void (*)()>(gowc::rope::scr_rope_skinned_first_run));
        add("SCR_Weather", reinterpret_cast<void (*)()>(fx::scr_weather_first_run));
        add("SCR_LensFlare", reinterpret_cast<void (*)()>(gowc::game::scr_lens_flare_first_run));
        add("SCR_Water", reinterpret_cast<void (*)()>(fx::scr_water_first_run));
        add("SCR_GhostTrail", reinterpret_cast<void (*)()>(scr_ghost_trail_first_run));
        add("SCR_ThingOnASpring", reinterpret_cast<void (*)()>(fx::scr_spring_first_run));
        add("SCR_Shadow", reinterpret_cast<void (*)()>(scr_shadow_first_run));
    }
    animation_init();
    player_type_init();
    enemy1_type_init();
    hero_break_type_init();
    balance_geom_type_init();
    creator_type_init();
    save_point_type_init();
    systems_e06c8();
    systems_e01b0();
    systems_dfed8();
    systems_5056c();
    handlers_init();
    camera_shake_template_init();
    fog_template_init();
    camera_filter_template_init();
    time_warp_blur_template_init();
    camera_dof_template_init();
    orb_template_init();
    orb_emitter_template_init();
    arrow_template_init();
    arrow_emitter_template_init();
    translate_template_init();
    bonus_template_init();
    attachment_template_init();
    balance_meter_template_init();
    systems_2bbcc();
    ai1_template_init();
    mem::heap_push(gowc::vfs::g_vfs.heap.get());
    g_0053533c = dtre_create();
    mem::heap_pop();
    sold_template_init();
    mfx_template_init();
    rope_template_init();
    cloth_template_init();
    wad_info_group_template_init();
    wad_info_template_init();
    combat_templates_init();
    force_feedback_template_init();
    music_templates_init();
    level_system_init();
    time_scale_init();
    camera_handle_init();
    music_player_create();
    script_entities_init();
    tu_000b6060_reset();
    const u32 v = engine::level_take_id(ptr<void>(u32(g_00563984)));
    g_00563a00 = v;
    g_00539c38 = v;

    // the viewport, on the front of the viewport list
    void* viewport = mem::heap_alloc(mem::heap_current(), 0x3b8, 0x10);
    gowc::render::view_construct(viewport);
    auto* link = static_cast<ListLink*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    auto* head = reinterpret_cast<ListLink*>(g_006a0fe4);
    link->object = viewport;
    link->next = nullptr;
    ListLink* first = head->next;
    link->prev = head;
    head->next = link;
    link->next = first;
    first->prev = link;
    frame_register_current("The_Viewport", viewport);

    void* view = mem::alloc(0x28);
    game_view_construct(static_cast<GameView*>(view), static_cast<render::View*>(viewport));
    g_006a0fec = view;
    void* game = mem::alloc(0x15b0);
    game_construct(static_cast<Game*>(game));
    g_game_statics.game = static_cast<Game*>(game);
    g_00539c68 = 0;
    page_stack_reset();
    prompts_reset();
    reinterpret_cast<be<u32>*>(g_00505718)[1] = 1;
    save_reset();
}

}  // namespace gowc::game
