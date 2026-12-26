// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): DLSS / FSR upscaling, see upscale.h.
//
// DLSS: NVIDIA's NGX library through tools/ngx_shim (gowc_ngx.dll, ngx_shim_api.h): the library is MSVC-only.
// FSR: AMD's FidelityFX API (third_party/fsr, SDK 2.4.0): the loader DLL, functions taken with GetProcAddress.
// Both are loaded at run time: without the DLLs (or on a GPU that cannot run them) the option is not offered.
#ifdef _WIN32
#define WIDL_EXPLICIT_AGGREGATE_RETURNS
#include <windows.h>
#include <d3d12.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "gowc/arena.h"
#include "platform/data_dir.h"
#include "platform/rsx/ngx_shim_api.h"
#include "platform/rsx/upscale.h"
#include "platform/settings.h"

// FidelityFX API headers (official SDK headers, unchanged; ffx_upscale.h reaches ffx_api.h through
// third_party/api/include, see third_party/README.md)
#include "../../../third_party/fsr/include/ffx_api.h"
#include "../../../third_party/fsr/include/ffx_upscale.h"
#include "../../../third_party/fsr/include/dx12/ffx_api_dx12.h"

using Microsoft::WRL::ComPtr;

namespace gowc::rsx::ups {
namespace {

namespace st = gowc::platform::settings;

constexpr uint32_t kRingSlots = 4;                 // constant snapshots: written in frame f, read in f + 1, rewritten in f + 4
constexpr uint64_t kRingBytes = 16ull << 20;       // per slot (about 2000 snapshots of the 468 vertex constants)
constexpr uint32_t kDescPerFrame = 16;
constexpr int kNative = 0, kScene = 1, kPost = 2;

std::atomic<bool> g_avail[3] = {{true}, {false}, {false}};

uint32_t scaled(uint32_t n, float s) { return std::max(1u, uint32_t(std::ceil(double(n) * s - 0.01))); }

struct Ngx {
    HMODULE dll = nullptr;
    gowc_ngx_init_fn init = nullptr;
    gowc_ngx_render_size_fn render_size = nullptr;
    gowc_ngx_create_fn create = nullptr;
    gowc_ngx_evaluate_fn evaluate = nullptr;
    gowc_ngx_release_fn release = nullptr;
    gowc_ngx_shutdown_fn shutdown = nullptr;
    gowc_ngx_set_preset_fn set_preset = nullptr;   // (PC test feature; null with an older gowc_ngx.dll)
    bool ready = false, feature = false;
    uint32_t rw = 0, rh = 0, ow = 0, oh = 0;
    int q = -1;
    int model = -1;   // (PC test feature) settings DLSSModel the feature was made with
};

struct Ffx {
    HMODULE dll = nullptr;
    PfnFfxCreateContext create = nullptr;
    PfnFfxDestroyContext destroy = nullptr;
    PfnFfxDispatch dispatch = nullptr;
    ffxContext ctx = nullptr;
    uint32_t rw = 0, rh = 0, ow = 0, oh = 0;
};

struct Target {
    ComPtr<ID3D12Resource> res;
    D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
    uint32_t w = 0, h = 0;
};

// (PC) the frames' cameras: written by the game thread (camera / flip_written), read by the RSX thread at the
// upscale. tag: the flips written before the camera was reported = the number of the frame it is drawn in.
struct Cam {
    uint64_t tag = ~0ull;
    float pos[3] = {}, fwd[3] = {}, tan = 0, area = 0;
    float tan_y = 0, zn = 0, zf = 0;   // (FSR's camera values; 0 when the view gave none)
};
constexpr uint32_t kCamSlots = 16;
std::mutex g_cam_mx;
Cam g_cams[kCamSlots];
std::atomic<uint64_t> g_flips_written{0};
int g_cam_log = 0;   // test aid GOWC_UPS_CAMLOG: 1 the RSX side's check per upscaled frame, 2 also every report

struct State {
    ID3D12Device* dev = nullptr;
    WaitIdle wait_idle = nullptr;
    void* wait_ctx = nullptr;
    std::wstring exe_dir;
    Ngx ngx;
    Ffx ffx;
    bool broken[3] = {};
    // configuration (next_frame)
    int which = 0, mode = 0, sharp = 0;
    float P = 1, r = 1;
    uint32_t gen = 0, disp_w = 1280, disp_h = 720;
    bool on = false;
    int phase = kNative;
    bool seen = false, reset_next = true;
    uint32_t scene_depth = 0;
    uint64_t frame = 0;
    // jitter (render pixels: + right, + down) and the render size it is meant for
    uint32_t jidx = 0;
    float jx = 0, jy = 0;
    uint32_t rw_exp = 1280, rh_exp = 720;
    // the jitter as given to DLSS / FSR: the scene's own offset (moved jx right, jy down), as in the SDKs' samples;
    // checked in game (GOWC_UPS_JFLIP, GOW1 athn01b, DLSS Performance, still picture): the other sign makes the
    // picture wobble (frame-to-frame change 1..6 grey levels against 0.2..0.5)
    float jsign[2] = {1, 1};
    uint32_t jflip = 0;
    // vertex constant snapshots and the draws' keys (this frame's and last frame's)
    ComPtr<ID3D12Resource> ring;
    uint8_t* ring_ptr = nullptr;
    uint64_t ring_pos = 0;
    uint32_t ring_slot = 0;
    bool ring_full_logged = false;
    std::unordered_map<uint64_t, uint64_t> keys[2];
    int cur = 0;
    std::unordered_map<uint64_t, uint32_t> occ;
    uint32_t mv_draws = 0, mv_matched = 0;
    // motion-vector target (scene draws' fifth render target)
    Target mv;
    uint32_t mv_slot = 0;              // its RTV (0 / 5: another slot each time it is made, so the renderer binds it anew)
    uint64_t mv_cleared = ~0ull;
    uint32_t mv_dw = 0, mv_dh = 0;
    bool mv_valid = false;
    // the upscaler's inputs (render size) and output
    Target in_color, in_depth, in_mv, in_react, out;
    ComPtr<ID3D12DescriptorHeap> rtv_heap, srv_heap;
    uint32_t rtv_inc = 0, srv_inc = 0;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3DBlob> vs, ps_prep, ps_comp, ps_depth;
    ComPtr<ID3D12PipelineState> prep_pso;
    std::unordered_map<uint32_t, ComPtr<ID3D12PipelineState>> comp_pso, depth_pso;
    std::vector<std::pair<uint64_t, ComPtr<ID3D12Resource>>> grave;
    LARGE_INTEGER t_last{};
    float frame_ms = 16.7f;
    bool log_stats = false;
    uint64_t stat_frames = 0, stat_resets = 0;
    // (GOWC_UPS_LOG) the GPU time of prepare + DLSS / FSR + composite: timestamps per ring slot, read 3 frames later
    ComPtr<ID3D12QueryHeap> qheap;
    ComPtr<ID3D12Resource> qbuf;
    const uint64_t* qptr = nullptr;
    uint64_t ts_freq = 0, q_frame[kRingSlots] = {};
    double gpu_ms = 0;
    uint32_t gpu_n = 0;
    // (PC) texture mip bias of the jittered scene draws (log2(r / P); GOWC_UPS_MIPBIAS)
    float mip_bias = 0, mip_extra = 0;
    uint64_t stat_tex = 0, stat_tex_mip = 0;   // (GOWC_UPS_LOG) jittered draws' game textures, those with mipmaps
    bool mip_off = false;
    // (PC) camera cuts: the number of the frame being drawn, the last upscaled frame's camera and its number,
    // the camera's usual step (a running mean of its moves that were not cuts); a cut: the view turned more than
    // cut_deg, or moved more than max(cut_dist, cut_mult x the usual step), or its field of view changed by cut_fov x
    uint64_t flips = 0, cam_prev_flip = ~0ull;
    Cam cam_prev;
    float cam_step = 0;
    float cut_deg = 30, cut_dist = 120, cut_mult = 8, cut_fov = 1.25f;
    // (PC) DLSS's sharpening: variant (0: k5's), the noise left alone (grey levels), strength; test aid
    // GOWC_UPS_SHARP="variant,levels,strength"
    float sharp_v[3] = {1, 1, 1};
    float scene_ofs[2] = {0, 0};   // (k6) the scene's jitter offset this frame (render pixels, right / down)
    int64_t cam_ofs = 0;   // (test aid GOWC_UPS_CAMOFS: the camera of frame n + ofs used for frame n)
    // (test aid GOWC_UPS_CUTTEST=n: shots of the n frames from each camera cut on; -n: the same without the reset, as
    //)
    int cut_test = 0;
    uint64_t shot_from = ~0ull, shot_to = 0;
    uint64_t stat_cuts = 0, stat_nocam = 0;
};
State S;

void logw(const char* tag, const wchar_t* m) {
    char b[512];
    WideCharToMultiByte(CP_UTF8, 0, m ? m : L"", -1, b, sizeof b, nullptr, nullptr);
    gowc::log("%s %s\n", tag, b);
}
void ngx_log_cb(const char* line) { gowc::log("%s%s", line, (line && *line && line[strlen(line) - 1] == '\n') ? "" : "\n"); }
void ffx_msg_cb(uint32_t type, const wchar_t* m) { logw(type == FFX_API_MESSAGE_TYPE_ERROR ? "[fsr] error:" : "[fsr]", m); }

const char* kNames[3] = {"Off", "DLSS", "FSR"};
const char* kModes[5] = {"Native", "Quality", "Balanced", "Performance", "UltraPerformance"};
constexpr float kFsrRatio[5] = {1.0f, 1.5f, 1.7f, 2.0f, 3.0f};

float halton(uint32_t i, uint32_t b) {
    float f = 1, r = 0;
    while (i) { f /= float(b); r += f * float(i % b); i /= b; }
    return r;
}

void bury(ComPtr<ID3D12Resource>& r) {
    if (r) S.grave.emplace_back(S.frame + kRingSlots + 1, std::move(r));
    r.Reset();
}

void barrier(ID3D12GraphicsCommandList* cl, ID3D12Resource* r, D3D12_RESOURCE_STATES& cur, D3D12_RESOURCE_STATES to) {
    if (cur == to) return;
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, cur, to};
    cl->ResourceBarrier(1, &b);
    cur = to;
}

D3D12_CPU_DESCRIPTOR_HANDLE rtv_at(uint32_t i) { return {S.rtv_heap->GetCPUDescriptorHandleForHeapStart().ptr + SIZE_T(i) * S.rtv_inc}; }
D3D12_CPU_DESCRIPTOR_HANDLE srv_cpu(uint32_t i) { return {S.srv_heap->GetCPUDescriptorHandleForHeapStart().ptr + SIZE_T(i) * S.srv_inc}; }
D3D12_GPU_DESCRIPTOR_HANDLE srv_gpu(uint32_t i) { return {S.srv_heap->GetGPUDescriptorHandleForHeapStart().ptr + UINT64(i) * S.srv_inc}; }

// (re)makes a render-size / output-size texture; rtv: its slot in the own RTV heap (~0u: none)
bool make_target(Target& t, uint32_t w, uint32_t h, DXGI_FORMAT f, bool uav, uint32_t rtv) {
    if (t.res && t.w == w && t.h == h) return false;
    bury(t.res);
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = w; d.Height = h; d.DepthOrArraySize = 1; d.MipLevels = 1;
    d.SampleDesc.Count = 1; d.Format = f;
    d.Flags = uav ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
    t.state = uav ? D3D12_RESOURCE_STATE_UNORDERED_ACCESS : D3D12_RESOURCE_STATE_RENDER_TARGET;
    D3D12_CLEAR_VALUE cv{};
    cv.Format = f;
    if (FAILED(S.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, t.state, uav ? nullptr : &cv, IID_PPV_ARGS(&t.res)))) {
        gowc::log("[ups] could not make a %ux%u target\n", w, h);
        t.res.Reset();
        t.w = t.h = 0;
        return true;
    }
    t.w = w; t.h = h;
    if (rtv != ~0u) S.dev->CreateRenderTargetView(t.res.Get(), nullptr, rtv_at(rtv));
    return true;
}

void srv(uint32_t slot, ID3D12Resource* r, DXGI_FORMAT f) {
    D3D12_SHADER_RESOURCE_VIEW_DESC d{};
    d.Format = f; d.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D; d.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    d.Texture2D.MipLevels = 1;
    S.dev->CreateShaderResourceView(r, &d, srv_cpu(slot));
}

// ---------------------------------------------------------------- own passes (prepare, composite, depth)
const char* kPassHlsl = R"(
cbuffer K : register(b0) { float4 k0; float4 k1; float4 k2; };
Texture2D<float4> t0 : register(t0);
Texture2D<float4> t1 : register(t1);
Texture2D<float4> t2 : register(t2);
float4 vs(uint id : SV_VertexID) : SV_Position { float2 u = float2((id << 1) & 2, id & 2); return float4(u * float2(2, -2) + float2(-1, 1), 0, 1); }
// the resolved picture, its depth and the motion vectors (scene draws' fifth target, at the antialiased size: the
// first sample that holds a vector) as the upscaler's inputs. k0.xy: the motion target's drawn size, k0.z: 1 when it
// holds this frame's vectors; k1.xy: the render size
struct Prep { float4 c : SV_Target0; float d : SV_Target1; float2 mv : SV_Target2; float r : SV_Target3; };
Prep ps_prep(float4 p : SV_Position) {
    int2 c = int2(p.xy);
    Prep o;
    o.c = t0.Load(int3(c, 0));   // (k6: with its alpha, for the composite)
    o.d = t1.Load(int3(c, 0)).r;
    o.mv = float2(0, 0);
    o.r = 0;
    if (k0.z > 0.5) {
        float2 s = k0.xy / k1.xy;
        int2 lim = int2(k0.xy) - 1;
        int2 m0 = min(int2(float2(c) * s), lim);
        int2 m1 = min(max(m0, int2(float2(c + 1) * s) - 1), lim);
        float4 a = t2.Load(int3(m0, 0)), b = t2.Load(int3(m1.x, m0.y, 0));
        float4 v = a.w > 0.5 ? a : b;
        if (v.w > 0.5) o.mv = v.xy * float2(0.5 * k1.x, -0.5 * k1.y);   // clip-space delta -> pixels (y down)
        o.r = saturate(max(a.z, b.z));
    }
    return o;
}
// (PC) the picture's alpha: the upscalers give colors only, but the games keep masks there (GOW2's character
// shadows darken the target by 1 - its alpha, after the resolve): from the render-size picture (t2), bilinear, where
// the jittered scene had this pixel. k0.xy: the scene's offset (render pixels, right / down), k0.zw: the render size
float alpha_at(float2 p) {
    float2 q = p * k2.zw + k0.xy - 0.5;
    float2 f = q - floor(q);
    int2 i = int2(floor(q)), hi = int2(k0.zw) - 1;
    int2 a = clamp(i, int2(0, 0), hi), b = clamp(i + 1, int2(0, 0), hi);
    float a0 = lerp(t2.Load(int3(a.x, a.y, 0)).a, t2.Load(int3(b.x, a.y, 0)).a, f.x);
    float a1 = lerp(t2.Load(int3(a.x, b.y, 0)).a, t2.Load(int3(b.x, b.y, 0)).a, f.x);
    return lerp(a0, a1, f.y);
}
// the upscaled picture into the game's target; k1.x: sharpening 0..1 (on DLSS's picture), k2.xy: the picture's last
// pixel. The sharpening (k6): the pixel moves away from its 4 neighbours' mean by g x the difference, g contrast
// adaptive (less next to strong contrast); differences of up to k1.z (one grey level) are left alone and the result
// stays within the 5 pixels' range, so DLSS's frame-to-frame noise is not amplified (k5's pass, k1.y = 0, made still
// parts flicker 2.8 x as much as without sharpening)
float4 ps_comp(float4 p : SV_Position) : SV_Target {
    int2 c = int2(p.xy);
    float3 m = t0.Load(int3(c, 0)).rgb;
    float al = alpha_at(p.xy);
    if (k1.x <= 0.0) return float4(m, al);
    int2 hi = int2(k2.xy);
    float3 n = t0.Load(int3(c.x, max(c.y - 1, 0), 0)).rgb, s = t0.Load(int3(c.x, min(c.y + 1, hi.y), 0)).rgb;
    float3 w = t0.Load(int3(max(c.x - 1, 0), c.y, 0)).rgb, e = t0.Load(int3(min(c.x + 1, hi.x), c.y, 0)).rgb;
    float3 mn = min(m, min(min(n, s), min(w, e))), mx = max(m, max(max(n, s), max(w, e)));
    float3 amp = sqrt(saturate(min(mn, 1.0 - mx) / max(mx, 1e-4)));
    float3 wt = -amp / lerp(8.0, 5.0, k1.x);
    if (k1.y < 0.5) return float4(saturate((m + (n + s + w + e) * wt) / (1.0 + 4.0 * wt)), al);   // (k5)
    float3 hp = m - (n + s + w + e) * 0.25;
    float3 g = -4.0 * wt / (1.0 + 4.0 * wt) * k1.w;
    float3 hc = sign(hp) * max(abs(hp) - k1.z, 0.0);
    return float4(clamp(m + hc * g, mn, mx), al);
}
// the render-size depth, nearest, into the game's depth target at the output size; k2.zw: render / output size
float ps_depth(float4 p : SV_Position) : SV_Depth { return t1.Load(int3(int2(p.xy * k2.zw), 0)).r; }
)";

bool make_passes() {
    ComPtr<ID3DBlob> err;
    auto comp = [&](const char* entry, const char* target, ComPtr<ID3DBlob>& out) {
        if (SUCCEEDED(D3DCompile(kPassHlsl, strlen(kPassHlsl), "ups", nullptr, nullptr, entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &out, &err))) return true;
        gowc::log("[ups] pass shader %s: %s\n", entry, err ? static_cast<const char*>(err->GetBufferPointer()) : "?");
        return false;
    };
    if (!comp("vs", "vs_5_0", S.vs) || !comp("ps_prep", "ps_5_0", S.ps_prep) || !comp("ps_comp", "ps_5_0", S.ps_comp) || !comp("ps_depth", "ps_5_0", S.ps_depth))
        return false;
    D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 3, 0, 0, 0};
    D3D12_ROOT_PARAMETER p[2]{};
    p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS; p[0].Constants = {0, 0, 12};
    p[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    p[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p[1].DescriptorTable = {1, &range};
    p[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    D3D12_ROOT_SIGNATURE_DESC rd{2, p, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_NONE};
    ComPtr<ID3DBlob> blob;
    if (FAILED(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err)) ||
        FAILED(S.dev->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&S.root))))
        return false;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
    d.pRootSignature = S.root.Get();
    d.VS = {S.vs->GetBufferPointer(), S.vs->GetBufferSize()};
    d.PS = {S.ps_prep->GetBufferPointer(), S.ps_prep->GetBufferSize()};
    for (int i = 0; i < 4; ++i) d.BlendState.RenderTarget[i].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    d.SampleMask = ~0u;
    d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    d.NumRenderTargets = 4;
    d.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM; d.RTVFormats[1] = DXGI_FORMAT_R32_FLOAT;
    d.RTVFormats[2] = DXGI_FORMAT_R16G16_FLOAT; d.RTVFormats[3] = DXGI_FORMAT_R8_UNORM;
    d.SampleDesc.Count = 1;
    return SUCCEEDED(S.dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&S.prep_pso)));
}

ID3D12PipelineState* comp_pso(uint32_t fmt) {
    auto& p = S.comp_pso[fmt];
    if (p) return p.Get();
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
    d.pRootSignature = S.root.Get();
    d.VS = {S.vs->GetBufferPointer(), S.vs->GetBufferSize()};
    d.PS = {S.ps_comp->GetBufferPointer(), S.ps_comp->GetBufferSize()};
    d.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    d.SampleMask = ~0u;
    d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    d.NumRenderTargets = 1; d.RTVFormats[0] = DXGI_FORMAT(fmt); d.SampleDesc.Count = 1;
    if (FAILED(S.dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&p)))) { gowc::log("[ups] composite PSO (format %u) failed\n", fmt); return nullptr; }
    return p.Get();
}

ID3D12PipelineState* depth_pso(uint32_t fmt) {
    auto& p = S.depth_pso[fmt];
    if (p) return p.Get();
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
    d.pRootSignature = S.root.Get();
    d.VS = {S.vs->GetBufferPointer(), S.vs->GetBufferSize()};
    d.PS = {S.ps_depth->GetBufferPointer(), S.ps_depth->GetBufferSize()};
    d.SampleMask = ~0u;
    d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    d.RasterizerState.DepthClipEnable = FALSE;
    d.DepthStencilState.DepthEnable = TRUE;
    d.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    d.NumRenderTargets = 0; d.DSVFormat = DXGI_FORMAT(fmt); d.SampleDesc.Count = 1;
    if (FAILED(S.dev->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&p)))) { gowc::log("[ups] depth PSO (format %u) failed\n", fmt); return nullptr; }
    return p.Get();
}

void fullscreen(ID3D12GraphicsCommandList* cl, uint32_t w, uint32_t h) {
    D3D12_VIEWPORT vp{0, 0, float(w), float(h), 0, 1};
    D3D12_RECT sc{0, 0, LONG(w), LONG(h)};
    cl->RSSetViewports(1, &vp);
    cl->RSSetScissorRects(1, &sc);
    cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    cl->DrawInstanced(3, 1, 0, 0);
}

// ---------------------------------------------------------------- the upscalers
void release_features() {
    if (!S.ngx.feature && !S.ffx.ctx) return;
    if (S.wait_idle) S.wait_idle(S.wait_ctx);
    if (S.ngx.feature && S.ngx.release) S.ngx.release();
    S.ngx.feature = false;
    S.ngx.q = -1;
    S.ngx.model = -1;
    if (S.ffx.ctx && S.ffx.destroy) S.ffx.destroy(&S.ffx.ctx, nullptr);
    S.ffx.ctx = nullptr;
}

void fail(int which, const char* why) {
    if (S.broken[which]) return;
    S.broken[which] = true;
    g_avail[which] = false;
    gowc::log("[ups] %s turned off for this run: %s\n", kNames[which], why);
}

void load_ngx() {
    std::wstring p = S.exe_dir + L"\\gowc_ngx.dll";
    if (GetFileAttributesW((S.exe_dir + L"\\nvngx_dlss.dll").c_str()) == INVALID_FILE_ATTRIBUTES) {
        gowc::log("[ups] DLSS: nvngx_dlss.dll is not beside the exe\n");
        return;
    }
    S.ngx.dll = LoadLibraryW(p.c_str());
    if (!S.ngx.dll) { gowc::log("[ups] DLSS: gowc_ngx.dll not loaded (error %lu)\n", GetLastError()); return; }
    auto ver = reinterpret_cast<gowc_ngx_version_fn>(GetProcAddress(S.ngx.dll, "gowc_ngx_version"));
    S.ngx.init = reinterpret_cast<gowc_ngx_init_fn>(GetProcAddress(S.ngx.dll, "gowc_ngx_init"));
    S.ngx.render_size = reinterpret_cast<gowc_ngx_render_size_fn>(GetProcAddress(S.ngx.dll, "gowc_ngx_render_size"));
    S.ngx.create = reinterpret_cast<gowc_ngx_create_fn>(GetProcAddress(S.ngx.dll, "gowc_ngx_create"));
    S.ngx.evaluate = reinterpret_cast<gowc_ngx_evaluate_fn>(GetProcAddress(S.ngx.dll, "gowc_ngx_evaluate"));
    S.ngx.release = reinterpret_cast<gowc_ngx_release_fn>(GetProcAddress(S.ngx.dll, "gowc_ngx_release"));
    S.ngx.shutdown = reinterpret_cast<gowc_ngx_shutdown_fn>(GetProcAddress(S.ngx.dll, "gowc_ngx_shutdown"));
    S.ngx.set_preset = reinterpret_cast<gowc_ngx_set_preset_fn>(GetProcAddress(S.ngx.dll, "gowc_ngx_set_preset"));
    if (!S.ngx.set_preset) gowc::log("[ups] DLSS: this gowc_ngx.dll cannot pick the DLSS model (Auto only)\n");
    if (!ver || ver() != GOWC_NGX_API_VERSION || !S.ngx.init || !S.ngx.render_size || !S.ngx.create || !S.ngx.evaluate || !S.ngx.release) {
        gowc::log("[ups] DLSS: gowc_ngx.dll is not the expected version\n");
        return;
    }
    std::wstring data = (data_dir::path() / L"cache" / L"ngx").wstring();
    std::error_code ec;
    std::filesystem::create_directories(data, ec);
    if (!S.ngx.init(S.dev, S.exe_dir.c_str(), data.c_str(), ngx_log_cb)) return;   // (the reason is logged by the shim)
    S.ngx.ready = true;
    g_avail[kDLSS] = true;
}

void load_ffx() {
    std::wstring p = S.exe_dir + L"\\amd_fidelityfx_loader_dx12.dll";
    if (GetFileAttributesW((S.exe_dir + L"\\amd_fidelityfx_upscaler_dx12.dll").c_str()) == INVALID_FILE_ATTRIBUTES) {
        gowc::log("[ups] FSR: amd_fidelityfx_upscaler_dx12.dll is not beside the exe\n");
        return;
    }
    S.ffx.dll = LoadLibraryW(p.c_str());
    if (!S.ffx.dll) { gowc::log("[ups] FSR: amd_fidelityfx_loader_dx12.dll not loaded (error %lu)\n", GetLastError()); return; }
    // (the documented loading: the API's five entry points by name; see ffx_api_loader.h)
    S.ffx.create = reinterpret_cast<PfnFfxCreateContext>(GetProcAddress(S.ffx.dll, "ffxCreateContext"));
    S.ffx.destroy = reinterpret_cast<PfnFfxDestroyContext>(GetProcAddress(S.ffx.dll, "ffxDestroyContext"));
    S.ffx.dispatch = reinterpret_cast<PfnFfxDispatch>(GetProcAddress(S.ffx.dll, "ffxDispatch"));
    if (!S.ffx.create || !S.ffx.destroy || !S.ffx.dispatch) { gowc::log("[ups] FSR: the loader lacks the API functions\n"); return; }
    g_avail[kFSR] = true;
    gowc::log("[ups] FSR available\n");
}

bool ensure_dlss(ID3D12GraphicsCommandList* cl, uint32_t rw, uint32_t rh, uint32_t ow, uint32_t oh) {
    Ngx& n = S.ngx;
    // (PC test feature) the model (settings DLSSModel: Auto, K, M, L) as NGX render presets 0, 11, 13, 12; a change
    // makes the feature again, as a mode change does
    static const unsigned kPreset[4] = {0, 11, 13, 12};
    static const char* const kModelNames[4] = {"Auto", "DLSS 4 (preset K)", "DLSS 4.5 (preset M)", "DLSS 4.5 (preset L)"};
    const int model = n.set_preset ? std::clamp(st::get(st::kDlssModel), 0, 3) : 0;
    if (n.feature && n.rw == rw && n.rh == rh && n.ow == ow && n.oh == oh && n.q == S.mode && n.model == model) return true;
    release_features();
    if (n.set_preset) n.set_preset(int(kPreset[model]));
    // (DLSS: display-referred colors, depth 0 near .. 1 far, vectors at the render size without the jitter)
    if (!n.create(cl, rw, rh, ow, oh, S.mode, GOWC_NGX_AUTO_EXPOSURE)) { fail(kDLSS, "the DLSS feature could not be made"); return false; }
    n.feature = true; n.rw = rw; n.rh = rh; n.ow = ow; n.oh = oh; n.q = S.mode; n.model = model;
    S.reset_next = true;
    gowc::log("[ups] DLSS %s, model %s: %ux%u -> %ux%u\n", kModes[S.mode], kModelNames[model], rw, rh, ow, oh);
    return false;   // (the feature's own setup work is in this command list: evaluated from the next frame on)
}

bool ensure_fsr(uint32_t rw, uint32_t rh, uint32_t ow, uint32_t oh) {
    Ffx& f = S.ffx;
    if (f.ctx && f.rw == rw && f.rh == rh && f.ow == ow && f.oh == oh) return true;
    release_features();
    ffxCreateBackendDX12Desc be{};
    be.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12;
    be.device = S.dev;
    ffxCreateContextDescUpscale cd{};
    cd.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE;
    cd.header.pNext = &be.header;
    cd.flags = FFX_UPSCALE_ENABLE_NON_LINEAR_COLORSPACE;
    cd.maxRenderSize = {rw, rh};
    cd.maxUpscaleSize = {ow, oh};
    cd.fpMessage = ffx_msg_cb;
    const ffxReturnCode_t rc = f.create(&f.ctx, &cd.header, nullptr);
    if (rc != FFX_API_RETURN_OK || !f.ctx) {
        f.ctx = nullptr;
        char why[64]; snprintf(why, sizeof why, "the FSR context could not be made (%u)", unsigned(rc));
        fail(kFSR, why);
        return false;
    }
    f.rw = rw; f.rh = rh; f.ow = ow; f.oh = oh;
    S.reset_next = true;
    gowc::log("[ups] FSR %s: %ux%u -> %ux%u\n", kModes[S.mode], rw, rh, ow, oh);
    return true;
}

// a word replaced where it starts an identifier (the shader text's own names never end in it)
std::string replace_word(std::string s, const std::string& from, const std::string& to) {
    for (size_t at = s.find(from); at != std::string::npos; at = s.find(from, at)) {
        const char b = at ? s[at - 1] : ' ';
        if (std::isalnum(static_cast<unsigned char>(b)) || b == '_') { at += from.size(); continue; }
        s.replace(at, from.size(), to);
        at += to.size();
    }
    return s;
}
bool insert_before(std::string& s, const char* at, const std::string& text) {
    const size_t p = s.find(at);
    if (p == std::string::npos) return false;
    s.insert(p, text);
    return true;
}
bool insert_after(std::string& s, const char* at, const std::string& text) {
    const size_t p = s.find(at);
    if (p == std::string::npos) return false;
    s.insert(p + strlen(at), text);
    return true;
}
const char* const kV2PExtra = "    float4 mv_cur : TEXCOORD10;\n    float4 mv_prev : TEXCOORD11;\n";
const char* const kV2PAnchor = "    float3 clip0 : SV_ClipDistance0;";

}  // namespace

// ---------------------------------------------------------------- API
bool available(int which) { return which >= 0 && which < 3 && g_avail[which].load(); }

void init(ID3D12Device* dev, WaitIdle wait_idle, void* ctx, uint64_t timestamp_freq) {
    S.dev = dev;
    S.wait_idle = wait_idle;
    S.wait_ctx = ctx;
    wchar_t exe[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    S.exe_dir.assign(exe, n);
    S.exe_dir = S.exe_dir.substr(0, S.exe_dir.find_last_of(L"\\/"));
    S.log_stats = std::getenv("GOWC_UPS_LOG") != nullptr;
    if (const char* e = std::getenv("GOWC_UPS_JSIGN")) {   // test aid: the jitter's sign as given to DLSS / FSR ("x,y", +1 / -1)
        int a = -1, b = -1;
        if (sscanf(e, "%d,%d", &a, &b) == 2) { S.jsign[0] = a < 0 ? -1.f : 1.f; S.jsign[1] = b < 0 ? -1.f : 1.f; }
    }
    if (const char* e = std::getenv("GOWC_UPS_JFLIP")) S.jflip = uint32_t(std::atoi(e));   // test aid: both signs swapped every n frames
    // (test aids) GOWC_UPS_MIPBIAS=off|<n>; GOWC_UPS_CAMLOG=1|2; GOWC_UPS_CUT="deg,dist,mult,fov";
    // GOWC_UPS_CAMOFS=n; GOWC_UPS_CUTTEST=n; GOWC_UPS_SHARP="variant,levels,strength" (0,0,1: k5's sharpening)
    if (const char* e = std::getenv("GOWC_UPS_MIPBIAS")) {
        if (!strcmp(e, "off")) S.mip_off = true;
        else S.mip_extra = float(std::atof(e));
    }
    if (const char* e = std::getenv("GOWC_UPS_CAMLOG")) g_cam_log = std::atoi(e);
    if (const char* e = std::getenv("GOWC_UPS_CUT")) sscanf(e, "%f,%f,%f,%f", &S.cut_deg, &S.cut_dist, &S.cut_mult, &S.cut_fov);
    if (const char* e = std::getenv("GOWC_UPS_SHARP")) sscanf(e, "%f,%f,%f", &S.sharp_v[0], &S.sharp_v[1], &S.sharp_v[2]);
    if (const char* e = std::getenv("GOWC_UPS_CAMOFS")) S.cam_ofs = std::atoi(e);
    if (const char* e = std::getenv("GOWC_UPS_CUTTEST")) S.cut_test = std::atoi(e);
    // own descriptor heaps: RTVs 0 the motion target, 1-4 the inputs; shader-visible tables per frame
    D3D12_DESCRIPTOR_HEAP_DESC rh{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 8, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
    D3D12_DESCRIPTOR_HEAP_DESC sh{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, kDescPerFrame * kRingSlots, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0};
    if (FAILED(dev->CreateDescriptorHeap(&rh, IID_PPV_ARGS(&S.rtv_heap))) || FAILED(dev->CreateDescriptorHeap(&sh, IID_PPV_ARGS(&S.srv_heap))) || !make_passes()) {
        gowc::log("[ups] setup failed: no upscaling\n");
        return;
    }
    S.rtv_inc = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    S.srv_inc = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    for (uint32_t i = 0; i < kDescPerFrame * kRingSlots; ++i) srv(i, nullptr, DXGI_FORMAT_R8G8B8A8_UNORM);   // (null views)
    D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_UPLOAD};
    D3D12_RESOURCE_DESC bd{};
    bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; bd.Width = kRingBytes * kRingSlots; bd.Height = 1; bd.DepthOrArraySize = 1; bd.MipLevels = 1;
    bd.SampleDesc.Count = 1; bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&S.ring))) ||
        FAILED(S.ring->Map(0, nullptr, reinterpret_cast<void**>(&S.ring_ptr)))) {
        gowc::log("[ups] no constant snapshot buffer: no upscaling\n");
        return;
    }
    if (S.log_stats && timestamp_freq) {
        D3D12_QUERY_HEAP_DESC qd{D3D12_QUERY_HEAP_TYPE_TIMESTAMP, 2 * kRingSlots, 0};
        D3D12_HEAP_PROPERTIES rp{D3D12_HEAP_TYPE_READBACK};
        D3D12_RESOURCE_DESC qb = bd;
        qb.Width = 16 * kRingSlots;
        void* p = nullptr;
        if (SUCCEEDED(dev->CreateQueryHeap(&qd, IID_PPV_ARGS(&S.qheap))) &&
            SUCCEEDED(dev->CreateCommittedResource(&rp, D3D12_HEAP_FLAG_NONE, &qb, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&S.qbuf))) &&
            SUCCEEDED(S.qbuf->Map(0, nullptr, &p))) {
            S.qptr = static_cast<const uint64_t*>(p);
            S.ts_freq = timestamp_freq;
        }
    }
    load_ngx();
    load_ffx();
    QueryPerformanceCounter(&S.t_last);
    const int want = st::get(st::kUpscaler);
    gowc::log("[ups] ready: DLSS %s, FSR %s; setting %s %s, sharpness %d\n", available(kDLSS) ? "yes" : "no", available(kFSR) ? "yes" : "no",
              kNames[std::clamp(want, 0, 2)], kModes[std::clamp(st::get(st::kUpscaleMode), 0, 4)], st::get(st::kSharpness));
}

void next_frame(uint64_t frame, uint32_t win_w, uint32_t win_h, uint32_t disp_w, uint32_t disp_h, float aspect, uint64_t flips) {
    if (S.log_stats && S.on && S.phase != kNative) {
        ++S.stat_frames;
        if (S.stat_frames % 120 == 0) {
            gowc::log("[ups] frame %llu: %u scene draws with depth, %u matched last frame's, %llu resets in 120 frames (%llu at camera "
                      "cuts, %llu frames without a camera); upscaling %.3f ms GPU\n",
                      (unsigned long long)frame, S.mv_draws, S.mv_matched, (unsigned long long)S.stat_resets, (unsigned long long)S.stat_cuts,
                      (unsigned long long)S.stat_nocam, S.gpu_n ? S.gpu_ms / S.gpu_n : 0.0);
            if (S.stat_tex)
                gowc::log("[ups] mip bias %.3f: %llu of %llu texture uses of the jittered draws had mipmaps\n", S.mip_bias,
                          (unsigned long long)S.stat_tex_mip, (unsigned long long)S.stat_tex);
            S.stat_resets = 0; S.gpu_ms = 0; S.gpu_n = 0; S.stat_cuts = 0; S.stat_nocam = 0; S.stat_tex = S.stat_tex_mip = 0;
        }
    }
    S.flips = flips;
    if (S.qptr && frame >= 3) {   // (the renderer has waited for frame - 3)
        const uint32_t s = uint32_t((frame - 3) % kRingSlots);
        if (S.q_frame[s] == frame - 3 && S.qptr[2 * s + 1] > S.qptr[2 * s]) {
            S.gpu_ms += double(S.qptr[2 * s + 1] - S.qptr[2 * s]) * 1000.0 / double(S.ts_freq);
            ++S.gpu_n;
        }
    }
    S.frame = frame;
    S.ring_slot = uint32_t(frame % kRingSlots);
    S.ring_pos = 0;
    S.cur ^= 1;
    S.keys[S.cur].clear();
    S.occ.clear();
    S.mv_draws = S.mv_matched = 0;
    S.mv_valid = false;
    S.grave.erase(std::remove_if(S.grave.begin(), S.grave.end(), [](auto& e) { return e.first <= S.frame; }), S.grave.end());
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&f);
    S.frame_ms = float(double(now.QuadPart - S.t_last.QuadPart) * 1000.0 / double(f.QuadPart));
    S.t_last = now;
    if (!S.ring_ptr) return;   // (setup failed)

    // (test aid GOWC_UPS_CYCLE=n: every n frames the next of Off, DLSS Quality, FSR Quality, DLAA, FSR Performance,
    // DLSS Ultra Performance, as the PC menu would set them: the live changes)
    static const uint32_t cycle = [] { const char* e = std::getenv("GOWC_UPS_CYCLE"); return e ? uint32_t(std::atoi(e)) : 0u; }();
    if (cycle && frame % cycle == 0) {
        static const int8_t steps[6][2] = {{0, 1}, {1, 1}, {2, 1}, {1, 0}, {2, 3}, {1, 4}};
        const auto& s = steps[(frame / cycle) % 6];
        st::set(st::kUpscaler, s[0]);
        st::set(st::kUpscaleMode, s[1]);
    }
    // the configuration
    int which = std::clamp(st::get(st::kUpscaler), 0, 2);
    if (which && !available(which)) which = kOff;
    const int mode = std::clamp(st::get(st::kUpscaleMode), 0, 4);
    S.sharp = std::clamp(st::get(st::kSharpness), 0, 10);
    if (disp_w && disp_h) { S.disp_w = disp_w; S.disp_h = disp_h; }
    float P = S.P, r = S.r;
    // a minimized window (client area 0, given as 1 x 1) keeps the last sizes: DLSS cannot be made that small and
    // would be turned off for the rest of the run, FSR would be remade for nothing
    const bool minimized = win_w < 32 || win_h < 32;
    if (which && win_w && win_h && !minimized) {
        // the output: the letterboxed picture in the window (as presented)
        const float wa = float(win_w) / float(win_h), sa = aspect > 0 ? aspect : 16.0f / 9.0f;
        const float lh = wa > sa ? float(win_h) : float(win_w) / sa;
        P = lh / float(S.disp_h);
        const uint32_t ow = scaled(S.disp_w, P), oh = scaled(S.disp_h, P);
        r = P;
        if (mode) {
            if (which == kDLSS) {
                uint32_t rw = 0, rh = 0;
                r = S.ngx.render_size(ow, oh, mode, &rw, &rh) && rh ? float(rh) / float(S.disp_h) : P / kFsrRatio[mode];
            } else {
                r = P / kFsrRatio[mode];
            }
        }
    }
    if (which != S.which || mode != S.mode || (which && (P != S.P || r != S.r))) {
        release_features();
        S.which = which; S.mode = mode; S.P = P; S.r = r;
        S.reset_next = true;
        uint32_t h = 2166136261u;
        auto mix = [&](uint32_t v) { h = (h ^ v) * 16777619u; };
        uint32_t pb, rb;
        memcpy(&pb, &P, 4); memcpy(&rb, &r, 4);
        mix(uint32_t(which)); mix(uint32_t(mode)); mix(pb); mix(rb);
        S.gen = 0x80000000u | (h & 0x7fffffffu);
        if (which)
            gowc::log("[ups] %s %s: output %ux%u (scale %.3f), scene %ux%u (scale %.3f)\n", kNames[which], kModes[mode],
                      scaled(S.disp_w, P), scaled(S.disp_h, P), P, scaled(S.disp_w, r), scaled(S.disp_h, r), r);
        else
            gowc::log("[ups] off\n");
    }
    S.on = which != kOff;
    // the phase of the coming frame: the scene at the render size once a frame had the resolve
    S.phase = S.on && S.seen ? kScene : kNative;
    if (!S.seen) S.reset_next = true;
    S.seen = false;
    // jitter: Halton(2, 3), at least 8 phases, 8 x the area ratio
    const float ratio = S.on ? std::max(1.0f, S.P / S.r) : 1.0f;
    const uint32_t phases = std::max(8u, uint32_t(std::ceil(8.0f * ratio * ratio)));
    const uint32_t i = (S.jidx++ % phases) + 1;
    S.jx = halton(i, 2) - 0.5f;
    S.jy = halton(i, 3) - 0.5f;
    S.rw_exp = scaled(S.disp_w, S.r);
    S.rh_exp = scaled(S.disp_h, S.r);
    // (PC) the scene's textures at the output size's detail
    S.mip_bias = S.on && !S.mip_off && S.r > 0 && S.P > 0 ? std::min(0.0f, std::log2(S.r / S.P)) + S.mip_extra : 0.0f;
}

bool active() { return S.on; }
bool scene_phase() { return S.on && S.phase == kScene; }
float output_scale() { return S.P; }
float target_scale(float rs) { return !S.on ? rs : S.phase == kScene ? S.r : S.P; }
uint32_t scale_gen(uint32_t rs) { return S.on ? S.gen : rs; }

bool mv_draw(uint32_t depth_addr) { return S.on && S.phase == kScene && depth_addr && depth_addr == S.scene_depth; }

float mip_bias() { return S.on && S.phase == kScene ? S.mip_bias : 0.0f; }
void count_mip(bool biased) { ++S.stat_tex; if (biased) ++S.stat_tex_mip; }
bool cut_shot(uint64_t flip) { return flip >= S.shot_from && flip <= S.shot_to; }

// ---------------------------------------------------------------- (PC) the frames' cameras
void flip_written() { g_flips_written.fetch_add(1, std::memory_order_relaxed); }

void camera(const float m[16], float tan_x, float area, float tan_y, float z_near, float z_far) {
    if (!(area > 0.0f)) return;
    const uint64_t tag = g_flips_written.load(std::memory_order_relaxed);
    std::lock_guard lk(g_cam_mx);
    Cam& c = g_cams[tag % kCamSlots];
    if (g_cam_log >= 2)
        gowc::log("[cam] report tag %llu: pos %.1f %.1f %.1f z %.3f %.3f %.3f tan %.3f area %.3f%s\n", (unsigned long long)tag, m[12], m[13], m[14],
                  m[8], m[9], m[10], tan_x, area, c.tag == tag && c.area >= area ? " (not the largest)" : "");
    if (c.tag == tag && c.area >= area) return;   // (the frame's largest view; the first of equal ones)
    c.tag = tag;
    for (int i = 0; i < 3; ++i) { c.pos[i] = m[12 + i]; c.fwd[i] = m[8 + i]; }
    const float n = std::sqrt(c.fwd[0] * c.fwd[0] + c.fwd[1] * c.fwd[1] + c.fwd[2] * c.fwd[2]);
    if (n > 0) for (float& f : c.fwd) f /= n;
    c.tan = tan_x;
    c.area = area;
    c.tan_y = tan_y;
    c.zn = z_near;
    c.zf = z_far;
}

namespace {
// the camera of the frame being drawn against the last upscaled frame's: true when it jumped (a cut)
bool camera_cut() {
    const uint64_t want = S.flips + uint64_t(S.cam_ofs);
    Cam c;
    {
        std::lock_guard lk(g_cam_mx);
        c = g_cams[want % kCamSlots];
    }
    if (c.tag != want) {
        ++S.stat_nocam;
        if (g_cam_log) gowc::log("[cam] frame %llu: no camera\n", (unsigned long long)S.flips);
        S.cam_prev_flip = ~0ull;
        return false;
    }
    bool cut = false;
    if (S.cam_prev_flip + 1 == S.flips) {
        const Cam& p = S.cam_prev;
        const float dot = std::clamp(c.fwd[0] * p.fwd[0] + c.fwd[1] * p.fwd[1] + c.fwd[2] * p.fwd[2], -1.0f, 1.0f);
        const float deg = std::acos(dot) * 57.29578f;
        const float dx = c.pos[0] - p.pos[0], dy = c.pos[1] - p.pos[1], dz = c.pos[2] - p.pos[2];
        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float fov = c.tan > 0 && p.tan > 0 ? std::max(c.tan / p.tan, p.tan / c.tan) : 1.0f;
        const float lim = std::max(S.cut_dist, S.cut_mult * S.cam_step);
        cut = deg > S.cut_deg || dist > lim || fov > S.cut_fov;
        if (!cut) S.cam_step = S.cam_step * 0.9f + dist * 0.1f;
        if (g_cam_log)
            gowc::log("[cam] frame %llu: turn %.2f deg, move %.1f (limit %.1f), fov x%.3f, vectors %u/%u%s\n", (unsigned long long)S.flips, deg,
                      dist, lim, fov, S.mv_matched, S.mv_draws, cut ? "  CUT: history reset" : "");
    } else if (g_cam_log) {
        gowc::log("[cam] frame %llu: pos %.1f %.1f %.1f (no camera last frame)\n", (unsigned long long)S.flips, c.pos[0], c.pos[1], c.pos[2]);
    }
    S.cam_prev = c;
    S.cam_prev_flip = S.flips;
    return cut;
}
}  // namespace

void draw_constants(float* pc, bool depth_test, bool src_alpha) {
    // the scene moved jx render pixels right and jy down (clip space y is up)
    pc[1] = depth_test ? 2.0f * S.jx / float(S.rw_exp) : 0.0f;
    pc[2] = depth_test ? -2.0f * S.jy / float(S.rh_exp) : 0.0f;
    pc[3] = src_alpha ? 1.0f : 0.0f;
}

std::string vs_variant(const std::string& hlsl) {
    std::string s = hlsl;
    const char* main_at = "V2P main(uint vid : SV_VertexID) {\n";
    const char* epi_at = "    V2P r;\n";
    const char* pos_at = "    r.pos = float4(p.x * (vp_scale.x * surf.z * 2.0) + w * (vp_offset.x * surf.z * 2.0 - 1.0), ny, p.z * vp_scale.z + w * vp_offset.z, w);\n";
    const size_t m = s.find(main_at), e = s.find(epi_at);
    if (m == std::string::npos || e == std::string::npos || e < m || s.find(pos_at) == std::string::npos) return {};
    // the program once more with last frame's constants: only its position is used
    const std::string body = s.substr(m + strlen(main_at), e - m - strlen(main_at));
    std::string prev = "float4 mv_prev_pos_(uint vid) {\n" + replace_word(body, "cnst(", "cnstp(") + "    return o0;\n}\n";
    if (!insert_before(s, main_at, prev)) return {};
    if (!insert_before(s, kV2PAnchor, kV2PExtra)) return {};
    if (!insert_after(s, "cbuffer VpConst : register(b0) { float4 vc[468]; };\n", "cbuffer VpPrev : register(b3) { float4 vcp[468]; };\n"
                      "float4 cnstp(int i) { return (i >= 0 && i < 468) ? vcp[i] : float4(0, 0, 0, 0); }\n"))
        return {};
    if (!insert_after(s, pos_at,
                      "    r.mv_cur = r.pos;\n"
                      "    { float4 q = mv_prev_pos_(vid); float qw = q.w;   // (the same linear map as r.pos, PC)\n"
                      "      float qyw = q.y * (vp_scale.y * surf.w * 2.0) + qw * (vp_offset.y * surf.w * 2.0);\n"
                      "      float qy = (misc.x & 1) ? (qyw - qw) : (qw - qyw);\n"
                      "      r.mv_prev = float4(q.x * (vp_scale.x * surf.z * 2.0) + qw * (vp_offset.x * surf.z * 2.0 - 1.0), qy, 0, qw); }\n"
                      "    r.pos.xy += pc_scale.yz * r.pos.w;   // (PC upscaling: the sub-pixel jitter)\n"))
        return {};
    return s;
}

std::string ps_variant(const std::string& hlsl) {
    std::string s = hlsl;
    if (!insert_before(s, kV2PAnchor, kV2PExtra)) return {};
    if (!insert_after(s, "float4 c3 : SV_Target3;", " float4 mv_ : SV_Target4;")) return {};
    if (!insert_before(s, "PSOut main(",
                       "float4 mv_out_(V2P i, float4 c) {   // (PC upscaling) the motion vector: clip-space delta to last frame, reactive, 1\n"
                       "    float2 d = i.mv_prev.w > 1e-6 && i.mv_cur.w > 1e-6 ? i.mv_prev.xy / i.mv_prev.w - i.mv_cur.xy / i.mv_cur.w : float2(0, 0);\n"
                       "    float re = min(0.9, saturate(max(c.r, max(c.g, c.b)) * (pc_scale.w > 0.5 ? saturate(c.a) : 1.0)));\n"
                       "    return float4(d, re, 1);\n}\n"))
        return {};
    const size_t at = s.rfind("    return o;\n");
    if (at == std::string::npos) return {};
    s.insert(at, "    o.mv_ = mv_out_(i, o.c0);\n");
    return s;
}

uint64_t mv_rtv(ID3D12GraphicsCommandList* cl, uint32_t w, uint32_t h, uint32_t dw, uint32_t dh) {
    if (S.mv.w < w || S.mv.h < h) {
        S.mv_slot = S.mv_slot ? 0 : 5;
        make_target(S.mv, std::max(w, S.mv.w), std::max(h, S.mv.h), DXGI_FORMAT_R16G16B16A16_FLOAT, false, S.mv_slot);
        S.mv_cleared = ~0ull;
    }
    if (!S.mv.res) return 0;
    barrier(cl, S.mv.res.Get(), S.mv.state, D3D12_RESOURCE_STATE_RENDER_TARGET);
    if (S.mv_cleared != S.frame) {
        const float z[4] = {0, 0, 0, 0};
        cl->ClearRenderTargetView(rtv_at(S.mv_slot), z, 0, nullptr);
        S.mv_cleared = S.frame;
        S.mv_valid = true;
    }
    S.mv_dw = dw; S.mv_dh = dh;
    return rtv_at(S.mv_slot).ptr;
}

bool snapshot(const void* vconst, uint32_t bytes, uint64_t* gpu) {
    const uint64_t size = (uint64_t(bytes) + 255) & ~255ull;
    if (!S.ring_ptr || S.ring_pos + size > kRingBytes) {
        if (S.ring_ptr && !S.ring_full_logged) { S.ring_full_logged = true; gowc::log("[ups] constant snapshots full this frame (motion vectors of later draws: none)\n"); }
        return false;
    }
    const uint64_t off = uint64_t(S.ring_slot) * kRingBytes + S.ring_pos;
    memcpy(S.ring_ptr + off, vconst, bytes);
    S.ring_pos += size;
    *gpu = S.ring->GetGPUVirtualAddress() + off;
    return true;
}

uint64_t prev_constants(uint64_t key, uint64_t cur, bool cur_kept, bool writes_depth) {
    const uint32_t n = S.occ[key]++;
    const uint64_t k = key ^ (uint64_t(n + 1) * 0x9E3779B97F4A7C15ull);
    const auto& prev = S.keys[S.cur ^ 1];
    const auto it = prev.find(k);
    if (writes_depth) { ++S.mv_draws; if (it != prev.end()) ++S.mv_matched; }
    if (cur_kept) S.keys[S.cur][k] = cur;
    return it != prev.end() ? it->second : cur;
}

void resolve_seen(uint32_t scene_depth_addr) {
    if (!S.on || S.seen) return;
    S.seen = true;
    if (scene_depth_addr) S.scene_depth = scene_depth_addr;
}

bool upscale(ID3D12GraphicsCommandList* cl, Tex color, Tex depth, uint32_t rw, uint32_t rh, uint32_t ow, uint32_t oh) {
    if (!S.on || S.phase != kScene) return false;
    S.phase = kPost;   // all that follows is drawn at the output size
    if (!S.root || !rw || !rh || !ow || !oh) return false;
    const int which = S.which;
    if (which == kDLSS ? !ensure_dlss(cl, rw, rh, ow, oh) : !ensure_fsr(rw, rh, ow, oh)) return false;
    bool remade = make_target(S.in_color, rw, rh, DXGI_FORMAT_R8G8B8A8_UNORM, false, 1);
    remade |= make_target(S.in_depth, rw, rh, DXGI_FORMAT_R32_FLOAT, false, 2);
    remade |= make_target(S.in_mv, rw, rh, DXGI_FORMAT_R16G16_FLOAT, false, 3);
    remade |= make_target(S.in_react, rw, rh, DXGI_FORMAT_R8_UNORM, false, 4);
    remade |= make_target(S.out, ow, oh, DXGI_FORMAT_R8G8B8A8_UNORM, true, ~0u);
    if (!S.in_color.res || !S.in_depth.res || !S.in_mv.res || !S.in_react.res || !S.out.res) return false;
    if (remade) S.reset_next = true;
    auto* cst = static_cast<D3D12_RESOURCE_STATES*>(color.state);
    auto* dst = static_cast<D3D12_RESOURCE_STATES*>(depth.state);
    const D3D12_RESOURCE_STATES read = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    if (S.qptr) cl->EndQuery(S.qheap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * S.ring_slot);
    // ---- prepare: the inputs at the render size
    barrier(cl, color.res, *cst, read);
    barrier(cl, depth.res, *dst, read);
    const bool mv_ok = S.mv_valid && S.mv.res && S.mv_dw && S.mv_dh;
    if (S.mv.res) barrier(cl, S.mv.res.Get(), S.mv.state, read);
    for (Target* t : {&S.in_color, &S.in_depth, &S.in_mv, &S.in_react}) barrier(cl, t->res.Get(), t->state, D3D12_RESOURCE_STATE_RENDER_TARGET);
    const uint32_t base = (S.ring_slot) * kDescPerFrame;
    srv(base + 0, color.res, DXGI_FORMAT(color.srv_fmt));
    srv(base + 1, depth.res, DXGI_FORMAT(depth.srv_fmt));
    srv(base + 2, S.mv.res.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT);
    ID3D12DescriptorHeap* heaps[1] = {S.srv_heap.Get()};
    cl->SetDescriptorHeaps(1, heaps);
    cl->SetGraphicsRootSignature(S.root.Get());
    cl->SetPipelineState(S.prep_pso.Get());
    const float k[12] = {float(S.mv_dw), float(S.mv_dh), mv_ok ? 1.0f : 0.0f, 0, float(rw), float(rh), 0, 0, 0, 0, 0, 0};
    cl->SetGraphicsRoot32BitConstants(0, 12, k, 0);
    cl->SetGraphicsRootDescriptorTable(1, srv_gpu(base));
    D3D12_CPU_DESCRIPTOR_HANDLE rts[4] = {rtv_at(1), rtv_at(2), rtv_at(3), rtv_at(4)};
    cl->OMSetRenderTargets(4, rts, FALSE, nullptr);
    fullscreen(cl, rw, rh);
    for (Target* t : {&S.in_color, &S.in_depth, &S.in_mv, &S.in_react}) barrier(cl, t->res.Get(), t->state, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    barrier(cl, S.out.res.Get(), S.out.state, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    // ---- DLSS / FSR
    bool reset = S.reset_next || !mv_ok || (S.mv_draws >= 20 && S.mv_matched * 10 < S.mv_draws * 4);   // (most objects new: a cut)
    // (PC) and when the camera jumped since the last frame: a cut that keeps most objects
    if (camera_cut()) {
        if (S.cut_test >= 0) { reset = true; ++S.stat_cuts; }
        if (S.cut_test) { S.shot_from = S.flips; S.shot_to = S.flips + uint64_t(std::abs(S.cut_test)) - 1; }
    }
    S.reset_next = false;
    if (reset) ++S.stat_resets;
    S.scene_ofs[0] = S.jx * float(rw) / float(S.rw_exp); S.scene_ofs[1] = S.jy * float(rh) / float(S.rh_exp);
    const float js = S.jflip && (S.frame / S.jflip) % 2 ? -1.0f : 1.0f;
    const float jx = js * S.jsign[0] * S.jx * float(rw) / float(S.rw_exp), jy = js * S.jsign[1] * S.jy * float(rh) / float(S.rh_exp);
    bool ok;
    if (which == kDLSS) {
        gowc_ngx_eval e{};
        e.color = S.in_color.res.Get(); e.depth = S.in_depth.res.Get(); e.motion = S.in_mv.res.Get(); e.output = S.out.res.Get();
        e.reactive = S.in_react.res.Get();
        e.jitter_x = jx; e.jitter_y = jy;
        e.mv_scale_x = e.mv_scale_y = 1.0f;
        e.render_w = rw; e.render_h = rh;
        e.pre_exposure = 1.0f;
        e.frame_ms = S.frame_ms;
        e.reset = reset ? 1 : 0;
        ok = S.ngx.evaluate(cl, &e) != 0;
        if (!ok) fail(kDLSS, "DLSS evaluation failed");
    } else {
        ffxDispatchDescUpscale d{};
        d.header.type = FFX_API_DISPATCH_DESC_TYPE_UPSCALE;
        d.commandList = cl;
        d.color = ffxApiGetResourceDX12(S.in_color.res.Get(), FFX_API_RESOURCE_STATE_COMPUTE_READ);
        d.depth = ffxApiGetResourceDX12(S.in_depth.res.Get(), FFX_API_RESOURCE_STATE_COMPUTE_READ);
        d.motionVectors = ffxApiGetResourceDX12(S.in_mv.res.Get(), FFX_API_RESOURCE_STATE_COMPUTE_READ);
        d.reactive = ffxApiGetResourceDX12(S.in_react.res.Get(), FFX_API_RESOURCE_STATE_COMPUTE_READ);
        d.exposure = ffxApiGetResourceDX12(nullptr);
        d.transparencyAndComposition = ffxApiGetResourceDX12(nullptr);
        d.output = ffxApiGetResourceDX12(S.out.res.Get(), FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
        d.jitterOffset = {jx, jy};
        d.motionVectorScale = {1.0f, 1.0f};
        d.renderSize = {rw, rh};
        d.upscaleSize = {ow, oh};
        d.enableSharpening = S.sharp > 0;
        d.sharpness = float(S.sharp) / 10.0f;
        d.frameTimeDelta = S.frame_ms;
        d.preExposure = 1.0f;
        d.reset = reset;
        // the frame's camera (its view's near / far / tan_y; only for FSR's depth heuristics), else the old defaults
        const Cam& fc = S.cam_prev;
        const bool have = S.cam_prev_flip == S.flips && fc.zn > 0 && fc.zf > fc.zn && fc.tan_y > 0;
        d.cameraNear = have ? fc.zn : 10.0f;
        d.cameraFar = have ? fc.zf : 30000.0f;
        d.cameraFovAngleVertical = have ? 2.0f * std::atan(fc.tan_y) : 1.0f;
        d.viewSpaceToMetersFactor = 0.04f;   // (estimate: Kratos runs ~120 units/s, double-jumps ~72 units)
        static bool said = false;
        if (have && !said) { said = true; gowc::log("[ups] FSR camera: near %.1f far %.1f vertical fov %.3f rad\n", fc.zn, fc.zf, d.cameraFovAngleVertical); }
        d.flags = FFX_UPSCALE_FLAG_NON_LINEAR_COLOR_SRGB;
        const ffxReturnCode_t rc = S.ffx.dispatch(&S.ffx.ctx, &d.header);
        ok = rc == FFX_API_RETURN_OK;
        if (!ok) { char why[48]; snprintf(why, sizeof why, "FSR dispatch failed (%u)", unsigned(rc)); fail(kFSR, why); }
    }
    barrier(cl, S.out.res.Get(), S.out.state, read);
    return ok;
}

void composite(ID3D12GraphicsCommandList* cl, Tex color, uint64_t rtv, uint32_t rtv_fmt, Tex depth, uint64_t dsv, uint32_t dsv_fmt,
               uint8_t stencil, uint32_t ow, uint32_t oh) {
    ID3D12PipelineState* cp = comp_pso(rtv_fmt);
    ID3D12PipelineState* dp = depth_pso(dsv_fmt);
    if (!cp || !dp || !S.out.res) return;
    auto* cst = static_cast<D3D12_RESOURCE_STATES*>(color.state);
    auto* dst = static_cast<D3D12_RESOURCE_STATES*>(depth.state);
    const D3D12_RESOURCE_STATES read = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    barrier(cl, S.in_depth.res.Get(), S.in_depth.state, read);
    barrier(cl, S.in_color.res.Get(), S.in_color.state, read);
    barrier(cl, color.res, *cst, D3D12_RESOURCE_STATE_RENDER_TARGET);
    barrier(cl, depth.res, *dst, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    const uint32_t base = S.ring_slot * kDescPerFrame + 4;
    srv(base + 0, S.out.res.Get(), DXGI_FORMAT_R8G8B8A8_UNORM);
    srv(base + 1, S.in_depth.res.Get(), DXGI_FORMAT_R32_FLOAT);
    srv(base + 2, S.in_color.res.Get(), DXGI_FORMAT_R8G8B8A8_UNORM);   // (k6: the alpha)
    ID3D12DescriptorHeap* heaps[1] = {S.srv_heap.Get()};
    cl->SetDescriptorHeaps(1, heaps);
    cl->SetGraphicsRootSignature(S.root.Get());
    // (sharpening: FSR has its own, DLSS gets this pass's)
    const float sharp = S.which == kDLSS ? float(S.sharp) / 10.0f : 0.0f;
    const float k[12] = {S.scene_ofs[0], S.scene_ofs[1], float(S.in_color.w), float(S.in_color.h), sharp, S.sharp_v[0], S.sharp_v[1] / 255.0f, S.sharp_v[2], float(ow - 1), float(oh - 1), float(S.in_depth.w) / float(ow), float(S.in_depth.h) / float(oh)};
    cl->SetGraphicsRoot32BitConstants(0, 12, k, 0);
    cl->SetGraphicsRootDescriptorTable(1, srv_gpu(base));
    D3D12_CPU_DESCRIPTOR_HANDLE rt{SIZE_T(rtv)}, ds{SIZE_T(dsv)};
    cl->SetPipelineState(cp);
    cl->OMSetRenderTargets(1, &rt, FALSE, nullptr);
    fullscreen(cl, ow, oh);
    if (DXGI_FORMAT(dsv_fmt) == DXGI_FORMAT_D24_UNORM_S8_UINT) cl->ClearDepthStencilView(ds, D3D12_CLEAR_FLAG_STENCIL, 1.0f, stencil, 0, nullptr);
    cl->SetPipelineState(dp);
    cl->OMSetRenderTargets(0, nullptr, FALSE, &ds);
    fullscreen(cl, ow, oh);
    if (S.qptr) {
        cl->EndQuery(S.qheap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * S.ring_slot + 1);
        cl->ResolveQueryData(S.qheap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * S.ring_slot, 2, S.qbuf.Get(), 16ull * S.ring_slot);
        S.q_frame[S.ring_slot] = S.frame;
    }
}

}  // namespace gowc::rsx::ups
#else
#include "platform/rsx/upscale.h"
namespace gowc::rsx::ups {
bool available(int which) { return which == kOff; }
void init(ID3D12Device*, WaitIdle, void*, uint64_t) {}
void next_frame(uint64_t, uint32_t, uint32_t, uint32_t, uint32_t, float, uint64_t) {}
bool active() { return false; }
bool scene_phase() { return false; }
float target_scale(int s) { return float(s < 1 ? 1 : s > 3 ? 3 : s); }
uint32_t scale_gen(int s) { return uint32_t(s < 1 ? 1 : s > 3 ? 3 : s); }
float output_scale() { return 1.0f; }
bool mv_draw(uint32_t) { return false; }
float mip_bias() { return 0.0f; }
void count_mip(bool) {}
bool cut_shot(uint64_t) { return false; }
std::string vs_variant(const std::string&) { return {}; }
std::string ps_variant(const std::string&) { return {}; }
void draw_constants(float*, bool, bool) {}
uint64_t mv_rtv(ID3D12GraphicsCommandList*, uint32_t, uint32_t, uint32_t, uint32_t) { return 0; }
bool snapshot(const void*, uint32_t, uint64_t*) { return false; }
uint64_t prev_constants(uint64_t, uint64_t cur, bool, bool) { return cur; }
void resolve_seen(uint32_t) {}
bool upscale(ID3D12GraphicsCommandList*, Tex, Tex, uint32_t, uint32_t, uint32_t, uint32_t) { return false; }
void composite(ID3D12GraphicsCommandList*, Tex, uint64_t, uint32_t, Tex, uint64_t, uint32_t, uint8_t, uint32_t, uint32_t) {}
void flip_written() {}
void camera(const float[16], float, float, float, float, float) {}
}  // namespace gowc::rsx::ups
#endif
