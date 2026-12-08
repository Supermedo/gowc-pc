// SuperMedo God of War Collection PC - hero helpers (player_aim_b.cpp, player_stats_b.cpp)
#pragma once
#include "gow1/engine/object.h"

namespace gowc::rope { struct Creature; }

namespace gowc::game {
struct PlayerCtl;

// player_aim_b.cpp
engine::Vec4* aim_dir_across(engine::Vec4* out, PlayerCtl* p, u32 h, engine::Vec4 from, engine::Vec4 up);   // 0x717f8
s32 found_collect_any();                                                     // 0x719e4 (report)
be<u32>* player_found(be<u32>* out, PlayerCtl* p, s32 i);                    // 0x71a64 the i-th collected handle
s32 sphere_in_view(engine::Vec4 s);                                          // 0x73308 (radius .w) in the hero view
s32 combo_target_collect();                                                  // 0x755c4 (report)
be<u32>* player_combo_reaim(be<u32>* out, PlayerCtl* p, u32 cur, f32 range); // 0x770a4
s32 player_find_around(PlayerCtl* p, f32 radius, u32 kind, rope::Creature* except);   // 0x76664 count found
void player_pad_desc_set(PlayerCtl* p, u32 i);                               // 0x73a24

// player_stats_b.cpp
void player_gain(PlayerCtl* p, f32 health, f32 magic, f32 orbs);             // 0x74a40
s32 player_health_level_up(PlayerCtl* p);                                    // 0x74b64
void player_stats_refill(PlayerCtl* p, u32 all);                             // 0x74be0
void player_magic_spend(PlayerCtl* p, f32 amount);                           // 0x74da8
engine::Vec4* player_point_on_screen(engine::Vec4* out, engine::Vec4 p);     // 0x74e94
void player_item_take(PlayerCtl* p, u32 item, s32 count, u32 arg);           // 0x74f94
void player_offer_nearest(PlayerCtl* p, u32 id, engine::Vec4 at, u32 arg);   // 0x76754
void player_stats_from_game(PlayerCtl* p);                                   // 0x76854
u8 player_stat_get(PlayerCtl* p, u32 stat);                                  // 0x71560
u32 player_stat_max(PlayerCtl* p, u32 stat);                                 // 0x7161c
}  // namespace gowc::game
