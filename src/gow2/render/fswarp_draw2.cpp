// SuperMedo God of War Collection PC - decompiled GOW2: the FSWarp effect's grid and draw (the work of the apply,
// fswarp2.cpp). The grid (FSWarp::grid, cols x rows cells over the screen, -1..1 both ways) keeps per cell a velocity
// (d[0], d[1]), an offset (d[2], d[3]) and a colour. Buffer 0 (the state) picks the parts:
//   byte 0  the grid's start (warp_grid_prepare2): 1 reset, 2 random offsets inside the border
//   byte 1  the animation (warp_grid_animate2): 1 waves (buffer 1), 2 random offsets every period (buffer 2),
//           3 a ripple from a point (buffer 3), 4 a swirl with noise from a point (buffer 4)
//   byte 2  the colours (warp_colors2): 1 by offset length (buffer 5), 2 rings round a point (the draw vectors),
//           3 bands up the screen by the camera's pitch (buffer 7)
//   byte 3  the draw's blend word (0x48 / 0x42 / 0x44, fswarp2.cpp)
//   byte 4  the draw's source (warp_draw2): 0 the colour target copied, 1 the last shown frame, 2 R+0x3077c
//   byte 5  1: buffer 6's point is in the world (projected, warp_draw_setup2); byte 6 1: its radii too
//   u16 at 8  the period of the waves / random offsets (frames)
// The edge cells keep their offsets pointing inwards (the low edges >= 0, the high edges <= 0) in modes 3 and 4.
#include <algorithm>
#include <bit>
#include <cmath>

#include "gow1/core/trig.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/object.h"
#include "gow1/engine/util_rng.h"
#include "gow1/render/gcm_heap.h"
#include "gow1/render/gfx.h"
#include "gow1/render/gs_packet.h"
#include "gow1/render/mesh.h"
#include "gow1/render/shader.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow2/render/effects.h"
#include "sdk/gcm_inline.h"

extern "C" {
extern gowc::be<gowc::u32> g_007f43f8;     // the scratch block's user (GOW1 0x6a2508)
extern gowc::be<gowc::f32> g_0056baec;     // the frame's step in seconds (GOW1 0x52b750)
extern gowc::be<gowc::f32> g_0056b8a8[4];  // +4: the warp draw's level (GOW1 0x52b220)
extern gowc::u8 g_006b9ad4[4];             // the sine table pointer (GOW1 0x563770) (4096 floats over a quarter turn)
}

namespace gowc::render {

extern u8 g_renderer_state[];
f32 gfx_aspect_now();                     // 0x2b70d4 (shadow_volume.cpp)
void pass_copy(u32 src, u32 dst);         // 0x240fec
void fswarp_grid_reset(FSWarp* w);        // 0x2c8420 (effects.cpp)
engine::Vec4* view_world_to_screen2(engine::Vec4* out, View* v, engine::Vec4 p);   // 0x29b328 (view.cpp)
engine::Vec4* view_to_camera2(engine::Vec4* out, View* v, engine::Vec4 p);         // 0x29af0c
engine::Vec4* view_project2(engine::Vec4* out, View* v, engine::Vec4 p);           // 0x29ac24
void vertex_format_init(VertexFormat* f, u32 base_vertex);                         // 0x168904 (mesh.cpp)

namespace {

struct V4 { f32 x, y, z, w; };

constexpr f32 kWaveSide = -0.2f;       // 0x54019c
constexpr f32 kWaveEdge = -0.333333f;  // 0x5401a0
static_assert(std::bit_cast<u32>(kWaveEdge) == 0xbeaaaa9fu);
constexpr f32 kMinusPi = -3.1415927f;  // 0x5401d4
static_assert(std::bit_cast<u32>(kMinusPi) == 0xc0490fdbu);

f32 fmadd(f32 a, f32 b, f32 c) { return std::fmaf(a, b, c); }    // fmadds: one rounding
f32 fmsub(f32 a, f32 b, f32 c) { return std::fmaf(a, b, -c); }   // fmsubs
f32 rd(const u8* p, u32 off) { return *reinterpret_cast<const be<f32>*>(p + off); }
u16 rd16(const u8* p, u32 off) { return *reinterpret_cast<const be<u16>*>(p + off); }
V4 rd4(const u8* p, u32 off) { return {rd(p, off), rd(p, off + 4), rd(p, off + 8), rd(p, off + 12)}; }
V4 ev(const be<f32>* v) { return {v[0], v[1], v[2], v[3]}; }

u8* state(FSWarp* e) { return e->bufs.buf(0); }
WarpCell* cell(FSWarp* e, s32 i) { return e->grid.get() + i; }

// a colour word from four channels (each truncated to an integer, the shifted words or-ed)
u32 pack(f32 x, f32 y, f32 z, f32 w) {
    return (u32(s64(x)) << 24) | (u32(s64(y)) << 16) | (u32(s64(z)) << 8) | u32(s64(w));
}

// the grid's cells in the PS3's order: row 0, the middle rows, the last row (index 1 when there are only two), each
// as column 0, the middle columns, the last column; the kinds are 0 first / 1 middle / 2 last. `col` runs before
// every column step, `row` before every row step.
template <class Cell, class ColStep, class RowStep>
void grid_walk(FSWarp* e, Cell cellf, ColStep col, RowStep row) {
    auto one_row = [&](s32 r, int ky, bool first) {
        WarpCell* c = cell(e, r * s32(e->cols));
        if (!first) row(true);
        cellf(c, 0, ky, true);
        ++c;
        col();
        s32 i = 1;
        for (; i < s32(e->cols) - 1; ++i) {
            cellf(c, 1, ky, false);
            ++c;
            col();
        }
        cellf(c, 2, ky, false);
    };
    one_row(0, 0, true);
    row(false);
    s32 r = 1;
    for (; r < s32(e->rows) - 1; ++r) {
        one_row(r, 1, false);
        row(false);
    }
    one_row(r, 2, false);
}

// the inward clamp of an edge cell's offset: kind 0 keeps it >= 0, kind 2 <= 0 (a NaN becomes 0 there)
f32 edge_clamp(f32 v, int kind) {
    if (kind == 0 && v < 0.0f) return 0.0f;
    if (kind == 2 && !(v <= 0.0f)) return 0.0f;
    return v;
}

// the sampling block of the ripple / swirl (on the PS3's stack)
struct Field {
    f32 yscale;     // 0x00 1 / aspect
    f32 xscale;     // 0x04 the buffer's x scale
    f32 cx, cy;     // 0x08 the centre
    f32 x, y;       // 0x10 the cell's screen point (-1 .. 1)
    f32 len;        // 0x18 the distance
    f32 amp;        // 0x1c the sine (ripple) / 1 - noise (swirl)
    f32 a, b;       // 0x20 the strengths at that distance
    f32 a0, b0;     // 0x28
    f32 da, db;     // 0x30
    f32 dir[4];     // 0x38 the unit direction to the centre
    f32 k;          // 0x48 the noise (swirl)
    f32 c0;         // 0x4c the turn (swirl)
    f32 c;          // 0x50
    f32 dc;         // 0x54
};

// (inlined twice) the direction to the centre and the distance
void field_dir(Field& s) {
    s.dir[0] = (s.cx - s.x) * s.xscale;
    s.dir[1] = (s.cy - s.y) * s.yscale;
    s.dir[3] = 0.0f;
    s.dir[2] = 0.0f;
    s.len = std::sqrt(fmadd(s.dir[2], s.dir[2], fmadd(s.dir[0], s.dir[0], s.dir[1] * s.dir[1])));
    const f32 inv = 1.0f / s.len;
    for (f32& d : s.dir) d = inv * d;
}

}  // namespace

// @gow2 002c85c8  an inner cell's x velocity pushed (the border cells are left)
void warp_push_x2(FSWarp* e, s32 c, s32 r, f32 v) {
    if (c <= 0 || s32(e->cols) - 2 < c || r <= 0 || s32(e->rows) - 2 < r) return;
    WarpCell* w = cell(e, s32(e->cols) * r + c);
    w->d[0] = f32(w->d[0]) + v;
}

// @gow2 002c8628  the same for the y velocity
void warp_push_y2(FSWarp* e, s32 c, s32 r, f32 v) {
    if (c <= 0 || s32(e->cols) - 2 < c || r <= 0 || s32(e->rows) - 2 < r) return;
    WarpCell* w = cell(e, s32(e->cols) * r + c);
    w->d[1] = f32(w->d[1]) + v;
}

// @gow2 002c8688  a kick at a screen point (0..1): flag 0x40000000 pushes the four cells round it apart in x,
// the sign bit in y
void warp_kick2(FSWarp* e, V4 p, f32 amp, u32 flags) {
    const s32 c = s32(f32(s32(e->cols)) * p.x);
    const s32 r = s32(f32(s32(e->rows)) * p.y);
    if (flags & 0x40000000u) {
        warp_push_x2(e, c, r, amp);
        warp_push_x2(e, c + 1, r, -amp);
        warp_push_x2(e, c, r + 1, amp);
        warp_push_x2(e, c + 1, r + 1, -amp);
    }
    if (s32(flags) < 0) {
        warp_push_y2(e, c, r, amp);
        warp_push_y2(e, c + 1, r, amp);
        warp_push_y2(e, c, r + 1, -amp);
        warp_push_y2(e, c + 1, r + 1, -amp);
    }
}

// @gow2 002c8894  every cell's offset moved by its velocity
void warp_grid_integrate2(FSWarp* e) {
    WarpCell* end = e->grid.get() + s32(e->cols) * s32(e->rows);
    for (WarpCell* c = e->grid.get(); c < end; ++c) {
        c->d[2] = f32(c->d[2]) + f32(c->d[0]);
        c->d[3] = f32(c->d[3]) + f32(c->d[1]);
    }
}

// @gow2 002c88f0  the waves' step (buffer 1's floats 4..0x10): each inner cell pulled by its four neighbours'
// offsets, then the offsets moved
void warp_grid_wave2(FSWarp* e, const u8* p) {
    for (s32 r = 1; r < s32(e->rows) - 1; ++r) {
        const s32 cols = s32(e->cols);
        for (s32 i = 1; i < s32(e->cols) - 1; ++i) {
            WarpCell* cur = cell(e, cols * r + i);
            const WarpCell* up = cur - cols;
            const WarpCell* down = cur + cols;
            const WarpCell* left = cur - 1;
            const WarpCell* right = cur + 1;
            const f32 sx = ((f32(up->d[2]) + f32(left->d[2])) + f32(right->d[2])) + f32(down->d[2]);
            const f32 sy = ((f32(up->d[3]) + f32(left->d[3])) + f32(right->d[3])) + f32(down->d[3]);
            const f32 fx = fmadd(sx, kWaveSide, cur->d[2]) * rd(p, 4);
            const f32 fy = fmadd(sy, kWaveSide, cur->d[3]) * rd(p, 8);
            cur->d[0] = (f32(cur->d[0]) - fx) * rd(p, 0xc);
            cur->d[1] = (f32(cur->d[1]) - fy) * rd(p, 0x10);
        }
    }
    warp_grid_integrate2(e);
}

// @gow2 002c8a78  the same with the side columns pulled up and down only (their x velocity left), the y pull
// always from up and down only
void warp_grid_wave_rows2(FSWarp* e, const u8* p) {
    auto side = [&](WarpCell* cur, s32 cols) {
        const f32 sy = f32((cur - cols)->d[3]) + f32((cur + cols)->d[3]);
        const f32 fy = fmadd(sy, kWaveEdge, cur->d[3]) * rd(p, 8);
        cur->d[1] = (f32(cur->d[1]) - fy) * rd(p, 0x10);
    };
    for (s32 r = 1; r < s32(e->rows) - 1; ++r) {
        s32 cols = s32(e->cols);
        WarpCell* cur = cell(e, cols * r);
        side(cur, cols);
        ++cur;
        for (s32 i = 1; i < s32(e->cols) - 1; ++i, ++cur) {
            cols = s32(e->cols);
            const WarpCell* up = cur - cols;
            const WarpCell* down = cur + cols;
            const f32 sx = ((f32(up->d[2]) + f32((cur - 1)->d[2])) + f32((cur + 1)->d[2])) + f32(down->d[2]);
            const f32 sy = f32(up->d[3]) + f32(down->d[3]);
            const f32 fy = fmadd(sy, kWaveEdge, cur->d[3]) * rd(p, 8);
            const f32 fx = fmadd(sx, kWaveSide, cur->d[2]) * rd(p, 4);
            const f32 vy = f32(cur->d[1]) - fy;
            cur->d[0] = (f32(cur->d[0]) - fx) * rd(p, 0xc);
            cur->d[1] = vy * rd(p, 0x10);
        }
        side(cur, s32(e->cols));
    }
    warp_grid_integrate2(e);
}

// @gow2 002c8c50  the ripple at a cell: the sine of (distance * buffer's u16 0 * 256 + the phase), from the
// quarter-wave table, and the strengths a / b along the distance
void warp_ripple_sample2(FSWarp* e, const u8* p, Field& s) {
    field_dir(s);
    const f32 f = fmadd(f32(s16(rd16(p, 0))) * s.len, 256.0f, f32(e->_c4));
    u32 i = u32(s64(f)) & 0x3fffu;
    f32 v = 1.0f;
    if (i > 0x1fffu) {
        i -= 0x2000u;
        v = -1.0f;
    }
    bool look = true;
    if (i > 0xfffu) {
        i = 0x2000u - i;
        look = i <= 0xfffu;
    }
    if (look) {
        const auto* table = ptr<be<f32>>(u32(*reinterpret_cast<const be<u32>*>(g_006b9ad4)));
        v = v * f32(table[i]);
    }
    s.amp = v;
    s.a = fmadd(s.da, s.len, s.a0);
    s.b = fmadd(s.db, s.len, s.b0);
}

// @gow2 002c8d90  grid mode 3: the offsets set from a ripple round `v` (screen -1..1), its phase run on by the
// buffer's u16 2 * 16 per 60th of a second
void warp_grid_ripple2(FSWarp* e, const u8* p, V4 v) {
    if (u32(g_007f43f8) != 1) g_007f43f8 = 1;
    const f32 aspect = gfx_aspect_now();
    Field s{};
    s.yscale = 1.0f / aspect;
    f32 phase = fmadd(f32(s16(rd16(p, 2))) * 16.0f, f32(g_0056baec) * 60.0f, f32(e->_c4));
    e->_c4 = phase;
    if (phase < 0.0f) {
        phase = phase + 65536.0f;
        e->_c4 = phase;
    }
    if (phase > 131072.0f) e->_c4 = phase - 65536.0f;
    s.xscale = rd(p, 0x14);
    s.cx = v.x;
    s.cy = v.y;
    s.a0 = rd(p, 4);
    s.b0 = rd(p, 8);
    s.y = -1.0f;
    s.da = rd(p, 0xc) - rd(p, 4);
    s.db = rd(p, 0x10) - rd(p, 8);
    s.x = -1.0f;
    const f32 sx = 2.0f / f32(s32(e->cols) - 1);
    const f32 sy = 2.0f / f32(s32(e->rows) - 1);
    grid_walk(
        e,
        [&](WarpCell* c, int kx, int ky, bool) {
            warp_ripple_sample2(e, p, s);
            c->d[2] = edge_clamp((s.a * s.dir[0]) * s.amp, kx);
            c->d[3] = edge_clamp((s.b * s.dir[1]) * s.amp, ky);
        },
        [&] { s.x = s.x + sx; },
        [&](bool start) {
            if (start) s.x = -1.0f;
            else s.y = s.y + sy;
        });
}

// @gow2 002c9704  grid mode 2: every cell a random offset within buffer 2's x / y, the border cells only inwards
void warp_grid_jitter2(FSWarp* e, const u8* p) {
    const f32 X = rd(p, 0), Y = rd(p, 4);
    const f32 X2 = X + X, Y2 = Y + Y;
    auto pick = [](int kind, f32 a, f32 a2, f32 r) {
        if (kind == 0) return a * r;
        if (kind == 1) return fmsub(a2, r, a);
        return fmsub(a, r, a);
    };
    grid_walk(
        e,
        [&](WarpCell* c, int kx, int ky, bool) {
            c->d[2] = pick(kx, X, X2, engine::rng_next(&engine::g_rng));
            c->d[3] = pick(ky, Y, Y2, engine::rng_next(&engine::g_rng));
        },
        [] {}, [](bool) {});
}

// @gow2 002c9a6c  grid mode 1 (buffer 1): byte 0 1 kicks a random point every period (x then y by floats 0x14 /
// 0x18), 2 kicks it in x and pushes the second-last row down by float 0x18; byte 1 the wave step (1 all four
// neighbours, 2 the row form)
void warp_grid_waves2(FSWarp* e, const u8* p) {
    const u8 mode = p[0];
    if (mode == 0) return;
    if (mode == 1 || mode == 2) {
        const s16 d = s16(s16(u16(e->_de)) - 1);
        e->_de = u16(d);
        if (d <= 0) {
            e->_de = rd16(state(e), 8);
            const f32 r1 = engine::rng_next(&engine::g_rng);
            const f32 r2 = engine::rng_next(&engine::g_rng);
            warp_kick2(e, {r1, r2, 0.0f, 0.0f}, rd(p, 0x14), 0x40000001u);
            if (mode == 1) {
                warp_kick2(e, {r1, r2, 0.0f, 0.0f}, rd(p, 0x18), 0x80000001u);
            } else {
                for (s32 i = 0; i < s32(e->cols); ++i) {
                    WarpCell* c = cell(e, (s32(e->rows) - 2) * s32(e->cols) + i);
                    c->d[1] = f32(c->d[1]) + rd(p, 0x18);
                }
            }
        }
    }
    if (p[1] == 1) return warp_grid_wave2(e, p);
    if (p[1] == 2) return warp_grid_wave_rows2(e, p);
}

// @gow2 002c9d40  the grid's start by state byte 0 (when the state changed): 2 random offsets (-4..4) inside the
// border, no velocities, grey; 1 the plain reset
void warp_grid_prepare2(FSWarp* e) {
    const u8 mode = state(e)[0];
    if (mode == 2) {
        for (s32 r = 0; r < s32(e->rows); ++r) {
            WarpCell* row = cell(e, s32(e->cols) * r);
            for (s32 i = 0; i < s32(e->cols); ++i) {
                WarpCell* c = row + i;
                c->d[0] = 0.0f;
                c->d[1] = 0.0f;
                if (i == 0 || r == 0 || s32(e->cols) - 1 == i || s32(e->rows) - 1 == r) {
                    c->d[3] = 0.0f;
                    c->d[2] = 0.0f;
                } else {
                    c->d[2] = fmsub(engine::rng_next(&engine::g_rng), 8.0f, 4.0f);
                    c->d[3] = fmsub(engine::rng_next(&engine::g_rng), 8.0f, 4.0f);
                }
                c->color = 0x80808080u;
            }
        }
        return;
    }
    if (mode == 1) fswarp_grid_reset(e);
}

// @gow2 002cb1d4  the swirl at a cell: as the ripple's distance, with noise (1 - random * k) for the sine
void warp_swirl_sample2(FSWarp* e, Field& s) {
    (void)e;
    field_dir(s);
    const f32 r = engine::rng_next(&engine::g_rng) * s.k;
    s.a = fmadd(s.da, s.len, s.a0);
    s.b = fmadd(s.db, s.len, s.b0);
    s.c = fmadd(s.dc, s.len, s.c0);
    s.amp = 1.0f - r;
}

// @gow2 002cb2ec  grid mode 4 (buffer 4: a, b from 0 / 1 to 2 / 3, the turn from 5 to 6, noise 4, x scale 7): the
// offsets pull towards `v` and turn round it (row 0's middle cells sample twice: the noise drawn twice)
void warp_grid_swirl2(FSWarp* e, const u8* p, V4 v) {
    const f32 aspect = gfx_aspect_now();
    Field s{};
    s.yscale = 1.0f / aspect;
    s.xscale = rd(p, 0x1c);
    s.cx = v.x;
    s.cy = v.y;
    s.k = rd(p, 0x10);
    s.da = rd(p, 8) - rd(p, 0);
    s.dc = rd(p, 0x18) - rd(p, 0x14);
    s.db = rd(p, 0xc) - rd(p, 4);
    s.a0 = rd(p, 0);
    s.b0 = rd(p, 4);
    s.c0 = rd(p, 0x14);
    s.y = -1.0f;
    s.x = -1.0f;
    const f32 sx = 2.0f / f32(s32(e->cols) - 1);
    const f32 sy = 2.0f / f32(s32(e->rows) - 1);
    grid_walk(
        e,
        [&](WarpCell* c, int kx, int ky, bool) {
            warp_swirl_sample2(e, s);
            if (ky == 0 && kx == 1) warp_swirl_sample2(e, s);
            c->d[2] = edge_clamp(fmadd(s.a * s.dir[0], s.amp, s.c * s.dir[1]), kx);
            c->d[3] = edge_clamp(fmsub(s.b * s.dir[1], s.amp, s.c * s.dir[0]), ky);
        },
        [&] { s.x = s.x + sx; },
        [&](bool start) {
            if (start) s.x = -1.0f;
            else s.y = s.y + sy;
        });
}

// @gow2 002cb9b8  the grid's animation by state byte 1 (see the top)
void warp_grid_animate2(FSWarp* e) {
    WarpBuffers& b = e->bufs;
    switch (state(e)[1]) {
    case 1:
        return warp_grid_waves2(e, b.buf(1));
    case 2: {
        const s16 d = s16(s16(u16(e->_de)) - 1);
        e->_de = u16(d);
        if (d > 0) return;
        e->_de = rd16(b.buf(0), 8);
        return warp_grid_jitter2(e, b.buf(2));
    }
    case 3:
        return warp_grid_ripple2(e, b.buf(3), ev(e->draw_v[0]));
    case 4:
        return warp_grid_swirl2(e, b.buf(4), ev(e->draw_v[0]));
    default:
        return;
    }
}

// @gow2 002c84b8  colour mode 1 (buffer 5: two colours): each cell's colour from a to b by its offset's length / 16
void warp_colors_radial2(FSWarp* e, const u8* p) {
    const V4 a = rd4(p, 0), b = rd4(p, 0x10);
    WarpCell* end = e->grid.get() + s32(e->cols) * s32(e->rows);
    for (WarpCell* c = e->grid.get(); c < end; ++c) {
        const f32 d2 = c->d[2], d3 = c->d[3];
        const f32 t = std::sqrt(fmadd(d2, d2, d3 * d3)) * 0.0625f;
        c->color = pack(fmadd(b.x - a.x, t, a.x) * 128.0f, fmadd(b.y - a.y, t, a.y) * 128.0f,
                        fmadd(b.z - a.z, t, a.z) * 128.0f, fmadd(b.w - a.w, t, a.w) * 128.0f);
    }
}

// @gow2 002c93e0  colour mode 2: rings round the point a (x scaled by sx, y by 1 / aspect): within radius b.x
// colour c, then c to d up to b.y, d to f up to b.z, f beyond (the colours already x128). The caller's f1 is sx:
// it holds the draw vector 3's y there (fswarp's warp_colors2).
void warp_colors_rings2(FSWarp* e, V4 a, V4 b, V4 c, V4 d, V4 f, f32 sx) {
    const f32 aspect = gfx_aspect_now();
    const f32 cs = 2.0f / f32(s32(e->cols) - 1);
    const f32 rs = 2.0f / f32(s32(e->rows) - 1);
    const f32 inv = 1.0f / aspect;
    f32 y = -1.0f;
    for (s32 r = 0; r < s32(e->rows); ++r) {
        if (r != 0) y = y + rs;
        if (s32(e->cols) <= 0) continue;
        const f32 dy = inv * (a.y - y);
        const f32 dy2 = dy * dy;
        f32 x = -1.0f;
        WarpCell* row = cell(e, r * s32(e->cols));
        for (s32 i = 0; i < s32(e->cols); ++i) {
            if (i != 0) x = x + cs;
            const f32 dx = (a.x - x) * sx;
            const f32 dist = std::sqrt(fmadd(dx, dx, dy2));
            V4 o;
            if (b.z < dist) {
                o = f;
            } else if (b.y < dist) {
                const f32 t = (dist - b.y) / (b.z - b.y);
                o = {fmadd(f.x - d.x, t, d.x), fmadd(f.y - d.y, t, d.y), fmadd(f.z - d.z, t, d.z), fmadd(f.w - d.w, t, d.w)};
            } else if (b.x > dist) {
                o = c;
            } else {
                const f32 t = (dist - b.x) / (b.y - b.x);
                o = {fmadd(d.x - c.x, t, c.x), fmadd(d.y - c.y, t, c.y), fmadd(d.z - c.z, t, c.z), fmadd(d.w - c.w, t, c.w)};
            }
            row[i].color = pack(o.x, o.y, o.z, o.w);
        }
    }
}

// @gow2 002c9fa4  colour mode 3 (buffer 7: colours p, q, r and thresholds at 0x30..0x38): each row one colour by
// where it sits in the camera's pitch range (acos of the world matrix's [2][1], the fov / aspect wide), p up to the
// first threshold, then blends p-q, q-r, then r
void warp_colors_horizon2(FSWarp* e, View* view, const u8* p) {
    auto first_camera = [&]() -> engine::Camera* {
        auto* head = reinterpret_cast<ViewLink*>(reinterpret_cast<u8*>(view) + 0x360);
        ViewLink* l = head->next.get();
        return l != head ? l->camera.get() : nullptr;   // (the PS3 reads through null)
    };
    engine::Camera* cam = first_camera();
    const engine::Mat4* world = &cam->local;
    if (s16(cam->joint) != engine::kJointNone) {
        if (u64(cam->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(cam, engine::g_xform_stamp);
        world = &cam->world;
    }
    const f32 pitch = math::acos_poly(reinterpret_cast<const be<f32>*>(world)[9]);
    const f32 aspect = std::min(gfx_aspect_now(), 16.0f / 9.0f);
    const f32 half = ((1.0f / aspect) * f32(first_camera()->fov)) * 0.5f;
    const f32 ap = std::fabs(pitch);
    const f32 top = (ap - half) / kMinusPi + 1.0f;
    f32 s = (half + ap) / kMinusPi + 1.0f;
    const f32 step = (top - s) / f32(s32(e->rows));
    const V4 P = rd4(p, 0), Q = rd4(p, 0x10), R = rd4(p, 0x20);
    auto mix = [](V4 a, V4 b, f32 t) {
        return V4{fmadd(t, b.x - a.x, a.x), fmadd(t, b.y - a.y, a.y), fmadd(t, b.z - a.z, a.z), fmadd(t, b.w - a.w, a.w)};
    };
    for (s32 r = 0; r < s32(e->rows); ++r) {
        if (r != 0) s = s + step;
        const f32 t0 = rd(p, 0x30), t1 = rd(p, 0x34), t2 = rd(p, 0x38);
        V4 o;
        if (s <= t0) {
            o = P;
        } else if (s <= t1) {
            const f32 d = t1 - t0;
            f32 t = 1.0f;
            if (!(d <= 0.0f)) t = (s - t0) / d;
            o = mix(P, Q, t);
        } else if (s <= t2) {
            const f32 d = t2 - t1;
            f32 t = 1.0f;
            if (!(d <= 0.0f)) t = (s - t1) / d;
            o = mix(Q, R, t);
        } else {
            o = R;
        }
        const u32 word = pack(o.x * 128.0f, o.y * 128.0f, o.z * 128.0f, o.w * 128.0f);
        for (s32 i = 0; i < s32(e->cols); ++i) cell(e, r * s32(e->cols) + i)->color = word;
    }
}

// @gow2 002ca320  the colours by state byte 2 (see the top)
void warp_colors2(FSWarp* e, View* view) {
    switch (state(e)[2]) {
    case 2:
        return warp_colors_rings2(e, ev(e->draw_v[0]), ev(e->draw_v[1]), ev(e->draw_v[2]), ev(e->draw_v[3]),
                                  ev(e->draw_v[4]), e->draw_v[3][1]);
    case 3:
        return warp_colors_horizon2(e, view, e->bufs.buf(7));
    case 1:
        return warp_colors_radial2(e, e->bufs.buf(5));
    default:
        return;
    }
}

// @gow2 002ca50c  the draw vectors from buffer 6: the centre (0x30) and radii (0x40) as they are, or with state
// byte 5 the centre is e->pos + it x16 projected to the screen (-1..1, its depth and w kept) and with byte 6 the
// radii are x16 lengths beside the point in camera space, projected; then the three colours x128 and the float
void warp_draw_setup2(FSWarp* e, View* view, const u8* p) {
    f32 cx = rd(p, 0x30), cy = rd(p, 0x34), cz = 0.0f, cw = 0.0f;
    f32 rx = rd(p, 0x40), ry = rd(p, 0x44), rz = rd(p, 0x48);
    if (state(e)[5] == 1) {
        const engine::Vec4 pt{fmadd(cx, 16.0f, e->pos[0]), fmadd(cy, 16.0f, e->pos[1]),
                              fmadd(rd(p, 0x38), 16.0f, e->pos[2]), f32(e->pos[3]) + 0.0f};
        engine::Vec4 o;
        view_world_to_screen2(&o, view, pt);
        const f32 hh = (f32(u32(g_video.render_h)) * 16.0f) * 0.5f;
        const f32 hw = (f32(u32(g_video.render_w)) * 16.0f) * 0.5f;
        cy = (f32(o.y) - 32768.0f) / hh;
        cx = (f32(o.x) - 32768.0f) / hw;
        cz = o.z;
        cw = o.w;
        if (state(e)[6] == 1) {
            engine::Vec4 cam;
            view_to_camera2(&cam, view, engine::Vec4{e->pos[0], e->pos[1], e->pos[2], e->pos[3]});
            engine::Vec4 q;
            view_project2(&q, view, engine::Vec4{rx * 16.0f, cam.y, cam.z, cam.w});
            rx = (f32(q.x) - 32768.0f) / hw;
            view_project2(&q, view, engine::Vec4{ry * 16.0f, cam.y, cam.z, cam.w});
            ry = (f32(q.x) - 32768.0f) / hw;
            view_project2(&q, view, engine::Vec4{rz * 16.0f, cam.y, cam.z, cam.w});
            rz = (f32(q.x) - 32768.0f) / hw;
        }
    }
    auto put = [](be<f32>* v, f32 x, f32 y, f32 z, f32 w) { v[0] = x; v[1] = y; v[2] = z; v[3] = w; };
    put(e->draw_v[0], cx, cy, cz, cw);
    put(e->draw_v[1], rx, ry, rz, 0.0f);
    for (int i = 0; i < 3; ++i) {
        const V4 c = rd4(p, u32(i) * 0x10);
        put(e->draw_v[2 + i], c.x * 128.0f, c.y * 128.0f, c.z * 128.0f, c.w * 128.0f);
    }
    e->draw_f = rd(p, 0x3c);
}

namespace {
u32 rs_word(u32 off) { return *reinterpret_cast<const be<u32>*>(g_renderer_state + off); }
void method1_room(u32 method, u32 value) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (ctx->end.get() < ctx->current.get() + 2 && ctx->callback(ctx, 2) != 0) return;
    gcm::method1_unsafe(gCellGcmCurrentContext.get(), method, value);
}
// blending on and its factors, after one unchecked room check of 5 words (bloom2.cpp's blend_on)
void blend_on(u32 sfactor, u32 dfactor) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (ctx->end.get() < ctx->current.get() + 5) ctx->callback(ctx, 5);
    be<u32>* p = gcm::cur(ctx);
    p[0] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_BLEND_ENABLE, 1);
    p[1] = 1;
    p[2] = CELL_GCM_METHOD(CELL_GCM_NV4097_SET_BLEND_FUNC_SFACTOR, 2);
    p[3] = sfactor;
    p[4] = dfactor;
    gcm::advance(ctx, p + 5);
}

// the grid's vertex (0x18 bytes)
struct WarpVertex {
    be<f32> pos[3];   // 0x00 x, y (-1..1, y up), 1
    be<u32> color;    // 0x0c
    be<f32> uv[2];    // 0x10
};
static_assert(sizeof(WarpVertex) == 0x18);
}  // namespace

// @gow2 0024580c  the grid drawn: one vertex per cell (screen point; the colour rotated to A first and through
// rgba_to_argb; the source's texture coordinates, rectangle u0,v0 .. +u1,v1, moved by the cell's offset clamped by
// buffer 9 and scaled by buffer 8's inset), two triangles per quad with 16-bit indices, the warp shader R+0x30418 with
// the source at R+0x34584, blended by state byte 3 (0: over, 1: added, 2: reverse subtracted)
void warp_grid_draw2(FSWarp* e, u32 source, f32 u0, f32 v0, f32 u1, f32 v1) {
    const u8* b8 = e->bufs.buf(8);
    const s32 rows = e->rows, cols = e->cols;
    WarpCell* grid = e->grid.get();
    const s32 cm1 = cols - 1, rm1 = rows - 1;
    auto h = [&](u32 off) { return f32(s32(s16(rd16(b8, off)))); };
    const f32 left = h(0) * 0.0625f;
    const f32 top = h(4) * 0.0625f;
    const f32 right = fmadd(h(2), 0.0625f, left);
    const f32 bottom = fmadd(h(6), 0.0625f, top);
    const f32 kTexel = 0.001953125f;   // 1 / 512
    const f32 du = ((512.0f - right) * kTexel) / f32(cm1);
    const f32 dv = ((512.0f - bottom) * kTexel) / f32(rm1);
    Texture* src = ptr<Texture>(source);
    const f32 u_start = fmadd(left, kTexel, 0.5f / f32(s32(texture_width(src))));
    const s32 th = s32(texture_height(src));
    const f32 off_v = dv * 0.03125f;
    const f32 off_u = du * 0.03125f;
    const u8* b9 = e->bufs.buf(9);
    const f32 lim_y_hi = rd(b9, 0x14), lim_x_lo = rd(b9, 0), lim_x_hi = rd(b9, 4), lim_y_lo = rd(b9, 0x10);
    VertexBuffer vb;
    skin_init(&vb.block);
    VertexFormat format;
    vertex_format_init(&format, 0);
    const s32 n = cols * rows;
    auto* out = reinterpret_cast<WarpVertex*>(vertex_buffer_alloc(&vb, 0x18, n));
    const f32 dy = 2.0f / f32(rm1);
    if (rows > 0) {
        const f32 dx = 2.0f / f32(cm1);
        f32 y = -1.0f;
        f32 v = fmadd(top, kTexel, 0.5f / f32(th));
        for (s32 r = 0;;) {
            if (cols > 0) {
                WarpVertex* o = out + r * cols;
                const WarpCell* c = grid + r * cols;
                f32 u = u_start, x = -1.0f;
                for (s32 i = 0; i < cols; ++i, ++o, ++c) {
                    if (i != 0) {
                        x = x + dx;
                        u = u + du;
                    }
                    o->pos[0] = x;
                    o->pos[1] = -y;
                    o->pos[2] = 1.0f;
                    const u32 w = u32(c->color);
                    const be<u32> rgba = (w >> 8) | (w << 24);
                    o->color = rgba_to_argb(&rgba);
                    f32 ox = c->d[2];
                    if (!(lim_x_lo < ox)) ox = lim_x_lo;
                    if (!(ox < lim_x_hi)) ox = lim_x_hi;
                    o->uv[0] = fmadd(fmadd(ox, off_u, u), u1, u0);
                    f32 oy = c->d[3];
                    if (!(lim_y_lo < oy)) oy = lim_y_lo;
                    if (!(oy < lim_y_hi)) oy = lim_y_hi;
                    o->uv[1] = fmadd(fmadd(oy, off_v, v), v1, v0);
                }
            }
            if (rows == ++r) break;
            v = v + dv;
            y = y + dy;
        }
    }
    vertex_format_set_stream(&format, 0, 0, 0x18, 1, &vb);      // position: float3
    vertex_format_set_stream(&format, 2, 0xc, 0x18, 3, &vb);    // colour: ub4
    vertex_format_set_stream(&format, 5, 0x10, 0x18, 0, &vb);   // texcoord: float2
    // 0x180b88 (GOW1 gs_index_block_construct, inlined here: its file is GOW1-only): 16-bit indices in local memory
    const s32 count = rm1 * ((cols * 8 - cols * 2) - 6);
    IndexBuffer ib;
    ib.block = gfx_vram_alloc(g_gfx.get(), u32(count * 2), 4, 0, 1);
    ib.type = 1;
    auto* idx = reinterpret_cast<be<u16>*>(ib.block->address.get());   // pair_second_word 0x180a38
    for (s32 r = 0; r < rm1; ++r) {
        u16 a = u16(cols * r), c = u16(cols * (r + 1) + 1);
        for (s32 i = 0; i < cols - 1; ++i, idx += 6) {
            const u16 a1 = u16(a + 1);
            idx[5] = c;
            idx[0] = a;
            idx[1] = c;
            idx[3] = a;
            idx[2] = u16(c - 1);
            idx[4] = a1;
            c = u16(c + 1);
            a = a1;
        }
    }
    *reinterpret_cast<be<u32>*>(g_renderer_state + 0x34584) = source;
    auto* shader = reinterpret_cast<Shader*>(g_renderer_state + 0x30418);
    shader->vt->slot_1c(shader, 0);
    shader->vt->slot_14(shader);
    gfx_bind_indices(g_gfx.get(), &ib);
    u8 map[0x0c];   // streams: attribute 0 <- 0, 3 <- 2, 8 <- 5; attributes 0, 3 and 8 read
    *reinterpret_cast<be<u64>*>(map) = 0x500002000ull;
    *reinterpret_cast<be<u16>*>(map + 8) = 0x109;
    gfx_bind_vertex_streams(g_gfx.get(), map, &format, 0x500002000ull, addr_of(e));
    switch (state(e)[3]) {
    case 0:
        method1_room(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);
        blend_on(0x3020302, 0x3030303);   // source alpha, one minus source alpha
        break;
    case 1:
        method1_room(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);
        blend_on(0x3020302, 0x10001);     // source alpha, one
        break;
    case 2:
        method1_room(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x800b800b);
        blend_on(0x3020302, 0x10001);
        break;
    default:
        break;
    }
    gfx_draw_indexed(g_gfx.get(), 0, 0, u32(n), 0, u32(count) & ~1u);
    shader->vt->slot_18(shader);
    gs_index_release(reinterpret_cast<GsIndexBuffer*>(reinterpret_cast<u8*>(&ib) - 4));   // (with ib+4, as on the PS3)
    vertex_buffer_release(&vb);
}

namespace {
void targets_color(u32 color) {
    RenderTargets t{};
    t.color[0] = ptr<Texture>(color);
    t.zmin = 0.0f;
    t.zmax = 1.0f;
    gfx_set_targets(g_gfx.get(), &t);
}
}  // namespace

// @gow2 00246230  the warp's draw on the RSX: the level (state ready byte / 128) to 0x56b8ac, then by state byte 4
// the grid drawn into the colour target R+0x30768 from (0) a copy of it in R+0x30778 with blending off, (1) the last
// shown frame (its safe area's UV rectangle) or (2) R+0x3077c
void warp_draw2(FSWarp* e) {
    g_0056b8a8[1] = f32(e->bufs.ready) * 0.0078125f;
    switch (state(e)[4]) {
    case 0:
        method1_room(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);
        method1_room(CELL_GCM_NV4097_SET_BLEND_ENABLE, 0);
        pass_copy(rs_word(0x30768), rs_word(0x30778));
        targets_color(rs_word(0x30768));
        return warp_grid_draw2(e, rs_word(0x30778), 0.0f, 0.0f, 1.0f, 1.0f);
    case 1: {
        targets_color(rs_word(0x30768));
        Gfx* g = g_gfx.get();
        const u32 idx = g->_034;
        const auto* widths = &g->layout.width;    // width, safe_width, ui_width
        const auto* heights = &g->layout.height;  // height, safe_height, ui_height
        const s32 sw = s32(u32(widths[idx])), sh = s32(u32(heights[idx]));
        const s32 w = s32(u32(g->layout.width)), h = s32(u32(g->layout.height));
        const f32 fw = f32(w), fh = f32(h);
        Texture* tex = gfx_previous_display(g);
        return warp_grid_draw2(e, addr_of(tex), (f32(w - sw) * 0.5f) / fw, (f32(h - sh) * 0.5f) / fh, f32(sw) / fw,
                           f32(sh) / fh);
    }
    case 2:
        targets_color(rs_word(0x30768));
        return warp_grid_draw2(e, rs_word(0x3077c), 0.0f, 0.0f, 1.0f, 1.0f);
    default:
        return;
    }
}

}  // namespace gowc::render
