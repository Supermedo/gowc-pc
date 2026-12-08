// SuperMedo God of War Collection PC - decompiled GOW1 (P27): CRC-32 hashes of shader parameter names and
// of the GOWShader option strings, computed at start-up by the shader units' static initializers.
//
// 0x7d7298 holds the default shader's tables: one hash per combination of its 11 options
// ("SKIN=%d;TEXTURE=%d;...;FROZEN_EFFECT=%d"), one per combination of the 3 UV options, and the
// parameter-name hashes of three shader variants.
#include "gow1/render/shader_hashes.h"

#include "gowc/types.h"
#include "gow1/core/crc32.h"

#include "gow1/core/int_format.h"

namespace gowc::render {

struct DefaultShaderTables {
    u8 _0000[0x28];
    // [SKIN][TEXTURE][ENVMAP][APPLY_MATERIAL][LIT][VERTEX_COLOR][SPECULAR][SHADOW][WRITE_ALPHA]
    //     [INVERSE_ALPHA][FROZEN_EFFECT]
    be<u32> options[512][2][2];      // 0x0028
    be<u32> uv_options[2][2][2];      // 0x2028 [CORRECTUV][CLAMPU][CLAMPV]
    u8 _2048[4];
    be<u32> simple_transform0;        // 0x204c g_Transforms[0]
    be<u32> simple_texture;           // 0x2050 g_Texture
    be<u32> simple_material_color;    // 0x2054 g_MaterialColor
    u8 _2058[0x28];
    ShaderParamHashes params_a;       // 0x2080
    ShaderParamHashes params_b;       // 0x20f0
    ShaderParamHashes params_c;       // 0x2160
};
static_assert(offsetof(DefaultShaderTables, params_c) == 0x2160);



}  // namespace gowc::render

extern "C" {
extern gowc::render::DefaultShaderTables g_007d7298;
extern gowc::u8 g_00753180[];
}

namespace gowc::render {

// @gow1 0020e774  @gow1 0020eb90  @gow1 0020ff68 @gow2 001641f4 @gow2 001659e8
// (crc32_name inlined for every name; 0x20eb90 is the rest of 0x20e774 after a false local split
// mid-unroll; 0x20ff68 is the same hashes with the CRC bit loop expanded at each string instead of
// calling 0x20e5f0)
void common_param_hashes_construct(CommonParamHashes* p) {
    p->external_shader_param = crc::crc32_name("g_ExternalShaderParam");
    p->world = crc::crc32_name("g_World");
    p->joint_world = crc::crc32_name("g_JointWorld");
    p->view = crc::crc32_name("g_View");
    p->view_projection = crc::crc32_name("g_ViewProjection");
    p->world_view_projection = crc::crc32_name("g_WorldViewProjection");
    p->projection = crc::crc32_name("g_Projection");
    p->eye_position = crc::crc32_name("g_EyePosition");
    p->rt_dimensions = crc::crc32_name("g_RenderTargetDimensions");
    p->rt_near_far = crc::crc32_name("g_RenderTargetNearFar");
    p->rt_depth_range = crc::crc32_name("g_RenderTargetDepthRange");
    p->frame_buffer_texture = crc::crc32_name("g_FrameBufferTexture");
    p->additive_color = crc::crc32_name("g_AdditiveColor");
    p->modulate_color = crc::crc32_name("g_ModulateColor");
    for (int i = 0; i < 8; ++i) {
        p->light_color[i] = crc::crc32_name(core::string_format("g_LightColor%d", i));
        p->light_position[i] = crc::crc32_name(core::string_format("g_LightPosition%d", i));
        p->light_attenuation[i] = crc::crc32_name(core::string_format("g_LightAttenuation%d", i));
    }
}


// @gow1 002128c0 @gow2 0017ee88  the option tables (always the global ones)
static void hash_shader_options() {
    DefaultShaderTables& t = g_007d7298;
    for (int a = 0; a < 2; ++a)
    for (int b = 0; b < 2; ++b)
    for (int c = 0; c < 2; ++c)
    for (int d = 0; d < 2; ++d)
    for (int e = 0; e < 2; ++e)
    for (int f = 0; f < 2; ++f)
    for (int g = 0; g < 2; ++g)
    for (int h = 0; h < 2; ++h)
    for (int j = 0; j < 2; ++j) {
        int index = ((((((((a * 2 + b) * 2 + c) * 2 + d) * 2 + e) * 2 + f) * 2 + g) * 2 + h) * 2 + j);
        for (int k = 0; k < 2; ++k) {
            for (int frozen = 0; frozen < 2; ++frozen) {
                const char* s = core::int_format(
                    "SKIN=%d;TEXTURE=%d;ENVMAP=%d;APPLY_MATERIAL=%d;LIT=%d;VERTEX_COLOR=%d;SPECULAR=%d;"
                    "SHADOW=%d;WRITE_ALPHA=%d;INVERSE_ALPHA=%d;FROZEN_EFFECT=%d",   // 0x486380
                    a, b, c, d, e, f, g, h, j, k, frozen);
                t.options[index][k][frozen] = crc::crc32_name_table(s);
            }
        }
    }
    for (int x = 0; x < 2; ++x)
        for (int y = 0; y < 2; ++y)
            for (int z = 0; z < 2; ++z)
                t.uv_options[x][y][z] = crc::crc32_name_table(
                    core::int_format("CORRECTUV=%d;CLAMPU=%d;CLAMPV=%d", x, y, z));   // 0x486358
}

// @gow1 00212c90 @gow2 0017f258  @gow1 00212e78 @gow2 0017f440  (C1/C2 copies)
void shader_param_hashes_construct(ShaderParamHashes* p) {
    static const char* const kTransforms[16] = {
        "g_Transforms[0]", "g_Transforms[1]", "g_Transforms[2]", "g_Transforms[3]",
        "g_Transforms[4]", "g_Transforms[5]", "g_Transforms[6]", "g_Transforms[7]",
        "g_Transforms[8]", "g_Transforms[9]", "g_Transforms[10]", "g_Transforms[11]",
        "g_Transforms[12]", "g_Transforms[13]", "g_Transforms[14]", "g_Transforms[15]",
    };
    for (int i = 0; i < 16; ++i) p->transforms[i] = crc::crc32_name(kTransforms[i]);
    p->texture = crc::crc32_name("g_Texture");
    p->uv_transform[0] = crc::crc32_name("g_UVTransform[0]");
    p->uv_transform[1] = crc::crc32_name("g_UVTransform[1]");
    p->material_color = crc::crc32_name("g_MaterialColor");
    p->emissive = crc::crc32_name("g_Emissive");
    p->specular = crc::crc32_name("g_Specular");
    p->light_dir[0] = crc::crc32_name("g_LightDir[0]");
    p->light_dir[1] = crc::crc32_name("g_LightDir[1]");
    p->light_color[0] = crc::crc32_name("g_LightColor[0]");
    p->light_color[1] = crc::crc32_name("g_LightColor[1]");
    p->ambient = crc::crc32_name("g_Ambient");
    p->frozen_amount = crc::crc32_name("g_FrozenEffectAmount");
    hash_shader_options();
}

// @gow1 00213de4 @gow2 001803ac
static void default_init_and_destruction(int initialize, int priority) {
    if (initialize != 1 || priority != 0xffff) return;
    DefaultShaderTables& t = g_007d7298;
    shader_param_hashes_construct(&t.params_c);
    shader_param_hashes_construct(&t.params_a);
    shader_param_hashes_construct(&t.params_b);
    t.simple_transform0 = crc::crc32_name("g_Transforms[0]");
    t.simple_texture = crc::crc32_name("g_Texture");
    t.simple_material_color = crc::crc32_name("g_MaterialColor");
}
// @gow1 00213e80 @gow2 00180448
void default_shader_static_init() { default_init_and_destruction(1, 0xffff); }

// @gow1 002001a4 @gow2 00182a44  (P26: the render-handle unit's own copy of the parameter hashes, 0x753184)
static void handles_init_and_destruction(int initialize, int priority) {
    if (initialize == 1 && priority == 0xffff)
        shader_param_hashes_construct(reinterpret_cast<ShaderParamHashes*>(g_00753180 + 4));
}
// @gow1 002001f8 @gow2 00182a98
void render_handles_static_init() { handles_init_and_destruction(1, 0xffff); }

}  // namespace gowc::render
