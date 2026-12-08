// SuperMedo God of War Collection PC - decompiled GOW1: the buffered reader the asset loaders read files
// through (vtable 0x4d3a20). A subclass refills the buffer (slot 2); the memory reader (vtable 0x4d85a0)
// starts with the whole file in the buffer and has nothing to refill with.
#pragma once
#include "gowc/types.h"

namespace gowc::core {

struct Reader;
struct ReaderVt {
    void (*dtor)(Reader* self);                         // 0x00
    void (*destroy)(Reader* self);                      // 0x04 deleting destructor
    u32 (*fill)(Reader* self, u8* buf, u32 size);       // 0x08 the bytes read into buf
};
struct Reader {
    bep<const ReaderVt> vt;   // 0x00
    be<u32> pos;              // 0x04 in the buffer
    be<u32> end;              // 0x08 valid bytes in the buffer
    be<u32> buf_size;         // 0x0c
    bep<u8> buf;              // 0x10
    u8 owns_buf, _15[3];      // 0x14 the buffer is freed with the reader
    be<u32> total;            // 0x18 bytes consumed
};
static_assert(sizeof(Reader) == 0x1c);

void reader_construct(Reader* r, u8* buf, u32 size, bool owns);   // 0x10e420 (the buffer is full)
void reader_destruct(Reader* r);                                   // 0x10e584 (copy 0x10e548)
// copies n bytes to out (skips them when out is null)
void reader_read(Reader* r, void* out, u32 n);                     // 0x10e688

// the next n bytes in place (their address in the buffer; nothing is refilled)
u8* reader_take(Reader* r, u32 n);                                 // 0x10e4cc

void read_u32(be<u32>* out, Reader* r);    // 0x267074
void read_vec2(be<f32>* v, Reader* r);     // 0x2720dc
void read_vec3(be<f32>* v, Reader* r);     // 0x1027fc
void read_vec4(be<f32>* v, Reader* r);     // 0x27220c (copy 0x267674)
void read_16(u8* out, Reader* r);          // 0x27242c sixteen raw bytes

// a reader over a block of memory: owns it when `owned` is 1
void mem_reader_construct(Reader* r, u8* data, u32 size, u32 owned);   // 0x266f40
void mem_reader_destruct(Reader* r);                                   // 0x3fd08c

template <class T>
T read_be(Reader* r) {
    T v;
    reader_read(r, &v, sizeof(T));
    return v;
}

}  // namespace gowc::core
