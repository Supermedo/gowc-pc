// SuperMedo God of War Collection PC - the PS3 C++ library: std::basic_string with the PS3 layout.
//
// Dinkumware basic_string<char> (0x1c bytes, checked in 0x371054 _Grow, 0x370790 _Tidy, 0x3713ac assign,
// 0x3b12a0 and the TinyXML code):
//   0x00  u8[4]   the (empty) allocator, padded
//   0x04  union   _Buf[16] while _Myres < 16 (up to 15 chars + NUL live in the object), else _Ptr (heap)
//   0x14  u32     _Mysize
//   0x18  u32     _Myres (capacity; 15 while the built-in buffer is used)
// The heap buffer holds _Myres + 1 elements from allocate<E>(n) = mem::alloc_aligned(n * sizeof(E),
// alignof(E)); it is freed with mem::free_checked. Growth (_Copy): newres = newsize | 15, or
// _Myres + _Myres / 2 when that is larger (newres / 3 < _Myres / 2) and fits.
//
// Every member function follows the Dinkumware code statement by statement, including its checks
// (_Xlen "string too long", _Xran "invalid string position"; both end the process, see exception.h).
// The class is a real C++ type: construct one inside game memory with placement new
// (new (&obj->name) ps3std::string()), destroy it with std::destroy_at / ->~basic_string(). The
// Dinkumware internals (_Grow, _Tidy, _Eos, _Inside, _Copy, _Chassign) are public as grow(), tidy(),
// eos(), inside(), copy_realloc(), chassign() for decompiled code that inlined them.
//
// basic_string<E> works for any trivially copyable E; the PS3 wchar_t is 4 bytes, so a PS3 wstring is
// basic_string<be<u32>> (wstring below), with a 4-element built-in buffer and capacity mask 3.
#pragma once
#include <cstring>
#include <type_traits>

#include "gowc/types.h"
#include "sdk/ps3std/alloc.h"
#include "sdk/ps3std/exception.h"

namespace gowc::ps3std {

// char_traits<E>: char uses the C string functions (memcpy/memmove/memcmp/memchr/strlen/memset, as the
// PS3 code does); other element types compare their values.
template <class E>
struct char_traits {
    static bool eq(const E& a, const E& b) { return a == b; }
    static bool lt(const E& a, const E& b) { return a < b; }
    static int compare(const E* a, const E* b, u32 n) {
        for (; n != 0; --n, ++a, ++b)
            if (!eq(*a, *b)) return lt(*a, *b) ? -1 : +1;
        return 0;
    }
    static u32 length(const E* p) {
        u32 n = 0;
        while (!eq(p[n], E())) ++n;
        return n;
    }
    static E* copy(E* d, const E* s, u32 n) {
        if (n) std::memcpy(static_cast<void*>(d), s, n * sizeof(E));
        return d;
    }
    static E* move(E* d, const E* s, u32 n) {
        if (n) std::memmove(static_cast<void*>(d), s, n * sizeof(E));
        return d;
    }
    static const E* find(const E* p, u32 n, const E& c) {
        for (; n != 0; --n, ++p)
            if (eq(*p, c)) return p;
        return nullptr;
    }
    static E* assign(E* p, u32 n, const E& c) {
        for (E* q = p; n != 0; --n, ++q) *q = c;
        return p;
    }
};

template <>
struct char_traits<char> {
    static bool eq(char a, char b) { return a == b; }
    static bool lt(char a, char b) { return u8(a) < u8(b); }   // the PS3 char is unsigned
    static int compare(const char* a, const char* b, u32 n) { return n ? std::memcmp(a, b, n) : 0; }
    static u32 length(const char* p) { return u32(std::strlen(p)); }
    static char* copy(char* d, const char* s, u32 n) { return n ? static_cast<char*>(std::memcpy(d, s, n)) : d; }
    static char* move(char* d, const char* s, u32 n) { return n ? static_cast<char*>(std::memmove(d, s, n)) : d; }
    static const char* find(const char* p, u32 n, char c) {
        return n ? static_cast<const char*>(std::memchr(p, c, n)) : nullptr;
    }
    static char* assign(char* p, u32 n, char c) { return n ? static_cast<char*>(std::memset(p, c, n)) : p; }
};

template <class E>
class basic_string {
    static_assert(std::is_trivially_copyable_v<E>, "basic_string<E>: E must be trivially copyable");

public:
    using traits = char_traits<E>;
    using value_type = E;
    using size_type = u32;
    using iterator = E*;
    using const_iterator = const E*;
    static constexpr u32 npos = 0xffffffffu;
    static constexpr u32 kBufSize = 16 / sizeof(E) < 1 ? 1 : u32(16 / sizeof(E));   // _BUF_SIZE
    static constexpr u32 kAllocMask = sizeof(E) <= 1 ? 15 : sizeof(E) <= 2 ? 7 : sizeof(E) <= 4 ? 3
                                    : sizeof(E) <= 8 ? 1 : 0;                       // _ALLOC_MASK

    u8 alval[4];          // 0x00 allocator
    union {
        E buf[kBufSize];  // 0x04 _Buf
        bep<E> ptr;       // 0x04 _Ptr
    } bx;
    be<u32> mysize;       // 0x14 _Mysize
    be<u32> myres;        // 0x18 _Myres

    // ---- construction
    basic_string() { tidy(); }
    basic_string(const basic_string& r) { tidy(); assign(r, 0, npos); }
    basic_string(const basic_string& r, u32 roff, u32 count = npos) { tidy(); assign(r, roff, count); }
    basic_string(const E* p) { tidy(); assign(p); }
    basic_string(const E* p, u32 n) { tidy(); assign(p, n); }
    basic_string(u32 n, E c) { tidy(); assign(n, c); }
    basic_string(const E* first, const E* last) {
        tidy();
        if (first != last) assign(first, u32(last - first));
    }
    ~basic_string() { tidy(true); }

    basic_string& operator=(const basic_string& r) { return assign(r); }
    basic_string& operator=(const E* p) { return assign(p); }
    basic_string& operator=(E c) { return assign(1, c); }
    basic_string& operator+=(const basic_string& r) { return append(r); }
    basic_string& operator+=(const E* p) { return append(p); }
    basic_string& operator+=(E c) { return append(1, c); }

    // ---- Dinkumware internals
    E* myptr() { return kBufSize <= u32(myres) ? bx.ptr.get() : bx.buf; }           // _Myptr
    const E* myptr() const { return kBufSize <= u32(myres) ? bx.ptr.get() : bx.buf; }
    // _Eos: set the length and terminate
    void eos(u32 newsize) {
        mysize = newsize;
        myptr()[newsize] = E();
    }
    // _Inside: p points into the controlled sequence
    bool inside(const E* p) const {
        if (p < myptr() || myptr() + u32(mysize) <= p) return false;
        return true;
    }
    // _Tidy(built, newsize): free the heap buffer (keeping newsize elements in the built-in buffer)
    void tidy(bool built = false, u32 newsize = 0) {
        if (built && kBufSize <= u32(myres)) {
            E* p = bx.ptr.get();
            if (0 < newsize) traits::copy(bx.buf, p, newsize);
            deallocate(p);
        }
        myres = kBufSize - 1;
        eos(newsize);
    }
    // _Copy(newsize, oldlen): reallocate to hold newsize elements, keeping the first oldlen
    void copy_realloc(u32 newsize, u32 oldlen) {
        u32 newres = newsize | kAllocMask;
        if (max_size() < newres) {
            newres = newsize;   // undo roundup if too big
        } else if (u32(myres) / 2 <= newres / 3) {
        } else if (u32(myres) <= max_size() - u32(myres) / 2) {
            newres = u32(myres) + u32(myres) / 2;   // grow exponentially if possible
        }
        E* p = allocate<E>(newres + 1);
        if (0 < oldlen) traits::copy(p, myptr(), oldlen);
        tidy(true);
        bx.ptr = p;
        myres = newres;
        eos(oldlen);
    }
    // _Grow(newsize, trim): make room for newsize elements; true if newsize > 0
    bool grow(u32 newsize, bool trim = false) {
        if (max_size() < newsize) xlen();
        if (u32(myres) < newsize) {
            copy_realloc(newsize, mysize);
        } else if (trim && newsize < kBufSize) {
            tidy(true, newsize < u32(mysize) ? newsize : u32(mysize));
        } else if (newsize == 0) {
            eos(0);
        }
        return 0 < newsize;
    }
    // _Chassign(off, count, ch)
    void chassign(u32 off, u32 count, E c) {
        if (count == 1)
            myptr()[off] = c;
        else
            traits::assign(myptr() + off, count, c);
    }

    // ---- capacity
    u32 size() const { return mysize; }
    u32 length() const { return mysize; }
    u32 capacity() const { return myres; }
    bool empty() const { return u32(mysize) == 0; }
    // max_size(): allocator max_size - 1
    static constexpr u32 max_size() {
        return ps3std::max_size<E>() <= 1 ? 1 : ps3std::max_size<E>() - 1;
    }
    const E* c_str() const { return myptr(); }
    const E* data() const { return myptr(); }
    E* begin() { return myptr(); }
    const E* begin() const { return myptr(); }
    E* end() { return myptr() + u32(mysize); }
    const E* end() const { return myptr() + u32(mysize); }
    E& operator[](u32 off) { return myptr()[off]; }
    const E& operator[](u32 off) const { return myptr()[off]; }
    E& at(u32 off) {
        if (u32(mysize) <= off) xran();
        return myptr()[off];
    }
    const E& at(u32 off) const {
        if (u32(mysize) <= off) xran();
        return myptr()[off];
    }

    void resize(u32 newsize, E c = E()) {
        if (newsize <= u32(mysize))
            erase(newsize);
        else
            append(newsize - u32(mysize), c);
    }
    void reserve(u32 newcap = 0) {
        if (u32(mysize) <= newcap && u32(myres) != newcap) {
            u32 size = mysize;
            if (grow(newcap, true)) eos(size);
        }
    }
    void clear() { erase(begin(), end()); }

    // ---- assign
    basic_string& assign(const basic_string& r) { return assign(r, 0, npos); }
    basic_string& assign(const basic_string& r, u32 roff, u32 count) {
        if (r.size() < roff) xran();
        u32 num = r.size() - roff;
        if (count < num) num = count;
        if (this == &r) {
            erase(roff + num);   // substring
            erase(0, roff);
        } else if (grow(num)) {
            traits::copy(myptr(), r.myptr() + roff, num);
            eos(num);
        }
        return *this;
    }
    basic_string& assign(const E* p, u32 n) {
        if (inside(p)) return assign(*this, u32(p - myptr()), n);   // substring
        if (grow(n)) {
            traits::copy(myptr(), p, n);
            eos(n);
        }
        return *this;
    }
    basic_string& assign(const E* p) { return assign(p, traits::length(p)); }
    basic_string& assign(u32 count, E c) {
        if (count == npos) xlen();
        if (grow(count)) {
            chassign(0, count, c);
            eos(count);
        }
        return *this;
    }
    basic_string& assign(const E* first, const E* last) { return replace(begin(), end(), first, last); }

    // ---- append
    basic_string& append(const basic_string& r) { return append(r, 0, npos); }
    basic_string& append(const basic_string& r, u32 roff, u32 count) {
        if (r.size() < roff) xran();
        u32 num = r.size() - roff;
        if (num < count) count = num;
        if (npos - u32(mysize) <= count || u32(mysize) + count < u32(mysize)) xlen();
        if (0 < count && grow(num = u32(mysize) + count)) {
            traits::copy(myptr() + u32(mysize), r.myptr() + roff, count);
            eos(num);
        }
        return *this;
    }
    basic_string& append(const E* p, u32 count) {
        if (inside(p)) return append(*this, u32(p - myptr()), count);   // substring
        if (npos - u32(mysize) <= count || u32(mysize) + count < u32(mysize)) xlen();
        u32 num;
        if (0 < count && grow(num = u32(mysize) + count)) {
            traits::copy(myptr() + u32(mysize), p, count);
            eos(num);
        }
        return *this;
    }
    basic_string& append(const E* p) { return append(p, traits::length(p)); }
    basic_string& append(u32 count, E c) {
        if (npos - u32(mysize) <= count) xlen();
        u32 num;
        if (0 < count && grow(num = u32(mysize) + count)) {
            chassign(mysize, count, c);
            eos(num);
        }
        return *this;
    }
    basic_string& append(const E* first, const E* last) { return replace(end(), end(), first, last); }
    void push_back(E c) { insert(end(), c); }

    // ---- insert
    basic_string& insert(u32 off, const basic_string& r) { return insert(off, r, 0, npos); }
    basic_string& insert(u32 off, const basic_string& r, u32 roff, u32 count) {
        if (u32(mysize) < off || r.size() < roff) xran();
        u32 num = r.size() - roff;
        if (num < count) count = num;
        if (npos - u32(mysize) <= count) xlen();
        if (0 < count && grow(num = u32(mysize) + count)) {
            traits::move(myptr() + off + count, myptr() + off, u32(mysize) - off);   // empty out hole
            if (this == &r)
                traits::move(myptr() + off, myptr() + (off < roff ? roff + count : roff), count);   // substring
            else
                traits::copy(myptr() + off, r.myptr() + roff, count);   // fill hole
            eos(num);
        }
        return *this;
    }
    basic_string& insert(u32 off, const E* p, u32 count) {
        if (inside(p)) return insert(off, *this, u32(p - myptr()), count);   // substring
        if (u32(mysize) < off) xran();
        if (npos - u32(mysize) <= count) xlen();
        u32 num;
        if (0 < count && grow(num = u32(mysize) + count)) {
            traits::move(myptr() + off + count, myptr() + off, u32(mysize) - off);
            traits::copy(myptr() + off, p, count);
            eos(num);
        }
        return *this;
    }
    basic_string& insert(u32 off, const E* p) { return insert(off, p, traits::length(p)); }
    basic_string& insert(u32 off, u32 count, E c) {
        if (u32(mysize) < off) xran();
        if (npos - u32(mysize) <= count) xlen();
        u32 num;
        if (0 < count && grow(num = u32(mysize) + count)) {
            traits::move(myptr() + off + count, myptr() + off, u32(mysize) - off);
            chassign(off, count, c);
            eos(num);
        }
        return *this;
    }
    E* insert(E* where, E c) {
        u32 off = u32(where - begin());
        insert(off, 1, c);
        return begin() + off;
    }
    void insert(E* where, u32 count, E c) { insert(u32(where - begin()), count, c); }
    void insert(E* where, const E* first, const E* last) { replace(where, where, first, last); }

    // ---- erase
    basic_string& erase(u32 off = 0, u32 count = npos) {
        if (u32(mysize) < off) xran();
        if (u32(mysize) - off < count) count = u32(mysize) - off;
        if (0 < count) {
            traits::move(myptr() + off, myptr() + off + count, u32(mysize) - off - count);
            u32 newsize = u32(mysize) - count;
            eos(newsize);
        }
        return *this;
    }
    E* erase(E* where) {
        u32 count = u32(where - begin());
        erase(count, 1);
        return myptr() + count;
    }
    E* erase(E* first, E* last) {
        u32 count = u32(last - first);
        u32 off = u32(first - begin());
        erase(off, count);
        return myptr() + off;
    }

    // ---- replace
    basic_string& replace(u32 off, u32 n0, const basic_string& r) { return replace(off, n0, r, 0, npos); }
    basic_string& replace(u32 off, u32 n0, const basic_string& r, u32 roff, u32 count) {
        if (u32(mysize) < off || r.size() < roff) xran();
        if (u32(mysize) - off < n0) n0 = u32(mysize) - off;   // trim n0 to size
        u32 num = r.size() - roff;
        if (num < count) count = num;   // trim count to size
        if (npos - count <= u32(mysize) - n0) xlen();
        u32 nm = u32(mysize) - n0 - off;   // length of preserved tail
        u32 newsize = u32(mysize) + count - n0;
        if (u32(mysize) < newsize) grow(newsize);
        E* p = myptr();
        if (this != &r) {   // no overlap, just move down and copy in new stuff
            traits::move(p + off + count, p + off + n0, nm);
            traits::copy(p + off, r.myptr() + roff, count);
        } else if (count <= n0) {   // hole doesn't get larger, just copy in substring
            traits::move(p + off, p + roff, count);
            traits::move(p + off + count, p + off + n0, nm);
        } else if (roff <= off) {   // hole gets larger, substring begins before hole
            traits::move(p + off + count, p + off + n0, nm);
            traits::move(p + off, p + roff, count);
        } else if (off + n0 <= roff) {   // hole gets larger, substring begins after hole
            traits::move(p + off + count, p + off + n0, nm);
            traits::move(p + off, p + (roff + count - n0), count);
        } else {   // hole gets larger, substring begins in hole
            traits::move(p + off, p + roff, n0);
            traits::move(p + off + count, p + off + n0, nm);
            traits::move(p + off + n0, p + roff + count, count - n0);
        }
        eos(newsize);
        return *this;
    }
    basic_string& replace(u32 off, u32 n0, const E* ptr, u32 count) {
        if (inside(ptr)) return replace(off, n0, *this, u32(ptr - myptr()), count);   // substring
        if (u32(mysize) < off) xran();
        if (u32(mysize) - off < n0) n0 = u32(mysize) - off;
        if (npos - count <= u32(mysize) - n0) xlen();
        u32 nm = u32(mysize) - n0 - off;
        if (count < n0) traits::move(myptr() + off + count, myptr() + off + n0, nm);   // smaller hole, move tail up
        u32 num;
        if ((0 < count || 0 < n0) && grow(num = u32(mysize) + count - n0)) {
            if (n0 < count) traits::move(myptr() + off + count, myptr() + off + n0, nm);   // move tail down
            traits::copy(myptr() + off, ptr, count);   // fill hole
            eos(num);
        }
        return *this;
    }
    basic_string& replace(u32 off, u32 n0, const E* ptr) { return replace(off, n0, ptr, traits::length(ptr)); }
    basic_string& replace(u32 off, u32 n0, u32 count, E c) {
        if (u32(mysize) < off) xran();
        if (u32(mysize) - off < n0) n0 = u32(mysize) - off;
        if (npos - count <= u32(mysize) - n0) xlen();
        u32 nm = u32(mysize) - n0 - off;
        if (count < n0) traits::move(myptr() + off + count, myptr() + off + n0, nm);
        u32 num;
        if ((0 < count || 0 < n0) && grow(num = u32(mysize) + count - n0)) {
            if (n0 < count) traits::move(myptr() + off + count, myptr() + off + n0, nm);
            chassign(off, count, c);
            eos(num);
        }
        return *this;
    }
    basic_string& replace(E* first, E* last, const E* first2, const E* last2) {
        if (first2 == last2)
            erase(u32(first - begin()), u32(last - first));
        else
            replace(u32(first - begin()), u32(last - first), first2, u32(last2 - first2));
        return *this;
    }

    // ---- search
    u32 find(const basic_string& r, u32 off = 0) const { return find(r.myptr(), off, r.size()); }
    u32 find(const E* p, u32 off, u32 count) const {
        if (count == 0 && off <= u32(mysize)) return off;   // null string always matches (if inside string)
        u32 nm;
        if (off < u32(mysize) && count <= (nm = u32(mysize) - off)) {
            const E *u, *v;
            for (nm -= count - 1, v = myptr() + off; (u = traits::find(v, nm, *p)) != nullptr;
                 nm -= u32(u - v) + 1, v = u + 1)
                if (traits::compare(u, p, count) == 0) return u32(u - myptr());
        }
        return npos;
    }
    u32 find(const E* p, u32 off = 0) const { return find(p, off, traits::length(p)); }
    u32 find(E c, u32 off = 0) const { return find(&c, off, 1); }

    u32 rfind(const basic_string& r, u32 off = npos) const { return rfind(r.myptr(), off, r.size()); }
    u32 rfind(const E* p, u32 off, u32 count) const {
        if (count == 0) return off < u32(mysize) ? off : u32(mysize);   // null always matches
        if (count <= u32(mysize)) {
            const E* u = myptr() + (off < u32(mysize) - count ? off : u32(mysize) - count);
            for (;; --u) {
                if (traits::eq(*u, *p) && traits::compare(u, p, count) == 0) return u32(u - myptr());
                if (u == myptr()) break;
            }
        }
        return npos;
    }
    u32 rfind(const E* p, u32 off = npos) const { return rfind(p, off, traits::length(p)); }
    u32 rfind(E c, u32 off = npos) const { return rfind(&c, off, 1); }

    u32 find_first_of(const basic_string& r, u32 off = 0) const { return find_first_of(r.myptr(), off, r.size()); }
    u32 find_first_of(const E* p, u32 off, u32 count) const {
        if (0 < count && off < u32(mysize)) {
            const E* const v = myptr() + u32(mysize);
            for (const E* u = myptr() + off; u < v; ++u)
                if (traits::find(p, count, *u) != nullptr) return u32(u - myptr());
        }
        return npos;
    }
    u32 find_first_of(const E* p, u32 off = 0) const { return find_first_of(p, off, traits::length(p)); }
    u32 find_first_of(E c, u32 off = 0) const { return find(&c, off, 1); }

    u32 find_last_of(const basic_string& r, u32 off = npos) const { return find_last_of(r.myptr(), off, r.size()); }
    u32 find_last_of(const E* p, u32 off, u32 count) const {
        if (0 < count && 0 < u32(mysize)) {
            const E* u = myptr() + (off < u32(mysize) ? off : u32(mysize) - 1);
            for (;; --u) {
                if (traits::find(p, count, *u) != nullptr) return u32(u - myptr());
                if (u == myptr()) break;
            }
        }
        return npos;
    }
    u32 find_last_of(const E* p, u32 off = npos) const { return find_last_of(p, off, traits::length(p)); }
    u32 find_last_of(E c, u32 off = npos) const { return rfind(&c, off, 1); }

    u32 find_first_not_of(const basic_string& r, u32 off = 0) const {
        return find_first_not_of(r.myptr(), off, r.size());
    }
    u32 find_first_not_of(const E* p, u32 off, u32 count) const {
        if (off < u32(mysize)) {
            const E* const v = myptr() + u32(mysize);
            for (const E* u = myptr() + off; u < v; ++u)
                if (traits::find(p, count, *u) == nullptr) return u32(u - myptr());
        }
        return npos;
    }
    u32 find_first_not_of(const E* p, u32 off = 0) const { return find_first_not_of(p, off, traits::length(p)); }
    u32 find_first_not_of(E c, u32 off = 0) const { return find_first_not_of(&c, off, 1); }

    u32 find_last_not_of(const basic_string& r, u32 off = npos) const {
        return find_last_not_of(r.myptr(), off, r.size());
    }
    u32 find_last_not_of(const E* p, u32 off, u32 count) const {
        if (0 < u32(mysize)) {
            const E* u = myptr() + (off < u32(mysize) ? off : u32(mysize) - 1);
            for (;; --u) {
                if (traits::find(p, count, *u) == nullptr) return u32(u - myptr());
                if (u == myptr()) break;
            }
        }
        return npos;
    }
    u32 find_last_not_of(const E* p, u32 off = npos) const { return find_last_not_of(p, off, traits::length(p)); }
    u32 find_last_not_of(E c, u32 off = npos) const { return find_last_not_of(&c, off, 1); }

    basic_string substr(u32 off = 0, u32 count = npos) const { return basic_string(*this, off, count); }

    u32 copy(E* dest, u32 count, u32 off = 0) const {
        if (u32(mysize) < off) xran();
        if (u32(mysize) - off < count) count = u32(mysize) - off;
        traits::copy(dest, myptr() + off, count);
        return count;
    }

    // ---- compare
    int compare(const basic_string& r) const { return compare(0, mysize, r.myptr(), r.size()); }
    int compare(u32 off, u32 n0, const basic_string& r) const { return compare(off, n0, r, 0, npos); }
    int compare(u32 off, u32 n0, const basic_string& r, u32 roff, u32 count) const {
        if (r.size() < roff) xran();
        if (r.size() - roff < count) count = r.size() - roff;
        return compare(off, n0, r.myptr() + roff, count);
    }
    int compare(const E* p) const { return compare(0, mysize, p, traits::length(p)); }
    int compare(u32 off, u32 n0, const E* p) const { return compare(off, n0, p, traits::length(p)); }
    int compare(u32 off, u32 n0, const E* p, u32 count) const {
        if (u32(mysize) < off) xran();
        if (u32(mysize) - off < n0) n0 = u32(mysize) - off;
        int ans = traits::compare(myptr() + off, p, n0 < count ? n0 : count);
        return ans != 0 ? ans : n0 < count ? -1 : n0 == count ? 0 : +1;
    }

    void swap(basic_string& r) {
        if (this == &r) return;
        auto tbx = bx;
        bx = r.bx;
        r.bx = tbx;
        u32 tlen = mysize;
        mysize = r.mysize;
        r.mysize = tlen;
        u32 tres = myres;
        myres = r.myres;
        r.myres = tres;
    }
};

using string = basic_string<char>;
using wstring = basic_string<be<u32>>;   // the PS3 wchar_t is 32-bit

GOWC_OFFSET(string, bx, 0x04);
GOWC_OFFSET(string, mysize, 0x14);
GOWC_OFFSET(string, myres, 0x18);
GOWC_SIZE(string, 0x1c);
GOWC_SIZE(wstring, 0x1c);

// ---- operators (Dinkumware: build a copy and append)
template <class E>
inline basic_string<E> operator+(const basic_string<E>& l, const basic_string<E>& r) {
    return basic_string<E>(l) += r;
}
template <class E>
inline basic_string<E> operator+(const E* l, const basic_string<E>& r) {
    return basic_string<E>(l) += r;
}
template <class E>
inline basic_string<E> operator+(E l, const basic_string<E>& r) {
    return basic_string<E>(1, l) += r;
}
template <class E>
inline basic_string<E> operator+(const basic_string<E>& l, const E* r) {
    return basic_string<E>(l) += r;
}
template <class E>
inline basic_string<E> operator+(const basic_string<E>& l, E r) {
    return basic_string<E>(l) += r;
}

template <class E>
inline bool operator==(const basic_string<E>& l, const basic_string<E>& r) { return l.compare(r) == 0; }
template <class E>
inline bool operator==(const E* l, const basic_string<E>& r) { return r.compare(l) == 0; }
template <class E>
inline bool operator==(const basic_string<E>& l, const E* r) { return l.compare(r) == 0; }
template <class E>
inline bool operator!=(const basic_string<E>& l, const basic_string<E>& r) { return !(l == r); }
template <class E>
inline bool operator!=(const E* l, const basic_string<E>& r) { return !(l == r); }
template <class E>
inline bool operator!=(const basic_string<E>& l, const E* r) { return !(l == r); }
template <class E>
inline bool operator<(const basic_string<E>& l, const basic_string<E>& r) { return l.compare(r) < 0; }
template <class E>
inline bool operator<(const E* l, const basic_string<E>& r) { return r.compare(l) > 0; }
template <class E>
inline bool operator<(const basic_string<E>& l, const E* r) { return l.compare(r) < 0; }
template <class E>
inline bool operator>(const basic_string<E>& l, const basic_string<E>& r) { return r < l; }
template <class E>
inline bool operator>(const E* l, const basic_string<E>& r) { return r < l; }
template <class E>
inline bool operator>(const basic_string<E>& l, const E* r) { return r < l; }
template <class E>
inline bool operator<=(const basic_string<E>& l, const basic_string<E>& r) { return !(r < l); }
template <class E>
inline bool operator<=(const E* l, const basic_string<E>& r) { return !(r < l); }
template <class E>
inline bool operator<=(const basic_string<E>& l, const E* r) { return !(r < l); }
template <class E>
inline bool operator>=(const basic_string<E>& l, const basic_string<E>& r) { return !(l < r); }
template <class E>
inline bool operator>=(const E* l, const basic_string<E>& r) { return !(l < r); }
template <class E>
inline bool operator>=(const basic_string<E>& l, const E* r) { return !(l < r); }

template <class E>
inline void swap(basic_string<E>& l, basic_string<E>& r) {
    l.swap(r);
}

}  // namespace gowc::ps3std
