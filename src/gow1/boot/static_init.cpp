// SuperMedo God of War Collection PC - GOW1 static initializers, in the order the PS3 runs them.
//
// The PS3 C runtime walks the .ctors table (0x4d0004-0x4d0260) from its end to its start before main();
// each entry is one source file's _GLOBAL__I_ function. The port calls them explicitly in that order
// instead of relying on C++ global constructors, whose order across files is unspecified.
#include "gow1/boot/boot.h"
#include "sdk/fios/fios.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/util_rng.h"
#include "gow1/core/ps2clock.h"
#include "gow1/mem/heap.h"
#include "gow1/sound/param_names.h"
#include "sdk/cxxrt.h"

// not decompiled yet
namespace gowc::xpath { void unit140_static_init(); }
namespace gowc::xpath { void unit139_static_init(); }
namespace gowc::xpath { void unit138_static_init(); }
namespace gowc::xpath { void node_set_static_init(); }
namespace gowc::xpath { void lex_static_init(); }
namespace gowc::xpath { void stream_static_init(); }
namespace gowc::xpath { void unit134_static_init(); }
namespace gowc::xpath { void unit133_static_init(); }
namespace gowc::xpath { void processor_static_init(); }
namespace gowc::xml { void tinyxmlparser_static_init(); }
namespace gowc::xml { void tinyxml_static_init(); }
namespace gowc::xml { void xml_small_static_init(); }
namespace gowc::component { void component_static_init(); }
namespace gowc::assets { void identifiers_b_static_init(); }
namespace gowc::assets { void identifiers_a_static_init(); }
namespace gowc::assets { void bounds_static_init(); }
namespace gowc::assets { void pool_static_init(); }
namespace gowc::assets { void packages_static_init(); }
namespace gowc::fx { void evaluators_tail_static_init(); }
namespace gowc::fx { void evaluator_registry_static_init(); }
namespace gowc::boot { void empty_static_init_00273484(); }
namespace gowc::engine { void stopwatch_static_init(); }
namespace gowc::engine { void zero_vectors_static_init(); }
namespace gowc::boot { void empty_static_init_003ed548(); }
namespace gowc::snd { void job_queue_static_init(); }
namespace gowc::render { void entry_static_init(); }
namespace gowc::render { void registry_static_init(); }
namespace gowc::boot { void empty_static_init_0021bbbc(); }
namespace gowc::render { void color_shader_b_static_init(); }
namespace gowc::render { void color_shader_a_static_init(); }
namespace gowc::render { void default_shader_static_init(); }
namespace gowc::render { void common_params_static_init(); }
namespace gowc::render { void render_handles_static_init(); }
namespace gowc::boot { void data_static_init_001fcb04(); }
namespace gowc::boot { void data_static_init_001ef890(); }
namespace gowc::boot { void data_static_init_001dd338(); }
namespace gowc::boot { void empty_static_init_001d87e4(); }
namespace gowc::boot { void data_static_init_001d6d74(); }
namespace gowc::engine { void fieldtest_static_init(); }
namespace gowc::media { void stream_file_static_init(); }
namespace gowc::boot { void data_static_init_001ceaa0(); }
namespace gowc::media { void random_vec_static_init(); }
namespace gowc::boot { void empty_static_init_001cb300(); }
namespace gowc::media { void pads_static_init(); }
namespace gowc::media { void media_state_static_init(); }
namespace gowc::boot { void data_static_init_001be148(); }
namespace gowc::boot { void data_static_init_001bd8f4(); }
namespace gowc::boot { void data_static_init_001b6be4(); }
namespace gowc::boot { void data_static_init_001b3a3c(); }
namespace gowc::boot { void data_static_init_001aef7c(); }
namespace gowc::boot { void empty_static_init_001a8b40(); }
namespace gowc::boot { void empty_static_init_00197704(); }
namespace gowc::boot { void empty_static_init_0018f8ec(); }
namespace gowc::boot { void empty_static_init_0018b490(); }
namespace gowc::boot { void data_static_init_0018ad78(); }
namespace gowc::boot { void data_static_init_00182014(); }
namespace gowc::boot { void empty_static_init_00171f54(); }
namespace gowc::boot { void data_static_init_0016fff8(); }
namespace gowc::engine { void mem_static_init_empty(); }
namespace gowc::render { void renderer_static_init(); }
namespace gowc::boot { void data_static_init_0014c3f4(); }
namespace gowc::engine { void scr_mirror_static_init(); }
namespace gowc::boot { void data_static_init_00142670(); }
namespace gowc::boot { void empty_static_init_0013e4e4(); }
namespace gowc::engine { void scr_cloth_static_init(); }
namespace gowc::boot { void data_static_init_00116e04(); }
namespace gowc::core { void format_string_static_init(); }
namespace gowc::core { void name_slot_static_init(); }
namespace gowc::core { void platform_name_static_init(); }
namespace gowc::boot { void data_static_init_000ff5e8(); }
namespace gowc::boot { void data_static_init_000fa63c(); }
namespace gowc::boot { void data_static_init_000f860c(); }
namespace gowc::boot { void data_static_init_000f6d10(); }
namespace gowc::game { void berserk_blade_static_init(); }
namespace gowc::game { void magic_static_init(); }
namespace gowc::game { void medusa_gaze_static_init(); }
namespace gowc::game { void sub_track_static_init(); }
namespace gowc::game { void timed_press_static_init(); }
namespace gowc::game { void concussion_static_init(); }
namespace gowc::game { void grow_adult_static_init(); }
namespace gowc::game { void balance_meter_static_init(); }
namespace gowc::game { void regen_bar_static_init(); }
namespace gowc::game { void archer_shoot_static_init(); }
namespace gowc::game { void save_point_static_init(); }
namespace gowc::game { void push_pull_static_init(); }
namespace gowc::game { void player_hfsm_static_init(); }
namespace gowc::game { void io_tandf_static_init(); }
namespace gowc::game { void io_csm_static_init(); }
namespace gowc::game { void hero_break_static_init(); }
namespace gowc::game { void enemy1_static_init(); }
namespace gowc::game { void creator_static_init(); }
namespace gowc::game { void breakable_static_init(); }
namespace gowc::game { void balance_geom_static_init(); }
namespace gowc::game { void pandora_static_init(); }
namespace gowc::game { void tu_000d906c_static_init(); }
namespace gowc::game { void combat_file_static_init(); }
namespace gowc::game { void weapon_attachment_static_init(); }
namespace gowc::game { void music_playlist_static_init(); }
namespace gowc::game { void tu_000b71f8_static_init(); }
namespace gowc::game { void force_feedback_static_init(); }
namespace gowc::game { void force_feedback_pool_static_init(); }
namespace gowc::game { void arrows_static_init(); }
namespace gowc::game { void tu_000a9104_static_init(); }
namespace gowc::game { void save_files_static_init(); }
namespace gowc::game { void sky_static_init(); }
namespace gowc::game { void legal_screen_static_init(); }
namespace gowc::game { void weather_static_init(); }
namespace gowc::game { void water_static_init(); }
namespace gowc::game { void tu_00092efc_static_init(); }
namespace gowc::game { void tu_00090764_static_init(); }
namespace gowc::game { void bmi_static_init(); }
namespace gowc::game { void springs_static_init(); }
namespace gowc::game { void rope_skinned_static_init(); }
namespace gowc::game { void player_stats_static_init(); }
namespace gowc::game { void lens_flare_static_init(); }
namespace gowc::game { void windup_static_init(); }
namespace gowc::game { void tandf_static_init(); }
namespace gowc::game { void chest_static_init(); }
namespace gowc::game { void fog_static_init(); }
namespace gowc::game { void far_clip_static_init(); }
namespace gowc::game { void aim_joint_static_init(); }
namespace gowc::game { void tu_00056834_static_init(); }
namespace gowc::game { void orbs_static_init(); }
namespace gowc::game { void tu_00046d6c_static_init(); }
namespace gowc::game { void tu_00046c2c_static_init(); }
namespace gowc::game { void viewport_static_init(); }
namespace gowc::game { void hero_static_init(); }
namespace gowc::game { void script_entities_static_init(); }
namespace gowc::game { void ai_functions_static_init(); }
namespace gowc::game { void anim_navigation_static_init(); }
namespace gowc::game { void decision_tree_static_init(); }
namespace gowc::game { void soldier_template_static_init(); }

namespace gowc::boot {

void run_static_initializers() {
    mem::setup_static_init();
    sdk::cxx_runtime_static_init();   // Dinkumware locale/streams, libsupc++ (nothing to do on PC)
    sound::param_names_static_init();
    ::gowc::xpath::unit140_static_init();
    ::gowc::xpath::unit139_static_init();
    ::gowc::xpath::unit138_static_init();
    ::gowc::xpath::node_set_static_init();
    ::gowc::xpath::lex_static_init();
    ::gowc::xpath::stream_static_init();
    ::gowc::xpath::unit134_static_init();
    ::gowc::xpath::unit133_static_init();
    ::gowc::xpath::processor_static_init();
    ::gowc::xml::tinyxmlparser_static_init();
    ::gowc::xml::tinyxml_static_init();
    ::gowc::xml::xml_small_static_init();
    ::gowc::component::component_static_init();
    ::gowc::assets::identifiers_b_static_init();
    ::gowc::assets::identifiers_a_static_init();
    ::gowc::assets::bounds_static_init();
    ::gowc::assets::pool_static_init();
    ::gowc::assets::packages_static_init();
    ::gowc::fx::evaluators_tail_static_init();
    ::gowc::fx::evaluator_registry_static_init();
    ::gowc::boot::empty_static_init_00273484();
    ::gowc::engine::stopwatch_static_init();
    ::gowc::engine::zero_vectors_static_init();
    ::gowc::fios::static_init();   // FIOS units 0x25903c 0x2559c0 0x24da64 0x24ac70 0x248e4c
    ::gowc::boot::empty_static_init_003ed548();
    ::gowc::snd::job_queue_static_init();
    ::gowc::render::entry_static_init();
    ::gowc::render::registry_static_init();
    ::gowc::boot::empty_static_init_0021bbbc();
    ::gowc::render::color_shader_b_static_init();
    ::gowc::render::color_shader_a_static_init();
    ::gowc::render::default_shader_static_init();
    ::gowc::render::common_params_static_init();
    ::gowc::render::render_handles_static_init();
    ::gowc::boot::data_static_init_001fcb04();
    ::gowc::boot::data_static_init_001ef890();
    ::gowc::boot::data_static_init_001dd338();
    ::gowc::boot::empty_static_init_001d87e4();
    ::gowc::boot::data_static_init_001d6d74();
    ::gowc::engine::fieldtest_static_init();
    ::gowc::media::stream_file_static_init();
    ::gowc::boot::data_static_init_001ceaa0();
    ::gowc::media::random_vec_static_init();
    ::gowc::boot::empty_static_init_001cb300();
    ::gowc::media::pads_static_init();
    ::gowc::media::media_state_static_init();
    ::gowc::boot::data_static_init_001be148();
    ::gowc::boot::data_static_init_001bd8f4();
    ::gowc::boot::data_static_init_001b6be4();
    ::gowc::boot::data_static_init_001b3a3c();
    ::gowc::boot::data_static_init_001aef7c();
    ::gowc::boot::empty_static_init_001a8b40();
    ::gowc::boot::empty_static_init_00197704();
    ::gowc::boot::empty_static_init_0018f8ec();
    ::gowc::boot::empty_static_init_0018b490();
    ::gowc::boot::data_static_init_0018ad78();
    ::gowc::boot::data_static_init_00182014();
    ::gowc::boot::empty_static_init_00171f54();
    ::gowc::boot::data_static_init_0016fff8();
    ::gowc::engine::camera_def_static_init();
    ::gowc::engine::rng_static_init();
    ::gowc::engine::mem_static_init_empty();
    main_static_init();
    mem::setup_static_init_late();
    ps2clock::static_init();
    ::gowc::render::renderer_static_init();
    ::gowc::boot::data_static_init_0014c3f4();
    ::gowc::engine::scr_mirror_static_init();
    ::gowc::boot::data_static_init_00142670();
    ::gowc::boot::empty_static_init_0013e4e4();
    ::gowc::engine::scr_cloth_static_init();
    ::gowc::boot::data_static_init_00116e04();
    ::gowc::core::format_string_static_init();
    ::gowc::core::name_slot_static_init();
    ::gowc::core::platform_name_static_init();
    ::gowc::boot::data_static_init_000ff5e8();
    ::gowc::boot::data_static_init_000fa63c();
    ::gowc::boot::data_static_init_000f860c();
    ::gowc::boot::data_static_init_000f6d10();
    game::berserk_blade_static_init();
    ::gowc::game::magic_static_init();
    game::medusa_gaze_static_init();
    game::sub_track_static_init();
    ::gowc::game::timed_press_static_init();
    game::concussion_static_init();
    ::gowc::game::grow_adult_static_init();
    ::gowc::game::balance_meter_static_init();
    ::gowc::game::regen_bar_static_init();
    ::gowc::game::archer_shoot_static_init();
    ::gowc::game::save_point_static_init();
    ::gowc::game::push_pull_static_init();
    ::gowc::game::player_hfsm_static_init();
    ::gowc::game::io_tandf_static_init();
    ::gowc::game::io_csm_static_init();
    ::gowc::game::hero_break_static_init();
    ::gowc::game::enemy1_static_init();
    ::gowc::game::creator_static_init();
    ::gowc::game::breakable_static_init();
    ::gowc::game::balance_geom_static_init();
    game::pandora_static_init();
    game::tu_000d906c_static_init();
    game::combat_file_static_init();
    game::weapon_attachment_static_init();
    ::gowc::game::music_playlist_static_init();
    game::tu_000b71f8_static_init();
    ::gowc::game::force_feedback_static_init();
    ::gowc::game::force_feedback_pool_static_init();
    ::gowc::game::arrows_static_init();
    ::gowc::game::tu_000a9104_static_init();
    ::gowc::game::save_files_static_init();
    ::gowc::game::sky_static_init();
    ::gowc::game::legal_screen_static_init();
    ::gowc::game::weather_static_init();
    ::gowc::game::water_static_init();
    ::gowc::game::tu_00092efc_static_init();
    ::gowc::game::tu_00090764_static_init();
    ::gowc::game::bmi_static_init();
    ::gowc::game::springs_static_init();
    ::gowc::game::rope_skinned_static_init();
    ::gowc::game::player_stats_static_init();
    ::gowc::game::lens_flare_static_init();
    ::gowc::game::windup_static_init();
    ::gowc::game::tandf_static_init();
    ::gowc::game::chest_static_init();
    ::gowc::game::fog_static_init();
    ::gowc::game::far_clip_static_init();
    ::gowc::game::aim_joint_static_init();
    ::gowc::game::tu_00056834_static_init();
    ::gowc::game::orbs_static_init();
    ::gowc::game::tu_00046d6c_static_init();
    ::gowc::game::tu_00046c2c_static_init();
    ::gowc::game::viewport_static_init();
    ::gowc::game::hero_static_init();
    ::gowc::game::script_entities_static_init();
    ::gowc::game::ai_functions_static_init();
    ::gowc::game::anim_navigation_static_init();
    ::gowc::game::decision_tree_static_init();
    ::gowc::game::soldier_template_static_init();
}

}  // namespace gowc::boot
