// SuperMedo God of War Collection PC - decompiled GOW2: where a particle system's block comes from. The rest of
// the particle writer is shared (src/engine/particle/particle_writer.cpp); GOW1's part_block_alloc 0x197714 takes
// the block from the pool at the manager's +0x50 -> +4, GOW2's from a counted pool at +0x54.
#include "gow1/mem/heap.h"
#include "gow1/particle/particle_writer.h"

namespace gowc::particle {

// @gow2 0028e1f8  a block from the system manager's block pool (+0x54): counted, from the top, 0xa000 kept free
ParticleBlock* part_block_alloc(engine::ObjClass* mgr) {
    auto* pool = (*reinterpret_cast<bep<mem::Pool>*>(reinterpret_cast<u8*>(mgr) + 0x54)).get();
    return static_cast<ParticleBlock*>(mem::pool_alloc_counted(pool, true, 0xa000));
}

}  // namespace gowc::particle
