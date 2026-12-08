// SuperMedo God of War Collection PC - decompiled GOW1: the particle writer. A particle system (class 19,
// engine/c13_part.h) keeps its live particles in a chain of pool blocks; an emitter asks for n new
// particles and fills them through a ParticleWriter, batch by batch (one batch per block).
//
// A block: a 0x30-byte header, then stream 1 (block_qwords qwords), a second copy area of the same size,
// then stream 0. A particle has format[9] qwords in stream 0 and format[10] in stream 1. Each field of the
// particle format is a byte: the low 2 bits pick the base (writer->stream[code & 3]: 0/1 the streams,
// 2 the writer itself = a scratch area, 3 the stream-0 stride), the rest is the byte offset.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/c13_part.h"

namespace gowc::particle {

// the header of a particle block (from the system manager's pool, mgr->+0x50 shared +4)
struct ParticleBlock {
    be<f32> seed[4];          // 0x00 the system's random seed when the block was started
    be<f32> center[3];        // 0x10 the sphere around its particles (render frame begin, c13_frame.cpp)
    be<f32> radius;           // 0x1c (-1: none yet)
    be<u32> next;             // 0x20 the next block (C13Part::block_head chain)
    be<f32> birth;            // 0x24 C13Part +0x168
    be<s16> _28, _2a;         // 0x28
    be<s16> used;             // 0x2c particles written so far
    be<s16> qwords;           // 0x2e C13Part::block_qwords
};
GOWC_SIZE(ParticleBlock, 0x30);

struct ParticleWriter {
    u8 scratch[0x10];               // 0x00 what code base 2 writes into
    be<u32> stream[4];              // 0x10 stream 0, stream 1, this writer, the stream-0 stride (qwords)
    be<u32> stride1;                // 0x20 qwords per particle of stream 1
    be<s32> count;                  // 0x24 particles left in this batch
    be<f32> birth;                  // 0x28 the block's +0x24
    bep<const u8> format;           // 0x2c the system's format (C13Part +0x148)
    bep<ParticleBlock> block;       // 0x30
    bep<engine::C13Part> system;    // 0x34
    be<s32> remaining;              // 0x38 particles still wanted after this batch
    be<u32> copy_src;               // 0x3c a batch's stream-1 records, copied when it is done
    be<u32> copy_dst;               // 0x40   (format[0xb] bit 0)
    be<s32> copy_qwords;            // 0x44
};
GOWC_SIZE(ParticleWriter, 0x48);

// the address of a field for format code `code` (align_mask 0xfc for a float, 0xf0 for a vector)
inline be<f32>* writer_field(ParticleWriter& w, u8 code, u8 align_mask) {
    return ptr<be<f32>>(u32(w.stream[code & 3]) + (code & align_mask));
}

// Step to the next particle; at the end of a batch copy stream 1 if asked and start the next batch.
// Returns the particles left in the (possibly new) batch. Every emitter inlines this.
s32 writer_advance(ParticleWriter& w);

void writer_begin(ParticleWriter* w, engine::C13Part* system, s32 count);   // 0x19682c
void writer_next_batch(ParticleWriter* w);                                  // 0x19678c

// what part_alloc_particles hands out
struct ParticleSpan {
    f32 birth;     // block +0x24
    u32 stream0;   // the first new particle in stream 0
    u32 stream1;   // ... in stream 1
    u32 copy;      // the matching place in the copy area
    u32 block;
};
// up to `want` new particles in the system's current block (a new block when it is full)
s32 part_alloc_particles(engine::C13Part* p, s32 want, ParticleSpan* out);   // 0x1964f4
// the system's random seed advanced `times` steps (x -> (x * 65536 * 75 mod 65537) / 65536)
void rand_stir(be<f32>* out, const f32 in[4], s32 times);                    // 0x1963f8
ParticleBlock* part_block_alloc(engine::ObjClass* mgr);                       // 0x197714

// rebuild the system's world matrix if stale; keeps the old translation in +0x11c and, unless the
// definition says so (flags 0x10 / 0x20), drops the rotation and/or the translation
bool part_update_world(engine::C13Part* p, u64 stamp);   // 0x196968
// 1 near the camera, falling to 0 between the definition's fade distances (1 when it has none)
f32 part_camera_fade(engine::C13Part* p);                 // 0x196a64
// the smallest camera distance (scaled by the camera's focal length) of every view to (x, y, z),
// times 1/16; 6250 with no view
f32 nearest_camera_distance(f32 x, f32 y, f32 z);

}  // namespace gowc::particle
