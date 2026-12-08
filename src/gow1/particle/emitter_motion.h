// SuperMedo God of War Collection PC - decompiled GOW1: emitter motion. An emitter that moves fast (or whose
// owner is animated) keeps its last two matrices and the time between them; through the matrix of this
// frame a quadratic in time is fitted (into the shared scratch), so a frame's particles can be spread
// along the curve instead of all starting at the current matrix.
#pragma once
#include "gowc/game.h"
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::particle {

// how many sub-steps a frame's motion needs: rotation change * [0] + translation change * [1]
struct MotionConfig {
    be<f32> rot_weight;   // 0x00
    be<f32> pos_weight;   // 0x04
};

struct EmitterMotion {
    engine::Mat4 prev;           // 0x00
    engine::Mat4 cur;            // 0x40
    u8 first;                    // 0x80 nothing recorded yet
    u8 _81[3];
    be<f32> dt_prev;             // 0x84 the time from the scratch's base matrix to prev
    be<f32> dt;                  // 0x88 ... from prev to cur
    be<f32> dt_acc;              // 0x8c time since cur (the frame steps add up here)
    bep<const MotionConfig> cfg; // 0x90
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(EmitterMotion, first, 0x80);
GOWC_OFFSET(EmitterMotion, dt_prev, 0x84);
GOWC_OFFSET(EmitterMotion, cfg, 0x90);
#pragma clang diagnostic pop
GOWC_SIZE(EmitterMotion, 0x94);

// The emitters' shared scratch (0x6d173c, reached through the data word 0x4d71a8): the fitted curve
// m(u) = base + u * lin + u^2 * quad and the emitter's matrix of this frame.
struct ParticleScratch {
    engine::Mat4 base;   // 0x00 (also the oldest of the three matrices the curve goes through)
    engine::Mat4 lin;    // 0x40
    engine::Mat4 quad;   // 0x80
#if GOWC_GAME == 2
    engine::Vec4 vel_from;   // 0xc0 GOW2 only: the motion's velocity at the frame start and end (GOW2's
    engine::Vec4 vel_to;     // 0xd0   motion_velocity2 0x23e708 lerps them; its fit 0x23f188 writes them)
#endif
    engine::Mat4 cur;    // 0xc0 the emitting matrix (in the particle system's space) (GOW2 0xe0)
    engine::Mat4 vel;    // 0x100 the velocities' matrix (the scaled shapes: rotation only) (GOW2 0x120; its
                         //   row 3 gets the velocity offset, 0x2e7c98)
};
GOWC_SIZE(ParticleScratch, GOWC_PICK(0x140, 0x160));
extern ParticleScratch g_particle_scratch;   // 0x6d173c


void motion_add_time(EmitterMotion* m, f32 dt);                    // 0x14ba34
void motion_reset(EmitterMotion* m);                               // 0x14c494
void motion_init(EmitterMotion* m, const MotionConfig* cfg);       // 0x14c554
EmitterMotion* motion_create();                                    // 0x1ed21c
// shift in this frame's matrix (the scratch base gets the oldest one)
void motion_push(EmitterMotion* m, const engine::Mat4* now);       // 0x14c56c
bool motion_moved(const EmitterMotion* m);                         // 0x14c290 prev != cur
s32 motion_steps(const EmitterMotion* m);                          // 0x14bfcc
void motion_fit(const EmitterMotion* m);                           // 0x14c930 the scratch's lin/quad
// the curve at frame fraction t (0..1 of dt) into out
void motion_eval(f32 t, const EmitterMotion* m, engine::Mat4* out);      // 0x14c0d8
// the curve's translation velocity at t (0 when dt <= 0)
void motion_velocity(engine::Vec4* out, const EmitterMotion* m, f32 t);  // 0x14bf48

}  // namespace gowc::particle

// the motion tweaks (16 bytes, set by boot/data_static_init.cpp: 0.5, 1, 4, 4)
extern "C" gowc::u8 g_00563a64[];
