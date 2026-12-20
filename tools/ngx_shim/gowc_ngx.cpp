// SuperMedo God of War Collection PC - PC feature: gowc_ngx.dll, the MSVC shim around NVIDIA's NGX library
// (DLSS Super Resolution / DLAA). Interface: src/platform/rsx/ngx_shim_api.h. Build: work/k5/build_ngx_shim.sh
// (MSVC, /MD, links third_party/dlss/lib/nvsdk_ngx_d.lib). Uses the SDK's documented calls only (nvsdk_ngx.h,
// nvsdk_ngx_helpers.h / _d3d.h).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d12.h>

#include <cstdarg>
#include <cstdio>
#include <string>

#include "nvsdk_ngx.h"
#include "nvsdk_ngx_helpers.h"
#include "nvsdk_ngx_helpers_d3d.h"

#define GOWC_NGX_SHIM_BUILD
#include "../../src/platform/rsx/ngx_shim_api.h"

namespace {

gowc_ngx_log_fn g_log = nullptr;
NVSDK_NGX_Parameter* g_caps = nullptr;     // capability parameters (from NVSDK_NGX_D3D12_GetCapabilityParameters)
NVSDK_NGX_Parameter* g_params = nullptr;   // parameters for create / evaluate
NVSDK_NGX_Handle* g_feature = nullptr;
bool g_inited = false;
unsigned g_preset = 0;   // (PC test feature) NVSDK_NGX_DLSS_Hint_Render_Preset for every mode (0: the DLL's default)
std::wstring g_exe_dir;

void logf(const char* fmt, ...) {
    if (!g_log) return;
    char b[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    g_log(b);
}

void NVSDK_CONV ngx_log(const char* message, NVSDK_NGX_Logging_Level, NVSDK_NGX_Feature) {
    if (g_log && message) g_log(message);
}

NVSDK_NGX_PerfQuality_Value perf_value(int q) {
    switch (q) {
    case 0: return NVSDK_NGX_PerfQuality_Value_DLAA;
    case 1: return NVSDK_NGX_PerfQuality_Value_MaxQuality;
    case 2: return NVSDK_NGX_PerfQuality_Value_Balanced;
    case 3: return NVSDK_NGX_PerfQuality_Value_MaxPerf;
    default: return NVSDK_NGX_PerfQuality_Value_UltraPerformance;
    }
}

}  // namespace

extern "C" {

__declspec(dllexport) int gowc_ngx_version(void) { return GOWC_NGX_API_VERSION; }

__declspec(dllexport) int gowc_ngx_init(ID3D12Device* dev, const wchar_t* exe_dir, const wchar_t* data_dir, gowc_ngx_log_fn log) {
    g_log = log;
    if (g_inited) return g_caps != nullptr;
    g_exe_dir = exe_dir ? exe_dir : L".";
    const wchar_t* paths[1] = {g_exe_dir.c_str()};
    NVSDK_NGX_FeatureCommonInfo info{};
    info.PathListInfo.Path = paths;
    info.PathListInfo.Length = 1;
    info.LoggingInfo.LoggingCallback = ngx_log;
    info.LoggingInfo.MinimumLoggingLevel = NVSDK_NGX_LOGGING_LEVEL_OFF;
    info.LoggingInfo.DisableOtherLoggingSinks = true;   // no NGX log files beside the game
    // a project id of our own (no NVIDIA application id): the documented path for custom engines
    NVSDK_NGX_Result r = NVSDK_NGX_D3D12_Init_with_ProjectID("8d1c6f2e-3b7a-4e95-9c40-5a2f17e3b6d1", NVSDK_NGX_ENGINE_TYPE_CUSTOM,
                                                             "1.0", data_dir ? data_dir : g_exe_dir.c_str(), dev, &info);
    if (NVSDK_NGX_FAILED(r)) {
        logf("[ngx] NGX init failed: 0x%08x (not an NVIDIA RTX GPU, or the driver is too old)", unsigned(r));
        return 0;
    }
    g_inited = true;
    r = NVSDK_NGX_D3D12_GetCapabilityParameters(&g_caps);
    if (NVSDK_NGX_FAILED(r) || !g_caps) {
        logf("[ngx] no capability parameters: 0x%08x", unsigned(r));
        g_caps = nullptr;
        return 0;
    }
    int needs_driver = 0;
    unsigned int major = 0, minor = 0;
    if (NVSDK_NGX_SUCCEED(g_caps->Get(NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver, &needs_driver)) && needs_driver) {
        g_caps->Get(NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMajor, &major);
        g_caps->Get(NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMinor, &minor);
        logf("[ngx] DLSS needs a newer driver (%u.%u or later)", major, minor);
        NVSDK_NGX_D3D12_DestroyParameters(g_caps);
        g_caps = nullptr;
        return 0;
    }
    int available = 0;
    g_caps->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &available);
    if (!available) {
        int init_result = 0;
        g_caps->Get(NVSDK_NGX_Parameter_SuperSampling_FeatureInitResult, &init_result);
        logf("[ngx] DLSS Super Resolution not available (init result 0x%08x)", unsigned(init_result));
        NVSDK_NGX_D3D12_DestroyParameters(g_caps);
        g_caps = nullptr;
        return 0;
    }
    if (NVSDK_NGX_FAILED(NVSDK_NGX_D3D12_AllocateParameters(&g_params))) g_params = nullptr;
    logf("[ngx] DLSS Super Resolution available");
    return 1;
}

__declspec(dllexport) int gowc_ngx_render_size(uint32_t out_w, uint32_t out_h, int quality, uint32_t* render_w, uint32_t* render_h) {
    if (!g_caps) return 0;
    if (quality == 0) { *render_w = out_w; *render_h = out_h; return 1; }   // DLAA: native
    unsigned int ow = 0, oh = 0, xw = 0, xh = 0, nw = 0, nh = 0;
    float sharp = 0;
    NVSDK_NGX_Result r = NGX_DLSS_GET_OPTIMAL_SETTINGS(g_caps, out_w, out_h, perf_value(quality), &ow, &oh, &xw, &xh, &nw, &nh, &sharp);
    if (NVSDK_NGX_FAILED(r) || !ow || !oh) return 0;
    *render_w = ow;
    *render_h = oh;
    return 1;
}

__declspec(dllexport) void gowc_ngx_release(void) {
    if (g_feature) NVSDK_NGX_D3D12_ReleaseFeature(g_feature);
    g_feature = nullptr;
}

__declspec(dllexport) void gowc_ngx_set_preset(int preset) { g_preset = preset > 0 ? unsigned(preset) : 0u; }

__declspec(dllexport) int gowc_ngx_create(ID3D12GraphicsCommandList* cl, uint32_t render_w, uint32_t render_h, uint32_t out_w,
                                          uint32_t out_h, int quality, uint32_t flags) {
    if (!g_caps || !g_params) return 0;
    gowc_ngx_release();
    NVSDK_NGX_DLSS_Create_Params p{};
    p.Feature.InWidth = render_w;
    p.Feature.InHeight = render_h;
    p.Feature.InTargetWidth = out_w;
    p.Feature.InTargetHeight = out_h;
    p.Feature.InPerfQualityValue = perf_value(quality);
    int f = NVSDK_NGX_DLSS_Feature_Flags_MVLowRes;
    if (flags & GOWC_NGX_DEPTH_INVERTED) f |= NVSDK_NGX_DLSS_Feature_Flags_DepthInverted;
    if (flags & GOWC_NGX_MV_JITTERED) f |= NVSDK_NGX_DLSS_Feature_Flags_MVJittered;
    if (flags & GOWC_NGX_HDR) f |= NVSDK_NGX_DLSS_Feature_Flags_IsHDR;
    if (flags & GOWC_NGX_AUTO_EXPOSURE) f |= NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
    p.InFeatureCreateFlags = f;
    p.InEnableOutputSubrects = false;
    NVSDK_NGX_Parameter_SetUI(g_params, NVSDK_NGX_Parameter_FreeMemOnReleaseFeature, 1);
    // (PC test feature) the model: the same preset hint for every quality mode (0 lets the DLL choose)
    for (const char* key : {NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_DLAA, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Quality,
                            NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Balanced, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Performance,
                            NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_UltraPerformance,
                            NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_UltraQuality})
        NVSDK_NGX_Parameter_SetUI(g_params, key, g_preset);
    NVSDK_NGX_Result r = NGX_D3D12_CREATE_DLSS_EXT(cl, 1, 1, &g_feature, g_params, &p);
    if (NVSDK_NGX_FAILED(r) || !g_feature) {
        logf("[ngx] DLSS create failed: 0x%08x (%ux%u -> %ux%u, preset %u)", unsigned(r), render_w, render_h, out_w, out_h, g_preset);
        g_feature = nullptr;
        return 0;
    }
    logf("[ngx] DLSS made: %ux%u -> %ux%u, mode %d, preset %u (0: the DLL's own, 11 K, 12 L, 13 M)", render_w, render_h, out_w,
         out_h, quality, g_preset);
    return 1;
}

__declspec(dllexport) int gowc_ngx_evaluate(ID3D12GraphicsCommandList* cl, const gowc_ngx_eval* e) {
    if (!g_feature || !g_params || !e) return 0;
    NVSDK_NGX_D3D12_DLSS_Eval_Params p{};
    p.Feature.pInColor = e->color;
    p.Feature.pInOutput = e->output;
    p.Feature.InSharpness = 0.0f;   // (DLSS's own sharpening is deprecated)
    p.pInDepth = e->depth;
    p.pInMotionVectors = e->motion;
    p.InJitterOffsetX = e->jitter_x;
    p.InJitterOffsetY = e->jitter_y;
    p.InRenderSubrectDimensions.Width = e->render_w;
    p.InRenderSubrectDimensions.Height = e->render_h;
    p.InReset = e->reset;
    p.InMVScaleX = e->mv_scale_x;
    p.InMVScaleY = e->mv_scale_y;
    p.pInExposureTexture = e->exposure;
    p.pInBiasCurrentColorMask = e->reactive;
    p.InPreExposure = e->pre_exposure > 0 ? e->pre_exposure : 1.0f;
    p.InExposureScale = 1.0f;
    p.InFrameTimeDeltaInMsec = e->frame_ms;
    NVSDK_NGX_Result r = NGX_D3D12_EVALUATE_DLSS_EXT(cl, g_feature, g_params, &p);
    if (NVSDK_NGX_FAILED(r)) {
        static int warned = 0;
        if (warned++ < 4) logf("[ngx] DLSS evaluate failed: 0x%08x", unsigned(r));
        return 0;
    }
    return 1;
}

__declspec(dllexport) void gowc_ngx_shutdown(ID3D12Device* dev) {
    gowc_ngx_release();
    if (g_params) NVSDK_NGX_D3D12_DestroyParameters(g_params);
    if (g_caps) NVSDK_NGX_D3D12_DestroyParameters(g_caps);
    g_params = g_caps = nullptr;
    if (g_inited) NVSDK_NGX_D3D12_Shutdown1(dev);
    g_inited = false;
}

}  // extern "C"
