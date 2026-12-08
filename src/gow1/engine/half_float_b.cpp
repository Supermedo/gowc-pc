// SuperMedo God of War Collection PC - decompiled GOW1: the 16-bit float ("half") helpers
// next to zero_vectors.cpp that nothing in GOW1 calls: float <-> half (round to nearest even, infinities and
// NaNs kept, denormals made), a half written to / read from the streams, and a 4x4 matrix compare.
#include <cstring>

#include "gow1/core/reader.h"
#include "gow1/core/stream.h"

namespace gowc::engine {

// @gow1 002719e0 @gow2 0018f490  a float as a half
u16 half_from_float(f32 f) {
    u32 bits;
    std::memcpy(&bits, &f, 4);
    const s32 e8 = s32((bits >> 23) & 0xff);
    s32 m = s32(bits & 0x7fffff);
    const u32 sign = (bits >> 16) & 0x8000;
    s32 e = e8 - 0x70;
    if (e <= 0) {
        if (e < -10) return u16(sign);
        const s32 shift = 14 - e;
        const s32 mm = m | 0x800000;
        const s32 r = ((1 << (shift - 1)) - 1 + mm + ((mm >> shift) & 1)) >> shift;
        return u16(sign | u32(r));
    }
    if (e == 0x8f) {   // infinity / NaN
        if (m == 0) return u16(sign | 0x7c00);
        const s32 mm = m >> 13;
        return u16(sign | u32(mm) | 0x7c00 | (u32(mm - 1) >> 31));   // a NaN stays a NaN
    }
    m = m + 0xfff + ((m >> 13) & 1);
    if (m & 0x800000) {
        m = 0;
        e = e8 - 0x6f;
    }
    if (e > 30) return u16(sign | 0x7c00);
    return u16(u32(e << 10) | sign | u32(m >> 13));
}

// @gow1 00271ae8 @gow2 0018f598  a half as a float
f32 half_to_float(u32 h) {
    s32 e = s32((h >> 10) & 0x1f);
    u32 m = h & 0x3ff;
    const u32 sign = h >> 15;
    u32 bits;
    if (e == 0) {
        if (m == 0) {
            bits = sign << 31;
        } else {
            do {
                m <<= 1;
                e -= 1;
            } while ((m & 0x400) == 0);
            m &= ~0x400u;
            bits = (m << 13) | (sign << 31) | (u32(e + 0x71) << 23);
        }
    } else if (e == 0x1f) {
        bits = (sign << 31) | 0x7f800000u;
        if (m != 0) bits = (m << 13) | (sign << 31) | 0x7f800000u;
    } else {
        bits = (m << 13) | (sign << 31) | (u32(e + 0x70) << 23);
    }
    f32 f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// @gow1 00271b88 @gow2 0018f638  a half into the stream
void half_write(const be<u16>* h, core::Stream* s) { core::stream_write_be<u16>(s, *h); }

// @gow1 00271bc0 @gow2 0018f670 @gow2 0018f6b4 @gow1 00271c04  a half from the reader (two identical copies)
void half_read(be<u16>* h, core::Reader* r) { *h = u16(core::read_be<be<u16>>(r)); }

// @gow1 00271c48 @gow2 00190c60  1: the two 4x4 matrices are byte for byte the same
s32 mat4_same(const void* a, const void* b) { return std::memcmp(a, b, 0x40) == 0 ? 1 : 0; }

// @gow1 00269438 @gow2 0018a450  `n` halves as floats
void halves_to_floats(const be<u16>* src, be<f32>* dst, s32 n) {
    for (s32 i = 0; i < n; i++) dst[i] = half_to_float(u16(src[i]));
}

}  // namespace gowc::engine
