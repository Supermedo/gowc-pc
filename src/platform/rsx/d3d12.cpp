// SuperMedo God of War Collection PC - RSX: Direct3D 12 renderer (from SuperMedo's God of War: Ascension port).
// Surfaces (render targets) live on the GPU keyed by PS3 address; textures are decoded from PS3 memory and
// checked for changes by content hash (once per frame, and again after RSX memory copies); RSX shaders are
// translated to HLSL and compiled once (cached on disk next to the exe); vertex attributes are pulled in the
// vertex shader from the raw big-endian bytes.
#ifdef _WIN32
#define WIDL_EXPLICIT_AGGREGATE_RETURNS
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
#include "platform/rsx/gcm_state.h"
#include "platform/rsx/rsx.h"
#include "platform/rsx/shaders.h"
#include "platform/rsx/tex.h"
#include "platform/rsx/upscale.h"   // PC: DLSS / FSR
#include "platform/pc_overlay.h"
#include "platform/pc_wide.h"
#include "platform/settings.h"
#include "platform/window.h"

using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;

namespace gowc::rsx {
namespace {

#define HR(x) do { HRESULT hr_ = (x); if (FAILED(hr_)) { gowc::log("[d3d12] %s failed: %08lx (%s:%d)\n", #x, (unsigned long)hr_, __FILE__, __LINE__); die(); } } while (0)
// (PC: a removed device's cause into gowc.log. DRED page-fault data is always on; GOWC_DRED=1 also records the
// command breadcrumbs, which cost a little, so the unfinished list's next operation can be named.)
ID3D12Device* g_dred_dev = nullptr;
void log_removed() {
    if (!g_dred_dev) return;
    const HRESULT why = g_dred_dev->GetDeviceRemovedReason();
    if (why == S_OK) return;
    gowc::log("[d3d12] device removed, reason %08lx\n", (unsigned long)why);
    ComPtr<ID3D12DeviceRemovedExtendedData> dred;
    if (FAILED(g_dred_dev->QueryInterface(IID_PPV_ARGS(&dred)))) return;
    D3D12_DRED_PAGE_FAULT_OUTPUT pf{};
    if (SUCCEEDED(dred->GetPageFaultAllocationOutput(&pf)) && pf.PageFaultVA) {
        gowc::log("[d3d12] GPU page fault at %016llx\n", (unsigned long long)pf.PageFaultVA);
        int k = 0;
        for (auto* n = pf.pHeadExistingAllocationNode; n && k < 8; n = n->pNext, ++k)
            gowc::log("[d3d12]   live allocation there: type %d %s\n", int(n->AllocationType), n->ObjectNameA ? n->ObjectNameA : "");
        k = 0;
        for (auto* n = pf.pHeadRecentFreedAllocationNode; n && k < 8; n = n->pNext, ++k)
            gowc::log("[d3d12]   freed allocation there: type %d %s\n", int(n->AllocationType), n->ObjectNameA ? n->ObjectNameA : "");
    }
    D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT bc{};
    if (SUCCEEDED(dred->GetAutoBreadcrumbsOutput(&bc))) {
        for (auto* n = bc.pHeadAutoBreadcrumbNode; n; n = n->pNext) {
            const UINT done = n->pLastBreadcrumbValue ? *n->pLastBreadcrumbValue : 0;
            if (done >= n->BreadcrumbCount) continue;   // (a finished list)
            gowc::log("[d3d12] unfinished command list: %u of %u operations done, next operation %d\n", done, n->BreadcrumbCount,
                      n->pCommandHistory ? int(n->pCommandHistory[done]) : -1);
        }
    }
}
[[noreturn]] void die() { log_removed(); gowc::fatal("[d3d12] Direct3D 12 error (details in gowc.log)"); }

constexpr int FRAMES = 3;
constexpr uint64_t ARENA = 96ull << 20;           // upload bytes per frame
constexpr uint64_t GEO_SIZE = 256ull << 20;       // converted index buffers kept across frames (see idx_cache)
constexpr uint32_t SRV_PER_FRAME = 60000;
constexpr uint32_t NTEX = 20;                     // t0-15 fragment, t16-19 vertex

// register helpers (method byte offset -> value)
inline uint32_t reg(uint32_t m) { return regs[m >> 2]; }
inline float regf(uint32_t m) { float f; uint32_t v = regs[m >> 2]; memcpy(&f, &v, 4); return f; }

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

// ---------------------------------------------------------------- window (platform/window.cpp)
HWND game_hwnd() { return static_cast<HWND>(platform::window::hwnd()); }
void window_size(uint32_t& w, uint32_t& h) { platform::window::client_size(w, h); }

// ---------------------------------------------------------------- descriptor allocators
struct CpuHeap {
    ComPtr<ID3D12DescriptorHeap> heap;
    uint32_t inc = 0, next = 0, cap = 0;
    std::vector<uint32_t> free_list;
    D3D12_CPU_DESCRIPTOR_HANDLE base{};
    void init(ID3D12Device* dev, D3D12_DESCRIPTOR_HEAP_TYPE t, uint32_t n) {
        D3D12_DESCRIPTOR_HEAP_DESC d{t, n, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
        HR(dev->CreateDescriptorHeap(&d, IID_PPV_ARGS(&heap)));
        inc = dev->GetDescriptorHandleIncrementSize(t);
        base = heap->GetCPUDescriptorHandleForHeapStart();
        cap = n;
    }
    uint32_t alloc() {
        if (!free_list.empty()) { uint32_t i = free_list.back(); free_list.pop_back(); return i; }
        if (next >= cap) { gowc::log("[d3d12] CPU descriptor heap full\n"); die(); }
        return next++;
    }
    void release(uint32_t i) { free_list.push_back(i); }
    D3D12_CPU_DESCRIPTOR_HANDLE at(uint32_t i) const { return {base.ptr + SIZE_T(i) * inc}; }
};

// ---------------------------------------------------------------- resources
struct Surface {
    ComPtr<ID3D12Resource> res;
    uint32_t addr = 0, pitch = 0, w = 0, h = 0;
    uint32_t rsx_fmt = 0;        // color: 1..16, depth: 0x100 | 1 (Z16) / 2 (Z24S8)
    DXGI_FORMAT fmt = DXGI_FORMAT_UNKNOWN, srv_fmt = DXGI_FORMAT_UNKNOWN;
    bool depth = false;
    D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
    uint32_t view = ~0u, srv = ~0u;   // RTV/DSV index, SRV index
    uint64_t last_write = 0;          // draw serial of the last write
    uint64_t last_fp = 0;             // fragment program of the last draw into it (diagnostics)
    // Z24S8 sampled with a 32-bit color format: the packed words as texels (A,R,G = depth bits 23-0, B = stencil)
    ComPtr<ID3D12Resource> as_color;
    D3D12_RESOURCE_STATES as_color_state = D3D12_RESOURCE_STATE_COMMON;
    uint32_t as_color_rtv = ~0u, as_color_srv = ~0u, stencil_srv = ~0u;
    uint64_t as_color_serial = ~0ull;  // last_write it was converted from
    // sampled while bound as a render target (feedback loop): a copy taken before the draw
    ComPtr<ID3D12Resource> fb_copy;
    D3D12_RESOURCE_STATES fb_state = D3D12_RESOURCE_STATE_COMMON;
    uint32_t fb_srv = ~0u;
    uint64_t rb_serial = 0;            // last_write already copied back to guest memory
    float scale = 1;                   // PC render resolution: the resource is this many times the game's size
    uint32_t made_at = 1;              // the RenderScale setting it was made under (a change remakes the targets; with
                                       // PC upscaling on: the upscaler's configuration, ups::scale_gen)
    // (PC, upscaling) gw x gh: the game's size it was made for (samples); content: the scale its picture was
    // last drawn at (the upscaler's scene, at the render size, in a target made at the output size: the top-left
    // part); aa: last drawn with the antialias mode (aa_depth: the depth buffer then); stencil_clear: its last stencil
    // clear value
    uint32_t gw = 0, gh = 0;
    float content = 1;
    bool aa = false;
    uint32_t aa_depth = 0;
    uint8_t stencil_clear = 0;
    // an A8R8G8B8 target sampled with a format of another bit layout: its words reinterpreted (see reinterpret)
    struct Reinterp {
        ComPtr<ID3D12Resource> res;
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
        uint32_t rtv = ~0u, srv = ~0u;
        uint64_t serial = ~0ull;
    } reint[2];
};

struct Texture {
    ComPtr<ID3D12Resource> res;
    uint32_t srv = ~0u;
    TexDesc desc;
    uint32_t mem_size = 0;
    uint64_t content = 0;        // hash of the PS3 bytes it was decoded from
    uint64_t checked_frame = ~0ull, checked_copy = 0;   // when content was last compared with memory
    uint64_t last_use = 0;
};

struct ShaderBlob { std::vector<uint8_t> code; };

// draw log frame (diagnostics): GOWC_DRAWLOG=frame, or GOWC_DRAWLOG=auto[:draws[:after]] = from the frame after the first frame
// past `after` (1000) with that many draws (default 300) until a logged frame is that heavy (see flip)
static uint64_t g_drawlog_frame = [] {
    const char* e = std::getenv("GOWC_DRAWLOG");
    return e && strncmp(e, "auto", 4) ? strtoull(e, nullptr, 10) : 0ull;
}();
static bool drawlog_now() { return g_drawlog_frame && g.flip_count.load() + 1 == g_drawlog_frame; }
// GOWC_CAPTURE=frame:first:last[:step] draw (diagnostics: render targets after each draw; frame 0 = the draw-log
// frame); GOWC_DRAWLOG_FILE's "k first last step" sets the draws too
static uint32_t g_cap[4] = {0, 0, 0, 1};
static bool g_cap_on = [] { if (const char* e = std::getenv("GOWC_CAPTURE")) { if (sscanf(e, "%u:%u:%u:%u", &g_cap[0], &g_cap[1], &g_cap[2], &g_cap[3]) < 4) g_cap[3] = 1; return true; } return false; }();

struct DrawRange { uint32_t first, count; };

// Texture change detection. The Ascension renderer used the guest reservation's write watch; here PS3 memory is
// the game's own arena (no MEM_WRITE_WATCH), so a texture's bytes are hashed when it is first used in a frame and
// again whenever the RSX itself wrote PS3 memory since (NV0039 copies, 2D blits: g_copy_serial).
// GOWC_TEX_HASH=0 trusts uploaded textures forever (diagnostics / measuring the hashing cost).
uint64_t g_copy_serial = 1;
const bool g_tex_hash = [] { const char* e = std::getenv("GOWC_TEX_HASH"); return !e || *e != '0'; }();

class D3D12Backend final : public Backend {
public:
    const char* name() override { return "d3d12"; }

    bool ok = false;   // device and swap chain created (else the null backend is used)
    D3D12Backend() { ok = init(); }

    // ---------------------------------------------------------------- methods
    void reset() override {
        memset(vp_ucode, 0, sizeof vp_ucode);
        memset(vconst, 0, sizeof vconst);
        for (int i = 0; i < 16; i++) { attr_default[i][0] = attr_default[i][1] = attr_default[i][2] = 0; attr_default[i][3] = 1; }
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
            memcpy(&vconst[idx][k & 3], &arg, 4);
            vconst_dirty = true;
            if (k == 31) const_load += 8;
            return;
        }
        if (m >= M_VERTEX_DATA4F && m < M_VERTEX_DATA4F + 256) { uint32_t i = (m - M_VERTEX_DATA4F) >> 2; memcpy(&attr_default[i / 4][i % 4], &arg, 4); return; }
        if (m >= M_VERTEX_DATA3F && m < M_VERTEX_DATA3F + 256) { uint32_t i = (m - M_VERTEX_DATA3F) >> 2; if (i % 4 < 3) memcpy(&attr_default[i / 4][i % 4], &arg, 4); if (i % 4 == 2) attr_default[i / 4][3] = 1; return; }
        if (m >= M_VERTEX_DATA2F && m < M_VERTEX_DATA2F + 128) { uint32_t i = (m - M_VERTEX_DATA2F) >> 2; memcpy(&attr_default[i / 2][i % 2], &arg, 4); if (i % 2) { attr_default[i / 2][2] = 0; attr_default[i / 2][3] = 1; } return; }
        if (m >= M_VERTEX_DATA1F && m < M_VERTEX_DATA1F + 64) { uint32_t i = (m - M_VERTEX_DATA1F) >> 2; memcpy(&attr_default[i][0], &arg, 4); attr_default[i][1] = attr_default[i][2] = 0; attr_default[i][3] = 1; return; }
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
                // ZPASS pixel count: a running count of samples since CLEAR_REPORT_VALUE, read by GET_REPORT. The game
                // brackets occlusion tests with two reports and uses the difference (0 = hidden), so every draw while
                // counting is enabled adds to it (each counts as visible; occlusion culling is only an optimization)
                if (reg(M_ZPASS_ENABLE) & 1) {
                    uint64_t n = inline_indices.size() + inline_words.size();
                    for (auto& r : ranges) n += r.count;
                    zpass += uint32_t(std::max<uint64_t>(n, 1) * 16);
                }
                draw(); prim = 0;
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

    void sync() override {}

    uint32_t zpass = 0;   // ZPASS_PIXEL_CNT counter (see M_BEGIN_END)
    uint32_t report_value(uint32_t type) override { return type == 1 ? zpass : 0x00100000; }
    void clear_report(uint32_t type) override { if (type == 1) zpass = 0; }

    void after_cpu_copy(uint32_t dst, uint32_t len, uint32_t lines, int32_t pout) override {
        (void)dst; (void)len; (void)lines; (void)pout;
        g_copy_serial++;   // textures are compared with memory again before their next use
    }

    // NV3089 with a render target as the source: copy on the GPU into the surface at the destination
    // (created on demand, one row of the destination pitch wide) so later texture reads find it
    static uint32_t surface_bpp(uint32_t f) { return f <= 3 ? 2 : f == 9 ? 1 : f == 10 ? 2 : f == 11 ? 8 : f == 12 ? 16 : 4; }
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
    bool bound_color_has(const Surface* s) const { for (auto* c : bound_color) if (c == s) return true; return false; }
    bool gpu_blit(const Blit& b) override {
        uint32_t sx, sy;
        Surface* src = containing_surface(b.src, &sx, &sy);
        if (!src || b.swizzled || surface_bpp(src->rsx_fmt) != b.src_bpp || b.src_bpp != b.dst_bpp) return false;
        if (b.du != 1.0 || b.dv != 1.0) {
            static int warned = 0;
            if (warned++ < 8) gowc::log("[d3d12] scaled blit %ux%u -> %ux%u (%g, %g) not on the GPU yet\n", b.src_w, b.src_h, b.w, b.h, b.du, b.dv);
            return false;
        }
        int64_t u = int64_t(std::floor(b.u0 + 1e-6)), v = int64_t(std::floor(b.v0 + 1e-6));
        int64_t l = sx + u, t = sy + v;
        const float k = src->content;   // PC render resolution: the copy in the surfaces' scaled pixels (its picture's)
        if (l < 0 || t < 0 || l + b.w > src->gw || t + b.h > src->gh) return false;
        begin_list();
        uint32_t dx, dy;
        Surface* dst = containing_surface(b.dst, &dx, &dy);
        if (!dst) {
            uint32_t w = std::min(b.dst_pitch / b.dst_bpp, 4096u);
            auto old = surfaces.find({b.dst, false});   // too small: get_surface replaces it
            if (old != surfaces.end()) {
                if (bound_color_has(&old->second)) return false;
                if (old->second.addr == src->addr) return false;
            }
            dst = get_surface(b.dst, b.dst_pitch, src->rsx_fmt, false, std::max(w, uint32_t(b.x) + b.w), uint32_t(b.y) + b.h, k);
            dx = dy = 0;
        }
        if (dst == src || dst->fmt != src->fmt || std::fabs(dst->content - k) > 1e-4f || dx + b.x + b.w > dst->gw || dy + b.y + b.h > dst->gh) return false;
        auto px = [k](int64_t v) { return UINT(std::lround(double(v) * k)); };
        if (px(dx + b.x + b.w) > dst->w || px(dy + b.y + b.h) > dst->h || px(l + b.w) > src->w || px(t + b.h) > src->h) return false;
        barrier(src->res.Get(), src->state, D3D12_RESOURCE_STATE_COPY_SOURCE);
        barrier(dst->res.Get(), dst->state, D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_TEXTURE_COPY_LOCATION sl{src->res.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}, dl{dst->res.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        sl.SubresourceIndex = dl.SubresourceIndex = 0;
        D3D12_BOX box{px(l), px(t), 0, px(l + b.w), px(t + b.h), 1};
        cl->CopyTextureRegion(&dl, px(dx + int64_t(b.x)), px(dy + int64_t(b.y)), 0, &sl, &box);
        dst->last_write = ++draw_serial;
        return true;
    }

    void flip(uint32_t id) override;

private:
    // ---------------------------------------------------------------- D3D12 core
    ComPtr<IDXGIFactory4> factory;
    ComPtr<ID3D12Device> dev;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<IDXGISwapChain3> swap;
    ComPtr<ID3D12Resource> backbuf[FRAMES];
    CpuHeap rtv_heap, dsv_heap, srv_cpu, smp_cpu;
    uint32_t bb_rtv[FRAMES];
    ComPtr<ID3D12CommandAllocator> alloc[FRAMES];
    ComPtr<ID3D12GraphicsCommandList> cl;
    ComPtr<ID3D12Fence> fence;
    HANDLE fence_event = nullptr;
    uint64_t fence_value = 0, frame_fence[FRAMES]{};
    int frame = 0;
    // PC harness (no PS3 counterpart): per-frame D3D12 GPU timestamp queries (created only when harness::enabled())
    ComPtr<ID3D12QueryHeap> h_ts_heap;
    ComPtr<ID3D12Resource> h_ts_buf;
    const uint64_t* h_ts_ptr = nullptr;
    uint64_t h_ts_freq = 0;
    bool h_ts_open = false;
    bool h_ts_submitted[FRAMES]{};
    // (PC test aid GOWC_DRAWQ=1: one-frame stretched polygons) every draw's covered samples (an occlusion
    // query each) and its inputs (vertex constants, hashes of its vertex and index bytes); a draw that covers far more
    // in one frame than the same draw in the frames before and after is logged as "[drawq] spike" with what of its
    // inputs differs from both neighbours. Off by default.
    struct DqInfo { uint64_t key, vp, fp, vh, ih; uint32_t index, n, vmin, vmax, rt, w, h, tex0, blend, raced; uint64_t samples, cin, cprim, psinv; uint32_t afmt[16], aea[16], iea, ielem, ifirst, icount, nranges, ibase, ind; std::vector<std::pair<uint32_t, uint32_t>> rg; };
    struct DqGen { std::vector<DqInfo> d; std::vector<float> vc; std::unordered_map<uint64_t, uint32_t> at; uint64_t flip = 0; uint32_t resolved = 0; };
    static constexpr uint32_t kDq = 8192;
    const bool dq_on = [] { const char* e = std::getenv("GOWC_DRAWQ"); return e && *e == '1'; }();
    ComPtr<ID3D12QueryHeap> dq_heap;
    ComPtr<ID3D12Resource> dq_buf, dq_sbuf;
    ComPtr<ID3D12QueryHeap> dq_sheap;   // pipeline statistics (clipper in/out, pixel shader runs)
    const uint64_t* dq_ptr = nullptr;
    const D3D12_QUERY_DATA_PIPELINE_STATISTICS* dq_sptr = nullptr;
    DqGen dq_slot[FRAMES], dq_last, dq_before;
    std::unordered_map<uint64_t, uint32_t> dq_seen;   // this frame's key -> occurrences (repeated draws)
    uint64_t dq_raced = 0;
    bool h_ts_has_sample[FRAMES]{};
    double h_ts_accum_ms[FRAMES]{};
    ComPtr<ID3D12Resource> upload;
    uint8_t* upload_ptr = nullptr;
    // Index buffers converted once and reused while the guest bytes are unchanged (checked by hash every
    // draw, so changed data is never missed). Kept in an upload heap the GPU reads like the frame arena.
    ComPtr<ID3D12Resource> geo;
    uint8_t* geo_ptr = nullptr;
    uint64_t geo_pos = 0;
    struct IdxEntry { uint64_t hash, off; uint32_t count, vmin, vmax; };
    std::unordered_map<uint64_t, IdxEntry> idx_cache;
    uint64_t upload_pos = 0;
    ComPtr<ID3D12DescriptorHeap> srv_gpu, smp_gpu;
    uint32_t srv_inc = 0, smp_inc = 0, srv_pos = 0;
    uint32_t srv_gen = 0;                 // bumped whenever srv_pos restarts (tables of earlier draws are gone)
    uint32_t last_srcs[NTEX]{}, last_table = 0, last_table_gen = ~0u;   // the previous draw's texture table
    // command-list state set by the last draw (see draw's record step); other passes clear rec_valid
    struct RecState {
        ID3D12PipelineState* pso = nullptr;
        D3D12_GPU_VIRTUAL_ADDRESS vconst = 0;
        uint64_t tab[4] = {};
        D3D12_VIEWPORT vp{-1, -1, -1, -1, -1, -1};
        D3D12_RECT sc{-1, -1, -1, -1};
        uint32_t blend_color = ~0u, stencil_ref = ~0u;
        D3D_PRIMITIVE_TOPOLOGY topo = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    } rec;
    bool rec_valid = false;
    ComPtr<ID3D12RootSignature> root, blit_root, z2c_root, reint_root;
    ComPtr<ID3D12PipelineState> blit_pso, fxaa_pso, ov_pso, z2c_pso, reint_pso[2];
    uint32_t null_srv[5]{};      // 1D, 2D, 3D, cube, buffer
    uint32_t null_rtv = ~0u;     // fills MRT slots below the first enabled surface (e.g. surface B only)
    uint32_t win_w = 0, win_h = 0;
    bool tearing = false;

    // ---------------------------------------------------------------- RSX state
    uint32_t vp_ucode[512 * 4]{};
    uint32_t vp_load = 0, vp_word = 0, const_load = 0;
    float vconst[468][4]{};
    bool vconst_dirty = true;
    D3D12_GPU_VIRTUAL_ADDRESS vconst_gpu = 0;
    float attr_default[16][4]{};
    uint32_t prim = 0;
    bool indexed = false;
    std::vector<DrawRange> ranges;
    std::vector<uint32_t> inline_words, inline_indices;
    uint64_t draw_serial = 0, frame_serial = 0;
    uint32_t st_draws = 0, st_clears = 0, st_tex = 0, st_compiles = 0, st_skipped = 0;

    std::map<std::pair<uint32_t, bool>, Surface> surfaces;   // (addr, is_depth)
    Surface* bound_color[4]{};
    Surface* bound_depth = nullptr;
    uint32_t bound_count = 0, bound_w = 0, bound_h = 0;
    // bound_w / bound_h: the targets' size in samples; bound_lw / bound_lh: in pixels (the clip); bound_sx / sy the
    // antialias mode's samples per pixel across / down
    uint32_t bound_lw = 0, bound_lh = 0;
    float bound_sx = 1, bound_sy = 1;
    float bound_rs = 1;      // PC render resolution: the bound targets' scale (in bound_sx / sy too)
    // (PC, upscaling) bound_aa: the antialias mode's samples per pixel; bound_large: a pass of at least
    // 600x300 (drawn at bound_rs); mv_bound: the motion-vector target is bound as the fifth (mv_rtv: its RTV);
    // tex_surf / tex_fx / fy: the draw's sampled surfaces and their texture coordinate factors (content / scale);
    // frame_start: draw_serial when the frame began; vp_var / fp_var: program -> motion-vector variant text hash
    uint32_t bound_aa = 1;
    bool bound_large = false, mv_bound = false, vconst_kept = false;
    uint64_t mv_rtv = 0, frame_start = 0;
    Surface* tex_surf[16]{};
    float tex_fx[16]{}, tex_fy[16]{};
    std::unordered_map<uint64_t, uint64_t> vp_var, fp_var;
    std::unordered_map<uint64_t, Texture> textures;
    std::unordered_map<uint64_t, ShaderBlob> vs_cache, ps_cache;
    std::unordered_map<uint64_t, FpProgram> fp_meta;
    std::unordered_map<uint64_t, uint64_t> vp_text_hash, fp_text_hash;   // program hash -> HLSL text hash
    std::unordered_map<uint64_t, ComPtr<ID3D12PipelineState>> psos;
    std::set<uint64_t> failed_shaders;
    // (PC: programs are compiled on worker threads. FXC takes 0.1-1.3 s for one of the games' big vertex programs, so
    // compiling inside the draw stopped the frame on every new area. A draw whose program is still compiling is
    // skipped; it shows once the program is ready, a few frames later. GOWC_SYNC_SHADERS=1 compiles in place.)
    struct CompileJob { uint64_t hash; std::string hlsl, target, name; fs::path path; };
    struct CompileDone { uint64_t hash; bool vertex, ok; ShaderBlob blob; std::string err, hlsl, target; };
    std::mutex cj_mx;
    std::condition_variable cj_cv;
    std::deque<CompileJob> cj_queue;
    std::vector<CompileDone> cj_done;
    std::atomic<bool> cj_has_done{false};
    std::set<uint64_t> cj_pending;   // (RSX thread only) queued or compiling
    bool cj_async = true;
    uint32_t st_waiting = 0;
    // (PC: pipeline states are made on their own thread too. A draw waits a little for its new PSO (one the driver
    // has cached takes well under a millisecond), within a per-frame budget; past that it is skipped until ready.)
    struct PsoJob { uint64_t key; D3D12_GRAPHICS_PIPELINE_STATE_DESC d; };
    struct PsoDone { uint64_t key; ComPtr<ID3D12PipelineState> p; HRESULT hr; double ms; };
    std::mutex pso_mx;
    std::condition_variable pso_cv, pso_done_cv;
    std::deque<PsoJob> pso_queue;
    std::vector<PsoDone> pso_done;
    std::atomic<bool> pso_has_done{false};
    std::set<uint64_t> pso_pending, pso_failed;   // (RSX thread only)
    double pso_wait_ms = 0;                       // (RSX thread) waited for PSOs this frame
    std::unordered_map<uint64_t, uint32_t> sampler_tables;              // key -> first index in smp_gpu
    uint32_t smp_next = 0;
    std::unordered_map<uint64_t, uint32_t> sampler_cpu;                 // sampler desc hash -> cpu index
    fs::path cache_dir;
    uint64_t shot_at = 0, shot_n = 1;   // GOWC_SHOT=frame[:count]

    // ---------------------------------------------------------------- init
    bool init() {
        if (std::getenv("GOWC_D3DDEBUG")) { ComPtr<ID3D12Debug> dbg; if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dbg)))) dbg->EnableDebugLayer(); }
        {   // (PC: DRED, set before the device is made; see log_removed)
            ComPtr<ID3D12DeviceRemovedExtendedDataSettings> ds;
            if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&ds)))) {
                ds->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
                if (std::getenv("GOWC_DRED")) ds->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
            }
        }
        HR(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)));
        ComPtr<IDXGIFactory6> f6;
        ComPtr<IDXGIAdapter1> adapter;
        if (SUCCEEDED(factory.As(&f6))) f6->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter));
        if (FAILED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev)))) {
            gowc::log("[d3d12] no Direct3D 12 device\n");
            return false;
        }
        g_dred_dev = dev.Get();
        if (adapter) { DXGI_ADAPTER_DESC1 ad; adapter->GetDesc1(&ad); char n[128]; WideCharToMultiByte(CP_UTF8, 0, ad.Description, -1, n, sizeof n, nullptr, nullptr); gowc::log("[d3d12] adapter: %s\n", n); }
        D3D12_COMMAND_QUEUE_DESC qd{D3D12_COMMAND_LIST_TYPE_DIRECT, 0, D3D12_COMMAND_QUEUE_FLAG_NONE, 0};
        HR(dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue)));
        ComPtr<IDXGIFactory5> f5;
        BOOL allow = FALSE;
        if (SUCCEEDED(factory.As(&f5))) f5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allow, sizeof allow);
        tearing = allow;
        window_size(win_w, win_h);
        DXGI_SWAP_CHAIN_DESC1 sd{};
        sd.Width = win_w; sd.Height = win_h; sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM; sd.SampleDesc.Count = 1;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.BufferCount = FRAMES; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        sd.Flags = tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
        ComPtr<IDXGISwapChain1> sc1;
        if (FAILED(factory->CreateSwapChainForHwnd(queue.Get(), game_hwnd(), &sd, nullptr, nullptr, &sc1))) {
            gowc::log("[d3d12] swap chain creation failed\n");
            return false;
        }
        factory->MakeWindowAssociation(game_hwnd(), DXGI_MWA_NO_ALT_ENTER);   // Alt+Enter belongs to the window (borderless)
        HR(sc1.As(&swap));
        rtv_heap.init(dev.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 4096);
        dsv_heap.init(dev.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1024);
        srv_cpu.init(dev.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 65536);
        smp_cpu.init(dev.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, 2048);
        for (int i = 0; i < FRAMES; i++) {
            bb_rtv[i] = rtv_heap.alloc();
            HR(swap->GetBuffer(i, IID_PPV_ARGS(&backbuf[i])));
            dev->CreateRenderTargetView(backbuf[i].Get(), nullptr, rtv_heap.at(bb_rtv[i]));
            HR(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc[i])));
        }
        HR(dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc[0].Get(), nullptr, IID_PPV_ARGS(&cl)));
        HR(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
        fence_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        // upload ring (FRAMES arenas)
        D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_UPLOAD};
        D3D12_RESOURCE_DESC bd = buffer_desc(ARENA * FRAMES);
        HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&upload)));
        HR(upload->Map(0, nullptr, reinterpret_cast<void**>(&upload_ptr)));
        {
            D3D12_RESOURCE_DESC gd = buffer_desc(GEO_SIZE);
            HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &gd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&geo)));
            HR(geo->Map(0, nullptr, reinterpret_cast<void**>(&geo_ptr)));
        }
        // shader-visible heaps
        D3D12_DESCRIPTOR_HEAP_DESC sh{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, SRV_PER_FRAME * FRAMES, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0};
        HR(dev->CreateDescriptorHeap(&sh, IID_PPV_ARGS(&srv_gpu)));
        D3D12_DESCRIPTOR_HEAP_DESC sm{D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, 2048, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0};
        HR(dev->CreateDescriptorHeap(&sm, IID_PPV_ARGS(&smp_gpu)));
        srv_inc = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        smp_inc = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
        make_null_srvs();
        make_root();
        {   // PC: DLSS / FSR
            UINT64 tf = 0;
            queue->GetTimestampFrequency(&tf);
            ups::init(dev.Get(), [](void* c) { static_cast<D3D12Backend*>(c)->wait_gpu(); }, this, tf);
            // PC harness: per-frame GPU timestamp query heap + 48-byte readback buffer (off when harness is disabled)
            if (gowc::harness::enabled() && tf > 0) {
                D3D12_QUERY_HEAP_DESC qhd{D3D12_QUERY_HEAP_TYPE_TIMESTAMP, UINT(2 * FRAMES), 0};
                D3D12_HEAP_PROPERTIES rhp{D3D12_HEAP_TYPE_READBACK};
                D3D12_RESOURCE_DESC qbd = buffer_desc(uint64_t(2 * FRAMES) * sizeof(uint64_t));
                void* qptr = nullptr;
                if (SUCCEEDED(dev->CreateQueryHeap(&qhd, IID_PPV_ARGS(&h_ts_heap))) &&
                    SUCCEEDED(dev->CreateCommittedResource(&rhp, D3D12_HEAP_FLAG_NONE, &qbd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&h_ts_buf))) &&
                    SUCCEEDED(h_ts_buf->Map(0, nullptr, &qptr))) {
                    h_ts_ptr = static_cast<const uint64_t*>(qptr);
                    h_ts_freq = tf;
                } else {
                    h_ts_heap.Reset();
                    h_ts_buf.Reset();
                }
            }
        }
        make_blit();
        make_depth_as_color();
        make_reinterpret();
        {
            wchar_t exe[MAX_PATH];
            GetModuleFileNameW(nullptr, exe, MAX_PATH);
            cache_dir = fs::path(exe).parent_path() / "cache" / "shaders";
        }
        std::error_code ec; fs::create_directories(cache_dir, ec);
        start_compile_workers();
        if (const char* s = std::getenv("GOWC_SHOT")) { char* e; shot_at = strtoull(s, &e, 10); if (*e == 0x3a) shot_n = strtoull(e + 1, nullptr, 10); }
        srv_pos = 0; srv_gen++;
        set_heaps();
        ts_begin();   // PC harness: start GPU timestamp for frame 0
        gowc::log("[d3d12] ready: %ux%u, tearing %d\n", win_w, win_h, int(tearing));
        gowc::harness::set_can_shoot(true);   // PC harness: this backend can take screenshots
        return true;
    }

    static D3D12_RESOURCE_DESC buffer_desc(uint64_t size) {
        D3D12_RESOURCE_DESC d{};
        d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; d.Width = size; d.Height = 1; d.DepthOrArraySize = 1; d.MipLevels = 1;
        d.SampleDesc.Count = 1; d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        return d;
    }

    void make_null_srvs() {
        D3D12_SRV_DIMENSION dims[5] = {D3D12_SRV_DIMENSION_TEXTURE1D, D3D12_SRV_DIMENSION_TEXTURE2D, D3D12_SRV_DIMENSION_TEXTURE3D,
                                       D3D12_SRV_DIMENSION_TEXTURECUBE, D3D12_SRV_DIMENSION_TEXTURE2D};
        for (int i = 0; i < 5; i++) {
            D3D12_SHADER_RESOURCE_VIEW_DESC d{};
            d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.ViewDimension = dims[i];
            d.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            if (i == 0) d.Texture1D.MipLevels = 1; else if (i == 2) d.Texture3D.MipLevels = 1; else if (i == 3) d.TextureCube.MipLevels = 1; else d.Texture2D.MipLevels = 1;
            null_srv[i] = srv_cpu.alloc();
            dev->CreateShaderResourceView(nullptr, &d, srv_cpu.at(null_srv[i]));
        }
        D3D12_RENDER_TARGET_VIEW_DESC rd{};
        rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; rd.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        null_rtv = rtv_heap.alloc();
        dev->CreateRenderTargetView(nullptr, &rd, rtv_heap.at(null_rtv));
    }

    void make_root() {
        D3D12_DESCRIPTOR_RANGE srv_range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, NTEX, 0, 0, 0};
        D3D12_DESCRIPTOR_RANGE smp_frag{D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, 16, 0, 0, 0};
        D3D12_DESCRIPTOR_RANGE smp_vtx{D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, 4, 16, 0, 0};
        D3D12_DESCRIPTOR_RANGE smp_cmp{D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, 16, 20, 0, 0};
        D3D12_ROOT_PARAMETER p[9]{};
        for (int i = 0; i < 3; i++) { p[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV; p[i].Descriptor = {UINT(i), 0}; }
        p[8].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV; p[8].Descriptor = {3, 0};   // (PC upscaling) last frame's vertex constants
        p[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV; p[3].Descriptor = {0, 1};
        p[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p[4].DescriptorTable = {1, &srv_range};
        p[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p[5].DescriptorTable = {1, &smp_frag};
        p[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p[6].DescriptorTable = {1, &smp_vtx};
        p[7].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p[7].DescriptorTable = {1, &smp_cmp};
        for (auto& x : p) x.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        D3D12_ROOT_SIGNATURE_DESC rd{9, p, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_NONE};
        ComPtr<ID3DBlob> blob, err;
        HR(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err));
        HR(dev->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root)));
    }

    void make_blit() {
        static const char* src = R"(
Texture2D t0 : register(t0); SamplerState s0 : register(s0);
// edge.xy: the present's smallest uv, the centre of the first column and row the game's last pass drew (0: none; see flip)
cbuffer C : register(b0) { float4 rect; float4 edge; };   // rect: dest x, y, w, h in NDC
struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };
V vs(uint id : SV_VertexID) { V v; float2 u = float2((id << 1) & 2, id & 2); v.uv = u;
    v.p = float4(rect.x + u.x * rect.z, rect.y - u.y * rect.w, 0, 1); return v; }
float4 ps(V v) : SV_Target { return float4(t0.Sample(s0, max(v.uv, edge.xy)).rgb, 1); }
float4 ps_ov(V v) : SV_Target { return t0.Sample(s0, v.uv); }   // PC overlay (premultiplied alpha)
// PC anti-aliasing: an FXAA pass over the display buffer as it is scaled to the window. The edges are found in
// the buffer's own pixels: where the luma's contrast around a pixel is high, it is blended along the edge.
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
        ComPtr<ID3DBlob> vsb, psb, fxb, err;
        HR(D3DCompile(src, strlen(src), "blit", nullptr, nullptr, "vs", "vs_5_0", 0, 0, &vsb, &err));
        HR(D3DCompile(src, strlen(src), "blit", nullptr, nullptr, "ps", "ps_5_0", 0, 0, &psb, &err));
        HR(D3DCompile(src, strlen(src), "blit", nullptr, nullptr, "ps_fxaa", "ps_5_0", 0, 0, &fxb, &err));
        ComPtr<ID3DBlob> ovb;
        HR(D3DCompile(src, strlen(src), "blit", nullptr, nullptr, "ps_ov", "ps_5_0", 0, 0, &ovb, &err));
        D3D12_DESCRIPTOR_RANGE r{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0};
        D3D12_ROOT_PARAMETER p[2]{};
        p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS; p[0].Constants = {0, 0, 8};
        p[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p[1].DescriptorTable = {1, &r};
        D3D12_STATIC_SAMPLER_DESC ss{};
        ss.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        ss.AddressU = ss.AddressV = ss.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        ss.MaxLOD = D3D12_FLOAT32_MAX; ss.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_ROOT_SIGNATURE_DESC rd{2, p, 1, &ss, D3D12_ROOT_SIGNATURE_FLAG_NONE};
        ComPtr<ID3DBlob> blob;
        HR(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err));
        HR(dev->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&blit_root)));
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature = blit_root.Get();
        d.VS = {vsb->GetBufferPointer(), vsb->GetBufferSize()};
        d.PS = {psb->GetBufferPointer(), psb->GetBufferSize()};
        d.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        d.SampleMask = ~0u;
        d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        d.NumRenderTargets = 1; d.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1;
        HR(dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&blit_pso)));
        d.PS = {fxb->GetBufferPointer(), fxb->GetBufferSize()};
        HR(dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&fxaa_pso)));
        // PC overlay (button icons, the controls screen): premultiplied alpha over the picture
        d.PS = {ovb->GetBufferPointer(), ovb->GetBufferSize()};
        auto& bt = d.BlendState.RenderTarget[0];
        bt.BlendEnable = TRUE;
        bt.SrcBlend = D3D12_BLEND_ONE; bt.DestBlend = D3D12_BLEND_INV_SRC_ALPHA; bt.BlendOp = D3D12_BLEND_OP_ADD;
        bt.SrcBlendAlpha = D3D12_BLEND_ONE; bt.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA; bt.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        HR(dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&ov_pso)));
    }

    void make_depth_as_color() {
        static const char* src = R"(
Texture2D<float> z : register(t0); Texture2D<uint2> st : register(t1);
float4 vs(uint id : SV_VertexID) : SV_Position { float2 u = float2((id << 1) & 2, id & 2); return float4(u * float2(2, -2) + float2(-1, 1), 0, 1); }
float4 ps(float4 p : SV_Position) : SV_Target {
    int3 c = int3(p.xy, 0);
    uint d = (uint)(saturate(z.Load(c)) * 16777215.0 + 0.5);
    return float4((d >> 8) & 255, d & 255, st.Load(c).g, d >> 16) / 255.0;   // B8G8R8A8 target: A R G B = word bytes
}
)";
        ComPtr<ID3DBlob> vsb, psb, err;
        HR(D3DCompile(src, strlen(src), "z2c", nullptr, nullptr, "vs", "vs_5_0", 0, 0, &vsb, &err));
        HR(D3DCompile(src, strlen(src), "z2c", nullptr, nullptr, "ps", "ps_5_0", 0, 0, &psb, &err));
        D3D12_DESCRIPTOR_RANGE r{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 2, 0, 0, 0};
        D3D12_ROOT_PARAMETER p[1]{};
        p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p[0].DescriptorTable = {1, &r};
        p[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_ROOT_SIGNATURE_DESC rd{1, p, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_NONE};
        ComPtr<ID3DBlob> blob;
        HR(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err));
        HR(dev->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&z2c_root)));
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature = z2c_root.Get();
        d.VS = {vsb->GetBufferPointer(), vsb->GetBufferSize()};
        d.PS = {psb->GetBufferPointer(), psb->GetBufferSize()};
        d.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        d.SampleMask = ~0u;
        d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        d.NumRenderTargets = 1; d.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1;
        HR(dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&z2c_pso)));
    }

    // Games pack values into A8R8G8B8 targets (pk2h / up4ub) and read the words back with another layout; the
    // RSX samples the bits as they are. Modes: 0 = Y16_X16_FLOAT (X = low half), 1 = X32_FLOAT.
    static constexpr DXGI_FORMAT REINT_FMT[2] = {DXGI_FORMAT_R16G16_FLOAT, DXGI_FORMAT_R32_FLOAT};
    static constexpr uint32_t REINT_MAP[2] = {0 | 1u << 3 | 0u << 6 | 1u << 9 | 1u << 12, 1u << 12};   // as decoded from memory
    void make_reinterpret() {
        static const char* src = R"(
Texture2D<float4> t : register(t0);
float4 vs(uint id : SV_VertexID) : SV_Position { float2 u = float2((id << 1) & 2, id & 2); return float4(u * float2(2, -2) + float2(-1, 1), 0, 1); }
uint word(float4 p) {
    uint4 b = (uint4)round(saturate(t.Load(int3(p.xy, 0))) * 255.0);   // the RSX word: A R G B
    return b.a << 24 | b.r << 16 | b.g << 8 | b.b;
}
float4 ps_y16x16f(float4 p : SV_Position) : SV_Target { uint w = word(p); return float4(f16tof32(w), f16tof32(w >> 16), 0, 0); }
float4 ps_x32f(float4 p : SV_Position) : SV_Target { return float4(asfloat(word(p)), 0, 0, 0); }
)";
        ComPtr<ID3DBlob> vsb, psb[2], err;
        HR(D3DCompile(src, strlen(src), "reint", nullptr, nullptr, "vs", "vs_5_0", 0, 0, &vsb, &err));
        HR(D3DCompile(src, strlen(src), "reint", nullptr, nullptr, "ps_y16x16f", "ps_5_0", 0, 0, &psb[0], &err));
        HR(D3DCompile(src, strlen(src), "reint", nullptr, nullptr, "ps_x32f", "ps_5_0", 0, 0, &psb[1], &err));
        D3D12_DESCRIPTOR_RANGE r{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0};
        D3D12_ROOT_PARAMETER p[1]{};
        p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p[0].DescriptorTable = {1, &r};
        p[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_ROOT_SIGNATURE_DESC rd{1, p, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_NONE};
        ComPtr<ID3DBlob> blob;
        HR(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err));
        HR(dev->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&reint_root)));
        for (int m = 0; m < 2; m++) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
            d.pRootSignature = reint_root.Get();
            d.VS = {vsb->GetBufferPointer(), vsb->GetBufferSize()};
            d.PS = {psb[m]->GetBufferPointer(), psb[m]->GetBufferSize()};
            d.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
            d.SampleMask = ~0u;
            d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
            d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            d.NumRenderTargets = 1; d.RTVFormats[0] = REINT_FMT[m]; d.SampleDesc.Count = 1;
            HR(dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&reint_pso[m])));
        }
    }
    uint32_t reinterpret(Surface& s, int mode) {
        Surface::Reinterp& r = s.reint[mode];
        if (!r.res) {
            D3D12_RESOURCE_DESC d{};
            d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = s.w; d.Height = s.h; d.DepthOrArraySize = 1; d.MipLevels = 1;
            d.SampleDesc.Count = 1; d.Format = REINT_FMT[mode]; d.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
            r.state = D3D12_RESOURCE_STATE_RENDER_TARGET;
            HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, r.state, nullptr, IID_PPV_ARGS(&r.res)));
            r.rtv = rtv_heap.alloc();
            dev->CreateRenderTargetView(r.res.Get(), nullptr, rtv_heap.at(r.rtv));
            r.srv = srv_cpu.alloc();
            D3D12_SHADER_RESOURCE_VIEW_DESC sv{};
            sv.Format = REINT_FMT[mode]; sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            sv.Shader4ComponentMapping = REINT_MAP[mode]; sv.Texture2D.MipLevels = 1;
            dev->CreateShaderResourceView(r.res.Get(), &sv, srv_cpu.at(r.srv));
        }
        if (r.serial != s.last_write) {
            barrier(s.res.Get(), s.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            barrier(r.res.Get(), r.state, D3D12_RESOURCE_STATE_RENDER_TARGET);
            D3D12_CPU_DESCRIPTOR_HANDLE rt = rtv_heap.at(r.rtv);
            cl->OMSetRenderTargets(1, &rt, FALSE, nullptr);
            uint32_t t = srv_table_alloc(1);
            dev->CopyDescriptorsSimple(1, srv_gpu_cpu(t), srv_cpu.at(s.srv), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            rec_valid = false; cl->SetGraphicsRootSignature(reint_root.Get());
            cl->SetPipelineState(reint_pso[mode].Get());
            cl->SetGraphicsRootDescriptorTable(0, srv_gpu_gpu(t));
            D3D12_VIEWPORT vp{0, 0, float(s.w), float(s.h), 0, 1};
            D3D12_RECT sc{0, 0, LONG(s.w), LONG(s.h)};
            cl->RSSetViewports(1, &vp);
            cl->RSSetScissorRects(1, &sc);
            cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cl->DrawInstanced(3, 1, 0, 0);
            rebind_targets();
            r.serial = s.last_write;
        }
        barrier(r.res.Get(), r.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        return r.srv;
    }

    // SRV of a Z24S8 surface as a 32-bit color texture, converted again whenever the depth changed
    uint32_t depth_as_color(Surface& s) {
        if (!s.as_color) {
            D3D12_RESOURCE_DESC d{};
            d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = s.w; d.Height = s.h; d.DepthOrArraySize = 1; d.MipLevels = 1;
            d.SampleDesc.Count = 1; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
            s.as_color_state = D3D12_RESOURCE_STATE_RENDER_TARGET;
            HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, s.as_color_state, nullptr, IID_PPV_ARGS(&s.as_color)));
            s.as_color_rtv = rtv_heap.alloc();
            dev->CreateRenderTargetView(s.as_color.Get(), nullptr, rtv_heap.at(s.as_color_rtv));
            s.as_color_srv = srv_cpu.alloc();
            D3D12_SHADER_RESOURCE_VIEW_DESC sv{};
            sv.Format = DXGI_FORMAT_B8G8R8A8_UNORM; sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; sv.Texture2D.MipLevels = 1;
            dev->CreateShaderResourceView(s.as_color.Get(), &sv, srv_cpu.at(s.as_color_srv));
            s.stencil_srv = srv_cpu.alloc();
            sv.Format = DXGI_FORMAT_X24_TYPELESS_G8_UINT; sv.Texture2D.PlaneSlice = 1;
            dev->CreateShaderResourceView(s.res.Get(), &sv, srv_cpu.at(s.stencil_srv));
        }
        if (s.as_color_serial != s.last_write) {
            barrier(s.res.Get(), s.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            barrier(s.as_color.Get(), s.as_color_state, D3D12_RESOURCE_STATE_RENDER_TARGET);
            D3D12_CPU_DESCRIPTOR_HANDLE rt = rtv_heap.at(s.as_color_rtv);
            cl->OMSetRenderTargets(1, &rt, FALSE, nullptr);
            uint32_t t = srv_table_alloc(2);
            dev->CopyDescriptorsSimple(1, srv_gpu_cpu(t), srv_cpu.at(s.srv), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            dev->CopyDescriptorsSimple(1, srv_gpu_cpu(t + 1), srv_cpu.at(s.stencil_srv), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            rec_valid = false; cl->SetGraphicsRootSignature(z2c_root.Get());
            cl->SetPipelineState(z2c_pso.Get());
            cl->SetGraphicsRootDescriptorTable(0, srv_gpu_gpu(t));
            D3D12_VIEWPORT vp{0, 0, float(s.w), float(s.h), 0, 1};
            D3D12_RECT sc{0, 0, LONG(s.w), LONG(s.h)};
            cl->RSSetViewports(1, &vp);
            cl->RSSetScissorRects(1, &sc);
            cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cl->DrawInstanced(3, 1, 0, 0);
            rebind_targets();   // the draw being set up records its own pipeline state
            s.as_color_serial = s.last_write;
        }
        barrier(s.as_color.Get(), s.as_color_state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        return s.as_color_srv;
    }

    // A draw that samples its own color target reads what the target held before the draw (the RSX samples
    // memory; games use this to update a target in place). D3D12 cannot sample a bound target: copy it first.
    uint32_t feedback_copy(Surface& s) {
        if (!s.fb_copy) {
            D3D12_RESOURCE_DESC d = s.res->GetDesc();
            d.Flags = D3D12_RESOURCE_FLAG_NONE;
            D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
            s.fb_state = D3D12_RESOURCE_STATE_COPY_DEST;
            HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, s.fb_state, nullptr, IID_PPV_ARGS(&s.fb_copy)));
            s.fb_srv = srv_cpu.alloc();
            D3D12_SHADER_RESOURCE_VIEW_DESC sv{};
            sv.Format = s.srv_fmt; sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; sv.Texture2D.MipLevels = 1;
            dev->CreateShaderResourceView(s.fb_copy.Get(), &sv, srv_cpu.at(s.fb_srv));
        }
        D3D12_RESOURCE_STATES back = s.state;
        barrier(s.res.Get(), s.state, D3D12_RESOURCE_STATE_COPY_SOURCE);
        barrier(s.fb_copy.Get(), s.fb_state, D3D12_RESOURCE_STATE_COPY_DEST);
        cl->CopyResource(s.fb_copy.Get(), s.res.Get());
        barrier(s.fb_copy.Get(), s.fb_state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        barrier(s.res.Get(), s.state, back);
        return s.fb_srv;
    }

    // Render targets in main memory are read by the CPU/SPUs (e.g. a 1x1 average-luminance target feeding
    // auto exposure): after each frame their new contents are copied back to guest memory, in the RSX byte
    // order, once the GPU has finished them (a frame later). Large ones are left alone.
    struct Readback { ComPtr<ID3D12Resource> buf; uint64_t fence; uint32_t addr, pitch, w, h, bpp, unit; UINT row_pitch; };
    std::vector<Readback> readbacks;
    void queue_readbacks() {
        for (auto& [k, sf] : surfaces) {
            if (sf.depth || sf.scale != 1.0f || sf.content != 1.0f || is_local(sf.addr) || sf.last_write <= sf.rb_serial || uint64_t(sf.w) * sf.h > 512 * 512) continue;
            uint32_t bpp, unit;
            switch (sf.fmt) {
            case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R32_FLOAT: bpp = 4; unit = 4; break;
            case DXGI_FORMAT_R16G16B16A16_FLOAT: bpp = 8; unit = 2; break;
            case DXGI_FORMAT_R32G32B32A32_FLOAT: bpp = 16; unit = 4; break;
            default: continue;
            }
            sf.rb_serial = sf.last_write;
            D3D12_RESOURCE_DESC d = sf.res->GetDesc();
            D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp; UINT rows; UINT64 rs, total;
            dev->GetCopyableFootprints(&d, 0, 1, 0, &fp, &rows, &rs, &total);
            Readback r;
            D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_READBACK};
            D3D12_RESOURCE_DESC bd = buffer_desc(total);
            HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&r.buf)));
            D3D12_RESOURCE_STATES back = sf.state;
            barrier(sf.res.Get(), sf.state, D3D12_RESOURCE_STATE_COPY_SOURCE);
            D3D12_TEXTURE_COPY_LOCATION src{sf.res.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; src.SubresourceIndex = 0;
            D3D12_TEXTURE_COPY_LOCATION dst{r.buf.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}; dst.PlacedFootprint = fp;
            cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
            barrier(sf.res.Get(), sf.state, back);
            r.fence = fence_value + 1;   // the next signal comes after this list
            r.addr = sf.addr; r.pitch = sf.pitch ? sf.pitch : sf.w * bpp; r.w = sf.w; r.h = sf.h; r.bpp = bpp; r.unit = unit;
            r.row_pitch = fp.Footprint.RowPitch;
            readbacks.push_back(std::move(r));
        }
    }
    void finish_readbacks() {
        uint64_t done = fence->GetCompletedValue();
        for (auto it = readbacks.begin(); it != readbacks.end();) {
            if (it->fence > done) { ++it; continue; }
            uint8_t* p = nullptr;
            D3D12_RANGE rr{0, SIZE_T(it->row_pitch) * it->h};
            if (SUCCEEDED(it->buf->Map(0, &rr, reinterpret_cast<void**>(&p)))) {
                uint32_t row = std::min(it->w * it->bpp, it->pitch);
                for (uint32_t y = 0; y < it->h; y++) {
                    const uint8_t* s = p + size_t(y) * it->row_pitch;
                    uint8_t* d = mem(it->addr + y * it->pitch);
                    if (it->unit == 4) for (uint32_t x = 0; x + 4 <= row; x += 4) { uint32_t v; memcpy(&v, s + x, 4); v = __builtin_bswap32(v); memcpy(d + x, &v, 4); }
                    else for (uint32_t x = 0; x + 2 <= row; x += 2) { uint16_t v; memcpy(&v, s + x, 2); v = __builtin_bswap16(v); memcpy(d + x, &v, 2); }
                }
                D3D12_RANGE none{0, 0};
                it->buf->Unmap(0, &none);
            }
            it = readbacks.erase(it);
        }
    }

    // ---------------------------------------------------------------- frame / upload management
    struct Alloc { uint8_t* cpu; D3D12_GPU_VIRTUAL_ADDRESS gpu; uint64_t offset; };
    Alloc upload_alloc(uint64_t size, uint64_t align = 256) {
        upload_pos = (upload_pos + align - 1) & ~(align - 1);
        if (upload_pos + size > ARENA) {
            if (size > ARENA) { gowc::log("[d3d12] upload of %llu bytes is too large\n", (unsigned long long)size); die(); }
            flush_and_wait();
        }
        uint64_t off = uint64_t(frame) * ARENA + upload_pos;
        upload_pos += size;
        return {upload_ptr + off, upload->GetGPUVirtualAddress() + off, off};
    }

    uint32_t srv_table_alloc(uint32_t n) {
        if (srv_pos + n > SRV_PER_FRAME) flush_and_wait();
        uint32_t i = uint32_t(frame) * SRV_PER_FRAME + srv_pos;
        srv_pos += n;
        return i;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE srv_gpu_cpu(uint32_t i) { return {srv_gpu->GetCPUDescriptorHandleForHeapStart().ptr + SIZE_T(i) * srv_inc}; }
    D3D12_GPU_DESCRIPTOR_HANDLE srv_gpu_gpu(uint32_t i) { return {srv_gpu->GetGPUDescriptorHandleForHeapStart().ptr + UINT64(i) * srv_inc}; }

    // PC harness: GPU timestamp query helpers (all no-ops when h_ts_ptr is null / harness is off)
    void ts_begin() {
        if (h_ts_ptr && !h_ts_open) {
            cl->EndQuery(h_ts_heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, UINT(frame * 2));
            h_ts_open = true;
        }
    }
    void dq_resolve() {
        DqGen& g0 = dq_slot[frame];
        const uint32_t used = uint32_t(g0.d.size());
        if (!dq_ptr || used <= g0.resolved) return;
        cl->ResolveQueryData(dq_heap.Get(), D3D12_QUERY_TYPE_OCCLUSION, UINT(frame * kDq + g0.resolved), UINT(used - g0.resolved),
                             dq_buf.Get(), UINT64(frame * kDq + g0.resolved) * 8);
        cl->ResolveQueryData(dq_sheap.Get(), D3D12_QUERY_TYPE_PIPELINE_STATISTICS, UINT(frame * kDq + g0.resolved), UINT(used - g0.resolved),
                             dq_sbuf.Get(), UINT64(frame * kDq + g0.resolved) * sizeof(D3D12_QUERY_DATA_PIPELINE_STATISTICS));
        g0.resolved = used;
    }
    // the slot's queries are done (its fence waited): spikes of the frame before it, judged by both neighbours
    void dq_read(int slot) {
        if (!dq_ptr) return;
        DqGen& c = dq_slot[slot];
        c.d.resize(c.resolved);
        c.at.clear();
        for (uint32_t i = 0; i < c.resolved; i++) {
            const D3D12_QUERY_DATA_PIPELINE_STATISTICS& ps = dq_sptr[slot * kDq + i];
            c.d[i].samples = dq_ptr[slot * kDq + i]; c.d[i].cin = ps.CInvocations; c.d[i].cprim = ps.CPrimitives; c.d[i].psinv = ps.PSInvocations;
            c.at[c.d[i].key] = i;
        }
        for (uint32_t li = 0; li < uint32_t(dq_last.d.size()); li++) {
            const DqInfo& d = dq_last.d[li];
            const auto b = dq_before.at.find(d.key), a = c.at.find(d.key);
            if (b == dq_before.at.end() || a == c.at.end()) continue;
            const DqInfo &db = dq_before.d[b->second], &da = c.d[a->second];
            if (!(d.samples > 6000 && d.samples > 4 * std::max(db.samples, da.samples) + 3000)) continue;
            gowc::log("[drawq] spike flip %llu draw %u: %llu samples (before %llu, after %llu) n %u v %u-%u rt %08x %ux%u tex0 %08x blend %x "
                      "vp %016llx fp %016llx | vertex bytes %s, indices %s, raced %u/%u/%u\n", (unsigned long long)dq_last.flip, d.index,
                      (unsigned long long)d.samples, (unsigned long long)db.samples, (unsigned long long)da.samples, d.n, d.vmin, d.vmax, d.rt,
                      d.w, d.h, d.tex0, d.blend, (unsigned long long)d.vp, (unsigned long long)d.fp,
                      d.vh == db.vh && d.vh == da.vh ? "same" : d.vh != db.vh && d.vh != da.vh && db.vh == da.vh ? "DIFFER (neighbours agree)" : "change",
                      d.ih == db.ih && d.ih == da.ih ? "same" : d.ih != db.ih && d.ih != da.ih && db.ih == da.ih ? "DIFFER (neighbours agree)" : "change",
                      db.raced, d.raced, da.raced);
            gowc::log("[drawq]   clipper in/out, pixel shader runs: before %llu/%llu %llu, now %llu/%llu %llu, after %llu/%llu %llu\n",
                      (unsigned long long)db.cin, (unsigned long long)db.cprim, (unsigned long long)db.psinv, (unsigned long long)d.cin,
                      (unsigned long long)d.cprim, (unsigned long long)d.psinv, (unsigned long long)da.cin, (unsigned long long)da.cprim,
                      (unsigned long long)da.psinv);
            // constants unlike both neighbours (beyond the neighbours' own change)
            const float *vl = &dq_last.vc[size_t(li) * 1872], *vb = &dq_before.vc[size_t(b->second) * 1872], *va = &c.vc[size_t(a->second) * 1872];
            int shown = 0, odd = 0;
            for (int r = 0; r < 468; r++) {
                float dev = 0, ref = 0;
                for (int k = 0; k < 4; k++) {
                    const float x = vl[4 * r + k], p = vb[4 * r + k], q = va[4 * r + k];
                    const float m = 0.5f * (p + q), span = std::fabs(p - q);
                    dev = std::max(dev, std::fabs(x - m) - span);
                    ref = std::max(ref, std::max(std::fabs(p), std::fabs(q)));
                    if (x != x) dev = 1e30f;
                }
                if (dev > 0.05f * ref + 0.05f) {
                    odd++;
                    if (shown++ < 24)
                        gowc::log("[drawq]   c%-3d now %g %g %g %g | before %g %g %g %g | after %g %g %g %g\n", r, vl[4 * r], vl[4 * r + 1], vl[4 * r + 2],
                                  vl[4 * r + 3], vb[4 * r], vb[4 * r + 1], vb[4 * r + 2], vb[4 * r + 3], va[4 * r], va[4 * r + 1], va[4 * r + 2], va[4 * r + 3]);
                }
            }
            gowc::log("[drawq]   %d constant rows unlike both neighbours\n", odd);
            static int dumps = 0;   // the first spikes of big meshes: constants of the 3 frames + the draw's data, for offline checks
            if (d.n >= 300) gowc::log("[drawq]   indexed %u ranges %u base %u index ea %08x\n", d.ind, d.nranges, d.ibase, d.iea);
            if (dumps < 6 && d.n >= 300 && d.iea) {
                char name[96]; snprintf(name, sizeof name, "dq_spike_%llu_%u.txt", (unsigned long long)dq_last.flip, d.index);
                if (FILE* f = fopen(name, "w")) {
                    dumps++;
                    fprintf(f, "draw %u flip %llu vp %016llx n %u v %u-%u samples %llu/%llu/%llu\n", d.index, (unsigned long long)dq_last.flip,
                            (unsigned long long)d.vp, d.n, d.vmin, d.vmax, (unsigned long long)db.samples, (unsigned long long)d.samples, (unsigned long long)da.samples);
                    const float* gens[3] = {vb, vl, va};
                    const char* gn[3] = {"before", "now", "after"};
                    for (int gi = 0; gi < 3; gi++) for (int r = 0; r < 468; r++)
                        fprintf(f, "c %s %d %.9g %.9g %.9g %.9g\n", gn[gi], r, gens[gi][4 * r], gens[gi][4 * r + 1], gens[gi][4 * r + 2], gens[gi][4 * r + 3]);
                    for (int i = 0; i < 16; i++) {
                        const uint32_t fm = d.afmt[i], type = fm & 0xf, size = (fm >> 4) & 0xf, stride = (fm >> 8) & 0xff;
                        if (!size || !d.aea[i]) continue;
                        static const uint32_t tb[8] = {0, 2, 4, 2, 1, 2, 4, 1};
                        const uint32_t elem = type == 6 ? 4 : tb[type & 7] * size;
                        for (uint32_t v = d.vmin; v <= d.vmax; v++) {
                            const uint8_t* q = mem(d.aea[i] + v * stride);
                            fprintf(f, "a %d %u %u %u ", i, type, size, v);
                            for (uint32_t k = 0; k < elem; k++) fprintf(f, "%02x", q[k]);
                            fprintf(f, "\n");
                        }
                    }
                    fprintf(f, "base %u\ni", d.ibase);
                    for (auto& rr : d.rg) for (uint32_t k = 0; k < rr.second; k++) {
                        const uint8_t* q = mem(d.iea + d.ielem * (rr.first + k));
                        fprintf(f, " %u", d.ielem == 2 ? uint32_t(q[0] << 8 | q[1]) : uint32_t(q[0] << 24 | q[1] << 16 | q[2] << 8 | q[3]));
                    }
                    fprintf(f, "\n");
                    fclose(f);
                    gowc::log("[drawq]   data in %s\n", name);
                }
            }
        }
        dq_before = std::move(dq_last);
        dq_last = std::move(c);
        c = DqGen{};
    }
    bool dq_begin() {
        if (!dq_on) return false;
        if (!dq_heap) {
            D3D12_QUERY_HEAP_DESC qhd{D3D12_QUERY_HEAP_TYPE_OCCLUSION, UINT(kDq * FRAMES), 0};
            D3D12_HEAP_PROPERTIES rhp{D3D12_HEAP_TYPE_READBACK};
            D3D12_RESOURCE_DESC qbd = buffer_desc(uint64_t(kDq) * FRAMES * 8);
            void* p = nullptr;
            if (FAILED(dev->CreateQueryHeap(&qhd, IID_PPV_ARGS(&dq_heap))) ||
                FAILED(dev->CreateCommittedResource(&rhp, D3D12_HEAP_FLAG_NONE, &qbd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&dq_buf))) ||
                FAILED(dq_buf->Map(0, nullptr, &p))) {
                gowc::log("[drawq] no query heap\n");
                return false;
            }
            D3D12_QUERY_HEAP_DESC shd{D3D12_QUERY_HEAP_TYPE_PIPELINE_STATISTICS, UINT(kDq * FRAMES), 0};
            D3D12_RESOURCE_DESC sbd = buffer_desc(uint64_t(kDq) * FRAMES * sizeof(D3D12_QUERY_DATA_PIPELINE_STATISTICS));
            void* sp = nullptr;
            if (FAILED(dev->CreateQueryHeap(&shd, IID_PPV_ARGS(&dq_sheap))) ||
                FAILED(dev->CreateCommittedResource(&rhp, D3D12_HEAP_FLAG_NONE, &sbd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&dq_sbuf))) ||
                FAILED(dq_sbuf->Map(0, nullptr, &sp))) {
                gowc::log("[drawq] no query heap\n");
                return false;
            }
            dq_ptr = static_cast<const uint64_t*>(p);
            dq_sptr = static_cast<const D3D12_QUERY_DATA_PIPELINE_STATISTICS*>(sp);
            gowc::log("[drawq] on\n");
        }
        DqGen& g0 = dq_slot[frame];
        if (g0.d.size() >= kDq) return false;
        if (g0.d.empty()) { g0.flip = g.flip_count.load() + 1; dq_seen.clear(); }
        cl->BeginQuery(dq_heap.Get(), D3D12_QUERY_TYPE_OCCLUSION, UINT(frame * kDq + g0.d.size()));
        cl->BeginQuery(dq_sheap.Get(), D3D12_QUERY_TYPE_PIPELINE_STATISTICS, UINT(frame * kDq + g0.d.size()));
        return true;
    }
    void dq_end(uint64_t vp, uint64_t fp, uint32_t n, uint32_t vmin, uint32_t vmax, uint64_t vh, uint64_t ih, uint32_t raced) {
        DqGen& g0 = dq_slot[frame];
        cl->EndQuery(dq_heap.Get(), D3D12_QUERY_TYPE_OCCLUSION, UINT(frame * kDq + g0.d.size()));
        cl->EndQuery(dq_sheap.Get(), D3D12_QUERY_TYPE_PIPELINE_STATISTICS, UINT(frame * kDq + g0.d.size()));
        DqInfo d{};
        d.vp = vp; d.fp = fp; d.vh = vh; d.ih = ih; d.raced = raced; d.index = st_draws; d.n = n; d.vmin = vmin; d.vmax = vmax;
        d.rt = bound_color[0] ? bound_color[0]->addr : 0; d.w = bound_w; d.h = bound_h;
        d.tex0 = reg(M_TEXTURE); d.blend = reg(M_BLEND_ENABLE) ? reg(M_BLEND_DF) : 0;
        const uint64_t k0 = vp * 0x9e3779b97f4a7c15ull ^ fp ^ (uint64_t(n) << 40) ^ (uint64_t(vmin) << 20) ^ d.rt ^ (uint64_t(d.tex0) << 32);
        d.key = k0 + 0x632be59bd9b4e019ull * dq_seen[k0]++;
        g0.d.push_back(d);
        g0.vc.insert(g0.vc.end(), &vconst[0][0], &vconst[0][0] + 1872);
    }
    void ts_end_and_resolve() {
        dq_resolve();
        if (h_ts_ptr && h_ts_open) {
            cl->EndQuery(h_ts_heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, UINT(frame * 2 + 1));
            cl->ResolveQueryData(h_ts_heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, UINT(frame * 2), 2,
                                 h_ts_buf.Get(), UINT64(frame * 2) * sizeof(uint64_t));
            h_ts_open = false;
            h_ts_submitted[frame] = true;
        }
    }
    void ts_read_slot(int slot, bool accumulate_only) {
        if (h_ts_ptr && h_ts_submitted[slot]) {
            const uint64_t t0 = h_ts_ptr[slot * 2];
            const uint64_t t1 = h_ts_ptr[slot * 2 + 1];
            if (t1 >= t0 && h_ts_freq > 0) {
                h_ts_accum_ms[slot] += double(t1 - t0) * 1000.0 / double(h_ts_freq);
                h_ts_has_sample[slot] = true;
            }
            h_ts_submitted[slot] = false;
        }
        if (!accumulate_only && h_ts_has_sample[slot]) {
            gowc::harness::on_gpu_frame_ms(h_ts_accum_ms[slot]);
            h_ts_accum_ms[slot] = 0.0;
            h_ts_has_sample[slot] = false;
        }
    }

    bool list_open = true;
    void begin_list() {
        if (list_open) return;
        HR(cl->Reset(alloc[frame].Get(), nullptr));
        list_open = true;
        set_heaps();
        ts_begin();
    }
    void set_heaps() {
        rec_valid = false;
        ID3D12DescriptorHeap* h[2] = {srv_gpu.Get(), smp_gpu.Get()};
        cl->SetDescriptorHeaps(2, h);
    }
    // submit everything recorded so far, wait for the GPU, and restart in the same frame slot
    void flush_and_wait() {
        if (list_open) {
            ts_end_and_resolve();
            HR(cl->Close()); ID3D12CommandList* l[1] = {cl.Get()}; queue->ExecuteCommandLists(1, l); list_open = false;
        }
        wait_gpu();
        ts_read_slot(frame, true);
        HR(alloc[frame]->Reset());
        upload_pos = 0; srv_pos = 0; srv_gen++;
        begin_list();
        vconst_dirty = true;
        rebind_targets();
    }
    void wait_gpu() {
        uint64_t v = ++fence_value;
        queue->Signal(fence.Get(), v);
        if (fence->GetCompletedValue() < v) { fence->SetEventOnCompletion(v, fence_event); WaitForSingleObject(fence_event, INFINITE); }
    }
    void end_frame() {
        ts_end_and_resolve();
        HR(cl->Close());
        ID3D12CommandList* l[1] = {cl.Get()};
        queue->ExecuteCommandLists(1, l);
        list_open = false;
    }
    void next_frame() {
        frame_fence[frame] = ++fence_value;
        queue->Signal(fence.Get(), fence_value);
        frame = (frame + 1) % FRAMES;
        if (fence->GetCompletedValue() < frame_fence[frame]) {
            const uint64_t wt0 = gowc::harness::enabled() ? rsx_ticks() : 0;   // PC harness
            fence->SetEventOnCompletion(frame_fence[frame], fence_event);
            WaitForSingleObject(fence_event, INFINITE);
            if (wt0) {
                static const uint64_t qf = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return uint64_t(f.QuadPart); }();
                if (qf) gowc::harness::on_rsx_wait_ns((rsx_ticks() - wt0) * 1000000000ull / qf);
            }
        }
        ts_read_slot(frame, false);   // PC harness: publish completed GPU frame time (no-op when off)
        dq_read(frame);               // (PC test aid GOWC_DRAWQ)
        HR(alloc[frame]->Reset());
        upload_pos = 0; srv_pos = 0; srv_gen++;
        begin_list();
        vconst_dirty = true;
        rebind_targets();
        frame_serial++;
    }

    void barrier(ID3D12Resource* r, D3D12_RESOURCE_STATES& cur, D3D12_RESOURCE_STATES to) {
        if (cur == to) return;
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, cur, to};
        cl->ResourceBarrier(1, &b);
        cur = to;
    }

    // ---------------------------------------------------------------- texture change detection (see g_copy_serial)
    bool texture_unchanged(Texture& tx, uint32_t size) {
        if (!g_tex_hash) return true;
        if (tx.checked_frame == frame_serial && tx.checked_copy == g_copy_serial) return true;
        tx.checked_frame = frame_serial;
        tx.checked_copy = g_copy_serial;
        return fnv(mem(tx.desc.addr), size) == tx.content;
    }

    // ---------------------------------------------------------------- surfaces
    static DXGI_FORMAT color_format(uint32_t f, DXGI_FORMAT* srv) {
        DXGI_FORMAT r;
        switch (f) {
        case 1: case 2: r = DXGI_FORMAT_B5G5R5A1_UNORM; break;
        case 3: r = DXGI_FORMAT_B5G6R5_UNORM; break;
        case 9: r = DXGI_FORMAT_R8_UNORM; break;
        case 10: r = DXGI_FORMAT_R8G8_UNORM; break;
        case 11: r = DXGI_FORMAT_R16G16B16A16_FLOAT; break;
        case 12: r = DXGI_FORMAT_R32G32B32A32_FLOAT; break;
        case 13: r = DXGI_FORMAT_R32_FLOAT; break;
        case 14: case 15: case 16: r = DXGI_FORMAT_R8G8B8A8_UNORM; break;
        default: r = DXGI_FORMAT_B8G8R8A8_UNORM; break;   // 4, 5, 8
        }
        if (srv) *srv = r;
        return r;
    }

    // (w, h: the resource's size, so the game's size times `scale`. A surface made at a larger scale serves a pass
    // of a smaller one, as a larger surface serves a smaller pass: a game's depth buffer is bound for its scene and
    // its small passes alike, and D3D12 addresses both targets by the same pixel. A change of the setting remakes
    // them all, so a target is never drawn at another scale than the rest of the frame)
    // (gw, gh: the game's size; PC: scales need not be whole numbers, the resource is scaled(gw, scale) wide)
    static uint32_t scaled(uint32_t n, float s) { return s == 1.0f ? n : uint32_t(std::ceil(double(n) * s - 0.01)); }
    Surface* get_surface(uint32_t addr, uint32_t pitch, uint32_t fmt, bool depth, uint32_t gw, uint32_t gh, float scale = 1) {
        const uint32_t setting = ups::scale_gen(platform::settings::render_scale_gen());
        const uint32_t w = scaled(gw, scale), h = scaled(gh, scale);
        auto key = std::make_pair(addr, depth);
        auto it = surfaces.find(key);
        Surface old;
        bool keep = false;
        if (it != surfaces.end()) {
            Surface& s = it->second;
            if (s.rsx_fmt == fmt && s.scale >= scale && s.made_at == setting && s.w >= w && s.h >= h) { s.pitch = pitch; return &s; }
            // remade for a new RenderScale (or upscaler setting, or a larger scale): an A8R8G8B8 target keeps its
            // picture, stretched (a paused game flips display buffers it does not draw again)
            keep = (s.made_at != setting || s.scale < scale) && !depth && s.rsx_fmt == fmt && s.fmt == DXGI_FORMAT_B8G8R8A8_UNORM && s.last_write;
            for (auto& b : bound_color) if (b == &s) b = nullptr;
            if (bound_depth == &s) bound_depth = nullptr;
            old = std::move(s);
            surfaces.erase(it);
        }
        Surface s;
        s.addr = addr; s.pitch = pitch; s.w = std::max(w, 1u); s.h = std::max(h, 1u); s.rsx_fmt = fmt; s.depth = depth; s.scale = scale; s.made_at = setting;
        s.gw = gw; s.gh = gh; s.content = scale;
        D3D12_RESOURCE_DESC d{};
        d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = s.w; d.Height = s.h; d.DepthOrArraySize = 1; d.MipLevels = 1;
        d.SampleDesc.Count = 1;
        D3D12_CLEAR_VALUE cv{};
        if (depth) {
            bool z16 = (fmt & 0xff) == 1;
            d.Format = z16 ? DXGI_FORMAT_R16_TYPELESS : DXGI_FORMAT_R24G8_TYPELESS;
            s.fmt = z16 ? DXGI_FORMAT_D16_UNORM : DXGI_FORMAT_D24_UNORM_S8_UINT;
            s.srv_fmt = z16 ? DXGI_FORMAT_R16_UNORM : DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
            d.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
            cv.Format = s.fmt; cv.DepthStencil = {1.0f, 0};
            s.state = D3D12_RESOURCE_STATE_DEPTH_WRITE;
        } else {
            s.fmt = color_format(fmt, &s.srv_fmt);
            d.Format = s.fmt;
            d.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            cv.Format = s.fmt;
            s.state = D3D12_RESOURCE_STATE_RENDER_TARGET;
        }
        D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
        HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, s.state, &cv, IID_PPV_ARGS(&s.res)));
        if (depth) { s.view = dsv_heap.alloc(); D3D12_DEPTH_STENCIL_VIEW_DESC dv{s.fmt, D3D12_DSV_DIMENSION_TEXTURE2D}; dev->CreateDepthStencilView(s.res.Get(), &dv, dsv_heap.at(s.view)); }
        else { s.view = rtv_heap.alloc(); dev->CreateRenderTargetView(s.res.Get(), nullptr, rtv_heap.at(s.view)); }
        s.srv = srv_cpu.alloc();
        D3D12_SHADER_RESOURCE_VIEW_DESC sv{};
        sv.Format = s.srv_fmt; sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D; sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sv.Texture2D.MipLevels = 1;
        dev->CreateShaderResourceView(s.res.Get(), &sv, srv_cpu.at(s.srv));
        // start from the current memory contents for color targets the CPU may have drawn into
        if (!depth) {
            if (depth) cl->ClearDepthStencilView(dsv_heap.at(s.view), D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 0, nullptr);
            else { float z[4] = {0, 0, 0, 0}; cl->ClearRenderTargetView(rtv_heap.at(s.view), z, 0, nullptr); }
        } else cl->ClearDepthStencilView(dsv_heap.at(s.view), D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 0, nullptr);
        gowc::log("[d3d12] surface %s %08x %ux%u fmt %x pitch %u\n", depth ? "depth" : "color", addr, s.w, s.h, fmt, pitch);
        auto r = surfaces.emplace(key, std::move(s));
        if (keep) stretch_copy(old, r.first->second);
        if (old.res) release_surface(old);
        return &r.first->second;
    }

    // (PC render resolution) `from`'s picture drawn into `to` at `to`'s scale, over the game pixels both cover
    void stretch_copy(Surface& from, Surface& to) {
        barrier(from.res.Get(), from.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        barrier(to.res.Get(), to.state, D3D12_RESOURCE_STATE_RENDER_TARGET);
        D3D12_CPU_DESCRIPTOR_HANDLE rt = rtv_heap.at(to.view);
        cl->OMSetRenderTargets(1, &rt, FALSE, nullptr);
        uint32_t t = srv_table_alloc(1);
        dev->CopyDescriptorsSimple(1, srv_gpu_cpu(t), srv_cpu.at(from.srv), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        rec_valid = false; cl->SetGraphicsRootSignature(blit_root.Get());
        cl->SetPipelineState(blit_pso.Get());
        const float fx = float(from.w) / from.content / (float(to.w) / to.scale);
        const float fy = float(from.h) / from.content / (float(to.h) / to.scale);
        float rect[8] = {-1, 1, 2 * fx, 2 * fy, 0, 0, 0, 0};
        cl->SetGraphicsRoot32BitConstants(0, 8, rect, 0);
        cl->SetGraphicsRootDescriptorTable(1, srv_gpu_gpu(t));
        D3D12_VIEWPORT vp{0, 0, float(to.w), float(to.h), 0, 1};
        D3D12_RECT sc{0, 0, LONG(to.w), LONG(to.h)};
        cl->RSSetViewports(1, &vp);
        cl->RSSetScissorRects(1, &sc);
        cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cl->DrawInstanced(3, 1, 0, 0);
        to.last_write = ++draw_serial;
        rebind_targets();
    }

    void release_surface(Surface& s) {
        for (auto& b : bound_color) if (b == &s) b = nullptr;
        if (bound_depth == &s) bound_depth = nullptr;
        // keep the resource alive until the GPU is done with it
        wait_gpu_lazy(s.res);
        if (s.depth) dsv_heap.release(s.view); else rtv_heap.release(s.view);
        srv_cpu.release(s.srv);
        if (s.as_color) {
            wait_gpu_lazy(s.as_color);
            rtv_heap.release(s.as_color_rtv); srv_cpu.release(s.as_color_srv); srv_cpu.release(s.stencil_srv);
        }
        if (s.fb_copy) { wait_gpu_lazy(s.fb_copy); srv_cpu.release(s.fb_srv); }
        for (auto& r : s.reint)
            if (r.res) { wait_gpu_lazy(r.res); rtv_heap.release(r.rtv); srv_cpu.release(r.srv); }
    }
    std::vector<std::pair<uint64_t, ComPtr<ID3D12Resource>>> graveyard;
    void wait_gpu_lazy(ComPtr<ID3D12Resource> r) { graveyard.emplace_back(fence_value + FRAMES + 1, std::move(r)); }
    void collect_graveyard() {
        uint64_t done = fence->GetCompletedValue();
        graveyard.erase(std::remove_if(graveyard.begin(), graveyard.end(), [&](auto& e) { return e.first <= done; }), graveyard.end());
    }

    // window origin: SHADER_WINDOW bit 12 is set for a bottom-left origin (CELL_GCM_WINDOW_ORIGIN_BOTTOM, y up from the
    // last row) and clear for top-left (ORIGIN_TOP, row 0 at the top); games pair the top origin with a negative
    // viewport Y scale
    bool origin_bottom() const { return (reg(M_SHADER_WINDOW) >> 12) & 1; }

    bool bind_targets() {
        uint32_t target = reg(M_COLOR_TARGET);
        uint32_t fmtw = reg(M_SURFACE_FORMAT);
        uint32_t cfmt = fmtw & 0x1f, zfmt = (fmtw >> 5) & 7;
        uint32_t cw = reg(M_SURFACE_CLIP_H), ch = reg(M_SURFACE_CLIP_V);
        uint32_t w = (cw & 0xffff) + (cw >> 16), h = (ch & 0xffff) + (ch >> 16);
        if (w == 0 || h == 0) return false;
        // SURFACE_FORMAT bits 12..15, the antialias mode: 3 DIAGONAL_CENTERED_2 (two samples side by side: the
        // surface in memory is 2w x h), 4 SQUARE_CENTERED_4 / 5 SQUARE_ROTATED_4 (2w x 2h). The clip and the
        // viewport, scissor and clear rectangles stay in pixels; the targets are made at the samples' size and
        // the rectangles scaled to it (the game's resolve then samples the whole 2w-wide surface)
        uint32_t aa = (fmtw >> 12) & 0xf;
        uint32_t sx = (aa == 3 || aa == 4 || aa == 5) ? 2 : 1, sy = (aa == 4 || aa == 5) ? 2 : 1;
        // PC render resolution (settings RenderScale): targets of at least 600x300 (the scene, its half-size passes,
        // the display) are made that many times larger, the same way as the samples above; the fragment position
        // is scaled back (pc_scale), so the game's passes address them in its own pixels
        // (PC: with an upscaler on, ups::target_scale: the render size's scale for the 3D scene, the
        // output's after it)
        const bool large = w >= 600 && h >= 300;
        const float rs = large ? ups::target_scale(platform::settings::render_scale()) : 1.0f;
        bound_lw = w; bound_lh = h; bound_sx = float(sx) * rs; bound_sy = float(sy) * rs; bound_rs = rs;
        bound_aa = sx * sy; bound_large = large;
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
        for (int i = 0; i < 4; i++) bound_color[i] = col[i];
        bound_depth = z; bound_count = n; bound_w = w; bound_h = h;
        if (!same) rebind_targets();
        else transition_targets();
        return true;
    }
    void transition_targets() {
        for (uint32_t i = 0; i < bound_count; i++) if (bound_color[i]) barrier(bound_color[i]->res.Get(), bound_color[i]->state, D3D12_RESOURCE_STATE_RENDER_TARGET);
        if (bound_depth) barrier(bound_depth->res.Get(), bound_depth->state, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    }
    void rebind_targets() {
        if (!list_open) return;
        transition_targets();
        D3D12_CPU_DESCRIPTOR_HANDLE rt[5];
        uint32_t n = 0;
        for (uint32_t i = 0; i < bound_count; i++) rt[n++] = rtv_heap.at(bound_color[i] ? bound_color[i]->view : null_rtv);
        if (mv_bound) {   // (PC upscaling) the motion vectors as the fifth target
            while (n < 4) rt[n++] = rtv_heap.at(null_rtv);
            rt[n++] = {SIZE_T(mv_rtv)};
        }
        D3D12_CPU_DESCRIPTOR_HANDLE ds{};
        if (bound_depth) ds = dsv_heap.at(bound_depth->view);
        cl->OMSetRenderTargets(n, n ? rt : nullptr, FALSE, bound_depth ? &ds : nullptr);
    }

    // ---------------------------------------------------------------- clear
    void clear(uint32_t mask) {
        if (!bind_targets()) return;
        st_clears++;
        if (drawlog_now())
            gowc::log("[clear] mask %x rt0 %08x z %08x zclear %08x color %08x\n", mask, bound_color[0] ? bound_color[0]->addr : 0, bound_depth ? bound_depth->addr : 0, reg(M_ZSTENCIL_CLEAR), reg(M_COLOR_CLEAR));
        uint32_t rh = reg(M_CLEAR_RECT_H), rv = reg(M_CLEAR_RECT_V);
        D3D12_RECT r{LONG(rh & 0xffff), LONG(rv & 0xffff), LONG((rh & 0xffff) + (rh >> 16)), LONG((rv & 0xffff) + (rv >> 16))};
        r = {LONG(std::lround(r.left * bound_sx)), LONG(std::lround(r.top * bound_sy)), LONG(std::lround(r.right * bound_sx)), LONG(std::lround(r.bottom * bound_sy))};        if (r.right <= r.left || r.bottom <= r.top) r = {0, 0, LONG(bound_w), LONG(bound_h)};
        if (origin_bottom()) { LONG t = r.top; r.top = LONG(bound_h) - r.bottom; r.bottom = LONG(bound_h) - t; }
        if (mask & 0xf0) {
            uint32_t c = reg(M_COLOR_CLEAR);
            float col[4] = {((c >> 16) & 0xff) / 255.0f, ((c >> 8) & 0xff) / 255.0f, (c & 0xff) / 255.0f, (c >> 24) / 255.0f};
            for (uint32_t i = 0; i < bound_count; i++) if (bound_color[i]) {
                cl->ClearRenderTargetView(rtv_heap.at(bound_color[i]->view), col, 1, &r);
                bound_color[i]->last_write = ++draw_serial;
                if (bound_large) bound_color[i]->content = bound_rs;
            }
        }
        if ((mask & 3) && bound_depth) {
            uint32_t v = reg(M_ZSTENCIL_CLEAR);
            bool z16 = (bound_depth->rsx_fmt & 0xff) == 1;
            float zd = z16 ? (v & 0xffff) / 65535.0f : (v >> 8) / 16777215.0f;
            D3D12_CLEAR_FLAGS f = D3D12_CLEAR_FLAGS(((mask & 1) ? D3D12_CLEAR_FLAG_DEPTH : 0) | ((mask & 2) && !z16 ? D3D12_CLEAR_FLAG_STENCIL : 0));
            if (f) { cl->ClearDepthStencilView(dsv_heap.at(bound_depth->view), f, zd, UINT8(v & 0xff), 1, &r); bound_depth->last_write = ++draw_serial; }
            if (f & D3D12_CLEAR_FLAG_STENCIL) bound_depth->stencil_clear = uint8_t(v & 0xff);
            if (f && bound_large) bound_depth->content = bound_rs;
        }
    }

    // ---------------------------------------------------------------- shaders
    // key hash for the in-memory caches (PSOs, samplers, textures): 8 bytes per step, multiply / xor-shift mixing
    static uint64_t fnv(const void* p, size_t n, uint64_t h = 0xcbf29ce484222325ull) {
        const uint8_t* b = static_cast<const uint8_t*>(p);
        size_t i = 0;
        for (; i + 8 <= n; i += 8) {
            uint64_t w;
            memcpy(&w, b + i, 8);
            h = (h ^ w) * 0x9E3779B97F4A7C15ull;
            h ^= h >> 29;
        }
        for (; i < n; i++) { h ^= b[i]; h *= 0x100000001b3ull; }
        return h ^ (h >> 32);
    }

    // one FXC compile (any thread): the bytecode, or false with FXC's message
    static bool fxc(const std::string& hlsl, const char* target, const char* name, ShaderBlob& out, std::string& err_out) {
        // (test aid: GOWC_FXC_OPT=skip|0..3 picks the optimization, GOWC_FXCLOG=1 logs each compile's time)
        static const UINT fxc_flags = [] {
            const char* e = std::getenv("GOWC_FXC_OPT");
            if (!e) return UINT(D3DCOMPILE_OPTIMIZATION_LEVEL2);
            if (!strcmp(e, "skip")) return UINT(D3DCOMPILE_SKIP_OPTIMIZATION);
            const UINT lv[4] = {D3DCOMPILE_OPTIMIZATION_LEVEL0, D3DCOMPILE_OPTIMIZATION_LEVEL1, D3DCOMPILE_OPTIMIZATION_LEVEL2, D3DCOMPILE_OPTIMIZATION_LEVEL3};
            return lv[std::clamp(atoi(e), 0, 3)];
        }();
        static const bool fxc_log = std::getenv("GOWC_FXCLOG") != nullptr;
        ComPtr<ID3DBlob> code, err;
        const auto t0 = std::chrono::steady_clock::now();
        HRESULT hr = D3DCompile(hlsl.data(), hlsl.size(), name, nullptr, nullptr, "main", target, fxc_flags, 0, &code, &err);
        if (fxc_log) gowc::log("[fxc] %s %zu chars %.1f ms\n", name, hlsl.size(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        if (FAILED(hr)) { err_out = err ? static_cast<const char*>(err->GetBufferPointer()) : "?"; return false; }
        out.code.assign(static_cast<uint8_t*>(code->GetBufferPointer()), static_cast<uint8_t*>(code->GetBufferPointer()) + code->GetBufferSize());
        return true;
    }

    void compile_worker() {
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
            d.vertex = j.target[0] == 'v';
            d.ok = fxc(j.hlsl, j.target.c_str(), j.name.c_str(), d.blob, d.err);
            if (d.ok) std::ofstream(j.path, std::ios::binary).write(reinterpret_cast<const char*>(d.blob.code.data()), std::streamsize(d.blob.code.size()));
            else { d.hlsl = std::move(j.hlsl); d.target = j.target; }
            std::lock_guard lk(cj_mx);
            cj_done.push_back(std::move(d));
            cj_has_done.store(true, std::memory_order_release);
        }
    }
    void pso_worker() {
        static const bool pso_log = std::getenv("GOWC_FXCLOG") != nullptr;   // (test aid: slow PSO creations too)
        for (;;) {
            PsoJob j;
            {
                std::unique_lock lk(pso_mx);
                pso_cv.wait(lk, [&] { return !pso_queue.empty(); });
                j = pso_queue.front();
                pso_queue.pop_front();
            }
            PsoDone d;
            d.key = j.key;
            const auto t0 = std::chrono::steady_clock::now();
            d.hr = dev->CreateGraphicsPipelineState(&j.d, IID_PPV_ARGS(&d.p));
            d.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            if (pso_log && d.ms > 5) gowc::log("[pso] created in %.1f ms\n", d.ms);
            {
                std::lock_guard lk(pso_mx);
                pso_done.push_back(std::move(d));
                pso_has_done.store(true, std::memory_order_release);
            }
            pso_done_cv.notify_all();
        }
    }
    void start_compile_workers() {
        cj_async = !std::getenv("GOWC_SYNC_SHADERS");
        if (!cj_async) return;
        const unsigned n = std::clamp(std::thread::hardware_concurrency() / 2, 2u, 6u);
        for (unsigned i = 0; i < n; ++i) {
            std::thread t([this] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); compile_worker(); });
            t.detach();
        }
        std::thread([this] { pso_worker(); }).detach();
        gowc::log("[d3d12] %u shader compile threads, 1 pipeline thread\n", n);
    }
    // (RSX thread) PSOs finished by the pipeline thread into the cache
    void pso_drain() {
        if (!pso_has_done.load(std::memory_order_acquire)) return;
        std::vector<PsoDone> done;
        {
            std::lock_guard lk(pso_mx);
            done.swap(pso_done);
            pso_has_done.store(false, std::memory_order_relaxed);
        }
        for (auto& d : done) {
            pso_pending.erase(d.key);
            if (SUCCEEDED(d.hr)) psos[d.key] = d.p;
            else { gowc::log("[d3d12] PSO creation failed %08lx\n", (unsigned long)d.hr); pso_failed.insert(d.key); }
        }
    }
    // (RSX thread) programs finished by the workers into the caches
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
            if (d.ok) { (d.vertex ? vs_cache : ps_cache).emplace(d.hash, std::move(d.blob)); continue; }
            gowc::log("[d3d12] shader compile failed (%s):\n%s\n---- source ----\n%s\n", d.target.c_str(), d.err.c_str(), d.hlsl.c_str());
            failed_shaders.insert(d.hash);
        }
    }

    // a program's bytecode: from memory, the disk cache or FXC. With `pending` given and the workers on, a program that
    // needs FXC is queued and nullptr comes back with *pending set (also while it is still queued or compiling).
    const ShaderBlob* compile(std::unordered_map<uint64_t, ShaderBlob>& cache, const std::string& hlsl, const char* target, uint64_t& text_hash,
                              bool* pending = nullptr) {
        text_hash = fnv(hlsl.data(), hlsl.size(), fnv(target, strlen(target)));
        auto it = cache.find(text_hash);
        if (it != cache.end()) return &it->second;
        if (failed_shaders.count(text_hash)) return nullptr;
        if (pending && cj_pending.count(text_hash)) { *pending = true; return nullptr; }
        char name[64]; snprintf(name, sizeof name, "%016llx.%s", (unsigned long long)text_hash, target);
        fs::path p = cache_dir / name;
        ShaderBlob b;
        std::ifstream in(p, std::ios::binary);
        if (in) b.code.assign(std::istreambuf_iterator<char>(in), {});
        if (b.code.empty()) {
            st_compiles++;
            if (pending && cj_async) {
                cj_pending.insert(text_hash);
                {
                    std::lock_guard lk(cj_mx);
                    cj_queue.push_back({text_hash, hlsl, target, name, p});
                }
                cj_cv.notify_one();
                *pending = true;
                return nullptr;
            }
            std::string err;
            if (!fxc(hlsl, target, name, b, err)) {
                gowc::log("[d3d12] shader compile failed (%s):\n%s\n---- source ----\n%s\n", target, err.c_str(), hlsl.c_str());
                failed_shaders.insert(text_hash);
                return nullptr;
            }
            std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(b.code.data()), std::streamsize(b.code.size()));
        }
        return &cache.emplace(text_hash, std::move(b)).first->second;
    }

    // ---------------------------------------------------------------- fixed-function state translation
    static D3D12_BLEND blend_factor(uint32_t f, bool alpha) {
        switch (f) {
        case 0: return D3D12_BLEND_ZERO; case 1: return D3D12_BLEND_ONE;
        case 0x300: return alpha ? D3D12_BLEND_SRC_ALPHA : D3D12_BLEND_SRC_COLOR;
        case 0x301: return alpha ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_INV_SRC_COLOR;
        case 0x302: return D3D12_BLEND_SRC_ALPHA; case 0x303: return D3D12_BLEND_INV_SRC_ALPHA;
        case 0x304: return D3D12_BLEND_DEST_ALPHA; case 0x305: return D3D12_BLEND_INV_DEST_ALPHA;
        case 0x306: return alpha ? D3D12_BLEND_DEST_ALPHA : D3D12_BLEND_DEST_COLOR;
        case 0x307: return alpha ? D3D12_BLEND_INV_DEST_ALPHA : D3D12_BLEND_INV_DEST_COLOR;
        case 0x308: return D3D12_BLEND_SRC_ALPHA_SAT;
        case 0x8001: case 0x8003: return D3D12_BLEND_BLEND_FACTOR;
        case 0x8002: case 0x8004: return D3D12_BLEND_INV_BLEND_FACTOR;
        }
        return D3D12_BLEND_ONE;
    }
    static D3D12_BLEND_OP blend_op(uint32_t e) {
        switch (e) {
        case 0x8007: return D3D12_BLEND_OP_MIN; case 0x8008: return D3D12_BLEND_OP_MAX;
        case 0x800A: return D3D12_BLEND_OP_SUBTRACT; case 0x800B: case 0xF005: return D3D12_BLEND_OP_REV_SUBTRACT;
        }
        return D3D12_BLEND_OP_ADD;
    }
    static D3D12_COMPARISON_FUNC cmp(uint32_t f) {
        switch (f & 0xf) {
        case 0: return D3D12_COMPARISON_FUNC_NEVER; case 1: return D3D12_COMPARISON_FUNC_LESS; case 2: return D3D12_COMPARISON_FUNC_EQUAL;
        case 3: return D3D12_COMPARISON_FUNC_LESS_EQUAL; case 4: return D3D12_COMPARISON_FUNC_GREATER; case 5: return D3D12_COMPARISON_FUNC_NOT_EQUAL;
        case 6: return D3D12_COMPARISON_FUNC_GREATER_EQUAL;
        }
        return D3D12_COMPARISON_FUNC_ALWAYS;
    }
    static D3D12_STENCIL_OP sop(uint32_t o) {
        switch (o) {
        case 0: return D3D12_STENCIL_OP_ZERO; case 0x1E01: return D3D12_STENCIL_OP_REPLACE; case 0x1E02: return D3D12_STENCIL_OP_INCR_SAT;
        case 0x1E03: return D3D12_STENCIL_OP_DECR_SAT; case 0x150A: return D3D12_STENCIL_OP_INVERT; case 0x8507: return D3D12_STENCIL_OP_INCR;
        case 0x8508: return D3D12_STENCIL_OP_DECR;
        }
        return D3D12_STENCIL_OP_KEEP;
    }

    // ---------------------------------------------------------------- textures & samplers
    uint32_t texture_srv(uint32_t unit, uint32_t& dim_out) {
        uint32_t b = M_TEXTURE + 0x20 * unit;
        uint32_t off = reg(b), fmt = reg(b + 4), rect = reg(b + 0x18), c3 = reg(M_TEXTURE_CONTROL3 + 4 * unit);
        TexDesc t;
        memset(&t, 0, sizeof t);   // hashed as a key: no stray padding bytes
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
        if (!t.addr) return null_srv[1];
        static const int null_fmt = [] { const char* e = std::getenv("GOWC_NULL_TEXFMT"); return e ? int(strtol(e, nullptr, 16)) : -1; }();   // diagnostics: sample zero for one format
        if (int(t.format) == null_fmt) return null_srv[1];
        if (static const char* na = std::getenv("GOWC_NULL_TEX"); na) {   // diagnostics: sample zero for these addresses (hex, comma separated)
            char hex[16]; snprintf(hex, sizeof hex, "%08x", t.addr);
            if (strstr(na, hex)) return null_srv[1];
        }
        // render-to-texture: a surface at this address
        bool depth_tex = is_depth_format(t.format);
        auto it = surfaces.find({t.addr, depth_tex});
        if (it == surfaces.end()) it = surfaces.find({t.addr, !depth_tex});
        if (drawlog_now()) {
            gowc::log("[tex] unit %u addr %08x fmt %02x %ux%u dim %u pitch %x mips %u remap %x ctl %08x wrap %08x filt %08x border %08x%s\n", unit, t.addr, t.format, t.w, t.h, t.dim, t.pitch, t.mips,
                reg(b + 0x10), reg(b + 0x0C), reg(b + 8), reg(b + 0x14), reg(b + 0x1C),
                it != surfaces.end() ? " (surface)" : "");
            // diagnostics: GOWC_TEXDUMP=1 saves the top level of compressed and A8R8G8B8 textures (texdump/<addr>_<fmt>_<w>x<h>.bin)
            static const bool texdump = std::getenv("GOWC_TEXDUMP") != nullptr;
            uint32_t f = t.format & ~0x60u;
            if (texdump && it == surfaces.end() && t.dim == 2 && (f == 0x86 || f == 0x87 || f == 0x88 || f == 0x85 || f == 0x9e)) {
                uint32_t bytes = f == 0x85 || f == 0x9e ? texture_memory_size(t) : ((t.w + 3) / 4) * ((t.h + 3) / 4) * (f == 0x86 ? 8 : 16);
                char name[96]; snprintf(name, sizeof name, "texdump/%08x_%02x_%ux%u.bin", t.addr, f, t.w, t.h);
                if (FILE* fp = fopen(name, "wb")) { fwrite(mem(t.addr), 1, bytes, fp); fclose(fp); }
            }
        }
        if (it != surfaces.end() && !t.cube && t.dim == 2) {
            Surface& s = it->second;
            // (PC upscaling) a picture drawn at another scale than the target's: in its top-left part
            tex_surf[unit] = &s;
            if (std::fabs(s.content - s.scale) > 1e-4f) { tex_fx[unit] = s.content * float(s.gw) / float(s.w); tex_fy[unit] = s.content * float(s.gh) / float(s.h); }
            bool bound = false;
            bool bound_as_color = false;
            for (uint32_t i = 0; i < bound_count; i++) if (bound_color[i] == &s) bound = bound_as_color = true;
            if (bound_depth == &s) bound = true;
            if (bound_as_color && !s.depth) return feedback_copy(s);
            if (!bound) {
                if (s.depth && !depth_tex && (s.rsx_fmt & 0xff) == 2 && (t.format == 0x85 || t.format == 0x9E)) return depth_as_color(s);
                if (!s.depth && s.fmt == DXGI_FORMAT_B8G8R8A8_UNORM && (t.format == 0x9F || t.format == 0x9C)) return reinterpret(s, t.format == 0x9F ? 0 : 1);
                barrier(s.res.Get(), s.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                return s.srv;
            }
        }
        uint64_t key = fnv(&t, sizeof t);
        Texture& tx = textures[key];
        uint32_t size = texture_memory_size(t);
        if (tx.res && tx.mem_size == size && texture_unchanged(tx, size)) { tx.last_use = frame_serial; return tx.srv; }
        DecodedTex dt;
        st_tex++;
        if (!decode_texture(t, dt)) return null_srv[t.cube ? 3 : t.dim == 3 ? 2 : t.dim == 1 ? 0 : 1];
        bool recreate = !tx.res;
        if (tx.res) {
            D3D12_RESOURCE_DESC od = tx.res->GetDesc();
            recreate = od.Format != dt.fmt;   // (the component mapping follows the format code, part of the key)
            // (PC, texture packs: tex_pack.h) a pack's file has its own size and mips
            const bool bc = dt.fmt >= DXGI_FORMAT_BC1_TYPELESS && (dt.fmt <= DXGI_FORMAT_BC3_UNORM_SRGB || (dt.fmt >= DXGI_FORMAT_BC7_TYPELESS && dt.fmt <= DXGI_FORMAT_BC7_UNORM_SRGB));
            if (od.Width != (bc ? (dt.w + 3) & ~3u : dt.w) || od.Height != (bc ? (dt.h + 3) & ~3u : dt.h) || od.MipLevels != dt.mips) recreate = true;
        }
        if (recreate) {
            if (tx.res) wait_gpu_lazy(tx.res);
            D3D12_RESOURCE_DESC d{};
            d.Dimension = t.dim == 3 ? D3D12_RESOURCE_DIMENSION_TEXTURE3D : t.dim == 1 ? D3D12_RESOURCE_DIMENSION_TEXTURE1D : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            d.Width = dt.w; d.Height = dt.h; d.DepthOrArraySize = UINT16(t.dim == 3 ? dt.d : dt.layers); d.MipLevels = UINT16(dt.mips);
            d.Format = dt.fmt; d.SampleDesc.Count = 1;
            if ((dt.fmt >= DXGI_FORMAT_BC1_TYPELESS && dt.fmt <= DXGI_FORMAT_BC3_UNORM_SRGB) || (dt.fmt >= DXGI_FORMAT_BC7_TYPELESS && dt.fmt <= DXGI_FORMAT_BC7_UNORM_SRGB)) { d.Width = (dt.w + 3) & ~3u; d.Height = (dt.h + 3) & ~3u; }
            D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
            HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&tx.res)));
            if (tx.srv == ~0u) tx.srv = srv_cpu.alloc();
            D3D12_SHADER_RESOURCE_VIEW_DESC sv{};
            sv.Format = dt.fmt; sv.Shader4ComponentMapping = dt.map;
            if (t.cube) { sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE; sv.TextureCube.MipLevels = dt.mips; }
            else if (t.dim == 3) { sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D; sv.Texture3D.MipLevels = dt.mips; }
            else if (t.dim == 1) { sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE1D; sv.Texture1D.MipLevels = dt.mips; }
            else { sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D; sv.Texture2D.MipLevels = dt.mips; }
            dev->CreateShaderResourceView(tx.res.Get(), &sv, srv_cpu.at(tx.srv));
            last_table_gen = ~0u;   // a view slot changed: the reusable table may hold the old one
        } else {
            D3D12_RESOURCE_BARRIER br{};
            br.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            br.Transition = {tx.res.Get(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
                             D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST};
            cl->ResourceBarrier(1, &br);
        }
        // upload all subresources
        D3D12_RESOURCE_DESC rd = tx.res->GetDesc();
        uint32_t nsub = uint32_t(dt.sub.size());
        std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fp(nsub);
        std::vector<UINT> nrows(nsub);
        std::vector<UINT64> rowsize(nsub);
        UINT64 total = 0;
        dev->GetCopyableFootprints(&rd, 0, nsub, 0, fp.data(), nrows.data(), rowsize.data(), &total);
        Alloc a = upload_alloc(total, 512);
        for (uint32_t i = 0; i < nsub; i++) {
            uint32_t depth = fp[i].Footprint.Depth;
            for (uint32_t z = 0; z < depth; z++)
                for (uint32_t r = 0; r < nrows[i] && r < dt.rows[i]; r++)
                    memcpy(a.cpu + fp[i].Offset + (size_t(z) * nrows[i] + r) * fp[i].Footprint.RowPitch,
                           dt.sub[i].data() + (size_t(z) * dt.rows[i] + r) * dt.row_pitch[i], std::min<size_t>(dt.row_pitch[i], size_t(rowsize[i])));
            D3D12_TEXTURE_COPY_LOCATION dst{tx.res.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            dst.SubresourceIndex = i;
            D3D12_TEXTURE_COPY_LOCATION src{upload.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
            src.PlacedFootprint = fp[i];
            src.PlacedFootprint.Offset += a.offset;
            cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        }
        D3D12_RESOURCE_BARRIER br{};
        br.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        br.Transition = {tx.res.Get(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, D3D12_RESOURCE_STATE_COPY_DEST,
                         D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
        cl->ResourceBarrier(1, &br);
        tx.desc = t; tx.mem_size = size; tx.last_use = frame_serial;
        tx.content = g_tex_hash ? fnv(mem(t.addr), size) : 0;
        tx.checked_frame = frame_serial; tx.checked_copy = g_copy_serial;
        return tx.srv;
    }

    D3D12_SAMPLER_DESC sampler_desc(uint32_t unit) {
        uint32_t b = M_TEXTURE + 0x20 * unit;
        uint32_t addr = reg(b + 8), c0 = reg(b + 0xC), filt = reg(b + 0x14), border = reg(b + 0x1C), fmt = reg(b + 4);
        auto wrap = [](uint32_t w) {
            switch (w) {
            case 1: return D3D12_TEXTURE_ADDRESS_MODE_WRAP; case 2: return D3D12_TEXTURE_ADDRESS_MODE_MIRROR;
            case 4: return D3D12_TEXTURE_ADDRESS_MODE_BORDER; case 6: case 7: case 8: return D3D12_TEXTURE_ADDRESS_MODE_MIRROR_ONCE;
            }
            return D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        };
        D3D12_SAMPLER_DESC s{};
        s.AddressU = wrap(addr & 0xf); s.AddressV = wrap((addr >> 8) & 0xf); s.AddressW = wrap((addr >> 16) & 0xf);
        uint32_t minf = (filt >> 16) & 7, magf = (filt >> 24) & 7;
        bool min_lin = minf == 2 || minf == 4 || minf == 6, mag_lin = magf == 2;
        bool mip = minf >= 3 && minf <= 6, mip_lin = minf == 5 || minf == 6;
        uint32_t aniso_code = (c0 >> 4) & 7;
        static const UINT aniso[8] = {1, 2, 4, 6, 8, 10, 12, 16};
        // PC setting (Options > Texture Filter): anisotropic 8x / 16x on the game's linear, mipmapped textures
        static const UINT pc_aniso[3] = {0, 8, 16};
        const UINT pc = pc_aniso[platform::settings::get(platform::settings::kTextureFilter)];
        if (pc && min_lin && mag_lin && mip && aniso[aniso_code] < pc) aniso_code = pc == 16 ? 7 : 4;
        if (aniso_code && min_lin && mag_lin) { s.Filter = D3D12_FILTER_ANISOTROPIC; s.MaxAnisotropy = aniso[aniso_code]; }
        else {
            int f = (min_lin ? 0x10 : 0) | (mag_lin ? 0x4 : 0) | (mip_lin ? 0x1 : 0);
            s.Filter = D3D12_FILTER(f);
            s.MaxAnisotropy = 1;
        }
        int32_t bias = int32_t(filt << 19) >> 19;
        s.MipLODBias = std::clamp(bias / 256.0f, -15.99f, 15.99f);
        s.MinLOD = ((c0 >> 19) & 0xfff) / 256.0f;
        s.MaxLOD = mip ? ((c0 >> 7) & 0xfff) / 256.0f : s.MinLOD;
        if (((fmt >> 16) & 0xffff) <= 1) s.MaxLOD = s.MinLOD = 0;
        s.BorderColor[0] = ((border >> 16) & 0xff) / 255.0f; s.BorderColor[1] = ((border >> 8) & 0xff) / 255.0f;
        s.BorderColor[2] = (border & 0xff) / 255.0f; s.BorderColor[3] = (border >> 24) / 255.0f;
        s.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
        return s;
    }

    D3D12_GPU_DESCRIPTOR_HANDLE sampler_table(const D3D12_SAMPLER_DESC* d, uint32_t n) {
        // most draws repeat one of the last few tables: their keys are checked before the map
        struct Recent { uint64_t key = 0; D3D12_GPU_DESCRIPTOR_HANDLE h{}; uint32_t epoch = ~0u; };
        static Recent recent[8];
        static uint32_t next_slot = 0;
        uint64_t key = fnv(d, sizeof(D3D12_SAMPLER_DESC) * n, n);
        for (auto& r : recent)
            if (r.key == key && r.epoch == smp_epoch) return r.h;
        D3D12_GPU_DESCRIPTOR_HANDLE h = sampler_table_lookup(d, n, key);
        Recent& r = recent[next_slot++ & 7];
        r.key = key; r.h = h; r.epoch = smp_epoch;
        return h;
    }
    uint32_t smp_epoch = 0;   // bumped when the sampler heap is recycled
    D3D12_GPU_DESCRIPTOR_HANDLE sampler_table_lookup(const D3D12_SAMPLER_DESC* d, uint32_t n, uint64_t key) {
        auto it = sampler_tables.find(key);
        uint32_t first;
        if (it != sampler_tables.end()) first = it->second;
        else {
            if (smp_next + n > 2048) {   // table space exhausted: start over once the GPU is idle
                flush_and_wait();
                sampler_tables.clear(); smp_next = 0; smp_epoch++;
            }
            first = smp_next; smp_next += n;
            for (uint32_t i = 0; i < n; i++)
                dev->CreateSampler(&d[i], {smp_gpu->GetCPUDescriptorHandleForHeapStart().ptr + SIZE_T(first + i) * smp_inc});
            sampler_tables[key] = first;
        }
        return {smp_gpu->GetGPUDescriptorHandleForHeapStart().ptr + UINT64(first) * smp_inc};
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

    // draw() time per step (diagnostics, in the [perf] line): phase_mark(k) closes step k-1
    uint64_t phase_t = 0; int phase_k = -1;
    void phase_mark(int k) { uint64_t t = rsx_ticks(); if (phase_k >= 0) g_rsx_times.phase[phase_k] += t - phase_t; phase_t = t; phase_k = k; }
    struct PhaseEnd { D3D12Backend* b; ~PhaseEnd() { b->phase_mark(-1); b->phase_k = -1; } };
    void draw() {
        RsxTimer timer_(g_rsx_times.draw);
        PhaseEnd phase_end_{this};
        if (ranges.empty() && inline_words.empty() && inline_indices.empty()) { if (drawlog_now()) gowc::log("[skip] %s\n", "empty"); return; }
        if (!(reg(0x1E94) & 1) && false) return;   // render enable handled by game
        if (!bind_targets()) { st_skipped++; { if (drawlog_now()) gowc::log("[skip] %s\n", "targets"); return; } }
        draw_serial++;
        st_draws++;
        phase_mark(0);
        // ---- programs
        compile_drain();
        pso_drain();
        bool waiting = false;   // (a program still compiling on the workers: the draw is skipped after both are queued)
        uint32_t start = reg(M_TRANSFORM_PROGRAM_START);
        uint64_t vph = hash_vp(vp_ucode, start);
        const ShaderBlob* vsb;
        uint64_t vs_text;
        auto vt = vp_text_hash.find(vph);
        if (vt != vp_text_hash.end() && vs_cache.count(vt->second)) { vs_text = vt->second; vsb = &vs_cache[vs_text]; }
        else if (vt != vp_text_hash.end() && cj_pending.count(vt->second)) { vs_text = vt->second; vsb = nullptr; waiting = true; }
        else {
            VpProgram vp = translate_vp(vp_ucode, start);
            if (std::getenv("GOWC_FPLOG")) {
                char name[64]; snprintf(name, sizeof name, "fpdump/vp_%016llx.txt", (unsigned long long)vph);
                std::ofstream f(name);
                for (uint32_t k = start; k < 512 && k < start + 512; k++) { char b[48]; snprintf(b, sizeof b, "%08x %08x %08x %08x\n", vp_ucode[4 * k], vp_ucode[4 * k + 1], vp_ucode[4 * k + 2], vp_ucode[4 * k + 3]); f << b; if (vp_ucode[4 * k + 3] & 1) break; }
                f << vp.hlsl;
            }
            bool pend = false;
            vsb = compile(vs_cache, vp.hlsl, "vs_5_1", vs_text, &pend);
            if (pend) waiting = true;
            else if (!vsb) { if (drawlog_now()) gowc::log("[skip] %s\n", "vs"); return; }
            vp_text_hash[vph] = vs_text;
        }
        uint32_t sp = reg(M_SHADER_PROGRAM);
        uint32_t fp_addr = offset_to_ea(sp & ~3u, (sp & 3) - 1);
        if (!fp_addr) { if (drawlog_now()) gowc::log("[skip] %s\n", "fp addr"); return; }
        FpKey key{};
        for (int i = 0; i < 16; i++) {
            uint32_t b = M_TEXTURE + 0x20 * i, f = reg(b + 4);
            if (!(reg(b + 0xC) >> 31)) continue;
            key.tex_dim[i] = uint8_t(((f >> 2) & 1) ? 4 : ((f >> 4) & 0xf));
            const uint32_t filt = reg(b + 0x14);   // (issue #75) the convolution filter: fp.cpp tex
            if (((filt >> 16) & 0xff) == 7 || ((filt >> 24) & 0xf) == 4) key.conv_mask = uint16_t(key.conv_mask | 1u << i);
        }
        key.ctrl = reg(M_SHADER_CONTROL) & 0xff4e;
        uint32_t fp_size = 0;
        std::vector<uint32_t> consts;
        uint64_t fph = hash_fp(mem(fp_addr), key, &fp_size, &consts);
        if (static const char* skip = std::getenv("GOWC_SKIP_FP"); skip) {   // debugging: drop draws using these programs
            char hx[20]; snprintf(hx, sizeof hx, "%016llx", (unsigned long long)fph);
            if (strstr(skip, hx)) return;
        }
        const ShaderBlob* psb;
        uint64_t ps_text;
        auto ft = fp_text_hash.find(fph);
        if (ft != fp_text_hash.end() && ps_cache.count(ft->second)) { ps_text = ft->second; psb = &ps_cache[ps_text]; }
        else if (ft != fp_text_hash.end() && cj_pending.count(ft->second)) { ps_text = ft->second; psb = nullptr; waiting = true; }
        else {
            if (static const char* only = std::getenv("GOWC_FP_DEBUG_ONLY"); only) {   // diagnostics: GOWC_FP_DEBUG for these programs only
                char hx[20]; snprintf(hx, sizeof hx, "%016llx", (unsigned long long)fph);
                g_fp_debug_enable = strstr(only, hx) != nullptr;
            }
            FpProgram fp = translate_fp(mem(fp_addr), key);
            if (std::getenv("GOWC_FPLOG")) {
                std::string hex;
                for (uint32_t k = 0; k < fp.size; k += 4) { char b[12]; snprintf(b, sizeof b, "%08x%s", rd32(fp_addr + k), (k & 15) == 12 ? "\n" : " "); hex += b; }
                gowc::log("[fp] %016llx at %08x size %u tex %x ctrl %x\n", (unsigned long long)fph, fp_addr, fp.size, fp.tex_used, key.ctrl);
                char name[64]; snprintf(name, sizeof name, "fpdump/fp_%016llx.txt", (unsigned long long)fph);
                std::ofstream(name) << hex << "\n" << fp.hlsl;
            }
            bool pend = false;
            psb = compile(ps_cache, fp.hlsl, "ps_5_1", ps_text, &pend);
            if (pend) waiting = true;
            else if (!psb) { if (drawlog_now()) gowc::log("[skip] %s\n", "ps"); return; }
            fp_text_hash[fph] = ps_text;
            fp_meta[fph] = fp;
        }
        if (waiting) { st_waiting++; if (drawlog_now()) gowc::log("[skip] %s\n", "compiling"); return; }
        const FpProgram& fpm = fp_meta[fph];
        // (PC, upscaling) a draw into the 3D scene's depth buffer: its programs' variants that also write
        // the motion vector (fifth target) and take the jitter
        bool mv = bound_depth && ups::mv_draw(bound_depth->addr);
        if (mv) {
            auto variant = [&](bool vertex, uint64_t prog, uint64_t& text) -> const ShaderBlob* {
                auto& map = vertex ? vp_var : fp_var;
                auto& cache = vertex ? vs_cache : ps_cache;
                auto it = map.find(prog);
                if (it != map.end()) {
                    auto c = it->second ? cache.find(it->second) : cache.end();
                    if (c != cache.end()) { text = it->second; return &c->second; }
                    if (!it->second) return nullptr;
                    if (cj_pending.count(it->second)) return nullptr;   // (still compiling: drawn without motion vectors meanwhile)
                }
                const std::string s = vertex ? ups::vs_variant(translate_vp(vp_ucode, start).hlsl) : ups::ps_variant(translate_fp(mem(fp_addr), key).hlsl);
                uint64_t h = 0;
                bool pend = false;
                const ShaderBlob* b = s.empty() ? nullptr : compile(cache, s, vertex ? "vs_5_1" : "ps_5_1", h, &pend);
                map[prog] = b || pend ? h : 0;
                if (b) text = h;
                return b;
            };
            uint64_t vt2 = 0, pt2 = 0;
            const ShaderBlob* v2 = variant(true, vph, vt2);
            const ShaderBlob* p2 = variant(false, fph, pt2);   // (both queued at once when they need compiling)
            const uint64_t h = v2 && p2 ? ups::mv_rtv(cl.Get(), bound_w, bound_h, bound_w, bound_h) : 0;
            mv = h != 0;
            if (mv) {
                vsb = v2; psb = p2; vs_text = vt2; ps_text = pt2;
                if (!mv_bound || h != mv_rtv) { mv_bound = true; mv_rtv = h; rebind_targets(); }
            }
        }
        if (!mv && mv_bound) { mv_bound = false; rebind_targets(); }

        phase_mark(1);
        // ---- topology & indices
        D3D12_PRIMITIVE_TOPOLOGY topo;
        D3D12_PRIMITIVE_TOPOLOGY_TYPE ttype;
        bool convert = false;   // generate a triangle/line list
        switch (prim) {
        case 1: topo = D3D_PRIMITIVE_TOPOLOGY_POINTLIST; ttype = D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT; break;
        case 2: topo = D3D_PRIMITIVE_TOPOLOGY_LINELIST; ttype = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE; break;
        case 3: topo = D3D_PRIMITIVE_TOPOLOGY_LINELIST; ttype = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE; convert = true; break;
        case 4: topo = D3D_PRIMITIVE_TOPOLOGY_LINESTRIP; ttype = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE; break;
        case 5: topo = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST; ttype = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; break;
        case 6: topo = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP; ttype = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; break;
        default: topo = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST; ttype = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; convert = true; break;   // fan, quads, quad strip, polygon
        }
        // gather vertex indices. The vertex fetch reads by the vertex number (SV_VertexID), and in D3D12 that leaves
        // out the draw's StartVertexLocation and BaseVertexLocation: so every draw starts at vertex 0 with no base,
        // and the base index is added to the indices here. Several DRAW_ARRAYS ranges are one vertex stream on the
        // RSX (the particle builder cuts a triangle list into 256-vertex ranges, splitting triangles), so they are
        // drawn as one index list of the vertex numbers (drawn one range at a time, each range read vertex 0 on:
        // the first range's particles were added up to ~30 times, white diamonds in the ship's spray)
        uint32_t base_idx = reg(M_VERTEX_BASE_INDEX);
        idx.clear();
        const bool arrays = !indexed && inline_indices.empty() && inline_words.empty();
        const bool arrays_idx = arrays && (ranges.size() > 1 || ranges[0].first + base_idx != 0);
        bool use_index = indexed || !inline_indices.empty() || convert || arrays_idx;
        bool restart_on = reg(M_RESTART_INDEX_ENABLE) & 1;
        uint32_t restart = reg(M_RESTART_INDEX);
        D3D12_GPU_VIRTUAL_ADDRESS idx_gpu = 0;   // set when the converted indices come from idx_cache
        uint32_t idx_count = 0;
        uint32_t vmin = ~0u, vmax = 0, vcount = 0;
        if (indexed && !convert && base_idx == 0) {
            uint32_t dma = reg(M_INDEX_DMA);
            uint32_t ia = offset_to_ea(reg(M_INDEX_ADDRESS), dma & 0xf);
            uint32_t elem = ((dma >> 4) & 0xf) == 1 ? 2 : 4;
            // keyed by content: Edge writes the same indices into a ring, at a new address every frame
            uint64_t hash = (uint64_t(elem) << 32) | (restart_on ? restart : 0xFFFFFFFFu);
            uint32_t total = 0;
            for (auto& r : ranges) {
                hash = fnv(mem(ia + elem * r.first), size_t(r.count) * elem, hash);
                total += r.count;
            }
            uint64_t key = hash ^ (uint64_t(total) * 0x9E3779B97F4A7C15ull);
            static const bool no_cache = std::getenv("GOWC_NO_IDXCACHE") != nullptr;   // diagnostics
            auto it = no_cache ? idx_cache.end() : idx_cache.find(key);
            if (it != idx_cache.end() && it->second.hash == hash && it->second.count == total) {
                idx_gpu = geo->GetGPUVirtualAddress() + it->second.off;
                g_rsx_times.idx_hit++;
                idx_count = total; vmin = it->second.vmin; vmax = it->second.vmax;
                if (vmin == ~0u) { if (drawlog_now()) gowc::log("[skip] %s\n", "idx cached all restart"); return; }
            } else {
                gather_indices(ia, elem == 2, restart_on, restart);
                g_rsx_times.idx_miss++;
                for (uint32_t v : idx) if (v != 0xFFFFFFFFu) { vmin = std::min(vmin, v); vmax = std::max(vmax, v); }
                uint64_t bytes = uint64_t(idx.size()) * 4;
                if (bytes && bytes <= (16u << 20)) {
                    if (geo_pos + bytes > GEO_SIZE) { flush_and_wait(); idx_cache.clear(); geo_pos = 0; }   // GPU idle: reuse it all
                    memcpy(geo_ptr + geo_pos, idx.data(), size_t(bytes));
                    idx_cache[key] = IdxEntry{hash, geo_pos, total, vmin, vmax};
                    idx_gpu = geo->GetGPUVirtualAddress() + geo_pos;
                    idx_count = total;
                    geo_pos = (geo_pos + bytes + 15) & ~15ull;
                }
                if (vmin == ~0u) { if (drawlog_now()) gowc::log("[skip] %s\n", "idx all restart"); return; }
            }
        } else if (indexed) {
            uint32_t dma = reg(M_INDEX_DMA);
            gather_indices(offset_to_ea(reg(M_INDEX_ADDRESS), dma & 0xf), ((dma >> 4) & 0xf) == 1, restart_on, restart);
        } else if (!inline_indices.empty()) idx = inline_indices;
        else if (convert || arrays_idx) for (auto& r : ranges) for (uint32_t k = 0; k < r.count; k++) idx.push_back(r.first + k);
        if (convert) idx = to_list(idx, prim);
        if (use_index && base_idx) for (uint32_t& v : idx) if (v != 0xFFFFFFFFu) v += base_idx;
        if (use_index) base_idx = 0;   // (in the indices now)
        if (use_index && !idx_gpu) {
            for (uint32_t v : idx) if (v != 0xFFFFFFFFu) { vmin = std::min(vmin, v); vmax = std::max(vmax, v); }
            if (vmin == ~0u) { if (drawlog_now()) gowc::log("[skip] %s\n", "idx2 all restart"); return; }
        } else if (!use_index && inline_words.empty()) {
            for (auto& r : ranges) { vmin = std::min(vmin, r.first); vmax = std::max(vmax, r.first + r.count - 1); vcount += r.count; }
        }

        phase_mark(2);
        // ---- vertex data (raw guest bytes)
        DrawCB cb{};
        uint32_t base_off = reg(M_VERTEX_BASE_OFFSET);
        uint32_t freq_ops = reg(M_FREQUENCY_DIVIDER);
        // vertex data: inline arrays are converted into inline_vbytes; arrays in memory are copied straight from
        // guest memory into the upload heap when the draw is recorded (vcopies: one per attribute)
        static std::vector<uint8_t> inline_vbytes;
        struct VCopy { uint32_t src; uint32_t at; uint32_t bytes; };
        static std::vector<VCopy> vcopies;
        struct AttrSrc { uint32_t attr, src, bytes, lo, stride; };
        static std::vector<AttrSrc> asrc;
        inline_vbytes.clear(); vcopies.clear(); asrc.clear();
        size_t vsize = 0;
        if (!inline_words.empty()) {
            // inline array: attributes interleaved in the FIFO in attribute order
            uint32_t stride = 0, offs[16]{};
            for (int i = 0; i < 16; i++) {
                uint32_t f = reg(M_VERTEX_ARRAY_FORMAT + 4 * i), size = (f >> 4) & 0xf, type = f & 0xf;
                if (!size) continue;
                static const uint32_t tb[8] = {0, 2, 4, 2, 1, 2, 4, 1};
                offs[i] = stride;
                stride += type == 6 ? 4 : tb[type & 7] * size;
                stride = (stride + 3) & ~3u;
            }
            if (!stride) { if (drawlog_now()) gowc::log("[skip] %s\n", "no stride"); return; }
            vcount = uint32_t(inline_words.size() * 4 / stride);
            inline_vbytes.resize(inline_words.size() * 4);
            for (size_t k = 0; k < inline_words.size(); k++) { uint32_t w = __builtin_bswap32(inline_words[k]); memcpy(&inline_vbytes[4 * k], &w, 4); }
            vsize = inline_vbytes.size();
            for (int i = 0; i < 16; i++) {
                uint32_t f = reg(M_VERTEX_ARRAY_FORMAT + 4 * i), size = (f >> 4) & 0xf;
                cb.attr[i][0] = offs[i]; cb.attr[i][1] = stride; cb.attr[i][2] = (f & 0xf) | (size << 4) | ((size ? 1u : 0u) << 8); cb.attr[i][3] = 0;
            }
            vmin = 0; vmax = vcount - 1;
            base_idx = 0;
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
                if (bytes > (64u << 20)) { gowc::log("[d3d12] vertex range too large (%llu)\n", (unsigned long long)bytes); return; }
                asrc.push_back({uint32_t(i), uint32_t(first_byte), uint32_t(bytes), lo, stride});
                cb.attr[i][1] = stride;
                cb.attr[i][2] = type | (size << 4) | (1u << 8);
                cb.attr[i][3] = (freq & 0xffff) | ((modulo ? 1u : 0u) << 16);
            }
            // interleaved attributes read one buffer: each overlapping source range is copied once
            std::sort(asrc.begin(), asrc.end(), [](const AttrSrc& x, const AttrSrc& y) { return x.src < y.src; });
            for (size_t k = 0; k < asrc.size();) {
                uint64_t start = asrc[k].src, end = uint64_t(asrc[k].src) + asrc[k].bytes;
                size_t e = k + 1;
                while (e < asrc.size() && asrc[e].src <= end) { end = std::max(end, uint64_t(asrc[e].src) + asrc[e].bytes); e++; }
                size_t at = (vsize + 3) & ~size_t(3);
                size_t dest = at + (start & 3);   // same alignment as in guest memory
                vsize = dest + size_t(end - start) + 4;
                vcopies.push_back({uint32_t(start), uint32_t(dest), uint32_t(end - start)});
                for (; k < e; k++)   // shader address = attr.x + index * stride, where index includes the base index
                    cb.attr[asrc[k].attr][0] = uint32_t(int64_t(dest + (asrc[k].src - start)) - int64_t(asrc[k].lo) * asrc[k].stride);
            }
            if (!vsize) vsize = 16;
        }
        memcpy(cb.attr_default, attr_default, sizeof attr_default);
        for (int k = 0; k < 4; k++) { cb.vp_scale[k] = regf(M_VIEWPORT_SCALE + 4 * k); cb.vp_offset[k] = regf(M_VIEWPORT_OFFSET + 4 * k); }
        // (the vertex program's window position is in pixels: 1 / the clip size; the fragment position is the
        // sample's: the targets' height for the origin flip)
        cb.surf[0] = float(bound_w); cb.surf[1] = float(bound_h); cb.surf[2] = 1.0f / bound_lw; cb.surf[3] = 1.0f / bound_lh;
        cb.pc_scale[0] = 1.0f / bound_rs; cb.pc_scale[1] = cb.pc_scale[2] = cb.pc_scale[3] = 0;
        if (mv) ups::draw_constants(cb.pc_scale, (reg(M_DEPTH_TEST) & 1) != 0, (reg(M_BLEND_ENABLE) & 1) && (reg(M_BLEND_SF) & 0xffff) == 0x302);
        uint32_t win = reg(M_SHADER_WINDOW);
        // SHADER_WINDOW bit 16 is the pixel center: 0 = CELL_GCM_WINDOW_PIXEL_CENTER_HALF (the default: the fragment
        // position register holds x + 0.5, as SV_Position does), 1 = INTEGER. Read the other way round, every pass
        // that addresses its sources by the fragment position samples half a texel off (post chains drift by a
        // pixel per pass; the same bug in the GoW Ascension port put the half-res motion blur 2 pixels off)
        // the origin bit of SHADER_WINDOW sets which way the fragment position register counts (set: up from the
        // bottom, as the 2D passes expect); rasterization into the surface is top-down either way
        cb.misc[0] = (origin_bottom() ? 1u : 0u) | ((reg(M_TWO_SIDE_LIGHT) & 1) << 1) | (((win >> 16) & 1) ? 0 : 4) | (((win >> 12) & 1) ? 8 : 0) |
                     ((reg(M_SHADER_PACKER) & 1) && bound_color[0] &&
                      (bound_color[0]->fmt == DXGI_FORMAT_B8G8R8A8_UNORM || bound_color[0]->fmt == DXGI_FORMAT_R8G8B8A8_UNORM) ? 16 : 0);
        // PC (issue #41): an adding blend that keeps part of an 8-bit target (source factor ONE or SRC_ALPHA, destination
        // factor not ZERO) gets half a level of noise on its colour (bit 32; bit 64: the source factor is SRC_ALPHA; bits
        // 8..31 a seed per draw). Each blend result is rounded to the nearest level, so many stacked faint layers (the haze
        // at Pandora's Temple: over 200 octagons a draw at alpha 0.01..0.2) leave a channel stuck wherever one layer moves
        // it by less than half a level: rainbow contour rings that crawl as the sprites move. With the noise the rounding
        // comes out even on average and the haze is smooth. GOWC_BLEND_DITHER=0: off.
        static const bool blend_dither = [] { const char* e = std::getenv("GOWC_BLEND_DITHER"); return !e || *e != '0'; }();
        if (blend_dither && (reg(M_BLEND_ENABLE) & 1) && !(cb.misc[0] & 16) && bound_color[0] &&
            (bound_color[0]->fmt == DXGI_FORMAT_B8G8R8A8_UNORM || bound_color[0]->fmt == DXGI_FORMAT_R8G8B8A8_UNORM)) {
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

        phase_mark(3);
        // ---- textures (may upload and even flush: done before this draw allocates anything)
        uint32_t srcs[NTEX];
        D3D12_SAMPLER_DESC smp[16], smp_cmp[16], smp_v[4];
        // (PC, upscaling) the jittered scene draws sample mipmapped textures with the upscaler's mip bias
        const float mip_bias = mv && (reg(M_DEPTH_TEST) & 1) ? ups::mip_bias() : 0.0f;
        for (uint32_t i = 0; i < 16; i++) {
            uint32_t b = M_TEXTURE + 0x20 * i;
            uint32_t src = null_srv[1];
            uint32_t dim = 2;
            smp[i] = D3D12_SAMPLER_DESC{D3D12_FILTER_MIN_MAG_MIP_POINT, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
                                        D3D12_TEXTURE_ADDRESS_MODE_CLAMP, 0, 1, D3D12_COMPARISON_FUNC_NEVER, {0, 0, 0, 0}, 0, 0};
            smp_cmp[i] = smp[i];
            smp_cmp[i].Filter = D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
            smp_cmp[i].ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
            cb.tex_scale[i][0] = cb.tex_scale[i][1] = cb.tex_scale[i][2] = cb.tex_scale[i][3] = 1;
            cb.tex_info[i][0] = 0xAAE4;
            tex_surf[i] = nullptr; tex_fx[i] = tex_fy[i] = 1;
            if ((fpm.tex_used >> i) & 1 && (reg(b + 0xC) >> 31)) {
                src = texture_srv(i, dim);
                smp[i] = sampler_desc(i);
                if (mip_bias != 0.0f && !tex_surf[i]) {   // (PC: game textures with mipmaps)
                    const bool mips = smp[i].MaxLOD > smp[i].MinLOD;
                    if (mips) smp[i].MipLODBias = std::clamp(smp[i].MipLODBias + mip_bias, -15.99f, 15.99f);
                    ups::count_mip(mips);
                }
                uint32_t f = reg(b + 4), rect = reg(b + 0x18), addr = reg(b + 8);
                if ((f >> 8) & 0x40) { cb.tex_scale[i][0] = 1.0f / std::max(1u, rect >> 16); cb.tex_scale[i][1] = 1.0f / std::max(1u, rect & 0xffff); }
                cb.tex_scale[i][0] *= tex_fx[i]; cb.tex_scale[i][1] *= tex_fy[i];   // (PC upscaling; 1 otherwise)
                cb.tex_info[i][0] = reg(b + 0x10) & 0xffff;
                cb.tex_info[i][1] = (addr >> 20) & 0xf;
                cb.tex_info[i][2] = addr >> 28;
            } else if ((fpm.tex_used >> i) & 1) {
                uint32_t d = key.tex_dim[i] ? key.tex_dim[i] : 2;
                src = null_srv[d == 1 ? 0 : d == 3 ? 2 : d == 4 ? 3 : 1];
            }
            srcs[i] = src;
        }
        for (uint32_t i = 0; i < 4; i++) { srcs[16 + i] = null_srv[1]; smp_v[i] = smp[0]; }
        D3D12_GPU_DESCRIPTOR_HANDLE st_frag = sampler_table(smp, 16), st_vtx = sampler_table(smp_v, 4), st_cmp = sampler_table(smp_cmp, 16);

        phase_mark(4);
        // ---- PSO
        D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
        pd.pRootSignature = root.Get();
        pd.VS = {vsb->code.data(), vsb->code.size()};
        pd.PS = {psb->code.data(), psb->code.size()};
        uint32_t cmask = reg(M_COLOR_MASK), mrt_mask = reg(M_COLOR_MASK_MRT);
        uint32_t benable = reg(M_BLEND_ENABLE) & 1, benable_mrt = reg(M_BLEND_ENABLE_MRT);
        uint32_t sf = reg(M_BLEND_SF), df = reg(M_BLEND_DF), eq = reg(M_BLEND_EQ);
        pd.BlendState.IndependentBlendEnable = TRUE;
        uint32_t nrt = bound_count;
        for (uint32_t i = 0; i < nrt; i++) {
            auto& b = pd.BlendState.RenderTarget[i];
            if (!bound_color[i]) { pd.RTVFormats[i] = DXGI_FORMAT_R8G8B8A8_UNORM; b.RenderTargetWriteMask = 0; continue; }
            b.BlendEnable = i == 0 ? benable : (benable_mrt >> i) & 1;
            b.SrcBlend = blend_factor(sf & 0xffff, false); b.DestBlend = blend_factor(df & 0xffff, false);
            b.SrcBlendAlpha = blend_factor(sf >> 16, true); b.DestBlendAlpha = blend_factor(df >> 16, true);
            b.BlendOp = blend_op(eq & 0xffff); b.BlendOpAlpha = blend_op(eq >> 16);
            b.LogicOp = D3D12_LOGIC_OP_NOOP;
            uint32_t m = i == 0 ? cmask : ((mrt_mask >> (4 * i)) & 0xf);
            if (i == 0) b.RenderTargetWriteMask = UINT8(((m >> 16) & 1 ? 1 : 0) | ((m >> 8) & 1 ? 2 : 0) | (m & 1 ? 4 : 0) | ((m >> 24) & 1 ? 8 : 0));
            else b.RenderTargetWriteMask = UINT8(((m >> 1) & 1 ? 1 : 0) | ((m >> 2) & 1 ? 2 : 0) | ((m >> 3) & 1 ? 4 : 0) | (m & 1 ? 8 : 0));
            pd.RTVFormats[i] = bound_color[i]->fmt;
            if (pd.RTVFormats[i] == DXGI_FORMAT_B5G5R5A1_UNORM || pd.RTVFormats[i] == DXGI_FORMAT_B5G6R5_UNORM ||
                pd.RTVFormats[i] == DXGI_FORMAT_R32G32B32A32_FLOAT || pd.RTVFormats[i] == DXGI_FORMAT_R32_FLOAT)
                b.BlendEnable = FALSE;   // not blendable on every GPU / not on the RSX either for fp32
        }
        if (mv) {   // (PC upscaling) the motion-vector target: written by depth-writing draws, reactive (blue) by blended ones
            for (uint32_t i = nrt; i < 4; i++) { pd.RTVFormats[i] = DXGI_FORMAT_R8G8B8A8_UNORM; pd.BlendState.RenderTarget[i].RenderTargetWriteMask = 0; }
            auto& b = pd.BlendState.RenderTarget[4];
            pd.RTVFormats[4] = DXGI_FORMAT_R16G16B16A16_FLOAT;
            const bool zwrite = bound_depth && (reg(M_DEPTH_TEST) & 1) && (reg(M_DEPTH_MASK) & 1);
            if (zwrite) b.RenderTargetWriteMask = 0xB;
            else if (benable) {
                b.BlendEnable = TRUE; b.SrcBlend = b.DestBlend = b.SrcBlendAlpha = b.DestBlendAlpha = D3D12_BLEND_ONE;
                b.BlendOp = b.BlendOpAlpha = D3D12_BLEND_OP_MAX; b.LogicOp = D3D12_LOGIC_OP_NOOP;
                b.RenderTargetWriteMask = 0x4;
            } else b.RenderTargetWriteMask = 0;
        }
        pd.NumRenderTargets = mv ? 5 : nrt;
        pd.SampleMask = ~0u;
        auto& rs = pd.RasterizerState;
        rs.FillMode = D3D12_FILL_MODE_SOLID;
        uint32_t cull = reg(M_CULL_FACE);
        static const bool no_cull = std::getenv("GOWC_NO_CULL") != nullptr;   // diagnostics: face culling off
        rs.CullMode = no_cull || !(reg(M_CULL_ENABLE) & 1) ? D3D12_CULL_MODE_NONE : cull == 0x404 ? D3D12_CULL_MODE_FRONT : cull == 0x405 ? D3D12_CULL_MODE_BACK : D3D12_CULL_MODE_NONE;
        bool origin_bottom = this->origin_bottom();
        rs.FrontCounterClockwise = ((reg(M_FRONT_FACE) == 0x901) != origin_bottom) ? TRUE : FALSE;
        if (reg(M_POLY_OFFSET_FILL) & 1) { rs.DepthBias = INT(regf(M_POLY_OFFSET_BIAS)); rs.SlopeScaledDepthBias = regf(M_POLY_OFFSET_SCALE); }
        rs.DepthClipEnable = TRUE;
        auto& ds = pd.DepthStencilState;
        if (bound_depth) {
            pd.DSVFormat = bound_depth->fmt;
            static const bool no_depth = std::getenv("GOWC_NO_DEPTH") != nullptr;   // diagnostics
            ds.DepthEnable = (reg(M_DEPTH_TEST) & 1) && !no_depth;
            ds.DepthWriteMask = (reg(M_DEPTH_MASK) & 1) ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
            ds.DepthFunc = cmp(reg(M_DEPTH_FUNC));
            if (!ds.DepthEnable && ds.DepthWriteMask) { ds.DepthEnable = FALSE; }
            bool z16 = (bound_depth->rsx_fmt & 0xff) == 1;
            ds.StencilEnable = !z16 && (reg(M_STENCIL_ENABLE) & 1);
            ds.StencilReadMask = UINT8(reg(M_STENCIL_FMASK)); ds.StencilWriteMask = UINT8(reg(M_STENCIL_MASK));
            ds.FrontFace = {sop(reg(M_STENCIL_FAIL)), sop(reg(M_STENCIL_ZFAIL)), sop(reg(M_STENCIL_ZPASS)), cmp(reg(M_STENCIL_FUNC))};
            if (reg(M_TWO_SIDED_STENCIL) & 1) ds.BackFace = {sop(reg(M_BSTENCIL_FAIL)), sop(reg(M_BSTENCIL_ZFAIL)), sop(reg(M_BSTENCIL_ZPASS)), cmp(reg(M_BSTENCIL_FUNC))};
            else ds.BackFace = ds.FrontFace;
        }
        pd.PrimitiveTopologyType = ttype;
        pd.SampleDesc.Count = 1;
        bool strip = topo == D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP || topo == D3D_PRIMITIVE_TOPOLOGY_LINESTRIP;
        pd.IBStripCutValue = strip && use_index ? D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_0xFFFFFFFF : D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_DISABLED;
        uint64_t pkey = fnv(&pd.BlendState, sizeof pd.BlendState, vs_text ^ (ps_text * 31));
        pkey = fnv(&pd.RasterizerState, sizeof pd.RasterizerState, pkey);
        pkey = fnv(&pd.DepthStencilState, sizeof pd.DepthStencilState, pkey);
        pkey = fnv(pd.RTVFormats, sizeof pd.RTVFormats, pkey);
        pkey = fnv(&pd.DSVFormat, sizeof pd.DSVFormat, pkey);
        pkey = fnv(&pd.PrimitiveTopologyType, sizeof pd.PrimitiveTopologyType, pkey);
        pkey = fnv(&pd.IBStripCutValue, sizeof pd.IBStripCutValue, pkey);
        pkey ^= pd.NumRenderTargets;
        auto pit = psos.find(pkey);
        ID3D12PipelineState* pso;
        if (pit != psos.end()) pso = pit->second.Get();
        else if (cj_async) {
            if (pso_failed.count(pkey)) return;
            if (!pso_pending.count(pkey)) {
                pso_pending.insert(pkey);
                {
                    std::lock_guard lk(pso_mx);
                    pso_queue.push_back({pkey, pd});
                }
                pso_cv.notify_one();
            }
            // a short wait within the frame's budget (2 ms per PSO, 6 ms per frame)
            if (pso_wait_ms < 6.0) {
                const auto t0 = std::chrono::steady_clock::now();
                std::unique_lock lk(pso_mx);
                pso_done_cv.wait_for(lk, std::chrono::milliseconds(2), [&] {
                    for (auto& d : pso_done) if (d.key == pkey) return true;
                    return false;
                });
                lk.unlock();
                pso_wait_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            }
            pso_drain();
            pit = psos.find(pkey);
            if (pit == psos.end()) { st_waiting++; if (drawlog_now()) gowc::log("[skip] %s\n", "pso"); return; }
            pso = pit->second.Get();
        } else {
            ComPtr<ID3D12PipelineState> p;
            static const bool pso_log = std::getenv("GOWC_FXCLOG") != nullptr;   // (test aid: slow PSO creations too)
            const auto t0 = std::chrono::steady_clock::now();
            HRESULT hr = dev->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&p));
            if (pso_log) {
                const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
                if (ms > 5) gowc::log("[pso] created in %.1f ms (%zu PSOs)\n", ms, psos.size() + 1);
            }
            if (FAILED(hr)) { gowc::log("[d3d12] PSO creation failed %08lx\n", (unsigned long)hr); return; }
            pso = p.Get();
            psos[pkey] = p;
        }

        phase_mark(5);
        // ---- upload constants & data (reserve everything first so no flush happens in between)
        uint64_t need = sizeof vconst + sizeof cb + 4096 + fpm.const_offsets.size() * 16 + vsize + idx.size() * 4 + 8 * 512;
        if (upload_pos + need > ARENA || srv_pos + NTEX > SRV_PER_FRAME) {
            flush_and_wait();
            st_frag = sampler_table(smp, 16); st_vtx = sampler_table(smp_v, 4); st_cmp = sampler_table(smp_cmp, 16);
        }
        // texture table: the previous draw's when it holds the same views, else all slots in one copy call
        uint32_t table;
        if (last_table_gen == srv_gen && !memcmp(last_srcs, srcs, sizeof srcs)) table = last_table;
        else {
            table = srv_table_alloc(NTEX);
            D3D12_CPU_DESCRIPTOR_HANDLE src_h[NTEX];
            UINT ones[NTEX];
            for (uint32_t i = 0; i < NTEX; i++) { src_h[i] = srv_cpu.at(srcs[i]); ones[i] = 1; }
            D3D12_CPU_DESCRIPTOR_HANDLE dst_h = srv_gpu_cpu(table);
            UINT n = NTEX;
            dev->CopyDescriptors(1, &dst_h, &n, NTEX, src_h, ones, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            memcpy(last_srcs, srcs, sizeof srcs); last_table = table; last_table_gen = srv_gen;
        }
        phase_mark(7);
        if (vconst_dirty || (mv && !vconst_kept)) {
            uint64_t kept = 0;
            if (mv && ups::snapshot(vconst, sizeof vconst, &kept)) { vconst_gpu = kept; vconst_kept = true; }   // (PC upscaling: kept a frame)
            else {
                Alloc a = upload_alloc(sizeof vconst);
                memcpy(a.cpu, vconst, sizeof vconst);
                vconst_gpu = a.gpu;
                vconst_kept = false;
            }
            vconst_dirty = false;
        }
        Alloc cba = upload_alloc(sizeof cb);
        memcpy(cba.cpu, &cb, sizeof cb);
        Alloc fca = upload_alloc(std::max<size_t>(16, fpm.const_offsets.size() * 16) + 4096);
        float* fc = reinterpret_cast<float*>(fca.cpu);
        memset(fc, 0, 4096);
        for (size_t k = 0; k < fpm.const_offsets.size() && k < 256; k++)
            for (int c = 0; c < 4; c++) {
                const uint8_t* p = mem(fp_addr + fpm.const_offsets[k] + 4 * c);
                uint32_t v = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
                v = (v << 16) | (v >> 16);
                memcpy(&fc[4 * k + c], &v, 4);
            }
        phase_mark(8);
        Alloc vba = upload_alloc(vsize, 16);
        if (!inline_vbytes.empty()) memcpy(vba.cpu, inline_vbytes.data(), inline_vbytes.size());
        for (auto& c : vcopies) memcpy(vba.cpu + c.at, mem(c.src), c.bytes);
        static std::vector<uint64_t> dq_copy_h;   // (PC test aid GOWC_DRAWQ) the guest bytes' hash right after the copy
        dq_copy_h.clear();
        if (dq_on) for (auto& c : vcopies) dq_copy_h.push_back(fnv(mem(c.src), c.bytes));

        phase_mark(6);
        // ---- record
        // state the previous draw already set is not set again (rec_valid: nothing else touched the list since)
        if (!rec_valid) { cl->SetGraphicsRootSignature(root.Get()); rec = RecState{}; rec_valid = true; }
        if (rec.pso != pso) { cl->SetPipelineState(pso); rec.pso = pso; }
        if (rec.vconst != vconst_gpu) { cl->SetGraphicsRootConstantBufferView(0, vconst_gpu); rec.vconst = vconst_gpu; }
        cl->SetGraphicsRootConstantBufferView(1, cba.gpu);
        cl->SetGraphicsRootConstantBufferView(2, fca.gpu);
        cl->SetGraphicsRootShaderResourceView(3, vba.gpu);
        if (mv) {   // (PC upscaling) the same draw's vertex constants last frame (by programs, geometry and order)
            uint64_t dk[5] = {vph, fph, idx_gpu ? uint64_t(idx_gpu) : fnv(ranges.data(), ranges.size() * sizeof(DrawRange)), (uint64_t(vmin) << 32) | vmax,
                              uint64_t(use_index ? (idx_gpu ? idx_count : uint32_t(idx.size())) : vcount)};
            const bool zwrite = (reg(M_DEPTH_TEST) & 1) && (reg(M_DEPTH_MASK) & 1);
            cl->SetGraphicsRootConstantBufferView(8, ups::prev_constants(fnv(dk, sizeof dk), vconst_gpu, vconst_kept, zwrite));
        }
        D3D12_GPU_DESCRIPTOR_HANDLE tabs[4] = {srv_gpu_gpu(table), st_frag, st_vtx, st_cmp};
        for (int k = 0; k < 4; k++)
            if (rec.tab[k] != tabs[k].ptr) { cl->SetGraphicsRootDescriptorTable(4 + k, tabs[k]); rec.tab[k] = tabs[k].ptr; }
        D3D12_VIEWPORT vp{0, 0, float(bound_w), float(bound_h), 0, 1};
        if (memcmp(&rec.vp, &vp, sizeof vp)) { cl->RSSetViewports(1, &vp); rec.vp = vp; }
        D3D12_RECT sc = scissor_rect();
        if (memcmp(&rec.sc, &sc, sizeof sc)) { cl->RSSetScissorRects(1, &sc); rec.sc = sc; }
        uint32_t bc = reg(M_BLEND_COLOR);
        if (rec.blend_color != bc) {
            float bf[4];
            bf[0] = ((bc >> 16) & 0xff) / 255.0f; bf[1] = ((bc >> 8) & 0xff) / 255.0f; bf[2] = (bc & 0xff) / 255.0f; bf[3] = (bc >> 24) / 255.0f;
            cl->OMSetBlendFactor(bf); rec.blend_color = bc;
        }
        uint32_t sref = reg(M_STENCIL_REF) & 0xff;
        if (rec.stencil_ref != sref) { cl->OMSetStencilRef(sref); rec.stencil_ref = sref; }
        if (rec.topo != topo) { cl->IASetPrimitiveTopology(topo); rec.topo = topo; }
        static const char* capture_clear = std::getenv("GOWC_CAPTURE_CLEAR");   // diagnostics: clear the targets before draw N of the capture frame
        if (capture_clear) {
            static uint32_t cf = 0, cd = 0;
            if (!cf) sscanf(capture_clear, "%u:%u", &cf, &cd);
            if (g.flip_count.load() + 1 == cf && st_draws == cd) {
                const float zero[4] = {0, 0, 0, 0};
                for (uint32_t i = 0; i < nrt; i++) if (bound_color[i]) cl->ClearRenderTargetView(rtv_heap.at(bound_color[i]->view), zero, 0, nullptr);
            }
        }
        const bool dq = dq_begin();   // (PC test aid GOWC_DRAWQ)
        if (use_index && idx_gpu) {
            D3D12_INDEX_BUFFER_VIEW ib{idx_gpu, UINT(idx_count * 4), DXGI_FORMAT_R32_UINT};
            cl->IASetIndexBuffer(&ib);
            cl->DrawIndexedInstanced(idx_count, 1, 0, 0, 0);
        } else if (use_index) {
            Alloc ia = upload_alloc(idx.size() * 4, 16);
            memcpy(ia.cpu, idx.data(), idx.size() * 4);
            D3D12_INDEX_BUFFER_VIEW ib{ia.gpu, UINT(idx.size() * 4), DXGI_FORMAT_R32_UINT};
            cl->IASetIndexBuffer(&ib);
            cl->DrawIndexedInstanced(UINT(idx.size()), 1, 0, 0, 0);
        } else if (!inline_words.empty()) {
            cl->DrawInstanced(vcount, 1, 0, 0);
        } else {
            cl->DrawInstanced(vcount, 1, 0, 0);   // one range from vertex 0, no base index (else drawn indexed)
        }
        if (dq) {
            uint32_t vcnt = use_index ? (idx_gpu ? idx_count : uint32_t(idx.size())) : inline_words.empty() ? 0 : vcount;
            if (!use_index && inline_words.empty()) for (auto& r : ranges) vcnt += r.count;
            // the bytes the GPU reads (copied when recorded) and whether guest memory changed since that copy
            uint64_t vh = fnv(inline_vbytes.data(), inline_vbytes.size());
            uint32_t raced = 0;
            for (size_t k = 0; k < vcopies.size() && k < dq_copy_h.size(); k++) {   // (the upload heap is slow to read)
                const uint64_t h1 = dq_copy_h[k];
                if (fnv(mem(vcopies[k].src), vcopies[k].bytes) != h1) raced++;
                vh = fnv(&h1, 8, vh);
            }
            uint64_t ih = 0;
            if (!idx.empty()) ih = fnv(idx.data(), idx.size() * 4);
            else if (indexed) {
                const uint32_t dma = reg(M_INDEX_DMA), ia = offset_to_ea(reg(M_INDEX_ADDRESS), dma & 0xf), elem = ((dma >> 4) & 0xf) == 1 ? 2 : 4;
                ih = elem;
                for (auto& r : ranges) ih = fnv(mem(ia + elem * r.first), size_t(r.count) * elem, ih);
            }
            if (raced) dq_raced++;
            dq_end(vph, fph, vcnt, vmin, vmax, vh, ih, raced);
            DqInfo& dl = dq_slot[frame].d.back();
            for (int i = 0; i < 16; i++) {
                const uint32_t o = reg(M_VERTEX_ARRAY_OFFSET + 4 * i);
                dl.afmt[i] = reg(M_VERTEX_ARRAY_FORMAT + 4 * i);
                dl.aea[i] = offset_to_ea((o & 0x7fffffff) + reg(M_VERTEX_BASE_OFFSET), o >> 31);
            }
            dl.nranges = uint32_t(ranges.size());
            dl.ibase = reg(M_VERTEX_BASE_INDEX); dl.ind = indexed ? 1 : 0;
            if (indexed && !ranges.empty()) {
                const uint32_t dma = reg(M_INDEX_DMA);
                dl.iea = offset_to_ea(reg(M_INDEX_ADDRESS), dma & 0xf); dl.ielem = ((dma >> 4) & 0xf) == 1 ? 2 : 4;
                dl.ifirst = ranges[0].first; dl.icount = ranges[0].count;
                for (auto& r : ranges) dl.rg.emplace_back(r.first, r.count);
            }
        }
        for (uint32_t i = 0; i < nrt; i++) if (bound_color[i]) { bound_color[i]->last_write = draw_serial; bound_color[i]->last_fp = fph; }
        if (bound_depth) bound_depth->last_write = draw_serial;
        const uint32_t* cap = g_cap;
        const uint64_t cap_frame = cap[0] ? uint64_t(cap[0]) : (g_cap_on ? g_drawlog_frame : 0ull);
        if (cap_frame && g.flip_count.load() + 1 == cap_frame && st_draws >= cap[1] && st_draws <= cap[2] && (st_draws - cap[1]) % cap[3] == 0) {
            for (uint32_t i = 0; i < nrt; i++) {
                Surface* s = bound_color[i];
                if (!s || (s->fmt != DXGI_FORMAT_B8G8R8A8_UNORM && s->fmt != DXGI_FORMAT_R8G8B8A8_UNORM)) continue;
                barrier(s->res.Get(), s->state, D3D12_RESOURCE_STATE_COPY_SOURCE);
                char tag[48]; snprintf(tag, sizeof tag, "cap_d%03u_rt%u_%08x", st_draws, i, s->addr);
                save_shot(s->res.Get(), tag);
            }
            bound_count = 0;   // force a full rebind on the next draw
        }
        if (drawlog_now()) {
            uint32_t vcnt = use_index ? (idx_gpu ? idx_count : uint32_t(idx.size())) : inline_words.empty() ? 0 : vcount;
            if (!use_index && inline_words.empty()) for (auto& r : ranges) vcnt += r.count;
            gowc::log("[draw] tgt %x cmask %08x blend %x sf %x df %x shctl %x prim %u n %u v %u-%u rt0 %08x(%ux%u B %08x) z %08x vp %llx fp %llx tex %x vpscale %g,%g off %g,%g\n",
                reg(M_COLOR_TARGET), reg(M_COLOR_MASK), reg(M_BLEND_ENABLE), reg(M_BLEND_SF), reg(M_BLEND_DF), reg(M_SHADER_WINDOW), prim, vcnt, vmin, vmax,
                bound_color[0] ? bound_color[0]->addr : 0, bound_w, bound_h, nrt > 1 && bound_color[1] ? bound_color[1]->addr : 0, bound_depth ? bound_depth->addr : 0,
                (unsigned long long)vph, (unsigned long long)fph, fpm.tex_used, cb.vp_scale[0], cb.vp_scale[1], cb.vp_offset[0], cb.vp_offset[1]);
            uint32_t v0 = (use_index ? vmin : inline_words.empty() ? vmin : 0) + base_idx;
            for (int i = 0; i < 16; i++) {
                if (!(cb.attr[i][2] >> 8)) continue;
                int64_t at = int64_t(int32_t(cb.attr[i][0])) + int64_t(v0) * cb.attr[i][1];
                char hex[200] = "";
                for (int k = 0; k < 96 && at >= 0 && size_t(at + k) < vsize; k++) snprintf(hex + 2 * k, 3, "%02x", vba.cpu[size_t(at + k)]);
                gowc::log("[attr] %2d type %u size %u stride %u freq %x v%u: %s\n", i, cb.attr[i][2] & 0xf, (cb.attr[i][2] >> 4) & 0xf, cb.attr[i][1], cb.attr[i][3], v0, hex);
                if ((cb.attr[i][2] & 0xf) == 3 && cb.attr[i][1]) {   // half floats (big-endian): each component's range over the draw's vertices
                    auto h2f = [](uint16_t h) { uint32_t s = (h >> 15) & 1, e = (h >> 10) & 31, m = h & 1023; float f = e == 0 ? std::ldexp(float(m), -24) : e == 31 ? 65504.0f : std::ldexp(float(m | 1024), int(e) - 25); return s ? -f : f; };
                    const uint32_t n = (cb.attr[i][2] >> 4) & 0xf;
                    float lo[4] = {1e30f, 1e30f, 1e30f, 1e30f}, hi[4] = {-1e30f, -1e30f, -1e30f, -1e30f};
                    for (uint32_t v = vmin; v <= vmax; v++) {
                        int64_t a = int64_t(int32_t(cb.attr[i][0])) + int64_t(v + base_idx) * cb.attr[i][1];
                        if (a < 0 || size_t(a + 2 * n) > vsize) break;
                        for (uint32_t c = 0; c < n && c < 4; c++) { float f = h2f(uint16_t(vba.cpu[size_t(a + 2 * c)] << 8 | vba.cpu[size_t(a + 2 * c + 1)])); lo[c] = std::min(lo[c], f); hi[c] = std::max(hi[c], f); }
                    }
                    gowc::log("[attrrange] %2d: %g..%g %g..%g %g..%g %g..%g\n", i, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], lo[3], hi[3]);
                }
                if ((cb.attr[i][2] & 0xf) == 2 && cb.attr[i][1] && i != 0) {   // floats (big-endian): each component's range over the draw's vertices
                    const uint32_t n = (cb.attr[i][2] >> 4) & 0xf;
                    float lo[4] = {1e30f, 1e30f, 1e30f, 1e30f}, hi[4] = {-1e30f, -1e30f, -1e30f, -1e30f};
                    for (uint32_t v = vmin; v <= vmax; v++) {
                        int64_t a = int64_t(int32_t(cb.attr[i][0])) + int64_t(v + base_idx) * cb.attr[i][1];
                        if (a < 0 || size_t(a + 4 * n) > vsize) break;
                        for (uint32_t c = 0; c < n && c < 4; c++) {
                            const uint8_t* q = &vba.cpu[size_t(a + 4 * c)];
                            const uint32_t u = uint32_t(q[0]) << 24 | uint32_t(q[1]) << 16 | uint32_t(q[2]) << 8 | q[3];
                            float f; memcpy(&f, &u, 4); lo[c] = std::min(lo[c], f); hi[c] = std::max(hi[c], f);
                        }
                    }
                    gowc::log("[attrrange] %2d: %g..%g %g..%g %g..%g %g..%g\n", i, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], lo[3], hi[3]);
                }
            }
            std::string cs;
            for (size_t k = 0; k < fpm.const_offsets.size() && k < 32; k++) {
                char b[80]; snprintf(b, sizeof b, " [%zu]%g,%g,%g,%g", k, fc[4 * k], fc[4 * k + 1], fc[4 * k + 2], fc[4 * k + 3]); cs += b;
            }
            if (!cs.empty()) gowc::log("[fc]%s\n", cs.c_str());
            static float vc_prev[468][4];   // GOWC_VCDELTA: every vertex constant row changed since the last logged draw
            static const bool vc_delta = std::getenv("GOWC_VCDELTA") != nullptr;
            if (vc_delta)
                for (int r = 0; r < 468; r++)
                    if (memcmp(vc_prev[r], vconst[r], 16)) {
                        gowc::log("[vcd] %3d: %g %g %g %g\n", r, vconst[r][0], vconst[r][1], vconst[r][2], vconst[r][3]);
                        memcpy(vc_prev[r], vconst[r], 16);
                    }
            gowc::log("[vc] 0: %g %g %g %g | 1:%g %g %g %g | 2: %g %g %g %g | 3: %g %g %g %g\n", vconst[0][0], vconst[0][1], vconst[0][2], vconst[0][3], vconst[1][0], vconst[1][1], vconst[1][2], vconst[1][3], vconst[2][0], vconst[2][1], vconst[2][2], vconst[2][3], vconst[3][0], vconst[3][1], vconst[3][2], vconst[3][3]);
            gowc::log("[ds] c465 %g %g %g %g c466 %g %g %g %g c467 %g %g %g %g test %x func %x mask %x vpz %g %g clipmin %g max %g stencil %x eq %x logic %x/%x\n",
                vconst[465][0], vconst[465][1], vconst[465][2], vconst[465][3], vconst[466][0], vconst[466][1], vconst[466][2], vconst[466][3],
                vconst[467][0], vconst[467][1], vconst[467][2], vconst[467][3], reg(M_DEPTH_TEST), reg(M_DEPTH_FUNC), reg(M_DEPTH_MASK), cb.vp_scale[2], cb.vp_offset[2], regf(0x0394), regf(0x0398), reg(M_STENCIL_ENABLE),
                reg(M_BLEND_EQ), reg(M_LOGIC_OP_ENABLE), reg(M_LOGIC_OP_ENABLE + 4));
            if (reg(M_STENCIL_ENABLE) & 1)
                gowc::log("[st] two %x front func %x ref %x fmask %x mask %x ops %x %x %x | back func %x ref %x fmask %x mask %x ops %x %x %x | cull %x %x\n",
                    reg(M_TWO_SIDED_STENCIL), reg(M_STENCIL_FUNC), reg(M_STENCIL_REF), reg(M_STENCIL_FMASK), reg(M_STENCIL_MASK), reg(M_STENCIL_FAIL), reg(M_STENCIL_ZFAIL), reg(M_STENCIL_ZPASS),
                    reg(M_BSTENCIL_FUNC), reg(M_BSTENCIL_REF), reg(M_BSTENCIL_FMASK), reg(M_BSTENCIL_MASK), reg(M_BSTENCIL_FAIL), reg(M_BSTENCIL_ZFAIL), reg(M_BSTENCIL_ZPASS),
                    reg(0x1830), reg(0x183C));
        }
        // (PC, upscaling) the scale the targets' pictures are now at, the antialiased scene, the resolve
        for (uint32_t i = 0; i < nrt && i < 4; i++)
            if (Surface* s = bound_color[i]) { if (bound_large) s->content = bound_rs; s->aa = bound_aa > 1; if (s->aa) s->aa_depth = bound_depth ? bound_depth->addr : 0; }
        if (bound_depth && bound_large) bound_depth->content = bound_rs;
        if (ups::active()) ups_after_draw();
    }

    // (PC) the insertion point: the first draw of the frame into a large non-antialiased target that samples
    // an antialiased target drawn this frame (both games' scene resolve). Once seen, the next frames draw the scene at
    // the render size; there, right after the resolve, the picture goes through DLSS / FSR (see upscale.h)
    void ups_after_draw() {
        if (!bound_large || bound_aa != 1 || !bound_color[0] || !bound_depth) return;
        const Surface* src = nullptr;
        for (const Surface* s : tex_surf)
            if (s && !s->depth && s->aa && s->last_write > frame_start) { src = s; break; }
        if (!src) return;
        const bool scene = ups::scene_phase();
        ups::resolve_seen(src->aa_depth);
        if (scene) ups_insert();
    }
    void ups_insert() {
        mv_bound = false;
        Surface* c = bound_color[0];
        Surface* d = bound_depth;
        const uint32_t caddr = c->addr, cpitch = c->pitch, cfmt = c->rsx_fmt, daddr = d->addr, dpitch = d->pitch, dfmt = d->rsx_fmt;
        const uint8_t stencil = d->stencil_clear;
        const uint32_t gw = bound_lw, gh = bound_lh;   // (not antialiased: samples = pixels)
        const float out = ups::output_scale();
        const uint32_t ow = scaled(gw, out), oh = scaled(gh, out);
        const bool ok = ups::upscale(cl.Get(), {c->res.Get(), &c->state, uint32_t(c->srv_fmt)}, {d->res.Get(), &d->state, uint32_t(d->srv_fmt)}, bound_w, bound_h, ow, oh);
        set_heaps();   // (the upscaler binds its own; get_surface may draw a kept picture with ours)
        if (ok) {
            // the game's targets at the output size: the upscaled picture and the scene's depth (nearest) into them
            Surface* c2 = get_surface(caddr, cpitch, cfmt, false, gw, gh, out);
            Surface* d2 = get_surface(daddr, dpitch, dfmt, true, gw, gh, out);
            ups::composite(cl.Get(), {c2->res.Get(), &c2->state, uint32_t(c2->srv_fmt)}, rtv_heap.at(c2->view).ptr, uint32_t(c2->fmt),
                           {d2->res.Get(), &d2->state, uint32_t(d2->srv_fmt)}, dsv_heap.at(d2->view).ptr, uint32_t(d2->fmt), stencil, ow, oh);
            c2->content = d2->content = out;
            c2->last_write = d2->last_write = ++draw_serial;
            c2->aa = d2->aa = false;
        }
        set_heaps();
        for (auto& b : bound_color) b = nullptr;
        bound_depth = nullptr;
        bound_count = 0;   // the next draw binds its targets again
    }

    const D3D12_RECT& scissor_rect() {
        static D3D12_RECT r;
        uint32_t sh = reg(M_SCISSOR_H), sv = reg(M_SCISSOR_V), vh = reg(M_VIEWPORT_H), vv = reg(M_VIEWPORT_V);
        int x0 = std::max<int>(sh & 0xffff, vh & 0xffff), y0 = std::max<int>(sv & 0xffff, vv & 0xffff);
        int x1 = std::min<int>((sh & 0xffff) + (sh >> 16), (vh & 0xffff) + (vh >> 16));
        int y1 = std::min<int>((sv & 0xffff) + (sv >> 16), (vv & 0xffff) + (vv >> 16));
        if ((sh >> 16) == 0 && (sv >> 16) == 0) { x0 = vh & 0xffff; y0 = vv & 0xffff; x1 = x0 + (vh >> 16); y1 = y0 + (vv >> 16); }
        x0 = int(std::lround(x0 * bound_sx)); x1 = int(std::lround(x1 * bound_sx)); y0 = int(std::lround(y0 * bound_sy)); y1 = int(std::lround(y1 * bound_sy));
        x0 = std::clamp(x0, 0, int(bound_w)); x1 = std::clamp(x1, 0, int(bound_w));
        y0 = std::clamp(y0, 0, int(bound_h)); y1 = std::clamp(y1, 0, int(bound_h));
        if (origin_bottom()) { int t = y0; y0 = int(bound_h) - y1; y1 = int(bound_h) - t; }
        r = {x0, y0, std::max(x0, x1), std::max(y0, y1)};
        return r;
    }

    // fans, quads, quad strips, polygons and line loops to lists
    // RSX index buffer (big-endian 16/32-bit) -> idx as 32-bit D3D indices, the restart index as the strip cut
    std::vector<uint32_t> idx;
    void gather_indices(uint32_t ia, bool i16, bool restart_on, uint32_t restart) {
        size_t total = 0;
        for (auto& r : ranges) total += r.count;
        idx.resize(total);
        uint32_t* o = idx.data();
        uint32_t rs = restart_on ? restart : 0xFFFFFFFFu;   // 0xFFFFFFFF is already the D3D strip cut
        for (auto& r : ranges) {
            if (i16) {
                const uint16_t* p = reinterpret_cast<const uint16_t*>(mem(ia + 2 * r.first));
                for (uint32_t k = 0; k < r.count; k++) { uint32_t v = __builtin_bswap16(p[k]); *o++ = v == rs ? 0xFFFFFFFFu : v; }
            } else {
                const uint32_t* p = reinterpret_cast<const uint32_t*>(mem(ia + 4 * r.first));
                for (uint32_t k = 0; k < r.count; k++) { uint32_t v = __builtin_bswap32(p[k]); *o++ = v == rs ? 0xFFFFFFFFu : v; }
            }
        }
    }

    static std::vector<uint32_t> to_list(const std::vector<uint32_t>& in, uint32_t p) {
        std::vector<uint32_t> out;
        // split at restart indices
        size_t s = 0;
        for (size_t e = 0; e <= in.size(); e++) {
            if (e < in.size() && in[e] != 0xFFFFFFFFu) continue;
            size_t n = e - s;
            const uint32_t* v = in.data() + s;
            if (p == 3) { for (size_t k = 0; k < n; k++) { out.push_back(v[k]); out.push_back(v[(k + 1) % n]); } }
            else if (p == 7 || p == 10) { for (size_t k = 1; k + 1 < n; k++) { out.push_back(v[0]); out.push_back(v[k]); out.push_back(v[k + 1]); } }
            else if (p == 8) { for (size_t k = 0; k + 3 < n + 0 && k + 3 < n; k += 4) { uint32_t a = v[k], b = v[k + 1], c = v[k + 2], d = v[k + 3];
                out.insert(out.end(), {a, b, c, a, c, d}); } }
            else if (p == 9) { for (size_t k = 0; k + 3 < n; k += 2) { uint32_t a = v[k], b = v[k + 1], c = v[k + 2], d = v[k + 3];
                out.insert(out.end(), {a, b, d, a, d, c}); } }
            else out.insert(out.end(), v, v + n);
            s = e + 1;
        }
        return out;
    }

    // ---------------------------------------------------------------- presentation
    void present_surface(ID3D12Resource* bb, uint32_t bbi, uint32_t srv, uint32_t sw, uint32_t sh_) {
        uint32_t ww, wh;
        window_size(ww, wh);
        (void)bb;
        D3D12_CPU_DESCRIPTOR_HANDLE rt = rtv_heap.at(bb_rtv[bbi]);
        float black[4] = {0, 0, 0, 1};
        cl->OMSetRenderTargets(1, &rt, FALSE, nullptr);
        cl->ClearRenderTargetView(rt, black, 0, nullptr);
        if (srv != ~0u) {
            // letterbox to the video output's aspect ratio: the PS3 scaled display buffers to the output mode
            // (GOW1 renders 960x1080 for 1080p), so the buffer's own size does not give the shape
            // (PC feature, wide screens: platform/pc_wide.h, the picture holds a wider view, stretched sideways)
            (void)sw; (void)sh_;
            float sa = g.display_aspect.load() * platform::wide::factor(), wa = float(ww) / float(wh);
            float w = 2, h = 2;
            if (wa > sa) w = 2 * sa / wa; else h = 2 * wa / sa;
            float rect[8] = {-w / 2, h / 2, w, h, present_ex, present_ey, 0, 0};   // uv 0..1 spans the letterboxed rectangle
            // (PC: a display buffer whose picture is smaller than the target, the top-left part: uv 0..ux)
            const bool part = present_ux != 1.0f || present_uy != 1.0f;
            if (part) { rect[2] = w / present_ux; rect[3] = h / present_uy; }
            uint32_t t = srv_table_alloc(1);
            dev->CopyDescriptorsSimple(1, srv_gpu_cpu(t), srv_cpu.at(srv), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            rec_valid = false; cl->SetGraphicsRootSignature(blit_root.Get());
            const bool fxaa = platform::settings::get(platform::settings::kAntiAliasing) != 0 && !ups::active();   // PC (not with DLSS / FSR)
            cl->SetPipelineState(fxaa ? fxaa_pso.Get() : blit_pso.Get());
            cl->SetGraphicsRoot32BitConstants(0, 8, rect, 0);
            cl->SetGraphicsRootDescriptorTable(1, srv_gpu_gpu(t));
            D3D12_VIEWPORT vp{0, 0, float(ww), float(wh), 0, 1};
            // PC (issue #53): the scissor is always the letterboxed rectangle. The blit is one triangle twice the
            // rectangle's size (uv 0..2, clamped); in a window wider (or narrower) than the picture its overflow
            // showed right of (or below) it: the last column smeared out and a black wedge (ultrawide screens)
            const D3D12_RECT sc{LONG((1 - w / 2) / 2 * ww), LONG((1 - h / 2) / 2 * wh), LONG((1 + w / 2) / 2 * ww), LONG((1 + h / 2) / 2 * wh)};
            cl->RSSetViewports(1, &vp);
            cl->RSSetScissorRects(1, &sc);
            cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cl->DrawInstanced(3, 1, 0, 0);
        }
    }
    float present_ux = 1, present_uy = 1;
    float present_ex = 0, present_ey = 0;   // (issue #104) the present's smallest uv (see flip)

    // sub: the subresource (1: a depth target's stencil plane, one byte a pixel, saved as gray; PC diagnostics)
    bool save_shot_path(ID3D12Resource* bb, const char* path_utf8, UINT sub = 0, uint32_t* out_w = nullptr, uint32_t* out_h = nullptr) {
        if (!path_utf8 || !*path_utf8) return false;
        const int wlen = MultiByteToWideChar(CP_UTF8, 0, path_utf8, -1, nullptr, 0);
        if (wlen <= 1) return false;
        std::wstring wpath(size_t(wlen - 1), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, path_utf8, -1, wpath.data(), wlen);
        D3D12_RESOURCE_DESC d = bb->GetDesc();
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp; UINT rows; UINT64 rs, total;
        dev->GetCopyableFootprints(&d, sub, 1, 0, &fp, &rows, &rs, &total);
        ComPtr<ID3D12Resource> rb;
        D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_READBACK};
        D3D12_RESOURCE_DESC bd = buffer_desc(total);
        if (FAILED(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&rb))))
            return false;
        D3D12_TEXTURE_COPY_LOCATION src{bb, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; src.SubresourceIndex = sub;
        D3D12_TEXTURE_COPY_LOCATION dst{rb.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}; dst.PlacedFootprint = fp;
        cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        flush_and_wait();
        uint8_t* p = nullptr;
        if (FAILED(rb->Map(0, nullptr, reinterpret_cast<void**>(&p)))) return false;
        uint32_t w = uint32_t(d.Width), h = d.Height;
        std::vector<uint8_t> bmp(54 + size_t(w) * h * 4);
        uint32_t fsz = uint32_t(bmp.size());
        memcpy(&bmp[0], "BM", 2); memcpy(&bmp[2], &fsz, 4); uint32_t off = 54; memcpy(&bmp[10], &off, 4);
        uint32_t hs = 40; memcpy(&bmp[14], &hs, 4); int32_t iw = int32_t(w), ih = -int32_t(h); memcpy(&bmp[18], &iw, 4); memcpy(&bmp[22], &ih, 4);
        uint16_t planes = 1, bpp = 32; memcpy(&bmp[26], &planes, 2); memcpy(&bmp[28], &bpp, 2);
        if (sub)
            for (uint32_t y = 0; y < h; y++)
                for (uint32_t x = 0; x < w; x++) { const uint8_t v = p[size_t(y) * fp.Footprint.RowPitch + x]; uint8_t* o = &bmp[54 + (size_t(y) * w + x) * 4]; o[0] = o[1] = o[2] = v; o[3] = 255; }
        else
            for (uint32_t y = 0; y < h; y++) memcpy(&bmp[54 + size_t(y) * w * 4], p + size_t(y) * fp.Footprint.RowPitch, size_t(w) * 4);
        rb->Unmap(0, nullptr);
        if (out_w) *out_w = w;
        if (out_h) *out_h = h;
        FILE* f = _wfopen(wpath.c_str(), L"wb");
        if (!f) { gowc::log("[d3d12] failed to open %s\n", path_utf8); return false; }
        const bool wrote = fwrite(bmp.data(), 1, bmp.size(), f) == bmp.size();
        const bool closed = fclose(f) == 0;
        if (wrote && closed) gowc::log("[d3d12] saved %s\n", path_utf8);
        else gowc::log("[d3d12] failed to write %s\n", path_utf8);
        return wrote && closed;
    }
    void save_shot(ID3D12Resource* bb, const char* tag = "shot", UINT sub = 0) {
        char name[96]; snprintf(name, sizeof name, "%s_%llu.bmp", tag, (unsigned long long)g.flip_count.load());
        save_shot_path(bb, name, sub);
    }

    // (PC test aid GOWC_RECORD=<out base>, for the trailer: every shown frame, PC overlay included, goes to ffmpeg
    // as raw BGRA and is encoded with NVENC into <base>_<segment>.mkv. Each frame is copied into its frame slot's
    // readback buffer and read when the slot comes round again (next_frame waited for its fence), so the GPU is not
    // waited on; a writer thread feeds ffmpeg, and a full queue holds the game back: with GOWC_FIXED_STEP=1 every
    // frame is one 1/60 s step, so the video is smooth at any speed. Frames GOWC_RECORD_AT (1) .. + GOWC_RECORD_N
    // (all), and only while the file GOWC_RECORD_FILE exists when that is given (then GOWC_RECORD_N counts the
    // frames recorded); each stretch is a new segment.
    // GOWC_RECORD_EXIT=1: the game exits once the GOWC_RECORD_N frames are written. GOWC_RECORD_FFMPEG: the ffmpeg
    // command (ffmpeg), GOWC_RECORD_QP: the constant quantizer (16))
    struct RecFrame { std::vector<uint8_t> px; uint32_t w = 0, h = 0, seg = 0; };
    ComPtr<ID3D12Resource> rec_rb[FRAMES];
    uint64_t rec_rb_size[FRAMES] = {};
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT rec_fp[FRAMES] = {};
    bool rec_pending[FRAMES] = {};
    uint32_t rec_seg_of[FRAMES] = {};
    std::thread rec_thread;
    std::mutex rec_mx;
    std::condition_variable rec_cv;
    std::deque<RecFrame> rec_q;
    bool rec_quit = false, rec_active = false;
    uint32_t rec_seg = 0;
    uint64_t rec_count = 0;

    void rec_writer(std::string base) {
        static const char* ff = [] { const char* e = std::getenv("GOWC_RECORD_FFMPEG"); return e && *e ? e : "ffmpeg"; }();
        static const int qp = [] { const char* e = std::getenv("GOWC_RECORD_QP"); return e ? atoi(e) : 16; }();
        HANDLE pipe = nullptr, proc = nullptr;
        uint32_t pseg = ~0u, pw = 0, ph = 0, part = 0;   // (part: a new file when the size changes in a segment)
        auto close = [&] {
            if (!pipe) return;
            CloseHandle(pipe); pipe = nullptr;
            WaitForSingleObject(proc, 60000); CloseHandle(proc); proc = nullptr;
            gowc::log("[rec] segment %u closed\n", pseg);
        };
        for (;;) {
            RecFrame f;
            {
                std::unique_lock<std::mutex> lk(rec_mx);
                rec_cv.wait(lk, [&] { return !rec_q.empty() || rec_quit; });
                if (rec_q.empty()) break;
                f = std::move(rec_q.front()); rec_q.pop_front();
            }
            rec_cv.notify_all();
            if (f.px.empty()) { close(); continue; }   // the segment's end
            if (!pipe || f.seg != pseg || f.w != pw || f.h != ph) {
                close();
                char out[512], cmd[1024];
                part = f.seg == pseg ? part + 1 : 0;
                if (part) snprintf(out, sizeof out, "%s_%u_%u.mkv", base.c_str(), f.seg, part);
                else snprintf(out, sizeof out, "%s_%u.mkv", base.c_str(), f.seg);
                snprintf(cmd, sizeof cmd, "%s -hide_banner -loglevel error -y -f rawvideo -pix_fmt bgra -s %ux%u -r 60 -i - "
                         "-c:v hevc_nvenc -preset p5 -rc constqp -qp %d -pix_fmt yuv420p \"%s\"", ff, f.w, f.h, qp, out);
                SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
                HANDLE rd = nullptr, wr = nullptr;
                if (!CreatePipe(&rd, &wr, &sa, 1u << 23)) { gowc::log("[rec] no pipe\n"); continue; }
                SetHandleInformation(wr, HANDLE_FLAG_INHERIT, 0);
                STARTUPINFOA si{}; si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = rd;
                si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE); si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
                PROCESS_INFORMATION pi{};
                if (!CreateProcessA(nullptr, cmd, nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                    gowc::log("[rec] could not start: %s\n", cmd);
                    CloseHandle(rd); CloseHandle(wr);
                    continue;
                }
                CloseHandle(rd); CloseHandle(pi.hThread);
                pipe = wr; proc = pi.hProcess; pseg = f.seg; pw = f.w; ph = f.h;
                gowc::log("[rec] segment %u: %s (%ux%u)\n", f.seg, out, f.w, f.h);
            }
            for (size_t done = 0; done < f.px.size();) {
                DWORD n = 0;
                if (!WriteFile(pipe, f.px.data() + done, DWORD(std::min<size_t>(f.px.size() - done, 1u << 22)), &n, nullptr) || !n) {
                    gowc::log("[rec] ffmpeg stopped taking frames\n");
                    close();
                    break;
                }
                done += n;
            }
        }
        close();
    }
    void rec_push(RecFrame&& f) {
        std::unique_lock<std::mutex> lk(rec_mx);
        rec_cv.wait(lk, [&] { return rec_q.size() < 8; });   // (the game waits for ffmpeg)
        rec_q.push_back(std::move(f));
        lk.unlock();
        rec_cv.notify_all();
    }
    // the slot's copy is done (its fence passed): its pixels to the writer
    void rec_collect(uint32_t slot) {
        if (!rec_pending[slot]) return;
        rec_pending[slot] = false;
        const auto& fp = rec_fp[slot];
        RecFrame f; f.w = fp.Footprint.Width; f.h = fp.Footprint.Height; f.seg = rec_seg_of[slot];
        f.px.resize(size_t(f.w) * f.h * 4);
        uint8_t* p;
        if (FAILED(rec_rb[slot]->Map(0, nullptr, reinterpret_cast<void**>(&p)))) return;
        for (uint32_t y = 0; y < f.h; y++) memcpy(&f.px[size_t(y) * f.w * 4], p + fp.Offset + size_t(y) * fp.Footprint.RowPitch, size_t(f.w) * 4);
        rec_rb[slot]->Unmap(0, nullptr);
        rec_push(std::move(f));
    }
    void rec_frame(ID3D12Resource* bb, D3D12_RESOURCE_STATES& st, uint64_t fn) {
        static const char* base = [] { const char* e = std::getenv("GOWC_RECORD"); return e && *e ? e : nullptr; }();
        if (!base) return;
        static const uint64_t at = [] { const char* e = std::getenv("GOWC_RECORD_AT"); return e ? strtoull(e, nullptr, 10) : 1ull; }();
        static const uint64_t n = [] { const char* e = std::getenv("GOWC_RECORD_N"); return e ? strtoull(e, nullptr, 10) : ~0ull; }();
        static const char* file = [] { const char* e = std::getenv("GOWC_RECORD_FILE"); return e && *e ? e : nullptr; }();
        static const bool exit_after = [] { const char* e = std::getenv("GOWC_RECORD_EXIT"); return e && e[0] == '1'; }();
        if (!rec_thread.joinable()) rec_thread = std::thread([this] { rec_writer(base); });
        rec_collect(frame);   // (copied FRAMES flips ago; next_frame waited for that slot's fence)
        bool on = fn >= at && (file ? rec_count < n : fn - at < n);   // (with a file: n frames recorded)
        if (on && file) {
            static bool there = false;
            if (fn % 10 == 0 || !rec_active) there = GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES;
            on = there;
        }
        if (on && !rec_active) { rec_active = true; rec_seg++; }
        if (!on && rec_active) {   // the stretch ends: the frames still in flight, then the segment's end
            rec_active = false;
            wait_gpu();
            for (int k = 1; k < FRAMES; k++) rec_collect((frame + k) % FRAMES);
            rec_push(RecFrame{});
            gowc::log("[rec] %llu frames\n", (unsigned long long)rec_count);
            if (exit_after && (file ? rec_count >= n : fn - at >= n)) {
                { std::lock_guard<std::mutex> lk(rec_mx); rec_quit = true; }
                rec_cv.notify_all();
                rec_thread.join();
                gowc::log("[rec] done\n");
                ExitProcess(0);
            }
        }
        if (!on) return;
        D3D12_RESOURCE_DESC d = bb->GetDesc();
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp; UINT rows; UINT64 rs, total;
        dev->GetCopyableFootprints(&d, 0, 1, 0, &fp, &rows, &rs, &total);
        if (!rec_rb[frame] || rec_rb_size[frame] < total) {
            rec_rb[frame].Reset();
            D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_READBACK};
            D3D12_RESOURCE_DESC bd = buffer_desc(total);
            HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&rec_rb[frame])));
            rec_rb_size[frame] = total;
        }
        barrier(bb, st, D3D12_RESOURCE_STATE_COPY_SOURCE);
        D3D12_TEXTURE_COPY_LOCATION src{bb, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; src.SubresourceIndex = 0;
        D3D12_TEXTURE_COPY_LOCATION dst{rec_rb[frame].Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}; dst.PlacedFootprint = fp;
        cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        rec_fp[frame] = fp; rec_seg_of[frame] = rec_seg; rec_pending[frame] = true;
        rec_count++;
    }

    // PC overlay (platform/pc_overlay.h). The button icons are quads drawn from the icon atlas (pages the
    // baked icons are copied into once); only the controls screen and the launcher's texts are still drawn on the
    // CPU at the letterboxed picture's size, uploaded and blended over (below)
    ComPtr<ID3D12RootSignature> icon_root;
    ComPtr<ID3D12PipelineState> icon_pso;
    ComPtr<ID3D12Resource> icon_page[platform::overlay::kAtlasPages];
    uint32_t icon_page_srv[platform::overlay::kAtlasPages] = {};
    bool icon_page_copying[platform::overlay::kAtlasPages] = {};
    // the pages are made ahead on a helper thread (a 16 MB texture takes ~2 ms to make, too long for a frame): one
    // more than the highest page in use, so the first icon baked on request finds its page made
    std::atomic<ID3D12Resource*> icon_made[platform::overlay::kAtlasPages] = {};
    std::atomic<int> icon_want{2};
    std::mutex icon_make_lock;
    std::condition_variable icon_make_cv;
    bool icon_maker = false;
    ID3D12Resource* make_icon_page() {
        D3D12_RESOURCE_DESC d{};
        d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = platform::overlay::kAtlasPage; d.Height = platform::overlay::kAtlasPage;
        d.DepthOrArraySize = 1; d.MipLevels = 1; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1;
        D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
        ID3D12Resource* r = nullptr;
        HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&r)));
        return r;
    }
    void start_icon_maker() {
        icon_maker = true;
        std::thread([this] {
            for (int p = 0; p < platform::overlay::kAtlasPages; p++) {
                {
                    std::unique_lock lk(icon_make_lock);
                    icon_make_cv.wait(lk, [&] { return p < icon_want.load(); });
                }
                icon_made[p].store(make_icon_page());   // (made on the frame meanwhile: let go in draw_icons)
            }
        }).detach();
    }
    void make_icon_pso() {
        // an icon quad: 1:1 texels when drawn at its own size; else a box filter over each pixel's footprint
        // (drawn smaller) or bilinear (larger); premultiplied colour times the tint, all four times alpha
        static const char* src = R"(
Texture2D t0 : register(t0); SamplerState s0 : register(s0);
cbuffer Q : register(b0) { float4 dst; float4 src; float4 col; float4 misc; };   // dst NDC x0 y0 x1 y1, src texels, tint + alpha, x texels a pixel, y solid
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
        ComPtr<ID3DBlob> vsb, psb, err, blob;
        HR(D3DCompile(src, strlen(src), "icons", nullptr, nullptr, "vs", "vs_5_0", 0, 0, &vsb, &err));
        HR(D3DCompile(src, strlen(src), "icons", nullptr, nullptr, "ps", "ps_5_0", 0, 0, &psb, &err));
        D3D12_DESCRIPTOR_RANGE r{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0};
        D3D12_ROOT_PARAMETER p[2]{};
        p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS; p[0].Constants = {0, 0, 16};
        p[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p[1].DescriptorTable = {1, &r};
        D3D12_STATIC_SAMPLER_DESC ss{};
        ss.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        ss.AddressU = ss.AddressV = ss.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        ss.MaxLOD = D3D12_FLOAT32_MAX; ss.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_ROOT_SIGNATURE_DESC rd{2, p, 1, &ss, D3D12_ROOT_SIGNATURE_FLAG_NONE};
        HR(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err));
        HR(dev->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&icon_root)));
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature = icon_root.Get();
        d.VS = {vsb->GetBufferPointer(), vsb->GetBufferSize()};
        d.PS = {psb->GetBufferPointer(), psb->GetBufferSize()};
        auto& bt = d.BlendState.RenderTarget[0];
        bt.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        bt.BlendEnable = TRUE;
        bt.SrcBlend = D3D12_BLEND_ONE; bt.DestBlend = D3D12_BLEND_INV_SRC_ALPHA; bt.BlendOp = D3D12_BLEND_OP_ADD;
        bt.SrcBlendAlpha = D3D12_BLEND_ONE; bt.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA; bt.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        d.SampleMask = ~0u;
        d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        d.NumRenderTargets = 1; d.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1;
        HR(dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&icon_pso)));
    }
    // (atlas_uploads) one baked icon into its page: w x h texels at (x, y), copied once
    static void icon_upload(void* self, int page, int x, int y, int w, int h, const uint32_t* px) {
        static_cast<D3D12Backend*>(self)->icon_upload_one(page, x, y, w, h, px);
    }
    void icon_upload_one(int page, int x, int y, int w, int h, const uint32_t* px) {
        if (page < 0 || page >= platform::overlay::kAtlasPages) return;
        if (!icon_page[page]) {
            ID3D12Resource* made = icon_made[page].exchange(nullptr);
            if (!made) {   // (not made ahead yet: made here, once)
                made = make_icon_page();
                gowc::log("[d3d12] icon atlas page %d made on the frame\n", page);
            }
            icon_page[page].Attach(made);
            if (icon_want.load() < page + 2) {
                std::lock_guard lk(icon_make_lock);
                icon_want.store(page + 2);
                icon_make_cv.notify_one();
            }
            icon_page_srv[page] = srv_cpu.alloc();
            dev->CreateShaderResourceView(icon_page[page].Get(), nullptr, srv_cpu.at(icon_page_srv[page]));
            icon_page_copying[page] = true;
        } else if (!icon_page_copying[page]) {
            D3D12_RESOURCE_BARRIER br{}; br.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            br.Transition = {icon_page[page].Get(), 0, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST};
            cl->ResourceBarrier(1, &br);
            icon_page_copying[page] = true;
        }
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
        fp.Footprint = {DXGI_FORMAT_B8G8R8A8_UNORM, UINT(w), UINT(h), 1, (UINT(w) * 4 + 255) & ~255u};
        Alloc a = upload_alloc(uint64_t(fp.Footprint.RowPitch) * UINT(h), 512);
        for (int r = 0; r < h; r++) memcpy(a.cpu + size_t(r) * fp.Footprint.RowPitch, px + size_t(r) * w, size_t(w) * 4);
        fp.Offset = a.offset;
        D3D12_TEXTURE_COPY_LOCATION dst{icon_page[page].Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; dst.SubresourceIndex = 0;
        D3D12_TEXTURE_COPY_LOCATION srcl{upload.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}; srcl.PlacedFootprint = fp;
        cl->CopyTextureRegion(&dst, UINT(x), UINT(y), 0, &srcl, nullptr);
    }
    // the icons: the atlas pages brought up to date, then one quad each
    void draw_icons(uint32_t ww, uint32_t wh, uint32_t pw, uint32_t ph) {
        if (!icon_maker) start_icon_maker();
        for (int i = 0; i < platform::overlay::kAtlasPages; i++)   // (a page made twice: the helper's let go)
            if (icon_page[i])
                if (ID3D12Resource* r = icon_made[i].exchange(nullptr)) r->Release();
        for (bool& c : icon_page_copying) c = false;
        platform::overlay::atlas_uploads(&icon_upload, this);
        for (int i = 0; i < platform::overlay::kAtlasPages; i++)
            if (icon_page_copying[i]) {
                D3D12_RESOURCE_BARRIER br{}; br.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                br.Transition = {icon_page[i].Get(), 0, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE};
                cl->ResourceBarrier(1, &br);
                icon_page_copying[i] = false;
            }
        platform::overlay::Quad q[96];
        const int n = platform::overlay::icon_quads(int(pw), int(ph), q, 96);
        if (n == 0) return;
        if (!icon_pso) make_icon_pso();
        rec_valid = false; cl->SetGraphicsRootSignature(icon_root.Get());
        cl->SetPipelineState(icon_pso.Get());
        D3D12_VIEWPORT vp{0, 0, float(ww), float(wh), 0, 1};
        D3D12_RECT sc{0, 0, LONG(ww), LONG(wh)};
        cl->RSSetViewports(1, &vp);
        cl->RSSetScissorRects(1, &sc);
        cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        // the picture's top left on whole pixels of the window
        const float ox = std::floor((float(ww) - float(pw)) * 0.5f + 0.5f), oy = std::floor((float(wh) - float(ph)) * 0.5f + 0.5f);
        int bound = -1;
        for (int i = 0; i < n; i++) {
            const platform::overlay::Quad& k = q[i];
            int page = k.solid ? (bound >= 0 ? bound : -1) : k.page;
            if (page < 0) for (int p = 0; p < platform::overlay::kAtlasPages && page < 0; p++) if (icon_page[p]) page = p;
            if (page < 0 || page >= platform::overlay::kAtlasPages || !icon_page[page]) continue;
            if (page != bound) {
                uint32_t t = srv_table_alloc(1);
                dev->CopyDescriptorsSimple(1, srv_gpu_cpu(t), srv_cpu.at(icon_page_srv[page]), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
                cl->SetGraphicsRootDescriptorTable(1, srv_gpu_gpu(t));
                bound = page;
            }
            const float c[16] = {
                (ox + k.x0) / float(ww) * 2 - 1, 1 - (oy + k.y0) / float(wh) * 2, (ox + k.x1) / float(ww) * 2 - 1, 1 - (oy + k.y1) / float(wh) * 2,
                k.u0, k.v0, k.u1, k.v1, k.r, k.g, k.b, k.a, k.texels, k.solid ? 1.0f : 0.0f, 0, 0};
            cl->SetGraphicsRoot32BitConstants(0, 16, c, 0);
            cl->DrawInstanced(4, 1, 0, 0);
        }
    }

    ComPtr<ID3D12Resource> ov_tex;
    uint32_t ov_srv = ~0u, ov_w = 0, ov_h = 0;
    std::vector<uint32_t> ov_px;
    void draw_overlay() {
        uint32_t ww, wh;
        window_size(ww, wh);
        if (!ww || !wh) return;
        float sa = g.display_aspect.load(), wa = float(ww) / float(wh);
        float w = 2, h = 2;
        if (wa > sa) w = 2 * sa / wa; else h = 2 * wa / sa;
        const uint32_t pw = std::max(1u, uint32_t(w * 0.5f * float(ww) + 0.5f)), ph = std::max(1u, uint32_t(h * 0.5f * float(wh) + 0.5f));
        draw_icons(ww, wh, pw, ph);
        // (issue #36) the CPU picture is at most 3840x2160 worth of pixels and stretched over a larger image: a whole
        // 7680x4320 picture (126 MB) did not fit the frame's upload space (FATAL at start on 8K screens)
        // (test aid GOWC_OVERLAY_CAP=<pixels>: another cap, to see the stretched picture on a small screen)
        static const double cap = [] { const char* e = std::getenv("GOWC_OVERLAY_CAP"); return e && atof(e) > 0 ? atof(e) : 3840.0 * 2160.0; }();
        uint32_t cw = pw, ch = ph;
        if (double(pw) * double(ph) > cap) {
            const double s = std::sqrt(cap / (double(pw) * double(ph)));
            cw = std::max(1u, uint32_t(double(pw) * s));
            ch = std::max(1u, uint32_t(double(ph) * s));
        }
        ov_px.resize(size_t(cw) * ch);
        const bool have_tex = ov_tex && ov_w == cw && ov_h == ch;
        const int made = platform::overlay::compose(ov_px.data(), int(cw), int(ch), int(cw), !have_tex);
        if (!made) return;
        if (made == 1) {   // (issue #28: 2 = the same picture as the texture holds, nothing to upload)
            if (!have_tex) {
                if (ov_tex) wait_gpu_lazy(ov_tex);
                D3D12_RESOURCE_DESC d{};
                d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = cw; d.Height = ch; d.DepthOrArraySize = 1; d.MipLevels = 1;
                d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1;
                D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
                HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&ov_tex)));
                if (ov_srv == ~0u) ov_srv = srv_cpu.alloc();
                dev->CreateShaderResourceView(ov_tex.Get(), nullptr, srv_cpu.at(ov_srv));
                ov_w = cw; ov_h = ch;
            } else {
                D3D12_RESOURCE_BARRIER br{}; br.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                br.Transition = {ov_tex.Get(), 0, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST};
                cl->ResourceBarrier(1, &br);
            }
            D3D12_RESOURCE_DESC rd = ov_tex->GetDesc();
            D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp; UINT rows; UINT64 rs, total;
            dev->GetCopyableFootprints(&rd, 0, 1, 0, &fp, &rows, &rs, &total);
            Alloc a = upload_alloc(total, 512);
            for (UINT r = 0; r < rows; r++) memcpy(a.cpu + fp.Offset + size_t(r) * fp.Footprint.RowPitch, ov_px.data() + size_t(r) * cw, size_t(cw) * 4);
            D3D12_TEXTURE_COPY_LOCATION dst{ov_tex.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; dst.SubresourceIndex = 0;
            D3D12_TEXTURE_COPY_LOCATION src{upload.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}; src.PlacedFootprint = fp; src.PlacedFootprint.Offset += a.offset;
            cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
            D3D12_RESOURCE_BARRIER br{}; br.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            br.Transition = {ov_tex.Get(), 0, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE};
            cl->ResourceBarrier(1, &br);
        }
        float rect[8] = {-w / 2, h / 2, w, h, 0, 0, 0, 0};
        uint32_t t = srv_table_alloc(1);
        dev->CopyDescriptorsSimple(1, srv_gpu_cpu(t), srv_cpu.at(ov_srv), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        rec_valid = false; cl->SetGraphicsRootSignature(blit_root.Get());
        cl->SetPipelineState(ov_pso.Get());
        cl->SetGraphicsRoot32BitConstants(0, 8, rect, 0);
        cl->SetGraphicsRootDescriptorTable(1, srv_gpu_gpu(t));
        D3D12_VIEWPORT vp{0, 0, float(ww), float(wh), 0, 1};
        // (issue #53: the overlay's triangle clipped to its rectangle too, as present_surface)
        const D3D12_RECT sc{LONG((1 - w / 2) / 2 * ww), LONG((1 - h / 2) / 2 * wh), LONG((1 + w / 2) / 2 * ww), LONG((1 + h / 2) / 2 * wh)};
        cl->RSSetViewports(1, &vp);
        cl->RSSetScissorRects(1, &sc);
        cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cl->DrawInstanced(3, 1, 0, 0);
    }

    ComPtr<ID3D12Resource> mem_display;   // display buffer uploaded from guest memory
    uint32_t mem_display_srv = ~0u;
};

void D3D12Backend::flip(uint32_t id) {
    begin_list();
    finish_readbacks();
    queue_readbacks();
    {
        uint64_t n = g.flip_count.load() + 1;
        if (n <= 5 || (n & (n - 1)) == 0 || st_compiles || st_waiting)
            gowc::log("[d3d12] frame %llu: %u draws, %u clears, %u texture uploads, %u compiles, %u skipped, %u waiting for shaders\n", (unsigned long long)n, st_draws, st_clears, st_tex, st_compiles, st_skipped, st_waiting);
        static const uint32_t auto_draws = [] {
            const char* e = std::getenv("GOWC_DRAWLOG");
            return e && !strncmp(e, "auto", 4) ? (e[4] == ':' ? uint32_t(atoi(e + 5)) : 300u) : 0u;
        }();
        // auto: once a heavy frame is seen, log every frame until a logged one is heavy too (its shot is taken)
        static bool auto_done = false;
        static const uint64_t auto_from = [] { const char* e = std::getenv("GOWC_DRAWLOG"); const char* c = e && !strncmp(e, "auto:", 5) ? strchr(e + 5, 0x3a) : nullptr; return c ? strtoull(c + 1, nullptr, 10) : 1000ull; }();
        if (auto_draws && !auto_done && n > auto_from) {
            if (g_drawlog_frame == n) {
                gowc::log("[drawlog] frame %llu: %u draws\n", (unsigned long long)n, st_draws);
                if (st_draws >= auto_draws) auto_done = true; else g_drawlog_frame = n + 1;
            } else if (!g_drawlog_frame && st_draws >= auto_draws && !st_compiles) {
                g_drawlog_frame = n + 1;
                gowc::log("[d3d12] draw log from frame %llu\n", (unsigned long long)g_drawlog_frame);
            }
        }
        // diagnostics (live runs): GOWC_DRAWLOG_FILE=<file>: when the file's text changes to a number k > 0, the frame
        // k flips later is draw-logged (and shot, like GOWC_DRAWLOG); checked every 30 flips
        static const char* dl_file = std::getenv("GOWC_DRAWLOG_FILE");
        if (dl_file && n % 30 == 0) {
            static char dl_last[32] = {};
            char buf[32] = {};
            if (FILE* fp = fopen(dl_file, "rb")) { fread(buf, 1, sizeof buf - 1, fp); fclose(fp); }
            if (strcmp(buf, dl_last) != 0) {
                strcpy(dl_last, buf);
                if (int k = atoi(buf); k > 0) {
                    g_drawlog_frame = n + uint64_t(k);
                    uint32_t c1, c2, c3;
                    if (sscanf(buf, "%*d %u %u %u", &c1, &c2, &c3) == 3 && c3) { g_cap[0] = 0; g_cap[1] = c1; g_cap[2] = c2; g_cap[3] = c3; g_cap_on = true; }
                    gowc::log("[d3d12] draw log at frame %llu (file)\n", (unsigned long long)g_drawlog_frame);
                }
            }
        }
        // frame rate: window title, and the log every 2 s
        static uint64_t t_prev = GetTickCount64(), f_prev = 0, draws_sum = 0;
        draws_sum += st_draws;
        // (PC: the longest gap between two flips in the window, so a stall shows in the [perf] line)
        static auto flip_prev = std::chrono::steady_clock::now();
        static double gap_max = 0;
        {
            const auto t = std::chrono::steady_clock::now();
            gap_max = std::max(gap_max, std::chrono::duration<double, std::milli>(t - flip_prev).count());
            flip_prev = t;
        }
        uint64_t now = GetTickCount64();
        if (now - t_prev >= 2000) {
            double fps = double(n - f_prev) * 1000.0 / double(now - t_prev);
            uint64_t dpf = n > f_prev ? draws_sum / (n - f_prev) : 0;
            wchar_t status[96];
            std::swprintf(status, 96, L"%.1f fps | %llu draws", fps, (unsigned long long)dpf);
            platform::window::set_status(status);   // posted to the window thread (never blocks here)
            LARGE_INTEGER qf; QueryPerformanceFrequency(&qf);
            double per = 1000.0 / double(qf.QuadPart) / double(std::max<uint64_t>(1, n - f_prev));   // ms per frame
            // the shown-frame number leads the line, so a smoke log shows how far a run got
            gowc::log("[perf] frame %llu: %.1f fps, %llu draws/frame, longest frame %.1f ms | rsx ms/frame: draw %.1f, sem wait %.1f, hole wait %.1f, flip %.1f\n",
                (unsigned long long)n, fps, (unsigned long long)dpf, gap_max, g_rsx_times.draw * per, g_rsx_times.sem * per, g_rsx_times.jts * per, g_rsx_times.flip * per);
            gap_max = 0;
            {
                const char* nm[9] = {"prog", "idx", "vtx", "tex", "pso", "descriptors", "record", "constants", "vertex copy"};
                char pb[256]; int k = 0;
                for (int i = 0; i < 9; i++) k += snprintf(pb + k, sizeof pb - k, " %s %.1f", nm[i], g_rsx_times.phase[i] * per);
                gowc::log("[perf]   draw steps ms/frame:%s | index cache %llu hits %llu misses\n", pb, (unsigned long long)g_rsx_times.idx_hit,
                    (unsigned long long)g_rsx_times.idx_miss);
            }
            g_rsx_times = RsxTimes{};
            t_prev = now; f_prev = n; draws_sum = 0;
        }
        st_draws = st_clears = st_tex = st_compiles = st_skipped = st_waiting = 0;
        pso_wait_ms = 0;
    }
    DisplayBuffer db = g.display[id & 7];
    uint32_t addr = g_mem.local + db.offset;   // display buffers are in local memory
    uint32_t srv = ~0u, sw = db.width, sh_ = db.height;
    auto it = surfaces.find({addr, false});
    bool from_gpu = false;
    if (it != surfaces.end()) {
        Surface& s = it->second;
        barrier(s.res.Get(), s.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        srv = s.srv;
        from_gpu = true;
    }
    present_ux = present_uy = 1;   // (PC upscaling: a picture drawn at another scale than its target's)
    if (from_gpu && std::fabs(it->second.content - it->second.scale) > 1e-4f) {
        present_ux = it->second.content * float(it->second.gw) / float(it->second.w);
        present_uy = it->second.content * float(it->second.gh) / float(it->second.h);
    }
    // PC (issue #104): the game's last pass draws its full-screen quad from game pixel 0.5 (viewport offset 640.5,
    // 360.5): at the PS3's size the first column and row have their centres on that edge and are drawn, but in a
    // target made rs times larger the edge is at 0.5 * rs and the first ceil(rs / 2 - 0.5) columns and rows are never
    // drawn: they kept the purple 0xff800080 the legal screen clears to (a purple line on the left and top at 1080p,
    // 1440p and 4K). The present starts at the first column and row the pass drew (uv clamped to its centre).
    present_ex = present_ey = 0;
    if (from_gpu && it->second.content > 1.001f) {
        const float n = std::ceil(0.5f * it->second.content) + 0.5f;
        present_ex = n / float(it->second.w);
        present_ey = n / float(it->second.h);
    }
    if (!from_gpu && db.width && db.height) {
        // nothing rendered there: show the guest memory (ARGB8, linear)
        TexDesc t; t.addr = addr; t.format = 0x85; t.linear = true; t.w = db.width; t.h = db.height; t.pitch = db.pitch; t.mips = 1;
        DecodedTex dt;
        if (decode_texture(t, dt)) {
            if (!mem_display || mem_display->GetDesc().Width != db.width || mem_display->GetDesc().Height != db.height) {
                if (mem_display) wait_gpu_lazy(mem_display);
                D3D12_RESOURCE_DESC d{};
                d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = db.width; d.Height = db.height; d.DepthOrArraySize = 1; d.MipLevels = 1;
                d.Format = dt.fmt; d.SampleDesc.Count = 1;
                D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
                HR(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&mem_display)));
                if (mem_display_srv == ~0u) mem_display_srv = srv_cpu.alloc();
                dev->CreateShaderResourceView(mem_display.Get(), nullptr, srv_cpu.at(mem_display_srv));
            } else {
                D3D12_RESOURCE_BARRIER br{}; br.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                br.Transition = {mem_display.Get(), 0, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST};
                cl->ResourceBarrier(1, &br);
            }
            D3D12_RESOURCE_DESC rd = mem_display->GetDesc();
            D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp; UINT rows; UINT64 rs, total;
            dev->GetCopyableFootprints(&rd, 0, 1, 0, &fp, &rows, &rs, &total);
            Alloc a = upload_alloc(total, 512);
            for (UINT r = 0; r < rows; r++) memcpy(a.cpu + fp.Offset + size_t(r) * fp.Footprint.RowPitch, dt.sub[0].data() + size_t(r) * dt.row_pitch[0], dt.row_pitch[0]);
            D3D12_TEXTURE_COPY_LOCATION dst{mem_display.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; dst.SubresourceIndex = 0;
            D3D12_TEXTURE_COPY_LOCATION src{upload.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}; src.PlacedFootprint = fp; src.PlacedFootprint.Offset += a.offset;
            cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
            D3D12_RESOURCE_BARRIER br{}; br.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            br.Transition = {mem_display.Get(), 0, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE};
            cl->ResourceBarrier(1, &br);
            srv = mem_display_srv;
        }
    }
    // resize the swap chain with the window
    uint32_t ww, wh;
    window_size(ww, wh);
    if (ww != win_w || wh != win_h) {
        end_frame();
        wait_gpu();
        ts_read_slot(frame, true);   // PC harness
        for (auto& b : backbuf) b.Reset();
        HR(swap->ResizeBuffers(FRAMES, ww, wh, DXGI_FORMAT_B8G8R8A8_UNORM, tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0));
        for (int i = 0; i < FRAMES; i++) { HR(swap->GetBuffer(i, IID_PPV_ARGS(&backbuf[i]))); dev->CreateRenderTargetView(backbuf[i].Get(), nullptr, rtv_heap.at(bb_rtv[i])); }
        win_w = ww; win_h = wh;
        HR(alloc[frame]->Reset());
        upload_pos = 0; srv_pos = 0; srv_gen++;
        list_open = false;
        begin_list();
        if (srv != ~0u && it != surfaces.end()) barrier(it->second.res.Get(), it->second.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    }
    uint32_t bbi = swap->GetCurrentBackBufferIndex();
    D3D12_RESOURCE_STATES st = D3D12_RESOURCE_STATE_PRESENT;
    barrier(backbuf[bbi].Get(), st, D3D12_RESOURCE_STATE_RENDER_TARGET);
    present_surface(backbuf[bbi].Get(), bbi, srv, sw, sh_);
    {
        const uint64_t t0 = rsx_ticks();
        draw_overlay();   // PC overlay: button icons, the controls screen
        static const double tick_ms = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1000.0 / double(f.QuadPart); }();
        platform::overlay::frame_timing(double(rsx_ticks() - t0) * tick_ms);   // (test aid GOWC_FRAMETIME)
    }
    static const uint64_t shot_every = [] { const char* e = std::getenv("GOWC_SHOT_EVERY"); return e ? strtoull(e, nullptr, 10) : 0ull; }();
    uint64_t fn = g.flip_count.load() + 1;
    bool shot = (shot_at && fn >= shot_at && fn < shot_at + shot_n) || (shot_every && fn % shot_every == 0) || (g_drawlog_frame && fn == g_drawlog_frame) || ups::cut_shot(fn - 1);   // (test aid GOWC_UPS_CUTTEST)
    // (test aid GOWC_SHOT_MS=n: a shot every n ms of wall time, named shot_t<ms>_<frame>, to compare frame rates)
    static const uint64_t shot_ms = [] { const char* e = std::getenv("GOWC_SHOT_MS"); return e ? strtoull(e, nullptr, 10) : 0ull; }();
    char shot_tag[32] = "shot";
    if (shot_ms) {
        static const ULONGLONG t0 = GetTickCount64();
        static uint64_t slot = 0;
        const uint64_t ms = GetTickCount64() - t0;
        if (ms / shot_ms > slot) { slot = ms / shot_ms; shot = true; snprintf(shot_tag, sizeof shot_tag, "shot_t%llu", (unsigned long long)(slot * shot_ms)); }
    }
    // (test aid GOWC_SHOT_FILE=<file>: while that file exists, a shot every 100 ms, named shot_f<frame>)
    static const char* shot_file = [] { const char* e = std::getenv("GOWC_SHOT_FILE"); return e && *e ? e : nullptr; }();
    if (shot_file && !shot) {
        static ULONGLONG last = 0;
        static bool on = false;
        const ULONGLONG now = GetTickCount64();
        if (fn % 10 == 0) on = GetFileAttributesA(shot_file) != INVALID_FILE_ATTRIBUTES;
        if (on && now - last >= 100) { last = now; shot = true; snprintf(shot_tag, sizeof shot_tag, "shot_f%llu", (unsigned long long)fn); }
    }
    if (shot) {
        barrier(backbuf[bbi].Get(), st, D3D12_RESOURCE_STATE_COPY_SOURCE); save_shot(backbuf[bbi].Get(), shot_tag);
        if (std::getenv("GOWC_SHOT_SURF"))   // every 32-bit color render target, for pipeline debugging
            for (auto& [k, sf] : surfaces) {
                if ((sf.depth && sf.fmt != DXGI_FORMAT_D24_UNORM_S8_UINT) || (!sf.depth && sf.fmt != DXGI_FORMAT_B8G8R8A8_UNORM && sf.fmt != DXGI_FORMAT_R8G8B8A8_UNORM)) continue;
                barrier(sf.res.Get(), sf.state, D3D12_RESOURCE_STATE_COPY_SOURCE);
                char tag[32]; snprintf(tag, sizeof tag, "surf_%08x_%s", sf.addr, sf.depth ? "z" : "c"); gowc::log("[surf] %08x %ux%u fmt %u last draw %llu fp %016llx\n", sf.addr, sf.w, sf.h, sf.rsx_fmt, (unsigned long long)sf.last_write, (unsigned long long)sf.last_fp);
                save_shot(sf.res.Get(), tag);
                if (sf.depth) { snprintf(tag, sizeof tag, "surf_%08x_s", sf.addr); save_shot(sf.res.Get(), tag, 1); }
            }
    }
    std::string hp;
    if (gowc::harness::shot_wanted(hp)) {   // PC harness: screenshot command
        barrier(backbuf[bbi].Get(), st, D3D12_RESOURCE_STATE_COPY_SOURCE);
        uint32_t hw = 0, hh = 0;
        const bool shot_ok = save_shot_path(backbuf[bbi].Get(), hp.c_str(), 0, &hw, &hh);
        gowc::harness::shot_done(shot_ok, hw, hh);
    }
    rec_frame(backbuf[bbi].Get(), st, fn);   // (PC test aid GOWC_RECORD)
    barrier(backbuf[bbi].Get(), st, D3D12_RESOURCE_STATE_PRESENT);
    end_frame();
    // PC VSync: on, the frame waits for the monitor's refresh (Present blocks only when frames queue up); off, it
    // is shown at once (in borderless fullscreen it may tear; a window's compositor still shows whole frames)
    const bool vsync = platform::settings::get(platform::settings::kVSync) != 0;
    HRESULT hr = vsync ? swap->Present(1, 0) : swap->Present(0, tearing ? DXGI_PRESENT_ALLOW_TEARING : 0);
    if (FAILED(hr)) { gowc::log("[d3d12] Present failed %08lx\n", (unsigned long)hr); die(); }
    mv_bound = false;
    next_frame();
    ups::next_frame(frame_serial, win_w, win_h, db.width, db.height, g.display_aspect.load() * platform::wide::factor(), g.flip_count.load() + 1);   // PC: DLSS / FSR (k6: + the frame's number)
    frame_start = draw_serial;
    collect_graveyard();
}

}  // namespace

// The window must exist (platform::window::create); without a Direct3D 12 device the null backend is used.
Backend* create_d3d12_backend() {
    if (!platform::window::create(1280, 720)) {
        gowc::log("[d3d12] no window: null backend\n");
        return create_null_backend();
    }
    auto* b = new D3D12Backend;
    if (b->ok) return b;
    gowc::log("[d3d12] Direct3D 12 unavailable: null backend\n");
    return create_null_backend();   // (the half-initialized backend is leaked on purpose: COM objects may be in use)
}

}  // namespace gowc::rsx
#else
#include "gowc/arena.h"
#include "platform/rsx/rsx.h"
namespace gowc::rsx {
Backend* create_d3d12_backend() {
    return create_vulkan_backend();
}
}  // namespace gowc::rsx
#endif
