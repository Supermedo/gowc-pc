// SuperMedo God of War Collection PC - decompiled GOW1: the renderer's debug line lists (see debug_lines.h).
#include "gow1/render/debug_lines.h"

#include <cmath>

#include "gow1/component/quat_lib.h"
#include "gow1/core/trig.h"

extern "C" {
extern gowc::u8 g_00562688[];   // the 3x4 identity
}

namespace gowc::assets {
// corner i (bit 2 = min x, bit 1 = min y, bit 0 = min z) of a box {min xyz, max xyz}, and the box's edge list
void bounds_corner(be<f32>* out, const be<f32>* box, u32 mask);   // 0x2d2c64
void* bounds_box_line_indices(void* out);                 // 0x2d2df8
}

namespace gowc::render {

bep<DebugLines> g_debug_lines;   // @gow1 007fd4e8 @gow2 00636480

// @gow1 0022208c @gow2 00171dcc  @gow1 002247d8 @gow2 00174518
void debug_lines_construct(DebugLines* d) {
    g_debug_lines = d;
    for (auto& l : d->lists) l.construct();
}

// @gow1 002220e8 @gow2 00171e28  (two vector<DebugVertex>::push_back inlined)
void debug_line(DebugLines* d, const be<f32>* a, const be<f32>* b, const be<u32>* color, u32 flag, s32 mode) {
    ps3std::vector<DebugVertex>& l = d->lists[(mode == 1 ? 2 : 0) + (flag != 0 ? 1 : 0)];
    DebugVertex v;
    v.x = f32(a[0]);
    v.y = f32(a[1]);
    v.z = f32(a[2]);
    v.color = u32(*color);
    v.mode = mode;
    l.push_back(v);
    v.x = f32(b[0]);
    v.y = f32(b[1]);
    v.z = f32(b[2]);
    v.color = u32(*color);
    l.push_back(v);
}

// @gow1 002235bc @gow2 001732fc
void debug_axes(DebugLines* d, const be<f32>* m, f32 length, const be<u32>* color_x, const be<u32>* color_y,
                const be<u32>* color_z, u32 flag, s32 mode) {
    const be<f32> origin[3] = {m[9], m[10], m[11]};
    for (int axis = 0; axis < 3; ++axis) {
        const be<f32>* row = m + axis * 3;
        const be<f32> end[3] = {std::fma(length, f32(row[0]), f32(origin[0])),
                                std::fma(length, f32(row[1]), f32(origin[1])),
                                std::fma(length, f32(row[2]), f32(origin[2]))};
        const be<u32>* color = axis == 0 ? color_x : axis == 1 ? color_y : color_z;
        debug_line(d, origin, end, color, flag, mode);
    }
}

// @gow1 00223724 @gow2 00173464
void debug_grid(DebugLines* d, s32 extent, const be<u32>* color_tens, const be<u32>* color_units,
                const be<u32>* color_axis) {
    const f32 lo = f32(-extent);
    const f32 hi = f32(extent);
    for (s32 i = -extent; i <= extent; ++i) {
        const be<u32>* color = i == 0 ? color_axis : i % 10 == 0 ? color_tens : color_units;
        const be<u32> c = u32(*color);
        const f32 t = f32(i);
        const be<f32> a0[3] = {t, 0.0f, lo}, b0[3] = {t, 0.0f, hi};   // along z at x = i
        debug_line(d, a0, b0, &c, 0, 1);
        const be<f32> a1[3] = {lo, 0.0f, t}, b1[3] = {hi, 0.0f, t};   // along x at z = i
        debug_line(d, a1, b1, &c, 0, 1);
    }
    const be<u32> x = 0xffff0000u, y = 0xff00ff00u, z = 0xff0000ffu;
    debug_axes(d, reinterpret_cast<const be<f32>*>(g_00562688), 2.0f, &x, &y, &z, 0, 1);
}

namespace {

constexpr f32 kZero = 0.0f;              // 0x5018cc (the unused third basis row is scaled by it)
constexpr f32 kTwoPi = 6.28318548f;      // 0x5018d0

// a point a * row0 + b * row1 + 0 * row2 + row3 of a 4x3 basis, in the order the arcs compute it
void basis_point(be<f32>* out, const be<f32>* m, f32 a, f32 b) {
    for (u32 k = 0; k < 3; ++k) {
        f32 v = std::fma(a, f32(m[k]), b * f32(m[3 + k]));
        v = v + f32(m[6 + k]) * kZero;
        out[k] = v + f32(m[9 + k]);
    }
}

}  // namespace

// @gow1 00222888 @gow2 001725c8  an arc of 'segments' lines from angle 'start' to 'end' (radians) in the basis's
// row0 (cosine) / row1 (sine) plane around its origin
void debug_arc(DebugLines* d, const be<f32>* m, f32 start, f32 end, f32 radius, s32 segments,
               const be<u32>* color, u32 flag, s32 mode) {
    const f32 step = (end - start) / f32(segments);
    f32 prev_a = math::sin_cos(start, 1) * radius;
    f32 prev_b = radius * math::sin_cos(start, 0);
    f32 angle = start;
    for (s32 i = 0; i < segments; ++i) {
        angle = angle + step;
        const f32 a = radius * math::sin_cos(angle, 1);
        const f32 b = radius * math::sin_cos(angle, 0);
        be<f32> p0[3], p1[3];
        basis_point(p0, m, prev_a, prev_b);
        basis_point(p1, m, a, b);
        debug_line(d, p0, p1, color, flag, mode);
        prev_a = a;
        prev_b = b;
    }
}

// @gow1 00222ac0 @gow2 00172800  a circle of 'segments' lines around 'center', facing 'axis' (basis from 0xffc64 with
// up = +y)
void debug_circle(DebugLines* d, const be<f32>* center, const be<f32>* axis, f32 radius, s32 segments,
                  const be<u32>* color, u32 flag, s32 mode) {
    const be<f32> up[3] = {kZero, 1.0f, kZero};
    const be<f32> target[3] = {f32(center[0]) + f32(axis[0]), f32(center[1]) + f32(axis[1]),
                               f32(center[2]) + f32(axis[2])};
    be<f32> m[12];
    component::look_at(m, center, target, up);
    const f32 step = kTwoPi / f32(segments);
    f32 prev_a = radius, prev_b = kZero, angle = kZero;
    for (s32 i = 0; i < segments; ++i) {
        angle = angle + step;
        const f32 a = radius * math::sin_cos(angle, 1);
        const f32 b = radius * math::sin_cos(angle, 0);
        be<f32> p0[3], p1[3];
        basis_point(p0, m, prev_a, prev_b);
        basis_point(p1, m, a, b);
        debug_line(d, p0, p1, color, flag, mode);
        prev_a = a;
        prev_b = b;
    }
}

// @gow1 00222d8c @gow2 00172acc  three 16-segment circles around a 4x3 basis's origin, facing its rows (red, green, blue)
void debug_sphere_axes(DebugLines* d, const be<f32>* m, f32 radius, u32 flag, s32 mode) {
    const be<f32> origin[3] = {m[9], m[10], m[11]};
    const be<u32> colors[3] = {0xffff0000u, 0xff00ff00u, 0xff0000ffu};
    for (u32 axis = 0; axis < 3; ++axis) {
        const be<f32> dir[3] = {m[axis * 3], m[axis * 3 + 1], m[axis * 3 + 2]};
        debug_circle(d, origin, dir, radius, 16, &colors[axis], flag, mode);
    }
}

// @gow1 00222ed8 @gow2 00172c18  @gow1 00223048 @gow2 00172d88  'rings' circles along base + t * length * axis (t = i / rings), the
// radius going from r0 to r1
void debug_cone_rings(DebugLines* d, const be<f32>* base, const be<f32>* axis, f32 length, f32 r0, f32 r1,
                      s32 rings, s32 segments, const be<u32>* color, u32 flag, s32 mode) {
    if (rings <= 0) return;
    const f32 span = r1 - r0;
    const f32 n = f32(rings);
    for (s32 i = 0; i < rings; ++i) {
        const f32 t = f32(i) / n;
        const be<f32> c[3] = {std::fma(t, length * f32(axis[0]), f32(base[0])),
                              std::fma(t, length * f32(axis[1]), f32(base[1])),
                              std::fma(t, length * f32(axis[2]), f32(base[2]))};
        debug_circle(d, c, axis, std::fma(span, t, r0), segments, color, flag, mode);
    }
}

// @gow1 002231b8 @gow2 00172ef8  a square of corners +-row0 +-row1 around a 4x3 basis's origin, and its normal (row2)
void debug_square(DebugLines* d, const be<f32>* m, const be<u32>* color, u32 flag, s32 mode) {
    auto r = [m](u32 row, u32 k) { return f32(m[row * 3 + k]); };
    // the normal: from origin + row2 to the origin (the zero-scaled rows kept)
    be<f32> n0[3], n1[3];
    for (u32 k = 0; k < 3; ++k) {
        const f32 a = std::fma(r(0, k), kZero, r(1, k) * kZero);
        n0[k] = (a + r(2, k)) + r(3, k);
        n1[k] = std::fma(r(2, k), kZero, a) + r(3, k);
    }
    debug_line(d, n0, n1, color, flag, mode);
    // corner c (+-row0 +-row1, as the code forms it) placed on the basis
    auto corner = [&](be<f32>* out, f32 (*f)(f32, f32)) {
        for (u32 k = 0; k < 3; ++k) out[k] = (f(r(0, k), r(1, k)) + r(2, k) * kZero) + r(3, k);
    };
    f32 (*pp)(f32, f32) = [](f32 x, f32 y) { return x + y; };
    f32 (*pm)(f32, f32) = [](f32 x, f32 y) { return x - y; };
    f32 (*mm)(f32, f32) = [](f32 x, f32 y) { return -y - x; };
    f32 (*mp)(f32, f32) = [](f32 x, f32 y) { return y - x; };
    be<f32> a[3], b[3];
    corner(a, pp), corner(b, pm), debug_line(d, a, b, color, flag, mode);
    corner(a, pm), corner(b, mm), debug_line(d, a, b, color, flag, mode);
    corner(a, mm), corner(b, mp), debug_line(d, a, b, color, flag, mode);
    corner(a, mp), corner(b, pp), debug_line(d, a, b, color, flag, mode);
}

namespace {

constexpr f32 kMinusHalfPi = -1.57079637f;   // 0x5018dc
constexpr f32 kMinusHalf = -0.5f;            // 0x5018e0
constexpr f32 kHalf = 0.5f;                  // 0x5018b8

// a * row0 + b * row1 + c * row2 + row3, c added last
void basis_point3(be<f32>* out, const be<f32>* m, f32 a, f32 b, f32 c) {
    for (u32 k = 0; k < 3; ++k) out[k] = (std::fma(a, f32(m[k]), b * f32(m[3 + k])) + c * f32(m[6 + k])) + f32(m[9 + k]);
}

// the same with c fused into the sum
void basis_point3_fused(be<f32>* out, const be<f32>* m, f32 a, f32 b, f32 c) {
    for (u32 k = 0; k < 3; ++k)
        out[k] = std::fma(c, f32(m[6 + k]), std::fma(a, f32(m[k]), b * f32(m[3 + k]))) + f32(m[9 + k]);
}

// the eight corners of a box {min xyz, max xyz}, the way the box code lists them on the stack
struct BoxCorners {
    be<s32> count;
    be<f32> p[8][3];
};

// the 12 edges of a box as 24 corner indices (0x2d2df8 fills it)
struct BoxEdges {
    be<s32> count;      // 0x00 24
    be<u16> index[24];  // 0x04
};
static_assert(sizeof(BoxEdges) == 0x34);

void box_corners(BoxCorners* c, const be<f32>* box) {
    c->count = 0;
    for (u32 i = 0; i < 8; ++i) {
        be<f32> p[3];
        assets::bounds_corner(p, box, i);
        const s32 n = c->count;
        c->p[n][0] = p[0];
        c->p[n][1] = p[1];
        c->p[n][2] = p[2];
        c->count = n + 1;
    }
}

}  // namespace

// @gow1 0022393c @gow2 0017367c  a wire sphere of 'slices' meridians x 'stacks' segments around a 4x3 basis: each patch
// draws its meridian edge and its latitude edge (row2 = the pole axis, scaled by the slice's cosine)
void debug_sphere(DebugLines* d, s32 slices, s32 stacks, const be<f32>* m, f32 radius, const be<u32>* color,
                  u32 flag, s32 mode) {
    const f32 slice_step = kTwoPi / f32(slices);
    const f32 stack_step = kTwoPi / f32(stacks);
    for (s32 i = 0; i < slices; ++i) {
        const f32 th0 = slice_step * f32(i);
        const f32 th1 = slice_step + th0;
        const f32 sin0 = math::sin_cos(th0, 1) * radius;
        const f32 cos0 = radius * math::sin_cos(th0, 0);
        const f32 sin1 = radius * math::sin_cos(th1, 1);
        const f32 cos1 = radius * math::sin_cos(th1, 0);
        f32 phi = kMinusHalfPi;
        for (s32 j = 0; j < stacks; ++j) {
            const f32 phi1 = stack_step + phi;
            const f32 a0 = sin0 * math::sin_cos(phi, 1);
            const f32 b0 = sin0 * math::sin_cos(phi, 0);
            const f32 s1 = math::sin_cos(phi1, 1);
            const f32 c1 = math::sin_cos(phi1, 0);
            be<f32> p0[3], p1[3], p2[3];
            basis_point3(p0, m, a0, b0, cos0);
            basis_point3(p1, m, sin0 * s1, sin0 * c1, cos0);
            basis_point3_fused(p2, m, sin1 * s1, sin1 * c1, cos1);
            debug_line(d, p0, p1, color, flag, mode);
            debug_line(d, p1, p2, color, flag, mode);
            phi = phi1;
        }
    }
}

// @gow1 00223cd8 @gow2 00173a18  a capsule along a 4x3 basis's row1, centred on its origin: 'rings' circles over the
// length (debug_cone_rings inlined, both radii the same) and a sphere at each end
void debug_capsule(DebugLines* d, f32 length, f32 radius, s32 rings, s32 segments, const be<f32>* m,
                   const be<u32>* color, u32 flag, s32 mode) {
    const be<f32> axis[3] = {m[3], m[4], m[5]};
    const be<f32> base[3] = {std::fma(f32(m[3]) * kMinusHalf, length, f32(m[9])),
                             std::fma(f32(m[4]) * kMinusHalf, length, f32(m[10])),
                             std::fma(f32(m[5]) * kMinusHalf, length, f32(m[11]))};
    debug_cone_rings(d, base, axis, length, radius, radius, rings, segments, color, flag, mode);
    be<f32> end[12];
    for (u32 k = 0; k < 9; ++k) end[k] = m[k];
    end[9] = base[0], end[10] = base[1], end[11] = base[2];
    debug_sphere(d, segments, segments, end, radius, color, flag, mode);
    for (u32 k = 0; k < 3; ++k) end[9 + k] = std::fma(length, f32(axis[k]), f32(base[k]));
    debug_sphere(d, segments, segments, end, radius, color, flag, mode);
}

// @gow1 00223f64 @gow2 00173ca4  the 12 edges of a box {min xyz, max xyz} placed by a 4x3 matrix
void debug_box(DebugLines* d, const be<f32>* box, const be<f32>* m, const be<u32>* color, u32 flag, s32 mode) {
    BoxCorners corners;
    box_corners(&corners, box);
    BoxEdges edges;
    assets::bounds_box_line_indices(&edges);
    auto place = [m](be<f32>* out, const be<f32>* p) {
        const f32 x = p[0], y = p[1], z = p[2];
        for (u32 k = 0; k < 3; ++k)
            out[k] = std::fma(z, f32(m[6 + k]), std::fma(x, f32(m[k]), y * f32(m[3 + k]))) + f32(m[9 + k]);
    };
    for (u16 i = 0; edges.count > s32(i); i = u16(i + 2)) {
        be<f32> a[3], b[3];
        place(a, corners.p[u16(edges.index[i])]);
        place(b, corners.p[u16(edges.index[i + 1])]);
        debug_line(d, a, b, color, flag, mode);
    }
}

// @gow1 002243f0 @gow2 00174130  a cube 'size' wide centred on a 4x3 matrix's origin
void debug_cube(DebugLines* d, const be<f32>* m, f32 size, const be<u32>* color, u32 flag, s32 mode) {
    const f32 half = size * kHalf;
    const be<f32> box[6] = {kZero - half, kZero - half, kZero - half, half + kZero, half + kZero, half + kZero};
    debug_box(d, box, m, color, flag, mode);
}

// @gow1 00224440 @gow2 00174180  the 12 edges of a box {min xyz, max xyz} in world space
void debug_box_world(DebugLines* d, const be<f32>* box, const be<u32>* color, u32 flag, s32 mode) {
    BoxCorners corners;
    box_corners(&corners, box);
    BoxEdges edges;
    assets::bounds_box_line_indices(&edges);
    for (u16 i = 0; edges.count > s32(i); i = u16(i + 2))
        debug_line(d, corners.p[u16(edges.index[i])], corners.p[u16(edges.index[i + 1])], color, flag, mode);
}

}  // namespace gowc::render
