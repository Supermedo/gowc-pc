// SuperMedo God of War Collection PC - decompiled GOW1 (P27): the shader-hash static initializers whose GOW2 code
// differs (split out of shader_hashes.cpp, so gow2 shares the rest): the common parameter
// hashes' unit (GOW2 calls another copy of the constructor) and the Default.fx colour hashes (GOW2 keeps them
// elsewhere).
#include "gow1/render/shader_hashes.h"

#include "gowc/types.h"
#include "gow1/core/crc32.h"

extern "C" {
extern gowc::render::ColorShaderHashes g_007d9470;
}

namespace gowc::render {

// @gow1 0020f750 @gow2-open 001651d0
static void common_init_and_destruction(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) common_param_hashes_construct(&g_007d3200);
}
// @gow1 0020f770 @gow2-open 001651f0
void common_params_static_init() { common_init_and_destruction(1, 0xffff); }

static void color_hashes(ColorShaderHashes& h) {
    h.color_texture = crc::crc32_name("g_ColorTexture");
    h.color = crc::crc32_name("g_Color");
}
// @gow1 002149bc
static void color_a_init_and_destruction(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) color_hashes(g_007d9470);
}
// @gow1 00214a30
void color_shader_a_static_init() { color_a_init_and_destruction(1, 0xffff); }

}  // namespace gowc::render
