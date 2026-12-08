// SuperMedo God of War Collection PC - decompiled GOW1: actors on the fight grids (creature_update,
// bar_soldier.cpp): every combat file's grid (game::WatchedXform, foe/fight_grid.cpp) marks the cells an
// actor stands on as taken (+0x44), and the "minigame available" circle's countdown.
// 0xda0a4 / 0xda15c (a point's grid column / row) sit fight-grid range; they are written here
// because 0x60a8c needs them (B: move them into foe/fight_grid.cpp if you like).
#include <cmath>

#include "gow1/engine/frame_registry.h"
#include "gow1/engine/object.h"
#include "gow1/game/actor.h"
#include "gow1/game/player.h"
#include "gow1/rope/creature.h"

extern "C" {
extern gowc::be<gowc::f32> g_0052b750;   // the frame step
extern gowc::be<gowc::u32> g_player_obj;   // 0x53ad38 the player object (player.cpp)
}

namespace gowc::engine {
struct C26Obj;
void c26_obj_play(C26Obj* o, u32 sound);   // 0x1af2f0 level_sets.cpp
}  // namespace gowc::engine

namespace gowc::game {

using engine::Vec4;

namespace {
// the grid's corner cell centre: row 3 + (row 0 + row 2) * -160, less (row 0 + row 2) * 16
Vec4 grid_origin(const WatchedXform* w) {
    const be<f32>* m = w->m.m;
    Vec4 o;
    for (int i = 0; i < 3; ++i) {
        const f32 a = std::fmaf(f32(m[8 + i]), -160.0f, std::fmaf(f32(m[i]), -160.0f, f32(m[12 + i])));
        const f32 b = std::fmaf(f32(m[i]), 16.0f, f32(m[8 + i]) * 16.0f);
        (&o.x)[i] = a - b;
    }
    o.w = 0.0f;
    return o;
}
s32 grid_along(const WatchedXform* w, Vec4 p, int row) {
    const Vec4 o = grid_origin(w);
    const be<f32>* r = w->m.m + row * 4;
    const f32 dy = f32(p.y) - f32(o.y), dx = f32(p.x) - f32(o.x), dz = f32(p.z) - f32(o.z);
    const f32 t = std::fmaf(dz, r[2], std::fmaf(dx, r[0], dy * f32(r[1]))) * 0.03125f;
    return s32(t);
}
}  // namespace

// @gow1 000da0a4 @gow2 000f27e8  the grid column (along row 2, 32 units a cell) a point lies in
s32 grid_column_of(const WatchedXform* w, Vec4 p) { return grid_along(w, p, 2); }
// @gow1 000da15c @gow2 000f28a0  the grid row (along row 0)
s32 grid_row_of(const WatchedXform* w, Vec4 p) { return grid_along(w, p, 0); }

// @gow1 00060a8c  an actor on a combat file's grid: its own cell and every cell of the 5 x 5 around it whose
// centre is within its radius (slot 24) * 16 are marked taken; a hanging actor (state 0x20) counts from its
// height (slot 23) * 8 higher
void actor_grid_mark(engine::Actor* a, WatchedXform* w) {
    if (!w) return;
    auto* in = reinterpret_cast<u8*>(a->instance.get());
    f32 px = *reinterpret_cast<be<f32>*>(in + 0x50), pw = *reinterpret_cast<be<f32>*>(in + 0x5c);
    f32 pz = *reinterpret_cast<be<f32>*>(in + 0x58), py = *reinterpret_cast<be<f32>*>(in + 0x54);
    if (u32(a->state) & 0x20) {
        const f32 h = engine::vcall<f32>(a, 23);
        pw = pw + 0.0f;
        py = std::fmaf(h, 8.0f, py);
        px = px + 0.0f;
        pz = pz + 0.0f;
    }
    const f32 radius = engine::vcall<f32>(a, 24);
    const Vec4 p{px, py, pz, pw};
    const s32 row = grid_row_of(w, p);
    const s32 col = grid_column_of(w, p);
    be<u32>* taken = &w->_44;
    auto mark = [taken](s32 cell) {
        const s32 word = cell / 32;
        taken[word] = u32(taken[word]) | (1u << (cell - word * 32));
    };
    if (u32(row) <= 10 && col >= 0 && col <= 10) mark(col + row * 11);
    const f32 r = radius * 16.0f;
    const f32 r2 = r * r;
    const be<f32>* m = w->m.m;
    s32 base = row * 11 + col - 0x18;
    for (s32 dr = -2; dr <= 2; ++dr, base += 11) {
        s32 cell = base;
        s32 c = col - 2;
        for (s32 dc = -2; dc <= 2; ++dc, ++cell, ++c) {
            if ((dc | dr) == 0) continue;
            if (u32(row + dr) > 10 || c < 0 || c > 10) continue;
            const f32 fr = f32(cell / 11 - 5) * 32.0f;
            const f32 fc = f32(cell - (cell / 11) * 11 - 5) * 32.0f;
            const f32 y = std::fmaf(fc, m[9], std::fmaf(fr, m[1], m[13]));
            const f32 x = std::fmaf(fc, m[8], std::fmaf(fr, m[0], m[12]));
            const f32 z = std::fmaf(fc, m[10], std::fmaf(fr, m[2], m[14]));
            const f32 dy = y - py, dx = x - px, dz = z - pz;
            const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
            if (d2 <= r2) mark(cell);
        }
    }
}

// @gow1 00060248  the "goMiniGameCircle" countdown (+0x1a8, -1 when there is no circle or it ran out):
// when it runs out "SND_MINIGAME_AVAILABLE" plays on the hero's sound node (the player's creature +0x18c)
void actor_minigame_tick(engine::Actor* a) {
    if (!a->circle || !(f32(a->_1a8) > 0.0f)) {
        a->_1a8 = -1.0f;
        return;
    }
    const f32 t = f32(a->_1a8) - f32(g_0052b750);
    a->_1a8 = t;
    if (!(t <= 0.0f)) return;
    engine::ObjClass* cls = g_006cffd0[1].get();
    auto* hero = ptr<u8>(u32(g_player_obj));
    auto* hc = ptr<u8>(u32(*reinterpret_cast<be<u32>*>(hero + 4)));
    const u32 hin = u32(*reinterpret_cast<be<u32>*>(hc + 4));
    u8* lvl = engine::vcall<u8*>(cls, 20, hin);
    const u32 s = engine::level_find(ptr<u8>(u32(*reinterpret_cast<be<u32>*>(lvl + 0x88))), "SND_MINIGAME_AVAILABLE");
    if (s == 0) return;
    // on the hero's sound node
    engine::c26_obj_play(ptr<engine::C26Obj>(u32(*reinterpret_cast<be<u32>*>(hc + 0x18c))), s);
}

}  // namespace gowc::game
