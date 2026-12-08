// SuperMedo God of War Collection PC - SCR_GhostTrail's state (ghost_trail_b.cpp; GOW2's own functions in
// src/gow2/game/ghost_trail2.cpp use the same 0x24-byte state).
#pragma once

#include "gow1/engine/model.h"
#include "gow1/engine/object.h"
#include "gowc/game.h"
#include "gowc/types.h"

namespace gowc::game {

// a joint of the chain: its distance from the joint before it (the first: from the head) and its local
// matrix in the model
struct TrailSeg {
    be<f32> len;          // 0x00
    bep<engine::Mat4> joint;      // 0x04 an entry of Model::local_joints
};
GOWC_SIZE(TrailSeg, 0x8);

struct GhostTrail {
    bep<engine::Instance> instance;   // 0x00 the script object's owner
    be<s32> joint;            // 0x04 the head joint (the script's +0x46; GOW2 +0x2e)
    be<f32> length;           // 0x08 the chain's length (the sum of the segments)
    be<s32> seg_count;        // 0x0c
    bep<TrailSeg> segs;       // 0x10 nearest last
    bep<be<f32>> rots;        // 0x14 count quaternions (x, y, z, w), newest first
    bep<be<f32>> points;      // 0x18 count positions (x, y, z, w), newest first
    be<s32> count;            // 0x1c length / 8 + 3 (GOW2: length * 0.125 + 3 likewise)
    be<u32> on;               // 0x20 1 once made
};
GOWC_SIZE(GhostTrail, 0x24);

void trail_catmull(f32 out[4], f32 t, const be<f32>* a, const be<f32>* b, const be<f32>* c, const be<f32>* d);   // 0x6496c
void ghost_trail_dtor(GhostTrail* g);    // 0x64e60
void ghost_trail_reset(GhostTrail* g);   // 0x64ef8
f32 ghost_trail_measure(GhostTrail* g);  // 0x65114
void ghost_trail_run_state(GhostTrail* g);   // 0x66268
#if GOWC_GAME == 2
void ghost_trail_frame2(GhostTrail* g);   // 0x10dc1c (src/gow2/game/ghost_trail2.cpp)
#endif

}  // namespace gowc::game
