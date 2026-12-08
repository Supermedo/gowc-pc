// SuperMedo God of War Collection PC - decompiled GOW2: the GOWShader pass begin (GOW1
// src/gow1/render/shader_gow1.cpp gow_shader_begin_pass 0x213e90). GOW2 keeps the path at the tables' +0 and its "made"
// byte at +0x20; the port keeps GOW1's layout (path at +8, the byte at +0), as model_shader2.cpp does. Checked against
// the asm.
#include "gow1/render/shader.h"

#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/shader_path.h"

extern "C" {
extern gowc::u8 g_006b6490[];   // GOWShader.fx's tables (GOW1 0x7d7298; model_shader2.cpp)
}

namespace gowc::render {

// @gow2 00180458  streams 9 for attributes 0 and 7, then the GOWShader.fx technique of hash +0x1048
void gow_shader_begin_pass2(Shader* self, s32, const DrawEntry* items) {
    if (!u32(items->_08)) return;
    shader_set_vertex_map(self, 0x90000000ull, 0x81);
    auto* path = reinterpret_cast<ShaderPath*>(g_006b6490 + 8);
    if (!g_006b6490[0]) {
        shader_path_construct(path, "$/EngineSupport/Shaders/GOWShader.fx");
        g_006b6490[0] = 1;   // (its destructor 0x17ea9c is registered with atexit: not needed by the port)
    }
    output_state_use_hash(g_gfx->_0bc.get(), path, *reinterpret_cast<const be<u32>*>(g_006b6490 + 0x1048),
                          "[Unknown combination string, disable USE_PRECALCULATED_SHADER_CRCS in CGOWShader.cpp]");
}

}  // namespace gowc::render
