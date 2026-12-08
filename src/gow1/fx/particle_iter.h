// SuperMedo God of War Collection PC - decompiled GOW1: the walk over a particle system's live particles that
// the systems' own frame callbacks use (C13Part::frame_fn: the weather, 0xbfe4c, the player's 0xd5c04).
//
// The iterator steps block by block through C13Part::block_head and particle by particle through each
// block. A particle format code (engine/c13_part.h, particle/particle_writer.h) picks its base by its low
// 2 bits: reads come from base[2 + (code & 3)] (stream 0, the LAST frame's stream-1 copy, the scratch
// area), writes go to base[2 - (code & 3)] (stream 0, THIS frame's stream-1 copy, the scratch area).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/c13_part.h"
#include "gow1/particle/particle_writer.h"

namespace gowc::fx {

struct BlockIter {
    u8 scratch[0x10];                   // 0x00 what code base 2 reads / writes
    be<u32> base[6];                    // 0x10 [0] this, [1] this frame's stream-1 copy, [2] stream 0,
                                        //      [3] the last frame's copy, [4] this, [5] stream-0 qwords
                                        //      per particle (format[9])
    be<u32> stride1;                    // 0x28 stream-1 qwords per particle (format[10])
    be<s32> count;                      // 0x2c particles left in this block
    be<f32> step;                       // 0x30 added to each block's birth time
    u8 format[12];                      // 0x34 the system's format (C13Part +0x148)
    bep<engine::C13Part> part;          // 0x40
    bep<particle::ParticleBlock> block; // 0x44 the block being walked (null: done)
};
GOWC_SIZE(BlockIter, 0x48);

// the bases for the iterator's current block (its first live particle); the block ages by `step`
void block_iter_setup(BlockIter* it);                                   // 0x195810
// starts at the system's first block (which must exist: the frame calls frame_fn only then)
void block_iter_begin(BlockIter* it, engine::C13Part* part, f32 step);  // 0x195bcc / 0x1958ec

inline be<f32>* block_iter_read(BlockIter& it, u8 code, u8 align_mask) {
    return ptr<be<f32>>(u32(it.base[2 + (code & 3)]) + (code & align_mask));
}
inline be<f32>* block_iter_write(BlockIter& it, u8 code, u8 align_mask) {
    return ptr<be<f32>>(u32(it.base[2 - (code & 3)]) + (code & align_mask));
}

// The next particle (every caller inlines this): at the end of a block, the next block (setup) or the end
// of the chain (block = null).
inline void block_iter_next(BlockIter& it) {
    const s32 n = s32(it.count) - 1;
    it.base[2] = u32(it.base[2]) + u32(it.base[5]) * 16;
    it.base[1] = u32(it.base[1]) + u32(it.stride1) * 16;
    it.base[3] = u32(it.base[3]) + u32(it.stride1) * 16;
    it.count = n;
    if (n != 0) return;
    const u32 next = u32(it.block->next);
    it.block = ptr<particle::ParticleBlock>(next);
    if (next != 0) block_iter_setup(&it);
}

}  // namespace gowc::fx
