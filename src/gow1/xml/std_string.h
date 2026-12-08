// SuperMedo God of War Collection PC - decompiled GOW1: the PS3 C++ library pieces TinyXML uses.
//
// The game builds TinyXML with TIXML_USE_STL, so every TIXML_STRING is a Dinkumware std::string and the
// stream functions take Dinkumware std::istream / std::ostream. The objects live in game memory and keep
// their PS3 layout. Most string member functions were inlined into the TinyXML code; the ones the
// compiler kept out of line are called through their PS3 addresses (not decompiled yet, they belong to the
// library instantiations at 0x33xxxx..0x44xxxx). The inline helpers below mirror the Dinkumware member
// functions statement by statement so the inlined copies behave exactly like the PS3 code.
//
// Allocation: the string allocator calls the game heap (mem::alloc_aligned(n + 1, 1)) and frees with
// mem::free_checked; that happens inside _Grow / _Tidy.
#pragma once
#include "sdk/ps3std/exception.h"
#include "sdk/ps3std/string.h"
#include "gow1/assets/std_error.h"
#include <cstring>

#include "gowc/types.h"

namespace gowc::render {
ps3std::string* string_assign(ps3std::string* s, const char* p);   // 0x3b5c98 (render/effect_vectors.cpp)
}

namespace gowc::xml {

// Dinkumware std::basic_string<char> (0x1c bytes)
struct StdString {
    static constexpr u32 npos = 0xffffffffu;
    static constexpr u32 kBufSize = 16;   // _BUF_SIZE: up to 15 chars live in the object itself

    u8 alval[4];              // 0x00 the (empty) allocator, padded
    union {
        char buf[16];         // 0x04 characters while res < 16
        bep<char> ptr;        // 0x04 heap buffer while res >= 16
    } bx;
    be<u32> size;             // 0x14 _Mysize
    be<u32> res;              // 0x18 _Myres (capacity; 15 while the built-in buffer is used)

    char* myptr() { return u32(res) >= kBufSize ? bx.ptr.get() : bx.buf; }
    const char* myptr() const { return u32(res) >= kBufSize ? bx.ptr.get() : bx.buf; }
    const char* c_str() const { return myptr(); }
    u32 length() const { return size; }
    bool empty() const { return u32(size) == 0; }
    // _Eos: set the length and terminate
    void eos(u32 n) {
        size = n;
        myptr()[n] = 0;
    }
    // _Inside: p points into the current contents
    bool inside(const char* p) const {
        const char* b = myptr();
        return !(p < b || b + u32(size) <= p);
    }
};
GOWC_OFFSET(StdString, bx, 0x04);
GOWC_OFFSET(StdString, size, 0x14);
GOWC_OFFSET(StdString, res, 0x18);
GOWC_SIZE(StdString, 0x1c);

// Dinkumware streams: only reached through library calls and the basic_ios virtual base
struct StdIStream;   // std::istream
struct StdOStream;   // std::ostream

// The PS3 C library FILE (fopen/fprintf/... are library functions, see the declarations below)
struct File;

}  // namespace gowc::xml

namespace gowc::ps3std {
int istream_get(xml::StdIStream* in);   // 0x443850 istream::get() (sdk/ps3std/tinyxml_vt_440.cpp)
}

// ---- library code nobody has decompiled yet (out-of-line std::string / iostream instantiations, stdio)
extern "C" {

// PS3 C library stdio (the port has no replacement yet)
int fn_0031b5a4(int c, gowc::xml::File* f);                                       // fputc
gowc::u32 fn_0031bb88(const void* p, gowc::u32 size, gowc::u32 n, gowc::xml::File* f);   // fwrite
int fn_00324568(gowc::xml::File* f, const char* fmt, ...);                        // fprintf
int fn_0031b698(const char* s, gowc::xml::File* f);                               // fputs
gowc::xml::File* fn_0031b530(const char* name, const char* mode);                 // fopen
int fn_0031b150(gowc::xml::File* f);                                              // fclose
int fn_0031bab8(gowc::xml::File* f, gowc::s32 offset, int whence);                // fseek
gowc::s32 fn_0031bb2c(gowc::xml::File* f);                                        // ftell
gowc::u32 fn_0031b8b4(void* p, gowc::u32 size, gowc::u32 n, gowc::xml::File* f);  // fread
}

namespace gowc::xml {

StdString* string_append(StdString* s, const char* p, u32 n);   // 0x43fd30 append(const char*, n) (xml/iostream.cpp)
StdOStream* ostream_put_cstr(StdOStream* os, const char* s);        // 0x43dc60 operator<<(ostream&, const char*)
StdOStream* ostream_put_string(StdOStream* os, const StdString* s); // 0x43d3a0 operator<<(ostream&, const string&)

// the out-of-line string members (assets/std_error.cpp: string_tidy 0x370790, string_grow 0x371054,
// string_assign 0x3713ac)
inline void str_tidy_ool(StdString* s, bool built, u32 newsize) {
    assets::string_tidy(reinterpret_cast<ps3std::string*>(s), built, newsize);
}
inline bool str_grow_ool(StdString* s, u32 newsize, bool trim) {
    return assets::string_grow(reinterpret_cast<ps3std::string*>(s), newsize, trim);
}
inline StdString* str_assign_ool(StdString* s, const StdString* right, u32 pos, u32 count) {
    return reinterpret_cast<StdString*>(assets::string_assign(reinterpret_cast<ps3std::string*>(s),
                                                              reinterpret_cast<const ps3std::string*>(right), pos, count));
}

// ---- std::string operations (Dinkumware member functions; see the file comment)

// basic_string(): _Tidy()
inline void str_construct(StdString* s) {
    s->res = StdString::kBufSize - 1;
    s->eos(0);
}
// ~basic_string(): _Tidy(true)
inline void str_destruct(StdString* s) { str_tidy_ool(s, true, 0); }
inline bool str_grow(StdString* s, u32 n, bool trim = false) { return str_grow_ool(s, n, trim); }
inline void str_xran(const StdString*) { ps3std::xran(); }   // 0x339e04 _Xran
inline void str_xlen(const StdString*) { ps3std::xlen(); }   // 0x33972c _Xlen

// operator=(const char*) / assign(const char*)
inline StdString* str_assign(StdString* s, const char* p) {
    return reinterpret_cast<StdString*>(render::string_assign(reinterpret_cast<ps3std::string*>(s), p));
}
// assign(right, pos, count); operator=(const string&) is assign(right, 0, npos)
inline StdString* str_assign(StdString* s, const StdString* r, u32 pos, u32 count) {
    return str_assign_ool(s, r, pos, count);
}
inline StdString* str_assign(StdString* s, const StdString* r) { return str_assign_ool(s, r, 0, StdString::npos); }
// assign(const char*, n)
inline StdString* str_assign(StdString* s, const char* p, u32 n) {
    if (s->inside(p)) return str_assign_ool(s, s, u32(p - s->myptr()), n);   // substring of itself
    if (str_grow(s, n)) {
        std::memcpy(s->myptr(), p, n);
        s->eos(n);
    }
    return s;
}

// append(const char*, n) / operator+=(const char*)
inline StdString* str_append(StdString* s, const char* p, u32 n) { return string_append(s, p, n); }
inline StdString* str_append(StdString* s, const char* p) { return string_append(s, p, u32(std::strlen(p))); }
// append(right, off, count); operator+=(const string&) is append(right, 0, npos)
inline StdString* str_append(StdString* s, const StdString* r, u32 off = 0, u32 count = StdString::npos) {
    if (u32(r->size) < off) str_xran(s);
    u32 num = u32(r->size) - off;
    if (num < count) count = num;
    if (StdString::npos - u32(s->size) <= count) str_xlen(s);
    if (count != 0) {
        u32 newsize = u32(s->size) + count;
        if (str_grow(s, newsize)) {
            std::memcpy(s->myptr() + u32(s->size), r->myptr() + off, count);
            s->eos(newsize);
        }
    }
    return s;
}
// push_back(c) / operator+=(char) / append(1, c)
inline void str_push_back(StdString* s, char c) {
    if (StdString::npos - u32(s->size) <= 1) str_xlen(s);
    u32 n = u32(s->size) + 1;
    if (str_grow(s, n)) {
        s->myptr()[u32(s->size)] = c;
        s->eos(n);
    }
}
// reserve(n)
inline void str_reserve(StdString* s, u32 newcap) {
    if (u32(s->size) <= newcap && u32(s->res) != newcap) {
        u32 len = s->size;
        if (str_grow(s, newcap, true)) s->eos(len);
    }
}
// erase(off, count)
inline StdString* str_erase(StdString* s, u32 off, u32 count = StdString::npos) {
    if (u32(s->size) < off) str_xran(s);
    if (u32(s->size) - off < count) count = u32(s->size) - off;
    if (count != 0) {
        char* p = s->myptr();
        std::memmove(p + off, p + off + count, u32(s->size) - off - count);
        s->eos(u32(s->size) - count);
    }
    return s;
}
// compare(const string&): <0, 0, >0
inline int str_compare(const StdString* a, const StdString* b) {
    u32 an = a->size, bn = b->size;
    int r = std::memcmp(a->myptr(), b->myptr(), an < bn ? an : bn);
    if (r != 0) return r;
    return an < bn ? -1 : (an == bn ? 0 : 1);
}
// find(c, off)
inline u32 str_find(const StdString* s, char c, u32 off = 0) {
    u32 n = s->size;
    if (off < n) {
        const char* base = s->myptr();
        const void* hit = std::memchr(base + off, static_cast<unsigned char>(c), n - off);
        if (hit) return u32(static_cast<const char*>(hit) - base);
    }
    return StdString::npos;
}

// ---- streams: the basic_ios virtual base (its offset sits 12 bytes before the vtable pointer target)
inline u8* stream_ios(const void* stream) {
    u32 vptr = *static_cast<const be<u32>*>(stream);
    s32 off = *ptr<be<s32>>(vptr - 12);
    return const_cast<u8*>(static_cast<const u8*>(stream)) + off;
}
// ios_base::_Mystate (goodbit 0, eofbit 1, failbit 2, badbit 4)
inline u32 stream_state(const void* stream) { return *reinterpret_cast<be<u32>*>(stream_ios(stream) + 8); }
inline bool stream_good(const void* stream) { return stream_state(stream) == 0; }

}  // namespace gowc::xml
