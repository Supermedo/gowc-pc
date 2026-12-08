// SuperMedo God of War Collection PC - the PS3 C++ library (Dinkumware, statically linked): std::vector on
// PS3-layout storage in game memory.
//
// Layout (16 bytes): +0 allocator (empty, padded) | +4 first | +8 last | +0xc end of storage.
// Growth is Dinkumware's _Insert_n: the new capacity is capacity + capacity / 2 (0 when that would pass
// max_size), at least size + n; the elements are copied to the new buffer and the old one is freed.
#pragma once
#include "gowc/types.h"
#include "sdk/ps3std/alloc.h"
#include "sdk/ps3std/exception.h"

namespace gowc::ps3std {

template <class T>
struct vector {
    u8 alloc_pad[4];
    bep<T> first, last, end;

    void construct() {
        first = nullptr;
        last = nullptr;
        end = nullptr;
    }
    u32 size() const { return first ? u32(last.get() - first.get()) : 0; }
    u32 capacity() const { return first ? u32(end.get() - first.get()) : 0; }
    T* begin_ptr() const { return first.get(); }
    T* end_ptr() const { return last.get(); }

    // reserve(n): a new buffer of exactly n when the capacity is smaller
    void reserve(u32 n) {
        if (max_size<T>() < n) throw_length_error("vector<T> too long");
        if (capacity() >= n) return;
        T* buf = allocate<T>(n);
        T* d = buf;
        for (T* s = first.get(); s != last.get(); ++s, ++d) ps3std::construct(d, *s);
        const u32 count = size();
        if (first) {
            for (T* s = first.get(); s != last.get(); ++s) ps3std::destroy(s);
            deallocate(first.get());
        }
        end = buf + n;
        last = buf + count;
        first = buf;
    }

    // _Insert_n(end(), 1, v)
    void push_back(const T& v) {
        if (first && last.get() != end.get()) {
            ps3std::construct(last.get(), v);
            last = last.get() + 1;
            return;
        }
        const u32 n = size();
        if (max_size<T>() - n < 1) throw_length_error("vector<T> too long");
        u32 cap = capacity();
        cap = max_size<T>() - cap / 2 < cap ? 0 : cap + cap / 2;
        if (cap < n + 1) cap = n + 1;
        T* buf = allocate<T>(cap);
        T* d = buf;
        for (T* s = first.get(); s != last.get(); ++s, ++d) ps3std::construct(d, *s);
        ps3std::construct(d, v);
        if (first) {
            for (T* s = first.get(); s != last.get(); ++s) ps3std::destroy(s);
            deallocate(first.get());
        }
        end = buf + cap;
        last = buf + n + 1;
        first = buf;
    }

    // resize(n) growing: _Insert_n(end(), n - size(), T()) (value-initialised elements)
    void resize(u32 n) { resize(n, T()); }

    // resize(n, v): shrinking drops the tail; growing appends n - size() copies of v in place when the
    // spare capacity holds them, else moves to a buffer of capacity + capacity / 2 (0 when that would pass
    // max_size), at least n
    void resize(u32 n, const T& v) {
        const u32 count = size();
        if (n <= count) {
            if (!first || n >= count) return;
            for (T* s = first.get() + n; s != last.get(); ++s) ps3std::destroy(s);
            last = first.get() + n;
            return;
        }
        const u32 add = n - count;
        if (max_size<T>() - count < add) throw_length_error("vector<T> too long");
        if (first && u32(end.get() - last.get()) >= add) {
            for (T* d = last.get(); d != last.get() + add; ++d) ps3std::construct(d, v);
            last = last.get() + add;
            return;
        }
        u32 cap = capacity();
        cap = max_size<T>() - cap / 2 < cap ? 0 : cap + cap / 2;
        if (cap < n) cap = n;
        T* buf = allocate<T>(cap);
        T* d = buf;
        for (T* s = first.get(); s != last.get(); ++s, ++d) ps3std::construct(d, *s);
        for (u32 i = 0; i < add; ++i, ++d) ps3std::construct(d, v);
        if (first) {
            for (T* s = first.get(); s != last.get(); ++s) ps3std::destroy(s);
            deallocate(first.get());
        }
        end = buf + cap;
        last = buf + n;
        first = buf;
    }
};
static_assert(sizeof(vector<u32>) == 16);

}  // namespace gowc::ps3std
