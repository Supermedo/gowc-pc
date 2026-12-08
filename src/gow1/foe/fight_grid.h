// SuperMedo God of War Collection PC - decompiled GOW1: the fight grid (foe/fight_grid.cpp). A
// game::WatchedXform (game/player.h): 11 x 11 cells of 32 units placed around a creature each think (the
// hero's own, PlayerCtl +0x98, or an AI group link's +8). Cell i = row * 11 + column; row 5, column 5
// (cell 60) is where the creature stands.
//
// Its three masks (bit i: cell i):
//   +0x44 taken   cells an enemy holds (grid_place leaves only the centre)
//   +0x54 cells   cells with no patrol path point in them (blocked)
//   +0x64 hidden  cells behind a blocked cell as seen from the centre
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::game { struct WatchedXform; }

namespace gowc::foe {

using game::WatchedXform;

s32 grid_cell_of(const WatchedXform* w, engine::Vec4 p);                         // 0xd8e8c (-1: off the grid)
void grid_shadow(WatchedXform* w);                                                // 0xd921c the hidden cells
u32 grid_cell_blocked(const WatchedXform* w, s32 i);                              // 0xda998 (GOW2 0xf30dc: its own)
u32 grid_sites_changed();                                                         // the site cache's change frame (per game)
void grid_place(WatchedXform* w, const engine::Mat4* joint, engine::Mat4 m);     // 0xdac14
s32 grid_neighbour(const WatchedXform* w, s32 cell, s32 dir);                     // 0xd9658 (-1: none / not free)
s32 grid_random_cell(f32 radius, const WatchedXform* w, const u32* avoid, s32 tries);   // 0xd9864
s32 grid_any_free_cell(const WatchedXform* w, s32 tries);                         // 0x3606ec (-1: none)
s32 grid_free_cell(f32 radius, const WatchedXform* w, s32 cell);                  // 0xd9b08
s32 grid_path_next(const WatchedXform* w, s32 from, s32 to);                      // 0xda214
void grid_free(void* w);                                                          // 0xd906c
void* grid_alloc(u32 size);                                                       // 0xd90f4 (size not used)

}  // namespace gowc::foe
