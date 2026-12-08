// SuperMedo God of War Collection PC - decompiled GOW2: the shader-hash static initializers whose code differs
// from GOW1's (src/gow1/render/shader_hashes_gow1.cpp): the common parameter hashes (GOW2 calls the copy of the
// constructor with the CRC loop expanded, 0x1641f4 = GOW1 0x20ff68) and the Default.fx colour hashes (0x612440).
#include "gowc/types.h"
#include "gow1/core/crc32.h"
#include "gow1/render/shader_hashes.h"

extern "C" {
extern gowc::render::CommonParamHashes g_0060e3a8;   // the common parameter hashes (GOW1 0x7d3200)
extern gowc::render::ColorShaderHashes g_00612440;   // Default.fx's colour shader (GOW1 0x7d9470)
// the default shader's tables (GOW1 g_007d7298[0x21d0], shader.cpp table_word): sized so gen_stubs makes one block of it;
// the flag byte g_006b84d8 (GOW1 0x7d92e0) is +0x2048 inside it, and the hashes at +0x204c..+0x2054 / +0x2160 follow
extern gowc::u8 g_006b6490[0x21d0];
}

namespace gowc::render {

// @gow2 001651d0
static void common_hashes_init_and_destruction(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff) common_param_hashes_construct(&g_0060e3a8);
}
// @gow2 001651f0
void common_hashes_static_init() { common_hashes_init_and_destruction(1, 0xffff); }

// @gow2 00167edc
static void color_hashes_init_and_destruction(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    g_00612440.color_texture = crc::crc32_name("g_ColorTexture");
    g_00612440.color = crc::crc32_name("g_Color");
}
// @gow2 00167f50
void color_hashes_static_init() { color_hashes_init_and_destruction(1, 0xffff); }

}  // namespace gowc::render
