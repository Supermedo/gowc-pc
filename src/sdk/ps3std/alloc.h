// SuperMedo God of War Collection PC - the PS3 C++ library (Dinkumware, statically linked): allocation.
//
// The game's std::allocator<T> and its operator new go straight to the game heap (src/gow1/mem):
//   allocator<T>::allocate(n)   -> mem::alloc_aligned(n * sizeof(T), alignof(T))
//       string<char> (0x371054 _Grow): alloc_aligned(n + 1, 1); list node of a 12-byte value (0x431584):
//       alloc_aligned(0x14, 4); vector<u32> (0x3aed28 push_back): alloc_aligned(n * 4, 4)
//   allocator<T>::deallocate(p) -> mem::free_checked(p)   (null is ignored)
//   operator new(size)          -> mem::alloc(size)        (0x16d964 and its copies 0x16df2c/0x16df64/0x16dfe4)
//   operator delete(p)          -> mem::free_checked(p)    (0x16d3e4 / 0x16d3f8)
// so every container buffer the templates in this directory create is arena memory a bep<> can hold.
// alignof(T) of a PS3-layout type (be<>, bep<>, u8 arrays, ...) equals its PS3 alignment.
#pragma once
#include <new>

#include "gowc/types.h"

namespace gowc::ps3std {

void* raw_allocate(u32 bytes, u32 align);   // mem::alloc_aligned
void raw_deallocate(void* p);               // mem::free_checked
void* op_new(u32 size);                     // operator new / new[]: mem::alloc
void op_delete(void* p);                    // operator delete / delete[]: mem::free_checked

// allocator<T>::allocate(n) / deallocate(p)
template <class T>
inline T* allocate(u32 n) {
    return static_cast<T*>(raw_allocate(n * u32(sizeof(T)), u32(alignof(T))));
}
template <class T>
inline void deallocate(T* p) {
    raw_deallocate(p);
}

// allocator<T>::max_size(): (size_t)-1 / sizeof(T), at least 1 (32-bit size_t on the PS3)
template <class T>
constexpr u32 max_size() {
    return 0xffffffffu / u32(sizeof(T)) != 0 ? 0xffffffffu / u32(sizeof(T)) : 1;
}

// allocator<T>::construct / destroy: placement copy-construction and destruction (member-wise for
// aggregates of be<>/bep<>, exactly what the PS3 compiler-generated copy constructors did)
template <class T>
inline void construct(T* p, const T& v) {
    ::new (static_cast<void*>(p)) T(v);
}
template <class T>
inline void destroy(T* p) {
    p->~T();
}

}  // namespace gowc::ps3std
