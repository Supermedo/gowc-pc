// SuperMedo God of War Collection PC - GOW2 static initializers, in the order the PS3 runs them.
//
// The PS3 C runtime walks GOW2's .ctors table (0x510004-0x5102a4, 168 entries) from its end to its start
// before main() (crt 0x10354, like GOW1's). Each entry is a source file's _GLOBAL__I function: a 16-byte
// thunk into the file's __static_initialization_and_destruction(1, 0xffff). The thunks equal GOW1's, but
// most bodies are GOW2 code (new or changed), so an entry calls the GOW1 C++ only when its whole code is
// the same ("closed" in work/gow2/pairs.tsv: equal code, constants and callees, and its globals map to
// the same GOW2 globals wherever it is used); the rest are GOW2 placeholders until decompiled.
// The comment names the GOW1 initializer with the same thunk (work/gow2/ctors.tsv).
#include "gow2/boot/boot.h"
#include "engine/mem/heap.h"
#include "sdk/cxxrt.h"
#include "sdk/fios/fios.h"

namespace gowc::assets { void bounds_static_init(); }
namespace gowc::boot { void data_static_init_000ff5e8(); }
namespace gowc::boot { void data_static_init_00116e04(); }
namespace gowc::boot { void data_static_init_00142670(); }
namespace gowc::boot { void data_static_init_0014c3f4(); }
namespace gowc::boot { void data_static_init_001bd8f4(); }
namespace gowc::boot { void data_static_init_001d6d74(); }
namespace gowc::boot { void data_static_init_001fcb04(); }
namespace gowc::boot { void empty_static_init_0018b490(); }
namespace gowc::boot { void empty_static_init_0018f8ec(); }
namespace gowc::boot { void empty_static_init_001a8b40(); }
namespace gowc::boot { void empty_static_init_001d87e4(); }
namespace gowc::boot { void empty_static_init_0021bbbc(); }
namespace gowc::boot { void empty_static_init_00273484(); }
namespace gowc::boot { void empty_static_init_003ed548(); }
namespace gowc::boot { void main_static_init(); }
namespace gowc::engine { void mem_nop(); }
namespace gowc::engine { void rng_static_init(); }
namespace gowc::engine { void stopwatch_static_init(); }
namespace gowc::fx { void spring_nop(); }
namespace gowc::media { void media_state_static_init(); }
namespace gowc::media { void random_vec_static_init(); }
namespace gowc::ps2clock { void static_init(); }
namespace gowc::render { void color_shader_a_static_init(); }
namespace gowc::render { void color_shader_b_static_init(); }
namespace gowc::snd { void job_queue_static_init(); }
namespace gowc::sound { void param_names_static_init(); }
namespace gowc::render { void registry_static_init(); }
namespace gowc::fx { void evaluator_registry_static_init(); }
namespace gowc::core { void platform_name_static_init(); }
namespace gowc::assets { void pool_static_init(); }
namespace gowc::core { void format_string_static_init(); }
namespace gowc::boot { void data_static_init_001dd338(); }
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
namespace gowc::assets { void packages_static_init(); }
namespace gowc::core { void name_slot_static_init(); }
namespace gowc::fx { void evaluators_tail_static_init(); }
namespace gowc::boot { void empty_static_init_00280988(); }
namespace gowc::engine { void zero_vectors_static_init(); }
namespace gowc::render { void entry_static_init(); }
namespace gowc::engine { void scr_cloth_static_init(); }
namespace gowc::game { void weather_static_init2(); }
namespace gowc::game { void lens_flare_static_init2(); }
namespace gowc::game { void far_clip_static_init2(); }
namespace gowc::media { void stream_file_static_init(); }
namespace gowc::boot { void data_static_init_002bab10(); }
namespace gowc::boot { void data_static_init_002b98f4(); }
namespace gowc::boot { void pads_static_init_002b52b8(); }
namespace gowc::boot { void data_static_init_002b2c54(); }
namespace gowc::boot { void data_static_init_002ab1cc(); }
namespace gowc::boot { void data_static_init_002aace8(); }
namespace gowc::boot { void data_static_init_002a688c(); }
namespace gowc::boot { void data_static_init_0028e098(); }
namespace gowc::boot { void data_static_init_0027f648(); }
namespace gowc::boot { void data_static_init_00277674(); }
namespace gowc::boot { void data_static_init_00265d2c(); }
namespace gowc::engine { void camera_def_static_init(); }
namespace gowc::boot { void data_static_init_00252284(); }
namespace gowc::game { void fx_bone_data_static_init(); }
namespace gowc::game { void behaviour_setup_static_init(); }
namespace gowc::render { void render_handles_static_init(); }
namespace gowc::render { void default_shader_static_init(); }
namespace gowc::game { void records_static_init_00142b94(); }
namespace gowc::game { void virtual_wind_static_init(); }
namespace gowc::game { void word_static_init_0013fe24(); }
namespace gowc::game { void shield_static_init(); }
namespace gowc::game { void rope_skinned_static_init(); }
namespace gowc::game { void words_static_init_0012fe6c(); }
namespace gowc::game { void pendulum_static_init(); }
namespace gowc::game { void spline_table_static_init(); }
namespace gowc::game { void modulate_static_init(); }
namespace gowc::game { void byte_table_static_init(); }
namespace gowc::game { void medusa_eye_attack_data_static_init(); }
namespace gowc::game { void records_static_init_00115f08(); }
namespace gowc::game { void object_static_init_001144f4(); }
namespace gowc::game { void list_static_init_001125d8(); }
namespace gowc::game { void records_static_init_0011079c(); }
namespace gowc::game { void grapple_point_static_init(); }
namespace gowc::game { void records_static_init_0010a448(); }
namespace gowc::game { void records_static_init_0010813c(); }
namespace gowc::game { void concussion_instance_data_static_init(); }
namespace gowc::game { void grow_char_instance_data_static_init(); }
namespace gowc::game { void spart_array_static_init(); }
namespace gowc::game { void air_current_static_init(); }
namespace gowc::game { void save_point_static_init(); }
namespace gowc::game { void reactive_static_init(); }
namespace gowc::game { void io_misc_static_init(); }
namespace gowc::game { void player_static_init(); }
namespace gowc::game { void pegasus_enemy_static_init(); }
namespace gowc::game { void pegasus_static_init(); }
namespace gowc::game { void io_tand_f_static_init(); }
namespace gowc::game { void io_csm_static_init(); }
namespace gowc::game { void hero_break_static_init(); }
namespace gowc::game { void enemy1_static_init(); }
namespace gowc::game { void breakable_static_init(); }
namespace gowc::game { void balance_geom_static_init(); }
namespace gowc::game { void arrow_emitter_static_init(); }
namespace gowc::game { void lists_static_init_000f42c4(); }
namespace gowc::game { void validity_disk_static_init(); }
namespace gowc::game { void t_move_static_init(); }
namespace gowc::game { void t_handle_system_static_init(); }
namespace gowc::game { void t_flying_system_static_init(); }
namespace gowc::game { void t_fight_system_static_init(); }
namespace gowc::game { void t_player_effect_system_static_init(); }
namespace gowc::game { void t_chained_static_init(); }
namespace gowc::game { void t_sys_static_init(); }
namespace gowc::game { void t_anim_system_static_init(); }
namespace gowc::game { void objects_static_init_000c9dd0(); }
namespace gowc::game { void odb_effect_static_init(); }
namespace gowc::game { void odb_orb_static_init(); }
namespace gowc::game { void odb_arrow_static_init(); }
namespace gowc::game { void save_files_static_init(); }
namespace gowc::game { void buffer_static_init_000b4680(); }
namespace gowc::game { void handles_static_init_000b3690(); }
namespace gowc::game { void t_iosystem_static_init(); }
namespace gowc::game { void list_static_init_00099008(); }
namespace gowc::game { void block_static_init_0008cc00(); }
namespace gowc::game { void go_passive_ai_static_init(); }
namespace gowc::game { void go_passive_static_init(); }
namespace gowc::game { void go_io_tand_f_static_init(); }
namespace gowc::game { void go_io_csm_static_init(); }
namespace gowc::game { void go_io_static_init(); }
namespace gowc::game { void go_grid_ai_static_init(); }
namespace gowc::game { void vector_static_init_00060a70(); }
namespace gowc::game { void words_static_init_0005afd0(); }
namespace gowc::game { void buffers_static_init_00053c58(); }
namespace gowc::game { void hero_static_init(); }
namespace gowc::game { void fight_static_init(); }
namespace gowc::game { void entities_static_init(); }
namespace gowc::render { void renderer_state_static_init(); }
namespace gowc::render { void color_hashes_static_init(); }
namespace gowc::render { void common_hashes_static_init(); }
namespace gowc::engine { void fieldtest_table_static_init(); }
namespace gowc::game { void ai_functions_static_init2(); }

// not decompiled yet (GOW2)
extern "C" {
}

namespace gowc::boot {

void run_static_initializers() {
    ::gowc::mem::setup_static_init();   // .ctors 005102a0; src/gow2/mem/setup.cpp
    sdk::cxx_runtime_static_init();   // .ctors 0x51029c-0x510290, 0x510284: C++ runtime (locale, eh globals)
    // .ctors 00510298: C++ runtime, done above
    // .ctors 00510294: C++ runtime, done above
    // .ctors 00510290: C++ runtime, done above
    // .ctors 0051028c: C++ runtime (wide standard streams, 0x38ac48), done above
    ::gowc::boot::empty_static_init_003ed548();   // @gow2 003884d4; .ctors 00510288; GOW1 003ed548 boot_empty_static_init_003ed548
    // .ctors 00510284: C++ runtime, done above
    // .ctors 00510280: C++ runtime (standard streams, 0x385e04), done above
    ::gowc::sound::param_names_static_init();   // @gow2 0048ab44; .ctors 0051027c; GOW1 004457c4 sound_param_names_static_init
    ::gowc::xpath::unit140_static_init();   // @gow2 003689c0; .ctors 00510278; GOW1 003184e8 xpath_unit140_static_init
    ::gowc::xpath::unit139_static_init();   // @gow2 003683a0; .ctors 00510274; GOW1 00317ec8 xpath_unit139_static_init
    ::gowc::xpath::unit138_static_init();   // @gow2 00367f18; .ctors 00510270; GOW1 00317a40 xpath_unit138_static_init
    ::gowc::xpath::node_set_static_init();   // @gow2 00367e50; .ctors 0051026c; GOW1 00317978 xpath_node_set_static_init
    ::gowc::xpath::lex_static_init();   // @gow2 00366550; .ctors 00510268; GOW1 00316078 xpath_lex_static_init
    ::gowc::xpath::stream_static_init();   // @gow2 0036527c; .ctors 00510264; GOW1 00314da4 xpath_stream_static_init
    ::gowc::xpath::unit134_static_init();   // @gow2 00362728; .ctors 00510260; GOW1 00311870 xpath_unit134_static_init
    ::gowc::xpath::unit133_static_init();   // @gow2 00362398; .ctors 0051025c; GOW1 003114e0 xpath_unit133_static_init
    ::gowc::xpath::processor_static_init();   // @gow2 0036034c; .ctors 00510258; GOW1 0030f494 xpath_processor_static_init
    ::gowc::xml::tinyxmlparser_static_init();   // @gow2 003583f0; .ctors 00510254; GOW1 00307538 xml_tinyxmlparser_static_init
    ::gowc::xml::tinyxml_static_init();   // @gow2 00351fa4; .ctors 00510250; GOW1 003010ec xml_tinyxml_static_init
    ::gowc::xml::xml_small_static_init();   // @gow2 00345f88; .ctors 0051024c; GOW1 002f50d0 xml_xml_small_static_init
    ::gowc::component::component_static_init();   // @gow2 00343ca0; .ctors 00510248; GOW1 002f2de8 component_component_static_init
    ::gowc::assets::identifiers_b_static_init();   // @gow2 0033c1dc; .ctors 00510244; GOW1 002debfc assets_identifiers_b_static_init
    ::gowc::assets::identifiers_a_static_init();   // @gow2 00338abc; .ctors 00510240; GOW1 002db4dc assets_identifiers_a_static_init
    ::gowc::assets::packages_static_init();   // @gow2 003294b8; .ctors 0051023c; GOW1 002c42e8 assets_packages_static_init
    ::gowc::boot::empty_static_init_00273484();   // @gow2 0032779c; .ctors 00510238; GOW1 00273484 boot_empty_static_init_00273484
    ::gowc::engine::zero_vectors_static_init();   // @gow2 003276b8; .ctors 00510234; GOW1 00272e68 engine_stopwatch_static_init
    ::gowc::render::entry_static_init();   // @gow2 003209c4; .ctors 00510230; GOW1 0021f31c render_entry_static_init
    ::gowc::render::color_shader_b_static_init();   // @gow2 00320388; .ctors 0051022c; GOW1 002155e0 render_color_shader_b_static_init
    fios::static_init();   // .ctors 0x510228-0x510218: the five FIOS units
    ::gowc::boot::empty_static_init_003ed548();   // @gow2 00457818; .ctors 00510214; GOW1 003ed548 boot_empty_static_init_003ed548
    ::gowc::snd::job_queue_static_init();   // @gow2 004550b4; .ctors 00510210; GOW1 003eade4 snd_job_queue_static_init
    ::gowc::engine::scr_cloth_static_init();   // @gow2 002e1e68; .ctors 0051020c; GOW1 001dd338 boot_data_static_init_001dd338
    ::gowc::boot::data_static_init_001dd338();   // @gow2 002d60ac; .ctors 00510208; GOW1 001dd338 boot_data_static_init_001dd338
    ::gowc::boot::empty_static_init_001d87e4();   // @gow2 002d16b8; .ctors 00510204; GOW1 001d87e4 boot_empty_static_init_001d87e4
    ::gowc::boot::data_static_init_001d6d74();   // @gow2 002cff30; .ctors 00510200; GOW1 001d6d74 boot_data_static_init_001d6d74
    ::gowc::media::stream_file_static_init();   // @gow2 002bf59c; .ctors 005101fc; GOW1 001d2450 media_stream_file_static_init
    ::gowc::boot::data_static_init_002bab10();   // @gow2 002bab10; .ctors 005101f8; GOW1 001ceaa0 boot_data_static_init_001ceaa0
    ::gowc::boot::data_static_init_002b98f4();   // @gow2 002b98f4; .ctors 005101f4; GOW1 001ceaa0 boot_data_static_init_001ceaa0
    ::gowc::media::random_vec_static_init();   // @gow2 002b7cb0; .ctors 005101f0; GOW1 001cbe00 media_random_vec_static_init
    // @gow2 002b7170: nothing to do (its code is GOW1 001cb2f8, an empty function); .ctors 005101ec; GOW1 001cb2f8 
    ::gowc::boot::pads_static_init_002b52b8();   // @gow2 002b52b8; .ctors 005101e8; GOW1 001c08e8 media_pads_static_init
    ::gowc::media::media_state_static_init();   // @gow2 002b44dc; .ctors 005101e4; GOW1 001bfb18 media_media_state_static_init
    ::gowc::boot::data_static_init_002b2c54();   // @gow2 002b2c54; .ctors 005101e0; GOW1 001be148 boot_data_static_init_001be148
    ::gowc::boot::data_static_init_001bd8f4();   // @gow2 002b2408; .ctors 005101dc; GOW1 001bd8f4 boot_data_static_init_001bd8f4
    ::gowc::boot::empty_static_init_001a8b40();   // @gow2 002b07cc; .ctors 005101d8; GOW1 001a8b40 boot_empty_static_init_001a8b40
    ::gowc::boot::data_static_init_002ab1cc();   // @gow2 002ab1cc; .ctors 005101d4; GOW1 001b6be4 boot_data_static_init_001b6be4
    ::gowc::boot::data_static_init_002aace8();   // @gow2 002aace8; .ctors 005101d0; GOW1 001b6be4 boot_data_static_init_001b6be4
    ::gowc::boot::data_static_init_002a688c();   // @gow2 002a688c; .ctors 005101cc; GOW1 001b3a3c boot_data_static_init_001b3a3c
    ::gowc::boot::empty_static_init_001a8b40();   // @gow2 0029ee74; .ctors 005101c8; GOW1 001a8b40 boot_empty_static_init_001a8b40
    ::gowc::boot::data_static_init_0028e098();   // @gow2 0028e098; .ctors 005101c4; GOW1 00197704 boot_empty_static_init_00197704
    // @gow2 0028c174: nothing to do (its code is GOW1 00197700, an empty function); .ctors 005101c0; GOW1 00197700 boot_empty_init_and_destruction_00197700
    ::gowc::boot::empty_static_init_0018f8ec();   // @gow2 00285c34; .ctors 005101bc; GOW1 0018f8ec boot_empty_static_init_0018f8ec
    ::gowc::boot::empty_static_init_00280988();   // .ctors 005101b8; src/gow2/boot/empty_static_init.cpp
    ::gowc::boot::data_static_init_0027f648();   // @gow2 0027f648; .ctors 005101b4; GOW1 0018ad78 boot_data_static_init_0018ad78
    ::gowc::boot::data_static_init_00277674();   // @gow2 00277674; .ctors 005101b0; GOW1 00182014 boot_data_static_init_00182014
    ::gowc::boot::data_static_init_00265d2c();   // @gow2 00265d2c; .ctors 005101ac; GOW1 0016fff8 boot_data_static_init_0016fff8
    ::gowc::engine::camera_def_static_init();   // @gow2 0026445c; .ctors 005101a8; GOW1 0016eae0 engine_camera_def_static_init
    ::gowc::engine::rng_static_init();   // @gow2 00264218; .ctors 005101a4; GOW1 0016e854 engine_rng_static_init
    ::gowc::engine::mem_nop();   // @gow2 002628c8; .ctors 005101a0; GOW1 0016ce98 engine_mem_nop
    ::gowc::mem::setup_static_init_late();   // .ctors 0051019c; src/gow2/mem/setup.cpp
    ::gowc::ps2clock::static_init();   // @gow2 0025be14; .ctors 00510198; GOW1 001660e8 ps2clock_static_init
    ::gowc::boot::data_static_init_00252284();   // @gow2 00252284; .ctors 00510194; GOW1 00156470 render_renderer_static_init
    ::gowc::render::renderer_state_static_init();   // @gow2 0024a3c8; .ctors 00510190; GOW1 00156470 render_renderer_static_init
    ::gowc::boot::data_static_init_0014c3f4();   // @gow2 0023ebb4; .ctors 0051018c; GOW1 0014c3f4 boot_data_static_init_0014c3f4
    ::gowc::game::fx_bone_data_static_init();   // @gow2 0023826c; .ctors 00510188; GOW1 00143b34 engine_scr_mirror_static_init
    ::gowc::engine::fieldtest_table_static_init();   // @gow2 002354cc; .ctors 00510184; GOW1 00143b34 engine_scr_mirror_static_init
    ::gowc::boot::data_static_init_00142670();   // @gow2 0023519c; .ctors 00510180; GOW1 00142670 boot_data_static_init_00142670
    ::gowc::boot::main_static_init();   // @gow2 00233a6c; .ctors 0051017c; GOW1 00166920 boot_main_static_init
    // @gow2 00230538: nothing to do (its code is GOW1 0013e4e0, an empty function); .ctors 00510178; GOW1 0013e4e0 
    ::gowc::game::behaviour_setup_static_init();   // @gow2 0022e0ec; .ctors 00510174; GOW1 00142670 boot_data_static_init_00142670
    ::gowc::boot::data_static_init_00116e04();   // @gow2 0020e248; .ctors 00510170; GOW1 00116e04 boot_data_static_init_00116e04
    ::gowc::assets::bounds_static_init();   // @gow2 001f5c48; .ctors 0051016c; GOW1 002d31a8 assets_bounds_static_init
    ::gowc::core::format_string_static_init();   // @gow2 001f2a58; .ctors 00510168; GOW1 002d0200 assets_pool_static_init
    ::gowc::assets::pool_static_init();   // @gow2 001ef2c0; .ctors 00510164; GOW1 002d0200 assets_pool_static_init
    ::gowc::core::name_slot_static_init();   // @gow2 001e83c4; .ctors 00510160; GOW1 002c42e8 assets_packages_static_init
    ::gowc::fx::evaluators_tail_static_init();   // @gow2 001e40b0; .ctors 0051015c; GOW1 002c0ed8 fx_evaluators_tail_static_init
    ::gowc::core::platform_name_static_init();   // @gow2 001dee78; .ctors 00510158; GOW1 002c0ed8 fx_evaluators_tail_static_init
    ::gowc::fx::evaluator_registry_static_init();   // @gow2 001a72b0; .ctors 00510154; GOW1 00286a60 fx_evaluator_registry_static_init
    ::gowc::engine::stopwatch_static_init();   // @gow2 001942e0; .ctors 00510150; GOW1 00272e68 engine_stopwatch_static_init
    ::gowc::boot::data_static_init_000ff5e8();   // @gow2 0018fb50; .ctors 0051014c; GOW1 000ff5e8 boot_data_static_init_000ff5e8
    ::gowc::render::render_handles_static_init();   // @gow2 00182a98; .ctors 00510148; GOW1 002001f8 render_render_handles_static_init
    ::gowc::render::default_shader_static_init();   // @gow2 00180448; .ctors 00510144; GOW1 002155e0 render_color_shader_b_static_init
    ::gowc::render::registry_static_init();   // @gow2 00170e1c; .ctors 00510140; GOW1 0021f11c render_registry_static_init
    ::gowc::boot::empty_static_init_0021bbbc();   // @gow2 0016d8bc; .ctors 0051013c; GOW1 0021bbbc boot_empty_static_init_0021bbbc
    ::gowc::render::color_hashes_static_init();   // @gow2 00167f50; .ctors 00510138; GOW1 00214a30 render_color_shader_a_static_init
    ::gowc::render::common_hashes_static_init();   // @gow2 001651f0; .ctors 00510134; GOW1 0020f770 render_common_params_static_init
    ::gowc::boot::data_static_init_001fcb04();   // @gow2 0015613c; .ctors 00510130; GOW1 001fcb04 boot_data_static_init_001fcb04
    ::gowc::game::records_static_init_00142b94();   // @gow2 00142b94; .ctors 0051012c; GOW1 000f860c boot_data_static_init_000f860c
    ::gowc::game::weather_static_init2();   // @gow2 001411c4; .ctors 00510128; GOW1 000f6d10 boot_data_static_init_000f6d10
    ::gowc::game::virtual_wind_static_init();   // @gow2 00141154; .ctors 00510124; GOW1 000f6d10 boot_data_static_init_000f6d10
    ::gowc::game::word_static_init_0013fe24();   // @gow2 0013fe24; .ctors 00510120; GOW1 000f53c8 game_berserk_blade_static_init
    ::gowc::game::shield_static_init();   // @gow2 00136ce4; .ctors 0051011c; GOW1 000ed974 game_medusa_gaze_static_init
    ::gowc::game::rope_skinned_static_init();   // @gow2 001314f0; .ctors 00510118; GOW1 0007ca40 game_rope_skinned_static_init
    ::gowc::game::words_static_init_0012fe6c();   // @gow2 0012fe6c; .ctors 00510114; GOW1 0007ca40 game_rope_skinned_static_init
    ::gowc::game::pendulum_static_init();   // @gow2 0012ca2c; .ctors 00510110; GOW1 00074864 game_player_stats_static_init
    ::gowc::game::spline_table_static_init();   // @gow2 001220d8; .ctors 0051010c; GOW1 0006dcac game_tandf_static_init
    ::gowc::game::modulate_static_init();   // @gow2 0011e36c; .ctors 00510108; GOW1 0006bd84 game_chest_static_init
    ::gowc::game::byte_table_static_init();   // @gow2 0011cdf8; .ctors 00510104; GOW1 0006bd84 game_chest_static_init
    ::gowc::game::medusa_eye_attack_data_static_init();   // @gow2 0011905c; .ctors 00510100; GOW1 0006393c game_fog_static_init
    ::gowc::game::records_static_init_00115f08();   // @gow2 00115f08; .ctors 005100fc; GOW1 0006375c game_far_clip_static_init
    ::gowc::game::lens_flare_static_init2();   // @gow2 00115494; .ctors 005100f8; GOW1 0005eabc game_aim_joint_static_init
    ::gowc::game::object_static_init_001144f4();   // @gow2 001144f4; .ctors 005100f4; GOW1 0005eabc game_aim_joint_static_init
    ::gowc::game::list_static_init_001125d8();   // @gow2 001125d8; .ctors 005100f0; GOW1 0005daec game_tu_00056834_static_init
    ::gowc::game::records_static_init_0011079c();   // @gow2 0011079c; .ctors 005100ec; GOW1 0005daec game_tu_00056834_static_init
    ::gowc::game::grapple_point_static_init();   // @gow2 0010fa98; .ctors 005100e8; GOW1 0005daec game_tu_00056834_static_init
    ::gowc::game::far_clip_static_init2();   // @gow2 0010bf6c; .ctors 005100e4; GOW1 0006393c game_fog_static_init
    ::gowc::game::records_static_init_0010a448();   // @gow2 0010a448; .ctors 005100e0; GOW1 0006375c game_far_clip_static_init
    ::gowc::game::records_static_init_0010813c();   // @gow2 0010813c; .ctors 005100dc; GOW1 0005eabc game_aim_joint_static_init
    ::gowc::game::concussion_instance_data_static_init();   // @gow2 001048e0; .ctors 005100d8; GOW1 0005daec game_tu_00056834_static_init
    ::gowc::game::grow_char_instance_data_static_init();   // @gow2 001019f4; .ctors 005100d4; GOW1 00056824 game_orbs_static_init
    ::gowc::game::spart_array_static_init();   // @gow2 000fe270; .ctors 005100d0; GOW1 00056824 game_orbs_static_init
    ::gowc::boot::main_static_init();   // @gow2 000fbea4; .ctors 005100cc; GOW1 00166920 boot_main_static_init
    ::gowc::game::air_current_static_init();   // @gow2 000fb864; .ctors 005100c8; GOW1 00056824 game_orbs_static_init
    ::gowc::game::save_point_static_init();   // @gow2 000fb798; .ctors 005100c4; GOW1 00056824 game_orbs_static_init
    ::gowc::game::reactive_static_init();   // @gow2 000fb354; .ctors 005100c0; GOW1 00056824 game_orbs_static_init
    ::gowc::game::io_misc_static_init();   // @gow2 000fae04; .ctors 005100bc; GOW1 00056824 game_orbs_static_init
    ::gowc::game::player_static_init();   // @gow2 000fa938; .ctors 005100b8; GOW1 00056824 game_orbs_static_init
    ::gowc::game::pegasus_enemy_static_init();   // @gow2 000fa2b8; .ctors 005100b4; GOW1 00056824 game_orbs_static_init
    ::gowc::game::pegasus_static_init();   // @gow2 000f9ce8; .ctors 005100b0; GOW1 0004e8e4 game_tu_00046d6c_static_init
    ::gowc::game::io_tand_f_static_init();   // @gow2 000f99a4; .ctors 005100ac; GOW1 0004e8e4 game_tu_00046d6c_static_init
    ::gowc::game::io_csm_static_init();   // @gow2 000f94d8; .ctors 005100a8; GOW1 0004e8e4 game_tu_00046d6c_static_init
    ::gowc::game::hero_break_static_init();   // @gow2 000f900c; .ctors 005100a4; GOW1 0004e8e4 game_tu_00046d6c_static_init
    ::gowc::game::enemy1_static_init();   // @gow2 000f8764; .ctors 005100a0; GOW1 0004e8e4 game_tu_00046d6c_static_init
    ::gowc::game::breakable_static_init();   // @gow2 000f8238; .ctors 0051009c; GOW1 0004e8e4 game_tu_00046d6c_static_init
    ::gowc::game::balance_geom_static_init();   // @gow2 000f7ea4; .ctors 00510098; GOW1 000deee8 game_balance_geom_static_init
    ::gowc::game::arrow_emitter_static_init();   // @gow2 000f79c8; .ctors 00510094; GOW1 000deee8 game_balance_geom_static_init
    ::gowc::game::lists_static_init_000f42c4();   // @gow2 000f42c4; .ctors 00510090; GOW1 000db994 game_tu_000d906c_static_init
    ::gowc::game::validity_disk_static_init();   // @gow2 000f18a4; .ctors 0051008c; GOW1 000d905c game_combat_file_static_init
    ::gowc::game::t_move_static_init();   // @gow2 000e5234; .ctors 00510088; GOW1 000ca224 game_weapon_attachment_static_init
    ::gowc::game::t_handle_system_static_init();   // @gow2 000e2ad0; .ctors 00510084; GOW1 000ca224 game_weapon_attachment_static_init
    ::gowc::game::t_flying_system_static_init();   // @gow2 000e1e88; .ctors 00510080; GOW1 000ca224 game_weapon_attachment_static_init
    ::gowc::game::t_fight_system_static_init();   // @gow2 000e1ca8; .ctors 0051007c; GOW1 000ca224 game_weapon_attachment_static_init
    ::gowc::game::t_player_effect_system_static_init();   // @gow2 000dee80; .ctors 00510078; GOW1 000ca224 game_weapon_attachment_static_init
    ::gowc::game::t_chained_static_init();   // @gow2 000d5314; .ctors 00510074; GOW1 000bd2c8 game_music_playlist_static_init
    ::gowc::game::t_sys_static_init();   // @gow2 000d1978; .ctors 00510070; GOW1 000bd2c8 game_music_playlist_static_init
    ::gowc::game::t_anim_system_static_init();   // @gow2 000cf4ec; .ctors 0051006c; GOW1 000bd2c8 game_music_playlist_static_init
    ::gowc::game::objects_static_init_000c9dd0();   // @gow2 000c9dd0; .ctors 00510068; GOW1 000b53f4 game_force_feedback_pool_static_init
    ::gowc::game::odb_effect_static_init();   // @gow2 000c6fe4; .ctors 00510064; GOW1 000b53f4 game_force_feedback_pool_static_init
    ::gowc::game::odb_orb_static_init();   // @gow2 000c4138; .ctors 00510060; GOW1 000af780 game_arrows_static_init
    ::gowc::game::odb_arrow_static_init();   // @gow2 000bd09c; .ctors 0051005c; GOW1 000a90f4 game_save_files_static_init
    ::gowc::game::save_files_static_init();   // @gow2 000bb9b0; .ctors 00510058; GOW1 000a6ce0 game_sky_static_init
    ::gowc::game::buffer_static_init_000b4680();   // @gow2 000b4680; .ctors 00510054; GOW1 0009db60 game_weather_static_init
    ::gowc::game::handles_static_init_000b3690();   // @gow2 000b3690; .ctors 00510050; GOW1 0009db60 game_weather_static_init
    ::gowc::fx::spring_nop();   // @gow2 000ac4c4; .ctors 0051004c; GOW1 00099d6c fx_spring_nop
    // @gow2 000a994c: nothing to do (its code is GOW1 00099b10, an empty function); .ctors 00510048; GOW1 00099b10 render_texture_set_visit
    ::gowc::game::t_iosystem_static_init();   // @gow2 0009c98c; .ctors 00510044; GOW1 0008c76c game_springs_static_init
    ::gowc::game::list_static_init_00099008();   // @gow2 00099008; .ctors 00510040; GOW1 0008c76c game_springs_static_init
    ::gowc::game::block_static_init_0008cc00();   // @gow2 0008cc00; .ctors 0051003c; GOW1 00070a74 game_lens_flare_static_init
    ::gowc::game::go_passive_ai_static_init();   // @gow2 00081500; .ctors 00510038; GOW1 0005eabc game_aim_joint_static_init
    ::gowc::game::go_passive_static_init();   // @gow2 0007c134; .ctors 00510034; GOW1 0005daec game_tu_00056834_static_init
    ::gowc::game::go_io_tand_f_static_init();   // @gow2 00079734; .ctors 00510030; GOW1 00056824 game_orbs_static_init
    ::gowc::game::go_io_csm_static_init();   // @gow2 00078db8; .ctors 0051002c; GOW1 00056824 game_orbs_static_init
    ::gowc::game::go_io_static_init();   // @gow2 00073dc0; .ctors 00510028; GOW1 00056824 game_orbs_static_init
    ::gowc::game::go_grid_ai_static_init();   // @gow2 00071b58; .ctors 00510024; GOW1 0004e8e4 game_tu_00046d6c_static_init
    ::gowc::game::vector_static_init_00060a70();   // @gow2 00060a70; .ctors 00510020; GOW1 0005daec game_tu_00056834_static_init
    ::gowc::game::words_static_init_0005afd0();   // @gow2 0005afd0; .ctors 0051001c; GOW1 00056824 game_orbs_static_init
    ::gowc::game::buffers_static_init_00053c58();   // @gow2 00053c58; .ctors 00510018; GOW1 0004e8e4 game_tu_00046d6c_static_init
    ::gowc::game::hero_static_init();   // @gow2 00046d44; .ctors 00510014; GOW1 00046c1c game_viewport_static_init
    ::gowc::game::fight_static_init();   // @gow2 0002f3a8; .ctors 00510010; GOW1 0003a784 game_hero_static_init
    ::gowc::game::entities_static_init();   // @gow2 0001ae58; .ctors 0051000c; GOW1 0001b564 game_script_entities_static_init
    ::gowc::game::ai_functions_static_init2();   // @gow2 00013474; .ctors 00510008; GOW1 00014420 game_ai_functions_static_init
    ::gowc::boot::main_static_init();   // @gow2 000108ac; .ctors 00510004; GOW1 00166920 boot_main_static_init
}

}  // namespace gowc::boot
