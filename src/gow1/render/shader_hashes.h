// SuperMedo God of War Collection PC - decompiled GOW1: the shader parameter-name hashes every shader may
// set (see shader_hashes.cpp, which computes them at start-up).
#pragma once
#include "gowc/types.h"

namespace gowc::render {

// the parameters every shader may have
struct CommonParamHashes {
    be<u32> external_shader_param;      // 0x00
    be<u32> world, joint_world, view;   // 0x04
    be<u32> view_projection;            // 0x10
    be<u32> world_view_projection;      // 0x14
    be<u32> projection;                 // 0x18
    be<u32> eye_position;               // 0x1c
    be<u32> rt_dimensions;              // 0x20
    be<u32> rt_near_far;                // 0x24
    be<u32> rt_depth_range;             // 0x28
    be<u32> light_color[8];             // 0x2c g_LightColor%d
    be<u32> light_position[8];          // 0x4c g_LightPosition%d
    be<u32> light_attenuation[8];       // 0x6c g_LightAttenuation%d
    be<u32> frame_buffer_texture;       // 0x8c
    be<u32> additive_color;             // 0x90
    be<u32> modulate_color;             // 0x94
};
GOWC_SIZE(CommonParamHashes, 0x98);
void common_param_hashes_construct(CommonParamHashes* p);   // 0x20e774 (shader_hashes.cpp)

// the default shader's parameter names (g_007d7298 params_c at +0x2160)
struct ShaderParamHashes {
    be<u32> transforms[16];     // 0x00 g_Transforms[0..15]
    be<u32> texture;            // 0x40 g_Texture
    be<u32> uv_transform[2];    // 0x44 g_UVTransform[0..1]
    be<u32> material_color;     // 0x4c g_MaterialColor
    be<u32> emissive;           // 0x50 g_Emissive
    be<u32> specular;           // 0x54 g_Specular
    be<u32> light_dir[2];       // 0x58 g_LightDir[0..1]
    be<u32> light_color[2];     // 0x60 g_LightColor[0..1]
    be<u32> ambient;            // 0x68 g_Ambient
    be<u32> frozen_amount;      // 0x6c g_FrozenEffectAmount
};
GOWC_SIZE(ShaderParamHashes, 0x70);

// a colour-only shader: g_ColorTexture / g_Color
struct ColorShaderHashes {   // (Default.fx g_007d9470, Movie.fx g_007d94a0)
    u8 _00[0x20];
    be<u32> color_texture;   // 0x20
    be<u32> color;           // 0x24
};

}  // namespace gowc::render

extern "C" gowc::render::CommonParamHashes g_007d3200;
