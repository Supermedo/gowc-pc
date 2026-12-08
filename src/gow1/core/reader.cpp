// SuperMedo God of War Collection PC - decompiled GOW1: the buffered reader (see reader.h).
#include "sdk/cxxrt.h"
#include "gow1//core/reader.h"

#include <cstring>

#include "gow1/mem/heap.h"

// not decompiled yet
namespace gowc::core { void mem_reader_destroy(gowc::core::Reader* r); }   // 0x3fd048 (B)
extern "C" {
}

namespace gowc::core {

namespace {

// @gow1 0010e4f4 @gow2 00185124
void reader_destroy(Reader* r) {
    reader_destruct(r);
    mem::free_checked(r);
}

const ReaderVt g_reader_vt = {reader_destruct, reader_destroy,
                              reinterpret_cast<u32 (*)(Reader*, u8*, u32)>(gowc::sdk::pure_virtual_called)};   // @gow1 004d3a20 @gow2 00513310

// @gow1 00266f38
u32 mem_reader_fill(Reader*, u8*, u32) { return 0; }

const ReaderVt g_mem_reader_vt = {mem_reader_destruct, gowc::core::mem_reader_destroy, mem_reader_fill};   // @gow1 004d85a0 @gow2 00513340

}  // namespace

// @gow1 0010e420 @gow2 00185050 @gow1 0010e448 @gow2 00185078
void reader_construct(Reader* r, u8* buf, u32 size, bool owns) {
    r->buf_size = size;
    r->total = 0;
    r->vt = &g_reader_vt;
    r->buf = buf;
    r->owns_buf = owns;
    r->pos = 0;
    r->end = size;
}

// @gow1 0010e584 @gow2 001851b4  @gow1 0010e548 @gow2 00185178
void reader_destruct(Reader* r) {
    r->vt = &g_reader_vt;
    if (r->owns_buf) mem::free_checked(r->buf.get());
}

// @gow1 0010e688 @gow2 001852b8
void reader_read(Reader* r, void* out, u32 n) {
    const u32 requested = n;
    u32 pos = r->pos;
    u32 avail = u32(r->end) - pos;
    if (out) {
        u8* dst = static_cast<u8*>(out);
        u32 done = 0;
        if (n > avail) {
            u32 got;
            do {
                std::memcpy(dst + done, r->buf.get() + pos, avail);
                n -= avail;
                done += avail;
                got = r->vt->fill(r, r->buf.get(), r->buf_size);
                r->pos = 0;
                r->end = got;
                avail = got;
                pos = 0;
            } while (got < n);
        }
        std::memcpy(dst + done, r->buf.get() + pos, n);
        r->pos = u32(r->pos) + n;
    } else {
        if (n > avail) {
            u32 got;
            do {
                n -= avail;
                got = r->vt->fill(r, r->buf.get(), r->buf_size);
                r->pos = 0;
                r->end = got;
                avail = got;
            } while (got < n);
            pos = 0;
        }
        r->pos = n + pos;
    }
    r->total = u32(r->total) + requested;
}

// @gow1 0010e4cc @gow2 001850fc
u8* reader_take(Reader* r, u32 n) {
    const u32 pos = r->pos;
    r->pos = pos + n;
    r->total = u32(r->total) + n;
    return r->buf.get() + pos;
}

// @gow1 00267074 @gow2 0018808c
void read_u32(be<u32>* out, Reader* r) {
    *out = read_be<be<u32>>(r);
}

// @gow1 002720dc @gow1 00272060 @gow2 00192e0c @gow2 00192e88
void read_vec2(be<f32>* v, Reader* r) {
    for (int i = 0; i < 2; ++i) v[i] = read_be<be<f32>>(r);
}

// @gow1 001027fc @gow1 00102894 @gow2 00193278 @gow2 00193310
void read_vec3(be<f32>* v, Reader* r) {
    for (int i = 0; i < 3; ++i) v[i] = read_be<be<f32>>(r);
}

// @gow1 0027220c @gow2 0019345c @gow1 002722c0 @gow2 00193510 @gow1 00267674 @gow2 0018868c
void read_vec4(be<f32>* v, Reader* r) {
    for (int i = 0; i < 4; ++i) v[i] = read_be<be<f32>>(r);
}

// @gow1 00266f40 @gow2 001878d0 @gow2 00187920 @gow1 00266f90
void mem_reader_construct(Reader* r, u8* data, u32 size, u32 owned) {
    reader_construct(r, data, size, owned == 1);
    r->vt = &g_mem_reader_vt;
}

// @gow1 003fd08c @gow2 003de174
void mem_reader_destruct(Reader* r) {
    r->vt = &g_mem_reader_vt;
    reader_destruct(r);
}

}  // namespace gowc::core

namespace gowc::core {

// @gow1 0027242c @gow2 0019367c @gow1 002723f8 @gow2 00193648  sixteen raw bytes (an id or a key)
void read_16(u8* out, Reader* r) { reader_read(r, out, 0x10); }

}  // namespace gowc::core
