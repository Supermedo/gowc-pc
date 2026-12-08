// SuperMedo God of War Collection PC - decompiled GOW1: a particle-unit piece with no
// caller left in GOW1: a word pushed onto an object's word array at +0x10.
#include "gow1/engine/heap_array.h"

namespace gowc::particle {

// `v` appended to the HeapArray at +0x10 of `owner` (grown by its grow_by when full and that is set)
// @gow1 0019689c @gow2 0028cf7c
void owner_array_push(u8* owner, u32 v) { engine::heap_array_push(reinterpret_cast<engine::HeapArray*>(owner + 0x10), v); }

}  // namespace gowc::particle
