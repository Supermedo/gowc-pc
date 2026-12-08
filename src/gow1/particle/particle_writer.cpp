// SuperMedo God of War Collection PC - decompiled GOW1: the particle writer and the particle systems' blocks
// (see particle_writer.h), plus the two particle-system helpers the emitters use (world matrix, camera fade).
#include "gow1/particle/particle_writer.h"

#include <cmath>
#include <cstring>

#include "gow1/engine/camera.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"

namespace gowc::particle {

using engine::C13Part;

// part_block_alloc 0x197714, rand_stir 0x1963f8, part_alloc_particles 0x1964f4, writer_next_batch 0x19678c,
// writer_begin 0x19682c and writer_advance: moved to src/engine/particle/particle_writer.cpp (// GOW2 has the same code, 0x28cad8-0x28cf44, with its own block pool call 0x28e1f8).

// @gow1 00196968
bool part_update_world(C13Part* p, u64 stamp) {
    if (!engine::node_update_world(p, stamp)) return false;
    p->_11c = f32(p->world.m[12]);
    p->_120 = f32(p->world.m[13]);
    p->_124 = f32(p->world.m[14]);
    const u32 flags = u32(engine::c13_def(p)->flags);
    be<f32>* m = p->world.m;
    if (!(flags & 0x10)) {   // world rows 0..2 back to identity: the particles keep world axes
        m[3] = 0.0f;
        m[1] = 0.0f;
        m[2] = 0.0f;
        m[0] = 1.0f;
        m[4] = 0.0f;
        m[7] = 0.0f;
        m[5] = 1.0f;
        m[6] = 0.0f;
        m[8] = 0.0f;
        m[11] = 0.0f;
        m[10] = 1.0f;
        m[9] = 0.0f;
    }
    if (!(flags & 0x20)) {   // and the translation to the origin
        m[12] = 0.0f;
        m[14] = 0.0f;
        m[15] = 1.0f;
        m[13] = 0.0f;
    }
    return true;
}

// nearest_camera_distance and part_camera_fade (0x196a64) moved to src/engine/particle/camera_fade.cpp (GOW2 0x28d2dc is the same code, with GOW2's own part_update_world2)

}  // namespace gowc::particle

// B's render/view.cpp still calls the world-matrix update by its placeholder, with the node only; the PS3
// callers have just compared the node's stamp with g_xform_stamp and pass that value in r4
#define GOW1_FN(name) fn_##name
extern "C" void GOW1_FN(00196968)(gowc::engine::C13Part* p) {
    gowc::particle::part_update_world(p, gowc::engine::g_xform_stamp);
}
