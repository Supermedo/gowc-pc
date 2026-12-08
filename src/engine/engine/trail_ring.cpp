// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the trail's point-set ring (moved from
// src/gow1/engine/trail.cpp).
#include <cmath>

#include "gow1/engine/trail.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

// @gow1 0014ba44 @gow2 0023e204
void trail_ring_clear(TrailRing* r) {
    for (int k = 0; k < 3; ++k) {
        be<f32>* p = r->sets[k].get();
        for (s32 i = 0; i < s32(r->count); ++i) {
            p[i * 4 + 3] = 0.0f;
            p[i * 4 + 0] = 0.0f;
            p[i * 4 + 1] = 0.0f;
            p[i * 4 + 2] = 0.0f;
        }
    }
    r->empty = 1;
}

// @gow1 0014bab0 @gow2 0023e270 @gow1 0014bb4c @gow2 0023e30c
void trail_ring_free(TrailRing* r) {
    for (int k = 0; k < 3; ++k) mem::free_checked(r->sets[k].get());
    if (r->quad) mem::free_checked(r->quad.get());
    if (r->lin) mem::free_checked(r->lin.get());
}

// @gow1 0014bbe8 @gow2 0023e3a8 @gow1 0014bc94 @gow2 0023e454
void trail_ring_init(TrailRing* r, s32 count) {
    r->count = count;
    const u32 bytes = u32(count) << 4;
    for (int k = 0; k < 3; ++k) r->sets[k] = static_cast<be<f32>*>(mem::alloc(bytes));
    r->quad = static_cast<be<f32>*>(mem::alloc(bytes));
    r->lin = static_cast<be<f32>*>(mem::alloc(bytes));
    trail_ring_clear(r);
}

// @gow1 0014bd40 @gow2 0023e6b0
void trail_ring_latest(const TrailRing* r, be<f32>* out) {
    const be<f32>* p = r->sets[2].get();
    for (s32 i = 0; i < s32(r->count); ++i)
        for (int c = 0; c < 4; ++c) out[i * 4 + c] = f32(p[i * 4 + c]);
}

// @gow1 0014bd98 @gow2 0023e5bc  after a clear the set goes into all three slots; otherwise the oldest slot is reused for it
void trail_ring_push(TrailRing* r, const be<f32>* pts) {
    if (u32(r->empty)) {
        for (int k = 0; k < 3; ++k) {
            be<f32>* d = r->sets[k].get();
            for (s32 i = 0; i < s32(r->count); ++i)
                for (int c = 0; c < 4; ++c) d[i * 4 + c] = f32(pts[i * 4 + c]);
        }
        r->empty = 0;
        return;
    }
    be<f32>* oldest = r->sets[0].get();
    r->sets[0] = r->sets[1].get();
    r->sets[1] = r->sets[2].get();
    r->sets[2] = oldest;
    for (s32 i = 0; i < s32(r->count); ++i)
        for (int c = 0; c < 4; ++c) oldest[i * 4 + c] = f32(pts[i * 4 + c]);
}

// @gow1 0014be8c @gow2 0023e500  u is the step's fraction of the last frame, so the curve is read between sets 1 and 2
void trail_ring_eval(f32 u, const TrailRing* r, be<f32>* out) {
    const f32 x = u + 1.0f;
    const f32 x2 = x * x;
    const be<f32>* s0 = r->sets[0].get();
    const be<f32>* lin = r->lin.get();
    const be<f32>* quad = r->quad.get();
    for (s32 i = 0; i < s32(r->count); ++i) {
        for (int c = 0; c < 4; ++c) {
            const s32 k = i * 4 + c;
            out[k] = std::fmaf(x2, f32(quad[k]), std::fmaf(x, f32(lin[k]), f32(s0[k])));
        }
    }
}

// @gow1 0014cd38 @gow2 0023f060  the quadratic through the three sets
void trail_ring_fit(TrailRing* r) {
    for (s32 i = 0; i < s32(r->count); ++i) {
        const be<f32>* p0 = r->sets[0].get() + i * 4;
        const be<f32>* p1 = r->sets[1].get() + i * 4;
        const be<f32>* p2 = r->sets[2].get() + i * 4;
        be<f32>* quad = r->quad.get() + i * 4;
        be<f32>* lin = r->lin.get() + i * 4;
        for (int c = 0; c < 4; ++c) {
            const f32 d1 = f32(p0[c]) - f32(p1[c]);
            const f32 d2 = f32(p0[c]) - f32(p2[c]);
            const f32 a = (d2 - (d1 + d1)) * -0.5f;
            quad[c] = a;
            lin[c] = -(d1 + a);
        }
    }
}

}  // namespace gowc::engine
