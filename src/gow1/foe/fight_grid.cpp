// SuperMedo God of War Collection PC - decompiled GOW1: the fight grid (see foe/fight_grid.h). A
// game::WatchedXform (0x78 bytes): 11 x 11 cells of 32 units around a creature (the hero's own, PlayerCtl
// +0x98, or an AI group link's +8), each marked when no patrol path point lies inside it, a second mask of
// the cells such a blocked cell hides from the centre, and a third of the cells enemies hold. Its frame is
// placed each think from where the creature stands (0xdac14); the AI picks a free cell to hold (0xd9b08) and
// walks there cell by cell (0xda214, an A* search over the grid).
//
// Frame: m (+0x04) rows 0 / 2 span the grid, row 1 is up, row 3 is the middle of the centre cell (row 5,
// column 5 = cell 60); cell i's middle = row3 + row0 * (i / 11 - 5) * 32 + row2 * (i % 11 - 5) * 32.
//
// 0xd8e8c / 0xd921c / 0xda998 / 0xdac14 were decoded (work/a29_hero_grid_draft.cpp).
#include <cmath>
#include <cstdint>
#include <cstring>

#include "gow1/engine/model_obj.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/foe/enemy_ai.h"
#include "gow1/game/player.h"
#include "gow1/engine/util_rng.h"
#include "gow1/foe/fight_grid.h"
#include "gow1/mem/heap.h"
#include "gow1/vfs/vfs.h"

namespace gowc::game {
struct HeroStatics;
extern HeroStatics g_hero_statics;   // 0x539c70 hero_viewport.cpp
}

namespace gowc::foe {

namespace {
u8* statics() { return reinterpret_cast<u8*>(&game::g_hero_statics); }
// the patrol site cache in g_hero_statics (foe/enemy_ai.cpp): +0x280 the count, +0x284 {uses, site} pairs,
// +0x384 the video frame of its last change
s32 site_count() { return *reinterpret_cast<be<s32>*>(statics() + 0x280); }
foe::PatrolSite* site_at(s32 i) {
    return ptr<foe::PatrolSite>(u32(*reinterpret_cast<be<u32>*>(statics() + 0x288 + 8 * i)));
}
u32 sites_changed() { return *reinterpret_cast<be<u32>*>(statics() + 0x384); }

f32 row(const WatchedXform* w, u32 r, u32 c) { return w->m.m[r * 4 + c]; }

}  // namespace

// grid_cell_of 0xd8e8c (@gow2 0xf1450), grid_shadow 0xd921c (@gow2 0xf1b6c), grid_mark_all and grid_place
// 0xdac14 (@gow2 0xf3478): moved to src/engine/game/fight_grid_place.cpp (GOW2 runs the same
// code, only the cell test 0xda998 and the site cache differ)

// the patrol site cache's change frame (grid_place in src/engine/game/fight_grid_place.cpp reads it as well)
u32 grid_sites_changed() { return sites_changed(); }

// @gow1 000da998  cell `i` blocked: no cached patrol site has a path point (its nearest one) within the
// cell (the point's width x16 across, 64 up / down); 0 when one does
u32 grid_cell_blocked(const WatchedXform* w, s32 i) {
    const f32 a = f32(s64(i / 11 - 5)) * 32.0f;
    const f32 b = f32(s64(i % 11 - 5)) * 32.0f;
    const f32 cw = std::fmaf(b, row(w, 2, 3), std::fmaf(a, row(w, 0, 3), row(w, 3, 3)));
    const f32 cx = std::fmaf(b, row(w, 2, 0), std::fmaf(a, row(w, 0, 0), row(w, 3, 0)));
    const f32 cy = std::fmaf(b, row(w, 2, 1), std::fmaf(a, row(w, 0, 1), row(w, 3, 1)));
    const f32 cz = std::fmaf(b, row(w, 2, 2), std::fmaf(a, row(w, 0, 2), row(w, 3, 2)));
    const s32 n = site_count();
    for (s32 k = 0; k < n; ++k) {
        foe::PatrolSite* s = site_at(k);
        if (!s) continue;
        engine::Vec4 c;
        c.x = cx;
        c.y = cy;
        c.z = cz;
        c.w = cw;
        const u16 idx = foe::site_nearest(0.0f, s, c);
        const u8* path = s->path.get();
        const u8* hdr = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(path + 0x20)));
        const u32 stride = *reinterpret_cast<const be<u32>*>(hdr + 0x4c);
        const u32 base = *reinterpret_cast<const be<u32>*>(path + 0x30);
        const f32 half = f32(*ptr<be<f32>>(base + u32(s32(s->width_field)) + u32(idx) * stride)) * 16.0f;
        engine::Vec4 p;
        engine::waypoint_point(&p, path, idx);
        const f32 dy = f32(p.y) - cy, dx = f32(p.x) - cx, dz = f32(p.z) - cz;
        if (!(half > std::fabs(std::fmaf(dz, row(w, 0, 2), std::fmaf(dx, row(w, 0, 0), dy * row(w, 0, 1))))))
            continue;
        if (!(half > std::fabs(std::fmaf(dz, row(w, 2, 2), std::fmaf(dx, row(w, 2, 0), dy * row(w, 2, 1))))))
            continue;
        if (std::fabs(std::fmaf(dz, row(w, 1, 2), std::fmaf(dx, row(w, 1, 0), dy * row(w, 1, 1)))) < 64.0f)
            return 0;
    }
    return 1;
}

// grid_any_free_cell (0x3606ec @gow2 0x3a6c94), grid_random_cell (0xd9864 @gow2 0xf1fa8) and grid_free_cell (0xd9b08
// @gow2 0xf224c) with their mask helpers: moved to src/engine/game/fight_grid_cells.cpp

// ---------------------------------------------------------------------------------------------------------
// the way from cell to cell (an A* search, 0xda214 @gow2 0xf2958) with its statics: moved to
// src/engine/game/fight_grid_path.cpp

}  // namespace gowc::foe

namespace gowc::game {
struct CombatFileStatics;
extern CombatFileStatics g_combat_files;   // 0x560a48 game/behaviours.cpp
}

namespace gowc::foe {
namespace {
u8* combat_files() { return reinterpret_cast<u8*>(&game::g_combat_files); }
}  // namespace


// the fight grids' pool (0x560a68, made on first use by vfs::pool_for(0x78))
static bep<mem::Pool>& grid_pool() { return *reinterpret_cast<bep<mem::Pool>*>(combat_files() + 0x20); }

// @gow1 000d906c  a fight grid's slot back to the pool
void grid_free(void* w) { mem::pool_free(grid_pool().get(), w); }

// @gow1 000d90f4  a fight grid's slot (the size argument is not used: the pool is made for 0x78 bytes)
void* grid_alloc(u32) {
    if (!grid_pool()) grid_pool() = vfs::pool_for(0x78);
    return mem::pool_alloc(grid_pool().get());
}

}  // namespace gowc::foe
