// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2 (same code): the particle walk the particle systems'
// own frame callbacks use (gow1/fx/particle_iter.h). Moved from src/gow1/fx/weather.cpp so gow2
// (the hero's bubbles, 0x28c0b0) builds it.
#include "gow1/fx/particle_iter.h"

#include "gow1/engine/c13_part.h"
#include "gow1/particle/particle_writer.h"

extern "C" {
extern gowc::be<gowc::u32> g_006d0a24;   // which stream-1 copy this frame writes
}

namespace gowc::fx {

using engine::C13Part;

// @gow1 00195810 @gow2 0028bde0
void block_iter_setup(BlockIter* it) {
    particle::ParticleBlock* b = it->block.get();
    C13Part* p = it->part.get();
    const s32 first = s16(b->_28);
    const u32 first16 = u32(first) << 4;
    const u32 data = addr_of(b) + 0x30;
    it->count = s32(s16(b->used)) - first;
    it->base[2] = data + (u32(s32(s16(b->qwords))) << 5) + first16;
    const bool two_copies = engine::c13_format(p)[0xb] & 1;
    const u32 last = two_copies ? u32(p->_158) : 0u;
    it->base[3] = data + (u32(s32(last) * s32(s16(b->qwords))) << 4) + first16;
    const u32 cur = two_copies ? u32(g_006d0a24) : 0u;
    it->base[1] = data + (u32(s32(cur) * s32(s16(b->qwords))) << 4) + first16;
    b->birth = f32(b->birth) + f32(it->step);
}

// @gow1 00195bcc @gow2 0028c178 @gow1 001958ec @gow2 0028c0b0
void block_iter_begin(BlockIter* it, C13Part* part, f32 step) {
    const u8* fmt = engine::c13_format(part);
    for (int k = 0; k < 12; ++k) it->format[k] = fmt[k];
    it->step = step;
    it->base[5] = it->format[9];
    it->stride1 = it->format[10];
    it->part = part;
    it->base[0] = addr_of(it);
    it->base[4] = addr_of(it);
    it->block = ptr<particle::ParticleBlock>(u32(part->block_head));
    block_iter_setup(it);
}

}  // namespace gowc::fx
