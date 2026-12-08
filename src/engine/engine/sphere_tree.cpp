// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the size of the model servers'
// sphere trees (moved from src/gow1/engine/pooled_server.cpp).
#include <cmath>
#include <cstring>
#include <utility>

#include "gowc/types.h"
#include "gow1/engine/model_obj.h"
#include "sdk/libc.h"

extern "C" gowc::u8 g_0052bbc0[0x2c];   // +0x28: the float max (far)

namespace gowc::engine {

// @gow1 0018f8c0 @gow2 00285c08  the nodes of a tree over n spheres: twice the power of two at or above n, less one
u32 sphere_tree_size(u32 n) {
    if (n <= 1) return 1;
    u32 p = 1;
    do p <<= 1;
    while (n > p);
    return p * 2 - 1;
}


// (moved from src/gow1/engine/pooled_server.cpp)
// @gow1 0018f610 @gow2 00285958  a model's frame begin: its depth the far one, bit 0x0040000000000000 moved from the mask
// at +0xc8 to the one at +0xc0
void c0f_model_frame_begin(ObjClass*, ObjHdr* h) {
    u8* o = reinterpret_cast<u8*>(h);
    *reinterpret_cast<be<f32>*>(o + 0x110) = -f32(*reinterpret_cast<const be<f32>*>(g_0052bbc0 + 0x28));
    constexpr u64 kBit = 0x0040000000000000ull;
    auto& a = *reinterpret_cast<be<u64>*>(o + 0xc0);
    auto& b = *reinterpret_cast<be<u64>*>(o + 0xc8);
    a = u64(a) | kBit;
    b = u64(b) & ~kBit;
}

// @gow1 0018f6d0 @gow2 00285a18  the smallest sphere holding a and b (one of them when it holds the other)
BoundSphere* sphere_merge(BoundSphere* out, const BoundSphere* a, const BoundSphere* b) {
    const f32 ax = a->x, ay = a->y, az = a->z, ar = a->r;
    const f32 dy = f32(b->y) - ay, dx = f32(b->x) - ax, dz = f32(b->z) - az, dr = f32(b->r) - ar;
    const f32 d2 = std::fmaf(dz, dz, std::fmaf(dx, dx, dy * dy));
    if (dr * dr >= d2) {
        std::memmove(out, dr >= 0.0f ? b : a, sizeof(BoundSphere));
    } else {
        const f32 d = std::sqrt(d2);
        out->x = ax;
        out->y = ay;
        out->z = az;
        if (d > 1e-6f) {
            const f32 k = ((dr + d) * 0.5f) / d;
            out->z = std::fmaf(dz, k, az);
            out->x = std::fmaf(dx, k, ax);
            out->y = std::fmaf(dy, k, ay);
        }
        out->r = (f32(b->r) + (ar + d)) * 0.5f;
    }
    out->index = -1;
    out->_2 = 0;
    return out;
}

// @gow1 0018f650 @gow2 00285998  tree node `node` (from 1) set to s; s copied to out
BoundSphere* sphere_tree_set(BoundSphere* out, BoundSphere* tree, s32 node, const BoundSphere* s) {
    tree[node - 1] = *s;
    std::memmove(out, s, sizeof(BoundSphere));
    return out;
}

// @gow1 0018f80c @gow2 00285b54
void sphere_swap(BoundSphere* e, s32 i, s32 j) {
    if (i == j) return;
    std::swap(e[i], e[j]);
}

namespace {
f32 sphere_axis(const BoundSphere& s, s32 axis) {
    return axis == 1 ? f32(s.y) : axis == 2 ? f32(s.z) : f32(s.x);
}
}  // namespace

// @gow1 0018f8f0 @gow2 00285c38  node `node` over e[lo, hi): split at the median along the longest side of the centres'
// box (a random-pivot select), the halves built as nodes 2n and 2n+1 and merged. (Above the median the
// select narrows to [l, store - 1), as the PS3 does.)
BoundSphere* sphere_tree_build(BoundSphere* out, BoundSphere* e, BoundSphere* tree, s32 node, s32 lo, s32 hi,
                               s32 cap) {
    if (hi - 1 == lo) return sphere_tree_set(out, tree, node, &e[lo]);
    s32 axis = 2;
    if (hi > lo) {
        f32 minx = 1e6f, maxx = -1e6f, miny = 1e6f, maxy = -1e6f, minz = 1e6f, maxz = -1e6f;
        for (s32 i = lo; i < hi; ++i) {
            const f32 x = e[i].x, y = e[i].y, z = e[i].z;
            if (x < minx) minx = x;
            if (x > maxx) maxx = x;
            if (y < miny) miny = y;
            if (maxy < y) maxy = y;
            if (minz > z) minz = z;
            if (z > maxz) maxz = z;
        }
        const f32 dx = maxx - minx, dy = maxy - miny, dz = maxz - minz;
        if (dx > dy) axis = dx > dz ? 0 : 2;
        else axis = dy > dz ? 1 : 2;
    }
    const s32 mid = (hi + lo + 1) >> 1;
    if (hi > lo) {
        s32 l = lo, h = hi;
        for (;;) {
            const s32 r = sdk::rand();
            sphere_swap(e, l, r % (h - l) + l);
            s32 store = l;
            for (s32 i = l + 1; i < h; ++i)
                if (sphere_axis(e[i], axis) < sphere_axis(e[l], axis)) sphere_swap(e, i, ++store);
            sphere_swap(e, l, store);
            if (mid < store) h = store - 1;
            else if (mid == store) break;
            else l = store + 1;
            if (!(l < h)) break;
        }
    }
    BoundSphere left, right, both;
    sphere_tree_build(&left, e, tree, node * 2, lo, mid, cap);
    sphere_tree_build(&right, e, tree, node * 2 + 1, mid, hi, cap);
    sphere_merge(&both, &left, &right);
    return sphere_tree_set(out, tree, node, &both);
}

}  // namespace gowc::engine
