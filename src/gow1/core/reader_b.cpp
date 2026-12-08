// SuperMedo God of War Collection PC - decompiled GOW1: the memory reader's deleting
// destructor (slot 1 of its vtable 0x4d85a0, reader.cpp).
#include "gow1/core/reader.h"

#include <new>

#include "gow1/core/stream.h"
#include "gow1/mem/heap.h"
#include "gow1/assets/asset_path.h"
#include "sdk/ps3std/vector.h"
#include "sdk/ps3std/string.h"

namespace gowc::core {

// @gow1 003fd048 @gow2 003de130  ~mem_reader (deleting): ~mem_reader (its vtable, then ~reader), then freed
void mem_reader_destroy(Reader* r) {
    mem_reader_destruct(r);
    mem::free_checked(r);
}

// a 16-byte value (four words) copied
// @gow1 0027237c @gow2 001935cc @gow1 002723a0 @gow2 001935f0
void quad_copy(be<u32>* out, const be<u32>* in) {
    out[0] = u32(in[0]);
    out[1] = u32(in[1]);
    out[2] = u32(in[2]);
    out[3] = u32(in[3]);
}

// a 16-byte value written to the stream
// @gow1 002723c4 @gow2 00193614
void quad_write(const void* v, Stream* s) { stream_write(s, v, 0x10); }

// @gow1 0026702c @gow2 00188044  a word turned left by 8 bits (0xAARRGGBB -> 0xRRGGBBAA)
u32 word_rotl8(const be<u32>* w) {
    const u32 v = *w;
    return (v << 8) | (v >> 24);
}


// ---- more reader / stream helpers that nothing in GOW1 calls

// @gow1 0010e470 @gow2 001850a0  the buffer refilled from the start (slot 2)
void reader_refill(Reader* r) {
    const u32 got = r->vt->fill(r, r->buf.get(), r->buf_size);
    r->pos = 0;
    r->end = got;
}

// @gow1 0010e5c0 @gow2 001851f0 @gow1 0010e624 @gow2 00185254  a reader with its own empty buffer of `size` bytes (freed with it)
void reader_construct_alloc(Reader* r, u32 size) {
    reader_construct(r, static_cast<u8*>(mem::alloc(size)), size, true);
    r->end = 0;
}

// @gow1 00266fe0 @gow2 00187ff8  an RGB565 colour as an opaque 0xAARRGGBB word (each channel's top bits repeated below)
be<u32>* rgb565_to_argb(be<u32>* out, u32 c565) {
    const u32 v = c565 & 0xffff;
    u32 r = (v >> 8) & 0xf8;
    u32 g = (v >> 3) & 0xfc;
    u32 b = (v << 3) & 0xf8;
    r |= r >> 5;
    g |= g >> 6;
    b |= b >> 5;
    *out = 0xff000000u | (r << 16) | (g << 8) | b;
    return out;
}

// @gow1 0026703c @gow2 00188054  a word into the stream as it is
void word_write(const be<u32>* w, Stream* s) { stream_write(s, w, 4); }

// @gow1 00267728 @gow2 00188740  four floats from the reader (another copy of read_vec4)
void read_vec4_copy(be<f32>* v, Reader* r) {
    for (int i = 0; i < 4; ++i) v[i] = read_be<be<f32>>(r);
}

// @gow1 002677e0 @gow2 001887f8  a vector of words into the stream: the count, then each word
void word_vec_write(const ps3std::vector<be<u32>>* v, Stream* s) {
    stream_write_be<u32>(s, v->size());
    for (const be<u32>* p = v->first.get(); p != v->last.get(); ++p) stream_write(s, p, 4);
}

// @gow1 003fd0c0 @gow2 003de1a8  vector<word>::insert(where, first, last) (Dinkumware's _Insert, forward iterators)
void word_vec_insert(ps3std::vector<be<u32>>* v, be<u32>* where, const be<u32>* first, const be<u32>* last) {
    using T = be<u32>;
    const u32 count = u32(last - first);
    const u32 capacity = v->capacity();
    if (count == 0) return;
    if (ps3std::max_size<T>() - v->size() < count) ps3std::throw_length_error("vector<T> too long");
    if (capacity < v->size() + count) {
        u32 cap = ps3std::max_size<T>() - capacity / 2 < capacity ? 0 : capacity + capacity / 2;
        if (cap < v->size() + count) cap = v->size() + count;
        T* buf = ps3std::allocate<T>(cap);
        T* p = buf;
        for (T* s = v->first.get(); s != where; ++s, ++p) *p = *s;
        for (const T* s = first; s != last; ++s, ++p) *p = *s;
        for (T* s = where; s != v->last.get(); ++s, ++p) *p = *s;
        const u32 n = v->size() + count;
        if (T* f = v->first.get()) ps3std::deallocate(f);
        v->end = buf + cap;
        v->last = buf + n;
        v->first = buf;
    } else if (u32(v->last.get() - where) < count) {
        T* old_last = v->last.get();
        const u32 tail = u32(old_last - where);
        T* p = where + count;
        for (T* s = where; s != old_last; ++s, ++p) *p = *s;
        p = old_last;
        for (const T* s = first + tail; s != last; ++s, ++p) *p = *s;
        v->last = old_last + count;
        for (u32 i = 0; i < tail; ++i) where[i] = first[i];
    } else {
        T* old_last = v->last.get();
        T* p = old_last;
        for (T* s = old_last - count; s != old_last; ++s, ++p) *p = *s;
        v->last = p;
        for (T *s = old_last - count, *d = old_last; s != where;) *--d = *--s;
        for (u32 i = 0; i < count; ++i) where[i] = first[i];
    }
}

// A zero-terminated string read byte by byte into a vector<char> (the terminator pushed too), then the
// string made from the vector's text; the vector is freed
// @gow1 0010e8a4 @gow2 001854d4
void read_cstring(ps3std::basic_string<char>* out, Reader* r) {
    ps3std::vector<char> v;
    v.construct();
    char c;
    do {
        reader_read(r, &c, 1);
        v.push_back(c);
    } while (c != 0);
    new (out) ps3std::basic_string<char>(v.first.get());
    if (v.first) ps3std::deallocate(v.first.get());
}

// @gow1 002678a4 @gow2 001888bc  `other`'s words appended; the old count returned
s32 word_vec_append(ps3std::vector<be<u32>>* v, const ps3std::vector<be<u32>>* other) {
    const s32 old = s32(v->size());
    word_vec_insert(v, v->last.get(), other->first.get(), other->last.get());
    return old;
}

}  // namespace gowc::core

namespace gowc::assets {

// @gow1 00272460 @gow2 001936b0  a 16-byte id as text: "%x%x%x%x-%x%x-%x%x-%x%x-%x%x%x%x%x%x" of its bytes
string* guid_to_string(string* out, const u8* id) {
    return string_printf(out, "%x%x%x%x-%x%x-%x%x-%x%x-%x%x%x%x%x%x", id[0], id[1], id[2], id[3], id[4], id[5],
                         id[6], id[7], id[8], id[9], id[10], id[11], id[12], id[13], id[14], id[15]);
}

}  // namespace gowc::assets
