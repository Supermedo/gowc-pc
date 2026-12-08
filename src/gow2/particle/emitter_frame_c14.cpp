// SuperMedo God of War Collection PC - decompiled GOW2: the emitter's start point and its axis
// through the emitting matrix (GOW1 src/gow1/particle/emitter_b.cpp emitter_frame 0x1edb00). The same code on GOW2's
// layouts (emitter offset +0x78, velocity offset +0x88, params +0x98; the scratch's emitting matrix at +0xe0): the
// headers pick them. No caller. Checked against the asm.
#include <cmath>

#include "gow1/particle/emitter.h"
#include "gow1/particle/emitter_motion.h"

namespace gowc::particle {

// @gow2 002ceba4
void emitter_frame2(const Emitter* e, engine::Vec4* pos, engine::Vec4* dir) {
    const engine::Mat4& c = g_particle_scratch.cur;   // (read through the pointer 0x4d71a8)
    auto m = [&c](u32 i) { return f32(c.m[i]); };
    const f32 px = f32(e->offset.x) + m(12), py = f32(e->offset.y) + m(13);
    const f32 pz = f32(e->offset.z) + m(14), pw = f32(e->offset.w) + m(15);
    pos->x = px;
    pos->y = py;
    pos->z = pz;
    pos->w = pw;
    const be<f32>* d = e->params->dir;
    const f32 dx = d[0], dy = d[1], dz = d[2];
    const f32 x = std::fmaf(dz, m(8), std::fmaf(dx, m(0), dy * m(4)));
    const f32 y = std::fmaf(dz, m(9), std::fmaf(dx, m(1), dy * m(5)));
    const f32 z = std::fmaf(dz, m(10), std::fmaf(dx, m(2), dy * m(6)));
    const f32 w = std::fmaf(dz, m(11), std::fmaf(dx, m(3), dy * m(7)));
    dir->x = std::fmaf(m(12), 0.0f, x) + f32(e->vel_offset.x);
    dir->y = std::fmaf(m(13), 0.0f, y) + f32(e->vel_offset.y);
    dir->z = std::fmaf(m(14), 0.0f, z) + f32(e->vel_offset.z);
    dir->w = std::fmaf(m(15), 0.0f, w) + f32(e->vel_offset.w);
}

}  // namespace gowc::particle
