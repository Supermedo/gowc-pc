// SuperMedo God of War Collection PC - decompiled GOW1: a blood emitter started (the
// MFX entries' blood, foe/combat_hit.cpp), next to blood_spots.cpp.
#include <cmath>

#include "gow1/engine/object.h"
#include "gow1/fx/particle_iter.h"
#include "gow1/mem/heap.h"

namespace gowc::game {

bep<void>& blood_state_word();            // blood_spots.cpp: g_blood.state (0x560970)
void blood_spots_construct_ext(void* s);  // blood_spots.cpp: blood_spots_construct 0xc018c
struct BloodParams;
extern BloodParams g_blood_params;        // blood_spots.cpp 0x50e81c "/GlobGame/BloodSpots" (+0x20 Emit Time)

namespace {
template <class T>
T& at(void* base, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(base) + off); }
}  // namespace

// @gow1 000c0544  the first idle one of the 16 emitters (0x2c bytes from +4: dir, pos, handle +0x20, joint
// +0x24, ms left +0x26, active +0x28) sprays from `pos` along `dir` on the handle's instance (joint, -1: its
// own matrix) for the tweaks' Emit Time (0x50e81c +0x20); the state (0x638 bytes) is made on first use;
// nothing happens with all 16 busy
void blood_spurt_start(u32 handle, s16 joint, engine::Vec4 dir, engine::Vec4 pos) {
    if (!blood_state_word()) {
        void* s = mem::alloc(0x638);
        blood_spots_construct_ext(s);
        blood_state_word() = s;
    }
    u8* st = static_cast<u8*>(blood_state_word().get());
    for (u32 i = 0; i < 16; ++i) {
        u8* e = st + 4 + i * 0x2c;
        if (at<u8>(e, 0x28) != 0) continue;
        if (at<u8>(e, 0x28) == 0) {
            at<u8>(e, 0x28) = 1;
            u8* now = static_cast<u8*>(blood_state_word().get());
            at<u8>(now, 0x634) = u8(at<u8>(now, 0x634) + 1);   // live emitters
        }
        at<be<f32>>(e, 0x00) = dir.x, at<be<f32>>(e, 0x04) = dir.y, at<be<f32>>(e, 0x08) = dir.z;
        at<be<f32>>(e, 0x0c) = dir.w;
        at<be<f32>>(e, 0x1c) = pos.w, at<be<f32>>(e, 0x10) = pos.x, at<be<f32>>(e, 0x14) = pos.y;
        at<be<f32>>(e, 0x18) = pos.z;
        at<be<u32>>(e, 0x20) = handle;
        at<be<s16>>(e, 0x24) = joint;
        at<be<u16>>(e, 0x26) = u16(at<be<u16>>(&g_blood_params, 0x20));
        return;
    }
}


// A particle system's own frame (C13Part::frame_fn) for falling drops, no system uses it in GOW1: each live
// particle's position (format[1]) moves by step x its velocity (format[2]), and the velocity is damped to
// (1 - 0.95 step) of itself
// @gow1 000bfe4c @gow2 000d3c38
void blood_drops_frame(f32 step, u32 /*arg*/, engine::C13Part* part) {
    fx::BlockIter it;
    fx::block_iter_begin(&it, part, step);
    while (it.block) {
        const f32 keep = std::fmaf(step, -0.95f, 1.0f);
        const be<f32>* p = fx::block_iter_read(it, it.format[1], 0xf0);
        const be<f32>* v = fx::block_iter_read(it, it.format[2], 0xf0);
        const f32 px = p[0], pz = p[2], py = p[1];
        const f32 vx = v[0], vz = v[2], vy = v[1];
        be<f32>* wp = fx::block_iter_write(it, it.format[1], 0xf0);
        wp[2] = std::fmaf(step, vz, pz);
        wp[0] = std::fmaf(step, vx, px);
        wp[1] = std::fmaf(step, vy, py);
        be<f32>* wv = fx::block_iter_write(it, it.format[2], 0xf0);
        wv[2] = keep * vz;
        wv[0] = keep * vx;
        wv[1] = keep * vy;
        fx::block_iter_next(it);
    }
}

}  // namespace gowc::game
