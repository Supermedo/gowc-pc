// SuperMedo God of War Collection PC - decompiled GOW1: Dinkumware std::string pieces (see std_string.h).
#include "sdk/ps3std/exception.h"
#include "gow1/game/std_string.h"

#include <cstring>

#include "gow1/mem/heap.h"

// not decompiled yet (Dinkumware, src/sdk/ps3std)
extern "C" {
}

namespace gowc::game {

namespace {

// _Copy(newsize, oldlen): move to a bigger heap buffer, growing by half the old capacity when that is more
void copy(StdString* s, u32 newsize, u32 oldlen) {
    u32 newres = newsize | (StdString::kBufSize - 1);
    u32 res = s->res;
    if (StdString::kMaxSize < newres) {
        newres = newsize;
    } else if (newres / 3 < res / 2 && res <= StdString::kMaxSize - res / 2) {
        newres = res + res / 2;
    }
    char* p = static_cast<char*>(mem::alloc_aligned(newres + 1, 1));
    if (oldlen != 0) std::memcpy(p, s->myptr(), oldlen);
    if (u32(s->res) >= StdString::kBufSize) mem::free_checked(s->bx.ptr.get());
    s->size = 0;
    s->bx.buf[0] = 0;
    s->bx.ptr = p;
    s->res = newres;
    eos(s, oldlen);
}

// erase(off, count)
void erase(StdString* s, u32 off, u32 count) {
    if (u32(s->size) < off) ps3std::xran();
    if (u32(s->size) - off < count) count = u32(s->size) - off;
    if (count != 0) {
        char* p = s->myptr();
        std::memmove(p + off, p + off + count, u32(s->size) - off - count);
        eos(s, u32(s->size) - count);
    }
}

}  // namespace

void tidy(StdString* s, bool built, u32 newsize) {
    if (built && u32(s->res) >= StdString::kBufSize) {
        char* p = s->bx.ptr.get();
        if (newsize != 0) std::memcpy(s->bx.buf, p, newsize);
        mem::free_checked(p);
    }
    s->res = StdString::kBufSize - 1;
    eos(s, newsize);
}

bool grow(StdString* s, u32 newsize, bool trim) {
    if (StdString::kMaxSize < newsize) ps3std::xlen();
    if (u32(s->res) < newsize) {
        copy(s, newsize, s->size);
    } else if (trim && newsize < StdString::kBufSize) {
        tidy(s, true, newsize < u32(s->size) ? newsize : u32(s->size));
    } else if (newsize == 0) {
        eos(s, 0);
    }
    return 0 < newsize;
}

// basic_string(const char*): _Tidy(), then assign(text, strlen(text)). The assign keeps Dinkumware's
// "text points into this string" branch (assign(*this, off, count) = two erases), dead in a constructor.
// @gow1 0036f518 @gow2 003e5438  @gow1 001060f4 @gow2 001e0e2c
void construct(StdString* s, const char* text) {
    s->size = 0;
    s->res = StdString::kBufSize - 1;
    s->bx.buf[0] = 0;
    u32 count = u32(std::strlen(text));
    const char* mine = s->myptr();
    if (text < mine || mine + u32(s->size) <= text) {
        if (grow(s, count)) {
            std::memcpy(s->myptr(), text, count);
            eos(s, count);
        }
        return;
    }
    u32 off = u32(text - mine);
    if (u32(s->size) < off) ps3std::xran();
    if (u32(s->size) - off <= count) count = u32(s->size) - off;
    erase(s, off + count, StdString::npos);
    erase(s, 0, off);
}

// @gow1 00103db8 @gow2 001deaf0 @gow1 00103d3c @gow2 001dea74
void destruct(StdString* s) { tidy(s, true, 0); }

// @gow1 003708e8 @gow2 003f7748
void copy_construct(StdString* s, const StdString* right) {
    s->size = 0;
    s->res = StdString::kBufSize - 1;
    s->bx.buf[0] = 0;
    assign(s, right);
}

void assign(StdString* s, const StdString* right) {
    if (s == right) return;
    u32 count = right->size;
    if (grow(s, count)) {
        std::memcpy(s->myptr(), right->myptr(), count);
        eos(s, count);
    }
}

}  // namespace gowc::game
