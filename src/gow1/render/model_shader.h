// SuperMedo God of War Collection PC - decompiled GOW1: the shader a mesh file's materials are made of, and
// the graphics device's cache of shaders by effect.
//
// A mesh's materials (model_file.cpp) are ModelShader objects (vtable 0x4d80e8, 0x78 bytes): a Shader
// (shader.h) built on an effect, with one more virtual slot. Each new one has its parameter buffers baked
// once and is registered with the device, which keeps a weak reference to it under its effect's 128-bit key
// (a multimap at gfx+0xc0). ModelShader is a descriptive name (the binary has no RTTI).
#pragma once
#include "gowc/types.h"
#include "gow1/render/shader.h"
#include "sdk/ps3std/tree.h"

namespace gowc::render {

struct Gfx;

struct ModelShaderVt : ShaderVt {
    u32 (*can_merge)(Shader* self, const DrawEntry* a, const DrawEntry* b);   // 0x30 two items drawn as one
};

struct ModelShader : Shader {};   // the constructor adds no fields
GOWC_SIZE(ModelShader, 0x78);

extern const ModelShaderVt g_model_shader_vt;   // 0x4d80e8

void construct(ModelShader* self, const SharedPtr<ShaderEffect>& effect);   // 0x212704 / 0x21273c

// the base class's slot 0x08 (no parameter records) and slot 0x10: both do nothing
void shader_write_no_parameters(Shader* self, u32 kind, u32 writer);   // 0x20e6e4
void shader_slot_10_nothing(Shader* self);                             // 0x20e6e8

// the parameter records of kind 0 and 1 (slot 0x08) written once into params[0] / params[1] (C heap)
void shader_bake_parameters(Shader* self);   // 0x210f48

// ---- the device's shader cache: multimap<pair<u64, u64>, weak_ptr<Shader>> (0x30-byte nodes)
struct ShaderKey {
    be<u64> high;   // 0x00 the effect's key_high
    be<u64> low;    // 0x08 the effect's key_low
};
inline bool operator<(const ShaderKey& a, const ShaderKey& b) {
    const u64 ah = a.high, bh = b.high;
    return ah < bh || (ah == bh && u64(a.low) < u64(b.low));
}
using ShaderCache = ps3std::Map<ShaderKey, WeakPtr<Shader>>;
static_assert(sizeof(ShaderCache::Node) == 0x30);

ShaderCache* gfx_shader_cache(Gfx* g);   // gfx+0xc0
ShaderCache::Node* shader_cache_erase_at(ShaderCache* c, ShaderCache::Node* where);   // 0x3ad3d0 (gfx.cpp)
// a shader built on an effect goes in the cache (one without an effect is ignored)
void gfx_add_shader(Gfx* g, const SharedPtr<Shader>* shader);   // 0x1f1a68

}  // namespace gowc::render
