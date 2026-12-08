// SuperMedo God of War Collection PC - decompiled GOW1: compiled shaders (CCompiledShader, the game's name
// from its log text). An effect technique is compiled once into a CompiledTechnique: one CompiledPass per
// body of its first pass. A compiled pass is a relocatable data block (PassHeader) holding pre-built RSX
// command words (the pass's render states and their reset), the vertex/fragment program microcode and
// configuration, the parameter tables the renderer patches at draw time, and the pass flags.
#pragma once
#include "gowc/types.h"
#include "gow1/game/std_string.h"
#include "gow1/render/effect_file.h"
#include "gow1/render/rsx_program.h"
#include "sdk/ps3std/vector.h"

namespace gowc::render {

struct Texture;

// ---- the pass data block (offsets are relative to the block; sizes in bytes)
struct PassHeader {
    be<u32> set_state, set_state_size;               // 0x00 RSX commands: the pass's render states
    be<u32> reset_state, reset_state_size;           // 0x08 RSX commands: back to the defaults
    be<u32> vertex_params, vertex_params_size;       // 0x10 VertexParam[]
    be<u32> fragment_params, fragment_params_size;   // 0x18 {u32 hash, u16 index, u16 count, u16 offsets[count]}[]
    be<u32> sampler_params, sampler_params_size;     // 0x20 SamplerParam[] (12-byte records)
    be<u32> constants, constants_size;               // 0x28 {u32 hash, u32 size, data}[]
    be<u32> vertex_config;                           // 0x30 VertexConfig
    be<u32> vertex_ucode;                            // 0x34
    be<u32> fragment_config;                         // 0x38 FragmentConfig
    be<u32> fragment_ucode, fragment_ucode_size;     // 0x3c
    be<u32> pass_data;                               // 0x44 PassFlags
    be<u32> command_size;                            // 0x48 the RSX command bytes applying the pass needs
};
static_assert(sizeof(PassHeader) == 0x4c);

// a pass's flags (PassHeader::pass_data), in the order of PassData
struct PassFlags {
    u8 red, green, blue, alpha;   // 0x00 ColorMask
    u8 depth_test;                // 0x04 ZEnable
    u8 alpha_to_coverage;         // 0x05
    u8 wait_for_target;           // 0x06 WaitForRenderTargetResult
    u8 force_disable_aa;          // 0x07 ForceDisableAA
};
static_assert(sizeof(PassFlags) == 8);

// a sampler parameter: the texture's name hash, its unit and its sampler states
struct SamplerParam {
    be<u32> hash;    // 0x00
    be<u16> unit;    // 0x04
    u8 min_filter;   // 0x06 1 nearest, 2 linear (else the GL value)
    u8 mag_filter;   // 0x07
    u8 convolution;  // 0x08
    u8 wrap_u;       // 0x09 1 repeat, 2 mirror, 3 clamp to edge, 4 clamp to border, 5 clamp
    u8 wrap_v;       // 0x0a
    u8 wrap_w;       // 0x0b
};
static_assert(sizeof(SamplerParam) == 0xc);

// a fragment parameter: the name hash (of the array, with the element's offset in 'index' for an element)
// and where the constant sits in the microcode
struct FragmentParam {
    be<u32> hash;                          // 0x00
    be<u16> index;                         // 0x04
    u8 _06[2];
    ps3std::vector<be<u16>> offsets;       // 0x08
    FragmentParam() = default;
    FragmentParam(const FragmentParam& o);
    FragmentParam& operator=(const FragmentParam& o);   // deep, like the copy (std::sort assigns)
    ~FragmentParam();
};
static_assert(sizeof(FragmentParam) == 0x18);

// the shader-constant writer: {u32 hash, u32 bytes, data} records into a buffer
struct ConstWriter {
    bep<u8> start;   // 0x00
    bep<u8> cur;     // 0x04
};
void const_writer_init(ConstWriter* w, u8* buffer);                         // 0x20e240
void const_writer_put16(ConstWriter* w, u32 hash, const void* data);        // 0x20e24c 4 floats
void const_writer_put48(ConstWriter* w, u32 hash, const void* data);        // 0x20e55c 3x4
void const_writer_put64(ConstWriter* w, u32 hash, const void* data);        // 0x20e4ec 4x4
void const_writer_put_texture(ConstWriter* w, u32 hash, const Texture* t, u32 clamp_s, u32 clamp_t,
                              u32 gamma);                                    // 0x20e28c

// ---- the compiled objects
struct CompiledPass;
struct CompiledPassVt {
    void (*dtor)(CompiledPass* self);
    void (*destroy)(CompiledPass* self);
};
struct CompiledPass {
    bep<const CompiledPassVt> vt;   // 0x00 0x4d82e0 (base 0x4d7f20)
    be<u32> _04;                    // 0x04 0 (what pass_begin returns)
    be<s32> target_kind;            // 0x08 -1 keep the targets; 0 the view's; 1 the view's, colour
                                    //      targets per keep_color; 2 none; 3 'target' alone
    u8 keep_color[4];               // 0x0c kind 1
    bep<Texture> target;            // 0x10 kind 3 (looked up by name on first use when null)
    game::StdString name;           // 0x14 (the Script parameter's)
    bep<u8> data;                   // 0x30 the PassHeader block (16-aligned, C heap)
    be<u32> size;                   // 0x34
};
static_assert(sizeof(CompiledPass) == 0x38);

struct CompiledTechnique {
    ps3std::vector<bep<CompiledPass>> passes;   // 0x00
    be<s32> current;                            // 0x10 the pass being drawn, -1 between draws
};
static_assert(sizeof(CompiledTechnique) == 0x14);

void compiled_pass_construct(CompiledPass* p);                                         // 0x202884 + derived
void parse_pass_script(CompiledPass* p, game::StdString* script);                       // 0x202aa0
void convert_pass(EffectTechnique* t, EffectPassBody* body, CompiledPass* out);       // 0x229de8
void compiled_technique_construct(CompiledTechnique* c, EffectTechnique* t);          // 0x22bfdc
s32 pass_command_size(const u8* data, u32 size);                                       // 0x226b40

// effect lookups
EffectTechnique* effect_find_technique(EffectFile* f, u32 id);                         // 0x206fec
EffectStateBlock* technique_find_state_block(EffectTechnique* t, const char* name);    // 0x206704
EffectParamBlock* technique_find_param_block(EffectTechnique* t, const char* name);    // 0x2065ec
EffectParamBlock* technique_find_texture(EffectTechnique* t, const char* sampler);     // 0x227320

// the compiled-shader cache (gfx+0xbc): the technique 'hash' of the effect at 'path', compiled on first use
struct ShaderPath;
CompiledTechnique* shader_cache_get(void* cache, ShaderPath* path, u32 hash, const char* error);   // 0x20ce38

}  // namespace gowc::render
