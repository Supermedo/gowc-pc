// SuperMedo God of War Collection PC - decompiled GOW1: emitter motion (see emitter_motion.h).
#include "gow1/particle/emitter_motion.h"

#include <cmath>

#include "gow1/mem/heap.h"

namespace gowc::particle {

ParticleScratch g_particle_scratch;                                 // @gow1 006d173c
ParticleScratch* const g_particle_scratch_ref = &g_particle_scratch;   // @gow1 004d71a8 @gow2 005178b8

namespace {

void set_identity(engine::Mat4* m) {
    for (int i = 0; i < 16; ++i) m->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}

}  // namespace

// @gow1 0014ba34 @gow2 0023e1f4
void motion_add_time(EmitterMotion* m, f32 dt) { m->dt_acc = f32(m->dt_acc) + dt; }

// @gow1 0014c494 @gow2 0023ebc4
void motion_reset(EmitterMotion* m) {
    set_identity(&m->prev);
    set_identity(&m->cur);
    m->dt_prev = 0.0f;
    m->first = 1;
    m->dt_acc = 0.0f;
    m->dt = 0.0f;
}

// @gow1 0014c554 @gow2 0023ec84 @gow1 0014c560 @gow2 0023ec90
void motion_init(EmitterMotion* m, const MotionConfig* cfg) {
    m->cfg = cfg;
    motion_reset(m);
}

// @gow1 001ed21c
EmitterMotion* motion_create() {
    auto* m = static_cast<EmitterMotion*>(mem::heap_alloc(mem::heap_current(), sizeof(EmitterMotion), 0x10));
    if (!m) return nullptr;
    motion_init(m, reinterpret_cast<const MotionConfig*>(g_00563a64));
    return m;
}

// @gow1 0014c56c @gow2 0023ec9c
void motion_push(EmitterMotion* m, const engine::Mat4* now) {
    ParticleScratch& s = g_particle_scratch;
    if (m->first) {
        s.base = *now;
        m->prev = s.base;
        m->cur = s.base;
        m->first = 0;
        m->dt_prev = f32(m->dt_acc);
        m->dt = f32(m->dt_acc);
        return;
    }
    s.base = m->prev;
    m->prev = m->cur;
    m->cur = *now;
    const f32 acc = m->dt_acc;
    m->dt_prev = f32(m->dt);
    m->dt_acc = 0.0f;
    m->dt = acc;
}

// @gow1 0014c290 @gow2 0023e898
bool motion_moved(const EmitterMotion* m) {
    for (int i = 0; i < 16; ++i)
        if (f32(m->prev.m[i]) != f32(m->cur.m[i])) return true;
    return false;
}

// @gow1 0014bfcc @gow2 0023e78c  rotation: the 3x3 difference's length; translation: the xyz difference's length
s32 motion_steps(const EmitterMotion* m) {
    f32 d[16];
    for (int i = 0; i < 16; ++i) d[i] = f32(m->cur.m[i]) - f32(m->prev.m[i]);
    const f32 c04 = std::fmaf(d[0], d[0], d[4] * d[4]);
    const f32 c15 = std::fmaf(d[1], d[1], d[5] * d[5]);
    const f32 c26 = std::fmaf(d[2], d[2], d[6] * d[6]);
    const f32 t01 = std::fmaf(d[12], d[12], d[13] * d[13]);
    const f32 c0 = std::fmaf(d[8], d[8], c04);
    const f32 c1 = std::fmaf(d[9], d[9], c15);
    const f32 c2 = std::fmaf(d[10], d[10], c26);
    const f32 t = std::fmaf(d[14], d[14], t01);
    const MotionConfig* cfg = m->cfg.get();
    const f32 pos = std::sqrt(t) * f32(cfg->pos_weight);
    const f32 rot = std::sqrt(c2 + (c0 + c1));
    return s32(std::fmaf(rot, f32(cfg->rot_weight), pos));
}

// @gow1 0014c930
// The quadratic through base (u = 0), prev (u = a) and cur (u = b = a + dt): with d1 = base - prev,
// d2 = base - cur: quad = (a d2 - b d1) / ((a - b) a b), lin = (a^2 quad + d1) * (-1 / a). A zero a or b
// becomes 1e-5 (and -1/a then -100000).
void motion_fit(const EmitterMotion* m) {
    f32 a = m->dt_prev;
    f32 b = a + f32(m->dt);
    f32 inv;
    if (a != 0.0f) {
        inv = -1.0f / a;
    } else {
        a = 1e-5f;
        inv = -100000.0f;
    }
    if (b == 0.0f) b = 1e-5f;
    ParticleScratch& s = g_particle_scratch;
    const f32 den = (a - b) * (a * b);
    for (int i = 0; i < 16; ++i) {
        const f32 base = s.base.m[i];
        const f32 d1 = base - f32(m->prev.m[i]);
        const f32 d2 = base - f32(m->cur.m[i]);
        const f32 q = std::fmaf(a, d2, -(b * d1)) / den;
        s.quad.m[i] = q;
        s.lin.m[i] = std::fmaf(a, a * q, d1) * inv;
    }
}

// @gow1 0014c0d8 @gow2 0023e9c0
void motion_eval(f32 t, const EmitterMotion* m, engine::Mat4* out) {
    const ParticleScratch& s = g_particle_scratch;
    const f32 u = std::fmaf(t, f32(m->dt), f32(m->dt_prev));
    const f32 u2 = u * u;
    for (int i = 0; i < 16; ++i)
        out->m[i] = std::fmaf(u2, f32(s.quad.m[i]), std::fmaf(u, f32(s.lin.m[i]), f32(s.base.m[i])));
}

// @gow1 0014bf48
void motion_velocity(engine::Vec4* out, const EmitterMotion* m, f32 t) {
    const f32 dt = m->dt;
    if (!(dt > 0.0f)) {
        out->w = 0.0f;
        out->x = 0.0f;
        out->y = 0.0f;
        out->z = 0.0f;
        return;
    }
    const ParticleScratch& s = g_particle_scratch;
    f32 u = std::fmaf(dt, t, f32(m->dt_prev));
    u = u + u;
    out->w = std::fmaf(u, f32(s.quad.m[15]), f32(s.lin.m[15]));
    out->x = std::fmaf(u, f32(s.quad.m[12]), f32(s.lin.m[12]));
    out->y = std::fmaf(u, f32(s.quad.m[13]), f32(s.lin.m[13]));
    out->z = std::fmaf(u, f32(s.quad.m[14]), f32(s.lin.m[14]));
}

}  // namespace gowc::particle
