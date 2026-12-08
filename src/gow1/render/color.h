// SuperMedo God of War Collection PC - decompiled GOW1: the colour helpers (0x2670b8-0x267674, next to
// texture.cpp's rgba_to_argb 0x2670fc). A colour is four floats R, G, B, A (0..1) or a packed u32.
#pragma once
#include "gowc/types.h"

namespace gowc::core {
struct Reader;
struct Stream;
}

namespace gowc::render {

// a packed colour, four raw bytes from the reader
void read_color32(be<u32>* out, core::Reader* r);                        // 0x2670b8
// alpha within 0.0001 of 1
s32 color_is_opaque(const be<f32>* rgba);                                // 0x267110
// HSV (hue in degrees, saturation and value 0..1) to RGB, alpha copied. Returns out
be<f32>* color_from_hsv(be<f32>* out, f32 hue, f32 sat, f32 value, f32 alpha);   // 0x26713c
// three floats packed into a LogLuv-style u32: log luminance in the top byte and the low byte,
// the two chromaticities in bytes 1 and 2. Returns out
be<u32>* color_pack_logluv(be<u32>* out, const be<f32>* rgb);            // 0x267260
// any of the four components differs by FLT_EPSILON or more
bool color_differs(const be<f32>* a, const be<f32>* b);                  // 0x267538
// the four floats to the stream, one at a time
void write_color(const be<f32>* rgba, core::Stream* s);                  // 0x2675c0

}  // namespace gowc::render
