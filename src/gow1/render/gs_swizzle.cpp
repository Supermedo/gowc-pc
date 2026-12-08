// SuperMedo God of War Collection PC - decompiled GOW1: the GS local-memory copy (see gs_swizzle.h).
#include "gow1/render/gs_swizzle.h"

#include <cstring>

#include "gow1/mem/heap.h"

extern "C" {
extern gowc::render::GsLocalMemory g_006d3148;   // cleared by the data static init
}

namespace gowc::render {

namespace {

// the GS layout tables: block order in a page, word (and byte / nibble) order in a column
// @gow1 00478300
const u32 kColumn32[16] = {
    0, 1, 4, 5, 8, 9, 12, 13, 2, 3, 6, 7, 10, 11, 14, 15,
};
// @gow1 00478340
const u32 kBlock32[32] = {
    0, 1, 4, 5, 16, 17, 20, 21, 2, 3, 6, 7, 18, 19, 22, 23, 8, 9, 12, 13, 24, 25, 28, 29, 10, 11, 14, 15, 26, 27, 30, 31,
};
// @gow1 004783c0
const u32 kColumn16[32] = {
    0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15,
};
// @gow1 00478440
const u32 kBlock16[32] = {
    0, 2, 8, 10, 1, 3, 9, 11, 4, 6, 12, 14, 5, 7, 13, 15, 16, 18, 24, 26, 17, 19, 25, 27, 20, 22, 28, 30, 21, 23, 29, 31,
};
// @gow1 004784c0
const u32 kHalf16[32] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1,
};
// @gow1 00478540
const u32 kColumn8[128] = {
    0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15,
    8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7,
    8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7,
    0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15,
};
// @gow1 00478740
const u32 kBlock8[32] = {
    0, 1, 4, 5, 16, 17, 20, 21, 2, 3, 6, 7, 18, 19, 22, 23, 8, 9, 12, 13, 24, 25, 28, 29, 10, 11, 14, 15, 26, 27, 30, 31,
};
// @gow1 004787c0
const u32 kByte8[64] = {
    0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2, 2, 2, 2,
    1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3,
};
// @gow1 004788c0
const u32 kNibble4[128] = {
    0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 4, 4, 6, 6, 6, 6, 6, 6, 6, 6,
    0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 4, 4, 6, 6, 6, 6, 6, 6, 6, 6,
    1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 5, 5, 5, 5, 5, 5, 5, 5, 7, 7, 7, 7, 7, 7, 7, 7,
    1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 5, 5, 5, 5, 5, 5, 5, 5, 7, 7, 7, 7, 7, 7, 7, 7,
};
// @gow1 00478ac0
const u32 kColumn4[256] = {
    0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13,
    2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15,
    8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5,
    10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7,
    8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5,
    10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7,
    0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13, 0, 1, 4, 5, 8, 9, 12, 13,
    2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15, 2, 3, 6, 7, 10, 11, 14, 15,
};
// @gow1 00478ec0
const u32 kBlock4[32] = {
    0, 2, 8, 10, 1, 3, 9, 11, 4, 6, 12, 14, 5, 7, 13, 15, 16, 18, 24, 26, 17, 19, 25, 27, 20, 22, 28, 30, 21, 23, 29, 31,
};
GsLocalMemory& gs_mem() { return g_006d3148; }

u8* word_at(u32 word) { return gs_mem().mem.get() + word * 4; }

// the word of pixel (x, y): pages of 32 blocks, blocks of 4 columns, columns of 16 words
u32 word_32(s32 bp, s32 bw, s32 x, s32 y) {
    const s32 page = x / 64 + (y / 32) * bw;
    const s32 block = s32(kBlock32[((y % 32) / 8) * 8 + (x % 64) / 8]);
    const s32 column = (y % 8) / 2;
    return u32(((page * 32 + block) * 4 + column) * 16 + s32(kColumn32[(y % 2) * 8 + x % 8]) + bp * 64);
}
u8* pixel_16(s32 bp, s32 bw, s32 x, s32 y) {
    const s32 page = x / 64 + (y / 64) * bw;
    const s32 block = s32(kBlock16[((y % 64) / 8) * 4 + (x % 64) / 16]);
    const s32 column = (y % 8) / 2;
    const s32 pos = (y % 2) * 16 + x % 16;
    return word_at(u32(((page * 32 + block) * 4 + column) * 16 + s32(kColumn16[pos]) + bp * 64)) +
           kHalf16[pos] * 2;
}
u8* pixel_8(s32 bp, s32 bw, s32 x, s32 y) {
    const s32 page = x / 128 + (y / 64) * bw;
    const s32 block = s32(kBlock8[((y % 64) / 16) * 8 + (x % 128) / 16]);
    const s32 column = (y % 16) / 4;
    const s32 pos = (y % 4) * 16 + x % 16;
    return word_at(u32(((page * 32 + block) * 4 + column) * 16 + s32(kColumn8[(column & 1) * 64 + pos]) +
                       bp * 64)) +
           kByte8[pos];
}
// the byte holding pixel (x, y), and whether it is the high nibble
u8* pixel_4(s32 bp, s32 bw, s32 x, s32 y, bool* high) {
    const s32 page = x / 128 + (y / 128) * bw;
    const s32 block = s32(kBlock4[((y % 128) / 16) * 4 + (x % 128) / 32]);
    const s32 column = (y % 16) / 4;
    const s32 pos = (y % 4) * 32 + x % 32;
    const u32 nibble = kNibble4[pos];
    *high = nibble & 1;
    return word_at(u32(((page * 32 + block) * 4 + column) * 16 + s32(kColumn4[(column & 1) * 128 + pos]) +
                       bp * 64)) +
           (s32(nibble) >> 1);
}

// the scratch memory: at least 0x2000 words
void gs_mem_create(s32 words) {
    if (words < 0x2000) words = 0x2000;
    if (gs_mem().mem) mem::free_checked(gs_mem().mem.get());
    gs_mem().words = u32(words);
    gs_mem().mem = static_cast<u8*>(mem::alloc(u32(words) * 4));
}
void gs_mem_free() {
    mem::free_checked(gs_mem().mem.get());
    gs_mem().words = 0;
    gs_mem().mem = nullptr;
}

}  // namespace

// @gow1 001ee944
void gs_write_32(s32 bp, s32 bw, s32 x0, s32 y0, s32 w, s32 h, const void* src) {
    auto* s = static_cast<const u8*>(src);
    for (s32 y = y0; y < y0 + h; ++y)
        for (s32 x = x0; x < x0 + w; ++x, s += 4) std::memcpy(word_at(word_32(bp, bw, x, y)), s, 4);
}

// @gow1 001eead4
void gs_read_32(s32 bp, s32 bw, s32 x0, s32 y0, s32 w, s32 h, void* dst) {
    auto* d = static_cast<u8*>(dst);
    for (s32 y = y0; y < y0 + h; ++y)
        for (s32 x = x0; x < x0 + w; ++x, d += 4) std::memcpy(d, word_at(word_32(bp, bw, x, y)), 4);
}

// @gow1 001eec64
void gs_write_16(s32 bp, s32 bw, s32 x0, s32 y0, s32 w, s32 h, const void* src) {
    auto* s = static_cast<const u8*>(src);
    for (s32 y = y0; y < y0 + h; ++y)
        for (s32 x = x0; x < x0 + w; ++x, s += 2) std::memcpy(pixel_16(bp, bw, x, y), s, 2);
}

// @gow1 001eee08
void gs_read_16(s32 bp, s32 bw, s32 x0, s32 y0, s32 w, s32 h, void* dst) {
    auto* d = static_cast<u8*>(dst);
    for (s32 y = y0; y < y0 + h; ++y)
        for (s32 x = x0; x < x0 + w; ++x, d += 2) std::memcpy(d, pixel_16(bp, bw, x, y), 2);
}

// @gow1 001eefac
void gs_write_8(s32 bp, s32 bw, s32 x0, s32 y0, s32 w, s32 h, const void* src) {
    auto* s = static_cast<const u8*>(src);
    for (s32 y = y0; y < y0 + h; ++y)
        for (s32 x = x0; x < x0 + w; ++x) *pixel_8(bp, bw, x, y) = *s++;
}

// @gow1 001ef16c
void gs_read_8(s32 bp, s32 bw, s32 x0, s32 y0, s32 w, s32 h, void* dst) {
    auto* d = static_cast<u8*>(dst);
    for (s32 y = y0; y < y0 + h; ++y)
        for (s32 x = x0; x < x0 + w; ++x) *d++ = *pixel_8(bp, bw, x, y);
}

// @gow1 001ef32c  (the nibble phase runs on across rows)
void gs_write_4(s32 bp, s32 bw, s32 x0, s32 y0, s32 w, s32 h, const void* src) {
    auto* s = static_cast<const u8*>(src);
    bool odd = false;
    for (s32 y = y0; y < y0 + h; ++y)
        for (s32 x = x0; x < x0 + w; ++x) {
            bool high;
            u8* p = pixel_4(bp, bw, x, y, &high);
            const u8 v = odd ? *s >> 4 : *s & 0xf;
            *p = high ? u8((*p & 0x0f) | (v << 4)) : u8((*p & 0xf0) | v);
            if (odd) ++s;
            odd = !odd;
        }
}

// @gow1 001ef578
void gs_read_4(s32 bp, s32 bw, s32 x0, s32 y0, s32 w, s32 h, void* dst) {
    auto* d = static_cast<u8*>(dst);
    bool odd = false;
    for (s32 y = y0; y < y0 + h; ++y)
        for (s32 x = x0; x < x0 + w; ++x) {
            bool high;
            const u8* p = pixel_4(bp, bw, x, y, &high);
            const u8 v = high ? *p >> 4 : *p & 0xf;
            *d = odd ? u8((*d & 0x0f) | (v << 4)) : u8((*d & 0xf0) | v);
            if (odd) ++d;
            odd = !odd;
        }
}

// @gow1 001ef8a0
void gs_reswizzle_4_to_32(s32 w, s32 h, const void* src, void* dst, s32* out_w, s32* out_h) {
    gs_mem_create(w * h / 2);
    const s32 bw = (w + 0x3f) >> 6;
    gs_write_4(0, bw, 0, 0, w, h, src);
    if (w < h) {
        *out_w = w >> 2;
        *out_h = h >> 1;
    } else {
        *out_w = w >> 1;
        *out_h = h >> 2;
    }
    gs_read_32(0, bw, 0, 0, *out_w, *out_h, dst);
    gs_mem_free();
}

// @gow1 001ef9f4
void gs_reswizzle_8_to_32(s32 w, s32 h, const void* src, void* dst) {
    gs_mem_create(w * h);
    const s32 bw = (w + 0x3f) >> 6;
    gs_write_8(0, bw, 0, 0, w, h, src);
    gs_read_32(0, bw, 0, 0, w >> 1, h >> 1, dst);
    gs_mem_free();
}

// @gow1 001efafc
void gs_reswizzle_4_to_32_wide(s32 w, s32 h, const void* src, void* dst) {
    gs_mem_create(w * h / 2);
    const s32 bw = (w + 0x3f) >> 6;
    gs_write_4(0, bw, 0, 0, w, h, src);
    gs_read_32(0, bw, 0, 0, w >> 1, h >> 2, dst);
    gs_mem_free();
}

// @gow1 001efc0c
void gs_reswizzle_32_to_8(s32 w, s32 h, const void* src, void* dst) {
    gs_mem_create(w * h);
    const s32 bw = (w + 0x3f) >> 6;
    gs_write_32(0, bw, 0, 0, w >> 1, h >> 1, src);
    gs_read_8(0, bw, 0, 0, w, h, dst);
    gs_mem_free();
}

// @gow1 001efd14
void gs_reswizzle_4_to_16(s32 w, s32 h, const void* src, void* dst) {
    gs_mem_create(w * h / 2);
    gs_write_4(0, (w + 0x3f) >> 6, 0, 0, w, h, src);
    gs_read_16(0, ((w >> 1) + 0x3f) >> 6, 0, 0, w >> 1, h >> 1, dst);
    gs_mem_free();
}

}  // namespace gowc::render
