// SuperMedo God of War Collection PC - the fight grid's free cells, shared by GOW1 and GOW2 (moved from
// src/gow1/foe/fight_grid.cpp; GOW2 needs them for its AI's grid clock 0x4c58c / step 0x4fbc0).
// The masks (taken +0x44, blocked +0x54, hidden +0x64) and the random generator are the same in both games.
#include <cmath>
#include <cstdint>
#include <cstring>

#include "engine/game/watched_xform.h"
#include "gow1/engine/util_rng.h"
#include "gow1/foe/fight_grid.h"

namespace gowc::foe {

// ---------------------------------------------------------------------------------------------------------
// the cells an enemy holds and the way there

namespace {
// the taken mask (+0x44; game::WatchedXform still names its words _44 / flags / _4c / _50)
const be<u32>* taken_of(const WatchedXform* w) { return &w->_44; }

bool bit(const be<u32>* m, s32 i) { return (u32(m[i >> 5]) >> (i & 31)) & 1u; }
bool bit(const u32* m, s32 i) { return (m[i >> 5] >> (i & 31)) & 1u; }
void set_bit(u32* m, s32 i) { m[i >> 5] |= 1u << (i & 31); }

// free: no enemy holds it, not blocked, not hidden
bool cell_free(const WatchedXform* w, s32 c) {
    return !bit(taken_of(w), c) && !bit(w->cells, c) && !bit(w->hidden, c);
}

// a cell next to i (left, right, up, down) is in `reach`; the left one only counts from column 2 on (a
// quirk the neighbour function 0xd9658 shares: column 1 never steps to column 0)
bool touches(const u32* reach, s32 i) {
    const s32 col = i % 11;
    if (col > 1 && bit(reach, i - 1)) return true;
    if (col <= 9 && bit(reach, i + 1)) return true;
    if (i > 10 && bit(reach, i - 11)) return true;
    if (i <= 0x6d && bit(reach, i + 11)) return true;
    return false;
}

// cell_middle: moved with grid_path_next to src/engine/game/fight_grid_path.cpp
}  // namespace

// grid_neighbour (0xd9658): moved to src/engine/game/fight_grid_path.cpp (GOW2 0xf1960)

// @gow1 003606ec @gow2 003a6c94  a random free cell, 5 - tries goes (-1: none found)
s32 grid_any_free_cell(const WatchedXform* w, s32 tries) {
    for (; tries < 5; ++tries) {
        const s32 c = engine::rng_below(&engine::g_rng, 121);
        if (cell_free(w, c)) return c;
    }
    return -1;
}

// @gow1 000d9864 @gow2 000f1fa8  a cell `radius` from the centre in a random direction in the grid's plane that is not in
// `avoid` (tries .. 4 goes; the direction's w is not normalised); failing that a random cell (another try
// with 0x3606ec when it is not free)
s32 grid_random_cell(f32 radius, const WatchedXform* w, const u32* avoid, s32 tries) {
    const be<f32>* m = w->m.m;
    for (; tries <= 4; ++tries) {
        const f32 r1 = engine::rng_next(&engine::g_rng);
        const f32 a = (r1 + r1) - 1.0f;   // -1..1 along row 0
        const f32 r2 = engine::rng_next(&engine::g_rng);
        const f32 b = (r2 + r2) - 1.0f;   // -1..1 along row 2
        f32 x = std::fmaf(a, m[0], b * f32(m[8]));
        f32 y = std::fmaf(a, m[1], b * f32(m[9]));
        f32 z = std::fmaf(a, m[2], b * f32(m[10]));
        const f32 dw = std::fmaf(a, m[3], b * f32(m[11]));
        const f32 len = std::sqrt(std::fmaf(z, z, std::fmaf(x, x, y * y)));
        if (len != 0.0f) {
            const f32 inv = 1.0f / len;
            z *= inv;
            y *= inv;
            x *= inv;
        }
        engine::Vec4 p;
        p.x = std::fmaf(radius, x, m[12]);
        p.y = std::fmaf(y, radius, m[13]);
        p.z = std::fmaf(z, radius, m[14]);
        p.w = std::fmaf(dw, radius, m[15]);
        const s32 c = grid_cell_of(w, p);
        if (c != -1 && !bit(avoid, c)) return c;
    }
    s32 c = engine::rng_below(&engine::g_rng, 121);
    if (!cell_free(w, c)) c = grid_any_free_cell(w, 1);
    return c;
}

// @gow1 000d9b08 @gow2 000f224c  a cell to hold near `cell` (where the AI stands): with `cell` on the grid only the free
// cells reachable from it (four-way, through cells neither taken nor blocked; one pass forward and one
// back, so long detours are missed) count; then a random cell `radius` out (0xd9864) that is neither taken,
// blocked, hidden nor unreachable
s32 grid_free_cell(f32 radius, const WatchedXform* w, s32 cell) {
    const be<u32>* taken = taken_of(w);
    u32 avoid[4];
    for (int k = 0; k < 4; ++k) avoid[k] = u32(w->cells[k]) | u32(taken[k]) | u32(w->hidden[k]);
    if (u32(cell) <= 120) {
        u32 reach[4] = {0, 0, 0, 0};
        set_bit(reach, cell);
        for (s32 i = 0; i <= 120; ++i) {
            if (bit(w->cells, i) || bit(taken, i)) continue;
            if (touches(reach, i)) set_bit(reach, i);
        }
        for (s32 i = 120; i >= 0; --i) {
            if (bit(reach, i) || bit(w->cells, i) || bit(taken, i)) continue;
            if (touches(reach, i)) set_bit(reach, i);
        }
        for (int k = 0; k < 4; ++k) avoid[k] |= ~reach[k];
    }
    return grid_random_cell(radius, w, avoid, 0);
}

}  // namespace gowc::foe
