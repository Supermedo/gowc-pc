// SuperMedo God of War Collection PC - decompiled GOW1 + GOW2: the particle writer (see gow1/particle/particle_writer.h):
// a particle system's blocks, the random seed stirring, and the writer the emitters fill new particles through.
// Moved from src/gow1/particle/particle_writer.cpp. The games differ only in where a block comes
// from (part_block_alloc).
#include "gow1/particle/particle_writer.h"

#include <cmath>
#include <cstring>

#include "gow1/mem/heap.h"

namespace gowc::particle {

using engine::C13Part;

#if GOWC_GAME == 1
// @gow1 00197714  a block from the system manager's block pool (shared +4)
ParticleBlock* part_block_alloc(engine::ObjClass* mgr) {
    auto* shared = (*reinterpret_cast<bep<u8>*>(reinterpret_cast<u8*>(mgr) + 0x50)).get();
    return static_cast<ParticleBlock*>(mem::pool_alloc((*reinterpret_cast<bep<mem::Pool>*>(shared + 4)).get()));
}
// (GOW2: its own part_block_alloc 0x28e1f8 in src/gow2/particle/emitter2.cpp)
#endif

// @gow1 001963f8 @gow2 0028cad8
void rand_stir(be<f32>* out, const f32 in[4], s32 times) {
    f32 v[4] = {in[0], in[1], in[2], in[3]};
    for (s32 i = 0; i != times; ++i) {
        for (f32& x : v) {
            const s32 n = s32(std::fmaf(x, 65536.0f, 0.5f));
            const s32 m = s32(u32(n) * 75u);
            x = f32(m % 65537) * (1.0f / 65536.0f);
        }
    }
    out[3] = v[3];
    out[2] = v[2];
    out[1] = v[1];
    out[0] = v[0];
}

// @gow1 001964f4 @gow2 0028cbd4
s32 part_alloc_particles(C13Part* p, s32 want, ParticleSpan* out) {
    s32 n = want;
    if (s32(p->max_count) >= 0) {
        const s32 left = s32(p->max_count) - s32(p->emitted);
        if (want > left) n = left;
    }
    if (n == 0) return 0;

    auto* b = ptr<ParticleBlock>(u32(p->block_tail));
    if (!b || s32(s16(b->used)) == s32(p->block_records)) {
        b = part_block_alloc(p->mgr.get());
        if (!b) return 0;
        b->radius = -1.0f;
        b->used = 0;
        b->_28 = 0;
        b->_2a = 0;
        b->qwords = s16(u32(p->block_qwords));
        b->birth = f32(p->_168);
        b->seed[0] = f32(p->rand[0]);
        b->seed[1] = f32(p->rand[1]);
        b->seed[2] = f32(p->rand[2]);
        b->seed[3] = f32(p->rand[3]);
        if (auto* tail = ptr<ParticleBlock>(u32(p->block_tail))) {
            b->next = u32(tail->next);
            tail->next = addr_of(b);
        } else {
            p->block_head = addr_of(b);
            b->next = 0;
        }
        p->block_tail = addr_of(b);
    }

    const u8* fmt = engine::c13_format(p);
    const u32 base = addr_of(b) + 0x30;
    const s32 used = s16(b->used);
    const u32 s1 = u32(used * s32(fmt[10])) << 4;
    out->birth = f32(b->birth);
    out->stream1 = base + s1;
    out->stream0 = base + (u32(s32(s16(b->qwords))) << 5) + (u32(used * s32(fmt[9])) << 4);
    out->block = addr_of(b);
    out->copy = s1 + addr_of(b) + (u32(s32(s16(b->qwords))) << 4) + 0x30;

    const s32 room = s32(p->block_records) - s32(s16(b->used));
    if (n > room) n = room;
    const s32 draws = n * s32(u32(engine::c13_def(p)->pos_count));
    if (draws > 0) {
        const f32 seed[4] = {f32(p->rand[0]), f32(p->rand[1]), f32(p->rand[2]), f32(p->rand[3])};
        be<f32> next[4];
        rand_stir(next, seed, draws);
        p->rand[0] = f32(next[0]);
        p->rand[3] = f32(next[3]);
        p->rand[1] = f32(next[1]);
        p->rand[2] = f32(next[2]);
    }
    b->used = s16(n + s16(b->used));
    p->emitted = s32(p->emitted) + n;
    return n;
}

// @gow1 0019678c @gow2 0028ce6c
void writer_next_batch(ParticleWriter* w) {
    ParticleSpan s;
    const s32 n = part_alloc_particles(w->system.get(), s32(w->remaining), &s);
    w->birth = s.birth;
    w->count = n;
    w->remaining = s32(w->remaining) - n;
    w->stream[0] = s.stream0;
    w->block = ptr<ParticleBlock>(s.block);
    w->stream[1] = s.stream1;
    if (n != 0 && (w->format.get()[0xb] & 1)) {
        w->copy_src = s.stream1;
        w->copy_dst = s.copy;
        w->copy_qwords = n * s32(u32(w->stride1));
    }
}

// @gow1 0019682c @gow2 0028cf0c @gow1 00196864 @gow2 0028cf44
void writer_begin(ParticleWriter* w, C13Part* system, s32 count) {
    const u8* fmt = engine::c13_format(system);
    w->system = system;
    w->format = fmt;
    w->stream[3] = fmt[9];
    w->remaining = count;
    w->stride1 = fmt[10];
    w->copy_qwords = 0;
    w->stream[2] = addr_of(w);
    writer_next_batch(w);
}

// @lib gow1 0031c028 memcpy
s32 writer_advance(ParticleWriter& w) {
    const s32 n = s32(w.count) - 1;
    w.stream[0] = u32(w.stream[0]) + u32(w.stream[3]) * 16;
    w.stream[1] = u32(w.stream[1]) + u32(w.stride1) * 16;
    w.count = n;
    if (n != 0) return n;
    if (s32(w.copy_qwords) != 0)
        std::memcpy(ptr<void>(u32(w.copy_dst)), ptr<void>(u32(w.copy_src)), u32(w.copy_qwords) << 4);
    if (s32(w.remaining) != 0) writer_next_batch(&w);
    return w.count;
}

}  // namespace gowc::particle
