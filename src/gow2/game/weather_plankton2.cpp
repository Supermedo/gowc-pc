// SuperMedo God of War Collection PC - decompiled GOW2: SCR_Weather's plankton particles' frame (GOW1
// src/gow1/fx/weather.cpp weather_plankton_frame 0x9fff4 with drift_jittered inlined; the same code, its jitter
// generator a function-local static at 0x58ddf8 instead of GOW1's 0x53afe0). GOW2's only filled weather kind is
// plankton (kind 2; weather2.cpp hangs this frame on the kind's particle part, C13Part +0x180). The weather state is
// GOW1's 0x98-byte layout (weather2.cpp's header).
#include <cmath>

#include "gowc/types.h"
#include "gow1/engine/c13_part.h"
#include "gow1/fx/particle_iter.h"

namespace gowc::media {
void random_vec4(be<f32>* out);   // 0x2b7a08 (gow1/platform/random_vec.cpp)
}

namespace gowc::game {

// a random point generator: the point the seed picks in the box, then the seed steps (GOW1 weather.cpp's RandBox)
struct RandBox2 {
    be<f32> seed[4];   // 0x00 in (0, 1]
    be<f32> lo[4];     // 0x10
    be<f32> size[4];   // 0x20
};
// the frame's function-local static: guard byte, then the generator
struct RandBoxStatic2 {
    u8 made;           // 0x00
    u8 _pad[7];
    RandBox2 box;      // 0x08
};
static_assert(sizeof(RandBoxStatic2) == 0x38);

}  // namespace gowc::game

extern "C" {
extern gowc::game::RandBoxStatic2 g_0058ddf8;   // the plankton frame's jitter generator (0x38 bytes)
}

namespace gowc::game {

namespace {

be<f32>& wf(u8* p, u32 off) { return *reinterpret_cast<be<f32>*>(p + off); }

f32 lt_pick(f32 a, f32 b) { return a < b ? a : b; }
f32 gt_pick(f32 a, f32 b) { return a > b ? a : b; }

f32 stir(f32 x) {
    const s32 n = s32(std::fmaf(x, 65536.0f, 0.5f));
    const s32 m = s32(u32(n) * 75u);
    return f32(m % 65537) * (1.0f / 65536.0f);
}

void rand_box_next(RandBox2& b, f32 out[4]) {
    for (int k = 0; k < 4; ++k) out[k] = std::fmaf(f32(b.seed[k]), f32(b.size[k]), f32(b.lo[k]));
    f32 next[4];
    for (int k = 0; k < 4; ++k) next[k] = stir(b.seed[k]);
    for (int k = 0; k < 4; ++k) b.seed[k] = next[k];
}

f32 limit_step(f32 size, f32 m) { return -lt_pick(size, -lt_pick(size, m)); }

}  // namespace

// @gow2 00141518  (GOW1 weather_plankton_frame 0x9fff4) plankton's frame: the particles move with the wind step
// (the state's +0x10, each component kept within one box edge either way), each velocity gets a jitter of +-0.005
// (x, y, z) and is clamped to +-0.05, the place wraps back into the box (+0x30 .. +0x40), and the alpha is 0.5
// inside the area around the box centre (+0x60 .. +0x70 less +0, w within -100..100), else -1. Checked against the
// asm (only the scheduling and the static's address differ from GOW1's).
void weather_plankton_frame2(f32 step, u32 arg, engine::C13Part* part) {
    u8* s = ptr<u8>(arg);
    f32 lo[3], hi[3], size[3], st[4], alo[3], ahi[3];
    for (int k = 0; k < 3; ++k) {
        lo[k] = wf(s, 0x30 + k * 4);
        hi[k] = wf(s, 0x40 + k * 4);
        size[k] = hi[k] - lo[k];
    }
    const f32 sw = f32(wf(s, 0x4c)) - f32(wf(s, 0x3c));
    for (int k = 0; k < 3; ++k) st[k] = limit_step(size[k], wf(s, 0x10 + k * 4));
    st[3] = limit_step(sw, wf(s, 0x1c));
    for (int k = 0; k < 3; ++k) {
        alo[k] = f32(wf(s, 0x60 + k * 4)) - f32(wf(s, k * 4));
        ahi[k] = f32(wf(s, 0x70 + k * 4)) - f32(wf(s, k * 4));
    }
    RandBoxStatic2& jitter = g_0058ddf8;
    if (!jitter.made) {
        static const f32 jlo[4] = {-0.005f, -0.005f, -0.005f, 0.0f};
        static const f32 jsize[4] = {0.01f, 0.01f, 0.01f, 0.0f};
        media::random_vec4(jitter.box.seed);
        for (int k = 0; k < 4; ++k) {
            jitter.box.lo[k] = jlo[k];
            jitter.box.size[k] = jsize[k];
        }
        jitter.made = 1;
    }
    static const f32 vlo[4] = {-0.05f, -0.05f, -0.05f, 0.0f};
    static const f32 vhi[4] = {0.05f, 0.05f, 0.05f, 0.0f};
    fx::BlockIter it;
    fx::block_iter_begin(&it, part, step);
    while (it.block) {
        const be<f32>* p = fx::block_iter_read(it, it.format[1], 0xf0);
        const be<f32>* v = fx::block_iter_read(it, it.format[2], 0xf0);
        f32 j[4];
        rand_box_next(jitter.box, j);
        f32 nv[4];
        for (int k = 0; k < 4; ++k) nv[k] = gt_pick(f32(v[k]) + j[k], vlo[k]);
        for (int k = 0; k < 4; ++k) nv[k] = lt_pick(nv[k], vhi[k]);
        const f32 moved[3] = {f32(p[0]) + (nv[0] + st[0]), f32(p[1]) + (nv[1] + st[1]), f32(p[2]) + (nv[2] + st[2])};
        const f32 w = f32(p[3]) + (nv[3] + st[3]);
        f32 q[3];
        for (int k = 0; k < 3; ++k) {
            q[k] = moved[k];
            if (moved[k] > hi[k]) q[k] = moved[k] - size[k];
        }
        for (int k = 0; k < 3; ++k)
            if (q[k] < lo[k]) q[k] = q[k] + size[k];
        f32 c[3];
        for (int k = 0; k < 3; ++k) c[k] = alo[k] < q[k] ? q[k] : alo[k];
        f32 cw = gt_pick(w, -100.0f);
        for (int k = 0; k < 3; ++k) c[k] = lt_pick(c[k], ahi[k]);
        cw = lt_pick(cw, 100.0f);
        const bool inside = c[0] == q[0] && c[1] == q[1] && c[2] == q[2] && cw == w;
        *fx::block_iter_write(it, it.format[0], 0xfc) = inside ? 0.5f : -1.0f;
        be<f32>* out = fx::block_iter_write(it, it.format[1], 0xf0);
        out[2] = q[2];
        out[0] = q[0];
        out[1] = q[1];
        be<f32>* ov = fx::block_iter_write(it, it.format[2], 0xf0);
        ov[2] = nv[2];
        ov[0] = nv[0];
        ov[1] = nv[1];
        fx::block_iter_next(it);
    }
}

// the descriptor C13Part +0x180 points at (GOW1 g_plankton_frame)
extern const engine::C13PartFrameFn g_plankton_frame2;
const engine::C13PartFrameFn g_plankton_frame2 = {weather_plankton_frame2};

}  // namespace gowc::game
