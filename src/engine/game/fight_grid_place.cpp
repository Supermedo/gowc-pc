// SuperMedo God of War Collection PC - the fight grid's placement, shared by GOW1 and GOW2 (moved from
// src/gow1/foe/fight_grid.cpp). GOW2's 0xf1450 / 0xf1b6c / 0xf3478 are GOW1's 0xd8e8c / 0xd921c /
// 0xdac14 instruction for instruction; what differs per game is the cell test (grid_cell_blocked: GOW1 0xda998 in
// src/gow1/foe/fight_grid.cpp, GOW2 0xf30dc in src/gow2/game/fight_grid2.cpp) and where the patrol site cache keeps
// its change frame (grid_sites_changed, defined next to each game's cell test).
#include <cmath>
#include <cstdint>
#include <cstring>

#include "gow1/engine/model_obj.h"
#include "gow1/engine/object.h"
#include "gow1/foe/fight_grid.h"
#include "gow1/game/player.h"

namespace gowc::foe {


namespace {
// fctiwz: truncation toward 0, saturating (NaN gives the minimum)
s32 trunc32(f32 v) {
    if (v != v) return INT32_MIN;
    if (v >= 2147483648.0f) return INT32_MAX;
    if (v < -2147483648.0f) return INT32_MIN;
    return s32(v);
}
f32 row(const WatchedXform* w, u32 r, u32 c) { return w->m.m[r * 4 + c]; }
void bit_set(be<u32>* words, s32 i, bool on) {
    be<u32>& word = words[i / 32];
    const u32 b = 1u << (i - (i / 32) * 32);
    word = on ? (u32(word) | b) : (u32(word) & ~b);
}
bool bit_get(const be<u32>* words, s32 i) { return (u32(words[i / 32]) >> (i - (i / 32) * 32)) & 1; }
}  // namespace

// @gow1 000d8e8c @gow2 000f1450  the cell (row * 11 + column) the point p lies in, -1 outside the grid
s32 grid_cell_of(const WatchedXform* w, engine::Vec4 p) {
    const f32 px = p.x, py = p.y, pz = p.z;
    const f32 oy = std::fmaf(row(w, 2, 1), -160.0f, std::fmaf(row(w, 0, 1), -160.0f, row(w, 3, 1))) -
                   std::fmaf(row(w, 0, 1), 16.0f, row(w, 2, 1) * 16.0f);
    const f32 ox = std::fmaf(row(w, 2, 0), -160.0f, std::fmaf(row(w, 0, 0), -160.0f, row(w, 3, 0))) -
                   std::fmaf(row(w, 0, 0), 16.0f, row(w, 2, 0) * 16.0f);
    const f32 oz = std::fmaf(row(w, 2, 2), -160.0f, std::fmaf(row(w, 0, 2), -160.0f, row(w, 3, 2))) -
                   std::fmaf(row(w, 0, 2), 16.0f, row(w, 2, 2) * 16.0f);
    const f32 dy = py - oy, dx = px - ox, dz = pz - oz;
    const f32 u = std::fmaf(dz, row(w, 0, 2), std::fmaf(dx, row(w, 0, 0), dy * row(w, 0, 1)));
    if (!(u >= 0.0f)) return -1;
    const f32 v = std::fmaf(dz, row(w, 2, 2), std::fmaf(dx, row(w, 2, 0), dy * row(w, 2, 1)));
    if (v < 0.0f) return -1;
    if (u > 352.0f || v > 352.0f) return -1;
    return trunc32(v * 0.03125f) + trunc32(u * 0.03125f) * 11;
}

// @gow1 000d921c @gow2 000f1b6c  the hidden cells (+0x64): every blocked cell (+0x54) not already hidden hides the cells
// behind it as seen from the centre (row 5, column 5): along its row or column outward, else the whole
// corner block out to the grid's edge (its own row / column included)
void grid_shadow(WatchedXform* w) {
    be<u32>* cells = w->cells;
    be<u32>* hid = w->hidden;
    for (s32 i = 0; i <= 120; ++i) {
        if (bit_get(hid, i) || !bit_get(cells, i)) continue;
        const s32 q = i / 11, r = i % 11;
        if (q == 5) {
            if (r < 5) {
                for (s32 k = 0; k < r; ++k) bit_set(hid, 55 + k, true);
            } else if (r > 5) {
                for (s32 k = r + 1; k <= 10; ++k) bit_set(hid, 55 + k, true);
            }
        } else if (r == 5) {
            if (q < 5) {
                for (s32 k = 0; k < q; ++k) bit_set(hid, 5 + 11 * k, true);
            } else {
                for (s32 k = q + 1; k <= 10; ++k) bit_set(hid, 5 + 11 * k, true);
            }
        } else {
            const s32 r0 = q < 5 ? 0 : q, r1 = q < 5 ? q : 10;
            const s32 c0 = r < 5 ? 0 : r, c1 = r < 5 ? r : 10;
            for (s32 a = r0; a <= r1; ++a)
                for (s32 b = c0; b <= c1; ++b) bit_set(hid, a * 11 + b, true);
        }
    }
}

namespace {
void grid_mark_all(WatchedXform* w) {
    for (s32 i = 0; i <= 120; ++i) bit_set(w->cells, i, grid_cell_blocked(w, i) != 0);
}
}  // namespace

// @gow1 000dac14 @gow2 000f3478  the grid placed for a creature at frame `m` (rows 0 / 2 its plane, row 1 up, row 3 where
// it stands), on the model joint `joint` it stands on (or none):
//   - on a joint: the grid takes the joint's orthonormalised frame, its corner put on the 32-unit lattice
//     of the joint nearest the creature (quadrant by quadrant), every cell marked again; stamp 0
//   - else when the creature is within 32 up / down of the grid, its up within ~25 degrees of the grid's
//     and the site cache not changed since (+0x74): kept while the creature stays in the centre cell
//     (16 either way, not above it); else moved by whole cells (the creature's cell becomes the centre,
//     cells still inside are copied, the new ones marked)
//   - otherwise rebuilt on m with its corner on the lattice and every cell marked; stamped
// Each time it moves the hidden cells are worked out again. Then the taken cells (+0x44) are only the centre.
void grid_place(WatchedXform* w, const engine::Mat4* joint, engine::Mat4 m) {
    const f32 m1x = m.m[4], m1y = m.m[5], m1z = m.m[6];
    const f32 px = m.m[12], py = m.m[13], pz = m.m[14];
    be<f32>* W = w->m.m;
    // the height off the grid along its up
    const f32 h = std::fabs(std::fmaf(f32(W[14]) - pz, W[6],
                                      std::fmaf(f32(W[12]) - px, W[4], (f32(W[13]) - py) * f32(W[5]))));
    bool redone = false;
    if (joint) {
        const f32 dy = py - f32(joint->m[13]);
        const f32 dz = pz - f32(joint->m[14]);
        const f32 dx = px - f32(joint->m[12]);
        engine::Mat4 o;
        engine::mat4_orthonormalize(&o, joint);
        for (int i = 0; i < 16; ++i) W[i] = f32(o.m[i]);
        const f32 u = std::fmaf(dz, W[2], std::fmaf(dx, W[0], dy * f32(W[1])));
        const f32 v = std::fmaf(W[10], dz, std::fmaf(W[8], dx, f32(W[9]) * dy));
        const f32 sx = u <= 0.0f ? -1.0f : 1.0f;
        const f32 sz = v > 0.0f ? 1.0f : -1.0f;
        const f32 up = std::fmaf(dz, W[6], std::fmaf(W[4], dx, dy * f32(W[5])));
        const f32 a = f32(s64(trunc32(u * 0.03125f)));
        const f32 b = f32(s64(trunc32(v * 0.03125f)));
        const f32 jx = joint->m[12], jy = joint->m[13], jz = joint->m[14], jw = joint->m[15];
        const f32 nw = std::fmaf(sz * f32(W[11]), 16.0f, std::fmaf(sx * f32(W[3]), 16.0f, jw + 0.0f));
        const f32 ny = std::fmaf(sz * f32(W[9]), 16.0f, std::fmaf(sx * f32(W[1]), 16.0f, up + jy));
        const f32 nx = std::fmaf(sz * f32(W[8]), 16.0f, std::fmaf(sx * f32(W[0]), 16.0f, std::fmaf(a, 32.0f, jx)));
        const f32 nz = std::fmaf(sz * f32(W[10]), 16.0f, std::fmaf(sx * f32(W[2]), 16.0f, std::fmaf(b, 32.0f, jz)));
        W[12] = nx;
        W[13] = ny;
        W[14] = nz;
        W[15] = nw;
        w->stamp = 0u;
        grid_mark_all(w);
        redone = true;
    } else {
        const bool far = !(h <= 32.0f);
        const bool tilted = !(std::fmaf(W[6], m1z, std::fmaf(W[4], m1x, f32(W[5]) * m1y)) >= 0.9f);
        const bool stale = u32(w->stamp) < grid_sites_changed();
        const bool reset = far || tilted || stale;
        bool inside = false;
        if (!reset) {
            const f32 cy = std::fmaf(W[9], 0.0f, std::fmaf(W[1], 0.0f, W[13])) - py;
            const f32 cx = std::fmaf(W[8], 0.0f, std::fmaf(W[0], 0.0f, W[12])) - px;
            const f32 cz = std::fmaf(W[10], 0.0f, std::fmaf(W[2], 0.0f, W[14])) - pz;
            if (std::fmaf(cz, W[6], std::fmaf(cx, W[4], cy * f32(W[5]))) <= 0.0f) {
                const f32 s = std::fmaf(cz, W[2], std::fmaf(cx, W[0], cy * f32(W[1])));
                if (s <= 16.0f && s >= -16.0f) {
                    const f32 t = std::fmaf(cz, W[10], std::fmaf(cx, W[8], cy * f32(W[9])));
                    if (t <= 16.0f && t >= -16.0f) inside = true;
                }
            }
        }
        if (!inside) {
            const s32 cell = grid_cell_of(w, engine::Vec4{px, py, pz, m.m[15]});
            if (cell == -1 || reset) {
                for (int i = 0; i < 16; ++i) W[i] = f32(m.m[i]);
                const f32 ty = W[13];
                const f32 tx = W[12], tz = W[14];
                const f32 a = f32(s64(trunc32(std::fmaf(tz, W[2], std::fmaf(tx, W[0], ty * f32(W[1]))) * 0.03125f)));
                const f32 hy = std::fmaf(tz, W[6], std::fmaf(tx, W[4], ty * f32(W[5])));
                const f32 fa = std::fmaf(a, 32.0f, -16.0f);
                const f32 b = f32(s64(trunc32(std::fmaf(tz, W[10], std::fmaf(tx, W[8], ty * f32(W[9]))) * 0.03125f)));
                const f32 fb = std::fmaf(b, 32.0f, -16.0f);
                const f32 x = std::fmaf(fb, W[8], std::fmaf(fa, W[0], hy * f32(W[4])));
                const f32 y = std::fmaf(fb, W[9], std::fmaf(fa, W[1], hy * f32(W[5])));
                const f32 z = std::fmaf(fb, W[10], std::fmaf(fa, W[2], hy * f32(W[6])));
                const f32 ww = std::fmaf(fb, W[11], std::fmaf(fa, W[3], hy * f32(W[7])));
                W[12] = x;
                W[13] = y;
                W[14] = z;
                W[15] = ww;
                w->stamp = grid_sites_changed();
                grid_mark_all(w);
            } else {
                be<u32> old[4];
                std::memcpy(old, w->cells, sizeof(old));
                const s32 q = cell / 11, r = cell - (cell / 11) * 11;
                const f32 a = f32(s64(q - 5)) * 32.0f;
                const f32 b = f32(s64(r - 5)) * 32.0f;
                for (int c = 0; c < 4; ++c) W[12 + c] = std::fmaf(b, W[8 + c], std::fmaf(a, W[c], W[12 + c]));
                s32 src_row = q - 5;
                s32 src_base = cell - 60;
                for (s32 dst_base = 0; dst_base <= 0x6e; dst_base += 11, ++src_row, src_base += 11) {
                    s32 src_col = r - 5;
                    for (s32 k = 0; k <= 10; ++k, ++src_col) {
                        const s32 dst = dst_base + k;
                        if (u32(src_row) > 10 || u32(src_col) > 10) {
                            bit_set(w->cells, dst, grid_cell_blocked(w, dst) != 0);
                        } else {
                            bit_set(w->cells, dst, bit_get(old, src_base + k));
                        }
                    }
                }
            }
            redone = true;
        }
    }
    if (redone) {
        for (auto& v : w->hidden) v = 0u;
        grid_shadow(w);
    }
    // the taken cells: only the centre (cell 60, word 1 bit 28), where the creature stands
    w->_44 = 0u;
    w->_50 = 0u;
    w->_4c = 0u;
    w->flags = 0u;
    w->flags = u32(w->flags) | 0x10000000u;
}


}  // namespace gowc::foe
