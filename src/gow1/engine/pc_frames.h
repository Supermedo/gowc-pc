// SuperMedo God of War Collection PC - PC code, no PS3 counterpart (GOW1's copy of src/gow2/engine/pc_frames2.h). With
// an unlocked frame rate a frame is shorter than the PS3's 1/60 s, so the game code that eases or decays by a fixed
// share a frame (written for 60 frames a second) would run faster: animation blends, creatures turning, the camera.
// These turn such a per-frame share into the share for this frame's length: the same change per 1/60 s of game time
// as on the PS3. With the frame rate locked they give the PS3's constants unchanged.
#pragma once

#include <cmath>

#include "gowc/types.h"

namespace gowc::engine {

extern f32 g_pc_frames;   // this frame's length in 60 Hz frames when unlocked, else 1 (subsystems.cpp)

// "k of the way a frame": 1 - (1 - k)^frames
inline f32 pc_ease(f32 k) {
    const f32 n = g_pc_frames;
    if (n == 1.0f) return k;
    if (!(k < 1.0f)) return k;
    if (!(k > 0.0f)) return k;
    return 1.0f - std::pow(1.0f - k, n);
}

// "times d a frame": d^frames
inline f32 pc_decay(f32 d) {
    const f32 n = g_pc_frames;
    if (n == 1.0f || !(d > 0.0f)) return d;
    return std::pow(d, n);
}

// a share of the way k a 60 Hz frame that the PS3 code scales by the frame's length r (in 60 Hz frames, at most 1):
// r * k. At an unlocked frame rate (r < 1) that falls short (k = 1, a snap, only turns a third of the way at
// 180 FPS); the share for this frame's length instead: 1 - (1 - k)^r (k 1 or more: all the way)
inline f32 pc_share(f32 k, f32 r) {
    if (g_pc_frames == 1.0f || !(r < 1.0f) || !(r > 0.0f)) return r * k;
    if (!(k < 1.0f)) return 1.0f;
    if (!(k > 0.0f)) return 0.0f;
    return 1.0f - std::pow(1.0f - k, r);
}

// a growth by g a 60 Hz frame that the PS3 code scales by the frame's length r: 1 + r * (g - 1); unlocked (r < 1)
// the growth for this frame's length instead: g^r
inline f32 pc_grow(f32 g, f32 r) {
    if (g_pc_frames == 1.0f || !(r < 1.0f) || !(r > 0.0f) || !(g > 0.0f)) return std::fmaf(r, g - 1.0f, 1.0f);
    return std::pow(g, r);
}

}  // namespace gowc::engine
