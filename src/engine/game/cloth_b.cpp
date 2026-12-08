// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2 (moved from src/gow1/game/cloth_b.cpp, GOW2 has the same code over its Cloth layout): SCR_cloth pieces with no caller left in either game: one
// point pushed out of the collision spheres, and the grid subdivided in both directions or in its rows only
// (src/engine/game/cloth.cpp has the column subdivision 0x11a14c the set-up uses).
#include <cmath>
#include <cstring>

#include "gow1/game/cloth.h"
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::be<gowc::u32> g_006a2508;   // the scratch area's user (cloth.cpp)
}

namespace gowc::game {

using engine::Vec4;

// One point (and its previous position) pushed out of every collision sphere it is inside, onto the
// sphere's surface at its data radius; w moves the same way
// @gow1 00119844 @gow2 002e1e78
void cloth_point_collide_spheres(Cloth* c, ClothPoint* p) {
    const s32 n = c->sphere_count;
    auto* q = reinterpret_cast<be<f32>*>(p);
    for (s32 i = 0; i < n; ++i) {
        const ClothSphere& s = c->spheres[i];
        const f32 cx = s.pos.x, cy = s.pos.y, cz = s.pos.z, cw = s.pos.w;
        const f32 dy = f32(q[1]) - cy, dx = f32(q[0]) - cx, dz = f32(q[2]) - cz;
        const f32 rr = s.radius;
        const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
        if (!(d2 - rr * rr < 0.0f)) continue;
        const f32 inv = 1.0f / std::sqrt(d2);
        const f32 w = std::fmaf(rr, (f32(q[3]) - cw) * inv, cw);
        const f32 x = std::fmaf(rr, dx * inv, cx);
        const f32 y = std::fmaf(rr, dy * inv, cy);
        const f32 z = std::fmaf(rr, dz * inv, cz);
        q[3] = w;
        q[0] = x;
        q[1] = y;
        q[2] = z;
        q[4] = x;
        q[5] = y;
        q[6] = z;
        q[7] = w;
    }
}

namespace {

// the grid and its point flags copied to the scratch area; returns where the flags went
u8* grid_to_scratch(Cloth* c, u8** tmp_out) {
    g_006a2508 = 3;
    u8* tmp = static_cast<u8*>(mem::g_mem.scratch.get());   // 0x69dd64
    u8* old_flags = tmp + s32(c->count) * 0x20;
    std::memcpy(tmp, c->points.get(), u32(s32(c->count)) * 0x20);
    std::memcpy(old_flags, c->point_flags.get(), u32(s32(c->count)) * 4);
    *tmp_out = tmp;
    return old_flags;
}

// the grid's rest lengths and point flags placed after its count points
void grid_relayout(Cloth* c, s32 count) {
    c->count = count;
    u8* base = reinterpret_cast<u8*>(c->points.get());
    c->rest = reinterpret_cast<Vec4*>(base + count * 0x20);
    c->point_flags = reinterpret_cast<be<u32>*>(base + count * 0x20 + count * 0x10);
}

// a point (position and previous position) copied word for word
void point_copy(be<u32>* dst, const be<u32>* src) {
    for (u32 k = 0; k < 8; ++k) dst[k] = u32(src[k]);
}

// point q set to the mean of a and b (position and previous position both), w first as the PS3 stores
void point_mean(be<f32>* q, const be<f32>* a, const be<f32>* b) {
    const f32 w = (f32(a[3]) + f32(b[3])) * 0.5f;
    const f32 x = (f32(a[0]) + f32(b[0])) * 0.5f;
    const f32 y = (f32(a[1]) + f32(b[1])) * 0.5f;
    const f32 z = (f32(a[2]) + f32(b[2])) * 0.5f;
    q[3] = w;
    q[0] = x;
    q[1] = y;
    q[2] = z;
    q[7] = w;
    q[4] = x;
    q[5] = y;
    q[6] = z;
}

// the new odd rows (1, 3, ..) each the mean of the rows above and below, not pinned
void odd_rows_fill(Cloth* c, s32 old_rows, s32 cols) {
    auto* p = reinterpret_cast<be<f32>*>(c->points.get());
    be<u32>* flags = c->point_flags.get();
    for (s32 row = 1; row < old_rows * 2 - 2; row += 2) {
        be<f32>* above = p + (row - 1) * cols * 8;
        be<f32>* here = p + row * cols * 8;
        be<f32>* below = p + (row + 1) * cols * 8;
        for (s32 i = 0; i < cols; ++i) {
            point_mean(here + i * 8, above + i * 8, below + i * 8);
            flags[row * cols + i] = 0;
        }
    }
}

}  // namespace

// Every row and every column doubled: the grid copied to the scratch area, the old points laid out at the
// even rows and columns (pins renumbered), a new point between each two of a row (their mean), then the odd
// rows as the means of the rows around them; _e10 and the subdivision doubled, the cell area quartered
// @gow1 00119954 @gow2 002e1f4c
void cloth_subdivide_grid(Cloth* c) {
    u8* tmp;
    u8* old_flags = grid_to_scratch(c, &tmp);
    const s32 old_cols = c->cols, old_rows = c->rows;
    const s32 cols = old_cols * 2 - 1, rows = old_rows * 2 - 1;
    c->_e10 = s32(c->_e10) * 2;
    c->subdiv = s32(c->subdiv) * 2;
    c->cols = cols;
    c->rows = rows;
    grid_relayout(c, cols * rows);
    u8* base = reinterpret_cast<u8*>(c->points.get());
    be<u32>* flags = c->point_flags.get();
    s32 pins = 0;
    for (s32 row = 0; row < rows; row += 2) {
        const s32 old_row = row >> 1;
        const auto* src = reinterpret_cast<const be<u32>*>(tmp + old_row * old_cols * 0x20);
        const auto* src_flags = reinterpret_cast<const be<u32>*>(old_flags + old_row * old_cols * 4);
        auto* dst = reinterpret_cast<be<u32>*>(base + row * cols * 0x20);
        be<u32>* dst_flags = flags + row * cols;
        for (s32 i = 0; i < old_cols; ++i) {
            point_copy(dst + i * 16, src + i * 8);
            const u32 f = src_flags[i];
            dst_flags[i * 2] = f;
            if (f & 1) c->pins[pins++] = row * cols + i * 2;
        }
        auto* q = reinterpret_cast<be<f32>*>(dst);
        for (s32 i = 1; i < cols - 1; i += 2) {
            be<f32>* m = q + i * 8;
            // the PS3 order: y, z, w, x from the points left (m - 8) and right (m + 8)
            const f32 y = (f32(m[9]) + f32(m[-7])) * 0.5f;
            const f32 z = (f32(m[10]) + f32(m[-6])) * 0.5f;
            const f32 w = (f32(m[11]) + f32(m[-5])) * 0.5f;
            const f32 x = (f32(m[8]) + f32(m[-8])) * 0.5f;
            m[1] = y;
            m[2] = z;
            m[3] = w;
            m[0] = x;
            m[7] = w;
            m[4] = x;
            m[5] = y;
            m[6] = z;
            dst_flags[i] = 0;
        }
    }
    odd_rows_fill(c, old_rows, cols);
    c->cell_area = f32(c->cell_area) * 0.25f;
}

// Every row doubled: the old rows at the even rows (pins renumbered), the odd rows the means of the rows
// around them; _e10 doubled, the cell area halved
// @gow1 00119dd4 @gow2 002e2408
void cloth_subdivide_rows(Cloth* c) {
    u8* tmp;
    u8* old_flags = grid_to_scratch(c, &tmp);
    const s32 old_rows = c->rows;
    const s32 cols = c->cols;
    const s32 rows = old_rows * 2 - 1;
    c->_e10 = s32(c->_e10) * 2;
    c->rows = rows;
    grid_relayout(c, cols * rows);
    u8* base = reinterpret_cast<u8*>(c->points.get());
    be<u32>* flags = c->point_flags.get();
    s32 pins = 0;
    for (s32 row = 0; row < rows; row += 2) {
        const s32 old_row = row >> 1;
        const auto* src = reinterpret_cast<const be<u32>*>(tmp + old_row * cols * 0x20);
        const auto* src_flags = reinterpret_cast<const be<u32>*>(old_flags + old_row * cols * 4);
        auto* dst = reinterpret_cast<be<u32>*>(base + row * cols * 0x20);
        be<u32>* dst_flags = flags + row * cols;
        for (s32 i = 0; i < cols; ++i) {
            point_copy(dst + i * 8, src + i * 8);
            const u32 f = src_flags[i];
            dst_flags[i] = f;
            if (f & 1) c->pins[pins++] = row * cols + i;
        }
    }
    odd_rows_fill(c, old_rows, cols);
    c->cell_area = f32(c->cell_area) * 0.5f;
}

}  // namespace gowc::game
