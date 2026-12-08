// SuperMedo God of War Collection PC - the PS3 C++ library: allocation goes to the game heap (alloc.h).
#include "sdk/ps3std/alloc.h"

#include "gow1/mem/heap.h"

namespace gowc::ps3std {

void* raw_allocate(u32 bytes, u32 align) {
    return mem::alloc_aligned(bytes, align);
}

void raw_deallocate(void* p) {
    mem::free_checked(p);
}

void* op_new(u32 size) {
    return mem::alloc(size);
}

void op_delete(void* p) {
    mem::free_checked(p);
}

}  // namespace gowc::ps3std
