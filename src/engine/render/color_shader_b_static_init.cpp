// SuperMedo God of War Collection PC - decompiled: the Movie.fx shader unit's static initializer (the
// g_ColorTexture / g_Color hashes). GOW1 and GOW2 share this code; moved verbatim from
// src/gow1/render/shader_hashes.cpp.
#include "gowc/types.h"
#include "gow1/core/crc32.h"
#include "gow1/render/shader_hashes.h"

extern "C" {
extern gowc::render::ColorShaderHashes g_007d94a0;
}

namespace gowc::render {

// (the copy of shader_hashes.cpp's color_hashes this unit inlines)
static void color_hashes(ColorShaderHashes& h) {
    h.color_texture = crc::crc32_name("g_ColorTexture");
    h.color = crc::crc32_name("g_Color");
}
// @gow1 0021556c @gow2 00320314
static void color_b_init_and_destruction(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) color_hashes(g_007d94a0);
}
// @gow1 002155e0 @gow2 00320388
void color_shader_b_static_init() { color_b_init_and_destruction(1, 0xffff); }

}  // namespace gowc::render
