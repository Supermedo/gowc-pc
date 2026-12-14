// SuperMedo God of War Collection PC - RSX texture layout decoding (PS3 memory -> D3D12 subresources).
#pragma once
#include <cstdint>
#include <vector>
#ifdef _WIN32
#include <dxgiformat.h>
#else
enum DXGI_FORMAT : uint32_t {
    DXGI_FORMAT_UNKNOWN = 0,
    DXGI_FORMAT_R32G32B32A32_FLOAT = 2,
    DXGI_FORMAT_R16G16B16A16_FLOAT = 10,
    DXGI_FORMAT_R16G16B16A16_UNORM = 11,
    DXGI_FORMAT_R32_FLOAT = 41,
    DXGI_FORMAT_R16G16_FLOAT = 34,
    DXGI_FORMAT_R16G16_UNORM = 35,
    DXGI_FORMAT_R8G8B8A8_UNORM = 28,
    DXGI_FORMAT_R8G8_UNORM = 49,
    DXGI_FORMAT_R8G8_SNORM = 51,
    DXGI_FORMAT_R16_FLOAT = 54,
    DXGI_FORMAT_R16_UNORM = 56,
    DXGI_FORMAT_R8_UNORM = 61,
    DXGI_FORMAT_BC1_UNORM = 71,
    DXGI_FORMAT_BC2_UNORM = 74,
    DXGI_FORMAT_BC3_UNORM = 77,
    DXGI_FORMAT_B5G6R5_UNORM = 85,
    DXGI_FORMAT_B5G5R5A1_UNORM = 86,
    DXGI_FORMAT_B8G8R8A8_UNORM = 87,
    DXGI_FORMAT_B4G4R4A4_UNORM = 115,
};
#endif

namespace gowc::rsx {

struct TexDesc {
    uint32_t addr = 0;       // PS3 address of level 0 (a host address: see docs/ARCHITECTURE.md)
    uint32_t format = 0;     // format code without LN/UN flags (0x81..0xAE)
    bool linear = false;     // LN: not swizzled
    bool unnorm = false;     // UN: unnormalized coordinates
    bool cube = false;
    uint32_t dim = 2;        // 1, 2, 3
    uint32_t w = 1, h = 1, d = 1, pitch = 0, mips = 1;
};

struct DecodedTex {
    DXGI_FORMAT fmt = DXGI_FORMAT_UNKNOWN;
    uint32_t map = 0x1688;                   // SRV Shader4ComponentMapping (default: identity)
    uint32_t w = 1, h = 1, d = 1, mips = 1, layers = 1;
    std::vector<std::vector<uint8_t>> sub;   // per subresource (layer-major, then mip), tightly packed rows
    std::vector<uint32_t> row_pitch;         // bytes per row (per block row for BC formats)
    std::vector<uint32_t> rows;              // rows (block rows) per depth slice
};

bool is_depth_format(uint32_t f);
uint32_t texture_memory_size(const TexDesc& t);   // bytes the texture occupies in PS3 memory
bool decode_texture(const TexDesc& t, DecodedTex& out);

}  // namespace gowc::rsx
