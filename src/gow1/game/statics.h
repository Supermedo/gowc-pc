// SuperMedo God of War Collection PC - decompiled GOW1: the static initializers/terminators of the game
// code (0x10000-0x156480, packages P00-P16) and the small shared pieces they use.
//
// Each source file of the game code has one _GLOBAL__I_ entry in .ctors (and some a _GLOBAL__D_ entry in
// .dtors). They are declared here by file topic; the files are grouped per package:
//   ai_scripts.cpp (P00)  hero_viewport.cpp (P01-P02)  effects_misc.cpp (P03-P08)
//   behaviours.cpp (P09-P11, HFSM behaviour types)  powers_files.cpp (P12-P13)  debug_trails.cpp (P14-P15)
// Most game classes keep a lazily created mem::Pool per class ("no pool yet" = 0 from a tiny per-file
// function the compiler kept out of line); the static initializers set those pool pointers.
#pragma once
#include "gowc/types.h"
#include "gow1/mem/heap.h"

namespace gowc::game {

// Intrusive circular doubly linked list head (std::list sentinel / engine lists): empty = points to itself.
struct ListHead {
    bep<ListHead> next;   // +0x00
    bep<ListHead> prev;   // +0x04
};
GOWC_SIZE(ListHead, 8);
inline void init(ListHead* h) {
    h->prev = h;
    h->next = h;
}

// std::list<T> whose 12-byte nodes {next, prev, value} come from the boot pool mem::g_heaps.pool_12:
// clear() as inlined into the destroy paths.
void list12_clear(ListHead* head);

// ---- P00: AI templates, decision trees, script entities
void soldier_template_static_init();         // 0x1069c
void decision_tree_static_init();            // 0x11cf0
void decision_tree_static_term();            // 0x11ce0
void anim_navigation_static_init();          // 0x11eac
void ai_functions_static_init();             // 0x14420
void script_entities_static_init();          // 0x1b564

// ---- P01-P02: hero, viewport
void hero_static_init();                     // 0x3a784
void hero_static_term();                     // 0x3a774
void viewport_static_init();                 // 0x46c1c
void viewport_static_term();                 // 0x46c0c
void tu_00046c2c_static_init();              // 0x46d68
void tu_00046d6c_static_init();              // 0x4e8e4

// ---- P03-P08
void orbs_static_init();                     // 0x56824
void tu_00056834_static_init();              // 0x5daec
void aim_joint_static_init();                // 0x5eabc
void far_clip_static_init();                 // 0x6375c
void fog_static_init();                      // 0x6393c
void chest_static_init();                    // 0x6bd84 chest.cpp
void tandf_static_init();                    // 0x6dcac
void windup_static_init();                   // 0x70254
void lens_flare_static_init();               // 0x70a74
void player_stats_static_init();             // 0x74864
void rope_skinned_static_init();             // 0x7ca40
void springs_static_init();                  // 0x8c76c
void bmi_static_init();                      // 0x90760
void tu_00090764_static_init();              // 0x92ef8
void tu_00092efc_static_init();              // 0x99b74
void water_static_init();                    // 0x9ac28
void weather_static_init();                  // 0x9db60
void legal_screen_static_init();             // 0xa2adc
void sky_static_init();                      // 0xa6ce0
void save_files_static_init();               // 0xa90f4
void tu_000a9104_static_init();              // 0xaa1c0
void arrows_static_init();                   // 0xaf780
void force_feedback_pool_static_init();               // 0xb53f4
void force_feedback_static_init();           // 0xb71e8

// ---- P09-P11: music, weapons, combat files, HFSM behaviours, magic
void tu_000b71f8_static_init();              // 0xb86a4
void music_playlist_static_init();           // 0xbd2c8
void weapon_attachment_static_init();        // 0xca224
void combat_file_static_init();              // 0xd905c
void combat_file_static_term();              // 0xd904c
void tu_000d906c_static_init();              // 0xdb994
void pandora_static_init();                  // 0xddf10
void balance_geom_static_init();             // 0xdeee8
void breakable_static_init();                // 0xdf208
void creator_static_init();                  // 0xdf3e4
void enemy1_static_init();                   // 0xdf538
void hero_break_static_init();               // 0xdfc3c
void io_csm_static_init();                   // 0xdfda4
void io_tandf_static_init();                 // 0xe007c
void player_hfsm_static_init();              // 0xe0348
void push_pull_static_init();                // 0xe0594
void save_point_static_init();               // 0xe086c
void archer_shoot_static_init();             // 0xe12ac
void regen_bar_static_init();                // 0xe26a8
void balance_meter_static_init();            // 0xe301c
void grow_adult_static_init();               // 0xe49d0
void concussion_static_init();               // 0xe74b0
void timed_press_static_init();              // 0xe8a58
void sub_track_static_init();                // 0xeac28
void medusa_gaze_static_init();              // 0xed974
void magic_static_init();                    // 0xf23cc
void berserk_blade_static_init();            // 0xf53c8

// ---- P12-P13: powers, save data, languages, bp paths, files, cloth
void berserk_static_init();                  // 0xf6d10
void raise_dead_static_init();               // 0xf860c
void sonic_scream_static_init();             // 0xfa63c
void save_data_static_init();                // 0xff5e8
void language_static_init();                 // 0x104140
void language_static_term();                 // 0x104130
void bp_paths_static_init();                 // 0x1075ac
void bp_paths_static_term();                 // 0x10759c
void bp_files_static_init();                 // 0x10b870
void bp_files_static_term();                 // 0x10b860
void file_utils_static_init();               // 0x116e04
void cloth_static_init();                    // 0x119834

// ---- P14-P15: debug rendering, behaviour setup registry, bitfields, mirror, sword trails
void debug_render_static_init();             // 0x13e4e4
void bitfields_static_init();                // 0x142670
void mirror_static_init();                   // 0x143b34
void sword_trail_static_init();              // 0x14c3f4

// ---- the behaviour setup registry (unit 68): HFSM behaviour classes register a setup function by name
using BehaviourSetupFn = void(u32 arg);
struct BehaviourSetupEntry {
    be<u32> name_hash;                 // +0x00 audio::name_hash(name, 0)
    bfn<BehaviourSetupFn> setup;       // +0x04
};
struct BehaviourSetupRegistry {
    be<u32> current_hfsm;              // 0x563774 the Hfsm whose handlers run now (hfsm_object.cpp)
    be<s32> count;                     // 0x563778
    BehaviourSetupEntry entries[64];   // 0x56377c
    u8 _unk_27c[4];                    // up to the next global (0x563980)
};
GOWC_OFFSET(BehaviourSetupRegistry, entries, 0x08);
GOWC_SIZE(BehaviourSetupRegistry, 0x20c);
extern BehaviourSetupRegistry g_behaviour_setups;
// the current HFSM word (GOW1 g_behaviour_setups.current_hfsm 0x563774, GOW2 0x6b9ad8): behaviour_setup.cpp of each game
be<u32>& current_hfsm_word();
void register_behaviour_setup(const char* name, BehaviourSetupFn* setup);   // 0x13bd54

// ---- P16: the renderer objects declared in the effect interpolator file (see render_globals.cpp)
void render_globals_static_init();           // 0x156470
void render_globals_static_term();           // 0x156460

// ---- shared helpers other packages call
const char* format_ints(const char* fmt, ...);   // 0x10b4fc: "%d" only, into one static buffer
void tu_0010aa8c_nop();                          // 0x10aa8c

}  // namespace gowc::game
