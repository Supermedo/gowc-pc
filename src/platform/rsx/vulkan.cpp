// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart):
// Optional Shader-Hybrid Native Vulkan 1.3 RSX Renderer (adapted from the Linux native port).
//
// Keeps the existing RSX->HLSL vertex/fragment translators (vp.cpp, fp.cpp) and compiles
// their HLSL directly to Vulkan 1.2 SPIR-V via shaderc_shared.dll / libshaderc_shared.dll,
// then renders natively on Vulkan 1.3 (dynamic rendering) via vulkan-1.dll into the Win32
// game window (VK_KHR_win32_surface). Also supports offscreen GPU rendering (GOWC_VK_OFFSCREEN=1)
// and BMP screenshot readback (GOWC_SHOT / GOWC_SHOT_EVERY).
#define NOMINMAX
#include <windows.h>
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "gowc/arena.h"
#include "platform/pc_overlay.h"
#include "platform/rsx/gcm_state.h"
#include "platform/rsx/rsx.h"
#include "platform/rsx/shaders.h"
#include "platform/rsx/tex.h"
#include "platform/rsx/vk_loader.h"
#include "platform/rsx/vk_shaderc.h"
#include "platform/settings.h"
#include "platform/time.h"
#include "platform/window.h"

namespace fs = std::filesystem;

namespace gowc::rsx {
namespace {

using namespace gowc::rsx::vk;

constexpr int FRAMES = 3;
constexpr uint64_t ARENA = 96ull << 20;       // per-frame upload ring bytes
constexpr uint64_t GEO_SIZE = 128ull << 20;   // persistent index cache bytes
constexpr uint32_t NTEX = 20;                 // t0..15 fragment, t16..19 vertex

inline uint32_t reg(uint32_t m) { return regs[m >> 2]; }
inline float regf(uint32_t m) { float f; uint32_t v = regs[m >> 2]; std::memcpy(&f, &v, 4); return f; }
inline uint64_t now_ms() { return GetTickCount64(); }

static fs::path exe_dir_path() {
    wchar_t exe[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (!n || n >= MAX_PATH) return fs::current_path();
    return fs::path(std::wstring(exe, n)).parent_path();
}

enum : uint32_t {
    M_SURFACE_CLIP_H = 0x0200, M_SURFACE_CLIP_V = 0x0204, M_SURFACE_FORMAT = 0x0208, M_PITCH_A = 0x020C, M_COLOR_AOFFSET = 0x0210,
    M_ZETA_OFFSET = 0x0214, M_COLOR_BOFFSET = 0x0218, M_PITCH_B = 0x021C, M_COLOR_TARGET = 0x0220, M_PITCH_Z = 0x022C,
    M_PITCH_C = 0x0280, M_PITCH_D = 0x0284, M_COLOR_COFFSET = 0x0288, M_COLOR_DOFFSET = 0x028C,
    M_DMA_COLOR_A = 0x0194, M_DMA_COLOR_B = 0x018C, M_DMA_ZETA = 0x0198, M_DMA_COLOR_C = 0x01B4, M_DMA_COLOR_D = 0x01B8,
    M_ALPHA_TEST_ENABLE = 0x0304, M_ALPHA_FUNC = 0x0308, M_ALPHA_REF = 0x030C, M_BLEND_ENABLE = 0x0310, M_BLEND_SF = 0x0314,
    M_BLEND_DF = 0x0318, M_BLEND_COLOR = 0x031C, M_BLEND_EQ = 0x0320, M_COLOR_MASK = 0x0324,
    M_STENCIL_ENABLE = 0x0328, M_STENCIL_MASK = 0x032C, M_STENCIL_FUNC = 0x0330, M_STENCIL_REF = 0x0334, M_STENCIL_FMASK = 0x0338,
    M_STENCIL_FAIL = 0x033C, M_STENCIL_ZFAIL = 0x0340, M_STENCIL_ZPASS = 0x0344, M_TWO_SIDED_STENCIL = 0x0348,
    M_BSTENCIL_MASK = 0x034C, M_BSTENCIL_FUNC = 0x0350, M_BSTENCIL_REF = 0x0354, M_BSTENCIL_FMASK = 0x0358,
    M_BSTENCIL_FAIL = 0x035C, M_BSTENCIL_ZFAIL = 0x0360, M_BSTENCIL_ZPASS = 0x0364,
    M_BLEND_ENABLE_MRT = 0x036C, M_COLOR_MASK_MRT = 0x0370, M_LOGIC_OP_ENABLE = 0x0374, M_BLEND_COLOR2 = 0x037C,
    M_CLIP_MIN = 0x0394, M_CLIP_MAX = 0x0398, M_SCISSOR_H = 0x08C0, M_SCISSOR_V = 0x08C4,
    M_FOG_MODE = 0x08CC, M_FOG_PARAMS = 0x08D0, M_SHADER_PROGRAM = 0x08E4,
    M_VTEX_OFFSET = 0x0900, M_VIEWPORT_H = 0x0A00, M_VIEWPORT_V = 0x0A04, M_VIEWPORT_OFFSET = 0x0A20, M_VIEWPORT_SCALE = 0x0A30,
    M_POLY_OFFSET_FILL = 0x0A68, M_DEPTH_FUNC = 0x0A6C, M_DEPTH_MASK = 0x0A70, M_DEPTH_TEST = 0x0A74,
    M_POLY_OFFSET_SCALE = 0x0A78, M_POLY_OFFSET_BIAS = 0x0A7C, M_TRANSFORM_PROGRAM = 0x0B80,
    M_TWO_SIDE_LIGHT = 0x142C, M_USER_CLIP = 0x1478,
    M_VERTEX_DATA3F = 0x1500, M_VERTEX_ARRAY_OFFSET = 0x1680, M_VERTEX_BASE_OFFSET = 0x1738, M_VERTEX_BASE_INDEX = 0x173C,
    M_VERTEX_ARRAY_FORMAT = 0x1740, M_CLEAR_REPORT = 0x17C8, M_ZPASS_ENABLE = 0x1D84, M_BEGIN_END = 0x1808, M_ARRAY_ELEMENT16 = 0x180C,
    M_ARRAY_ELEMENT32 = 0x1810, M_DRAW_ARRAYS = 0x1814, M_INLINE_ARRAY = 0x1818, M_INDEX_ADDRESS = 0x181C, M_INDEX_DMA = 0x1820,
    M_DRAW_INDEX_ARRAY = 0x1824, M_CULL_FACE = 0x1830, M_FRONT_FACE = 0x1834, M_CULL_ENABLE = 0x183C,
    M_TEXTURE_CONTROL3 = 0x1840, M_VERTEX_DATA2F = 0x1880, M_VERTEX_DATA4UB = 0x1940, M_TEXTURE = 0x1A00,
    M_VERTEX_DATA4F = 0x1C00, M_SHADER_CONTROL = 0x1D60, M_SHADER_PACKER = 0x1FEC, M_SHADER_WINDOW = 0x1D88, M_ZSTENCIL_CLEAR = 0x1D8C,
    M_COLOR_CLEAR = 0x1D90, M_CLEAR_SURFACE = 0x1D94, M_CLEAR_RECT_H = 0x1D98, M_CLEAR_RECT_V = 0x1D9C,
    M_RESTART_INDEX_ENABLE = 0x1DAC, M_RESTART_INDEX = 0x1DB0, M_VERTEX_DATA1F = 0x1E40, M_TRANSFORM_PROGRAM_LOAD = 0x1E9C,
    M_TRANSFORM_PROGRAM_START = 0x1EA0, M_TRANSFORM_CONSTANT_LOAD = 0x1EFC, M_TRANSFORM_CONSTANT = 0x1F00,
    M_FREQUENCY_DIVIDER = 0x1FC0, M_VERTEX_ATTRIB_INPUT_MASK = 0x1FF0, M_TRANSFORM_BRANCH_BITS = 0x1FF8,
};

struct DrawRange { uint32_t first, count; };

struct GpuImage {
    VkImage img = 0;
    VkDeviceMemory mem = 0;
    VkImageView view = 0;
    VkFormat fmt = VK_FORMAT_UNDEFINED;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    uint32_t w = 0, h = 0, d = 1, mips = 1, layers = 1;
};

struct GpuBuffer {
    VkBuffer buf = 0;
    VkDeviceMemory mem = 0;
    uint8_t* ptr = nullptr;
    uint64_t size = 0;
};

struct Surface {
    GpuImage res;
    VkImageView depth_srv = 0;    // depth-only view for shader sampling
    VkImageView stencil_srv = 0;  // stencil-only view for depth_as_color
    uint32_t addr = 0, pitch = 0, w = 0, h = 0;
    uint32_t rsx_fmt = 0;
    bool depth = false;
    bool has_stencil = false;
    uint64_t last_write = 0;
    uint64_t rb_serial = 0;
    uint32_t gw = 0, gh = 0;
    float scale = 1.0f;
    uint32_t made_at = 1;
    // Z24S8 -> B8G8R8A8 packed depth+stencil color view
    GpuImage as_color;
    uint64_t as_color_serial = ~0ull;
    // Feedback loop copy
    GpuImage fb_copy;
    // A8R8G8B8 bit reinterpretation (0 = Y16_X16_FLOAT, 1 = X32_FLOAT)
    struct Reinterp {
        GpuImage res;
        VkImageView srv = 0;
        uint64_t serial = ~0ull;
    } reint[2];
};

struct Texture {
    GpuImage res;
    TexDesc desc;
    uint32_t mem_size = 0;
    uint64_t content = 0;
    uint64_t checked_frame = ~0ull, checked_copy = 0;
    uint64_t last_use = 0;
};

struct ShaderEntry {
    std::vector<uint8_t> spv;
    VkShaderModule mod = 0;
};

struct GarbageItem {
    uint64_t retire_serial = 0;
    VkImage img = 0;
    VkImageView view = 0;
    VkImageView view2 = 0;
    VkImageView view3 = 0;
    VkBuffer buf = 0;
    VkDeviceMemory mem = 0;
    VkDescriptorPool pool = 0;
};

struct DrawCB {
    uint32_t attr[16][4];
    float attr_default[16][4];
    float vp_scale[4], vp_offset[4], surf[4];
    uint32_t misc[4];
    float misc_f[4];
    float tex_scale[16][4];
    uint32_t tex_info[16][4];
    float pc_scale[4];
};

static uint64_t g_copy_serial = 1;
static const bool g_tex_hash = [] { const char* e = std::getenv("GOWC_TEX_HASH"); return !e || *e != '0'; }();

static inline uint32_t ctz32(uint32_t m) {
#if defined(_MSC_VER)
    unsigned long idx = 0;
    _BitScanForward(&idx, m);
    return uint32_t(idx);
#else
    return uint32_t(__builtin_ctz(m));
#endif
}

static bool detect_avx2() {
#if defined(_MSC_VER)
    int info[4]{};
    __cpuid(info, 1);
    if ((uint32_t(info[2]) & ((1u << 27) | (1u << 28))) != ((1u << 27) | (1u << 28))) return false;
    if ((_xgetbv(0) & 0x6ull) != 0x6ull) return false;
    __cpuidex(info, 7, 0);
    return (uint32_t(info[1]) & (1u << 5)) != 0;
#else
    unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;
    if (!__get_cpuid(1, &eax, &ebx, &ecx, &edx)) return false;
    // OSXSAVE (bit 27) + AVX (bit 28)
    if ((ecx & ((1u << 27) | (1u << 28))) != ((1u << 27) | (1u << 28))) return false;
    uint32_t xcr0_lo = 0, xcr0_hi = 0;
    __asm__ __volatile__("xgetbv" : "=a"(xcr0_lo), "=d"(xcr0_hi) : "c"(0));
    if ((xcr0_lo & 0x6u) != 0x6u) return false;
    if (!__get_cpuid_count(7, 0, &eax, &ebx, &ecx, &edx)) return false;
    return (ebx & (1u << 5)) != 0;
#endif
}

static uint64_t fnv(const void* p, size_t n, uint64_t h = 0xcbf29ce484222325ull) {
    const uint8_t* b = static_cast<const uint8_t*>(p);
    size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        uint64_t w;
        std::memcpy(&w, b + i, 8);
        h = (h ^ w) * 0x9E3779B97F4A7C15ull;
        h ^= h >> 29;
    }
    for (; i < n; i++) { h ^= b[i]; h *= 0x100000001b3ull; }
    return h ^ (h >> 32);
}

// 4-lane AVX2 parallel full-byte content hash (128 bytes/iter, full L3/RAM bandwidth)
#if defined(__GNUC__) || defined(__clang__)
__attribute__((target("avx2")))
#endif
static uint64_t fast_hash_avx2(const uint8_t* b, size_t n, uint64_t seed) {
    size_t i = 0;
    if (n >= 128) {
        const __m256i k0 = _mm256_set_epi32(
            int(0x9E3779B1u), int(0x85EBCA77u), int(0xC2B2AE3Du), int(0x27D4EB2Fu),
            int(0x165667B1u), int(0x9E3779B9u), int(0x7F4A7C15u), int(0x85EBCA6Bu));
        const __m256i k1 = _mm256_set_epi32(
            int(0xD6E8FEB9u), int(0xA5A3564Eu), int(0x94D049BBu), int(0xBF58476Du),
            int(0x2545F491u), int(0x4F6CDD1Du), int(0x369DEA0Fu), int(0x9E3779B1u));
        __m256i a0 = _mm256_set1_epi64x(int64_t(seed));
        __m256i a1 = _mm256_xor_si256(a0, k0);
        __m256i a2 = _mm256_xor_si256(a0, k1);
        __m256i a3 = _mm256_add_epi64(a1, k1);
        for (; i + 128 <= n; i += 128) {
            __m256i v0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(b + i));
            __m256i v1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(b + i + 32));
            __m256i v2 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(b + i + 64));
            __m256i v3 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(b + i + 96));
            a0 = _mm256_add_epi64(_mm256_mul_epu32(_mm256_xor_si256(a0, v0), k0), _mm256_srli_epi64(v0, 32));
            a1 = _mm256_add_epi64(_mm256_mul_epu32(_mm256_xor_si256(a1, v1), k1), _mm256_srli_epi64(v1, 32));
            a2 = _mm256_add_epi64(_mm256_mul_epu32(_mm256_xor_si256(a2, v2), k0), _mm256_srli_epi64(v2, 32));
            a3 = _mm256_add_epi64(_mm256_mul_epu32(_mm256_xor_si256(a3, v3), k1), _mm256_srli_epi64(v3, 32));
        }
        a0 = _mm256_xor_si256(_mm256_add_epi64(a0, a2), _mm256_add_epi64(a1, a3));
        alignas(32) uint64_t out[4];
        _mm256_store_si256(reinterpret_cast<__m256i*>(out), a0);
        uint64_t h = out[0] ^ (out[1] * 0x9E3779B97F4A7C15ull);
        h ^= (out[2] * 0xBF58476D1CE4E5B9ull) ^ (out[3] * 0x94D049BB133111EBull);
        seed = h ^ (h >> 29);
    }
    return fnv(b + i, n - i, seed);
}

// 4-lane SSE2 parallel full-byte content hash (64 bytes/iter fallback)
static uint64_t fast_hash_sse2(const uint8_t* b, size_t n, uint64_t seed) {
    size_t i = 0;
    if (n >= 64) {
        const __m128i k0 = _mm_set_epi32(int(0x9E3779B1u), int(0x85EBCA77u), int(0xC2B2AE3Du), int(0x27D4EB2Fu));
        const __m128i k1 = _mm_set_epi32(int(0x165667B1u), int(0x9E3779B9u), int(0x7F4A7C15u), int(0x85EBCA6Bu));
        __m128i a0 = _mm_set1_epi64x(int64_t(seed));
        __m128i a1 = _mm_xor_si128(a0, k0);
        __m128i a2 = _mm_xor_si128(a0, k1);
        __m128i a3 = _mm_add_epi64(a1, k1);
        for (; i + 64 <= n; i += 64) {
            __m128i v0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b + i));
            __m128i v1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b + i + 16));
            __m128i v2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b + i + 32));
            __m128i v3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b + i + 48));
            a0 = _mm_add_epi64(_mm_mul_epu32(_mm_xor_si128(a0, v0), k0), _mm_srli_epi64(v0, 32));
            a1 = _mm_add_epi64(_mm_mul_epu32(_mm_xor_si128(a1, v1), k1), _mm_srli_epi64(v1, 32));
            a2 = _mm_add_epi64(_mm_mul_epu32(_mm_xor_si128(a2, v2), k0), _mm_srli_epi64(v2, 32));
            a3 = _mm_add_epi64(_mm_mul_epu32(_mm_xor_si128(a3, v3), k1), _mm_srli_epi64(v3, 32));
        }
        a0 = _mm_xor_si128(_mm_add_epi64(a0, a2), _mm_add_epi64(a1, a3));
        alignas(16) uint64_t out[2];
        _mm_store_si128(reinterpret_cast<__m128i*>(out), a0);
        seed = (out[0] ^ (out[1] * 0x9E3779B97F4A7C15ull)) ^ (out[0] >> 29);
    }
    return fnv(b + i, n - i, seed);
}

static uint64_t fast_hash(const void* p, size_t n, uint64_t seed = 0xcbf29ce484222325ull) {
    static const bool has_avx2 = detect_avx2();
    const uint8_t* b = static_cast<const uint8_t*>(p);
    if (n >= 128 && has_avx2) return fast_hash_avx2(b, n, seed);
    return fast_hash_sse2(b, n, seed);
}

static VkFormat dxgi_to_vk(DXGI_FORMAT f) {
    switch (f) {
    case DXGI_FORMAT_B8G8R8A8_UNORM: return VK_FORMAT_B8G8R8A8_UNORM;
    case DXGI_FORMAT_R8G8B8A8_UNORM: return VK_FORMAT_R8G8B8A8_UNORM;
    case DXGI_FORMAT_R16G16B16A16_FLOAT: return VK_FORMAT_R16G16B16A16_SFLOAT;
    case DXGI_FORMAT_R16G16B16A16_UNORM: return VK_FORMAT_R16G16B16A16_UNORM;
    case DXGI_FORMAT_R32G32B32A32_FLOAT: return VK_FORMAT_R32G32B32A32_SFLOAT;
    case DXGI_FORMAT_R32_FLOAT: return VK_FORMAT_R32_SFLOAT;
    case DXGI_FORMAT_R16G16_FLOAT: return VK_FORMAT_R16G16_SFLOAT;
    case DXGI_FORMAT_R16G16_UNORM: return VK_FORMAT_R16G16_UNORM;
    case DXGI_FORMAT_R16_FLOAT: return VK_FORMAT_R16_SFLOAT;
    case DXGI_FORMAT_R16_UNORM: return VK_FORMAT_R16_UNORM;
    case DXGI_FORMAT_R8G8_UNORM: return VK_FORMAT_R8G8_UNORM;
    case DXGI_FORMAT_R8G8_SNORM: return VK_FORMAT_R8G8_SNORM;
    case DXGI_FORMAT_R8_UNORM: return VK_FORMAT_R8_UNORM;
    case DXGI_FORMAT_BC1_UNORM: return VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
    case DXGI_FORMAT_BC2_UNORM: return VK_FORMAT_BC2_UNORM_BLOCK;
    case DXGI_FORMAT_BC3_UNORM: return VK_FORMAT_BC3_UNORM_BLOCK;
    case DXGI_FORMAT_B5G6R5_UNORM: return VK_FORMAT_R5G6B5_UNORM_PACK16;
    case DXGI_FORMAT_B5G5R5A1_UNORM: return VK_FORMAT_A1R5G5B5_UNORM_PACK16;
    default: return VK_FORMAT_R8G8B8A8_UNORM;
    }
}

static VkComponentSwizzle d3d_swz(uint32_t c) {
    switch (c & 7u) {
    case 0: return VK_COMPONENT_SWIZZLE_R;
    case 1: return VK_COMPONENT_SWIZZLE_G;
    case 2: return VK_COMPONENT_SWIZZLE_B;
    case 3: return VK_COMPONENT_SWIZZLE_A;
    case 4: return VK_COMPONENT_SWIZZLE_ZERO;
    case 5: return VK_COMPONENT_SWIZZLE_ONE;
    default: return VK_COMPONENT_SWIZZLE_IDENTITY;
    }
}

static VkComponentMapping d3d_mapping_to_vk(uint32_t m) {
    return {d3d_swz(m & 7u), d3d_swz((m >> 3) & 7u), d3d_swz((m >> 6) & 7u), d3d_swz((m >> 9) & 7u)};
}

static uint32_t vk_format_bpp(VkFormat f) {
    switch (f) {
    case VK_FORMAT_R8_UNORM: return 1;
    case VK_FORMAT_R8G8_UNORM: case VK_FORMAT_R8G8_SNORM:
    case VK_FORMAT_R16_UNORM: case VK_FORMAT_R16_SFLOAT:
    case VK_FORMAT_R5G6B5_UNORM_PACK16: case VK_FORMAT_A1R5G5B5_UNORM_PACK16: return 2;
    case VK_FORMAT_R16G16B16A16_SFLOAT: case VK_FORMAT_R16G16B16A16_UNORM: return 8;
    case VK_FORMAT_R32G32B32A32_SFLOAT: return 16;
    default: return 4;
    }
}

static uint32_t surface_bpp(uint32_t f) {
    return f <= 3 ? 2 : f == 9 ? 1 : f == 10 ? 2 : f == 11 ? 8 : f == 12 ? 16 : 4;
}

class VulkanBackend final : public Backend {
public:
    const char* name() override { return "vulkan"; }
    bool ok = false;

    VulkanBackend() { ok = init(); }
    ~VulkanBackend() override { shutdown(); }

    void reset() override {
        std::memset(vp_ucode, 0, sizeof vp_ucode);
        std::memset(vconst, 0, sizeof vconst);
        std::memset(&cb_tmpl, 0, sizeof cb_tmpl);
        std::memset(cur_tex_dim, 0, sizeof cur_tex_dim);
        cur_non2_mask = 0;
        vp_dirty = true;
        fp_dirty = true;
        vconst_dirty = true;
        targets_dirty = true;
        pso_dirty = true;
        scissor_dirty = true;
        tex_unit_dirty = 0xFFFFu;
        prev_cb_tex_used = 0;
        cur_vsb = nullptr;
        cur_psb = nullptr;
        cur_fpm = nullptr;
        for (auto& uc : unit_cache) uc = UnitCache{};
        for (int i = 0; i < 16; i++) {
            cb_tmpl.attr_default[i][0] = cb_tmpl.attr_default[i][1] = cb_tmpl.attr_default[i][2] = 0.0f;
            cb_tmpl.attr_default[i][3] = 1.0f;
            cb_tmpl.tex_scale[i][0] = cb_tmpl.tex_scale[i][1] = cb_tmpl.tex_scale[i][2] = cb_tmpl.tex_scale[i][3] = 1.0f;
            cb_tmpl.tex_info[i][0] = 0xAAE4;
        }
    }

    void method(uint32_t m, uint32_t arg, uint32_t old) override {
        if (m >= M_TRANSFORM_PROGRAM && m < M_TRANSFORM_PROGRAM + 128) {
            uint32_t& dst = vp_ucode[(vp_load * 4 + vp_word) & 2047];
            if (dst != arg) { dst = arg; vp_dirty = true; }
            if (++vp_word == 4) { vp_word = 0; vp_load++; }
            return;
        }
        if (m >= M_TRANSFORM_CONSTANT && m < M_TRANSFORM_CONSTANT + 128) {
            uint32_t k = (m - M_TRANSFORM_CONSTANT) >> 2;
            uint32_t idx = (const_load + k / 4) % 468;
            uint32_t cur_bits = 0;
            std::memcpy(&cur_bits, &vconst[idx][k & 3], 4);
            if (cur_bits != arg) {
                std::memcpy(&vconst[idx][k & 3], &arg, 4);
                vconst_dirty = true;
            }
            if (k == 31) const_load += 8;
            return;
        }
        if (m >= M_TEXTURE && m < M_TEXTURE + 0x200) {
            if (arg != old) {
                const uint32_t u = (m - M_TEXTURE) >> 5;
                tex_unit_dirty |= (1u << u);
                const uint32_t sub = m & 0x1Fu;
                if (sub == 4 || sub == 0xC) {
                    const uint32_t b = M_TEXTURE + 0x20 * u;
                    uint8_t nd = 0;
                    if (reg(b + 0xC) >> 31) {
                        uint32_t f = reg(b + 4);
                        nd = uint8_t(((f >> 2) & 1) ? 4 : ((f >> 4) & 0xf));
                    }
                    if (cur_tex_dim[u] != nd) {
                        cur_tex_dim[u] = nd;
                        if (nd != 0 && nd != 2) cur_non2_mask |= (1u << u);
                        else cur_non2_mask &= ~(1u << u);
                        fp_dirty = true;
                    }
                }
            }
            return;
        }
        if (m >= M_TEXTURE_CONTROL3 && m < M_TEXTURE_CONTROL3 + 64) {
            if (arg != old) tex_unit_dirty |= (1u << ((m - M_TEXTURE_CONTROL3) >> 2));
            return;
        }
        if (m >= M_VERTEX_DATA4F && m < M_VERTEX_DATA4F + 256) { uint32_t i = (m - M_VERTEX_DATA4F) >> 2; std::memcpy(&cb_tmpl.attr_default[i / 4][i % 4], &arg, 4); return; }
        if (m >= M_VERTEX_DATA3F && m < M_VERTEX_DATA3F + 256) { uint32_t i = (m - M_VERTEX_DATA3F) >> 2; if (i % 4 < 3) std::memcpy(&cb_tmpl.attr_default[i / 4][i % 4], &arg, 4); if (i % 4 == 2) cb_tmpl.attr_default[i / 4][3] = 1; return; }
        if (m >= M_VERTEX_DATA2F && m < M_VERTEX_DATA2F + 128) { uint32_t i = (m - M_VERTEX_DATA2F) >> 2; std::memcpy(&cb_tmpl.attr_default[i / 2][i % 2], &arg, 4); if (i % 2) { cb_tmpl.attr_default[i / 2][2] = 0; cb_tmpl.attr_default[i / 2][3] = 1; } return; }
        if (m >= M_VERTEX_DATA1F && m < M_VERTEX_DATA1F + 64) { uint32_t i = (m - M_VERTEX_DATA1F) >> 2; std::memcpy(&cb_tmpl.attr_default[i][0], &arg, 4); cb_tmpl.attr_default[i][1] = cb_tmpl.attr_default[i][2] = 0; cb_tmpl.attr_default[i][3] = 1; return; }
        if (m >= M_VERTEX_DATA4UB && m < M_VERTEX_DATA4UB + 64) {
            uint32_t i = (m - M_VERTEX_DATA4UB) >> 2;
            for (int c = 0; c < 4; c++) cb_tmpl.attr_default[i][c] = float((arg >> (8 * c)) & 0xff) / 255.0f;
            return;
        }
        switch (m) {
        case M_TRANSFORM_PROGRAM_LOAD: vp_load = arg; vp_word = 0; return;
        case M_TRANSFORM_PROGRAM_START: if (arg != old) vp_dirty = true; return;
        case M_TRANSFORM_CONSTANT_LOAD: const_load = arg; return;
        case M_SHADER_PROGRAM: case M_SHADER_CONTROL: if (arg != old) fp_dirty = true; return;
        case M_SCISSOR_H: case M_SCISSOR_V: case M_VIEWPORT_H: case M_VIEWPORT_V:
            if (arg != old) scissor_dirty = true;
            return;
        case M_BEGIN_END:
            if (arg) { prim = arg; ranges.clear(); inline_words.clear(); inline_indices.clear(); indexed = false; }
            else {
                if (reg(M_ZPASS_ENABLE) & 1) {
                    uint64_t n = inline_indices.size() + inline_words.size();
                    for (auto& r : ranges) n += r.count;
                    zpass += uint32_t(std::max<uint64_t>(n, 1) * 16);
                }
                draw();
                prim = 0;
            }
            return;
        case M_DRAW_ARRAYS: ranges.push_back({arg & 0xffffff, (arg >> 24) + 1}); indexed = false; return;
        case M_DRAW_INDEX_ARRAY: ranges.push_back({arg & 0xffffff, (arg >> 24) + 1}); indexed = true; return;
        case M_INLINE_ARRAY: inline_words.push_back(arg); return;
        case M_ARRAY_ELEMENT16: inline_indices.push_back(arg & 0xffff); inline_indices.push_back(arg >> 16); return;
        case M_ARRAY_ELEMENT32: inline_indices.push_back(arg); return;
        case M_CLEAR_SURFACE: clear(arg); return;
        // Surface target registers
        case M_DMA_COLOR_A: case M_DMA_COLOR_B: case M_DMA_ZETA: case M_DMA_COLOR_C: case M_DMA_COLOR_D:
        case M_SURFACE_CLIP_H: case M_SURFACE_CLIP_V: case M_SURFACE_FORMAT:
        case M_PITCH_A: case M_COLOR_AOFFSET: case M_ZETA_OFFSET: case M_COLOR_BOFFSET: case M_PITCH_B:
        case M_COLOR_TARGET: case M_PITCH_Z: case M_PITCH_C: case M_PITCH_D: case M_COLOR_COFFSET: case M_COLOR_DOFFSET:
            if (arg != old) { targets_dirty = true; pso_dirty = true; scissor_dirty = true; }
            return;
        // Pipeline state registers
        case M_BLEND_ENABLE: case M_BLEND_SF: case M_BLEND_DF: case M_BLEND_EQ: case M_COLOR_MASK:
        case M_STENCIL_ENABLE: case M_STENCIL_MASK: case M_STENCIL_FUNC: case M_STENCIL_FMASK:
        case M_STENCIL_FAIL: case M_STENCIL_ZFAIL: case M_STENCIL_ZPASS: case M_TWO_SIDED_STENCIL:
        case M_BSTENCIL_MASK: case M_BSTENCIL_FUNC: case M_BSTENCIL_FMASK:
        case M_BSTENCIL_FAIL: case M_BSTENCIL_ZFAIL: case M_BSTENCIL_ZPASS:
        case M_BLEND_ENABLE_MRT: case M_COLOR_MASK_MRT:
        case M_POLY_OFFSET_FILL: case M_DEPTH_FUNC: case M_DEPTH_MASK: case M_DEPTH_TEST:
        case M_CULL_FACE: case M_FRONT_FACE: case M_CULL_ENABLE:
            if (arg != old) pso_dirty = true;
            return;
        case M_SHADER_WINDOW:
            if (arg != old) { pso_dirty = true; scissor_dirty = true; }
            return;
        }
    }

    uint32_t zpass = 0;
    uint32_t report_value(uint32_t type) override { return type == 1 ? zpass : 0x00100000; }
    void clear_report(uint32_t type) override { if (type == 1) zpass = 0; }

    struct CopyRange { uint32_t lo, hi; };
    CopyRange copy_log[64]{};
    void after_cpu_copy(uint32_t dst, uint32_t len, uint32_t lines, int32_t pout) override {
        uint64_t span = lines > 1 ? uint64_t(std::abs(pout)) * (lines - 1) + len : uint64_t(len);
        uint32_t lo = dst;
        uint32_t hi = (pout < 0 && lines > 1)
            ? uint32_t(std::min<uint64_t>(0xFFFFFFFFull, uint64_t(dst) + len))
            : uint32_t(std::min<uint64_t>(0xFFFFFFFFull, uint64_t(dst) + span));
        if (pout < 0 && lines > 1) {
            uint64_t back = uint64_t(std::abs(pout)) * (lines - 1);
            lo = dst > back ? uint32_t(dst - back) : 0u;
        }
        copy_log[g_copy_serial & 63] = {lo, hi};
        g_copy_serial++;
    }
    bool copy_overlaps(uint64_t since_serial, uint32_t addr, uint32_t size) const {
        if (g_copy_serial == since_serial) return false;
        if (g_copy_serial - since_serial > 64) return true;
        const uint32_t end = uint32_t(std::min<uint64_t>(0xFFFFFFFFull, uint64_t(addr) + size));
        for (uint64_t s = since_serial; s < g_copy_serial; s++) {
            const CopyRange& r = copy_log[s & 63];
            if (addr < r.hi && end > r.lo) return true;
        }
        return false;
    }

    bool gpu_blit(const Blit& b) override {
        uint32_t sx, sy;
        Surface* src = containing_surface(b.src, &sx, &sy);
        if (!src || b.swizzled || surface_bpp(src->rsx_fmt) != b.src_bpp || b.src_bpp != b.dst_bpp) return false;
        if (b.du != 1.0 || b.dv != 1.0) return false;
        int64_t u0i = int64_t(std::floor(b.u0 + 1e-6)), v0i = int64_t(std::floor(b.v0 + 1e-6));
        int64_t l = sx + u0i, t = sy + v0i;
        const float k = src->scale;
        if (l < 0 || t < 0 || l + b.w > src->gw || t + b.h > src->gh) return false;
        end_rendering();
        uint32_t dx, dy;
        Surface* dst = containing_surface(b.dst, &dx, &dy);
        if (!dst) {
            uint32_t w = std::min(b.dst_pitch / b.dst_bpp, 4096u);
            auto old = surfaces.find({b.dst, false});
            if (old != surfaces.end()) {
                if (bound_color_has(&old->second) || old->second.addr == src->addr) return false;
            }
            dst = get_surface(b.dst, b.dst_pitch, src->rsx_fmt, false, std::max(w, uint32_t(b.x) + b.w), uint32_t(b.y) + b.h, k);
            dx = dy = 0;
        }
        if (dst == src || dst->res.fmt != src->res.fmt || std::fabs(dst->scale - k) > 1e-4f ||
            dx + b.x + b.w > dst->gw || dy + b.y + b.h > dst->gh) return false;
        auto px = [k](int64_t val) { return uint32_t(std::lround(double(val) * k)); };
        uint32_t cw = px(b.w), ch = px(b.h);
        if (!cw || !ch) return true;
        if (px(dx + b.x) + cw > dst->w || px(dy + b.y) + ch > dst->h || px(l) + cw > src->w || px(t) + ch > src->h) return false;
        barrier(src->res, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        barrier(dst->res, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageCopy ic{};
        ic.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        ic.srcOffset = {int32_t(px(l)), int32_t(px(t)), 0};
        ic.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        ic.dstOffset = {int32_t(px(dx + int64_t(b.x))), int32_t(px(dy + int64_t(b.y))), 0};
        ic.extent = {cw, ch, 1};
        v.CmdCopyImage(cmd[frame], src->res.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       dst->res.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &ic);
        dst->last_write = ++draw_serial;
        return true;
    }

    void flip(uint32_t id) override;

private:
    Api v;
    VkInstance inst = nullptr;
    VkPhysicalDevice phys = nullptr;
    VkDevice dev = nullptr;
    VkQueue queue = nullptr;
    uint32_t qfam = 0;
    VkPhysicalDeviceMemoryProperties mem_props{};
    VkPhysicalDeviceFeatures dev_feats{};
    VkFormat fmt_d24s8 = VK_FORMAT_D24_UNORM_S8_UINT;
    VkFormat fmt_d16 = VK_FORMAT_D16_UNORM;

    // Presentation (windowed swapchain OR offscreen target)
    bool windowed = false;
    bool swap_vsync = true;
    bool swap_can_readback = false;
    VkSurfaceKHR surface = 0;
    VkSwapchainKHR swapchain = 0;
    VkFormat swap_fmt = VK_FORMAT_B8G8R8A8_UNORM;
    VkFormat present_pipe_fmt = VK_FORMAT_UNDEFINED;
    uint32_t win_w = 1280, win_h = 720;
    std::vector<VkImage> swap_imgs;
    std::vector<VkImageView> swap_views;
    std::vector<VkImageLayout> swap_layouts;
    VkSemaphore sem_avail[FRAMES]{}, sem_done[FRAMES]{};
    GpuImage offscreen_target;   // used when !windowed

    // Per-frame command/descriptor/sync state
    VkCommandPool cmd_pool[FRAMES]{};
    VkCommandBuffer cmd[FRAMES]{};
    VkFence frame_fence[FRAMES]{};
    VkDescriptorPool desc_pool[FRAMES]{};
    bool desc_pool_used[FRAMES]{};
    int frame = 0;
    bool cmd_open = false;
    bool rendering_active = false;
    uint64_t submit_serial = 0;
    uint64_t frame_submit_serial[FRAMES]{};
    uint64_t frame_serial = 1;
    uint64_t draw_serial = 0;

    // Upload arena (3 * ARENA + dynamic tail) & persistent index cache
    static constexpr uint64_t kDynVbufRange = 16ull << 20;
    GpuBuffer upload;
    uint64_t upload_pos = 0;
    uint64_t zero_ubo_off = 0;
    GpuBuffer geo;
    uint64_t geo_pos = 0;
    struct IdxEntry { uint64_t hash, off; uint32_t count, vmin, vmax; };
    std::unordered_map<uint64_t, IdxEntry> idx_cache;
    struct IdxAddrEntry {
        uint64_t content_hash = 0, geo_off = 0, checked_frame = ~0ull, checked_copy = 0;
        uint32_t addr = 0, bytes = 0, count = 0, vmin = 0, vmax = 0;
    };
    std::unordered_map<uint64_t, IdxAddrEntry> idx_addr_cache;

    // Layouts, persistent dynamic descriptor pools/caches & utility pipelines
    VkPipelineCache pipe_cache = 0;
    VkDescriptorSetLayout rsx_set0 = 0, rsx_set1 = 0;
    VkPipelineLayout rsx_layout = 0;
    VkDescriptorSetLayout util_set0 = 0;
    VkPipelineLayout util_layout = 0;
    VkDescriptorPool static_desc_pool = 0;
    VkDescriptorPool rsx_set0_pool = 0;
    VkDescriptorSet set1_dyn = 0;
    VkDescriptorSet blit_ds[FRAMES]{};
    VkImageView blit_ds_srv[FRAMES]{};
    float blit_ds_rect[FRAMES][4]{};
    struct Set0Key {
        VkImageView views[NTEX];
        VkSampler smp_frag[16];
        VkSampler smp_vtx[4];
    };
    std::unordered_map<uint64_t, VkDescriptorSet> set0_cache;
    bool set0_cache_dirty = false;
    uint64_t last_set0_key = 0;
    VkDescriptorSet last_set0_ds = 0;
    Set0Key last_set0_raw{};
    VkPipeline blit_pso = 0, fxaa_pso = 0, ov_pso = 0, icon_pso = 0, z2c_pso = 0, reint_pso[2]{};
    VkSampler linear_sampler = 0, nearest_sampler = 0, shadow_cmp_sampler = 0;
    Set0Key default_set0{};

    // Command buffer dynamic state cache (eliminates redundant Vulkan calls/thunks per draw)
    bool rec_valid = false;
    VkPipeline rec_pipe = 0;
    uint32_t rec_vp_w = 0, rec_vp_h = 0;
    VkRect2D rec_sc{};
    bool scissor_dirty = true;
    VkRect2D cached_sc{};
    uint32_t rec_bc = ~0u;
    uint32_t rec_stref = ~0u;
    bool rec_bias_en = false;
    float rec_bias_c = 0.0f, rec_bias_s = 0.0f;
    VkBuffer rec_idx_buf = 0;

    // Null textures (1D, 2D, 3D, Cube) & PC overlay resources
    GpuImage null_img[4];
    GpuImage mem_display;
    GpuImage icon_page[platform::overlay::kAtlasPages];
    bool icon_page_copying[platform::overlay::kAtlasPages]{};
    GpuImage ov_tex;
    std::vector<uint32_t> ov_px;

    // RSX state
    uint32_t vp_ucode[2048]{};
    uint32_t vp_load = 0, vp_word = 0, const_load = 0;
    float vconst[468][4]{};
    bool vconst_dirty = true;
    uint64_t vconst_off = 0;
    DrawCB cb_tmpl{};
    uint32_t prev_cb_tex_used = 0;
    uint32_t prim = 0;
    bool indexed = false;
    std::vector<DrawRange> ranges;
    std::vector<uint32_t> inline_words, inline_indices, idx;

    // Bound targets & dirty caches
    Surface* bound_color[4]{};
    Surface* bound_depth = nullptr;
    uint32_t bound_count = 0, bound_w = 0, bound_h = 0, bound_lw = 0, bound_lh = 0;
    float bound_sx = 1.0f, bound_sy = 1.0f, bound_rs = 1.0f;
    bool targets_dirty = true;
    uint32_t targets_rs = 0;
    uint32_t cur_render_scale = 1;
    uint32_t cur_aniso_idx = 2;
    uint64_t targets_gen = 1;
    std::map<std::pair<uint32_t, bool>, Surface> surfaces;
    struct SurfFlat { uint32_t addr; bool depth; Surface* s; };
    std::vector<SurfFlat> surf_flat;
    uint32_t surf_addr_min = ~0u, surf_addr_max = 0;
    uint64_t surfaces_gen = 1;
    std::unordered_map<uint64_t, Texture> textures;
    std::unordered_map<uint64_t, VkSampler> samplers;
    std::unordered_map<uint64_t, VkSampler> reg_samplers;

    // Per-unit texture register cache
    struct UnitCache {
        VkImageView view = 0;
        VkSampler smp = 0;
        float scale0 = 1.0f, scale1 = 1.0f;
        uint32_t info0 = 0xAAE4, info1 = 0, info2 = 0;
        uint32_t addr = 0, mem_size = 0;
        uint64_t frame = ~0ull, copy = 0, surf_gen = 0;
        uint32_t aniso = ~0u;
        bool valid = false, is_surface = false;
    };
    UnitCache unit_cache[16]{};
    uint32_t tex_unit_dirty = 0xFFFFu;
    uint8_t cur_tex_dim[16]{};
    uint32_t cur_non2_mask = 0;

    // Shaders & PSOs
    fs::path cache_dir;
    std::unordered_map<uint64_t, ShaderEntry> vs_cache, ps_cache;
    std::unordered_map<uint64_t, uint64_t> vp_text_hash, fp_text_hash;
    std::unordered_map<uint64_t, FpProgram> fp_meta;
    bool vp_dirty = true;
    uint64_t cur_vs_text = 0;
    const ShaderEntry* cur_vsb = nullptr;
    bool fp_dirty = true;
    uint32_t cur_fp_addr = 0, cur_fp_size = 0;
    uint64_t cur_ps_text = 0, cur_fp_frame = ~0ull, cur_fp_copy = 0;
    const ShaderEntry* cur_psb = nullptr;
    const FpProgram* cur_fpm = nullptr;
    struct FpAddrCache {
        uint64_t fph = 0, ps_text = 0, content = 0, checked_frame = ~0ull, checked_copy = 0;
        uint32_t fp_size = 0;
        const ShaderEntry* psb = nullptr;
        const FpProgram* fpm = nullptr;
    };
    std::unordered_map<uint64_t, FpAddrCache> fp_addr_cache;
    bool pso_dirty = true;
    uint64_t last_pso_vs = 0, last_pso_ps = 0, last_pso_tgen = 0;
    VkPrimitiveTopology last_pso_topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkBool32 last_pso_restart = VK_FALSE;
    VkPipeline last_pso_pipe = 0;
    std::set<uint64_t> failed_shaders, pso_failed;
    std::unordered_map<uint64_t, VkPipeline> psos;

    // Async shader compile workers
    struct CompileJob { uint64_t hash; std::string hlsl; bool vertex; std::string name; fs::path path; };
    struct CompileDone { uint64_t hash; bool vertex; bool ok; std::vector<uint8_t> spv; std::string err; };
    std::mutex cj_mx;
    std::condition_variable cj_cv;
    std::deque<CompileJob> cj_queue;
    std::vector<CompileDone> cj_done;
    std::atomic<bool> cj_has_done{false};
    std::set<uint64_t> cj_pending;
    bool cj_async = false;

    // Stats & graveyard
    uint32_t st_draws = 0, st_clears = 0, st_tex = 0, st_compiles = 0, st_skipped = 0, st_waiting = 0;
    std::vector<GarbageItem> graveyard;
    struct Readback { GpuBuffer buf; uint64_t serial; uint32_t addr, pitch, w, h, bpp, unit; };
    std::vector<Readback> readbacks;
    std::vector<GpuBuffer> rb_pool;

    // ---------------------------------------------------------------- helpers
    uint32_t find_memory(uint32_t type_bits, VkFlags req, uint64_t min_heap_bytes = 0) const {
        for (uint32_t i = 0; i < mem_props.memoryTypeCount; i++) {
            if ((type_bits & (1u << i)) && (mem_props.memoryTypes[i].propertyFlags & req) == req) {
                if (min_heap_bytes) {
                    const uint32_t hi = mem_props.memoryTypes[i].heapIndex;
                    if (hi >= mem_props.memoryHeapCount || mem_props.memoryHeaps[hi].size < min_heap_bytes) continue;
                }
                return i;
            }
        }
        return ~0u;
    }

    bool create_buffer(GpuBuffer& out, uint64_t size, VkFlags usage, VkFlags mem_flags, bool map_it, uint64_t min_heap_bytes = 0) {
        VkBufferCreateInfo bi{};
        bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bi.size = size;
        bi.usage = usage;
        bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (v.CreateBuffer(dev, &bi, nullptr, &out.buf) != VK_SUCCESS) return false;
        VkMemoryRequirements mr{};
        v.GetBufferMemoryRequirements(dev, out.buf, &mr);
        uint32_t mt = find_memory(mr.memoryTypeBits, mem_flags, min_heap_bytes);
        if (mt == ~0u) { v.DestroyBuffer(dev, out.buf, nullptr); out.buf = 0; return false; }
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, mr.size, mt};
        if (v.AllocateMemory(dev, &ai, nullptr, &out.mem) != VK_SUCCESS) { v.DestroyBuffer(dev, out.buf, nullptr); out.buf = 0; return false; }
        if (v.BindBufferMemory(dev, out.buf, out.mem, 0) != VK_SUCCESS) { v.FreeMemory(dev, out.mem, nullptr); v.DestroyBuffer(dev, out.buf, nullptr); out = {}; return false; }
        out.size = size;
        if (map_it) {
            void* p = nullptr;
            if (v.MapMemory(dev, out.mem, 0, size, 0, &p) != VK_SUCCESS) return false;
            out.ptr = static_cast<uint8_t*>(p);
        }
        return true;
    }

    bool create_image(GpuImage& out, VkImageType type, VkImageViewType vtype, VkFormat fmt,
                      uint32_t w, uint32_t h, uint32_t d, uint32_t mips, uint32_t layers,
                      VkFlags usage, VkFlags aspect, VkFlags img_flags = 0,
                      VkComponentMapping swz = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
                                                VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY}) {
        VkImageCreateInfo ii{};
        ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        ii.flags = img_flags;
        ii.imageType = type;
        ii.format = fmt;
        ii.extent = {std::max(1u, w), std::max(1u, h), std::max(1u, d)};
        ii.mipLevels = std::max(1u, mips);
        ii.arrayLayers = std::max(1u, layers);
        ii.samples = VK_SAMPLE_COUNT_1_BIT;
        ii.tiling = VK_IMAGE_TILING_OPTIMAL;
        ii.usage = usage;
        ii.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if (v.CreateImage(dev, &ii, nullptr, &out.img) != VK_SUCCESS) return false;
        VkMemoryRequirements mr{};
        v.GetImageMemoryRequirements(dev, out.img, &mr);
        uint32_t mt = find_memory(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (mt == ~0u) mt = find_memory(mr.memoryTypeBits, 0);
        if (mt == ~0u) return false;
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, mr.size, mt};
        if (v.AllocateMemory(dev, &ai, nullptr, &out.mem) != VK_SUCCESS) return false;
        if (v.BindImageMemory(dev, out.img, out.mem, 0) != VK_SUCCESS) return false;
        VkImageViewCreateInfo vi{};
        vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        vi.image = out.img;
        vi.viewType = vtype;
        vi.format = fmt;
        vi.components = swz;
        vi.subresourceRange = {aspect, 0, ii.mipLevels, 0, ii.arrayLayers};
        if (v.CreateImageView(dev, &vi, nullptr, &out.view) != VK_SUCCESS) return false;
        out.fmt = fmt;
        out.layout = VK_IMAGE_LAYOUT_UNDEFINED;
        out.aspect = aspect;
        out.w = ii.extent.width;
        out.h = ii.extent.height;
        out.d = ii.extent.depth;
        out.mips = ii.mipLevels;
        out.layers = ii.arrayLayers;
        return true;
    }

    void defer_free_image(GpuImage& im, VkImageView extra1 = 0, VkImageView extra2 = 0) {
        if (!im.img && !im.view && !im.mem) return;
        graveyard.push_back({submit_serial + FRAMES + 1, im.img, im.view, extra1, extra2, 0, im.mem, 0});
        im = GpuImage{};
        set0_cache_dirty = true;
        surfaces_gen++;
        for (int i = 0; i < FRAMES; i++) blit_ds_srv[i] = 0;
    }
    void defer_free_buffer(GpuBuffer& b) {
        if (!b.buf && !b.mem) return;
        graveyard.push_back({submit_serial + FRAMES + 1, 0, 0, 0, 0, b.buf, b.mem, 0});
        b = GpuBuffer{};
    }
    void defer_free_pool(VkDescriptorPool p) {
        if (!p) return;
        graveyard.push_back({submit_serial + FRAMES + 1, 0, 0, 0, 0, 0, 0, p});
    }
    void collect_graveyard(bool force_all = false) {
        uint64_t safe_serial = force_all ? ~0ull : (submit_serial >= FRAMES ? submit_serial - FRAMES : 0);
        auto it = graveyard.begin();
        while (it != graveyard.end()) {
            if (it->retire_serial <= safe_serial) {
                if (it->view3) v.DestroyImageView(dev, it->view3, nullptr);
                if (it->view2) v.DestroyImageView(dev, it->view2, nullptr);
                if (it->view) v.DestroyImageView(dev, it->view, nullptr);
                if (it->img) v.DestroyImage(dev, it->img, nullptr);
                if (it->buf) v.DestroyBuffer(dev, it->buf, nullptr);
                if (it->mem) v.FreeMemory(dev, it->mem, nullptr);
                if (it->pool) v.DestroyDescriptorPool(dev, it->pool, nullptr);
                it = graveyard.erase(it);
            } else ++it;
        }
    }

    void barrier_raw(VkImage img, VkFlags aspect, VkImageLayout& cur, VkImageLayout to,
                     uint32_t mips = VK_REMAINING_MIP_LEVELS, uint32_t layers = VK_REMAINING_ARRAY_LAYERS) {
        if (cur == to) return;
        end_rendering();
        auto access_stage = [](VkImageLayout l, VkFlags& access, VkFlags& stage) {
            switch (l) {
            case VK_IMAGE_LAYOUT_UNDEFINED:
                access = 0; stage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT; break;
            case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
                access = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; break;
            case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
                access = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
                stage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT; break;
            case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
            case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
                access = VK_ACCESS_SHADER_READ_BIT;
                stage = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT; break;
            case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
                access = VK_ACCESS_TRANSFER_READ_BIT; stage = VK_PIPELINE_STAGE_TRANSFER_BIT; break;
            case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
                access = VK_ACCESS_TRANSFER_WRITE_BIT; stage = VK_PIPELINE_STAGE_TRANSFER_BIT; break;
            case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
                access = 0; stage = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT; break;
            default:
                access = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
                stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT; break;
            }
        };
        VkImageMemoryBarrier b{};
        b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        VkFlags src_stage = 0, dst_stage = 0;
        access_stage(cur, b.srcAccessMask, src_stage);
        access_stage(to, b.dstAccessMask, dst_stage);
        b.oldLayout = cur;
        b.newLayout = to;
        b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = img;
        b.subresourceRange = {aspect, 0, mips, 0, layers};
        v.CmdPipelineBarrier(cmd[frame], src_stage, dst_stage, 0, 0, nullptr, 0, nullptr, 1, &b);
        cur = to;
    }

    void barrier(GpuImage& im, VkImageLayout to) {
        barrier_raw(im.img, im.aspect, im.layout, to, im.mips, im.layers);
    }

    void begin_cmd() {
        if (cmd_open) return;
        VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr};
        v.BeginCommandBuffer(cmd[frame], &bi);
        cmd_open = true;
        rec_valid = false;
    }

    void end_rendering() {
        if (!rendering_active) return;
        v.CmdEndRendering(cmd[frame]);
        rendering_active = false;
    }

    void begin_rendering_targets() {
        if (rendering_active) return;
        begin_cmd();
        for (uint32_t i = 0; i < bound_count; i++)
            if (bound_color[i]) barrier(bound_color[i]->res, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        if (bound_depth) barrier(bound_depth->res, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

        VkRenderingAttachmentInfo ca[4]{};
        for (uint32_t i = 0; i < bound_count; i++) {
            ca[i].sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            if (bound_color[i]) {
                ca[i].imageView = bound_color[i]->res.view;
                ca[i].imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                ca[i].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
                ca[i].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            }
        }
        VkRenderingAttachmentInfo da{}, sa{};
        if (bound_depth) {
            da.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            da.imageView = bound_depth->res.view;
            da.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            da.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
            da.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            if (bound_depth->has_stencil) {
                sa = da;
            }
        }
        VkRenderingInfo ri{};
        ri.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        ri.renderArea = {{0, 0}, {bound_w, bound_h}};
        ri.layerCount = 1;
        ri.colorAttachmentCount = bound_count;
        ri.pColorAttachments = bound_count ? ca : nullptr;
        ri.pDepthAttachment = bound_depth ? &da : nullptr;
        ri.pStencilAttachment = (bound_depth && bound_depth->has_stencil) ? &sa : nullptr;
        v.CmdBeginRendering(cmd[frame], &ri);
        rendering_active = true;
    }

    struct Alloc { uint8_t* cpu; uint64_t off; };
    Alloc upload_alloc(uint64_t size, uint64_t align = 256) {
        upload_pos = (upload_pos + align - 1) & ~(align - 1);
        if (upload_pos + size > ARENA) {
            if (size > ARENA) gowc::fatal("[vulkan] upload of %llu bytes exceeds arena", (unsigned long long)size);
            flush_and_wait();
        }
        uint64_t off = uint64_t(frame) * ARENA + upload_pos;
        upload_pos += size;
        return {upload.ptr + off, off};
    }

    void flush_and_wait() {
        end_rendering();
        if (cmd_open) {
            v.EndCommandBuffer(cmd[frame]);
            cmd_open = false;
            v.ResetFences(dev, 1, &frame_fence[frame]);
            VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 0, nullptr, nullptr, 1, &cmd[frame], 0, nullptr};
            v.QueueSubmit(queue, 1, &si, frame_fence[frame]);
            v.WaitForFences(dev, 1, &frame_fence[frame], VK_TRUE, ~0ull);
            submit_serial++;
        }
        v.ResetCommandPool(dev, cmd_pool[frame], 0);
        if (desc_pool_used[frame]) {
            v.ResetDescriptorPool(dev, desc_pool[frame], 0);
            desc_pool_used[frame] = false;
        }
        upload_pos = 0;
        vconst_dirty = true;
        begin_cmd();
    }

    bool alloc_desc_set(VkDescriptorSetLayout layout, VkDescriptorSet& out) {
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, desc_pool[frame], 1, &layout};
        if (v.AllocateDescriptorSets(dev, &ai, &out) == VK_SUCCESS) { desc_pool_used[frame] = true; return true; }
        flush_and_wait();
        if (v.AllocateDescriptorSets(dev, &ai, &out) == VK_SUCCESS) { desc_pool_used[frame] = true; return true; }
        return false;
    }

    void destroy_image_now(GpuImage& im, VkImageView extra1 = 0, VkImageView extra2 = 0) {
        if (!dev) return;
        if (extra2) v.DestroyImageView(dev, extra2, nullptr);
        if (extra1) v.DestroyImageView(dev, extra1, nullptr);
        if (im.view) v.DestroyImageView(dev, im.view, nullptr);
        if (im.img) v.DestroyImage(dev, im.img, nullptr);
        if (im.mem) v.FreeMemory(dev, im.mem, nullptr);
        im = GpuImage{};
    }

    void destroy_buffer_now(GpuBuffer& b) {
        if (!dev) return;
        if (b.buf) v.DestroyBuffer(dev, b.buf, nullptr);
        if (b.mem) v.FreeMemory(dev, b.mem, nullptr);
        b = GpuBuffer{};
    }

    void destroy_present_pipelines() {
        if (!dev) return;
        if (blit_pso) { v.DestroyPipeline(dev, blit_pso, nullptr); blit_pso = 0; }
        if (fxaa_pso) { v.DestroyPipeline(dev, fxaa_pso, nullptr); fxaa_pso = 0; }
        if (ov_pso) { v.DestroyPipeline(dev, ov_pso, nullptr); ov_pso = 0; }
        if (icon_pso) { v.DestroyPipeline(dev, icon_pso, nullptr); icon_pso = 0; }
        present_pipe_fmt = VK_FORMAT_UNDEFINED;
    }

    void shutdown() {
        if (dev) {
            if (v.DeviceWaitIdle) v.DeviceWaitIdle(dev);
            collect_graveyard(true);
            for (auto& r : readbacks) destroy_buffer_now(r.buf);
            readbacks.clear();
            for (auto& b : rb_pool) destroy_buffer_now(b);
            rb_pool.clear();
            for (auto& [k, s] : surfaces) {
                destroy_image_now(s.res, s.depth_srv, s.stencil_srv);
                destroy_image_now(s.as_color);
                destroy_image_now(s.fb_copy);
                for (auto& ri : s.reint) destroy_image_now(ri.res, ri.srv);
            }
            surfaces.clear();
            for (auto& [k, tx] : textures) destroy_image_now(tx.res);
            textures.clear();
            for (auto& im : null_img) destroy_image_now(im);
            destroy_image_now(mem_display);
            destroy_image_now(offscreen_target);
            destroy_image_now(ov_tex);
            for (auto& im : icon_page) destroy_image_now(im);
            destroy_buffer_now(upload);
            destroy_buffer_now(geo);

            for (VkImageView iv : swap_views) if (iv) v.DestroyImageView(dev, iv, nullptr);
            swap_views.clear();
            swap_imgs.clear();
            swap_layouts.clear();
            if (swapchain && v.DestroySwapchainKHR) { v.DestroySwapchainKHR(dev, swapchain, nullptr); swapchain = 0; }

            destroy_present_pipelines();
            if (z2c_pso) { v.DestroyPipeline(dev, z2c_pso, nullptr); z2c_pso = 0; }
            for (auto& p : reint_pso) if (p) { v.DestroyPipeline(dev, p, nullptr); p = 0; }
            for (auto& [k, p] : psos) if (p) v.DestroyPipeline(dev, p, nullptr);
            psos.clear();
            for (auto& [k, s] : vs_cache) if (s.mod) v.DestroyShaderModule(dev, s.mod, nullptr);
            for (auto& [k, s] : ps_cache) if (s.mod) v.DestroyShaderModule(dev, s.mod, nullptr);
            vs_cache.clear();
            ps_cache.clear();
            for (auto& [k, smp] : samplers) if (smp) v.DestroySampler(dev, smp, nullptr);
            samplers.clear();
            if (linear_sampler) { v.DestroySampler(dev, linear_sampler, nullptr); linear_sampler = 0; }
            if (nearest_sampler) { v.DestroySampler(dev, nearest_sampler, nullptr); nearest_sampler = 0; }
            if (shadow_cmp_sampler) { v.DestroySampler(dev, shadow_cmp_sampler, nullptr); shadow_cmp_sampler = 0; }
            if (rsx_set0_pool) { v.DestroyDescriptorPool(dev, rsx_set0_pool, nullptr); rsx_set0_pool = 0; }
            if (static_desc_pool) { v.DestroyDescriptorPool(dev, static_desc_pool, nullptr); static_desc_pool = 0; }
            set0_cache.clear();
            if (rsx_layout) { v.DestroyPipelineLayout(dev, rsx_layout, nullptr); rsx_layout = 0; }
            if (rsx_set0) { v.DestroyDescriptorSetLayout(dev, rsx_set0, nullptr); rsx_set0 = 0; }
            if (rsx_set1) { v.DestroyDescriptorSetLayout(dev, rsx_set1, nullptr); rsx_set1 = 0; }
            if (util_layout) { v.DestroyPipelineLayout(dev, util_layout, nullptr); util_layout = 0; }
            if (util_set0) { v.DestroyDescriptorSetLayout(dev, util_set0, nullptr); util_set0 = 0; }
            if (pipe_cache) {
                if (!cache_dir.empty() && v.GetPipelineCacheData) {
                    size_t sz = 0;
                    if (v.GetPipelineCacheData(dev, pipe_cache, &sz, nullptr) == VK_SUCCESS && sz > 0 && sz <= (64u << 20)) {
                        std::vector<uint8_t> blob(sz);
                        if (v.GetPipelineCacheData(dev, pipe_cache, &sz, blob.data()) == VK_SUCCESS && sz > 0) {
                            std::ofstream out(cache_dir / "vk_pipeline.cache", std::ios::binary);
                            if (out) out.write(reinterpret_cast<const char*>(blob.data()), std::streamsize(sz));
                        }
                    }
                }
                v.DestroyPipelineCache(dev, pipe_cache, nullptr);
                pipe_cache = 0;
            }

            for (int i = 0; i < FRAMES; i++) {
                if (desc_pool[i]) { v.DestroyDescriptorPool(dev, desc_pool[i], nullptr); desc_pool[i] = 0; }
                if (sem_avail[i]) { v.DestroySemaphore(dev, sem_avail[i], nullptr); sem_avail[i] = 0; }
                if (sem_done[i]) { v.DestroySemaphore(dev, sem_done[i], nullptr); sem_done[i] = 0; }
                if (frame_fence[i]) { v.DestroyFence(dev, frame_fence[i], nullptr); frame_fence[i] = 0; }
                if (cmd_pool[i]) { v.DestroyCommandPool(dev, cmd_pool[i], nullptr); cmd_pool[i] = 0; }
            }
            if (v.DestroyDevice) v.DestroyDevice(dev, nullptr);
            dev = nullptr;
        }
        if (surface && inst && v.DestroySurfaceKHR) { v.DestroySurfaceKHR(inst, surface, nullptr); surface = 0; }
        if (inst && v.DestroyInstance) { v.DestroyInstance(inst, nullptr); inst = nullptr; }
    }

    // ---------------------------------------------------------------- init
    bool init() {
        if (!shaderc::api().ok) {
            gowc::log("[vulkan] shaderc_shared.dll / libshaderc_shared.dll unavailable\n");
            return false;
        }
        if (!v.load_global()) {
            gowc::log("[vulkan] vulkan-1.dll unavailable\n");
            return false;
        }

        const char* vko = std::getenv("GOWC_VK_OFFSCREEN");
        const bool force_offscreen = vko && *vko && *vko != '0';
        HWND hw = nullptr;
        if (!force_offscreen && platform::window::create(1280, 720)) {
            hw = static_cast<HWND>(platform::window::hwnd());
            windowed = (hw != nullptr);
        }

        static const char* const kWinExts[2] = {"VK_KHR_surface", "VK_KHR_win32_surface"};
        VkApplicationInfo app{};
        app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app.pApplicationName = "God of War Collection PC";
        app.apiVersion = VK_MAKE_API_VERSION(0, 1, 3, 0);
        VkInstanceCreateInfo ici{};
        ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        ici.pApplicationInfo = &app;
        ici.enabledExtensionCount = windowed ? 2u : 0u;
        ici.ppEnabledExtensionNames = windowed ? kWinExts : nullptr;
        if (v.CreateInstance(&ici, nullptr, &inst) != VK_SUCCESS) {
            gowc::log("[vulkan] vkCreateInstance failed\n");
            return false;
        }
        if (!v.load_instance(inst)) {
            gowc::log("[vulkan] failed to load Vulkan instance procs\n");
            return false;
        }

        if (windowed) {
            if (!v.CreateWin32SurfaceKHR) {
                gowc::log("[vulkan] vkCreateWin32SurfaceKHR unavailable\n");
                return false;
            }
            VkWin32SurfaceCreateInfoKHR sci{};
            sci.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
            sci.hinstance = GetModuleHandleW(nullptr);
            sci.hwnd = hw;
            if (v.CreateWin32SurfaceKHR(inst, &sci, nullptr, &surface) != VK_SUCCESS || !surface) {
                gowc::log("[vulkan] vkCreateWin32SurfaceKHR failed\n");
                return false;
            }
        }

        // Enumerate physical devices: prefer discrete GPU (e.g. RADV RX 6800/6900 XT) unless GOWC_VK_CPU=1
        uint32_t ndev = 0;
        v.EnumeratePhysicalDevices(inst, &ndev, nullptr);
        if (!ndev) { gowc::log("[vulkan] no Vulkan physical devices\n"); return false; }
        std::vector<VkPhysicalDevice> devs(ndev);
        v.EnumeratePhysicalDevices(inst, &ndev, devs.data());

        const bool prefer_cpu = [] { const char* e = std::getenv("GOWC_VK_CPU"); return e && *e && *e != '0'; }();
        int best_score = -1;
        VkPhysicalDeviceProperties best_props{};
        for (VkPhysicalDevice pd : devs) {
            VkPhysicalDeviceProperties p{};
            v.GetPhysicalDeviceProperties(pd, &p);
            if (p.apiVersion < VK_MAKE_API_VERSION(0, 1, 3, 0)) continue;
            uint32_t nq = 0;
            v.GetPhysicalDeviceQueueFamilyProperties(pd, &nq, nullptr);
            std::vector<VkQueueFamilyProperties> qps(nq);
            v.GetPhysicalDeviceQueueFamilyProperties(pd, &nq, qps.data());
            uint32_t found_q = ~0u;
            for (uint32_t i = 0; i < nq; i++) {
                if (!(qps[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
                if (windowed && v.GetPhysicalDeviceSurfaceSupportKHR) {
                    VkBool32 sup = VK_FALSE;
                    v.GetPhysicalDeviceSurfaceSupportKHR(pd, i, surface, &sup);
                    if (!sup) continue;
                }
                found_q = i;
                break;
            }
            if (found_q == ~0u) continue;
            int score = 10;
            if (prefer_cpu && p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) score = 1000;
            else if (!prefer_cpu && p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) score = 500;
            else if (!prefer_cpu && p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) score = 300;
            else if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) score = 50;
            if (score > best_score) {
                best_score = score;
                phys = pd;
                qfam = found_q;
                best_props = p;
            }
        }
        if (!phys) { gowc::log("[vulkan] no Vulkan 1.3 graphics device found\n"); return false; }
        gowc::log("[vulkan] device: %s (Vulkan %u.%u.%u, mode: %s)\n", best_props.deviceName,
                  (best_props.apiVersion >> 22) & 0x7f, (best_props.apiVersion >> 12) & 0x3ff,
                  best_props.apiVersion & 0xfff, windowed ? "windowed" : "offscreen");

        v.GetPhysicalDeviceMemoryProperties(phys, &mem_props);
        VkPhysicalDeviceFeatures avail{};
        v.GetPhysicalDeviceFeatures(phys, &avail);
        dev_feats = {};
        if (avail.independentBlend) dev_feats.independentBlend = VK_TRUE;
        if (avail.samplerAnisotropy) dev_feats.samplerAnisotropy = VK_TRUE;
        if (avail.textureCompressionBC) dev_feats.textureCompressionBC = VK_TRUE;
        if (avail.shaderClipDistance) dev_feats.shaderClipDistance = VK_TRUE;
        if (avail.fillModeNonSolid) dev_feats.fillModeNonSolid = VK_TRUE;
        if (avail.depthClamp) dev_feats.depthClamp = VK_TRUE;
        if (avail.fullDrawIndexUint32) dev_feats.fullDrawIndexUint32 = VK_TRUE;
        if (avail.logicOp) dev_feats.logicOp = VK_TRUE;

        // Probe depth-stencil formats (AMD RADV uses D32_SFLOAT_S8_UINT instead of D24_UNORM_S8_UINT)
        auto supports_ds = [&](VkFormat f) {
            VkFormatProperties fp{};
            v.GetPhysicalDeviceFormatProperties(phys, f, &fp);
            return (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0;
        };
        if (!supports_ds(VK_FORMAT_D24_UNORM_S8_UINT) && supports_ds(VK_FORMAT_D32_SFLOAT_S8_UINT)) {
            fmt_d24s8 = VK_FORMAT_D32_SFLOAT_S8_UINT;
            gowc::log("[vulkan] using VK_FORMAT_D32_SFLOAT_S8_UINT for Z24S8 surfaces\n");
        }
        if (!supports_ds(VK_FORMAT_D16_UNORM) && supports_ds(VK_FORMAT_D32_SFLOAT)) {
            fmt_d16 = VK_FORMAT_D32_SFLOAT;
        }

        float prio = 1.0f;
        VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, qfam, 1, &prio};
        VkPhysicalDeviceDynamicRenderingFeatures drf{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES, nullptr, VK_TRUE};
        const char* swap_ext = "VK_KHR_swapchain";
        VkDeviceCreateInfo dci{};
        dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        dci.pNext = &drf;
        dci.queueCreateInfoCount = 1;
        dci.pQueueCreateInfos = &qci;
        dci.enabledExtensionCount = windowed ? 1 : 0;
        dci.ppEnabledExtensionNames = windowed ? &swap_ext : nullptr;
        dci.pEnabledFeatures = &dev_feats;
        if (v.CreateDevice(phys, &dci, nullptr, &dev) != VK_SUCCESS) {
            gowc::log("[vulkan] vkCreateDevice failed\n");
            return false;
        }
        if (!v.load_device(dev)) {
            gowc::log("[vulkan] failed to load Vulkan device procs\n");
            return false;
        }
        v.GetDeviceQueue(dev, qfam, 0, &queue);

        // Shader & pipeline disk cache directory next to the exe (or GOWC_VK_SHADER_CACHE)
        const char* cenv = std::getenv("GOWC_VK_SHADER_CACHE");
        cache_dir = (cenv && *cenv) ? fs::path(cenv) : (exe_dir_path() / "vk_shader_cache");
        std::error_code ec;
        fs::create_directories(cache_dir, ec);

        std::vector<uint8_t> pcache_blob;
        {
            std::ifstream in(cache_dir / "vk_pipeline.cache", std::ios::binary | std::ios::ate);
            if (in) {
                auto sz = in.tellg();
                if (sz > 0 && sz <= (64ll << 20)) {
                    pcache_blob.resize(size_t(sz));
                    in.seekg(0);
                    if (!in.read(reinterpret_cast<char*>(pcache_blob.data()), sz)) pcache_blob.clear();
                }
            }
        }
        VkPipelineCacheCreateInfo pcci{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO, nullptr, 0, pcache_blob.size(),
                                       pcache_blob.empty() ? nullptr : pcache_blob.data()};
        v.CreatePipelineCache(dev, &pcci, nullptr, &pipe_cache);

        // Command pools, buffers, fences, semaphores, small per-frame util descriptor pools
        for (int i = 0; i < FRAMES; i++) {
            VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, qfam};
            if (v.CreateCommandPool(dev, &cp, nullptr, &cmd_pool[i]) != VK_SUCCESS) return false;
            VkCommandBufferAllocateInfo cb{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, cmd_pool[i], VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
            if (v.AllocateCommandBuffers(dev, &cb, &cmd[i]) != VK_SUCCESS) return false;
            VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT};
            if (v.CreateFence(dev, &fi, nullptr, &frame_fence[i]) != VK_SUCCESS) return false;
            VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, nullptr, 0};
            if (v.CreateSemaphore(dev, &si, nullptr, &sem_avail[i]) != VK_SUCCESS) return false;
            if (v.CreateSemaphore(dev, &si, nullptr, &sem_done[i]) != VK_SUCCESS) return false;
            VkDescriptorPoolSize psizes[4] = {
                {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 256},
                {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 512},
                {VK_DESCRIPTOR_TYPE_SAMPLER, 256},
                {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 64},
            };
            VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 256, 4, psizes};
            if (v.CreateDescriptorPool(dev, &dp, nullptr, &desc_pool[i]) != VK_SUCCESS) return false;
            desc_pool_used[i] = false;
        }

        // Upload arena (3 * ARENA + 16 MiB tail so dynamic UBO/SSBO ranges stay in-bounds) & index cache
        zero_ubo_off = ARENA * FRAMES;
        const bool try_rebar_upload = [] { const char* e = std::getenv("GOWC_VK_REBAR_UPLOAD"); return !e || *e != '0'; }();
        bool upload_ok = false;
        if (try_rebar_upload) {
            upload_ok = create_buffer(upload, ARENA * FRAMES + kDynVbufRange,
                                      VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
                                      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                                      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                      true, 1024ull << 20);
        }
        if (!upload_ok && !create_buffer(upload, ARENA * FRAMES + kDynVbufRange,
                                         VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
                                         VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                                         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true)) {
            gowc::log("[vulkan] failed to allocate upload arena\n");
            return false;
        }
        std::memset(upload.ptr + zero_ubo_off, 0, 4096);
        // Prefer ReBAR DEVICE_LOCAL | HOST_VISIBLE VRAM for persistent index cache when heap >= 512 MiB
        if (!create_buffer(geo, GEO_SIZE, VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                           VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                           true, 512ull << 20)) {
            if (!create_buffer(geo, GEO_SIZE, VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true)) {
                gowc::log("[vulkan] failed to allocate index cache buffer\n");
                return false;
            }
        }

        if (!create_layouts()) return false;
        if (!create_static_descriptors()) return false;
        if (!create_utility_pipelines()) return false;

        // Present target (swapchain or offscreen)
        platform::window::client_size(win_w, win_h);
        if (!win_w) win_w = 1280;
        if (!win_h) win_h = 720;
        if (windowed) {
            if (!recreate_swapchain(win_w, win_h)) {
                gowc::log("[vulkan] swapchain creation failed\n");
                return false;
            }
        } else {
            swap_fmt = VK_FORMAT_B8G8R8A8_UNORM;
            if (!create_image(offscreen_target, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, swap_fmt,
                              win_w, win_h, 1, 1, 1,
                              VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                              VK_IMAGE_ASPECT_COLOR_BIT)) {
                gowc::log("[vulkan] failed to create offscreen target\n");
                return false;
            }
            if (!create_present_pipelines(swap_fmt)) return false;
        }

        // Create null dummy textures (1D, 2D, 3D, Cube) and transition them to SHADER_READ_ONLY
        begin_cmd();
        if (!create_image(null_img[0], VK_IMAGE_TYPE_1D, VK_IMAGE_VIEW_TYPE_1D, VK_FORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1, 1,
                          VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT)) return false;
        if (!create_image(null_img[1], VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1, 1,
                          VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT)) return false;
        if (!create_image(null_img[2], VK_IMAGE_TYPE_3D, VK_IMAGE_VIEW_TYPE_3D, VK_FORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1, 1,
                          VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT)) return false;
        if (!create_image(null_img[3], VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_CUBE, VK_FORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1, 6,
                          VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT,
                          VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT)) return false;
        VkClearColorValue zero_col{};
        for (int i = 0; i < 4; i++) {
            barrier(null_img[i], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkImageSubresourceRange rng{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, null_img[i].layers};
            v.CmdClearColorImage(cmd[frame], null_img[i].img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &zero_col, 1, &rng);
            barrier(null_img[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }

        for (uint32_t i = 0; i < NTEX; i++) default_set0.views[i] = null_img[1].view;
        for (uint32_t i = 0; i < 16; i++) default_set0.smp_frag[i] = nearest_sampler;
        for (uint32_t i = 0; i < 4; i++) default_set0.smp_vtx[i] = nearest_sampler;
        cur_render_scale = uint32_t(std::max(1, platform::settings::get(platform::settings::kRenderScale)));
        cur_aniso_idx = uint32_t(std::clamp(platform::settings::get(platform::settings::kTextureFilter), 0, 2));
        reset();

        start_compile_workers();
        return true;
    }

    bool create_layouts() {
        // Set 0: b0..b2 (0..2 DYNAMIC UBO), t0..t19 (10..29), s0..s35 (40..75)
        std::vector<VkDescriptorSetLayoutBinding> b0;
        for (uint32_t i = 0; i < 3; i++)
            b0.push_back({shaderc::kBaseBuffer + i, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_ALL_GRAPHICS, nullptr});
        for (uint32_t i = 0; i < 20; i++)
            b0.push_back({shaderc::kBaseTexture + i, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_ALL_GRAPHICS, nullptr});
        for (uint32_t i = 0; i < 36; i++)
            b0.push_back({shaderc::kBaseSampler + i, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_ALL_GRAPHICS, nullptr});
        VkDescriptorSetLayoutCreateInfo ci0{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, uint32_t(b0.size()), b0.data()};
        if (v.CreateDescriptorSetLayout(dev, &ci0, nullptr, &rsx_set0) != VK_SUCCESS) return false;

        // Set 1: vbuf ByteAddressBuffer (t0, space1 -> binding 10 DYNAMIC STORAGE_BUFFER)
        VkDescriptorSetLayoutBinding b1{shaderc::kBaseTexture + 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo ci1{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 1, &b1};
        if (v.CreateDescriptorSetLayout(dev, &ci1, nullptr, &rsx_set1) != VK_SUCCESS) return false;

        VkDescriptorSetLayout sets[2] = {rsx_set0, rsx_set1};
        VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 2, sets, 0, nullptr};
        if (v.CreatePipelineLayout(dev, &pl, nullptr, &rsx_layout) != VK_SUCCESS) return false;

        // Utility layout: b0 (0), t0 (10), t1 (11), s0 (40)
        VkDescriptorSetLayoutBinding ub[4] = {
            {shaderc::kBaseBuffer + 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_ALL_GRAPHICS, nullptr},
            {shaderc::kBaseTexture + 0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {shaderc::kBaseTexture + 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {shaderc::kBaseSampler + 0, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        };
        VkDescriptorSetLayoutCreateInfo uci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 4, ub};
        if (v.CreateDescriptorSetLayout(dev, &uci, nullptr, &util_set0) != VK_SUCCESS) return false;
        VkPipelineLayoutCreateInfo upl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &util_set0, 0, nullptr};
        if (v.CreatePipelineLayout(dev, &upl, nullptr, &util_layout) != VK_SUCCESS) return false;

        // Default linear, nearest, and shadow compare samplers
        VkSamplerCreateInfo sc{};
        sc.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sc.magFilter = VK_FILTER_LINEAR; sc.minFilter = VK_FILTER_LINEAR; sc.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        sc.addressModeU = sc.addressModeV = sc.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sc.maxLod = 1000.0f;
        v.CreateSampler(dev, &sc, nullptr, &linear_sampler);
        sc.magFilter = VK_FILTER_NEAREST; sc.minFilter = VK_FILTER_NEAREST; sc.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        v.CreateSampler(dev, &sc, nullptr, &nearest_sampler);
        VkSamplerCreateInfo shc{};
        shc.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        shc.magFilter = VK_FILTER_LINEAR; shc.minFilter = VK_FILTER_LINEAR;
        shc.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        shc.addressModeU = shc.addressModeV = shc.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        shc.compareEnable = VK_TRUE;
        shc.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
        v.CreateSampler(dev, &shc, nullptr, &shadow_cmp_sampler);
        return true;
    }

    bool reset_set0_pool() {
        if (rsx_set0_pool) defer_free_pool(rsx_set0_pool);
        rsx_set0_pool = 0;
        set0_cache.clear();
        last_set0_key = 0;
        last_set0_ds = 0;
        set0_cache_dirty = false;
        VkDescriptorPoolSize ps[3] = {
            {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 4096 * 3},
            {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 4096 * NTEX},
            {VK_DESCRIPTOR_TYPE_SAMPLER, 4096 * 36},
        };
        VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 4096, 3, ps};
        return v.CreateDescriptorPool(dev, &dp, nullptr, &rsx_set0_pool) == VK_SUCCESS;
    }

    bool create_static_descriptors() {
        VkDescriptorPoolSize ps[4] = {
            {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 2},
            {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, FRAMES},
            {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, FRAMES * 2},
            {VK_DESCRIPTOR_TYPE_SAMPLER, FRAMES},
        };
        VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, uint32_t(2 + FRAMES), 4, ps};
        if (v.CreateDescriptorPool(dev, &dp, nullptr, &static_desc_pool) != VK_SUCCESS) return false;
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, static_desc_pool, 1, &rsx_set1};
        if (v.AllocateDescriptorSets(dev, &ai, &set1_dyn) != VK_SUCCESS) return false;
        VkDescriptorBufferInfo bi{upload.buf, 0, kDynVbufRange};
        VkWriteDescriptorSet ws{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set1_dyn, shaderc::kBaseTexture, 0, 1,
                                VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, nullptr, &bi, nullptr};
        v.UpdateDescriptorSets(dev, 1, &ws, 0, nullptr);
        for (int i = 0; i < FRAMES; i++) {
            VkDescriptorSetAllocateInfo bai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, static_desc_pool, 1, &util_set0};
            if (v.AllocateDescriptorSets(dev, &bai, &blit_ds[i]) != VK_SUCCESS) return false;
            blit_ds_srv[i] = 0;
        }
        return reset_set0_pool();
    }

    VkPipeline make_util_pipe(const std::string& hlsl, const char* vs_entry, const char* ps_entry, VkFormat out_fmt,
                              bool premul_blend = false, VkPrimitiveTopology topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST) {
        std::vector<uint8_t> vs_spv, ps_spv;
        std::string err;
        if (!shaderc::compile_hlsl(hlsl, shaderc::kVertexShader, vs_entry, "util_vs", vs_spv, err, true, true)) {
            gowc::log("[vulkan] util VS compile failed: %s\n", err.c_str());
            return 0;
        }
        if (!shaderc::compile_hlsl(hlsl, shaderc::kFragmentShader, ps_entry, "util_ps", ps_spv, err, true, true)) {
            gowc::log("[vulkan] util PS compile failed: %s\n", err.c_str());
            return 0;
        }
        VkShaderModule vm = 0, pm = 0;
        VkShaderModuleCreateInfo vmi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, vs_spv.size(), reinterpret_cast<const uint32_t*>(vs_spv.data())};
        VkShaderModuleCreateInfo pmi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, ps_spv.size(), reinterpret_cast<const uint32_t*>(ps_spv.data())};
        v.CreateShaderModule(dev, &vmi, nullptr, &vm);
        v.CreateShaderModule(dev, &pmi, nullptr, &pm);

        VkPipelineShaderStageCreateInfo st[2]{};
        st[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vm, vs_entry, nullptr};
        st[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, pm, ps_entry, nullptr};
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, nullptr, 0, 0, nullptr, 0, nullptr};
        VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0, topo, VK_FALSE};
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, nullptr, 0, 1, nullptr, 1, nullptr};
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, nullptr, 0, VK_FALSE, VK_FALSE, VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_CLOCKWISE, VK_FALSE, 0, 0, 0, 1.0f};
        VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, nullptr, 0, VK_SAMPLE_COUNT_1_BIT, VK_FALSE, 0, nullptr, VK_FALSE, VK_FALSE};
        VkPipelineColorBlendAttachmentState ba{};
        ba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        if (premul_blend) {
            ba.blendEnable = VK_TRUE;
            ba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
            ba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            ba.colorBlendOp = VK_BLEND_OP_ADD;
            ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            ba.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, nullptr, 0, VK_FALSE, VK_LOGIC_OP_COPY, 1, &ba, {0, 0, 0, 0}};
        VkDynamicState ds_states[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 2, ds_states};
        VkPipelineRenderingCreateInfo pr{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, nullptr, 0, 1, &out_fmt, VK_FORMAT_UNDEFINED, VK_FORMAT_UNDEFINED};
        VkGraphicsPipelineCreateInfo gp{};
        gp.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        gp.pNext = &pr;
        gp.stageCount = 2; gp.pStages = st;
        gp.pVertexInputState = &vi; gp.pInputAssemblyState = &ia;
        gp.pViewportState = &vp; gp.pRasterizationState = &rs;
        gp.pMultisampleState = &ms; gp.pColorBlendState = &cb;
        gp.pDynamicState = &ds; gp.layout = util_layout;
        VkPipeline p = 0;
        VkResult r = v.CreateGraphicsPipelines(dev, pipe_cache, 1, &gp, nullptr, &p);
        v.DestroyShaderModule(dev, vm, nullptr);
        v.DestroyShaderModule(dev, pm, nullptr);
        if (r != VK_SUCCESS) { gowc::log("[vulkan] util pipeline creation failed (%d)\n", int(r)); return 0; }
        return p;
    }

    bool create_present_pipelines(VkFormat out_fmt) {
        if (present_pipe_fmt == out_fmt && blit_pso && fxaa_pso && ov_pso && icon_pso) return true;
        destroy_present_pipelines();
        static const char* kBlitSrc = R"(
Texture2D t0 : register(t0); SamplerState s0 : register(s0);
cbuffer C : register(b0) { float4 rect; };
struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };
V vs(uint id : SV_VertexID) {
    V v; float2 u = float2((id << 1) & 2, id & 2);
    v.uv = u;
    v.p = float4(rect.x + u.x * rect.z, rect.y - u.y * rect.w, 0, 1);
    return v;
}
float4 ps(V v) : SV_Target { return float4(t0.Sample(s0, v.uv).rgb, 1); }
float4 ps_ov(V v) : SV_Target { return t0.Sample(s0, v.uv); }
float luma(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }
float3 at(float2 uv) { return t0.SampleLevel(s0, uv, 0).rgb; }
float4 ps_fxaa(V v) : SV_Target {
    float2 size; t0.GetDimensions(size.x, size.y);
    const float2 px = 1.0 / size;
    const float2 uv = v.uv;
    const float3 m = at(uv);
    const float lm = luma(m);
    const float lnw = luma(at(uv + float2(-0.5, -0.5) * px)), lne = luma(at(uv + float2(0.5, -0.5) * px));
    const float lsw = luma(at(uv + float2(-0.5, 0.5) * px)), lse = luma(at(uv + float2(0.5, 0.5) * px));
    const float lo = min(lm, min(min(lnw, lne), min(lsw, lse)));
    const float hi = max(lm, max(max(lnw, lne), max(lsw, lse)));
    if (hi - lo < max(0.0625, hi * 0.125)) return float4(m, 1);
    float2 dir = float2(-((lnw + lne) - (lsw + lse)), (lnw + lsw) - (lne + lse));
    const float reduce = max((lnw + lne + lsw + lse) * (0.25 / 8.0), 1.0 / 128.0);
    dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + reduce), -8.0, 8.0) * px;
    const float3 a = 0.5 * (at(uv - dir / 6.0) + at(uv + dir / 6.0));
    const float3 b = 0.5 * a + 0.25 * (at(uv - dir * 0.5) + at(uv + dir * 0.5));
    const float lb = luma(b);
    return float4(lb < lo || lb > hi ? a : b, 1);
}
)";
        static const char* kIconSrc = R"(
Texture2D t0 : register(t0); SamplerState s0 : register(s0);
cbuffer Q : register(b0) { float4 dst; float4 src; float4 col; float4 misc; };
struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };
V vs(uint id : SV_VertexID) {
    V v;
    float2 u = float2(id & 1, id >> 1);
    v.p = float4(lerp(dst.x, dst.z, u.x), lerp(dst.y, dst.w, u.y), 0, 1);
    v.uv = lerp(src.xy, src.zw, u);
    return v;
}
float4 ps(V v) : SV_Target {
    if (misc.y > 0.5) return float4(0, 0, 0, col.a);
    const float s = misc.x;
    float4 c;
    if (abs(s - 1.0) < 0.001) {
        c = t0.Load(int3(int2(clamp(floor(v.uv), src.xy, src.zw - 1.0)), 0));
    } else if (s < 1.0) {
        float2 sz; t0.GetDimensions(sz.x, sz.y);
        c = t0.SampleLevel(s0, clamp(v.uv, src.xy + 0.5, src.zw - 0.5) / sz, 0);
    } else {
        const float2 a = max(v.uv - 0.5 * s, src.xy), b = min(v.uv + 0.5 * s, src.zw);
        const int2 i0 = int2(floor(a)), i1 = int2(ceil(b)) - 1;
        float4 acc = float4(0, 0, 0, 0);
        [loop] for (int y = i0.y; y <= i1.y; ++y) {
            const float wy = min(b.y, float(y) + 1.0) - max(a.y, float(y));
            [loop] for (int x = i0.x; x <= i1.x; ++x)
                acc += t0.Load(int3(x, y, 0)) * (wy * (min(b.x, float(x) + 1.0) - max(a.x, float(x))));
        }
        c = acc / (s * s);
    }
    c.rgb *= col.rgb;
    return c * col.a;
}
)";
        blit_pso = make_util_pipe(kBlitSrc, "vs", "ps", out_fmt);
        fxaa_pso = make_util_pipe(kBlitSrc, "vs", "ps_fxaa", out_fmt);
        ov_pso = make_util_pipe(kBlitSrc, "vs", "ps_ov", out_fmt, true);
        icon_pso = make_util_pipe(kIconSrc, "vs", "ps", out_fmt, true, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP);
        if (blit_pso && fxaa_pso && ov_pso && icon_pso) {
            present_pipe_fmt = out_fmt;
            return true;
        }
        return false;
    }

    bool create_utility_pipelines() {
        static const char* kZ2cSrc = R"(
Texture2D<float> z : register(t0); Texture2D<uint> st : register(t1);
float4 vs(uint id : SV_VertexID) : SV_Position { float2 u = float2((id << 1) & 2, id & 2); return float4(u * float2(2, -2) + float2(-1, 1), 0, 1); }
float4 ps(float4 p : SV_Position) : SV_Target {
    int3 c = int3(p.xy, 0);
    uint d = (uint)(saturate(z.Load(c)) * 16777215.0 + 0.5);
    return float4((d >> 8) & 255, d & 255, st.Load(c).r & 255, d >> 16) / 255.0;
}
)";
        static const char* kReintSrc = R"(
Texture2D<float4> t : register(t0);
float4 vs(uint id : SV_VertexID) : SV_Position { float2 u = float2((id << 1) & 2, id & 2); return float4(u * float2(2, -2) + float2(-1, 1), 0, 1); }
uint word(float4 p) {
    uint4 b = (uint4)round(saturate(t.Load(int3(p.xy, 0))) * 255.0);
    return b.a << 24 | b.r << 16 | b.g << 8 | b.b;
}
float4 ps_y16x16f(float4 p : SV_Position) : SV_Target { uint w = word(p); return float4(f16tof32(w), f16tof32(w >> 16), 0, 0); }
float4 ps_x32f(float4 p : SV_Position) : SV_Target { return float4(asfloat(word(p)), 0, 0, 0); }
)";
        z2c_pso = make_util_pipe(kZ2cSrc, "vs", "ps", VK_FORMAT_B8G8R8A8_UNORM);
        reint_pso[0] = make_util_pipe(kReintSrc, "vs", "ps_y16x16f", VK_FORMAT_R16G16_SFLOAT);
        reint_pso[1] = make_util_pipe(kReintSrc, "vs", "ps_x32f", VK_FORMAT_R32_SFLOAT);
        return z2c_pso && reint_pso[0] && reint_pso[1];
    }

    bool recreate_swapchain(uint32_t w, uint32_t h) {
        if (!windowed || !surface) return false;
        v.DeviceWaitIdle(dev);
        for (VkImageView iv : swap_views) v.DestroyImageView(dev, iv, nullptr);
        swap_views.clear();
        swap_imgs.clear();
        swap_layouts.clear();
        VkSwapchainKHR old_sc = swapchain;
        swapchain = 0;

        VkSurfaceCapabilitiesKHR caps{};
        if (v.GetPhysicalDeviceSurfaceCapabilitiesKHR(phys, surface, &caps) != VK_SUCCESS) {
            if (old_sc) v.DestroySwapchainKHR(dev, old_sc, nullptr);
            return false;
        }
        VkExtent2D ext = caps.currentExtent;
        if (ext.width == ~0u || ext.height == ~0u) {
            ext.width = std::clamp(w, caps.minImageExtent.width, caps.maxImageExtent.width);
            ext.height = std::clamp(h, caps.minImageExtent.height, caps.maxImageExtent.height);
        }
        if (!ext.width || !ext.height) {
            if (old_sc) v.DestroySwapchainKHR(dev, old_sc, nullptr);
            return false;   // minimized window
        }

        uint32_t nfmt = 0;
        v.GetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &nfmt, nullptr);
        std::vector<VkSurfaceFormatKHR> fmts(nfmt);
        if (nfmt) v.GetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &nfmt, fmts.data());
        VkSurfaceFormatKHR pick = nfmt ? fmts[0] : VkSurfaceFormatKHR{VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
        bool picked = false;
        for (auto& f : fmts) {
            if (f.format == VK_FORMAT_B8G8R8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { pick = f; picked = true; break; }
        }
        if (!picked) {
            for (auto& f : fmts) {
                if (f.format == VK_FORMAT_R8G8B8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { pick = f; break; }
            }
        }
        swap_fmt = pick.format;

        uint32_t npm = 0;
        v.GetPhysicalDeviceSurfacePresentModesKHR(phys, surface, &npm, nullptr);
        std::vector<VkPresentModeKHR> pms(npm);
        if (npm) v.GetPhysicalDeviceSurfacePresentModesKHR(phys, surface, &npm, pms.data());
        const bool vsync = platform::settings::get(platform::settings::kVSync) != 0;
        swap_vsync = vsync;
        VkPresentModeKHR pm = VK_PRESENT_MODE_FIFO_KHR;
        if (!vsync) {
            for (auto m : pms) if (m == VK_PRESENT_MODE_IMMEDIATE_KHR) { pm = m; break; }
            if (pm == VK_PRESENT_MODE_FIFO_KHR)
                for (auto m : pms) if (m == VK_PRESENT_MODE_MAILBOX_KHR) { pm = m; break; }
        }

        win_w = ext.width;
        win_h = ext.height;
        // Request 4 swapchain images (when supported) so AcquireNextImageKHR never stalls behind 3 in-flight frames
        uint32_t img_cnt = std::max<uint32_t>(FRAMES + 1, caps.minImageCount);
        if (caps.maxImageCount && img_cnt > caps.maxImageCount) img_cnt = caps.maxImageCount;

        VkFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        swap_can_readback = (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
        if (swap_can_readback) usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        if (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;

        VkFlags comp_alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        if (!(caps.supportedCompositeAlpha & comp_alpha)) {
            if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) comp_alpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
            else if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) comp_alpha = VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
            else if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR) comp_alpha = VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR;
        }

        VkSwapchainCreateInfoKHR sci{};
        sci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        sci.surface = surface;
        sci.minImageCount = img_cnt;
        sci.imageFormat = pick.format;
        sci.imageColorSpace = pick.colorSpace;
        sci.imageExtent = ext;
        sci.imageArrayLayers = 1;
        sci.imageUsage = usage;
        sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        sci.preTransform = caps.currentTransform ? caps.currentTransform : VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
        sci.compositeAlpha = comp_alpha;
        sci.presentMode = pm;
        sci.clipped = VK_TRUE;
        sci.oldSwapchain = old_sc;
        VkResult r = v.CreateSwapchainKHR(dev, &sci, nullptr, &swapchain);
        if (old_sc) v.DestroySwapchainKHR(dev, old_sc, nullptr);
        if (r != VK_SUCCESS) return false;

        uint32_t count = 0;
        v.GetSwapchainImagesKHR(dev, swapchain, &count, nullptr);
        swap_imgs.resize(count);
        swap_views.resize(count);
        swap_layouts.assign(count, VK_IMAGE_LAYOUT_UNDEFINED);
        v.GetSwapchainImagesKHR(dev, swapchain, &count, swap_imgs.data());
        for (uint32_t i = 0; i < count; i++) {
            VkImageViewCreateInfo vi{};
            vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            vi.image = swap_imgs[i];
            vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
            vi.format = swap_fmt;
            vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            v.CreateImageView(dev, &vi, nullptr, &swap_views[i]);
        }
        return create_present_pipelines(swap_fmt);
    }

    // ---------------------------------------------------------------- surfaces
    static VkFormat rsx_color_format(uint32_t f) {
        switch (f) {
        case 1: case 2: return VK_FORMAT_A1R5G5B5_UNORM_PACK16;
        case 3: return VK_FORMAT_R5G6B5_UNORM_PACK16;
        case 9: return VK_FORMAT_R8_UNORM;
        case 10: return VK_FORMAT_R8G8_UNORM;
        case 11: return VK_FORMAT_R16G16B16A16_SFLOAT;
        case 12: return VK_FORMAT_R32G32B32A32_SFLOAT;
        case 13: return VK_FORMAT_R32_SFLOAT;
        case 14: case 15: case 16: return VK_FORMAT_R8G8B8A8_UNORM;
        default: return VK_FORMAT_B8G8R8A8_UNORM;
        }
    }
    static uint32_t scaled(uint32_t n, float s) { return s == 1.0f ? n : uint32_t(std::ceil(double(n) * s - 0.01)); }
    bool origin_bottom() const { return (reg(M_SHADER_WINDOW) >> 12) & 1; }
    bool bound_color_has(const Surface* s) const { for (auto* c : bound_color) if (c == s) return true; return false; }

    Surface* containing_surface(uint32_t a, uint32_t* x, uint32_t* y) {
        for (auto& [k, s] : surfaces) {
            if (s.depth || a < s.addr || !s.pitch) continue;
            uint32_t off = a - s.addr, bpp = surface_bpp(s.rsx_fmt);
            if (off >= s.pitch * s.gh || (off % s.pitch) % bpp) continue;
            *x = (off % s.pitch) / bpp; *y = off / s.pitch;
            if (*x < s.gw) return &s;
        }
        return nullptr;
    }

    void release_surface(Surface& s) {
        for (auto& b : bound_color) if (b == &s) b = nullptr;
        if (bound_depth == &s) bound_depth = nullptr;
        defer_free_image(s.res, s.depth_srv, s.stencil_srv);
        s.depth_srv = s.stencil_srv = 0;
        defer_free_image(s.as_color);
        defer_free_image(s.fb_copy);
        for (auto& r : s.reint) {
            defer_free_image(r.res, r.srv);
            r.srv = 0;
        }
    }

    void rebuild_surf_flat() {
        surf_flat.clear();
        surf_addr_min = ~0u;
        surf_addr_max = 0;
        for (auto& [k, s] : surfaces) {
            surf_flat.push_back({k.first, k.second, &s});
            if (k.first < surf_addr_min) surf_addr_min = k.first;
            if (k.first > surf_addr_max) surf_addr_max = k.first;
        }
        surfaces_gen++;
    }

    Surface* find_surface_fast(uint32_t addr, bool depth_pref) const {
        if (addr < surf_addr_min || addr > surf_addr_max) return nullptr;
        Surface* alt = nullptr;
        for (const auto& sf : surf_flat) {
            if (sf.addr != addr) continue;
            if (sf.depth == depth_pref) return sf.s;
            alt = sf.s;
        }
        return alt;
    }

    Surface* get_surface(uint32_t addr, uint32_t pitch, uint32_t fmt, bool depth, uint32_t gw, uint32_t gh, float scale = 1.0f) {
        const uint32_t setting = cur_render_scale;
        const uint32_t w = scaled(gw, scale), h = scaled(gh, scale);
        auto key = std::make_pair(addr, depth);
        auto it = surfaces.find(key);
        if (it != surfaces.end()) {
            Surface& s = it->second;
            if (s.rsx_fmt == fmt && s.scale >= scale && s.made_at == setting && s.w >= w && s.h >= h) {
                s.pitch = pitch;
                return &s;
            }
            end_rendering();
            release_surface(s);
            surfaces.erase(it);
        }
        Surface s;
        s.addr = addr; s.pitch = pitch; s.w = std::max(w, 1u); s.h = std::max(h, 1u);
        s.rsx_fmt = fmt; s.depth = depth; s.scale = scale; s.made_at = setting;
        s.gw = gw; s.gh = gh;
        if (depth) {
            const bool z16 = (fmt & 0xff) == 1;
            const VkFormat df = z16 ? fmt_d16 : fmt_d24s8;
            s.has_stencil = !z16;
            const VkFlags asp = z16 ? VK_IMAGE_ASPECT_DEPTH_BIT : (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);
            create_image(s.res, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, df, s.w, s.h, 1, 1, 1,
                         VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                         VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, asp);
            // Depth-only view for shader sampling
            VkImageViewCreateInfo dvi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, nullptr, 0, s.res.img, VK_IMAGE_VIEW_TYPE_2D, df,
                                      {VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R},
                                      {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1}};
            v.CreateImageView(dev, &dvi, nullptr, &s.depth_srv);
            if (s.has_stencil) {
                VkImageViewCreateInfo svi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, nullptr, 0, s.res.img, VK_IMAGE_VIEW_TYPE_2D, df,
                                          {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY},
                                          {VK_IMAGE_ASPECT_STENCIL_BIT, 0, 1, 0, 1}};
                v.CreateImageView(dev, &svi, nullptr, &s.stencil_srv);
            }
            begin_cmd();
            barrier(s.res, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkClearDepthStencilValue cdv{1.0f, 0};
            VkImageSubresourceRange rng{asp, 0, 1, 0, 1};
            v.CmdClearDepthStencilImage(cmd[frame], s.res.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cdv, 1, &rng);
            barrier(s.res, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        } else {
            const VkFormat cf = rsx_color_format(fmt);
            create_image(s.res, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, cf, s.w, s.h, 1, 1, 1,
                         VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                         VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                         VK_IMAGE_ASPECT_COLOR_BIT);
            begin_cmd();
            barrier(s.res, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkClearColorValue zero{};
            VkImageSubresourceRange rng{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            v.CmdClearColorImage(cmd[frame], s.res.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &zero, 1, &rng);
            barrier(s.res, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        }
        gowc::log("[vulkan] surface %s %08x %ux%u fmt %x pitch %u\n", depth ? "depth" : "color", addr, s.w, s.h, fmt, pitch);
        Surface* res = &surfaces.emplace(key, std::move(s)).first->second;
        rebuild_surf_flat();
        return res;
    }

    bool bind_targets() {
        const uint32_t cur_rs = cur_render_scale;
        if (!targets_dirty && targets_rs == cur_rs && bound_w && bound_h) return true;
        uint32_t target = reg(M_COLOR_TARGET);
        uint32_t fmtw = reg(M_SURFACE_FORMAT);
        uint32_t cfmt = fmtw & 0x1f, zfmt = (fmtw >> 5) & 7;
        uint32_t cw = reg(M_SURFACE_CLIP_H), ch = reg(M_SURFACE_CLIP_V);
        uint32_t w = (cw & 0xffff) + (cw >> 16), h = (ch & 0xffff) + (ch >> 16);
        if (w == 0 || h == 0) return false;
        uint32_t aa = (fmtw >> 12) & 0xf;
        uint32_t sx = (aa == 3 || aa == 4 || aa == 5) ? 2 : 1, sy = (aa == 4 || aa == 5) ? 2 : 1;
        const bool large = w >= 600 && h >= 300;
        const float rs = large ? float(cur_rs) : 1.0f;
        bound_lw = w; bound_lh = h; bound_sx = float(sx) * rs; bound_sy = float(sy) * rs; bound_rs = rs;
        const uint32_t gw = w * sx, gh = h * sy;
        w = scaled(gw, rs); h = scaled(gh, rs);
        static const uint32_t offs[4] = {M_COLOR_AOFFSET, M_COLOR_BOFFSET, M_COLOR_COFFSET, M_COLOR_DOFFSET};
        static const uint32_t pits[4] = {M_PITCH_A, M_PITCH_B, M_PITCH_C, M_PITCH_D};
        static const uint32_t dmas[4] = {M_DMA_COLOR_A, M_DMA_COLOR_B, M_DMA_COLOR_C, M_DMA_COLOR_D};
        uint32_t mask = target == 1 ? 1 : target == 2 ? 2 : target == 0x13 ? 3 : target == 0x17 ? 7 : target == 0x1f ? 15 : 0;
        Surface* col[4]{};
        uint32_t n = 0;
        for (int i = 0; i < 4; i++) {
            if (!((mask >> i) & 1)) continue;
            uint32_t a = dma_address(reg(dmas[i]), reg(offs[i]));
            if (!a) continue;
            col[i] = get_surface(a, reg(pits[i]), cfmt, false, gw, gh, rs);
            n = i + 1;
        }
        Surface* z = nullptr;
        if (zfmt) {
            uint32_t a = dma_address(reg(M_DMA_ZETA), reg(M_ZETA_OFFSET));
            if (a) z = get_surface(a, reg(M_PITCH_Z), 0x100 | zfmt, true, gw, gh, rs);
        }
        bool same = z == bound_depth && n == bound_count && w == bound_w && h == bound_h;
        for (int i = 0; i < 4 && same; i++) same = col[i] == bound_color[i];
        if (!same) {
            end_rendering();
            targets_gen++;
            pso_dirty = true;
            scissor_dirty = true;
        }
        for (int i = 0; i < 4; i++) bound_color[i] = col[i];
        bound_depth = z; bound_count = n; bound_w = w; bound_h = h;
        targets_dirty = false;
        targets_rs = cur_rs;
        return true;
    }

    // ---------------------------------------------------------------- utility passes
    void run_util_pass(GpuImage& dst, VkPipeline pipe, const float* cb4, VkImageView t0, VkImageView t1, VkSampler smp,
                       uint32_t dw, uint32_t dh, bool clear_black = false, const VkRect2D* sc_override = nullptr,
                       bool use_cached_blit = false) {
        end_rendering();
        begin_cmd();
        VkDescriptorSet ds = 0;
        if (pipe && t0) {
            if (use_cached_blit && blit_ds[frame]) {
                ds = blit_ds[frame];
                const uint64_t boff = zero_ubo_off + 4096 + uint64_t(frame) * 256;
                if (cb4 && std::memcmp(blit_ds_rect[frame], cb4, 16) != 0) {
                    std::memcpy(upload.ptr + boff, cb4, 16);
                    std::memcpy(blit_ds_rect[frame], cb4, 16);
                }
                if (blit_ds_srv[frame] != t0) {
                    if (cb4) { std::memcpy(upload.ptr + boff, cb4, 16); std::memcpy(blit_ds_rect[frame], cb4, 16); }
                    VkDescriptorBufferInfo bi{upload.buf, boff, 64};
                    VkDescriptorImageInfo ii0{0, t0, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                    VkDescriptorImageInfo ii1{0, null_img[1].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                    VkDescriptorImageInfo si{smp ? smp : linear_sampler, 0, VK_IMAGE_LAYOUT_UNDEFINED};
                    VkWriteDescriptorSet ws[4]{};
                    ws[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseBuffer + 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bi, nullptr};
                    ws[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseTexture + 0, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &ii0, nullptr, nullptr};
                    ws[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseTexture + 1, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &ii1, nullptr, nullptr};
                    ws[3] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseSampler + 0, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLER, &si, nullptr, nullptr};
                    v.UpdateDescriptorSets(dev, 4, ws, 0, nullptr);
                    blit_ds_srv[frame] = t0;
                }
            } else {
                if (upload_pos + 256 > ARENA) flush_and_wait();
                if (alloc_desc_set(util_set0, ds)) {
                    Alloc cba = upload_alloc(64, 256);
                    if (cb4) std::memcpy(cba.cpu, cb4, 16); else std::memset(cba.cpu, 0, 16);
                    VkDescriptorBufferInfo bi{upload.buf, cba.off, 64};
                    VkDescriptorImageInfo ii0{0, t0, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                    VkDescriptorImageInfo ii1{0, t1 ? t1 : null_img[1].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                    VkDescriptorImageInfo si{smp ? smp : linear_sampler, 0, VK_IMAGE_LAYOUT_UNDEFINED};
                    VkWriteDescriptorSet ws[4]{};
                    ws[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseBuffer + 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bi, nullptr};
                    ws[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseTexture + 0, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &ii0, nullptr, nullptr};
                    ws[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseTexture + 1, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &ii1, nullptr, nullptr};
                    ws[3] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseSampler + 0, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLER, &si, nullptr, nullptr};
                    v.UpdateDescriptorSets(dev, 4, ws, 0, nullptr);
                }
            }
        }
        barrier(dst, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo ca{};
        ca.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        ca.imageView = dst.view;
        ca.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        ca.loadOp = clear_black ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        ca.clearValue.color.float32[3] = 1.0f;
        VkRenderingInfo ri{};
        ri.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        ri.renderArea = {{0, 0}, {dw, dh}};
        ri.layerCount = 1;
        ri.colorAttachmentCount = 1;
        ri.pColorAttachments = &ca;
        v.CmdBeginRendering(cmd[frame], &ri);
        if (pipe && ds) {
            rec_valid = false;
            v.CmdBindPipeline(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
            v.CmdBindDescriptorSets(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, util_layout, 0, 1, &ds, 0, nullptr);
            // Negative viewport height keeps D3D12 NDC Y-up convention for all utility shaders too!
            VkViewport vp{0.0f, float(dh), float(dw), -float(dh), 0.0f, 1.0f};
            VkRect2D sc = sc_override ? *sc_override : VkRect2D{{0, 0}, {dw, dh}};
            v.CmdSetViewport(cmd[frame], 0, 1, &vp);
            v.CmdSetScissor(cmd[frame], 0, 1, &sc);
            v.CmdDraw(cmd[frame], 3, 1, 0, 0);
        }
        v.CmdEndRendering(cmd[frame]);
    }

    VkImageView depth_as_color(Surface& s) {
        if (!s.as_color.img) {
            create_image(s.as_color, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_B8G8R8A8_UNORM, s.w, s.h, 1, 1, 1,
                         VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
        }
        if (s.as_color_serial != s.last_write) {
            barrier(s.res, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            run_util_pass(s.as_color, z2c_pso, nullptr, s.depth_srv, s.stencil_srv, nearest_sampler, s.w, s.h);
            s.as_color_serial = s.last_write;
        }
        barrier(s.as_color, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        return s.as_color.view;
    }

    VkImageView reinterpret_surf(Surface& s, int mode) {
        static constexpr VkFormat REINT_FMT[2] = {VK_FORMAT_R16G16_SFLOAT, VK_FORMAT_R32_SFLOAT};
        static constexpr uint32_t REINT_MAP[2] = {0 | (1u << 3) | (0u << 6) | (1u << 9) | (1u << 12), 1u << 12};
        Surface::Reinterp& r = s.reint[mode];
        if (!r.res.img) {
            create_image(r.res, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, REINT_FMT[mode], s.w, s.h, 1, 1, 1,
                         VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
            VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, nullptr, 0, r.res.img, VK_IMAGE_VIEW_TYPE_2D, REINT_FMT[mode],
                                     d3d_mapping_to_vk(REINT_MAP[mode]), {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
            v.CreateImageView(dev, &vi, nullptr, &r.srv);
        }
        if (r.serial != s.last_write) {
            barrier(s.res, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            run_util_pass(r.res, reint_pso[mode], nullptr, s.res.view, 0, nearest_sampler, s.w, s.h);
            r.serial = s.last_write;
        }
        barrier(r.res, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        return r.srv;
    }

    VkImageView feedback_copy(Surface& s) {
        end_rendering();
        if (!s.fb_copy.img) {
            create_image(s.fb_copy, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, s.res.fmt, s.w, s.h, 1, 1, 1,
                         VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
        }
        VkImageLayout back = s.res.layout;
        barrier(s.res, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        barrier(s.fb_copy, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageCopy ic{};
        ic.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        ic.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        ic.extent = {s.w, s.h, 1};
        v.CmdCopyImage(cmd[frame], s.res.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       s.fb_copy.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &ic);
        barrier(s.fb_copy, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        barrier(s.res, back == VK_IMAGE_LAYOUT_UNDEFINED ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : back);
        return s.fb_copy.view;
    }

    // ---------------------------------------------------------------- clear
    void clear(uint32_t mask) {
        if (!bind_targets()) return;
        st_clears++;
        uint32_t rh = reg(M_CLEAR_RECT_H), rv = reg(M_CLEAR_RECT_V);
        int32_t x0 = int32_t(rh & 0xffff), y0 = int32_t(rv & 0xffff);
        int32_t x1 = x0 + int32_t(rh >> 16), y1 = y0 + int32_t(rv >> 16);
        x0 = int32_t(std::lround(x0 * bound_sx)); x1 = int32_t(std::lround(x1 * bound_sx));
        y0 = int32_t(std::lround(y0 * bound_sy)); y1 = int32_t(std::lround(y1 * bound_sy));
        if (x1 <= x0 || y1 <= y0) { x0 = 0; y0 = 0; x1 = int32_t(bound_w); y1 = int32_t(bound_h); }
        if (origin_bottom()) { int32_t t = y0; y0 = int32_t(bound_h) - y1; y1 = int32_t(bound_h) - t; }
        x0 = std::clamp(x0, 0, int32_t(bound_w)); x1 = std::clamp(x1, x0, int32_t(bound_w));
        y0 = std::clamp(y0, 0, int32_t(bound_h)); y1 = std::clamp(y1, y0, int32_t(bound_h));
        if (x1 <= x0 || y1 <= y0) return;

        VkClearAttachment atts[5]{};
        uint32_t natts = 0;
        if (mask & 0xf0) {
            uint32_t c = reg(M_COLOR_CLEAR);
            float col[4] = {((c >> 16) & 0xff) / 255.0f, ((c >> 8) & 0xff) / 255.0f, (c & 0xff) / 255.0f, (c >> 24) / 255.0f};
            for (uint32_t i = 0; i < bound_count; i++) {
                if (!bound_color[i]) continue;
                atts[natts].aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                atts[natts].colorAttachment = i;
                std::memcpy(atts[natts].clearValue.color.float32, col, 16);
                natts++;
                bound_color[i]->last_write = ++draw_serial;
            }
        }
        if ((mask & 3) && bound_depth) {
            uint32_t val = reg(M_ZSTENCIL_CLEAR);
            bool z16 = (bound_depth->rsx_fmt & 0xff) == 1;
            float zd = z16 ? (val & 0xffff) / 65535.0f : (val >> 8) / 16777215.0f;
            VkFlags asp = 0;
            if (mask & 1) asp |= VK_IMAGE_ASPECT_DEPTH_BIT;
            if ((mask & 2) && bound_depth->has_stencil) asp |= VK_IMAGE_ASPECT_STENCIL_BIT;
            if (asp) {
                atts[natts].aspectMask = asp;
                atts[natts].clearValue.depthStencil = {zd, val & 0xff};
                natts++;
                bound_depth->last_write = ++draw_serial;
            }
        }
        if (!natts) return;
        begin_rendering_targets();
        VkClearRect cr{{{x0, y0}, {uint32_t(x1 - x0), uint32_t(y1 - y0)}}, 0, 1};
        v.CmdClearAttachments(cmd[frame], natts, atts, 1, &cr);
    }

    // ---------------------------------------------------------------- shaders
    void compile_worker() {
        SetThreadDescription(GetCurrentThread(), L"vk shaderc");
        for (;;) {
            CompileJob j;
            {
                std::unique_lock lk(cj_mx);
                cj_cv.wait(lk, [&] { return !cj_queue.empty(); });
                j = std::move(cj_queue.front());
                cj_queue.pop_front();
            }
            CompileDone d;
            d.hash = j.hash;
            d.vertex = j.vertex;
            d.ok = shaderc::compile_hlsl(j.hlsl, j.vertex ? shaderc::kVertexShader : shaderc::kFragmentShader,
                                         "main", j.name.c_str(), d.spv, d.err, true, true);
            if (d.ok) {
                std::ofstream out(j.path, std::ios::binary);
                if (out) out.write(reinterpret_cast<const char*>(d.spv.data()), std::streamsize(d.spv.size()));
            }
            std::lock_guard lk(cj_mx);
            cj_done.push_back(std::move(d));
            cj_has_done.store(true, std::memory_order_release);
        }
    }

    void start_compile_workers() {
        cj_async = !std::getenv("GOWC_SYNC_SHADERS");
        if (!cj_async) return;
        const unsigned n = std::clamp(std::thread::hardware_concurrency() / 2, 2u, 6u);
        for (unsigned i = 0; i < n; ++i) std::thread([this] { compile_worker(); }).detach();
        gowc::log("[vulkan] %u shaderc HLSL->SPIR-V worker threads\n", n);
    }

    VkShaderModule make_module(const std::vector<uint8_t>& spv) {
        if (spv.size() < 4 || (spv.size() & 3)) return 0;
        VkShaderModule m = 0;
        VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, spv.size(), reinterpret_cast<const uint32_t*>(spv.data())};
        if (v.CreateShaderModule(dev, &ci, nullptr, &m) != VK_SUCCESS) return 0;
        return m;
    }

    void compile_drain() {
        if (!cj_has_done.load(std::memory_order_acquire)) return;
        std::vector<CompileDone> done;
        {
            std::lock_guard lk(cj_mx);
            done.swap(cj_done);
            cj_has_done.store(false, std::memory_order_relaxed);
        }
        for (auto& d : done) {
            cj_pending.erase(d.hash);
            if (d.ok) {
                ShaderEntry e;
                e.spv = std::move(d.spv);
                e.mod = make_module(e.spv);
                if (e.mod) (d.vertex ? vs_cache : ps_cache).emplace(d.hash, std::move(e));
                else failed_shaders.insert(d.hash);
            } else {
                gowc::log("[vulkan] shaderc failed (%s): %s\n", d.vertex ? "vs" : "ps", d.err.c_str());
                failed_shaders.insert(d.hash);
            }
        }
    }

    const ShaderEntry* compile_shader(std::unordered_map<uint64_t, ShaderEntry>& cache, const std::string& hlsl,
                                      bool vertex, uint64_t& text_hash, bool* pending) {
        const char* tag = vertex ? "vs_spv" : "ps_spv";
        text_hash = fnv(hlsl.data(), hlsl.size(), fnv(tag, std::strlen(tag)));
        auto it = cache.find(text_hash);
        if (it != cache.end()) return &it->second;
        if (failed_shaders.count(text_hash)) return nullptr;
        if (pending && cj_pending.count(text_hash)) { *pending = true; return nullptr; }

        char name[64];
        std::snprintf(name, sizeof name, "%016llx.%s", (unsigned long long)text_hash, tag);
        fs::path p = cache_dir / name;
        ShaderEntry e;
        {
            std::ifstream in(p, std::ios::binary);
            if (in) e.spv.assign(std::istreambuf_iterator<char>(in), {});
        }
        if (e.spv.empty()) {
            st_compiles++;
            if (pending && cj_async) {
                cj_pending.insert(text_hash);
                {
                    std::lock_guard lk(cj_mx);
                    cj_queue.push_back({text_hash, hlsl, vertex, name, p});
                }
                cj_cv.notify_one();
                *pending = true;
                return nullptr;
            }
            std::string err;
            if (!shaderc::compile_hlsl(hlsl, vertex ? shaderc::kVertexShader : shaderc::kFragmentShader,
                                       "main", name, e.spv, err, true, true)) {
                gowc::log("[vulkan] shaderc compile failed (%s): %s\n", tag, err.c_str());
                failed_shaders.insert(text_hash);
                return nullptr;
            }
            std::ofstream out(p, std::ios::binary);
            if (out) out.write(reinterpret_cast<const char*>(e.spv.data()), std::streamsize(e.spv.size()));
        }
        e.mod = make_module(e.spv);
        if (!e.mod) { failed_shaders.insert(text_hash); return nullptr; }
        return &cache.emplace(text_hash, std::move(e)).first->second;
    }

    // ---------------------------------------------------------------- fixed-function translators
    static VkBlendFactor blend_factor(uint32_t f, bool alpha) {
        switch (f) {
        case 0: return VK_BLEND_FACTOR_ZERO;
        case 1: return VK_BLEND_FACTOR_ONE;
        case 0x300: return alpha ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_SRC_COLOR;
        case 0x301: return alpha ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
        case 0x302: return VK_BLEND_FACTOR_SRC_ALPHA;
        case 0x303: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        case 0x304: return VK_BLEND_FACTOR_DST_ALPHA;
        case 0x305: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
        case 0x306: return alpha ? VK_BLEND_FACTOR_DST_ALPHA : VK_BLEND_FACTOR_DST_COLOR;
        case 0x307: return alpha ? VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA : VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
        case 0x308: return VK_BLEND_FACTOR_SRC_ALPHA_SATURATE;
        case 0x8001: return alpha ? VK_BLEND_FACTOR_CONSTANT_ALPHA : VK_BLEND_FACTOR_CONSTANT_COLOR;
        case 0x8002: return alpha ? VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA : VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR;
        case 0x8003: return VK_BLEND_FACTOR_CONSTANT_ALPHA;
        case 0x8004: return VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA;
        }
        return VK_BLEND_FACTOR_ONE;
    }
    static VkBlendOp blend_op(uint32_t e) {
        switch (e) {
        case 0x8007: return VK_BLEND_OP_MIN;
        case 0x8008: return VK_BLEND_OP_MAX;
        case 0x800A: return VK_BLEND_OP_SUBTRACT;
        case 0x800B: case 0xF005: return VK_BLEND_OP_REVERSE_SUBTRACT;
        }
        return VK_BLEND_OP_ADD;
    }
    static VkCompareOp cmp_op(uint32_t f) {
        switch (f & 0xf) {
        case 0: return VK_COMPARE_OP_NEVER;
        case 1: return VK_COMPARE_OP_LESS;
        case 2: return VK_COMPARE_OP_EQUAL;
        case 3: return VK_COMPARE_OP_LESS_OR_EQUAL;
        case 4: return VK_COMPARE_OP_GREATER;
        case 5: return VK_COMPARE_OP_NOT_EQUAL;
        case 6: return VK_COMPARE_OP_GREATER_OR_EQUAL;
        }
        return VK_COMPARE_OP_ALWAYS;
    }
    static VkStencilOp stencil_op(uint32_t o) {
        switch (o) {
        case 0: return VK_STENCIL_OP_ZERO;
        case 0x1E01: return VK_STENCIL_OP_REPLACE;
        case 0x1E02: return VK_STENCIL_OP_INCREMENT_AND_CLAMP;
        case 0x1E03: return VK_STENCIL_OP_DECREMENT_AND_CLAMP;
        case 0x150A: return VK_STENCIL_OP_INVERT;
        case 0x8507: return VK_STENCIL_OP_INCREMENT_AND_WRAP;
        case 0x8508: return VK_STENCIL_OP_DECREMENT_AND_WRAP;
        }
        return VK_STENCIL_OP_KEEP;
    }

    // ---------------------------------------------------------------- textures & samplers
    bool texture_unchanged(Texture& tx, uint32_t size) {
        if (!g_tex_hash) return true;
        if (tx.checked_frame == frame_serial) {
            if (tx.checked_copy == g_copy_serial) return true;
            if (!copy_overlaps(tx.checked_copy, tx.desc.addr, size)) {
                tx.checked_copy = g_copy_serial;
                return true;
            }
        }
        tx.checked_frame = frame_serial;
        tx.checked_copy = g_copy_serial;
        return fast_hash(mem(tx.desc.addr), size) == tx.content;
    }

    VkImageView texture_view(uint32_t unit, uint32_t& dim_out, uint32_t& out_addr, uint32_t& out_size, bool& out_is_surface) {
        out_addr = 0; out_size = 0; out_is_surface = false;
        uint32_t b = M_TEXTURE + 0x20 * unit;
        uint32_t off = reg(b), fmt = reg(b + 4), rect = reg(b + 0x18), c3 = reg(M_TEXTURE_CONTROL3 + 4 * unit);
        TexDesc t{};
        std::memset(&t, 0, sizeof t);
        uint32_t loc = (fmt & 3) - 1;
        t.addr = offset_to_ea(off, loc);
        t.cube = (fmt >> 2) & 1;
        t.dim = (fmt >> 4) & 0xf;
        uint32_t code = (fmt >> 8) & 0xff;
        t.linear = code & 0x20; t.unnorm = code & 0x40; t.format = code & ~0x60u;
        t.mips = std::max(1u, (fmt >> 16) & 0xffff);
        t.w = std::max(1u, rect >> 16); t.h = std::max(1u, rect & 0xffff);
        t.d = std::max(1u, c3 >> 20); t.pitch = c3 & 0xfffff;
        if (t.dim == 1) t.h = 1;
        dim_out = t.cube ? 4 : t.dim;
        auto null_for = [&](uint32_t d) { return null_img[d == 1 ? 0 : d == 3 ? 2 : d == 4 ? 3 : 1].view; };
        if (!t.addr) return null_for(dim_out);

        bool depth_tex = is_depth_format(t.format);
        Surface* sp = (!t.cube && t.dim == 2) ? find_surface_fast(t.addr, depth_tex) : nullptr;
        if (sp) {
            Surface& s = *sp;
            out_is_surface = true;
            bool bound = false, bound_as_color = false;
            for (uint32_t i = 0; i < bound_count; i++) if (bound_color[i] == &s) bound = bound_as_color = true;
            if (bound_depth == &s) bound = true;
            if (bound_as_color && !s.depth) return feedback_copy(s);
            if (!bound) {
                if (s.depth && !depth_tex && (s.rsx_fmt & 0xff) == 2 && (t.format == 0x85 || t.format == 0x9E))
                    return depth_as_color(s);
                if (!s.depth && s.res.fmt == VK_FORMAT_B8G8R8A8_UNORM && (t.format == 0x9F || t.format == 0x9C))
                    return reinterpret_surf(s, t.format == 0x9F ? 0 : 1);
                barrier(s.res, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                return s.depth ? s.depth_srv : s.res.view;
            }
        }

        uint64_t key = fnv(&t, sizeof t);
        auto tit = textures.find(key);
        if (tit != textures.end() && tit->second.res.img && tit->second.mem_size &&
            texture_unchanged(tit->second, tit->second.mem_size)) {
            tit->second.last_use = frame_serial;
            out_addr = t.addr;
            out_size = tit->second.mem_size;
            return tit->second.res.view;
        }
        Texture& tx = (tit != textures.end()) ? tit->second : textures[key];
        uint32_t size = texture_memory_size(t);
        out_addr = t.addr;
        out_size = size;
        if (tx.res.img && tx.mem_size == size && texture_unchanged(tx, size)) {
            tx.last_use = frame_serial;
            return tx.res.view;
        }
        DecodedTex dt;
        st_tex++;
        if (!decode_texture(t, dt)) return null_for(dim_out);
        VkFormat vf = dxgi_to_vk(dt.fmt);
        const bool is_bc = (vf == VK_FORMAT_BC1_RGBA_UNORM_BLOCK || vf == VK_FORMAT_BC2_UNORM_BLOCK || vf == VK_FORMAT_BC3_UNORM_BLOCK);
        uint32_t img_w = is_bc ? ((dt.w + 3) & ~3u) : dt.w;
        uint32_t img_h = is_bc ? ((dt.h + 3) & ~3u) : dt.h;

        if (!tx.res.img || tx.res.fmt != vf || tx.res.w != img_w || tx.res.h != img_h ||
            tx.res.mips != dt.mips || tx.res.layers != dt.layers) {
            if (tx.res.img) defer_free_image(tx.res);
            VkImageType itype = t.dim == 3 ? VK_IMAGE_TYPE_3D : t.dim == 1 ? VK_IMAGE_TYPE_1D : VK_IMAGE_TYPE_2D;
            VkImageViewType ivtype = t.cube ? VK_IMAGE_VIEW_TYPE_CUBE : t.dim == 3 ? VK_IMAGE_VIEW_TYPE_3D : t.dim == 1 ? VK_IMAGE_VIEW_TYPE_1D : VK_IMAGE_VIEW_TYPE_2D;
            VkFlags iflags = t.cube ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
            if (!create_image(tx.res, itype, ivtype, vf, img_w, img_h, t.dim == 3 ? dt.d : 1, dt.mips, dt.layers,
                              VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                              VK_IMAGE_ASPECT_COLOR_BIT, iflags, d3d_mapping_to_vk(dt.map)))
                return null_for(dim_out);
        }

        end_rendering();
        begin_cmd();
        barrier(tx.res, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        // Upload all subresources (layer-major, then mip, matching decode_texture())
        uint32_t sub_idx = 0;
        for (uint32_t layer = 0; layer < dt.layers; layer++) {
            for (uint32_t mip = 0; mip < dt.mips; mip++, sub_idx++) {
                if (sub_idx >= dt.sub.size()) break;
                uint32_t mw = std::max(1u, img_w >> mip);
                uint32_t mh = std::max(1u, img_h >> mip);
                uint32_t md = t.dim == 3 ? std::max(1u, dt.d >> mip) : 1;
                if (is_bc) { mw = std::max(4u, (mw + 3) & ~3u); mh = std::max(4u, (mh + 3) & ~3u); }
                const auto& bytes = dt.sub[sub_idx];
                if (bytes.empty()) continue;
                Alloc a = upload_alloc(bytes.size(), 16);
                std::memcpy(a.cpu, bytes.data(), bytes.size());
                VkBufferImageCopy bic{};
                bic.bufferOffset = a.off;
                bic.bufferRowLength = 0;
                bic.bufferImageHeight = 0;
                bic.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, layer, 1};
                bic.imageOffset = {0, 0, 0};
                bic.imageExtent = {mw, mh, md};
                v.CmdCopyBufferToImage(cmd[frame], upload.buf, tx.res.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bic);
            }
        }
        barrier(tx.res, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        tx.desc = t; tx.mem_size = size; tx.last_use = frame_serial;
        tx.content = g_tex_hash ? fast_hash(mem(t.addr), size) : 0;
        tx.checked_frame = frame_serial; tx.checked_copy = g_copy_serial;
        return tx.res.view;
    }

    VkSampler get_sampler(const VkSamplerCreateInfo& ci) {
        uint64_t key = fnv(&ci, sizeof ci);
        auto it = samplers.find(key);
        if (it != samplers.end()) return it->second;
        VkSampler s = 0;
        if (v.CreateSampler(dev, &ci, nullptr, &s) != VK_SUCCESS) return linear_sampler;
        samplers[key] = s;
        return s;
    }

    VkSampler build_sampler(uint32_t unit, bool shadow_cmp) {
        if (shadow_cmp) return shadow_cmp_sampler;
        uint32_t b = M_TEXTURE + 0x20 * unit;
        uint32_t addr = reg(b + 8), c0 = reg(b + 0xC), filt = reg(b + 0x14), border = reg(b + 0x1C), fmt = reg(b + 4);
        const uint32_t pc_aniso_idx = cur_aniso_idx;
        const uint32_t mips_flag = (((fmt >> 16) & 0xffff) > 1) ? 1u : 0u;
        const uint32_t rkey[5] = {addr & 0x000f0f0fu, c0 & 0x7ffff070u, filt & 0x07071fffu,
                                  (border & 0xff800000u) | (pc_aniso_idx << 2) | mips_flag, 0x5A17u};
        const uint64_t rk = fnv(rkey, sizeof rkey);
        auto rit = reg_samplers.find(rk);
        if (rit != reg_samplers.end()) return rit->second;
        auto wrap = [](uint32_t w) {
            switch (w) {
            case 1: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
            case 2: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
            case 4: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
            case 6: case 7: case 8: return VK_SAMPLER_ADDRESS_MODE_MIRROR_CLAMP_TO_EDGE;
            }
            return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        };
        VkSamplerCreateInfo s{};
        s.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        s.addressModeU = wrap(addr & 0xf);
        s.addressModeV = wrap((addr >> 8) & 0xf);
        s.addressModeW = wrap((addr >> 16) & 0xf);
        uint32_t minf = (filt >> 16) & 7, magf = (filt >> 24) & 7;
        bool min_lin = minf == 2 || minf == 4 || minf == 6, mag_lin = magf == 2;
        bool mip = minf >= 3 && minf <= 6, mip_lin = minf == 5 || minf == 6;
        s.minFilter = min_lin ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
        s.magFilter = mag_lin ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
        s.mipmapMode = mip_lin ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
        uint32_t aniso_code = (c0 >> 4) & 7;
        static const float aniso_tbl[8] = {1, 2, 4, 6, 8, 10, 12, 16};
        static const float pc_aniso[3] = {0, 8, 16};
        const float pc = pc_aniso[pc_aniso_idx];
        float ma = aniso_tbl[aniso_code];
        if (pc > ma && min_lin && mag_lin && mip) ma = pc;
        if (ma > 1.0f && min_lin && mag_lin && dev_feats.samplerAnisotropy) {
            s.anisotropyEnable = VK_TRUE;
            s.maxAnisotropy = ma;
        }
        int32_t bias = int32_t(filt << 19) >> 19;
        s.mipLodBias = std::clamp(bias / 256.0f, -15.0f, 15.0f);
        s.minLod = ((c0 >> 19) & 0xfff) / 256.0f;
        s.maxLod = mip ? ((c0 >> 7) & 0xfff) / 256.0f : s.minLod;
        if (!mips_flag) s.maxLod = s.minLod = 0.0f;
        if (s.maxLod < s.minLod) s.maxLod = s.minLod;
        uint8_t ba = uint8_t(border >> 24), br = uint8_t((border >> 16) & 0xff);
        s.borderColor = ba < 128 ? VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK :
                        br >= 128 ? VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE : VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
        VkSampler res = get_sampler(s);
        reg_samplers[rk] = res;
        return res;
    }

    // ---------------------------------------------------------------- geometry helpers
    void gather_indices(uint32_t ia, bool i16, bool restart_on, uint32_t restart) {
        size_t total = 0;
        for (auto& r : ranges) total += r.count;
        idx.resize(total);
        uint32_t* o = idx.data();
        uint32_t rs = restart_on ? restart : 0xFFFFFFFFu;
        for (auto& r : ranges) {
            if (i16) {
                const uint16_t* p = reinterpret_cast<const uint16_t*>(mem(ia + 2 * r.first));
                for (uint32_t k = 0; k < r.count; k++) { uint32_t val = __builtin_bswap16(p[k]); *o++ = val == rs ? 0xFFFFFFFFu : val; }
            } else {
                const uint32_t* p = reinterpret_cast<const uint32_t*>(mem(ia + 4 * r.first));
                for (uint32_t k = 0; k < r.count; k++) { uint32_t val = __builtin_bswap32(p[k]); *o++ = val == rs ? 0xFFFFFFFFu : val; }
            }
        }
    }

    static std::vector<uint32_t> to_list(const std::vector<uint32_t>& in, uint32_t p) {
        std::vector<uint32_t> out;
        size_t s = 0;
        for (size_t e = 0; e <= in.size(); e++) {
            if (e < in.size() && in[e] != 0xFFFFFFFFu) continue;
            size_t n = e - s;
            const uint32_t* vptr = in.data() + s;
            if (p == 3) { for (size_t k = 0; k < n; k++) { out.push_back(vptr[k]); out.push_back(vptr[(k + 1) % n]); } }
            else if (p == 7 || p == 10) { for (size_t k = 1; k + 1 < n; k++) { out.push_back(vptr[0]); out.push_back(vptr[k]); out.push_back(vptr[k + 1]); } }
            else if (p == 8) { for (size_t k = 0; k + 3 < n; k += 4) { uint32_t a = vptr[k], b = vptr[k + 1], c = vptr[k + 2], d = vptr[k + 3]; out.insert(out.end(), {a, b, c, a, c, d}); } }
            else if (p == 9) { for (size_t k = 0; k + 3 < n; k += 2) { uint32_t a = vptr[k], b = vptr[k + 1], c = vptr[k + 2], d = vptr[k + 3]; out.insert(out.end(), {a, b, d, a, d, c}); } }
            else out.insert(out.end(), vptr, vptr + n);
            s = e + 1;
        }
        return out;
    }

    VkRect2D scissor_rect() const {
        uint32_t sh = reg(M_SCISSOR_H), sv = reg(M_SCISSOR_V), vh = reg(M_VIEWPORT_H), vv = reg(M_VIEWPORT_V);
        int x0 = std::max<int>(sh & 0xffff, vh & 0xffff), y0 = std::max<int>(sv & 0xffff, vv & 0xffff);
        int x1 = std::min<int>((sh & 0xffff) + (sh >> 16), (vh & 0xffff) + (vh >> 16));
        int y1 = std::min<int>((sv & 0xffff) + (sv >> 16), (vv & 0xffff) + (vv >> 16));
        if ((sh >> 16) == 0 && (sv >> 16) == 0) { x0 = vh & 0xffff; y0 = vv & 0xffff; x1 = x0 + (vh >> 16); y1 = y0 + (vv >> 16); }
        x0 = int(std::lround(x0 * bound_sx)); x1 = int(std::lround(x1 * bound_sx));
        y0 = int(std::lround(y0 * bound_sy)); y1 = int(std::lround(y1 * bound_sy));
        x0 = std::clamp(x0, 0, int(bound_w)); x1 = std::clamp(x1, 0, int(bound_w));
        y0 = std::clamp(y0, 0, int(bound_h)); y1 = std::clamp(y1, 0, int(bound_h));
        if (origin_bottom()) { int t = y0; y0 = int(bound_h) - y1; y1 = int(bound_h) - t; }
        x1 = std::max(x0, x1); y1 = std::max(y0, y1);
        return {{x0, y0}, {uint32_t(x1 - x0), uint32_t(y1 - y0)}};
    }

    // ---------------------------------------------------------------- draw
    struct PsoKey {
        uint64_t vs_hash, ps_hash;
        VkPrimitiveTopology topo;
        VkBool32 prim_restart;
        VkFlags cull;
        VkFrontFace front_face;
        VkBool32 depth_bias;
        VkBool32 depth_test, depth_write;
        VkCompareOp depth_cmp;
        VkBool32 stencil_test;
        VkStencilOpState st_front, st_back;
        uint32_t nrt;
        VkFormat rt_fmt[4];
        VkFormat ds_fmt;
        VkPipelineColorBlendAttachmentState blend[4];
    };

    VkPipeline get_pso(const PsoKey& pk, VkShaderModule vm, VkShaderModule pm) {
        uint64_t h = fnv(&pk, sizeof pk);
        auto it = psos.find(h);
        if (it != psos.end()) return it->second;
        if (pso_failed.count(h)) return 0;

        VkPipelineShaderStageCreateInfo st[2]{};
        st[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vm, "main", nullptr};
        st[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, pm, "main", nullptr};
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, nullptr, 0, 0, nullptr, 0, nullptr};
        VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0, pk.topo, pk.prim_restart};
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, nullptr, 0, 1, nullptr, 1, nullptr};
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, nullptr, 0,
            VK_FALSE, VK_FALSE, VK_POLYGON_MODE_FILL, pk.cull, pk.front_face, pk.depth_bias, 0.0f, 0.0f, 0.0f, 1.0f};
        VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, nullptr, 0, VK_SAMPLE_COUNT_1_BIT, VK_FALSE, 0, nullptr, VK_FALSE, VK_FALSE};
        VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, nullptr, 0,
            pk.depth_test, pk.depth_write, pk.depth_cmp, VK_FALSE, pk.stencil_test, pk.st_front, pk.st_back, 0.0f, 1.0f};
        VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, nullptr, 0,
            VK_FALSE, VK_LOGIC_OP_COPY, pk.nrt, pk.nrt ? pk.blend : nullptr, {0, 0, 0, 0}};
        VkDynamicState dyn_states[5] = {
            VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR,
            VK_DYNAMIC_STATE_BLEND_CONSTANTS, VK_DYNAMIC_STATE_STENCIL_REFERENCE, VK_DYNAMIC_STATE_DEPTH_BIAS
        };
        VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 5, dyn_states};
        VkFormat st_fmt = (pk.ds_fmt == VK_FORMAT_D24_UNORM_S8_UINT || pk.ds_fmt == VK_FORMAT_D32_SFLOAT_S8_UINT) ? pk.ds_fmt : VK_FORMAT_UNDEFINED;
        VkPipelineRenderingCreateInfo pr{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, nullptr, 0,
            pk.nrt, pk.nrt ? pk.rt_fmt : nullptr, pk.ds_fmt, st_fmt};

        VkGraphicsPipelineCreateInfo gp{};
        gp.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        gp.pNext = &pr;
        gp.stageCount = 2; gp.pStages = st;
        gp.pVertexInputState = &vi; gp.pInputAssemblyState = &ia;
        gp.pViewportState = &vp; gp.pRasterizationState = &rs;
        gp.pMultisampleState = &ms; gp.pDepthStencilState = &ds;
        gp.pColorBlendState = &cb; gp.pDynamicState = &dyn;
        gp.layout = rsx_layout;

        VkPipeline pipe = 0;
        VkResult r = v.CreateGraphicsPipelines(dev, pipe_cache, 1, &gp, nullptr, &pipe);
        if (r != VK_SUCCESS) {
            gowc::log("[vulkan] CreateGraphicsPipelines failed (%d) vs=%016llx ps=%016llx\n",
                      int(r), (unsigned long long)pk.vs_hash, (unsigned long long)pk.ps_hash);
            pso_failed.insert(h);
            return 0;
        }
        psos[h] = pipe;
        return pipe;
    }

    uint64_t phase_t = 0;
    int phase_k = -1;
    void phase_mark(int k) {
        uint64_t t = rsx_ticks();
        if (phase_k >= 0) g_rsx_times.phase[phase_k] += t - phase_t;
        phase_t = t;
        phase_k = k;
    }
    struct PhaseEnd { VulkanBackend* b; ~PhaseEnd() { b->phase_mark(-1); b->phase_k = -1; } };

    VkDescriptorSet get_or_create_set0(const Set0Key& sk) {
        if (set0_cache_dirty) {
            if (!reset_set0_pool()) return 0;
        }
        if (last_set0_ds && std::memcmp(&sk, &last_set0_raw, sizeof(Set0Key)) == 0)
            return last_set0_ds;
        const uint64_t key = fast_hash(&sk, sizeof(Set0Key));
        if (last_set0_ds && last_set0_key == key) {
            last_set0_raw = sk;
            return last_set0_ds;
        }
        auto it = set0_cache.find(key);
        if (it != set0_cache.end()) {
            last_set0_key = key;
            last_set0_ds = it->second;
            last_set0_raw = sk;
            return it->second;
        }
        VkDescriptorSet ds = 0;
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, rsx_set0_pool, 1, &rsx_set0};
        if (v.AllocateDescriptorSets(dev, &ai, &ds) != VK_SUCCESS) {
            if (!reset_set0_pool()) return 0;
            ai.descriptorPool = rsx_set0_pool;
            if (v.AllocateDescriptorSets(dev, &ai, &ds) != VK_SUCCESS) return 0;
        }
        VkDescriptorBufferInfo ubos[3] = {
            {upload.buf, 0, sizeof vconst},
            {upload.buf, 0, sizeof(DrawCB)},
            {upload.buf, 0, 4096},
        };
        VkDescriptorImageInfo img_infos[NTEX];
        for (uint32_t i = 0; i < NTEX; i++) img_infos[i] = {0, sk.views[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkDescriptorImageInfo smp_infos[36];
        for (uint32_t i = 0; i < 16; i++) smp_infos[i] = {sk.smp_frag[i], 0, VK_IMAGE_LAYOUT_UNDEFINED};
        for (uint32_t i = 0; i < 4; i++) smp_infos[16 + i] = {sk.smp_vtx[i], 0, VK_IMAGE_LAYOUT_UNDEFINED};
        for (uint32_t i = 0; i < 16; i++) smp_infos[20 + i] = {shadow_cmp_sampler, 0, VK_IMAGE_LAYOUT_UNDEFINED};
        VkWriteDescriptorSet ws[3]{};
        ws[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseBuffer, 0, 3, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, nullptr, ubos, nullptr};
        ws[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseTexture, 0, NTEX, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, img_infos, nullptr, nullptr};
        ws[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseSampler, 0, 36, VK_DESCRIPTOR_TYPE_SAMPLER, smp_infos, nullptr, nullptr};
        v.UpdateDescriptorSets(dev, 3, ws, 0, nullptr);
        set0_cache[key] = ds;
        last_set0_key = key;
        last_set0_ds = ds;
        last_set0_raw = sk;
        return ds;
    }

    void draw() {
        RsxTimer timer_(g_rsx_times.draw);
        PhaseEnd pe_{this};
        if (ranges.empty() && inline_words.empty() && inline_indices.empty()) return;
        if (!bind_targets()) { st_skipped++; return; }
        draw_serial++;
        st_draws++;

        phase_mark(0);
        // ---- programs
        compile_drain();
        bool waiting = false;
        const ShaderEntry* vsb = cur_vsb;
        uint64_t vs_text = cur_vs_text;
        if (vp_dirty || !vsb) {
            uint32_t start = reg(M_TRANSFORM_PROGRAM_START);
            uint64_t vph = hash_vp(vp_ucode, start);
            vsb = nullptr;
            vs_text = 0;
            auto vt = vp_text_hash.find(vph);
            if (vt != vp_text_hash.end()) {
                auto ci = vs_cache.find(vt->second);
                if (ci != vs_cache.end()) { vs_text = vt->second; vsb = &ci->second; }
                else if (cj_pending.count(vt->second)) { vs_text = vt->second; waiting = true; }
            }
            if (!vsb && !waiting) {
                VpProgram vp = translate_vp(vp_ucode, start);
                bool pend = false;
                vsb = compile_shader(vs_cache, vp.hlsl, true, vs_text, &pend);
                if (pend) waiting = true;
                else if (!vsb) return;
                vp_text_hash[vph] = vs_text;
            }
            if (vsb) { cur_vsb = vsb; cur_vs_text = vs_text; vp_dirty = false; }
        }

        uint32_t fp_addr = cur_fp_addr;
        const ShaderEntry* psb = nullptr;
        uint64_t ps_text = 0;
        const FpProgram* fpm_ptr = nullptr;
        if (!fp_dirty && cur_psb && cur_fpm && cur_fp_frame == frame_serial &&
            (cur_fp_copy == g_copy_serial || !copy_overlaps(cur_fp_copy, cur_fp_addr, cur_fp_size))) {
            cur_fp_copy = g_copy_serial;
            psb = cur_psb;
            ps_text = cur_ps_text;
            fpm_ptr = cur_fpm;
        } else {
            uint32_t sp = reg(M_SHADER_PROGRAM);
            fp_addr = offset_to_ea(sp & ~3u, (sp & 3) - 1);
            if (!fp_addr) return;
            FpKey fkey{};
            std::memcpy(fkey.tex_dim, cur_tex_dim, 16);
            fkey.ctrl = reg(M_SHADER_CONTROL) & 0xff4e;

            const uint64_t fpak = fnv(&fkey, sizeof fkey, uint64_t(fp_addr) * 0x9E3779B97F4A7C15ull);
            auto fac_it = fp_addr_cache.find(fpak);
            if (fac_it != fp_addr_cache.end() && fac_it->second.psb && fac_it->second.fpm) {
                FpAddrCache& fc_e = fac_it->second;
                bool ok_cached = false;
                if (fc_e.checked_frame == frame_serial) {
                    if (fc_e.checked_copy == g_copy_serial || !copy_overlaps(fc_e.checked_copy, fp_addr, fc_e.fp_size)) {
                        fc_e.checked_copy = g_copy_serial;
                        ok_cached = true;
                    }
                }
                if (!ok_cached && fc_e.fp_size > 0) {
                    if (fast_hash(mem(fp_addr), fc_e.fp_size) == fc_e.content) {
                        fc_e.checked_frame = frame_serial;
                        fc_e.checked_copy = g_copy_serial;
                        ok_cached = true;
                    }
                }
                if (ok_cached) {
                    psb = fc_e.psb;
                    ps_text = fc_e.ps_text;
                    fpm_ptr = fc_e.fpm;
                    cur_fp_addr = fp_addr; cur_fp_size = fc_e.fp_size;
                    cur_ps_text = ps_text; cur_psb = psb; cur_fpm = fpm_ptr;
                    cur_fp_frame = frame_serial; cur_fp_copy = g_copy_serial;
                    fp_dirty = false;
                }
            }
            if (!psb) {
                uint32_t fp_size = 0;
                uint64_t fph = hash_fp(mem(fp_addr), fkey, &fp_size, nullptr);
                auto ft = fp_text_hash.find(fph);
                if (ft != fp_text_hash.end()) {
                    auto ci = ps_cache.find(ft->second);
                    if (ci != ps_cache.end()) { ps_text = ft->second; psb = &ci->second; }
                    else if (cj_pending.count(ft->second)) { ps_text = ft->second; waiting = true; }
                }
                if (!psb && !waiting) {
                    FpProgram fp = translate_fp(mem(fp_addr), fkey);
                    bool pend = false;
                    psb = compile_shader(ps_cache, fp.hlsl, false, ps_text, &pend);
                    if (pend) waiting = true;
                    else if (!psb) return;
                    fp_text_hash[fph] = ps_text;
                    fp_meta[fph] = std::move(fp);
                }
                if (!waiting && psb) {
                    fpm_ptr = &fp_meta[fph];
                    fp_addr_cache[fpak] = FpAddrCache{
                        fph, ps_text, fp_size ? fast_hash(mem(fp_addr), fp_size) : 0ull,
                        frame_serial, g_copy_serial, fp_size, psb, fpm_ptr
                    };
                    cur_fp_addr = fp_addr; cur_fp_size = fp_size;
                    cur_ps_text = ps_text; cur_psb = psb; cur_fpm = fpm_ptr;
                    cur_fp_frame = frame_serial; cur_fp_copy = g_copy_serial;
                    fp_dirty = false;
                }
            }
        }
        if (waiting || !vsb || !psb || !fpm_ptr) { st_waiting++; return; }
        const FpProgram& fpm = *fpm_ptr;

        phase_mark(1);
        // ---- topology & indices
        VkPrimitiveTopology topo;
        bool convert = false;
        switch (prim) {
        case 1: topo = VK_PRIMITIVE_TOPOLOGY_POINT_LIST; break;
        case 2: topo = VK_PRIMITIVE_TOPOLOGY_LINE_LIST; break;
        case 3: topo = VK_PRIMITIVE_TOPOLOGY_LINE_LIST; convert = true; break;
        case 4: topo = VK_PRIMITIVE_TOPOLOGY_LINE_STRIP; break;
        case 5: topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; break;
        case 6: topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP; break;
        default: topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; convert = true; break;
        }

        idx.clear();
        bool use_index = indexed || !inline_indices.empty() || convert;
        bool restart_on = (reg(M_RESTART_INDEX_ENABLE) & 1) != 0;
        uint32_t restart = reg(M_RESTART_INDEX);
        bool idx_cached = false;
        uint64_t idx_geo_off = 0;
        uint32_t idx_count = 0, vmin = ~0u, vmax = 0, vcount = 0;
        if (indexed && !convert) {
            uint32_t dma = reg(M_INDEX_DMA);
            uint32_t ia = offset_to_ea(reg(M_INDEX_ADDRESS), dma & 0xf);
            uint32_t elem = ((dma >> 4) & 0xf) == 1 ? 2 : 4;
            const uint64_t seed_meta = (uint64_t(elem) << 32) | (restart_on ? restart : 0xFFFFFFFFu);
            bool single_range = (ranges.size() == 1);
            uint64_t akey = 0;
            uint32_t sr_addr = 0, sr_bytes = 0;
            if (single_range) {
                sr_addr = ia + elem * ranges[0].first;
                sr_bytes = ranges[0].count * elem;
                akey = (uint64_t(sr_addr) << 32) ^ uint64_t(sr_bytes) ^ (seed_meta * 0x9E3779B97F4A7C15ull);
                auto ait = idx_addr_cache.find(akey);
                if (ait != idx_addr_cache.end()) {
                    IdxAddrEntry& ae = ait->second;
                    bool ok_ae = false;
                    if (ae.checked_frame == frame_serial) {
                        if (ae.checked_copy == g_copy_serial || !copy_overlaps(ae.checked_copy, sr_addr, sr_bytes)) {
                            ae.checked_copy = g_copy_serial;
                            ok_ae = true;
                        }
                    }
                    if (!ok_ae && fast_hash(mem(sr_addr), sr_bytes, seed_meta) == ae.content_hash) {
                        ae.checked_frame = frame_serial;
                        ae.checked_copy = g_copy_serial;
                        ok_ae = true;
                    }
                    if (ok_ae) {
                        idx_cached = true; idx_geo_off = ae.geo_off; idx_count = ae.count;
                        vmin = ae.vmin; vmax = ae.vmax;
                        g_rsx_times.idx_hit++;
                        if (vmin == ~0u) return;
                    }
                }
            }
            if (!idx_cached) {
                uint64_t hash = seed_meta;
                uint32_t total = 0;
                for (auto& r : ranges) { hash = fast_hash(mem(ia + elem * r.first), size_t(r.count) * elem, hash); total += r.count; }
                uint64_t key = hash ^ (uint64_t(total) * 0x9E3779B97F4A7C15ull);
                auto it = idx_cache.find(key);
                if (it != idx_cache.end() && it->second.hash == hash && it->second.count == total) {
                    idx_cached = true; idx_geo_off = it->second.off; idx_count = total;
                    vmin = it->second.vmin; vmax = it->second.vmax;
                    g_rsx_times.idx_hit++;
                    if (single_range)
                        idx_addr_cache[akey] = IdxAddrEntry{hash, idx_geo_off, frame_serial, g_copy_serial, sr_addr, sr_bytes, total, vmin, vmax};
                    if (vmin == ~0u) return;
                } else {
                    gather_indices(ia, elem == 2, restart_on, restart);
                    g_rsx_times.idx_miss++;
                    for (uint32_t val : idx) if (val != 0xFFFFFFFFu) { vmin = std::min(vmin, val); vmax = std::max(vmax, val); }
                    uint64_t bytes = uint64_t(idx.size()) * 4;
                    if (bytes && bytes <= (16u << 20)) {
                        if (geo_pos + bytes > GEO_SIZE) { flush_and_wait(); idx_cache.clear(); idx_addr_cache.clear(); geo_pos = 0; }
                        std::memcpy(geo.ptr + geo_pos, idx.data(), size_t(bytes));
                        idx_cache[key] = IdxEntry{hash, geo_pos, total, vmin, vmax};
                        idx_cached = true; idx_geo_off = geo_pos; idx_count = total;
                        if (single_range)
                            idx_addr_cache[akey] = IdxAddrEntry{hash, geo_pos, frame_serial, g_copy_serial, sr_addr, sr_bytes, total, vmin, vmax};
                        geo_pos = (geo_pos + bytes + 15) & ~15ull;
                    }
                    if (vmin == ~0u) return;
                }
            }
        } else if (indexed) {
            uint32_t dma = reg(M_INDEX_DMA);
            gather_indices(offset_to_ea(reg(M_INDEX_ADDRESS), dma & 0xf), ((dma >> 4) & 0xf) == 1, restart_on, restart);
        } else if (!inline_indices.empty()) idx = inline_indices;
        else if (convert) for (auto& r : ranges) for (uint32_t k = 0; k < r.count; k++) idx.push_back(r.first + k);
        if (convert) idx = to_list(idx, prim);
        if (use_index && !idx_cached) {
            for (uint32_t val : idx) if (val != 0xFFFFFFFFu) { vmin = std::min(vmin, val); vmax = std::max(vmax, val); }
            if (vmin == ~0u) return;
        } else if (!use_index && inline_words.empty()) {
            for (auto& r : ranges) { vmin = std::min(vmin, r.first); vmax = std::max(vmax, r.first + r.count - 1); vcount += r.count; }
        }

        phase_mark(2);
        // ---- vertex data (raw guest bytes)
        DrawCB& cb = cb_tmpl;
        uint32_t base_off = reg(M_VERTEX_BASE_OFFSET), base_idx = reg(M_VERTEX_BASE_INDEX);
        uint32_t freq_ops = reg(M_FREQUENCY_DIVIDER);
        static std::vector<uint8_t> inline_vbytes;
        struct VCopy { uint32_t src, at, bytes; };
        struct AttrSrc { uint32_t attr, src, bytes, lo, stride; };
        VCopy vcopies[16];
        AttrSrc asrc[16];
        uint32_t n_vcopies = 0, n_asrc = 0;
        inline_vbytes.clear();
        size_t vsize = 0;
        if (!inline_words.empty()) {
            uint32_t stride = 0, offs[16]{};
            for (int i = 0; i < 16; i++) {
                uint32_t f = reg(M_VERTEX_ARRAY_FORMAT + 4 * i), size = (f >> 4) & 0xf, type = f & 0xf;
                if (!size) continue;
                static const uint32_t tb[8] = {0, 2, 4, 2, 1, 2, 4, 1};
                offs[i] = stride;
                stride += type == 6 ? 4 : tb[type & 7] * size;
                stride = (stride + 3) & ~3u;
            }
            if (!stride) return;
            vcount = uint32_t(inline_words.size() * 4 / stride);
            inline_vbytes.resize(inline_words.size() * 4);
            for (size_t k = 0; k < inline_words.size(); k++) { uint32_t w = __builtin_bswap32(inline_words[k]); std::memcpy(&inline_vbytes[4 * k], &w, 4); }
            vsize = inline_vbytes.size();
            for (int i = 0; i < 16; i++) {
                uint32_t f = reg(M_VERTEX_ARRAY_FORMAT + 4 * i), size = (f >> 4) & 0xf;
                cb.attr[i][0] = offs[i]; cb.attr[i][1] = stride; cb.attr[i][2] = (f & 0xf) | (size << 4) | ((size ? 1u : 0u) << 8); cb.attr[i][3] = 0;
            }
            vmin = 0; vmax = vcount - 1; base_idx = 0;
        } else {
            for (int i = 0; i < 16; i++) {
                uint32_t f = reg(M_VERTEX_ARRAY_FORMAT + 4 * i);
                uint32_t size = (f >> 4) & 0xf;
                if (!size) { cb.attr[i][2] = 0; continue; }
                uint32_t o = reg(M_VERTEX_ARRAY_OFFSET + 4 * i);
                uint32_t type = f & 0xf, stride = (f >> 8) & 0xff, freq = f >> 16;
                uint32_t ea = offset_to_ea((o & 0x7fffffff) + base_off, o >> 31);
                if (!ea) { cb.attr[i][2] = 0; continue; }
                static const uint32_t tb[8] = {0, 2, 4, 2, 1, 2, 4, 1};
                uint32_t elem = type == 6 ? 4 : tb[type & 7] * size;
                uint32_t lo = vmin + base_idx, hi = vmax + base_idx;
                bool modulo = (freq_ops >> i) & 1;
                if (freq > 1) { if (modulo) { lo = 0; hi = freq - 1; } else { lo /= freq; hi /= freq; } }
                uint64_t first_byte = uint64_t(ea) + uint64_t(lo) * stride;
                uint64_t bytes = uint64_t(hi - lo) * stride + elem;
                if (bytes > (64u << 20)) return;
                AttrSrc cur{uint32_t(i), uint32_t(first_byte), uint32_t(bytes), lo, stride};
                uint32_t pos = n_asrc++;
                while (pos > 0 && asrc[pos - 1].src > cur.src) { asrc[pos] = asrc[pos - 1]; --pos; }
                asrc[pos] = cur;
                cb.attr[i][1] = stride;
                cb.attr[i][2] = type | (size << 4) | (1u << 8);
                cb.attr[i][3] = (freq & 0xffff) | ((modulo ? 1u : 0u) << 16);
            }
            for (uint32_t k = 0; k < n_asrc;) {
                uint64_t s0 = asrc[k].src, end = uint64_t(asrc[k].src) + asrc[k].bytes;
                uint32_t e = k + 1;
                while (e < n_asrc && asrc[e].src <= end) { end = std::max(end, uint64_t(asrc[e].src) + asrc[e].bytes); e++; }
                size_t at = (vsize + 3) & ~size_t(3);
                size_t dest = at + (s0 & 3);
                vsize = dest + size_t(end - s0) + 4;
                vcopies[n_vcopies++] = {uint32_t(s0), uint32_t(dest), uint32_t(end - s0)};
                for (; k < e; k++)
                    cb.attr[asrc[k].attr][0] = uint32_t(int32_t(dest + (asrc[k].src - s0)) - int32_t(asrc[k].lo * asrc[k].stride));
            }
        }
        vsize = std::max<size_t>(vsize, 64);

        for (int k = 0; k < 4; k++) { cb.vp_scale[k] = regf(M_VIEWPORT_SCALE + 4 * k); cb.vp_offset[k] = regf(M_VIEWPORT_OFFSET + 4 * k); }
        cb.surf[0] = float(bound_w); cb.surf[1] = float(bound_h); cb.surf[2] = 1.0f / bound_lw; cb.surf[3] = 1.0f / bound_lh;
        cb.pc_scale[0] = 1.0f / bound_rs; cb.pc_scale[1] = cb.pc_scale[2] = cb.pc_scale[3] = 0.0f;
        uint32_t win = reg(M_SHADER_WINDOW);
        cb.misc[0] = (origin_bottom() ? 1u : 0u) | ((reg(M_TWO_SIDE_LIGHT) & 1) << 1) | (((win >> 16) & 1) ? 0 : 4) | (((win >> 12) & 1) ? 8 : 0) |
                     ((reg(M_SHADER_PACKER) & 1) && bound_color[0] &&
                      (bound_color[0]->res.fmt == VK_FORMAT_B8G8R8A8_UNORM || bound_color[0]->res.fmt == VK_FORMAT_R8G8B8A8_UNORM) ? 16 : 0);
        cb.misc[1] = (reg(M_ALPHA_TEST_ENABLE) & 1) ? reg(M_ALPHA_FUNC) : 0;
        cb.misc[2] = reg(M_TRANSFORM_BRANCH_BITS);
        uint32_t uc = reg(M_USER_CLIP), clipm = 0;
        for (int k = 0; k < 6; k++) { uint32_t m = (uc >> (4 * k)) & 0xf; clipm |= (m == 1 ? 1u : m == 2 ? 2u : 0u) << (4 * k); }
        cb.misc[3] = clipm;
        cb.misc_f[0] = (reg(M_ALPHA_REF) & 0xff) / 255.0f;
        cb.misc_f[1] = regf(M_FOG_PARAMS); cb.misc_f[2] = regf(M_FOG_PARAMS + 4); cb.misc_f[3] = float(reg(M_FOG_MODE));

        phase_mark(3);
        // ---- textures & samplers (may flush/upload BEFORE we allocate draw descriptors)
        Set0Key sk = default_set0;
        if (cur_non2_mask) {
            for (uint32_t nm = cur_non2_mask; nm; nm &= nm - 1) {
                uint32_t i = ctz32(nm);
                uint32_t d = cur_tex_dim[i];
                sk.views[i] = null_img[d == 1 ? 0 : d == 3 ? 2 : d == 4 ? 3 : 1].view;
            }
        }
        const uint32_t tex_used = fpm.tex_used;
        for (uint32_t clr = prev_cb_tex_used & ~tex_used; clr; clr &= clr - 1) {
            uint32_t i = ctz32(clr);
            cb.tex_scale[i][0] = cb.tex_scale[i][1] = cb.tex_scale[i][2] = cb.tex_scale[i][3] = 1.0f;
            cb.tex_info[i][0] = 0xAAE4; cb.tex_info[i][1] = cb.tex_info[i][2] = cb.tex_info[i][3] = 0;
        }
        prev_cb_tex_used = tex_used;
        for (uint32_t tm = tex_used; tm; tm &= tm - 1) {
            const uint32_t i = ctz32(tm);
            const uint32_t b = M_TEXTURE + 0x20 * i;
            if (!(reg(b + 0xC) >> 31)) {
                cb.tex_scale[i][0] = cb.tex_scale[i][1] = cb.tex_scale[i][2] = cb.tex_scale[i][3] = 1.0f;
                cb.tex_info[i][0] = 0xAAE4; cb.tex_info[i][1] = cb.tex_info[i][2] = cb.tex_info[i][3] = 0;
                continue;
            }
            UnitCache& uc_e = unit_cache[i];
            if (!(tex_unit_dirty & (1u << i)) && uc_e.valid && !uc_e.is_surface &&
                uc_e.frame == frame_serial && uc_e.surf_gen == surfaces_gen && uc_e.aniso == cur_aniso_idx &&
                (uc_e.copy == g_copy_serial || !copy_overlaps(uc_e.copy, uc_e.addr, uc_e.mem_size))) {
                uc_e.copy = g_copy_serial;
                sk.views[i] = uc_e.view;
                sk.smp_frag[i] = uc_e.smp;
                cb.tex_scale[i][0] = uc_e.scale0; cb.tex_scale[i][1] = uc_e.scale1;
                cb.tex_scale[i][2] = cb.tex_scale[i][3] = 1.0f;
                cb.tex_info[i][0] = uc_e.info0; cb.tex_info[i][1] = uc_e.info1;
                cb.tex_info[i][2] = uc_e.info2; cb.tex_info[i][3] = 0;
                continue;
            }
            uint32_t dim = cur_tex_dim[i] ? cur_tex_dim[i] : 2;
            uint32_t t_addr = 0, t_size = 0;
            bool is_surf = false;
            VkImageView tv = texture_view(i, dim, t_addr, t_size, is_surf);
            VkSampler smp = build_sampler(i, false);
            sk.views[i] = tv;
            sk.smp_frag[i] = smp;
            uint32_t f = reg(b + 4), rect = reg(b + 0x18), addr = reg(b + 8);
            float s0 = 1.0f, s1 = 1.0f;
            if ((f >> 8) & 0x40) { s0 = 1.0f / std::max(1u, rect >> 16); s1 = 1.0f / std::max(1u, rect & 0xffff); }
            uint32_t i0 = reg(b + 0x10) & 0xffff, i1 = (addr >> 20) & 0xf, i2 = addr >> 28;
            cb.tex_scale[i][0] = s0; cb.tex_scale[i][1] = s1; cb.tex_scale[i][2] = cb.tex_scale[i][3] = 1.0f;
            cb.tex_info[i][0] = i0; cb.tex_info[i][1] = i1; cb.tex_info[i][2] = i2; cb.tex_info[i][3] = 0;
            if (!is_surf && t_addr) {
                uc_e.view = tv; uc_e.smp = smp; uc_e.scale0 = s0; uc_e.scale1 = s1;
                uc_e.info0 = i0; uc_e.info1 = i1; uc_e.info2 = i2;
                uc_e.addr = t_addr; uc_e.mem_size = t_size;
                uc_e.frame = frame_serial; uc_e.copy = g_copy_serial;
                uc_e.surf_gen = surfaces_gen; uc_e.aniso = cur_aniso_idx;
                uc_e.valid = true; uc_e.is_surface = false;
                tex_unit_dirty &= ~(1u << i);
            } else {
                uc_e.valid = false; uc_e.is_surface = is_surf;
            }
        }

        phase_mark(4);
        // ---- PSO key
        bool strip = (topo == VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP || topo == VK_PRIMITIVE_TOPOLOGY_LINE_STRIP);
        VkBool32 prim_restart = (strip && use_index) ? VK_TRUE : VK_FALSE;
        const bool depth_bias_on = (reg(M_POLY_OFFSET_FILL) & 1) != 0;
        VkPipeline pipe = 0;
        if (!pso_dirty && last_pso_pipe && last_pso_vs == vs_text && last_pso_ps == ps_text &&
            last_pso_topo == topo && last_pso_restart == prim_restart && last_pso_tgen == targets_gen) {
            pipe = last_pso_pipe;
        } else {
            PsoKey pk{};
            std::memset(&pk, 0, sizeof pk);
            pk.vs_hash = vs_text; pk.ps_hash = ps_text;
            pk.topo = topo;
            pk.prim_restart = prim_restart;
            uint32_t cull = reg(M_CULL_FACE);
            pk.cull = !(reg(M_CULL_ENABLE) & 1) ? VK_CULL_MODE_NONE : cull == 0x404 ? VK_CULL_MODE_FRONT_BIT : cull == 0x405 ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE;
            bool ob = origin_bottom();
            pk.front_face = ((reg(M_FRONT_FACE) == 0x901) != ob) ? VK_FRONT_FACE_COUNTER_CLOCKWISE : VK_FRONT_FACE_CLOCKWISE;
            pk.depth_bias = depth_bias_on ? VK_TRUE : VK_FALSE;
            pk.nrt = bound_count;
            uint32_t cmask = reg(M_COLOR_MASK), mrt_mask = reg(M_COLOR_MASK_MRT);
            uint32_t benable = reg(M_BLEND_ENABLE) & 1, benable_mrt = reg(M_BLEND_ENABLE_MRT);
            uint32_t sf = reg(M_BLEND_SF), df = reg(M_BLEND_DF), eq = reg(M_BLEND_EQ);
            for (uint32_t i = 0; i < bound_count; i++) {
                auto& ba = pk.blend[i];
                if (!bound_color[i]) { pk.rt_fmt[i] = VK_FORMAT_UNDEFINED; ba.colorWriteMask = 0; continue; }
                pk.rt_fmt[i] = bound_color[i]->res.fmt;
                ba.blendEnable = (i == 0 ? benable : ((benable_mrt >> i) & 1)) ? VK_TRUE : VK_FALSE;
                ba.srcColorBlendFactor = blend_factor(sf & 0xffff, false);
                ba.dstColorBlendFactor = blend_factor(df & 0xffff, false);
                ba.colorBlendOp = blend_op(eq & 0xffff);
                ba.srcAlphaBlendFactor = blend_factor(sf >> 16, true);
                ba.dstAlphaBlendFactor = blend_factor(df >> 16, true);
                ba.alphaBlendOp = blend_op(eq >> 16);
                uint32_t m = i == 0 ? cmask : ((mrt_mask >> (4 * i)) & 0xf);
                if (i == 0) ba.colorWriteMask = ((m >> 16) & 1 ? 1 : 0) | ((m >> 8) & 1 ? 2 : 0) | (m & 1 ? 4 : 0) | ((m >> 24) & 1 ? 8 : 0);
                else ba.colorWriteMask = ((m >> 1) & 1 ? 1 : 0) | ((m >> 2) & 1 ? 2 : 0) | ((m >> 3) & 1 ? 4 : 0) | (m & 1 ? 8 : 0);
                if (pk.rt_fmt[i] == VK_FORMAT_A1R5G5B5_UNORM_PACK16 || pk.rt_fmt[i] == VK_FORMAT_R5G6B5_UNORM_PACK16 ||
                    pk.rt_fmt[i] == VK_FORMAT_R32G32B32A32_SFLOAT || pk.rt_fmt[i] == VK_FORMAT_R32_SFLOAT)
                    ba.blendEnable = VK_FALSE;
            }
            if (bound_depth) {
                pk.ds_fmt = bound_depth->res.fmt;
                pk.depth_test = (reg(M_DEPTH_TEST) & 1) ? VK_TRUE : VK_FALSE;
                pk.depth_write = (pk.depth_test && (reg(M_DEPTH_MASK) & 1)) ? VK_TRUE : VK_FALSE;
                pk.depth_cmp = cmp_op(reg(M_DEPTH_FUNC));
                pk.stencil_test = (bound_depth->has_stencil && (reg(M_STENCIL_ENABLE) & 1)) ? VK_TRUE : VK_FALSE;
                auto fill_st = [&](VkStencilOpState& st, uint32_t fail, uint32_t zfail, uint32_t zpass, uint32_t func, uint32_t fmask, uint32_t wmask) {
                    st.failOp = stencil_op(fail);
                    st.depthFailOp = stencil_op(zfail);
                    st.passOp = stencil_op(zpass);
                    st.compareOp = cmp_op(func);
                    st.compareMask = fmask & 0xff;
                    st.writeMask = wmask & 0xff;
                    st.reference = 0;   // dynamic
                };
                fill_st(pk.st_front, reg(M_STENCIL_FAIL), reg(M_STENCIL_ZFAIL), reg(M_STENCIL_ZPASS), reg(M_STENCIL_FUNC), reg(M_STENCIL_FMASK), reg(M_STENCIL_MASK));
                if (reg(M_TWO_SIDED_STENCIL) & 1)
                    fill_st(pk.st_back, reg(M_BSTENCIL_FAIL), reg(M_BSTENCIL_ZFAIL), reg(M_BSTENCIL_ZPASS), reg(M_BSTENCIL_FUNC), reg(M_BSTENCIL_FMASK), reg(M_BSTENCIL_MASK));
                else pk.st_back = pk.st_front;
            } else {
                pk.ds_fmt = VK_FORMAT_UNDEFINED;
            }
            pipe = get_pso(pk, vsb->mod, psb->mod);
            if (!pipe) return;
            last_pso_vs = vs_text; last_pso_ps = ps_text;
            last_pso_topo = topo; last_pso_restart = prim_restart;
            last_pso_tgen = targets_gen; last_pso_pipe = pipe;
            pso_dirty = false;
        }

        phase_mark(7);
        // ---- upload constants & vertex/index buffers
        const size_t n_fpc = std::min<size_t>(fpm.const_offsets.size(), 256);
        const uint64_t fc_alloc = n_fpc ? ((n_fpc * 16 + 255) & ~255ull) : 0ull;
        uint64_t need = sizeof vconst + sizeof cb + fc_alloc + vsize + idx.size() * 4 + 4096;
        if (upload_pos + need > ARENA) flush_and_wait();

        if (vconst_dirty) {
            Alloc a = upload_alloc(sizeof vconst, 256);
            std::memcpy(a.cpu, vconst, sizeof vconst);
            vconst_off = a.off;
            vconst_dirty = false;
        }
        Alloc cba = upload_alloc(sizeof cb, 256);
        std::memcpy(cba.cpu, &cb, sizeof cb);

        uint64_t fca_off = zero_ubo_off;
        if (n_fpc > 0) {
            Alloc fca = upload_alloc(fc_alloc, 256);
            fca_off = fca.off;
            uint32_t* fc = reinterpret_cast<uint32_t*>(fca.cpu);
            for (size_t k = 0; k < n_fpc; k++) {
                const uint8_t* p = mem(fp_addr + fpm.const_offsets[k]);
                for (int c = 0; c < 4; c++) {
                    uint32_t val;
                    std::memcpy(&val, p + 4 * c, 4);
                    val = __builtin_bswap32(val);
                    fc[4 * k + c] = (val << 16) | (val >> 16);
                }
            }
        }

        phase_mark(8);
        Alloc vba = upload_alloc(vsize, 256);
        if (!inline_vbytes.empty()) std::memcpy(vba.cpu, inline_vbytes.data(), inline_vbytes.size());
        else if (n_vcopies == 0) std::memset(vba.cpu, 0, 64);
        for (uint32_t k = 0; k < n_vcopies; k++) std::memcpy(vba.cpu + vcopies[k].at, mem(vcopies[k].src), vcopies[k].bytes);

        Alloc ia{};
        if (use_index && !idx_cached) {
            ia = upload_alloc(idx.size() * 4, 16);
            std::memcpy(ia.cpu, idx.data(), idx.size() * 4);
        }

        phase_mark(5);
        // ---- descriptors (persistent cached Set 0 + static dynamic Set 1)
        VkDescriptorSet sets[2] = {get_or_create_set0(sk), set1_dyn};
        if (!sets[0]) return;
        uint32_t dyn_offs[4] = {uint32_t(vconst_off), uint32_t(cba.off), uint32_t(fca_off), uint32_t(vba.off)};
        if (vsize > kDynVbufRange) {
            VkDescriptorSet fb_set1 = 0;
            if (!alloc_desc_set(rsx_set1, fb_set1)) return;
            VkDescriptorBufferInfo vb_info{upload.buf, vba.off, vsize};
            VkWriteDescriptorSet ws{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, fb_set1, shaderc::kBaseTexture, 0, 1,
                                    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, nullptr, &vb_info, nullptr};
            v.UpdateDescriptorSets(dev, 1, &ws, 0, nullptr);
            sets[1] = fb_set1;
            dyn_offs[3] = 0;
        }

        phase_mark(6);
        // ---- record draw (with redundant state filtering & single-bind index buffer)
        begin_rendering_targets();
        if (!rec_valid || rec_pipe != pipe) {
            v.CmdBindPipeline(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
            rec_pipe = pipe;
        }
        v.CmdBindDescriptorSets(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, rsx_layout, 0, 2, sets, 4, dyn_offs);

        if (!rec_valid || rec_vp_w != bound_w || rec_vp_h != bound_h) {
            // Negative viewport height aligns D3D12 clip-space (+Y up) 1:1 with Vulkan framebuffer (+Y down)!
            VkViewport vp{0.0f, float(bound_h), float(bound_w), -float(bound_h), 0.0f, 1.0f};
            v.CmdSetViewport(cmd[frame], 0, 1, &vp);
            rec_vp_w = bound_w; rec_vp_h = bound_h;
        }
        if (scissor_dirty) {
            cached_sc = scissor_rect();
            scissor_dirty = false;
        }
        if (!rec_valid || cached_sc.offset.x != rec_sc.offset.x || cached_sc.offset.y != rec_sc.offset.y ||
            cached_sc.extent.width != rec_sc.extent.width || cached_sc.extent.height != rec_sc.extent.height) {
            v.CmdSetScissor(cmd[frame], 0, 1, &cached_sc);
            rec_sc = cached_sc;
        }

        uint32_t bc = reg(M_BLEND_COLOR);
        if (!rec_valid || bc != rec_bc) {
            float bf[4] = {((bc >> 16) & 0xff) / 255.0f, ((bc >> 8) & 0xff) / 255.0f, (bc & 0xff) / 255.0f, (bc >> 24) / 255.0f};
            v.CmdSetBlendConstants(cmd[frame], bf);
            rec_bc = bc;
        }
        uint32_t stref = reg(M_STENCIL_REF) & 0xff;
        if (!rec_valid || stref != rec_stref) {
            v.CmdSetStencilReference(cmd[frame], VK_STENCIL_FACE_FRONT_AND_BACK, stref);
            rec_stref = stref;
        }
        const float bias_c = depth_bias_on ? regf(M_POLY_OFFSET_BIAS) : 0.0f;
        const float bias_s = depth_bias_on ? regf(M_POLY_OFFSET_SCALE) : 0.0f;
        if (!rec_valid || depth_bias_on != rec_bias_en || bias_c != rec_bias_c || bias_s != rec_bias_s) {
            v.CmdSetDepthBias(cmd[frame], bias_c, 0.0f, bias_s);
            rec_bias_en = depth_bias_on; rec_bias_c = bias_c; rec_bias_s = bias_s;
        }

        if (use_index && idx_cached) {
            if (!rec_valid || rec_idx_buf != geo.buf) {
                v.CmdBindIndexBuffer(cmd[frame], geo.buf, 0, VK_INDEX_TYPE_UINT32);
                rec_idx_buf = geo.buf;
            }
            v.CmdDrawIndexed(cmd[frame], idx_count, 1, uint32_t(idx_geo_off >> 2), int32_t(base_idx), 0);
        } else if (use_index) {
            if (!rec_valid || rec_idx_buf != upload.buf) {
                v.CmdBindIndexBuffer(cmd[frame], upload.buf, 0, VK_INDEX_TYPE_UINT32);
                rec_idx_buf = upload.buf;
            }
            v.CmdDrawIndexed(cmd[frame], uint32_t(idx.size()), 1, uint32_t(ia.off >> 2), int32_t(base_idx), 0);
        } else if (!inline_words.empty()) {
            v.CmdDraw(cmd[frame], vcount, 1, 0, 0);
        } else {
            for (auto& r : ranges) v.CmdDraw(cmd[frame], r.count, 1, r.first + base_idx, 0);
        }
        rec_valid = true;

        for (uint32_t i = 0; i < bound_count; i++) if (bound_color[i]) bound_color[i]->last_write = draw_serial;
        if (bound_depth) bound_depth->last_write = draw_serial;
    }

    bool create_readback_buffer(GpuBuffer& out, uint64_t size) {
        if (create_buffer(out, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT, true))
            return true;
        return create_buffer(out, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                             VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true);
    }

    // ---------------------------------------------------------------- readbacks & screenshots
    void queue_readbacks() {
        for (auto& [k, sf] : surfaces) {
            if (sf.depth || sf.scale != 1.0f || is_local(sf.addr) || sf.last_write <= sf.rb_serial || uint64_t(sf.w) * sf.h > 512 * 512) continue;
            uint32_t bpp = vk_format_bpp(sf.res.fmt), unit = (bpp == 8) ? 2 : 4;
            if (bpp != 4 && bpp != 8 && bpp != 16) continue;
            sf.rb_serial = sf.last_write;
            Readback r{};
            const uint64_t need = uint64_t(sf.w) * sf.h * bpp;
            for (auto it = rb_pool.begin(); it != rb_pool.end(); ++it) {
                if (it->size >= need && it->size <= need * 4) {
                    r.buf = *it;
                    rb_pool.erase(it);
                    break;
                }
            }
            if (!r.buf.buf && !create_readback_buffer(r.buf, need))
                continue;
            VkImageLayout back = sf.res.layout;
            barrier(sf.res, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            VkBufferImageCopy bic{};
            bic.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            bic.imageExtent = {sf.w, sf.h, 1};
            v.CmdCopyImageToBuffer(cmd[frame], sf.res.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, r.buf.buf, 1, &bic);
            barrier(sf.res, back == VK_IMAGE_LAYOUT_UNDEFINED ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : back);
            r.serial = submit_serial + 1;
            r.addr = sf.addr; r.pitch = sf.pitch ? sf.pitch : sf.w * bpp;
            r.w = sf.w; r.h = sf.h; r.bpp = bpp; r.unit = unit;
            readbacks.push_back(std::move(r));
        }
    }

    void finish_readbacks() {
        uint64_t safe = submit_serial >= FRAMES ? submit_serial - FRAMES : 0;
        for (auto it = readbacks.begin(); it != readbacks.end();) {
            if (it->serial > safe) { ++it; continue; }
            uint32_t row = std::min(it->w * it->bpp, it->pitch);
            for (uint32_t y = 0; y < it->h; y++) {
                const uint8_t* s = it->buf.ptr + size_t(y) * it->w * it->bpp;
                uint8_t* d = mem(it->addr + y * it->pitch);
                if (it->unit == 4) for (uint32_t x = 0; x + 4 <= row; x += 4) { uint32_t val; std::memcpy(&val, s + x, 4); val = __builtin_bswap32(val); std::memcpy(d + x, &val, 4); }
                else for (uint32_t x = 0; x + 2 <= row; x += 2) { uint16_t val; std::memcpy(&val, s + x, 2); val = __builtin_bswap16(val); std::memcpy(d + x, &val, 2); }
            }
            if (rb_pool.size() < 8) rb_pool.push_back(it->buf);
            else defer_free_buffer(it->buf);
            it = readbacks.erase(it);
        }
    }

    // ---------------------------------------------------------------- PC overlay (icons + F1 controls screen)
    static void icon_upload(void* self, int page, int x, int y, int w, int h, const uint32_t* px) {
        static_cast<VulkanBackend*>(self)->icon_upload_one(page, x, y, w, h, px);
    }

    void icon_upload_one(int page, int x, int y, int w, int h, const uint32_t* px) {
        if (page < 0 || page >= platform::overlay::kAtlasPages || w <= 0 || h <= 0 || !px) return;
        if (!icon_page[page].img) {
            if (!create_image(icon_page[page], VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_B8G8R8A8_UNORM,
                              platform::overlay::kAtlasPage, platform::overlay::kAtlasPage, 1, 1, 1,
                              VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                              VK_IMAGE_ASPECT_COLOR_BIT))
                return;
        }
        if (!icon_page_copying[page]) {
            barrier(icon_page[page], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            icon_page_copying[page] = true;
        }
        const uint64_t bytes = uint64_t(w) * uint64_t(h) * 4;
        Alloc a = upload_alloc(bytes, 16);
        std::memcpy(a.cpu, px, size_t(bytes));
        VkBufferImageCopy bic{};
        bic.bufferOffset = a.off;
        bic.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        bic.imageOffset = {x, y, 0};
        bic.imageExtent = {uint32_t(w), uint32_t(h), 1};
        v.CmdCopyBufferToImage(cmd[frame], upload.buf, icon_page[page].img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bic);
    }

    void draw_overlay(GpuImage& dst, float w, float h, const VkRect2D& letterbox_sc) {
        const uint32_t ww = dst.w, wh = dst.h;
        if (!ww || !wh) return;
        const uint32_t pw = std::max(1u, uint32_t(w * 0.5f * float(ww) + 0.5f));
        const uint32_t ph = std::max(1u, uint32_t(h * 0.5f * float(wh) + 0.5f));

        // 1. Upload any newly baked icon atlas sprites before beginning the overlay render pass
        for (bool& c : icon_page_copying) c = false;
        platform::overlay::atlas_uploads(&icon_upload, this);
        for (int i = 0; i < platform::overlay::kAtlasPages; i++) {
            if (icon_page_copying[i]) {
                barrier(icon_page[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                icon_page_copying[i] = false;
            }
        }
        platform::overlay::Quad q[64];
        const int n_icons = platform::overlay::icon_quads(int(pw), int(ph), q, 64);

        // 2. Compose CPU overlay (F1 controls screen / launcher text), capped at 4K (issue #36)
        static const double cap = [] { const char* e = std::getenv("GOWC_OVERLAY_CAP"); return e && std::atof(e) > 0 ? std::atof(e) : 3840.0 * 2160.0; }();
        uint32_t cw = pw, ch = ph;
        if (double(pw) * double(ph) > cap) {
            const double s = std::sqrt(cap / (double(pw) * double(ph)));
            cw = std::max(1u, uint32_t(double(pw) * s));
            ch = std::max(1u, uint32_t(double(ph) * s));
        }
        ov_px.resize(size_t(cw) * ch);
        const bool have_tex = ov_tex.img && ov_tex.w == cw && ov_tex.h == ch;
        const int made = platform::overlay::compose(ov_px.data(), int(cw), int(ch), int(cw), !have_tex);
        if (made == 1) {
            if (!have_tex) {
                defer_free_image(ov_tex);
                if (!create_image(ov_tex, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_B8G8R8A8_UNORM,
                                  cw, ch, 1, 1, 1,
                                  VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                                  VK_IMAGE_ASPECT_COLOR_BIT))
                    return;
            }
            barrier(ov_tex, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            const uint64_t bytes = uint64_t(cw) * uint64_t(ch) * 4;
            Alloc a = upload_alloc(bytes, 16);
            std::memcpy(a.cpu, ov_px.data(), size_t(bytes));
            VkBufferImageCopy bic{};
            bic.bufferOffset = a.off;
            bic.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            bic.imageExtent = {cw, ch, 1};
            v.CmdCopyBufferToImage(cmd[frame], upload.buf, ov_tex.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bic);
            barrier(ov_tex, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        if (n_icons == 0 && made == 0) return;

        // 3. Prepare descriptor sets & constant uploads before CmdBeginRendering
        //    so upload_alloc / alloc_desc_set can never flush mid-render-pass.
        end_rendering();
        begin_cmd();
        const uint64_t overlay_need = uint64_t(n_icons + 1) * 256 + 4096;
        if (upload_pos + overlay_need > ARENA) flush_and_wait();

        VkDescriptorSet icon_ds[64]{};
        int n_icon_ds = 0;
        if (n_icons > 0 && icon_pso) {
            const float ox = std::floor((float(ww) - float(pw)) * 0.5f + 0.5f);
            const float oy = std::floor((float(wh) - float(ph)) * 0.5f + 0.5f);
            for (int i = 0; i < n_icons; i++) {
                const platform::overlay::Quad& k = q[i];
                VkImageView tv = null_img[1].view;
                if (!k.solid) {
                    if (k.page < 0 || k.page >= platform::overlay::kAtlasPages || !icon_page[k.page].view) continue;
                    tv = icon_page[k.page].view;
                }
                VkDescriptorSet ds = 0;
                if (!alloc_desc_set(util_set0, ds)) break;
                const float c[16] = {
                    (ox + k.x0) / float(ww) * 2.0f - 1.0f, 1.0f - (oy + k.y0) / float(wh) * 2.0f,
                    (ox + k.x1) / float(ww) * 2.0f - 1.0f, 1.0f - (oy + k.y1) / float(wh) * 2.0f,
                    k.u0, k.v0, k.u1, k.v1, k.r, k.g, k.b, k.a, k.texels, k.solid ? 1.0f : 0.0f, 0.0f, 0.0f};
                Alloc cba = upload_alloc(64, 256);
                std::memcpy(cba.cpu, c, sizeof c);
                VkDescriptorBufferInfo bi{upload.buf, cba.off, 64};
                VkDescriptorImageInfo ii0{0, tv, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                VkDescriptorImageInfo ii1{0, null_img[1].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                VkDescriptorImageInfo si{linear_sampler, 0, VK_IMAGE_LAYOUT_UNDEFINED};
                VkWriteDescriptorSet ws[4]{};
                ws[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseBuffer + 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bi, nullptr};
                ws[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseTexture + 0, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &ii0, nullptr, nullptr};
                ws[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseTexture + 1, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &ii1, nullptr, nullptr};
                ws[3] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, shaderc::kBaseSampler + 0, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLER, &si, nullptr, nullptr};
                v.UpdateDescriptorSets(dev, 4, ws, 0, nullptr);
                icon_ds[n_icon_ds++] = ds;
            }
        }

        VkDescriptorSet ov_ds = 0;
        if (made > 0 && ov_pso && ov_tex.view) {
            if (alloc_desc_set(util_set0, ov_ds)) {
                const float rect[4] = {-w * 0.5f, h * 0.5f, w, h};
                Alloc cba = upload_alloc(64, 256);
                std::memcpy(cba.cpu, rect, sizeof rect);
                VkDescriptorBufferInfo bi{upload.buf, cba.off, 64};
                VkDescriptorImageInfo ii0{0, ov_tex.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                VkDescriptorImageInfo ii1{0, null_img[1].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                VkDescriptorImageInfo si{linear_sampler, 0, VK_IMAGE_LAYOUT_UNDEFINED};
                VkWriteDescriptorSet ws[4]{};
                ws[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ov_ds, shaderc::kBaseBuffer + 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bi, nullptr};
                ws[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ov_ds, shaderc::kBaseTexture + 0, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &ii0, nullptr, nullptr};
                ws[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ov_ds, shaderc::kBaseTexture + 1, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &ii1, nullptr, nullptr};
                ws[3] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ov_ds, shaderc::kBaseSampler + 0, 0, 1, VK_DESCRIPTOR_TYPE_SAMPLER, &si, nullptr, nullptr};
                v.UpdateDescriptorSets(dev, 4, ws, 0, nullptr);
            }
        }
        if (n_icon_ds == 0 && !ov_ds) return;

        // 4. Composite button icon quads and/or CPU overlay over the presented game frame
        barrier(dst, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo ca{};
        ca.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        ca.imageView = dst.view;
        ca.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        ca.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo ri{};
        ri.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        ri.renderArea = {{0, 0}, {ww, wh}};
        ri.layerCount = 1;
        ri.colorAttachmentCount = 1;
        ri.pColorAttachments = &ca;
        v.CmdBeginRendering(cmd[frame], &ri);
        rec_valid = false;
        VkViewport vp{0.0f, float(wh), float(ww), -float(wh), 0.0f, 1.0f};
        v.CmdSetViewport(cmd[frame], 0, 1, &vp);

        if (n_icon_ds > 0) {
            VkRect2D full_sc{{0, 0}, {ww, wh}};
            v.CmdSetScissor(cmd[frame], 0, 1, &full_sc);
            v.CmdBindPipeline(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, icon_pso);
            for (int i = 0; i < n_icon_ds; i++) {
                v.CmdBindDescriptorSets(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, util_layout, 0, 1, &icon_ds[i], 0, nullptr);
                v.CmdDraw(cmd[frame], 4, 1, 0, 0);
            }
        }

        if (ov_ds) {
            v.CmdSetScissor(cmd[frame], 0, 1, &letterbox_sc);
            v.CmdBindPipeline(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, ov_pso);
            v.CmdBindDescriptorSets(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, util_layout, 0, 1, &ov_ds, 0, nullptr);
            v.CmdDraw(cmd[frame], 3, 1, 0, 0);
        }
        v.CmdEndRendering(cmd[frame]);
    }

    bool save_shot_path(VkImage img, VkImageLayout& cur_layout, VkFormat img_fmt, uint32_t w, uint32_t h, const char* path_utf8,
                        uint32_t* out_w = nullptr, uint32_t* out_h = nullptr) {
        if (!path_utf8 || !*path_utf8 || !w || !h) return false;
        GpuBuffer rb{};
        const uint64_t bytes = uint64_t(w) * h * 4;
        if (!create_buffer(rb, bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true))
            return false;
        barrier_raw(img, VK_IMAGE_ASPECT_COLOR_BIT, cur_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 1, 1);
        VkBufferImageCopy bic{};
        bic.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        bic.imageExtent = {w, h, 1};
        v.CmdCopyImageToBuffer(cmd[frame], img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &bic);
        flush_and_wait();

        std::vector<uint8_t> bmp(54 + size_t(bytes));
        uint32_t fsz = uint32_t(bmp.size()), off = 54, hs = 40;
        int32_t iw = int32_t(w), ih = -int32_t(h);
        uint16_t planes = 1, bpp = 32;
        std::memcpy(&bmp[0], "BM", 2); std::memcpy(&bmp[2], &fsz, 4); std::memcpy(&bmp[10], &off, 4);
        std::memcpy(&bmp[14], &hs, 4); std::memcpy(&bmp[18], &iw, 4); std::memcpy(&bmp[22], &ih, 4);
        std::memcpy(&bmp[26], &planes, 2); std::memcpy(&bmp[28], &bpp, 2);
        std::memcpy(&bmp[54], rb.ptr, size_t(bytes));
        if (img_fmt == VK_FORMAT_R8G8B8A8_UNORM || img_fmt == VK_FORMAT_R8G8B8A8_SRGB) {
            for (size_t i = 54; i + 3 < bmp.size(); i += 4) std::swap(bmp[i], bmp[i + 2]);
        }
        v.DestroyBuffer(dev, rb.buf, nullptr);
        v.FreeMemory(dev, rb.mem, nullptr);

        if (out_w) *out_w = w;
        if (out_h) *out_h = h;
        FILE* f = std::fopen(path_utf8, "wb");
        if (!f) { gowc::log("[vulkan] failed to open %s\n", path_utf8); return false; }
        const bool wrote = std::fwrite(bmp.data(), 1, bmp.size(), f) == bmp.size();
        const bool closed = std::fclose(f) == 0;
        if (wrote && closed) gowc::log("[vulkan] saved %s (%ux%u)\n", path_utf8, w, h);
        return wrote && closed;
    }
};

void VulkanBackend::flip(uint32_t id) {
    begin_cmd();
    finish_readbacks();
    queue_readbacks();

    // Frame stats & [perf] log
    {
        uint64_t n = g.flip_count.load() + 1;
        if (n <= 5 || (n & (n - 1)) == 0 || st_compiles || st_waiting)
            gowc::log("[vulkan] frame %llu: %u draws, %u clears, %u texture uploads, %u compiles, %u skipped, %u waiting for shaders\n",
                      (unsigned long long)n, st_draws, st_clears, st_tex, st_compiles, st_skipped, st_waiting);
        static uint64_t t_prev = now_ms(), f_prev = 0, draws_sum = 0;
        draws_sum += st_draws;
        static auto flip_prev = std::chrono::steady_clock::now();
        static double gap_max = 0;
        {
            const auto t = std::chrono::steady_clock::now();
            gap_max = std::max(gap_max, std::chrono::duration<double, std::milli>(t - flip_prev).count());
            flip_prev = t;
        }
        uint64_t now = now_ms();
        if (now - t_prev >= 2000) {
            double fps = double(n - f_prev) * 1000.0 / double(now - t_prev);
            uint64_t dpf = n > f_prev ? draws_sum / (n - f_prev) : 0;
            wchar_t status[96];
            std::swprintf(status, 96, L"%.1f fps | %llu draws | Vulkan", fps, (unsigned long long)dpf);
            platform::window::set_status(status);
            LARGE_INTEGER qf;
            QueryPerformanceFrequency(&qf);
            double per = 1000.0 / double(qf.QuadPart) / double(std::max<uint64_t>(1, n - f_prev));
            gowc::log("[perf] frame %llu: %.1f fps, %llu draws/frame, longest frame %.1f ms | rsx ms/frame: draw %.1f, sem wait %.1f, hole wait %.1f, flip %.1f\n",
                      (unsigned long long)n, fps, (unsigned long long)dpf, gap_max,
                      g_rsx_times.draw * per, g_rsx_times.sem * per, g_rsx_times.jts * per, g_rsx_times.flip * per);
            {
                const char* nm[9] = {"prog", "idx", "vtx", "tex", "pso", "descriptors", "record", "constants", "vertex copy"};
                char pb[256]; int k = 0;
                for (int i = 0; i < 9; i++) k += std::snprintf(pb + k, sizeof pb - k, " %s %.2f", nm[i], g_rsx_times.phase[i] * per);
                gowc::log("[perf]   draw steps ms/frame:%s | index cache %llu hits %llu misses\n", pb,
                          (unsigned long long)g_rsx_times.idx_hit, (unsigned long long)g_rsx_times.idx_miss);
            }
            gap_max = 0;
            g_rsx_times = RsxTimes{};
            t_prev = now; f_prev = n; draws_sum = 0;
        }
        st_draws = st_clears = st_tex = st_compiles = st_skipped = st_waiting = 0;
    }

    // Locate display surface (GPU surface pool or CPU guest memory fallback for movies/splash)
    DisplayBuffer db = g.display[id & 7];
    uint32_t addr = g_mem.local + db.offset;
    VkImageView srv = 0;
    auto it = surfaces.find({addr, false});
    if (it != surfaces.end()) {
        barrier(it->second.res, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        srv = it->second.res.view;
    } else if (db.width && db.height) {
        TexDesc t{}; t.addr = addr; t.format = 0x85; t.linear = true; t.w = db.width; t.h = db.height; t.pitch = db.pitch; t.mips = 1;
        DecodedTex dt;
        if (decode_texture(t, dt) && !dt.sub.empty()) {
            VkFormat vf = dxgi_to_vk(dt.fmt);
            if (!mem_display.img || mem_display.w != db.width || mem_display.h != db.height || mem_display.fmt != vf) {
                defer_free_image(mem_display);
                create_image(mem_display, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, vf, db.width, db.height, 1, 1, 1,
                             VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
            }
            barrier(mem_display, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            Alloc a = upload_alloc(dt.sub[0].size(), 16);
            std::memcpy(a.cpu, dt.sub[0].data(), dt.sub[0].size());
            VkBufferImageCopy bic{};
            bic.bufferOffset = a.off;
            bic.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            bic.imageExtent = {db.width, db.height, 1};
            v.CmdCopyBufferToImage(cmd[frame], upload.buf, mem_display.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bic);
            barrier(mem_display, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            srv = mem_display.view;
        }
    }

    // Acquire destination image (swapchain or offscreen target)
    uint32_t img_idx = 0;
    bool using_swap = false;
    bool skip_present = false;
    if (windowed) {
        HWND hw = static_cast<HWND>(platform::window::hwnd());
        if (hw && IsIconic(hw)) {
            skip_present = true;
        } else {
            uint32_t ww = win_w, wh = win_h;
            platform::window::client_size(ww, wh);
            const bool want_vsync = platform::settings::get(platform::settings::kVSync) != 0;
            if (!swapchain || (ww && wh && (ww != win_w || wh != win_h)) || want_vsync != swap_vsync) {
                flush_and_wait();
                recreate_swapchain(ww ? ww : win_w, wh ? wh : win_h);
            }
            if (swapchain) {
                VkResult ar = v.AcquireNextImageKHR(dev, swapchain, ~0ull, sem_avail[frame], 0, &img_idx);
                if (ar == VK_ERROR_OUT_OF_DATE_KHR) {
                    flush_and_wait();
                    recreate_swapchain(ww ? ww : win_w, wh ? wh : win_h);
                    if (swapchain) ar = v.AcquireNextImageKHR(dev, swapchain, ~0ull, sem_avail[frame], 0, &img_idx);
                }
                using_swap = (ar == VK_SUCCESS || ar == VK_SUBOPTIMAL_KHR);
                if (!using_swap) skip_present = true;
            } else {
                skip_present = true;
            }
        }
    }

    if (!skip_present) {
        GpuImage dst_wrap{};
        VkImage dst_img = 0;
        VkImageLayout* dst_layout = nullptr;
        if (using_swap) {
            dst_wrap.img = swap_imgs[img_idx];
            dst_wrap.view = swap_views[img_idx];
            dst_wrap.fmt = swap_fmt;
            dst_wrap.layout = swap_layouts[img_idx];
            dst_wrap.aspect = VK_IMAGE_ASPECT_COLOR_BIT;
            dst_wrap.w = win_w; dst_wrap.h = win_h; dst_wrap.mips = 1; dst_wrap.layers = 1;
            dst_img = swap_imgs[img_idx];
            dst_layout = &swap_layouts[img_idx];
        } else {
            dst_wrap = offscreen_target;
            dst_img = offscreen_target.img;
            dst_layout = &offscreen_target.layout;
        }

        // Letterboxed present blit (scissor-clipped to the letterboxed rect per issue #53)
        float sa = g.display_aspect.load(), wa = float(win_w) / float(std::max(1u, win_h));
        float w = 2.0f, h = 2.0f;
        if (wa > sa) w = 2.0f * sa / wa; else h = 2.0f * wa / sa;
        float rect[4] = {-w * 0.5f, h * 0.5f, w, h};
        const int32_t lx0 = std::clamp(int32_t((1.0f - w * 0.5f) * 0.5f * float(win_w)), 0, int32_t(win_w));
        const int32_t ly0 = std::clamp(int32_t((1.0f - h * 0.5f) * 0.5f * float(win_h)), 0, int32_t(win_h));
        const int32_t lx1 = std::clamp(int32_t((1.0f + w * 0.5f) * 0.5f * float(win_w)), lx0, int32_t(win_w));
        const int32_t ly1 = std::clamp(int32_t((1.0f + h * 0.5f) * 0.5f * float(win_h)), ly0, int32_t(win_h));
        const VkRect2D lb_sc{{lx0, ly0}, {uint32_t(lx1 - lx0), uint32_t(ly1 - ly0)}};
        const bool fxaa = platform::settings::get(platform::settings::kAntiAliasing) != 0;
        run_util_pass(dst_wrap, srv ? (fxaa ? fxaa_pso : blit_pso) : 0, rect, srv, 0, linear_sampler, win_w, win_h, true, &lb_sc, true);

        // PC overlay: button icons and F1 controls screen
        {
            const uint64_t t0 = rsx_ticks();
            draw_overlay(dst_wrap, w, h, lb_sc);
            static const double tick_ms = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1000.0 / double(f.QuadPart); }();
            platform::overlay::frame_timing(double(rsx_ticks() - t0) * tick_ms);
        }
        *dst_layout = dst_wrap.layout;

        // Optional GOWC_SHOT=frame[:count] / GOWC_SHOT_EVERY=N diagnostic BMP capture
        static const uint64_t shot_at = [] { const char* e = std::getenv("GOWC_SHOT"); return e ? std::strtoull(e, nullptr, 10) : 0ull; }();
        static const uint64_t shot_n = [] { const char* e = std::getenv("GOWC_SHOT"); const char* c = e ? std::strchr(e, ':') : nullptr; return c ? std::max<uint64_t>(1, std::strtoull(c + 1, nullptr, 10)) : 1ull; }();
        static const uint64_t shot_every = [] { const char* e = std::getenv("GOWC_SHOT_EVERY"); return e ? std::strtoull(e, nullptr, 10) : 0ull; }();
        const uint64_t fn = g.flip_count.load() + 1;
        if (((shot_at && fn >= shot_at && fn < shot_at + shot_n) || (shot_every && fn % shot_every == 0)) &&
            (!using_swap || swap_can_readback)) {
            char path[96];
            std::snprintf(path, sizeof path, "shot_%llu.bmp", (unsigned long long)fn);
            save_shot_path(dst_img, *dst_layout, dst_wrap.fmt, win_w, win_h, path);
        }

        if (using_swap) {
            barrier_raw(dst_img, VK_IMAGE_ASPECT_COLOR_BIT, *dst_layout, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, 1, 1);
        }
    }

    // Submit & present
    end_rendering();
    v.EndCommandBuffer(cmd[frame]);
    cmd_open = false;

    v.ResetFences(dev, 1, &frame_fence[frame]);
    VkFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr,
                    using_swap ? 1u : 0u, using_swap ? &sem_avail[frame] : nullptr, using_swap ? &wait_stage : nullptr,
                    1, &cmd[frame],
                    using_swap ? 1u : 0u, using_swap ? &sem_done[frame] : nullptr};
    v.QueueSubmit(queue, 1, &si, frame_fence[frame]);
    frame_submit_serial[frame] = ++submit_serial;

    if (using_swap) {
        VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, nullptr, 1, &sem_done[frame], 1, &swapchain, &img_idx, nullptr};
        VkResult pr = v.QueuePresentKHR(queue, &pi);
        if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR) {
            uint32_t ww = win_w, wh = win_h;
            platform::window::client_size(ww, wh);
            recreate_swapchain(ww ? ww : win_w, wh ? wh : win_h);
        }
    }

    // Advance to next frame slot & wait on its fence
    frame = (frame + 1) % FRAMES;
    v.WaitForFences(dev, 1, &frame_fence[frame], VK_TRUE, ~0ull);
    v.ResetCommandPool(dev, cmd_pool[frame], 0);
    if (desc_pool_used[frame]) {
        v.ResetDescriptorPool(dev, desc_pool[frame], 0);
        desc_pool_used[frame] = false;
    }
    upload_pos = 0;
    vconst_dirty = true;
    frame_serial++;
    cur_render_scale = uint32_t(std::max(1, platform::settings::get(platform::settings::kRenderScale)));
    cur_aniso_idx = uint32_t(std::clamp(platform::settings::get(platform::settings::kTextureFilter), 0, 2));
    begin_cmd();
    collect_graveyard();
}

}  // namespace

bool vulkan_available() {
    return vk::loader_available() && shaderc::api().ok;
}

Backend* create_vulkan_backend() {
    auto* b = new VulkanBackend;
    if (b->ok) return b;
    delete b;
    return nullptr;
}

}  // namespace gowc::rsx
