// SuperMedo God of War Collection PC - decompiled GOW1: AABB helpers in the assets address range used by
// the debug-line drawer. A box is {min xyz, max xyz} as big-endian floats.
//
// 0x2d2eb0-0x2d3614 (closest point, distance, contains, transform, face plane, overlap, split) were
// rewritten from the disassembly (none of them is called); 0x2d39b0 / 0x2d3c60 and 0x2d3780 are
// render/mesh.cpp's.
// 0x2d2ce4 / 0x2d2cf0 (the empty / infinite box) are render/mesh.cpp's, 0x2d2d50 (a copy of 0x2d2da4) is
// render/model_file.cpp's.
#include "gow1/component/quat_lib.h"
#include "gow1/core/reader.h"
#include "gowc/types.h"

#include <cmath>

extern "C" {
extern gowc::u8 g_00810638[];   // the unit's bounds record: +0x18 the empty box, +0x30 the infinite one
}

namespace gowc::assets {

// Grow the box to hold point p. The compares are not all the same way round, so a NaN coordinate is taken
// into min y / min z / max z but not into min x / max x / max y.
// @gow1 002d2b68 @gow2 001f5608
void bounds_add_point(be<f32>* box, const be<f32>* p) {
    box[0] = (f32(p[0]) < f32(box[0])) ? p[0] : box[0];
    box[1] = (f32(p[1]) >= f32(box[1])) ? box[1] : p[1];
    box[2] = (f32(p[2]) >= f32(box[2])) ? box[2] : p[2];
    box[3] = (f32(box[3]) < f32(p[0])) ? p[0] : box[3];
    box[4] = (f32(box[4]) < f32(p[1])) ? p[1] : box[4];
    box[5] = (f32(box[5]) >= f32(p[2])) ? box[5] : p[2];
}

// Corner `mask` of the box: bit 2 picks min x (else max x), bit 1 min y, bit 0 min z.
// @gow1 002d2c64 @gow2 001f5704
void bounds_corner(be<f32>* out, const be<f32>* box, u32 mask) {
    const be<f32> x = (mask & 4) ? box[0] : box[3];
    const be<f32> y = (mask & 2) ? box[1] : box[4];
    const be<f32> z = (mask & 1) ? box[2] : box[5];
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

// @gow1 002d2cdc @gow2 001f577c  the bounds record itself
u8* bounds_record() {
    return g_00810638;
}

// The box's min and max written as two vec3s.
// @gow1 002d2cfc @gow2 001f579c
void bounds_write(const be<f32>* box, void* stream) {
    component::vec3_write(box, static_cast<core::Stream*>(stream));
    component::vec3_write(box + 3, static_cast<core::Stream*>(stream));
}

// The box's min and max read as two vec3s.
// @gow1 002d2da4 @gow2 001f5844
void bounds_read(be<f32>* box, core::Reader* r) {
    core::read_vec3(box, r);
    core::read_vec3(box + 3, r);
}

// {count = 24, u16 index[24]}: the 12 edges of a box as corner-index pairs.
// @gow1 002d2df8 @gow2 001f5898
void* bounds_box_line_indices(void* out) {
    static const u16 kEdges[24] = {0, 1, 1, 3, 3, 2, 2, 0, 4, 5, 5, 7, 7, 6, 6, 4, 0, 4, 2, 6, 3, 7, 1, 5};
    *static_cast<be<u32>*>(out) = 0x18;
    auto* ix = reinterpret_cast<be<u16>*>(static_cast<u8*>(out) + 4);
    for (u32 i = 0; i < 24; ++i) ix[i] = kEdges[i];
    return out;
}

// ---- (none of these is called in GOW1). PPC fsel(a, b, c) = a >= 0 ? b : c (NaN: c);
// fmadds / fmsubs are fused (one rounding): std::fmaf.

namespace {
inline f32 fsel(f32 a, f32 b, f32 c) { return a >= 0.0f ? b : c; }
}  // namespace

// @gow1 002d2eb0 @gow2 001f5950  the point of the box nearest p: each coordinate min(p, max), then max(that, min) (as the
// compares go: a NaN p gives max, a NaN max or min gives min)
void bounds_closest_point(be<f32>* out, const be<f32>* box, const be<f32>* p) {
    for (u32 i = 0; i < 3; ++i) {
        const f32 v = p[i], lo = box[i], hi = box[i + 3];
        const f32 t = (v < hi) ? v : hi;
        out[i] = (t > lo) ? t : lo;
    }
}

// @gow1 002d2fa4 @gow2 001f5a44  squared distance from p to the box (0 inside): per axis the gap below min, else above max
f32 bounds_distance_sq(const be<f32>* box, const be<f32>* p) {
    f32 below[3], above[3];
    for (u32 i = 0; i < 3; ++i) {
        below[i] = f32(box[i]) - f32(p[i]);
        above[i] = f32(p[i]) - f32(box[i + 3]);
    }
    f32 s = 0.0f;
    for (u32 i = 0; i < 3; ++i) {
        if (below[i] > 0.0f) s = std::fmaf(below[i], below[i], s);
        else if (above[i] > 0.0f) s = std::fmaf(above[i], above[i], s);
    }
    return s;
}

// @gow1 002d30c4 @gow2 001f5b64  p inside the box (or on it): every (p - min) * (max - p) >= 0, the first negative one
// carried through fsel
bool bounds_contains(const be<f32>* box, const be<f32>* p) {
    const f32 x = (f32(p[0]) - f32(box[0])) * (f32(box[3]) - f32(p[0]));
    const f32 y = (f32(p[1]) - f32(box[1])) * (f32(box[4]) - f32(p[1]));
    const f32 z = (f32(p[2]) - f32(box[2])) * (f32(box[5]) - f32(p[2]));
    f32 r = fsel(x, y, x);
    r = fsel(r, z, r);
    return r >= 0.0f;
}

// @gow1 002d31b8 @gow2 001f5c58  the box through a 3x4 matrix (rows: x, y, z axes, then the translation) as a new
// axis-aligned box: per output axis, translation + the smaller / larger of each axis' two products, summed
// in row order; every value is read before out is written (out may be box)
be<f32>* bounds_transform(be<f32>* out, const be<f32>* box, const be<f32>* m) {
    f32 lo[3], hi[3];
    for (u32 j = 0; j < 3; ++j) {
        f32 sum_lo = m[9 + j], sum_hi = m[9 + j];
        for (u32 i = 0; i < 3; ++i) {
            const f32 a = f32(m[3 * i + j]) * f32(box[i]);
            const f32 b = f32(m[3 * i + j]) * f32(box[i + 3]);
            const f32 d = a - b;
            const f32 big = fsel(d, a, b);
            const f32 small = fsel(d, b, a);
            sum_hi = sum_hi + big;
            sum_lo = sum_lo + small;
        }
        lo[j] = sum_lo;
        hi[j] = sum_hi;
    }
    out[3] = hi[0];
    out[0] = lo[0];
    out[4] = hi[1];
    out[1] = lo[1];
    out[2] = lo[2];
    out[5] = hi[2];
    return out;
}

// @gow1 002d3364 @gow2 001f5e04  the plane {n, d} of face `face` (0 -x, 1 +x, 2 -y, 3 +y, 4 -z, 5 +z; d = n . corner, the
// zero terms multiplied in as the PS3 does); any other face gives all zero. The stores and loads keep the
// PS3 order (out may overlap the box).
be<f32>* bounds_face_plane(be<f32>* out, const be<f32>* box, u32 face) {
    const f32 zero = 0.0f;
    switch (face) {
    case 0: {
        out[0] = -1.0f;
        out[1] = zero;
        const f32 t = std::fmaf(box[1], zero, -f32(box[0]));
        out[2] = zero;
        out[3] = std::fmaf(box[2], zero, t);
        break;
    }
    case 1: {
        out[0] = 1.0f;
        out[1] = zero;
        const f32 t = std::fmaf(box[4], zero, box[3]);
        out[2] = zero;
        out[3] = std::fmaf(box[5], zero, t);
        break;
    }
    case 2: {
        out[1] = -1.0f;
        out[0] = zero;
        const f32 t = std::fmaf(box[0], zero, -f32(box[1]));
        out[2] = zero;
        out[3] = std::fmaf(box[2], zero, t);
        break;
    }
    case 3: {
        out[0] = zero;
        out[1] = 1.0f;
        const f32 t = std::fmaf(box[3], zero, box[4]);
        out[2] = zero;
        out[3] = std::fmaf(box[5], zero, t);
        break;
    }
    case 4: {
        out[1] = zero;
        const f32 y = f32(box[1]) * zero;
        out[0] = zero;
        out[2] = -1.0f;
        const f32 t = std::fmaf(box[0], zero, y);
        out[3] = t - f32(box[2]);
        break;
    }
    case 5: {
        out[0] = zero;
        out[1] = zero;
        out[2] = 1.0f;
        const f32 y = f32(box[4]) * zero;
        const f32 t = std::fmaf(box[3], zero, y);
        out[3] = t + f32(box[5]);
        break;
    }
    default: {
        auto* w = reinterpret_cast<be<u32>*>(out);
        w[3] = 0;
        w[2] = 0;
        w[1] = 0;
        w[0] = 0;
        break;
    }
    }
    return out;
}

// @gow1 002d34c8 @gow2 001f5f68  two boxes overlap (or touch): per axis |centre a - centre b| - (extent a + extent b) / 2,
// the first positive one carried through fsel; true when the result is <= 0
bool bounds_overlap(const be<f32>* a, const be<f32>* b) {
    constexpr f32 half = 0.5f;
    f32 r[3];
    for (u32 i = 0; i < 3; ++i) {
        const f32 cb = (f32(b[i + 3]) + f32(b[i])) * half;
        const f32 sa = f32(a[i + 3]) + f32(a[i]);
        const f32 ext = ((f32(a[i + 3]) - f32(a[i])) + (f32(b[i + 3]) - f32(b[i]))) * half;
        r[i] = std::fabs(std::fmaf(sa, half, -cb)) - ext;
    }
    f32 v = fsel(r[0], r[0], r[1]);
    v = fsel(v, v, r[2]);
    return v <= 0.0f;
}

// @gow1 002d3614 @gow2 001f60b4  the box split in two at its centre along `axis`: lo = {min, max with that coordinate the
// centre}, hi = {min with it the centre, max}. lo is written before box's max is read again for hi (as on
// the PS3), so splitting a box into itself keeps the PS3 result.
void bounds_split(const be<f32>* box, u32 axis, be<f32>* lo, be<f32>* hi) {
    f32 centre[3];
    for (u32 i = 0; i < 3; ++i) centre[i] = (f32(box[i + 3]) + f32(box[i])) * 0.5f;
    be<f32> max_copy[3] = {box[3], box[4], box[5]};
    max_copy[axis] = centre[axis];
    be<f32> min_copy[3] = {box[0], box[1], box[2]};
    min_copy[axis] = centre[axis];
    const be<f32> lo_min[3] = {box[0], box[1], box[2]};
    lo[5] = max_copy[2];
    lo[0] = lo_min[0];
    lo[1] = lo_min[1];
    lo[2] = lo_min[2];
    lo[3] = max_copy[0];
    lo[4] = max_copy[1];
    const be<f32> hi_max[3] = {box[3], box[4], box[5]};
    hi[0] = min_copy[0];
    hi[1] = min_copy[1];
    hi[2] = min_copy[2];
    hi[3] = hi_max[0];
    hi[5] = hi_max[2];
    hi[4] = hi_max[1];
}

}  // namespace gowc::assets
