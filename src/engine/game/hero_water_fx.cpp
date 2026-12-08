// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the hero's water effects' particles. Moved
// here from src/gow1/game/player.cpp (hero_bubbles_fill 0xd523c, hero_ripples_emit 0xd63a0 and
// its to_int); GOW2's 0xdf094 / 0xe02d0 (src/gow2/game/player2.cpp) are the same code. The callers pass the
// HeroBubbles / HeroRipples emitter (+4) and, for the ripples, their carried fraction (+0x10).
#include "engine/game/hero_water_fx.h"

#include "gow1/particle/particle_writer.h"

namespace gowc::engine {

namespace {
// fctiwz: saturating, NaN to INT_MIN
s32 to_int(f32 x) {
    if (!(x == x)) return s32(0x80000000u);
    if (x >= 2147483648.0f) return 0x7fffffff;
    if (x <= -2147483648.0f) return s32(0x80000000u);
    return s32(x);
}
}  // namespace

// inline body of GOW1 hero_bubbles_fill 0xd523c / GOW2 0xdf094
void hero_bubbles_fill_part(C13Part* part) {
    particle::ParticleWriter w;
    particle::writer_begin(&w, part, s32(*reinterpret_cast<be<s32>*>(reinterpret_cast<u8*>(part) + 0x15c)));
    for (s32 n = w.count; n != 0;) {
        const u8* fmt = w.format.get();
        *particle::writer_field(w, fmt[0], 0xfc) = f32(w.birth) - 1.0f;
        be<f32>* v = particle::writer_field(w, fmt[1], 0xf0);
        v[2] = 0.0f;
        v[0] = 0.0f;
        v[1] = 0.0f;
        v = particle::writer_field(w, fmt[2], 0xf0);
        v[2] = 0.0f;
        v[0] = 0.0f;
        v[1] = 0.0f;
        n = particle::writer_advance(w);
    }
}

// inline body of GOW1 hero_ripples_emit 0xd63a0 / GOW2 0xe02d0
void hero_ripples_emit_part(f32 rate, be<f32>* carry, C13Part* part, Vec4 pos) {
    const f32 acc = rate + f32(*carry);
    const s32 n = to_int(acc);
    const f32 whole = f32(n);
    *carry = acc - whole;
    if (!(whole >= 1.0f)) return;
    particle::ParticleWriter w;
    particle::writer_begin(&w, part, n);
    for (s32 k = w.count; k != 0;) {
        const u8* fmt = w.format.get();
        *particle::writer_field(w, fmt[0], 0xfc) = f32(w.birth) + 0.0f;
        be<f32>* v = particle::writer_field(w, fmt[1], 0xf0);
        v[2] = pos.z;
        v[0] = pos.x;
        v[1] = pos.y;
        v = particle::writer_field(w, fmt[2], 0xf0);
        v[2] = 0.0f;
        v[0] = 0.0f;
        v[1] = 0.0f;
        v = particle::writer_field(w, fmt[4], 0xf0);
        v[2] = 0.0f;
        v[0] = 1.0f;
        v[1] = 0.0f;
        v = particle::writer_field(w, fmt[5], 0xf0);
        v[2] = 1.0f;
        v[0] = 0.0f;
        v[1] = 0.0f;
        k = particle::writer_advance(w);
    }
}

}  // namespace gowc::engine
