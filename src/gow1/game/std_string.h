// SuperMedo God of War Collection PC - decompiled GOW1: Dinkumware std::string as the game code uses it.
//
// GOW1 links Dinkumware's C++ library; std::string objects live in game memory with the PS3 layout below.
// Most member functions are inlined into the game code; the inline helpers here mirror the Dinkumware
// templates (_Tidy, _Copy, _Grow, _Eos) statement by statement so the inlined copies behave like the PS3
// code. The allocator takes the game heap: allocate(n) = mem::alloc_aligned(n, 1), deallocate =
// mem::free_checked. Out-of-line instantiations the compiler emitted into game files are decompiled here
// (construct from a C string 0x36f518, _Tidy(true) 0x103db8).
#pragma once
#include "gowc/types.h"

namespace gowc::game {

// std::basic_string<char> (0x1c bytes)
struct StdString {
    static constexpr u32 npos = 0xffffffffu;
    static constexpr u32 kBufSize = 16;            // _BUF_SIZE: up to 15 characters live in the object
    static constexpr u32 kMaxSize = 0xfffffffeu;   // max_size()

    u8 alval[4];              // 0x00 the (empty) allocator, padded
    union {
        char buf[16];         // 0x04 characters while res < 16
        bep<char> ptr;        // 0x04 heap buffer while res >= 16
    } bx;
    be<u32> size;             // 0x14 _Mysize
    be<u32> res;              // 0x18 _Myres (15 while the built-in buffer is used)

    char* myptr() { return u32(res) >= kBufSize ? bx.ptr.get() : bx.buf; }
    const char* myptr() const { return u32(res) >= kBufSize ? bx.ptr.get() : bx.buf; }
};
GOWC_OFFSET(StdString, bx, 0x04);
GOWC_OFFSET(StdString, size, 0x14);
GOWC_OFFSET(StdString, res, 0x18);
GOWC_SIZE(StdString, 0x1c);

void construct(StdString* s, const char* text);   // 0x36f518 basic_string(const char*)
void destruct(StdString* s);                      // 0x103db8 _Tidy(true): ~basic_string()
void copy_construct(StdString* s, const StdString* right);   // 0x3708e8 basic_string(const basic_string&)

// operator=(const string&) as the game code inlines it (assign(right, 0, npos) with this != &right)
void assign(StdString* s, const StdString* right);

// _Tidy(built, newsize)
void tidy(StdString* s, bool built, u32 newsize = 0);
// _Eos(n): set the length and terminate
inline void eos(StdString* s, u32 n) {
    s->size = n;
    s->myptr()[n] = 0;
}
// _Grow(newsize, trim): make room for newsize characters; false when newsize is 0
bool grow(StdString* s, u32 newsize, bool trim = false);

}  // namespace gowc::game
