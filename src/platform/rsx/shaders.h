// SuperMedo RSX: vertex / fragment program translation to HLSL (shader model 5.1).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace gowc::rsx {

// Varyings shared by every VS/PS pair (fixed layout, so any vertex program pairs with any fragment program).
// clip distances: 6 user planes in two float3.
extern const char* const HLSL_V2P;

struct VpProgram {
    std::string hlsl;
    uint64_t hash = 0;
    uint32_t inputs_read = 0;     // attribute mask
    bool uses_vtex = false;
};
// ucode: the 512-instruction transform program memory (4 words each); start: entry instruction
VpProgram translate_vp(const uint32_t* ucode, uint32_t start);
uint64_t hash_vp(const uint32_t* ucode, uint32_t start);

struct FpKey {
    uint8_t tex_dim[16];          // 0 unused, 1 = 1D, 2 = 2D, 3 = 3D, 4 = cube
    uint16_t shadow_mask;         // textures sampled with depth compare
    uint16_t conv_mask;           // (issue #75) textures sampled with the RSX convolution filter (fp.cpp tex); 0 keeps
                                  // the hash of every other program as it was (the key's bytes are hashed)
    uint32_t ctrl;                // SHADER_CONTROL
};
struct FpProgram {
    std::string hlsl;
    uint64_t hash = 0;            // ucode hash (constants excluded) + key
    std::vector<uint32_t> const_offsets;   // byte offsets of inline constants inside the program
    uint32_t size = 0;            // bytes
    uint32_t tex_used = 0;
};
// ucode at host pointer p (PS3 memory, big-endian halfword-swapped words)
FpProgram translate_fp(const uint8_t* p, const FpKey& key);
extern bool g_fp_debug_enable;   // diagnostics: GOWC_FP_DEBUG applies to this translation (GOWC_FP_DEBUG_ONLY=<fp hash,...> limits it)
uint64_t hash_fp(const uint8_t* p, const FpKey& key, uint32_t* size_out, std::vector<uint32_t>* consts);

}  // namespace gowc::rsx
