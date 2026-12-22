// SuperMedo God of War Collection PC - Linux PC feature (no PS3 counterpart):
// Shader-Hybrid Native Vulkan 1.3 RSX Renderer.
//
// Keeps the existing RSX->HLSL vertex/fragment translators (vp.cpp, fp.cpp) and compiles
// their HLSL directly to Vulkan 1.2 SPIR-V via libshaderc_shared.so.1, then renders
// natively on Vulkan 1.3 (dynamic rendering) via libvulkan.so.1 with zero Wine/Proton.
// Supports both windowed presentation (SDL3 Vulkan surface) and offscreen GPU rendering
// (GOWC_VK_OFFSCREEN=1) with BMP screenshot readback (GOWC_SHOT / GOWC_SHOT_EVERY).
#ifndef _WIN32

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
#include "platform/harness/harness.h"
#include "platform/linux_compat.h"
#include "platform/pc_overlay.h"
#include "platform/pc_wide.h"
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
constexpr uint64_t ARENA = 96ull << 20;         // per-frame upload ring bytes
constexpr uint64_t GEO_SIZE = 256ull << 20;     // persistent index cache bytes (matches d3d12.cpp)
constexpr uint32_t NTEX = 20;                   // t0..15 fragment, t16..19 vertex
constexpr uint32_t kMaxDescSets = 16384;
constexpr size_t kMaxCachedTextures = 2048;     // LRU eviction ceiling for decoded texture cache
constexpr uint64_t kMaxTexVram = 512ull << 20;  // 512 MiB decoded texture VRAM ceiling
constexpr size_t kMaxSamplers = 2048;           // stay safely under Vulkan's 4000 sampler limit
constexpr uint64_t kMemBlockSize = 32ull << 20; // 32 MiB device-local slab for image suballocation
constexpr uint64_t kMemSuballocMax = 16ull << 20;

inline uint32_t max_mip_levels(uint32_t w, uint32_t h, uint32_t d = 1) {
    uint32_t m = std::max(w, std::max(h, d));
    uint32_t levels = 1;
    while (m > 1) { m >>= 1; levels++; }
    return levels;
}

inline uint32_t reg(uint32_t m) { return regs[m >> 2]; }
inline float regf(uint32_t m) { float f; uint32_t v = regs[m >> 2]; std::memcpy(&f, &v, 4); return f; }
inline uint64_t now_ms() {
    return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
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

struct MemSlice {
    VkDeviceMemory mem = 0;
    uint64_t offset = 0;
    uint64_t size = 0;
    int32_t block = -1;   // -1 = dedicated VkDeviceMemory, >= 0 = slab index in mem_blocks
};

struct GpuImage {
    VkImage img = 0;
    MemSlice alloc;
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
    uint64_t vram_bytes = 0;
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
    VkDeviceMemory buf_mem = 0;
    MemSlice img_alloc;
};

static uint64_t g_copy_serial = 1;
static const bool g_tex_hash = [] { const char* e = std::getenv("GOWC_TEX_HASH"); return !e || *e != '0'; }();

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
    case DXGI_FORMAT(98): return VK_FORMAT_BC7_UNORM_BLOCK;   // (BC7_UNORM: a texture pack's file, tex_pack.h)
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

    void reset() override {
        std::memset(vp_ucode, 0, sizeof vp_ucode);
        std::memset(vconst, 0, sizeof vconst);
        for (int i = 0; i < 16; i++) {
            attr_default[i][0] = attr_default[i][1] = attr_default[i][2] = 0.0f;
            attr_default[i][3] = 1.0f;
        }
    }

    void method(uint32_t m, uint32_t arg, uint32_t) override {
        if (m >= M_TRANSFORM_PROGRAM && m < M_TRANSFORM_PROGRAM + 128) {
            vp_ucode[(vp_load * 4 + vp_word) & 2047] = arg;
            if (++vp_word == 4) { vp_word = 0; vp_load++; }
            return;
        }
        if (m >= M_TRANSFORM_CONSTANT && m < M_TRANSFORM_CONSTANT + 128) {
            uint32_t k = (m - M_TRANSFORM_CONSTANT) >> 2;
            uint32_t idx = (const_load + k / 4) % 468;
            std::memcpy(&vconst[idx][k & 3], &arg, 4);
            vconst_dirty = true;
            if (k == 31) const_load += 8;
            return;
        }
        if (m >= M_VERTEX_DATA4F && m < M_VERTEX_DATA4F + 256) { uint32_t i = (m - M_VERTEX_DATA4F) >> 2; std::memcpy(&attr_default[i / 4][i % 4], &arg, 4); return; }
        if (m >= M_VERTEX_DATA3F && m < M_VERTEX_DATA3F + 256) { uint32_t i = (m - M_VERTEX_DATA3F) >> 2; if (i % 4 < 3) std::memcpy(&attr_default[i / 4][i % 4], &arg, 4); if (i % 4 == 2) attr_default[i / 4][3] = 1; return; }
        if (m >= M_VERTEX_DATA2F && m < M_VERTEX_DATA2F + 128) { uint32_t i = (m - M_VERTEX_DATA2F) >> 2; std::memcpy(&attr_default[i / 2][i % 2], &arg, 4); if (i % 2) { attr_default[i / 2][2] = 0; attr_default[i / 2][3] = 1; } return; }
        if (m >= M_VERTEX_DATA1F && m < M_VERTEX_DATA1F + 64) { uint32_t i = (m - M_VERTEX_DATA1F) >> 2; std::memcpy(&attr_default[i][0], &arg, 4); attr_default[i][1] = attr_default[i][2] = 0; attr_default[i][3] = 1; return; }
        if (m >= M_VERTEX_DATA4UB && m < M_VERTEX_DATA4UB + 64) {
            uint32_t i = (m - M_VERTEX_DATA4UB) >> 2;
            for (int c = 0; c < 4; c++) attr_default[i][c] = float((arg >> (8 * c)) & 0xff) / 255.0f;
            return;
        }
        switch (m) {
        case M_TRANSFORM_PROGRAM_LOAD: vp_load = arg; vp_word = 0; return;
        case M_TRANSFORM_CONSTANT_LOAD: const_load = arg; return;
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
        }
    }

    uint32_t zpass = 0;
    uint32_t report_value(uint32_t type) override { return type == 1 ? zpass : 0x00100000; }
    void clear_report(uint32_t type) override { if (type == 1) zpass = 0; }

    void after_cpu_copy(uint32_t, uint32_t, uint32_t, int32_t) override { g_copy_serial++; }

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
            if (!dst) return false;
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
    VkSurfaceKHR surface = 0;
    VkSwapchainKHR swapchain = 0;
    VkFormat swap_fmt = VK_FORMAT_B8G8R8A8_UNORM;
    VkFormat present_fmt = VK_FORMAT_UNDEFINED;
    bool swap_vsync = true;
    bool swap_can_transfer_src = true;
    uint32_t win_w = 1280, win_h = 720;
    std::vector<VkImage> swap_imgs;
    std::vector<VkImageView> swap_views;
    std::vector<VkImageLayout> swap_layouts;
    std::vector<VkSemaphore> swap_sem_done;
    VkSemaphore sem_avail[FRAMES]{};
    GpuImage offscreen_target;   // used when !windowed

    // Per-frame command/descriptor/sync state
    VkCommandPool cmd_pool[FRAMES]{};
    VkCommandBuffer cmd[FRAMES]{};
    VkFence frame_fence[FRAMES]{};
    VkDescriptorPool desc_pool[FRAMES]{};
    uint32_t desc_used = 0;
    int frame = 0;
    bool cmd_open = false;
    bool rendering_active = false;
    uint64_t submit_serial = 0;
    uint64_t completed_serial = 0;
    uint64_t frame_submit_serial[FRAMES]{};
    uint64_t frame_serial = 1;
    uint64_t draw_serial = 0;

    // Device-local slab suballocator for images (keeps vkAllocateMemory well below 4096 limit)
    struct MemBlock {
        VkDeviceMemory mem = 0;
        uint32_t mem_type = 0;
        uint64_t size = 0;
        uint64_t used = 0;
        std::map<uint64_t, uint64_t> free;   // offset -> length
    };
    std::vector<MemBlock> mem_blocks;
    uint64_t tex_vram_bytes = 0;

    // Upload arena (3 * ARENA) & persistent index cache
    GpuBuffer upload;
    uint64_t upload_pos = 0;
    GpuBuffer geo;
    uint64_t geo_pos = 0;
    struct IdxEntry { uint64_t hash, off; uint32_t count, vmin, vmax; };
    std::unordered_map<uint64_t, IdxEntry> idx_cache;

    // Layouts & utility pipelines
    VkPipelineCache pipe_cache = 0;
    VkDescriptorSetLayout rsx_set0 = 0, rsx_set1 = 0;
    VkPipelineLayout rsx_layout = 0;
    VkDescriptorSetLayout util_set0 = 0;
    VkPipelineLayout util_layout = 0;
    VkPipeline blit_pso = 0, fxaa_pso = 0, ov_pso = 0, icon_pso = 0, z2c_pso = 0, reint_pso[2]{};
    VkSampler linear_sampler = 0, nearest_sampler = 0;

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
    float attr_default[16][4]{};
    uint32_t prim = 0;
    bool indexed = false;
    std::vector<DrawRange> ranges;
    std::vector<uint32_t> inline_words, inline_indices, idx;

    // Bound targets
    Surface* bound_color[4]{};
    Surface* bound_depth = nullptr;
    uint32_t bound_count = 0, bound_w = 0, bound_h = 0, bound_lw = 0, bound_lh = 0;
    float bound_sx = 1.0f, bound_sy = 1.0f, bound_rs = 1.0f;
    std::map<std::pair<uint32_t, bool>, Surface> surfaces;
    std::unordered_map<uint64_t, Texture> textures;
    std::unordered_map<uint64_t, VkSampler> samplers;

    // Shaders & PSOs
    fs::path cache_dir;
    std::unordered_map<uint64_t, ShaderEntry> vs_cache, ps_cache;
    std::unordered_map<uint64_t, uint64_t> vp_text_hash, fp_text_hash;
    std::unordered_map<uint64_t, FpProgram> fp_meta;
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

    // ---------------------------------------------------------------- helpers
    uint32_t find_memory(uint32_t type_bits, VkFlags req) const {
        for (uint32_t i = 0; i < mem_props.memoryTypeCount; i++) {
            if ((type_bits & (1u << i)) && (mem_props.memoryTypes[i].propertyFlags & req) == req)
                return i;
        }
        return ~0u;
    }

    bool create_buffer(GpuBuffer& out, uint64_t size, VkFlags usage, VkFlags mem_flags, bool map_it) {
        out = GpuBuffer{};
        VkBufferCreateInfo bi{};
        bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bi.size = size;
        bi.usage = usage;
        bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (v.CreateBuffer(dev, &bi, nullptr, &out.buf) != VK_SUCCESS) return false;
        VkMemoryRequirements mr{};
        v.GetBufferMemoryRequirements(dev, out.buf, &mr);
        uint32_t mt = find_memory(mr.memoryTypeBits, mem_flags);
        if (mt == ~0u) { v.DestroyBuffer(dev, out.buf, nullptr); out = GpuBuffer{}; return false; }
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, mr.size, mt};
        if (v.AllocateMemory(dev, &ai, nullptr, &out.mem) != VK_SUCCESS) {
            v.DestroyBuffer(dev, out.buf, nullptr); out = GpuBuffer{}; return false;
        }
        if (v.BindBufferMemory(dev, out.buf, out.mem, 0) != VK_SUCCESS) {
            v.FreeMemory(dev, out.mem, nullptr); v.DestroyBuffer(dev, out.buf, nullptr); out = GpuBuffer{}; return false;
        }
        out.size = size;
        if (map_it) {
            void* p = nullptr;
            if (v.MapMemory(dev, out.mem, 0, size, 0, &p) != VK_SUCCESS) {
                v.FreeMemory(dev, out.mem, nullptr); v.DestroyBuffer(dev, out.buf, nullptr); out = GpuBuffer{}; return false;
            }
            out.ptr = static_cast<uint8_t*>(p);
        }
        return true;
    }

    bool alloc_image_mem(uint32_t mt, uint64_t size, uint64_t align, MemSlice& out) {
        out = MemSlice{};
        if (size == 0) return false;
        // Align to at least 4 KiB to satisfy suballocation alignment and keep fragmentation low
        const uint64_t eff_align = std::max<uint64_t>(align ? align : 1, 4096ull);
        const uint64_t eff_size = (size + 4095ull) & ~4095ull;
        if (eff_size <= kMemSuballocMax) {
            auto try_sub = [&](MemBlock& b, int32_t bi) -> bool {
                if (!b.mem || b.mem_type != mt) return false;
                for (auto it = b.free.begin(); it != b.free.end(); ++it) {
                    const uint64_t fs = it->first, fz = it->second;
                    const uint64_t s = (fs + eff_align - 1) & ~(eff_align - 1);
                    if (s < fs || s + eff_size > fs + fz) continue;
                    b.free.erase(it);
                    if (s > fs) b.free[fs] = s - fs;
                    if (s + eff_size < fs + fz) b.free[s + eff_size] = (fs + fz) - (s + eff_size);
                    b.used += eff_size;
                    out = {b.mem, s, eff_size, bi};
                    return true;
                }
                return false;
            };
            for (size_t i = 0; i < mem_blocks.size(); ++i) {
                if (try_sub(mem_blocks[i], int32_t(i))) return true;
            }
            // Allocate a new 32 MiB slab for this memory type (reuse a freed slot if available)
            VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, kMemBlockSize, mt};
            VkDeviceMemory bm = 0;
            if (v.AllocateMemory(dev, &ai, nullptr, &bm) == VK_SUCCESS) {
                int32_t slot = -1;
                for (size_t i = 0; i < mem_blocks.size(); ++i) {
                    if (!mem_blocks[i].mem) { slot = int32_t(i); break; }
                }
                if (slot < 0) { slot = int32_t(mem_blocks.size()); mem_blocks.emplace_back(); }
                MemBlock& b = mem_blocks[size_t(slot)];
                b.mem = bm; b.mem_type = mt; b.size = kMemBlockSize; b.used = 0;
                b.free.clear(); b.free[0] = kMemBlockSize;
                if (try_sub(b, slot)) return true;
            }
        }
        // Fallback: dedicated allocation (large images >16 MiB, or if 32 MiB slab allocation failed)
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, size, mt};
        VkDeviceMemory dm = 0;
        if (v.AllocateMemory(dev, &ai, nullptr, &dm) != VK_SUCCESS) return false;
        out = {dm, 0, size, -1};
        return true;
    }

    void free_image_mem(MemSlice& s) {
        if (!s.mem) return;
        if (s.block < 0) {
            v.FreeMemory(dev, s.mem, nullptr);
            s = MemSlice{};
            return;
        }
        if (size_t(s.block) < mem_blocks.size()) {
            MemBlock& b = mem_blocks[size_t(s.block)];
            if (b.mem == s.mem) {
                b.used = b.used >= s.size ? (b.used - s.size) : 0;
                auto it = b.free.emplace(s.offset, s.size).first;
                auto next = std::next(it);
                if (next != b.free.end() && it->first + it->second == next->first) {
                    it->second += next->second;
                    b.free.erase(next);
                }
                if (it != b.free.begin()) {
                    auto prev = std::prev(it);
                    if (prev->first + prev->second == it->first) {
                        prev->second += it->second;
                        b.free.erase(it);
                    }
                }
                // Release completely empty slabs if we already have >= 2 spare slabs of this type
                if (b.used == 0) {
                    int empty_cnt = 0;
                    for (const auto& mb : mem_blocks)
                        if (mb.mem && mb.mem_type == b.mem_type && mb.used == 0) empty_cnt++;
                    if (empty_cnt > 2) {
                        v.FreeMemory(dev, b.mem, nullptr);
                        b.mem = 0; b.size = 0; b.used = 0; b.free.clear();
                    }
                }
            }
        }
        s = MemSlice{};
    }

    bool create_image(GpuImage& out, VkImageType type, VkImageViewType vtype, VkFormat fmt,
                      uint32_t w, uint32_t h, uint32_t d, uint32_t mips, uint32_t layers,
                      VkFlags usage, VkFlags aspect, VkFlags img_flags = 0,
                      VkComponentMapping swz = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
                                                VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY}) {
        out = GpuImage{};
        const uint32_t cw = std::max(1u, w), ch = std::max(1u, h), cd = std::max(1u, d);
        const uint32_t cmips = std::clamp(mips, 1u, max_mip_levels(cw, ch, cd));
        const uint32_t clayers = std::max(1u, layers);
        VkImageCreateInfo ii{};
        ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        ii.flags = img_flags;
        ii.imageType = type;
        ii.format = fmt;
        ii.extent = {cw, ch, cd};
        ii.mipLevels = cmips;
        ii.arrayLayers = clayers;
        ii.samples = VK_SAMPLE_COUNT_1_BIT;
        ii.tiling = VK_IMAGE_TILING_OPTIMAL;
        ii.usage = usage;
        ii.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if (v.CreateImage(dev, &ii, nullptr, &out.img) != VK_SUCCESS) { out = GpuImage{}; return false; }
        VkMemoryRequirements mr{};
        v.GetImageMemoryRequirements(dev, out.img, &mr);
        uint32_t mt = find_memory(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (mt == ~0u) mt = find_memory(mr.memoryTypeBits, 0);
        if (mt == ~0u || !alloc_image_mem(mt, mr.size, mr.alignment, out.alloc)) {
            v.DestroyImage(dev, out.img, nullptr); out = GpuImage{}; return false;
        }
        if (v.BindImageMemory(dev, out.img, out.alloc.mem, out.alloc.offset) != VK_SUCCESS) {
            free_image_mem(out.alloc); v.DestroyImage(dev, out.img, nullptr); out = GpuImage{}; return false;
        }
        VkImageViewCreateInfo vi{};
        vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        vi.image = out.img;
        vi.viewType = vtype;
        vi.format = fmt;
        vi.components = swz;
        vi.subresourceRange = {aspect, 0, cmips, 0, clayers};
        if (v.CreateImageView(dev, &vi, nullptr, &out.view) != VK_SUCCESS) {
            free_image_mem(out.alloc); v.DestroyImage(dev, out.img, nullptr); out = GpuImage{}; return false;
        }
        out.fmt = fmt;
        out.layout = VK_IMAGE_LAYOUT_UNDEFINED;
        out.aspect = aspect;
        out.w = cw;
        out.h = ch;
        out.d = cd;
        out.mips = cmips;
        out.layers = clayers;
        return true;
    }

    void defer_free_image(GpuImage& im, VkImageView extra1 = 0, VkImageView extra2 = 0) {
        if (!im.img && !im.view && !im.alloc.mem && !extra1 && !extra2) return;
        // Tag with submit_serial + 1 (the submission that will contain the current frame's commands)
        graveyard.push_back({submit_serial + 1, im.img, im.view, extra1, extra2, 0, 0, im.alloc});
        im = GpuImage{};
    }
    void defer_free_buffer(GpuBuffer& b) {
        if (!b.buf && !b.mem) return;
        graveyard.push_back({submit_serial + 1, 0, 0, 0, 0, b.buf, b.mem, {}});
        b = GpuBuffer{};
    }
    void collect_graveyard(bool force_all = false) {
        const uint64_t safe_serial = force_all ? ~0ull : completed_serial;
        auto it = graveyard.begin();
        while (it != graveyard.end()) {
            if (it->retire_serial <= safe_serial) {
                if (it->view3) v.DestroyImageView(dev, it->view3, nullptr);
                if (it->view2) v.DestroyImageView(dev, it->view2, nullptr);
                if (it->view) v.DestroyImageView(dev, it->view, nullptr);
                if (it->img) v.DestroyImage(dev, it->img, nullptr);
                if (it->buf) v.DestroyBuffer(dev, it->buf, nullptr);
                if (it->buf_mem) v.FreeMemory(dev, it->buf_mem, nullptr);
                if (it->img_alloc.mem) free_image_mem(it->img_alloc);
                it = graveyard.erase(it);
            } else ++it;
        }
    }

    void evict_old_textures(bool emergency = false) {
        const size_t max_cnt = emergency ? (kMaxCachedTextures / 2) : kMaxCachedTextures;
        const uint64_t max_vram = emergency ? (kMaxTexVram / 2) : kMaxTexVram;
        if (textures.size() <= max_cnt && tex_vram_bytes <= max_vram) return;
        std::vector<std::pair<uint64_t, uint64_t>> cands;
        cands.reserve(textures.size());
        const uint64_t min_age = emergency ? 1 : 4;
        for (const auto& [k, tx] : textures) {
            if (frame_serial >= tx.last_use + min_age) cands.emplace_back(tx.last_use, k);
        }
        std::sort(cands.begin(), cands.end());
        const size_t target_cnt = max_cnt * 3 / 4;
        const uint64_t target_vram = max_vram * 3 / 4;
        size_t evicted = 0;
        for (const auto& [lu, k] : cands) {
            (void)lu;
            if (textures.size() <= target_cnt && tex_vram_bytes <= target_vram) break;
            auto it = textures.find(k);
            if (it == textures.end()) continue;
            tex_vram_bytes = tex_vram_bytes >= it->second.vram_bytes ? (tex_vram_bytes - it->second.vram_bytes) : 0;
            defer_free_image(it->second.res);
            textures.erase(it);
            evicted++;
        }
        if (evicted > 0) {
            gowc::log("[vulkan] evicted %zu cached textures (%zu left, %.1f MiB VRAM)\n",
                      evicted, textures.size(), double(tex_vram_bytes) / (1024.0 * 1024.0));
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

    void wait_gpu() {
        v.QueueWaitIdle(queue);
        completed_serial = submit_serial;
    }

    void flush_and_wait() {
        end_rendering();
        if (cmd_open) {
            v.EndCommandBuffer(cmd[frame]);
            cmd_open = false;
            v.ResetFences(dev, 1, &frame_fence[frame]);
            VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 0, nullptr, nullptr, 1, &cmd[frame], 0, nullptr};
            v.QueueSubmit(queue, 1, &si, frame_fence[frame]);
            submit_serial++;
            frame_submit_serial[frame] = submit_serial;
        }
        // Wait for the entire queue to drain (matches d3d12.cpp) so all prior frames'
        // geo/graveyard/readback references are retired before reuse.
        wait_gpu();
        v.ResetCommandPool(dev, cmd_pool[frame], 0);
        v.ResetDescriptorPool(dev, desc_pool[frame], 0);
        desc_used = 0;
        upload_pos = 0;
        vconst_dirty = true;
        collect_graveyard();
        begin_cmd();
    }

    bool alloc_desc_set(VkDescriptorSetLayout layout, VkDescriptorSet& out) {
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, desc_pool[frame], 1, &layout};
        if (v.AllocateDescriptorSets(dev, &ai, &out) == VK_SUCCESS) { desc_used += 1; return true; }
        flush_and_wait();
        if (v.AllocateDescriptorSets(dev, &ai, &out) == VK_SUCCESS) { desc_used += 1; return true; }
        return false;
    }

    bool alloc_desc_sets2(VkDescriptorSetLayout l0, VkDescriptorSetLayout l1, VkDescriptorSet out[2]) {
        VkDescriptorSetLayout ls[2] = {l0, l1};
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, desc_pool[frame], 2, ls};
        if (v.AllocateDescriptorSets(dev, &ai, out) == VK_SUCCESS) { desc_used += 2; return true; }
        flush_and_wait();
        if (v.AllocateDescriptorSets(dev, &ai, out) == VK_SUCCESS) { desc_used += 2; return true; }
        return false;
    }

    // ---------------------------------------------------------------- init
    bool init() {
        if (!shaderc::api().ok) {
            gowc::log("[vulkan] libshaderc_shared.so.1 unavailable\n");
            return false;
        }
        // Try creating an SDL3 window unless offscreen/headless was requested
        const bool want_window = platform::window::create(1280, 720);
        PFN_vkGetInstanceProcAddr gipa = nullptr;
        if (want_window) {
            gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(platform::window::vulkan_get_instance_proc_addr());
        }
        if (!v.load_global(gipa)) {
            gowc::log("[vulkan] libvulkan.so.1 unavailable\n");
            return false;
        }

        const char* const* sdl_exts = nullptr;
        uint32_t sdl_ext_count = 0;
        if (want_window && platform::window::vulkan_instance_extensions(sdl_exts, sdl_ext_count)) {
            windowed = true;
        }

        VkApplicationInfo app{};
        app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app.pApplicationName = "God of War Collection PC";
        app.apiVersion = VK_MAKE_API_VERSION(0, 1, 3, 0);
        VkInstanceCreateInfo ici{};
        ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        ici.pApplicationInfo = &app;
        ici.enabledExtensionCount = windowed ? sdl_ext_count : 0;
        ici.ppEnabledExtensionNames = windowed ? sdl_exts : nullptr;
        if (v.CreateInstance(&ici, nullptr, &inst) != VK_SUCCESS) {
            gowc::log("[vulkan] vkCreateInstance failed\n");
            return false;
        }
        if (!v.load_instance(inst)) {
            gowc::log("[vulkan] failed to load Vulkan instance procs\n");
            return false;
        }

        if (windowed) {
            if (!platform::window::create_vulkan_surface(inst, &surface) || !surface) {
                gowc::log("[vulkan] SDL_Vulkan_CreateSurface failed; falling back to offscreen\n");
                windowed = false;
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
        if (avail.geometryShader) dev_feats.geometryShader = VK_TRUE;   // required for SV_PrimitiveID in fragment shaders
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

        VkPipelineCacheCreateInfo pcci{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO, nullptr, 0, 0, nullptr};
        v.CreatePipelineCache(dev, &pcci, nullptr, &pipe_cache);

        // Command pools, buffers, fences, semaphores, descriptor pools
        for (int i = 0; i < FRAMES; i++) {
            VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, qfam};
            if (v.CreateCommandPool(dev, &cp, nullptr, &cmd_pool[i]) != VK_SUCCESS) return false;
            VkCommandBufferAllocateInfo cb{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, cmd_pool[i], VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
            if (v.AllocateCommandBuffers(dev, &cb, &cmd[i]) != VK_SUCCESS) return false;
            VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT};
            if (v.CreateFence(dev, &fi, nullptr, &frame_fence[i]) != VK_SUCCESS) return false;
            VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, nullptr, 0};
            if (v.CreateSemaphore(dev, &si, nullptr, &sem_avail[i]) != VK_SUCCESS) return false;
            VkDescriptorPoolSize psizes[4] = {
                {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 32768},
                {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 163840},
                {VK_DESCRIPTOR_TYPE_SAMPLER, 294912},
                {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 16384},
            };
            VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 16384, 4, psizes};
            if (v.CreateDescriptorPool(dev, &dp, nullptr, &desc_pool[i]) != VK_SUCCESS) return false;
        }

        // Upload & index cache buffers
        if (!create_buffer(upload, ARENA * FRAMES,
                           VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
                           VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true)) {
            gowc::log("[vulkan] failed to allocate upload arena\n");
            return false;
        }
        if (!create_buffer(geo, GEO_SIZE, VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true)) {
            gowc::log("[vulkan] failed to allocate index cache buffer\n");
            return false;
        }

        if (!create_layouts()) return false;
        if (!create_utility_pipelines()) return false;

        // Present target (swapchain or offscreen)
        platform::window::client_size(win_w, win_h);
        if (!win_w) win_w = 1280;
        if (!win_h) win_h = 720;
        if (windowed) {
            if (!recreate_swapchain(win_w, win_h)) {
                gowc::log("[vulkan] swapchain creation failed; falling back to offscreen\n");
                windowed = false;
            }
        }
        if (!windowed) {
            if (!create_image(offscreen_target, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_B8G8R8A8_UNORM,
                              win_w, win_h, 1, 1, 1,
                              VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                              VK_IMAGE_ASPECT_COLOR_BIT)) {
                gowc::log("[vulkan] failed to create offscreen target\n");
                return false;
            }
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

        // Shader disk cache directory (in build/ or next to exe, never touching ~/.local/share/gowc-pc)
        const char* cenv = std::getenv("GOWC_VK_SHADER_CACHE");
        cache_dir = (cenv && *cenv) ? fs::path(cenv) : (fs::path(gowc::linux_compat::exe_dir()) / "vk_shader_cache");
        std::error_code ec;
        fs::create_directories(cache_dir, ec);

        start_compile_workers();
        gowc::harness::set_can_shoot(true);   // PC harness: this backend can take screenshots
        return true;
    }

    bool create_layouts() {
        // Set 0: b0..b2 (0..2), t0..t19 (10..29), s0..s35 (40..75)
        std::vector<VkDescriptorSetLayoutBinding> b0;
        for (uint32_t i = 0; i < 3; i++)
            b0.push_back({shaderc::kBaseBuffer + i, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_ALL_GRAPHICS, nullptr});
        for (uint32_t i = 0; i < 20; i++)
            b0.push_back({shaderc::kBaseTexture + i, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_ALL_GRAPHICS, nullptr});
        for (uint32_t i = 0; i < 36; i++)
            b0.push_back({shaderc::kBaseSampler + i, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_ALL_GRAPHICS, nullptr});
        VkDescriptorSetLayoutCreateInfo ci0{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, uint32_t(b0.size()), b0.data()};
        if (v.CreateDescriptorSetLayout(dev, &ci0, nullptr, &rsx_set0) != VK_SUCCESS) return false;

        // Set 1: vbuf ByteAddressBuffer (t0, space1 -> binding 10 STORAGE_BUFFER)
        VkDescriptorSetLayoutBinding b1{shaderc::kBaseTexture + 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr};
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

        // Default linear & nearest samplers
        VkSamplerCreateInfo sc{};
        sc.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sc.magFilter = VK_FILTER_LINEAR; sc.minFilter = VK_FILTER_LINEAR; sc.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        sc.addressModeU = sc.addressModeV = sc.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sc.maxLod = 1000.0f;
        v.CreateSampler(dev, &sc, nullptr, &linear_sampler);
        sc.magFilter = VK_FILTER_NEAREST; sc.minFilter = VK_FILTER_NEAREST; sc.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        v.CreateSampler(dev, &sc, nullptr, &nearest_sampler);
        return true;
    }

    VkPipeline make_util_pipe(const std::string& hlsl, const char* vs_entry, const char* ps_entry, VkFormat out_fmt,
                              bool blend_premul = false, VkPrimitiveTopology topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST) {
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
        if (blend_premul) {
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

    static const char* blit_hlsl() {
        return R"(
Texture2D t0 : register(t0); SamplerState s0 : register(s0);
cbuffer C : register(b0) { float4 rect; float4 edge; };   // edge.xy: the present's smallest uv (issue #104; 0: none)
struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };
V vs(uint id : SV_VertexID) {
    V v; float2 u = float2((id << 1) & 2, id & 2);
    v.uv = u;
    v.p = float4(rect.x + u.x * rect.z, rect.y - u.y * rect.w, 0, 1);
    return v;
}
float4 ps(V v) : SV_Target { return float4(t0.Sample(s0, max(v.uv, edge.xy)).rgb, 1); }
float4 ps_ov(V v) : SV_Target { return t0.Sample(s0, v.uv); }
float luma(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }
float3 at(float2 uv) { return t0.SampleLevel(s0, uv, 0).rgb; }
float4 ps_fxaa(V v) : SV_Target {
    float2 size; t0.GetDimensions(size.x, size.y);
    const float2 px = 1.0 / size;
    const float2 uv = max(v.uv, edge.xy);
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
    }

    static const char* icon_hlsl() {
        return R"(
Texture2D t0 : register(t0); SamplerState s0 : register(s0);
cbuffer Q : register(b0) { float4 dst; float4 src; float4 col; float4 misc; };
struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };
V vs(uint id : SV_VertexID) { V v; float2 u = float2(id & 1, id >> 1); v.p = float4(lerp(dst.x, dst.z, u.x), lerp(dst.y, dst.w, u.y), 0, 1); v.uv = lerp(src.xy, src.zw, u); return v; }
float4 ps(V v) : SV_Target {
    if (misc.y > 0.5) return float4(col.rgb * col.a, col.a);
    const float s = misc.x;
    float4 c;
    if (abs(s - 1.0) < 0.001) {
        c = t0.Load(int3(clamp(floor(v.uv), src.xy, src.zw - 1.0), 0));
    } else if (s < 1.0) {
        float2 sz; t0.GetDimensions(sz.x, sz.y);
        c = t0.SampleLevel(s0, clamp(v.uv, src.xy + 0.5, src.zw - 0.5) / sz, 0);
    } else {
        const float2 a = max(v.uv - 0.5 * s, src.xy), b = min(v.uv + 0.5 * s, src.zw);
        const int2 i0 = int2(floor(a)), i1 = int2(ceil(b)) - 1;
        float4 acc = 0;
        [loop] for (int y = i0.y; y <= i1.y; ++y) {
            const float wy = min(b.y, y + 1.0) - max(a.y, (float)y);
            [loop] for (int x = i0.x; x <= i1.x; ++x) acc += t0.Load(int3(x, y, 0)) * (wy * (min(b.x, x + 1.0) - max(a.x, (float)x)));
        }
        c = acc / (s * s);
    }
    c.rgb *= col.rgb;
    return c * col.a;
}
)";
    }

    bool ensure_present_pipelines(VkFormat fmt) {
        if (present_fmt == fmt && blit_pso && fxaa_pso && ov_pso && icon_pso) return true;
        if (blit_pso) { v.DestroyPipeline(dev, blit_pso, nullptr); blit_pso = 0; }
        if (fxaa_pso) { v.DestroyPipeline(dev, fxaa_pso, nullptr); fxaa_pso = 0; }
        if (ov_pso) { v.DestroyPipeline(dev, ov_pso, nullptr); ov_pso = 0; }
        if (icon_pso) { v.DestroyPipeline(dev, icon_pso, nullptr); icon_pso = 0; }
        blit_pso = make_util_pipe(blit_hlsl(), "vs", "ps", fmt);
        fxaa_pso = make_util_pipe(blit_hlsl(), "vs", "ps_fxaa", fmt);
        ov_pso = make_util_pipe(blit_hlsl(), "vs", "ps_ov", fmt, true);
        icon_pso = make_util_pipe(icon_hlsl(), "vs", "ps", fmt, true, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP);
        present_fmt = fmt;
        return blit_pso && fxaa_pso && ov_pso && icon_pso;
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
        if (!ensure_present_pipelines(VK_FORMAT_B8G8R8A8_UNORM)) return false;
        z2c_pso = make_util_pipe(kZ2cSrc, "vs", "ps", VK_FORMAT_B8G8R8A8_UNORM);
        reint_pso[0] = make_util_pipe(kReintSrc, "vs", "ps_y16x16f", VK_FORMAT_R16G16_SFLOAT);
        reint_pso[1] = make_util_pipe(kReintSrc, "vs", "ps_x32f", VK_FORMAT_R32_SFLOAT);
        return z2c_pso && reint_pso[0] && reint_pso[1];
    }

    bool recreate_swapchain(uint32_t w, uint32_t h) {
        if (!windowed || !surface) return false;
        v.DeviceWaitIdle(dev);
        completed_serial = submit_serial;
        for (VkImageView iv : swap_views) v.DestroyImageView(dev, iv, nullptr);
        for (VkSemaphore s : swap_sem_done) v.DestroySemaphore(dev, s, nullptr);
        swap_views.clear();
        swap_sem_done.clear();
        swap_imgs.clear();
        swap_layouts.clear();
        VkSwapchainKHR old_sc = swapchain;
        swapchain = 0;

        VkSurfaceCapabilitiesKHR caps{};
        if (v.GetPhysicalDeviceSurfaceCapabilitiesKHR(phys, surface, &caps) != VK_SUCCESS) {
            if (old_sc) v.DestroySwapchainKHR(dev, old_sc, nullptr);
            return false;
        }
        uint32_t nfmt = 0;
        v.GetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &nfmt, nullptr);
        std::vector<VkSurfaceFormatKHR> fmts(nfmt);
        if (nfmt) v.GetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &nfmt, fmts.data());
        VkSurfaceFormatKHR pick = fmts.empty()
            ? VkSurfaceFormatKHR{VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}
            : fmts[0];
        for (auto& f : fmts) {
            if (f.format == VK_FORMAT_B8G8R8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { pick = f; break; }
        }
        if (pick.format != VK_FORMAT_B8G8R8A8_UNORM) {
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

        VkExtent2D ext = caps.currentExtent;
        if (ext.width == ~0u || ext.height == ~0u) {
            ext.width = std::clamp(w, caps.minImageExtent.width, caps.maxImageExtent.width);
            ext.height = std::clamp(h, caps.minImageExtent.height, caps.maxImageExtent.height);
        }
        if (!ext.width || !ext.height) {
            if (old_sc) v.DestroySwapchainKHR(dev, old_sc, nullptr);
            return false;
        }
        win_w = ext.width;
        win_h = ext.height;
        uint32_t img_cnt = std::max<uint32_t>(FRAMES, caps.minImageCount);
        if (caps.maxImageCount && img_cnt > caps.maxImageCount) img_cnt = caps.maxImageCount;

        VkFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                        (caps.supportedUsageFlags & (VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT));
        swap_can_transfer_src = (usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
        VkFlags comp_alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        if (!(caps.supportedCompositeAlpha & comp_alpha)) {
            if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) comp_alpha = VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
            else if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR) comp_alpha = VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR;
            else if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) comp_alpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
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

        if (!ensure_present_pipelines(swap_fmt)) return false;

        uint32_t count = 0;
        v.GetSwapchainImagesKHR(dev, swapchain, &count, nullptr);
        swap_imgs.resize(count);
        swap_views.resize(count);
        swap_layouts.assign(count, VK_IMAGE_LAYOUT_UNDEFINED);
        swap_sem_done.resize(count, 0);
        v.GetSwapchainImagesKHR(dev, swapchain, &count, swap_imgs.data());
        VkSemaphoreCreateInfo sem_ci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, nullptr, 0};
        for (uint32_t i = 0; i < count; i++) {
            VkImageViewCreateInfo vi{};
            vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            vi.image = swap_imgs[i];
            vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
            vi.format = swap_fmt;
            vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            v.CreateImageView(dev, &vi, nullptr, &swap_views[i]);
            v.CreateSemaphore(dev, &sem_ci, nullptr, &swap_sem_done[i]);
        }
        return true;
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

    Surface* get_surface(uint32_t addr, uint32_t pitch, uint32_t fmt, bool depth, uint32_t gw, uint32_t gh, float scale = 1.0f) {
        const uint32_t setting = uint32_t(platform::settings::render_scale_gen());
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
            if (!create_image(s.res, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, df, s.w, s.h, 1, 1, 1,
                              VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                              VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, asp)) {
                evict_old_textures(true);
                flush_and_wait();
                if (!create_image(s.res, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, df, s.w, s.h, 1, 1, 1,
                                  VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                                  VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, asp)) {
                    gowc::log("[vulkan] failed to create depth surface %08x %ux%u\n", addr, s.w, s.h);
                    return nullptr;
                }
            }
            // Depth-only view for shader sampling
            VkImageViewCreateInfo dvi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, nullptr, 0, s.res.img, VK_IMAGE_VIEW_TYPE_2D, df,
                                      {VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R},
                                      {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1}};
            if (v.CreateImageView(dev, &dvi, nullptr, &s.depth_srv) != VK_SUCCESS) {
                release_surface(s);
                return nullptr;
            }
            if (s.has_stencil) {
                VkImageViewCreateInfo svi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, nullptr, 0, s.res.img, VK_IMAGE_VIEW_TYPE_2D, df,
                                          {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY},
                                          {VK_IMAGE_ASPECT_STENCIL_BIT, 0, 1, 0, 1}};
                if (v.CreateImageView(dev, &svi, nullptr, &s.stencil_srv) != VK_SUCCESS) {
                    release_surface(s);
                    return nullptr;
                }
            }
            begin_cmd();
            barrier(s.res, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkClearDepthStencilValue cdv{1.0f, 0};
            VkImageSubresourceRange rng{asp, 0, 1, 0, 1};
            v.CmdClearDepthStencilImage(cmd[frame], s.res.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cdv, 1, &rng);
            barrier(s.res, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        } else {
            const VkFormat cf = rsx_color_format(fmt);
            if (!create_image(s.res, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, cf, s.w, s.h, 1, 1, 1,
                              VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                              VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                              VK_IMAGE_ASPECT_COLOR_BIT)) {
                evict_old_textures(true);
                flush_and_wait();
                if (!create_image(s.res, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, cf, s.w, s.h, 1, 1, 1,
                                  VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                                  VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                                  VK_IMAGE_ASPECT_COLOR_BIT)) {
                    gowc::log("[vulkan] failed to create color surface %08x %ux%u\n", addr, s.w, s.h);
                    return nullptr;
                }
            }
            begin_cmd();
            barrier(s.res, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkClearColorValue zero{};
            VkImageSubresourceRange rng{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            v.CmdClearColorImage(cmd[frame], s.res.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &zero, 1, &rng);
            barrier(s.res, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        }
        gowc::log("[vulkan] surface %s %08x %ux%u fmt %x pitch %u\n", depth ? "depth" : "color", addr, s.w, s.h, fmt, pitch);
        return &surfaces.emplace(key, std::move(s)).first->second;
    }

    bool bind_targets() {
        uint32_t target = reg(M_COLOR_TARGET);
        uint32_t fmtw = reg(M_SURFACE_FORMAT);
        uint32_t cfmt = fmtw & 0x1f, zfmt = (fmtw >> 5) & 7;
        uint32_t cw = reg(M_SURFACE_CLIP_H), ch = reg(M_SURFACE_CLIP_V);
        uint32_t w = (cw & 0xffff) + (cw >> 16), h = (ch & 0xffff) + (ch >> 16);
        if (w == 0 || h == 0) return false;
        uint32_t aa = (fmtw >> 12) & 0xf;
        uint32_t sx = (aa == 3 || aa == 4 || aa == 5) ? 2 : 1, sy = (aa == 4 || aa == 5) ? 2 : 1;
        const bool large = w >= 600 && h >= 300;
        const float rs = large ? std::max(1.0f, platform::settings::render_scale()) : 1.0f;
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
        if (!same) end_rendering();
        for (int i = 0; i < 4; i++) bound_color[i] = col[i];
        bound_depth = z; bound_count = n; bound_w = w; bound_h = h;
        return true;
    }

    // ---------------------------------------------------------------- utility passes
    void run_util_pass(GpuImage& dst, VkPipeline pipe, const float* cb4, VkImageView t0, VkImageView t1, VkSampler smp,
                       uint32_t dw, uint32_t dh, bool clear_black = false, const VkRect2D* sc_override = nullptr,
                       bool load_dst = false, const float* edge4 = nullptr) {
        end_rendering();
        begin_cmd();
        // Allocate descriptors & constant buffer BEFORE barrier/CmdBeginRendering so any flush_and_wait() is safe
        VkDescriptorSet ds = 0;
        if (pipe && t0) {
            if (upload_pos + 256 > ARENA) flush_and_wait();
            if (alloc_desc_set(util_set0, ds)) {
                Alloc cba = upload_alloc(64, 256);
                if (cb4) std::memcpy(cba.cpu, cb4, 16); else std::memset(cba.cpu, 0, 16);
                if (edge4) std::memcpy(static_cast<uint8_t*>(cba.cpu) + 16, edge4, 16); else std::memset(static_cast<uint8_t*>(cba.cpu) + 16, 0, 16);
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
        barrier(dst, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo ca{};
        ca.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        ca.imageView = dst.view;
        ca.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        ca.loadOp = clear_black ? VK_ATTACHMENT_LOAD_OP_CLEAR : (load_dst ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE);
        ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        ca.clearValue.color.float32[3] = 1.0f;
        VkRenderingInfo ri{};
        ri.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        ri.renderArea = {{0, 0}, {dw, dh}};
        ri.layerCount = 1;
        ri.colorAttachmentCount = 1;
        ri.pColorAttachments = &ca;
        v.CmdBeginRendering(cmd[frame], &ri);
        if (pipe && t0 && ds) {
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

    static void icon_upload_cb(void* self, int page, int x, int y, int w, int h, const uint32_t* px) {
        static_cast<VulkanBackend*>(self)->icon_upload_one(page, x, y, w, h, px);
    }

    void icon_upload_one(int page, int x, int y, int w, int h, const uint32_t* px) {
        if (page < 0 || page >= platform::overlay::kAtlasPages || w <= 0 || h <= 0 || !px) return;
        if (!icon_page[page].img) {
            if (!create_image(icon_page[page], VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_B8G8R8A8_UNORM,
                              platform::overlay::kAtlasPage, platform::overlay::kAtlasPage, 1, 1, 1,
                              VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT))
                return;
        }
        const uint64_t bytes = uint64_t(w) * uint64_t(h) * 4;
        if (upload_pos + bytes + 256 > ARENA) flush_and_wait();
        barrier(icon_page[page], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        icon_page_copying[page] = true;
        Alloc a = upload_alloc(bytes, 16);
        std::memcpy(a.cpu, px, size_t(bytes));
        VkBufferImageCopy bic{};
        bic.bufferOffset = a.off;
        bic.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        bic.imageOffset = {x, y, 0};
        bic.imageExtent = {uint32_t(w), uint32_t(h), 1};
        v.CmdCopyBufferToImage(cmd[frame], upload.buf, icon_page[page].img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bic);
    }

    void draw_icons(GpuImage& dst, uint32_t ww, uint32_t wh, uint32_t pw, uint32_t ph) {
        end_rendering();
        begin_cmd();
        for (bool& c : icon_page_copying) c = false;
        platform::overlay::atlas_uploads(&icon_upload_cb, this);
        for (int i = 0; i < platform::overlay::kAtlasPages; i++) {
            if (icon_page_copying[i]) {
                barrier(icon_page[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                icon_page_copying[i] = false;
            }
        }
        platform::overlay::Quad q[96];
        const int n = platform::overlay::icon_quads(int(pw), int(ph), q, 96);
        if (n <= 0 || !icon_pso) return;

        // Pre-allocate all descriptor sets in a single batch + reserve upload arena BEFORE CmdBeginRendering
        const uint64_t need = uint64_t(n) * 256 + 256;
        if (upload_pos + need > ARENA) flush_and_wait();
        VkDescriptorSetLayout layouts[96];
        for (int i = 0; i < n; i++) layouts[i] = util_set0;
        VkDescriptorSet raw_sets[96]{};
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, desc_pool[frame], uint32_t(n), layouts};
        if (v.AllocateDescriptorSets(dev, &ai, raw_sets) != VK_SUCCESS) {
            flush_and_wait();
            if (v.AllocateDescriptorSets(dev, &ai, raw_sets) != VK_SUCCESS) return;
        }
        desc_used += uint32_t(n);
        VkDescriptorSet sets[96]{};
        int count = 0;
        const float ox = std::floor((float(ww) - float(pw)) * 0.5f + 0.5f);
        const float oy = std::floor((float(wh) - float(ph)) * 0.5f + 0.5f);
        int last_page = -1;
        for (int i = 0; i < n; i++) {
            const platform::overlay::Quad& k = q[i];
            int page = k.solid ? (last_page >= 0 ? last_page : -1) : k.page;
            if (page < 0) for (int p = 0; p < platform::overlay::kAtlasPages && page < 0; p++) if (icon_page[p].img) page = p;
            VkImageView tv = (page >= 0 && page < platform::overlay::kAtlasPages && icon_page[page].img)
                                 ? icon_page[page].view
                                 : (k.solid ? null_img[1].view : 0);
            if (!tv) continue;
            if (page >= 0) last_page = page;
            VkDescriptorSet ds = raw_sets[count];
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
            sets[count++] = ds;
        }
        if (count == 0) return;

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
        v.CmdBindPipeline(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, icon_pso);
        VkViewport vp{0.0f, float(wh), float(ww), -float(wh), 0.0f, 1.0f};
        VkRect2D sc{{0, 0}, {ww, wh}};
        v.CmdSetViewport(cmd[frame], 0, 1, &vp);
        v.CmdSetScissor(cmd[frame], 0, 1, &sc);
        for (int i = 0; i < count; i++) {
            v.CmdBindDescriptorSets(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, util_layout, 0, 1, &sets[i], 0, nullptr);
            v.CmdDraw(cmd[frame], 4, 1, 0, 0);
        }
        v.CmdEndRendering(cmd[frame]);
    }

    void draw_overlay(GpuImage& dst, uint32_t ww, uint32_t wh, float w, float h, const VkRect2D& present_sc) {
        if (!ww || !wh) return;
        const uint32_t pw = std::max(1u, uint32_t(w * 0.5f * float(ww) + 0.5f));
        const uint32_t ph = std::max(1u, uint32_t(h * 0.5f * float(wh) + 0.5f));
        draw_icons(dst, ww, wh, pw, ph);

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
        if (!made || !ov_pso) return;
        if (made == 1) {
            if (!have_tex) {
                defer_free_image(ov_tex);
                if (!create_image(ov_tex, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_B8G8R8A8_UNORM, cw, ch, 1, 1, 1,
                                  VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT))
                    return;
            }
            const uint64_t bytes = uint64_t(cw) * ch * 4;
            if (upload_pos + bytes + 256 > ARENA) flush_and_wait();
            barrier(ov_tex, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            Alloc a = upload_alloc(bytes, 16);
            std::memcpy(a.cpu, ov_px.data(), size_t(bytes));
            VkBufferImageCopy bic{};
            bic.bufferOffset = a.off;
            bic.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            bic.imageExtent = {cw, ch, 1};
            v.CmdCopyBufferToImage(cmd[frame], upload.buf, ov_tex.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bic);
            barrier(ov_tex, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        float rect[4] = {-w * 0.5f, h * 0.5f, w, h};
        run_util_pass(dst, ov_pso, rect, ov_tex.view, 0, linear_sampler, ww, wh, false, &present_sc, true);
    }

    VkImageView depth_as_color(Surface& s) {
        if (!s.as_color.img) {
            if (!create_image(s.as_color, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_B8G8R8A8_UNORM, s.w, s.h, 1, 1, 1,
                              VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT))
                return null_img[1].view;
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
            if (!create_image(r.res, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, REINT_FMT[mode], s.w, s.h, 1, 1, 1,
                              VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT))
                return null_img[1].view;
            VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, nullptr, 0, r.res.img, VK_IMAGE_VIEW_TYPE_2D, REINT_FMT[mode],
                                     d3d_mapping_to_vk(REINT_MAP[mode]), {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
            if (v.CreateImageView(dev, &vi, nullptr, &r.srv) != VK_SUCCESS) {
                defer_free_image(r.res);
                r.srv = 0;
                return null_img[1].view;
            }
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
            if (!create_image(s.fb_copy, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, s.res.fmt, s.w, s.h, 1, 1, 1,
                              VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT))
                return null_img[1].view;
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
        gowc::linux_compat::set_thread_name("vk shaderc");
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
                // Atomic write via temp file + rename so crashes never leave corrupt SPIR-V on disk
                fs::path tmp = j.path;
                tmp += ".tmp";
                {
                    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
                    if (out) out.write(reinterpret_cast<const char*>(d.spv.data()), std::streamsize(d.spv.size()));
                }
                std::error_code ec;
                fs::rename(tmp, j.path, ec);
                if (ec) fs::remove(tmp, ec);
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
        if (spv.size() < 20 || (spv.size() & 3)) return 0;
        uint32_t magic = 0;
        std::memcpy(&magic, spv.data(), 4);
        if (magic != 0x07230203u) return 0;   // reject truncated/corrupt cached SPIR-V before handing to driver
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
        if (e.spv.size() >= 20 && (e.spv.size() & 3) == 0) {
            uint32_t magic = 0;
            std::memcpy(&magic, e.spv.data(), 4);
            if (magic != 0x07230203u) e.spv.clear();
        } else {
            e.spv.clear();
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
            fs::path tmp = p;
            tmp += ".tmp";
            {
                std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
                if (out) out.write(reinterpret_cast<const char*>(e.spv.data()), std::streamsize(e.spv.size()));
            }
            std::error_code ec;
            fs::rename(tmp, p, ec);
            if (ec) fs::remove(tmp, ec);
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
        if (tx.checked_frame == frame_serial && tx.checked_copy == g_copy_serial) return true;
        tx.checked_frame = frame_serial;
        tx.checked_copy = g_copy_serial;
        return fnv(mem(tx.desc.addr), size) == tx.content;
    }

    VkImageView texture_view(uint32_t unit, uint32_t& dim_out) {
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
        auto it = surfaces.find({t.addr, depth_tex});
        if (it == surfaces.end()) it = surfaces.find({t.addr, !depth_tex});
        if (it != surfaces.end() && !t.cube && t.dim == 2) {
            Surface& s = it->second;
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
        Texture& tx = textures[key];
        uint32_t size = texture_memory_size(t);
        if (tx.res.img && tx.mem_size == size && texture_unchanged(tx, size)) {
            tx.last_use = frame_serial;
            return tx.res.view;
        }
        DecodedTex dt;
        st_tex++;
        if (!decode_texture(t, dt)) return null_for(dim_out);
        VkFormat vf = dxgi_to_vk(dt.fmt);
        const bool is_bc = (vf == VK_FORMAT_BC1_RGBA_UNORM_BLOCK || vf == VK_FORMAT_BC2_UNORM_BLOCK || vf == VK_FORMAT_BC3_UNORM_BLOCK ||
                            vf == VK_FORMAT_BC7_UNORM_BLOCK);
        const uint32_t img_w = is_bc ? ((dt.w + 3) & ~3u) : std::max(1u, dt.w);
        const uint32_t img_h = is_bc ? ((dt.h + 3) & ~3u) : std::max(1u, dt.h);
        const uint32_t img_d = t.dim == 3 ? std::max(1u, dt.d) : 1u;
        const uint32_t img_mips = std::clamp(dt.mips, 1u, max_mip_levels(img_w, img_h, img_d));

        if (!tx.res.img || tx.res.fmt != vf || tx.res.w != img_w || tx.res.h != img_h ||
            tx.res.d != img_d || tx.res.mips != img_mips || tx.res.layers != dt.layers) {
            if (tx.res.img) {
                tex_vram_bytes = tex_vram_bytes >= tx.vram_bytes ? (tex_vram_bytes - tx.vram_bytes) : 0;
                tx.vram_bytes = 0;
                defer_free_image(tx.res);
            }
            VkImageType itype = t.dim == 3 ? VK_IMAGE_TYPE_3D : t.dim == 1 ? VK_IMAGE_TYPE_1D : VK_IMAGE_TYPE_2D;
            VkImageViewType ivtype = t.cube ? VK_IMAGE_VIEW_TYPE_CUBE : t.dim == 3 ? VK_IMAGE_VIEW_TYPE_3D : t.dim == 1 ? VK_IMAGE_VIEW_TYPE_1D : VK_IMAGE_VIEW_TYPE_2D;
            VkFlags iflags = t.cube ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
            if (!create_image(tx.res, itype, ivtype, vf, img_w, img_h, img_d, img_mips, dt.layers,
                              VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                              VK_IMAGE_ASPECT_COLOR_BIT, iflags, d3d_mapping_to_vk(dt.map))) {
                evict_old_textures(true);
                flush_and_wait();
                if (!create_image(tx.res, itype, ivtype, vf, img_w, img_h, img_d, img_mips, dt.layers,
                                  VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                                  VK_IMAGE_ASPECT_COLOR_BIT, iflags, d3d_mapping_to_vk(dt.map)))
                    return null_for(dim_out);
            }
            tx.vram_bytes = tx.res.alloc.size;
            tex_vram_bytes += tx.vram_bytes;
        }

        end_rendering();
        begin_cmd();
        barrier(tx.res, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        // Upload all subresources (layer-major, then mip, matching decode_texture()).
        // Vulkan requires imageExtent <= mip dimensions even for compressed (BC1/BC2/BC3) 2x2 and 1x1 tail mips.
        const uint32_t bc_block = (vf == VK_FORMAT_BC1_RGBA_UNORM_BLOCK) ? 8u : 16u;
        const uint32_t bpp = vk_format_bpp(vf);
        for (uint32_t layer = 0; layer < dt.layers; layer++) {
            for (uint32_t mip = 0; mip < img_mips; mip++) {
                const uint32_t sub_idx = layer * dt.mips + mip;
                if (sub_idx >= dt.sub.size()) break;
                const uint32_t mw = std::max(1u, img_w >> mip);
                const uint32_t mh = std::max(1u, img_h >> mip);
                const uint32_t md = t.dim == 3 ? std::max(1u, img_d >> mip) : 1u;
                const uint64_t need_bytes = is_bc
                    ? (uint64_t((mw + 3) / 4) * ((mh + 3) / 4) * md * bc_block)
                    : (uint64_t(mw) * mh * md * bpp);
                const auto& bytes = dt.sub[sub_idx];
                if (bytes.empty() || need_bytes > ARENA) continue;
                const uint64_t copy_bytes = std::max<uint64_t>(bytes.size(), need_bytes);
                if (copy_bytes > ARENA) continue;
                Alloc a = upload_alloc(copy_bytes, 16);
                std::memcpy(a.cpu, bytes.data(), bytes.size());
                if (copy_bytes > bytes.size()) std::memset(a.cpu + bytes.size(), 0, size_t(copy_bytes - bytes.size()));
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
        tx.content = g_tex_hash ? fnv(mem(t.addr), size) : 0;
        tx.checked_frame = frame_serial; tx.checked_copy = g_copy_serial;
        return tx.res.view;
    }

    VkSampler get_sampler(const VkSamplerCreateInfo& ci) {
        uint64_t key = fnv(&ci, sizeof ci);
        auto it = samplers.find(key);
        if (it != samplers.end()) return it->second;
        if (samplers.size() >= kMaxSamplers)
            return ci.minFilter == VK_FILTER_NEAREST ? nearest_sampler : linear_sampler;
        VkSampler s = 0;
        if (v.CreateSampler(dev, &ci, nullptr, &s) != VK_SUCCESS)
            return ci.minFilter == VK_FILTER_NEAREST ? nearest_sampler : linear_sampler;
        samplers[key] = s;
        return s;
    }

    VkSampler build_sampler(uint32_t unit, bool shadow_cmp) {
        uint32_t b = M_TEXTURE + 0x20 * unit;
        uint32_t addr = reg(b + 8), c0 = reg(b + 0xC), filt = reg(b + 0x14), border = reg(b + 0x1C), fmt = reg(b + 4);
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
        if (shadow_cmp) {
            s.magFilter = VK_FILTER_LINEAR; s.minFilter = VK_FILTER_LINEAR;
            s.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
            s.addressModeU = s.addressModeV = s.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            s.compareEnable = VK_TRUE;
            s.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
            return get_sampler(s);
        }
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
        const float pc = pc_aniso[std::clamp(platform::settings::get(platform::settings::kTextureFilter), 0, 2)];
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
        if (((fmt >> 16) & 0xffff) <= 1) s.maxLod = s.minLod = 0.0f;
        if (s.maxLod < s.minLod) s.maxLod = s.minLod;
        uint8_t ba = uint8_t(border >> 24), br = uint8_t((border >> 16) & 0xff);
        s.borderColor = ba < 128 ? VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK :
                        br >= 128 ? VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE : VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
        return get_sampler(s);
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

    void draw() {
        RsxTimer timer_(g_rsx_times.draw);
        if (ranges.empty() && inline_words.empty() && inline_indices.empty()) return;
        if (!bind_targets()) { st_skipped++; return; }
        draw_serial++;
        st_draws++;

        // ---- programs
        compile_drain();
        bool waiting = false;
        uint32_t start = reg(M_TRANSFORM_PROGRAM_START);
        uint64_t vph = hash_vp(vp_ucode, start);
        const ShaderEntry* vsb = nullptr;
        uint64_t vs_text = 0;
        auto vt = vp_text_hash.find(vph);
        if (vt != vp_text_hash.end() && vs_cache.count(vt->second)) { vs_text = vt->second; vsb = &vs_cache[vs_text]; }
        else if (vt != vp_text_hash.end() && cj_pending.count(vt->second)) { vs_text = vt->second; waiting = true; }
        else if (vt != vp_text_hash.end() && failed_shaders.count(vt->second)) { return; }
        else {
            VpProgram vp = translate_vp(vp_ucode, start);
            bool pend = false;
            vsb = compile_shader(vs_cache, vp.hlsl, true, vs_text, &pend);
            vp_text_hash[vph] = vs_text;
            if (pend) waiting = true;
            else if (!vsb) return;
        }

        uint32_t sp = reg(M_SHADER_PROGRAM);
        uint32_t fp_addr = offset_to_ea(sp & ~3u, (sp & 3) - 1);
        if (!fp_addr) return;
        FpKey fkey{};
        for (int i = 0; i < 16; i++) {
            uint32_t b = M_TEXTURE + 0x20 * i, f = reg(b + 4);
            if (!(reg(b + 0xC) >> 31)) continue;
            fkey.tex_dim[i] = uint8_t(((f >> 2) & 1) ? 4 : ((f >> 4) & 0xf));
            const uint32_t filt = reg(b + 0x14);   // (issue #75) the convolution filter: fp.cpp tex
            if (((filt >> 16) & 0xff) == 7 || ((filt >> 24) & 0xf) == 4) fkey.conv_mask = uint16_t(fkey.conv_mask | 1u << i);
        }
        fkey.ctrl = reg(M_SHADER_CONTROL) & 0xff4e;
        uint32_t fp_size = 0;
        std::vector<uint32_t> consts;
        uint64_t fph = hash_fp(mem(fp_addr), fkey, &fp_size, &consts);
        const ShaderEntry* psb = nullptr;
        uint64_t ps_text = 0;
        auto ft = fp_text_hash.find(fph);
        if (ft != fp_text_hash.end() && ps_cache.count(ft->second)) { ps_text = ft->second; psb = &ps_cache[ps_text]; }
        else if (ft != fp_text_hash.end() && cj_pending.count(ft->second)) { ps_text = ft->second; waiting = true; }
        else if (ft != fp_text_hash.end() && failed_shaders.count(ft->second)) { return; }
        else {
            FpProgram fp = translate_fp(mem(fp_addr), fkey);
            bool pend = false;
            psb = compile_shader(ps_cache, fp.hlsl, false, ps_text, &pend);
            fp_text_hash[fph] = ps_text;
            fp_meta[fph] = std::move(fp);
            if (pend) waiting = true;
            else if (!psb) return;
        }
        if (waiting || !vsb || !psb) { st_waiting++; return; }
        const FpProgram& fpm = fp_meta[fph];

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

        // several DRAW_ARRAYS ranges are one vertex stream on the RSX (the particle builder cuts a triangle list into
        // 256-vertex ranges, splitting triangles): they are drawn as one index list of the vertex numbers
        idx.clear();
        const bool arrays_idx = !indexed && inline_indices.empty() && inline_words.empty() && ranges.size() > 1;
        bool use_index = indexed || !inline_indices.empty() || convert || arrays_idx;
        bool restart_on = (reg(M_RESTART_INDEX_ENABLE) & 1) != 0;
        uint32_t restart = reg(M_RESTART_INDEX);
        bool idx_cached = false;
        uint64_t idx_geo_off = 0;
        uint32_t idx_count = 0, vmin = ~0u, vmax = 0, vcount = 0;
        if (indexed && !convert) {
            uint32_t dma = reg(M_INDEX_DMA);
            uint32_t ia = offset_to_ea(reg(M_INDEX_ADDRESS), dma & 0xf);
            uint32_t elem = ((dma >> 4) & 0xf) == 1 ? 2 : 4;
            uint64_t hash = (uint64_t(elem) << 32) | (restart_on ? restart : 0xFFFFFFFFu);
            uint32_t total = 0;
            for (auto& r : ranges) { hash = fnv(mem(ia + elem * r.first), size_t(r.count) * elem, hash); total += r.count; }
            uint64_t key = hash ^ (uint64_t(total) * 0x9E3779B97F4A7C15ull);
            auto it = idx_cache.find(key);
            if (it != idx_cache.end() && it->second.hash == hash && it->second.count == total) {
                idx_cached = true; idx_geo_off = it->second.off; idx_count = total;
                vmin = it->second.vmin; vmax = it->second.vmax;
                g_rsx_times.idx_hit++;
                if (vmin == ~0u) return;
            } else {
                gather_indices(ia, elem == 2, restart_on, restart);
                g_rsx_times.idx_miss++;
                for (uint32_t val : idx) if (val != 0xFFFFFFFFu) { vmin = std::min(vmin, val); vmax = std::max(vmax, val); }
                uint64_t bytes = uint64_t(idx.size()) * 4;
                if (bytes && bytes <= (16u << 20)) {
                    if (geo_pos + bytes > GEO_SIZE) { flush_and_wait(); idx_cache.clear(); geo_pos = 0; }
                    std::memcpy(geo.ptr + geo_pos, idx.data(), size_t(bytes));
                    idx_cache[key] = IdxEntry{hash, geo_pos, total, vmin, vmax};
                    idx_cached = true; idx_geo_off = geo_pos; idx_count = total;
                    geo_pos = (geo_pos + bytes + 15) & ~15ull;
                }
                if (vmin == ~0u) return;
            }
        } else if (indexed) {
            uint32_t dma = reg(M_INDEX_DMA);
            gather_indices(offset_to_ea(reg(M_INDEX_ADDRESS), dma & 0xf), ((dma >> 4) & 0xf) == 1, restart_on, restart);
        } else if (!inline_indices.empty()) idx = inline_indices;
        else if (convert || arrays_idx) for (auto& r : ranges) for (uint32_t k = 0; k < r.count; k++) idx.push_back(r.first + k);
        if (convert) idx = to_list(idx, prim);
        if (use_index && !idx_cached) {
            for (uint32_t val : idx) if (val != 0xFFFFFFFFu) { vmin = std::min(vmin, val); vmax = std::max(vmax, val); }
            if (vmin == ~0u) return;
        } else if (!use_index && inline_words.empty()) {
            for (auto& r : ranges) { vmin = std::min(vmin, r.first); vmax = std::max(vmax, r.first + r.count - 1); vcount += r.count; }
        }

        // ---- vertex data (raw guest bytes)
        DrawCB cb{};
        uint32_t base_off = reg(M_VERTEX_BASE_OFFSET), base_idx = reg(M_VERTEX_BASE_INDEX);
        uint32_t freq_ops = reg(M_FREQUENCY_DIVIDER);
        static std::vector<uint8_t> inline_vbytes;
        struct VCopy { uint32_t src, at, bytes; };
        struct AttrSrc { uint32_t attr, src, bytes, lo, stride; };
        static std::vector<VCopy> vcopies;
        static std::vector<AttrSrc> asrc;
        inline_vbytes.clear(); vcopies.clear(); asrc.clear();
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
                uint32_t f = reg(M_VERTEX_ARRAY_FORMAT + 4 * i), o = reg(M_VERTEX_ARRAY_OFFSET + 4 * i);
                uint32_t type = f & 0xf, size = (f >> 4) & 0xf, stride = (f >> 8) & 0xff, freq = f >> 16;
                if (!size) { cb.attr[i][2] = 0; continue; }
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
                asrc.push_back({uint32_t(i), uint32_t(first_byte), uint32_t(bytes), lo, stride});
                cb.attr[i][1] = stride;
                cb.attr[i][2] = type | (size << 4) | (1u << 8);
                cb.attr[i][3] = (freq & 0xffff) | ((modulo ? 1u : 0u) << 16);
            }
            std::sort(asrc.begin(), asrc.end(), [](const AttrSrc& x, const AttrSrc& y) { return x.src < y.src; });
            for (size_t k = 0; k < asrc.size();) {
                uint64_t s0 = asrc[k].src, end = uint64_t(asrc[k].src) + asrc[k].bytes;
                size_t e = k + 1;
                while (e < asrc.size() && asrc[e].src <= end) { end = std::max(end, uint64_t(asrc[e].src) + asrc[e].bytes); e++; }
                size_t at = (vsize + 3) & ~size_t(3);
                size_t dest = at + (s0 & 3);
                vsize = dest + size_t(end - s0) + 4;
                vcopies.push_back({uint32_t(s0), uint32_t(dest), uint32_t(end - s0)});
                for (; k < e; k++)
                    cb.attr[asrc[k].attr][0] = uint32_t(int32_t(dest + (asrc[k].src - s0)) - int32_t(asrc[k].lo * asrc[k].stride));
            }
        }
        vsize = std::max<size_t>(vsize, 64);

        std::memcpy(cb.attr_default, attr_default, sizeof attr_default);
        for (int k = 0; k < 4; k++) { cb.vp_scale[k] = regf(M_VIEWPORT_SCALE + 4 * k); cb.vp_offset[k] = regf(M_VIEWPORT_OFFSET + 4 * k); }
        cb.surf[0] = float(bound_w); cb.surf[1] = float(bound_h); cb.surf[2] = 1.0f / bound_lw; cb.surf[3] = 1.0f / bound_lh;
        cb.pc_scale[0] = 1.0f / bound_rs; cb.pc_scale[1] = cb.pc_scale[2] = cb.pc_scale[3] = 0.0f;
        uint32_t win = reg(M_SHADER_WINDOW);
        cb.misc[0] = (origin_bottom() ? 1u : 0u) | ((reg(M_TWO_SIDE_LIGHT) & 1) << 1) | (((win >> 16) & 1) ? 0 : 4) | (((win >> 12) & 1) ? 8 : 0) |
                     ((reg(M_SHADER_PACKER) & 1) && bound_color[0] &&
                      (bound_color[0]->res.fmt == VK_FORMAT_B8G8R8A8_UNORM || bound_color[0]->res.fmt == VK_FORMAT_R8G8B8A8_UNORM) ? 16 : 0);
        // PC (issue #41): additive blends into 8-bit targets get half-level dithering (matches d3d12.cpp)
        static const bool blend_dither = [] { const char* e = std::getenv("GOWC_BLEND_DITHER"); return !e || *e != '0'; }();
        if (blend_dither && (reg(M_BLEND_ENABLE) & 1) && !(cb.misc[0] & 16) && bound_color[0] &&
            (bound_color[0]->res.fmt == VK_FORMAT_B8G8R8A8_UNORM || bound_color[0]->res.fmt == VK_FORMAT_R8G8B8A8_UNORM)) {
            const uint32_t sfc = reg(M_BLEND_SF) & 0xffff, dfc = reg(M_BLEND_DF) & 0xffff, eqc = reg(M_BLEND_EQ) & 0xffff;
            if (dfc != 0 && (sfc == 1 || sfc == 0x302) && eqc == 0x8006) {
                static uint32_t dither_seed = 0;
                cb.misc[0] |= 32u | (sfc == 0x302 ? 64u : 0u) | ((++dither_seed & 0xffffffu) << 8);
            }
        }
        cb.misc[1] = (reg(M_ALPHA_TEST_ENABLE) & 1) ? reg(M_ALPHA_FUNC) : 0;
        cb.misc[2] = reg(M_TRANSFORM_BRANCH_BITS);
        uint32_t uc = reg(M_USER_CLIP), clipm = 0;
        for (int k = 0; k < 6; k++) { uint32_t m = (uc >> (4 * k)) & 0xf; clipm |= (m == 1 ? 1u : m == 2 ? 2u : 0u) << (4 * k); }
        cb.misc[3] = clipm;
        cb.misc_f[0] = (reg(M_ALPHA_REF) & 0xff) / 255.0f;
        cb.misc_f[1] = regf(M_FOG_PARAMS); cb.misc_f[2] = regf(M_FOG_PARAMS + 4); cb.misc_f[3] = float(reg(M_FOG_MODE));

        // ---- textures & samplers (may flush/upload BEFORE we allocate draw descriptors)
        VkImageView tex_views[NTEX];
        VkSampler smp_frag[16], smp_vtx[4], smp_cmp[16];
        for (uint32_t i = 0; i < 16; i++) {
            uint32_t b = M_TEXTURE + 0x20 * i;
            uint32_t dim = fkey.tex_dim[i] ? fkey.tex_dim[i] : 2;
            VkImageView tv = null_img[dim == 1 ? 0 : dim == 3 ? 2 : dim == 4 ? 3 : 1].view;
            smp_frag[i] = nearest_sampler;
            smp_cmp[i] = build_sampler(i, true);
            cb.tex_scale[i][0] = cb.tex_scale[i][1] = cb.tex_scale[i][2] = cb.tex_scale[i][3] = 1.0f;
            cb.tex_info[i][0] = 0xAAE4;
            if (((fpm.tex_used >> i) & 1) && (reg(b + 0xC) >> 31)) {
                tv = texture_view(i, dim);
                smp_frag[i] = build_sampler(i, false);
                uint32_t f = reg(b + 4), rect = reg(b + 0x18), addr = reg(b + 8);
                if ((f >> 8) & 0x40) { cb.tex_scale[i][0] = 1.0f / std::max(1u, rect >> 16); cb.tex_scale[i][1] = 1.0f / std::max(1u, rect & 0xffff); }
                cb.tex_info[i][0] = reg(b + 0x10) & 0xffff;
                cb.tex_info[i][1] = (addr >> 20) & 0xf;
                cb.tex_info[i][2] = addr >> 28;
            }
            tex_views[i] = tv;
        }
        for (uint32_t i = 0; i < 4; i++) { tex_views[16 + i] = null_img[1].view; smp_vtx[i] = nearest_sampler; }

        // ---- PSO key
        PsoKey pk{};
        std::memset(&pk, 0, sizeof pk);
        pk.vs_hash = vs_text; pk.ps_hash = ps_text;
        pk.topo = topo;
        bool strip = (topo == VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP || topo == VK_PRIMITIVE_TOPOLOGY_LINE_STRIP);
        pk.prim_restart = (strip && use_index) ? VK_TRUE : VK_FALSE;
        uint32_t cull = reg(M_CULL_FACE);
        pk.cull = !(reg(M_CULL_ENABLE) & 1) ? VK_CULL_MODE_NONE : cull == 0x404 ? VK_CULL_MODE_FRONT_BIT : cull == 0x405 ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE;
        bool ob = origin_bottom();
        pk.front_face = ((reg(M_FRONT_FACE) == 0x901) != ob) ? VK_FRONT_FACE_COUNTER_CLOCKWISE : VK_FRONT_FACE_CLOCKWISE;
        pk.depth_bias = (reg(M_POLY_OFFSET_FILL) & 1) ? VK_TRUE : VK_FALSE;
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

        VkPipeline pipe = get_pso(pk, vsb->mod, psb->mod);
        if (!pipe) return;

        // ---- reserve upload arena + allocate descriptors (Set 0 + Set 1) BEFORE writing buffers
        const uint64_t fc_size = std::max<uint64_t>(4096, ((fpm.const_offsets.size() * 16 + 255) & ~255ull));
        const uint64_t idx_bytes = (use_index && !idx_cached) ? uint64_t(idx.size()) * 4 : 0;
        // Include worst-case 256-byte alignment padding per upload_alloc so no alloc below can ever flush and reset desc_pool
        const uint64_t need = sizeof vconst + 256 + sizeof cb + 256 + fc_size + 256 + vsize + 256 + idx_bytes + 256;
        if (need > ARENA) {
            gowc::log("[vulkan] skipping oversized draw (%llu bytes > arena)\n", (unsigned long long)need);
            st_skipped++;
            return;
        }
        if (upload_pos + need > ARENA) flush_and_wait();
        VkDescriptorSet sets[2] = {};
        if (!alloc_desc_sets2(rsx_set0, rsx_set1, sets)) return;

        if (vconst_dirty) {
            Alloc a = upload_alloc(sizeof vconst, 256);
            std::memcpy(a.cpu, vconst, sizeof vconst);
            vconst_off = a.off;
            vconst_dirty = false;
        }
        Alloc cba = upload_alloc(sizeof cb, 256);
        std::memcpy(cba.cpu, &cb, sizeof cb);

        Alloc fca = upload_alloc(fc_size, 256);
        float* fc = reinterpret_cast<float*>(fca.cpu);
        std::memset(fc, 0, size_t(fc_size));
        for (size_t k = 0; k < fpm.const_offsets.size() && k < 256; k++) {
            for (int c = 0; c < 4; c++) {
                const uint8_t* p = mem(fp_addr + fpm.const_offsets[k] + 4 * c);
                uint32_t val = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
                val = (val << 16) | (val >> 16);
                std::memcpy(&fc[4 * k + c], &val, 4);
            }
        }

        // Align SSBO to 256 bytes to satisfy minStorageBufferOffsetAlignment on all Vulkan drivers
        Alloc vba = upload_alloc(vsize, 256);
        if (!inline_vbytes.empty()) std::memcpy(vba.cpu, inline_vbytes.data(), inline_vbytes.size());
        else if (vcopies.empty()) std::memset(vba.cpu, 0, 64);
        for (auto& c : vcopies) std::memcpy(vba.cpu + c.at, mem(c.src), c.bytes);

        Alloc ia{};
        if (use_index && !idx_cached) {
            ia = upload_alloc(idx_bytes, 16);
            std::memcpy(ia.cpu, idx.data(), size_t(idx_bytes));
        }

        // ---- descriptors (Set 0 + Set 1)
        VkDescriptorBufferInfo ubos[3] = {
            {upload.buf, vconst_off, sizeof vconst},
            {upload.buf, cba.off, sizeof cb},
            {upload.buf, fca.off, fc_size},
        };
        VkDescriptorImageInfo img_infos[NTEX];
        for (uint32_t i = 0; i < NTEX; i++) img_infos[i] = {0, tex_views[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkDescriptorImageInfo smp_infos[36];
        for (uint32_t i = 0; i < 16; i++) smp_infos[i] = {smp_frag[i], 0, VK_IMAGE_LAYOUT_UNDEFINED};
        for (uint32_t i = 0; i < 4; i++) smp_infos[16 + i] = {smp_vtx[i], 0, VK_IMAGE_LAYOUT_UNDEFINED};
        for (uint32_t i = 0; i < 16; i++) smp_infos[20 + i] = {smp_cmp[i], 0, VK_IMAGE_LAYOUT_UNDEFINED};
        VkDescriptorBufferInfo vb_info{upload.buf, vba.off, vsize};

        VkWriteDescriptorSet ws[4]{};
        ws[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sets[0], shaderc::kBaseBuffer, 0, 3, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, ubos, nullptr};
        ws[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sets[0], shaderc::kBaseTexture, 0, NTEX, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, img_infos, nullptr, nullptr};
        ws[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sets[0], shaderc::kBaseSampler, 0, 36, VK_DESCRIPTOR_TYPE_SAMPLER, smp_infos, nullptr, nullptr};
        ws[3] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sets[1], shaderc::kBaseTexture, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &vb_info, nullptr};
        v.UpdateDescriptorSets(dev, 4, ws, 0, nullptr);

        // ---- record draw
        begin_rendering_targets();
        v.CmdBindPipeline(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        v.CmdBindDescriptorSets(cmd[frame], VK_PIPELINE_BIND_POINT_GRAPHICS, rsx_layout, 0, 2, sets, 0, nullptr);

        // Negative viewport height aligns D3D12 clip-space (+Y up) 1:1 with Vulkan framebuffer (+Y down)!
        VkViewport vp{0.0f, float(bound_h), float(bound_w), -float(bound_h), 0.0f, 1.0f};
        VkRect2D sc = scissor_rect();
        v.CmdSetViewport(cmd[frame], 0, 1, &vp);
        v.CmdSetScissor(cmd[frame], 0, 1, &sc);

        uint32_t bc = reg(M_BLEND_COLOR);
        float bf[4] = {((bc >> 16) & 0xff) / 255.0f, ((bc >> 8) & 0xff) / 255.0f, (bc & 0xff) / 255.0f, (bc >> 24) / 255.0f};
        v.CmdSetBlendConstants(cmd[frame], bf);
        v.CmdSetStencilReference(cmd[frame], VK_STENCIL_FACE_FRONT_AND_BACK, reg(M_STENCIL_REF) & 0xff);
        if (pk.depth_bias) v.CmdSetDepthBias(cmd[frame], regf(M_POLY_OFFSET_BIAS), 0.0f, regf(M_POLY_OFFSET_SCALE));
        else v.CmdSetDepthBias(cmd[frame], 0.0f, 0.0f, 0.0f);

        if (use_index && idx_cached) {
            v.CmdBindIndexBuffer(cmd[frame], geo.buf, idx_geo_off, VK_INDEX_TYPE_UINT32);
            v.CmdDrawIndexed(cmd[frame], idx_count, 1, 0, int32_t(base_idx), 0);
        } else if (use_index) {
            v.CmdBindIndexBuffer(cmd[frame], upload.buf, ia.off, VK_INDEX_TYPE_UINT32);
            v.CmdDrawIndexed(cmd[frame], uint32_t(idx.size()), 1, 0, int32_t(base_idx), 0);
        } else if (!inline_words.empty()) {
            v.CmdDraw(cmd[frame], vcount, 1, 0, 0);
        } else {
            for (auto& r : ranges) v.CmdDraw(cmd[frame], r.count, 1, r.first + base_idx, 0);
        }

        for (uint32_t i = 0; i < bound_count; i++) if (bound_color[i]) bound_color[i]->last_write = draw_serial;
        if (bound_depth) bound_depth->last_write = draw_serial;
    }

    // ---------------------------------------------------------------- readbacks & screenshots
    void queue_readbacks() {
        for (auto& [k, sf] : surfaces) {
            if (sf.depth || sf.scale != 1.0f || is_local(sf.addr) || sf.last_write <= sf.rb_serial || uint64_t(sf.w) * sf.h > 512 * 512) continue;
            uint32_t bpp = vk_format_bpp(sf.res.fmt), unit = (bpp == 8) ? 2 : 4;
            if (bpp != 4 && bpp != 8 && bpp != 16) continue;
            sf.rb_serial = sf.last_write;
            Readback r{};
            if (!create_buffer(r.buf, uint64_t(sf.w) * sf.h * bpp, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true))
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
        const uint64_t safe = completed_serial;
        for (auto it = readbacks.begin(); it != readbacks.end();) {
            if (it->serial > safe) { ++it; continue; }
            uint32_t row = std::min(it->w * it->bpp, it->pitch);
            for (uint32_t y = 0; y < it->h; y++) {
                const uint8_t* s = it->buf.ptr + size_t(y) * it->w * it->bpp;
                uint8_t* d = mem(it->addr + y * it->pitch);
                if (it->unit == 4) for (uint32_t x = 0; x + 4 <= row; x += 4) { uint32_t val; std::memcpy(&val, s + x, 4); val = __builtin_bswap32(val); std::memcpy(d + x, &val, 4); }
                else for (uint32_t x = 0; x + 2 <= row; x += 2) { uint16_t val; std::memcpy(&val, s + x, 2); val = __builtin_bswap16(val); std::memcpy(d + x, &val, 2); }
            }
            defer_free_buffer(it->buf);
            it = readbacks.erase(it);
        }
    }

    bool save_shot_path(VkImage img, VkFormat img_fmt, VkImageLayout& cur_layout, uint32_t w, uint32_t h,
                        const char* path_utf8, uint32_t* out_w = nullptr, uint32_t* out_h = nullptr) {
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
        const bool swap_rb = (img_fmt == VK_FORMAT_R8G8B8A8_UNORM || img_fmt == VK_FORMAT_R8G8B8A8_SRGB);
        if (swap_rb) {
            const uint8_t* src = rb.ptr;
            uint8_t* dst = &bmp[54];
            for (size_t i = 0; i < size_t(bytes); i += 4) {
                dst[i + 0] = src[i + 2];
                dst[i + 1] = src[i + 1];
                dst[i + 2] = src[i + 0];
                dst[i + 3] = src[i + 3];
            }
        } else {
            std::memcpy(&bmp[54], rb.ptr, size_t(bytes));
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
    evict_old_textures();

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
            double per = 1000.0 / double(platform::timebase_freq()) / double(std::max<uint64_t>(1, n - f_prev));
            gowc::log("[perf] frame %llu: %.1f fps, %llu draws/frame, longest frame %.1f ms | rsx ms/frame: draw %.1f, sem wait %.1f, hole wait %.1f, flip %.1f\n",
                      (unsigned long long)n, fps, (unsigned long long)dpf, gap_max,
                      g_rsx_times.draw * per, g_rsx_times.sem * per, g_rsx_times.jts * per, g_rsx_times.flip * per);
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
    float edge[4] = {0, 0, 0, 0};   // (issue #104: the present's smallest uv, as the D3D12 renderer's flip)
    auto it = surfaces.find({addr, false});
    if (it != surfaces.end()) {
        barrier(it->second.res, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        srv = it->second.res.view;
        if (it->second.scale > 1.001f && it->second.w && it->second.h) {
            const float n = std::ceil(0.5f * it->second.scale) + 0.5f;
            edge[0] = n / float(it->second.w);
            edge[1] = n / float(it->second.h);
        }
    } else if (db.width && db.height) {
        TexDesc t{}; t.addr = addr; t.format = 0x85; t.linear = true; t.w = db.width; t.h = db.height; t.pitch = db.pitch; t.mips = 1;
        DecodedTex dt;
        if (decode_texture(t, dt) && !dt.sub.empty()) {
            VkFormat vf = dxgi_to_vk(dt.fmt);
            if (!mem_display.img || mem_display.w != db.width || mem_display.h != db.height || mem_display.fmt != vf) {
                defer_free_image(mem_display);
                if (!create_image(mem_display, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, vf, db.width, db.height, 1, 1, 1,
                                  VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT))
                    mem_display = GpuImage{};
            }
            if (mem_display.img) {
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
    }

    // Reserve plenty of upload/descriptor headroom BEFORE AcquireNextImageKHR so present passes
    // (blit + icons + 4K overlay) never trigger flush_and_wait() while sem_avail[frame] is pending.
    if (upload_pos > ARENA - (48ull << 20) || desc_used + 128 > kMaxDescSets) {
        flush_and_wait();
    }

    // Acquire destination image (swapchain or offscreen target)
    uint32_t img_idx = 0;
    bool using_swap = false;
    if (windowed) {
        uint32_t ww = 0, wh = 0;
        platform::window::client_size(ww, wh);
        const bool vsync = platform::settings::get(platform::settings::kVSync) != 0;
        if (ww && wh && (!swapchain || ww != win_w || wh != win_h || vsync != swap_vsync)) {
            flush_and_wait();
            recreate_swapchain(ww, wh);
        }
        if (swapchain && ww && wh) {
            VkResult ar = v.AcquireNextImageKHR(dev, swapchain, ~0ull, sem_avail[frame], 0, &img_idx);
            if (ar == VK_ERROR_OUT_OF_DATE_KHR) {
                flush_and_wait();
                if (recreate_swapchain(ww, wh) && swapchain)
                    ar = v.AcquireNextImageKHR(dev, swapchain, ~0ull, sem_avail[frame], 0, &img_idx);
            }
            using_swap = (ar == VK_SUCCESS || ar == VK_SUBOPTIMAL_KHR);
        }
    }

    const bool can_present = using_swap || (!windowed && offscreen_target.img);
    GpuImage dst_wrap{};
    VkImage dst_img = 0;
    VkFormat dst_fmt = VK_FORMAT_B8G8R8A8_UNORM;
    VkImageLayout* dst_layout = nullptr;
    if (using_swap) {
        dst_wrap.img = swap_imgs[img_idx];
        dst_wrap.view = swap_views[img_idx];
        dst_wrap.fmt = swap_fmt;
        dst_wrap.layout = swap_layouts[img_idx];
        dst_wrap.aspect = VK_IMAGE_ASPECT_COLOR_BIT;
        dst_wrap.w = win_w; dst_wrap.h = win_h; dst_wrap.mips = 1; dst_wrap.layers = 1;
        dst_img = swap_imgs[img_idx];
        dst_fmt = swap_fmt;
        dst_layout = &swap_layouts[img_idx];
    } else if (!windowed && offscreen_target.img) {
        dst_wrap = offscreen_target;
        dst_img = offscreen_target.img;
        dst_fmt = offscreen_target.fmt;
        dst_layout = &offscreen_target.layout;
    }

    // Optional GOWC_SHOT=frame[:count] / GOWC_SHOT_EVERY=N diagnostic BMP capture + PC harness shot
    static const uint64_t shot_at = [] { const char* e = std::getenv("GOWC_SHOT"); return e ? std::strtoull(e, nullptr, 10) : 0ull; }();
    static const uint64_t shot_n = [] { const char* e = std::getenv("GOWC_SHOT"); const char* c = e ? std::strchr(e, ':') : nullptr; return c ? std::max<uint64_t>(1, std::strtoull(c + 1, nullptr, 10)) : 1ull; }();
    static const uint64_t shot_every = [] { const char* e = std::getenv("GOWC_SHOT_EVERY"); return e ? std::strtoull(e, nullptr, 10) : 0ull; }();
    const uint64_t fn = g.flip_count.load() + 1;
    const bool want_shot = can_present && ((shot_at && fn >= shot_at && fn < shot_at + shot_n) || (shot_every && fn % shot_every == 0));
    std::string hp;
    const bool want_harness_shot = gowc::harness::shot_wanted(hp);

    if (can_present) {
        // Letterboxed present blit clipped to exact letterbox rect (issue #53: clean ultrawide bars)
        // (PC feature, wide screens: platform/pc_wide.h) the picture holds a wider view, stretched sideways; the
        // overlay stays in the 16:9 rectangle
        const float wa = float(win_w) / float(std::max(1u, win_h));
        auto letterbox = [&](float sa, float& w, float& h) -> VkRect2D {
            w = 2.0f; h = 2.0f;
            if (wa > sa) w = 2.0f * sa / wa; else h = 2.0f * wa / sa;
            const int32_t sx0 = std::clamp(int32_t((1.0f - w * 0.5f) * 0.5f * float(win_w)), 0, int32_t(win_w));
            const int32_t sy0 = std::clamp(int32_t((1.0f - h * 0.5f) * 0.5f * float(win_h)), 0, int32_t(win_h));
            const int32_t sx1 = std::clamp(int32_t((1.0f + w * 0.5f) * 0.5f * float(win_w)), sx0, int32_t(win_w));
            const int32_t sy1 = std::clamp(int32_t((1.0f + h * 0.5f) * 0.5f * float(win_h)), sy0, int32_t(win_h));
            return VkRect2D{{sx0, sy0}, {uint32_t(sx1 - sx0), uint32_t(sy1 - sy0)}};
        };
        float w, h, ow, oh;
        const VkRect2D present_sc = letterbox(g.display_aspect.load() * platform::wide::factor(), w, h);
        const VkRect2D overlay_sc = letterbox(g.display_aspect.load(), ow, oh);
        float rect[4] = {-w * 0.5f, h * 0.5f, w, h};
        const bool fxaa = platform::settings::get(platform::settings::kAntiAliasing) != 0;
        run_util_pass(dst_wrap, srv ? (fxaa ? fxaa_pso : blit_pso) : 0, rect, srv, 0, linear_sampler, win_w, win_h, true, &present_sc, false, edge);
        const uint64_t ov_t0 = platform::timebase();
        draw_overlay(dst_wrap, win_w, win_h, ow, oh, overlay_sc);
        platform::overlay::frame_timing(double(platform::timebase() - ov_t0) * 1000.0 / double(platform::timebase_freq()));
        *dst_layout = dst_wrap.layout;
    }

    // Submit & present (with spec-clean sem_avail -> readback -> swap_sem_done ordering for windowed shots)
    bool waited_avail = false;
    const bool any_shot = (want_shot || want_harness_shot) && can_present && (!using_swap || swap_can_transfer_src);
    if (any_shot && using_swap) {
        end_rendering();
        v.EndCommandBuffer(cmd[frame]);
        cmd_open = false;
        v.ResetFences(dev, 1, &frame_fence[frame]);
        VkFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 1, &sem_avail[frame], &wait_stage, 1, &cmd[frame], 0, nullptr};
        v.QueueSubmit(queue, 1, &si, frame_fence[frame]);
        submit_serial++;
        frame_submit_serial[frame] = submit_serial;
        wait_gpu();
        waited_avail = true;
        v.ResetCommandPool(dev, cmd_pool[frame], 0);
        v.ResetDescriptorPool(dev, desc_pool[frame], 0);
        desc_used = 0;
        upload_pos = 0;
        vconst_dirty = true;
        begin_cmd();
    }
    if (want_shot && any_shot) {
        char path[96];
        std::snprintf(path, sizeof path, "shot_%llu.bmp", (unsigned long long)fn);
        save_shot_path(dst_img, dst_fmt, *dst_layout, win_w, win_h, path);
    }
    if (want_harness_shot) {
        uint32_t hw = 0, hh = 0;
        const bool shot_ok = any_shot && save_shot_path(dst_img, dst_fmt, *dst_layout, win_w, win_h, hp.c_str(), &hw, &hh);
        gowc::harness::shot_done(shot_ok, hw, hh);
    }

    if (using_swap) {
        barrier_raw(dst_img, VK_IMAGE_ASPECT_COLOR_BIT, *dst_layout, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, 1, 1);
    }
    end_rendering();
    v.EndCommandBuffer(cmd[frame]);
    cmd_open = false;

    v.ResetFences(dev, 1, &frame_fence[frame]);
    VkFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    const bool wait_avail = using_swap && !waited_avail;
    VkSemaphore done_sem = (using_swap && img_idx < swap_sem_done.size()) ? swap_sem_done[img_idx] : 0;
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr,
                    wait_avail ? 1u : 0u, wait_avail ? &sem_avail[frame] : nullptr, wait_avail ? &wait_stage : nullptr,
                    1, &cmd[frame],
                    done_sem ? 1u : 0u, done_sem ? &done_sem : nullptr};
    v.QueueSubmit(queue, 1, &si, frame_fence[frame]);
    frame_submit_serial[frame] = ++submit_serial;

    if (using_swap && done_sem) {
        VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, nullptr, 1, &done_sem, 1, &swapchain, &img_idx, nullptr};
        VkResult pr = v.QueuePresentKHR(queue, &pi);
        if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR) {
            uint32_t ww = 0, wh = 0;
            platform::window::client_size(ww, wh);
            if (ww && wh) recreate_swapchain(ww, wh);
        }
    } else if (windowed) {
        std::this_thread::sleep_for(std::chrono::milliseconds(8));   // minimized / no swapchain: avoid busy-spin
    }

    // Advance to next frame slot & wait on its fence
    frame = (frame + 1) % FRAMES;
    v.WaitForFences(dev, 1, &frame_fence[frame], VK_TRUE, ~0ull);
    if (frame_submit_serial[frame] > completed_serial) completed_serial = frame_submit_serial[frame];
    v.ResetCommandPool(dev, cmd_pool[frame], 0);
    v.ResetDescriptorPool(dev, desc_pool[frame], 0);
    desc_used = 0;
    upload_pos = 0;
    vconst_dirty = true;
    frame_serial++;
    begin_cmd();
    collect_graveyard();
}

}  // namespace

Backend* create_vulkan_backend() {
    auto* b = new VulkanBackend;
    if (b->ok) return b;
    gowc::log("[vulkan] Vulkan backend unavailable: falling back to null backend\n");
    delete b;
    return create_null_backend();
}

}  // namespace gowc::rsx
#endif
