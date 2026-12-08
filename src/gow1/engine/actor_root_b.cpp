// SuperMedo God of War Collection PC - decompiled GOW1: the actor root table's 0x4d1af8 destructor and
// destroy: nothing to tear down, only the table set back (and the block freed).
#include "gow1/game/actor.h"
#include "gow1/mem/heap.h"

namespace gowc::engine {

// @gow1 00353e7c @gow2 003a0e6c  slot 0
void actor_root_destruct(void* a) { *static_cast<bep<const ActorFn>*>(a) = k_actor_root_vt; }

// @gow1 00353e88 @gow2 003a0e3c  slot 1
void actor_root_destroy(void* a) {
    actor_root_destruct(a);
    mem::free(a);
}

// @gow1 00353eb8 @gow2 003a0e78  four words set to {0, 1.0f, 0, 0} (the up vector), returned
be<f32>* vec4_set_up(be<f32>* v) {
    v[3] = 0.0f;   // (stored as the integer 0)
    v[1] = 1.0f;
    v[0] = 0.0f;
    v[2] = 0.0f;
    return v;
}

}  // namespace gowc::engine
