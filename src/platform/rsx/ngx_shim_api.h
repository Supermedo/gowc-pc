// SuperMedo God of War Collection PC - PC feature: the C interface of gowc_ngx.dll.
//
// NVIDIA's NGX library (third_party/dlss/lib/nvsdk_ngx_d.lib, DLSS) is an MSVC library for the /MD runtime; the games
// build with clang for mingw and cannot link it. tools/ngx_shim/gowc_ngx.cpp is a tiny MSVC DLL around it with this
// plain C interface (COM pointers pass between the two compilers unchanged). The games load it at run time
// (platform/rsx/upscale.cpp), so a PC without it, without an NVIDIA RTX GPU or with an old driver still runs: DLSS
// is just not offered there. Build: work/k5/build_ngx_shim.sh.
#pragma once
#include <stdint.h>

struct ID3D12Device;
struct ID3D12GraphicsCommandList;
struct ID3D12Resource;

#define GOWC_NGX_API_VERSION 1

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*gowc_ngx_log_fn)(const char* line);

// quality: 0 DLAA (native), 1 Quality, 2 Balanced, 3 Performance, 4 Ultra Performance
// flags (gowc_ngx_create): GOWC_NGX_* below
#define GOWC_NGX_DEPTH_INVERTED 1u    // depth 1 near .. 0 far
#define GOWC_NGX_MV_JITTERED 2u       // the motion vectors include the jitter
#define GOWC_NGX_HDR 4u               // linear HDR color (else display-referred LDR)
#define GOWC_NGX_AUTO_EXPOSURE 8u

typedef struct gowc_ngx_eval {
    ID3D12Resource* color;      // render-size input (in a compute-readable state)
    ID3D12Resource* depth;      // device depth (R32_FLOAT)
    ID3D12Resource* motion;     // RG16F: this pixel's offset to where it was last frame, in render pixels (times mv_scale)
    ID3D12Resource* output;     // output size, unordered-access state
    ID3D12Resource* exposure;   // optional 1x1
    ID3D12Resource* reactive;   // optional bias-current-color mask (R8, render size)
    float jitter_x, jitter_y;   // the sub-pixel offset the frame was drawn with, in render pixels
    float mv_scale_x, mv_scale_y;
    uint32_t render_w, render_h;  // the input rectangle (at 0, 0 of every input)
    float pre_exposure;
    float frame_ms;
    int reset;                  // 1: no history (camera cut, level load)
} gowc_ngx_eval;

// (the declarations of the DLL itself; the games take the functions with GetProcAddress, as the typedefs below)
#ifdef GOWC_NGX_SHIM_BUILD
__declspec(dllexport) int gowc_ngx_version(void);
// 1: DLSS Super Resolution is available (the reason is logged otherwise). exe_dir: where nvngx_dlss.dll is.
__declspec(dllexport) int gowc_ngx_init(ID3D12Device* dev, const wchar_t* exe_dir, const wchar_t* data_dir, gowc_ngx_log_fn log);
// the render size DLSS wants for this output size and quality; 0 on failure
__declspec(dllexport) int gowc_ngx_render_size(uint32_t out_w, uint32_t out_h, int quality, uint32_t* render_w, uint32_t* render_h);
// (re)creates the DLSS feature (records into cl; the list must be executed before the first evaluate's list)
__declspec(dllexport) int gowc_ngx_create(ID3D12GraphicsCommandList* cl, uint32_t render_w, uint32_t render_h, uint32_t out_w,
                                          uint32_t out_h, int quality, uint32_t flags);
__declspec(dllexport) int gowc_ngx_evaluate(ID3D12GraphicsCommandList* cl, const gowc_ngx_eval* e);
__declspec(dllexport) void gowc_ngx_release(void);   // the feature (the GPU must be done with it)
__declspec(dllexport) void gowc_ngx_shutdown(ID3D12Device* dev);
// (PC test feature, optional: an older gowc_ngx.dll has no such export) the NGX render preset every quality mode's
// next gowc_ngx_create asks for: 0 the DLSS DLL's default, else NVSDK_NGX_DLSS_Hint_Render_Preset (11 K, 12 L, 13 M)
__declspec(dllexport) void gowc_ngx_set_preset(int preset);
#endif

typedef int (*gowc_ngx_version_fn)(void);
typedef int (*gowc_ngx_init_fn)(ID3D12Device*, const wchar_t*, const wchar_t*, gowc_ngx_log_fn);
typedef int (*gowc_ngx_render_size_fn)(uint32_t, uint32_t, int, uint32_t*, uint32_t*);
typedef int (*gowc_ngx_create_fn)(ID3D12GraphicsCommandList*, uint32_t, uint32_t, uint32_t, uint32_t, int, uint32_t);
typedef int (*gowc_ngx_evaluate_fn)(ID3D12GraphicsCommandList*, const gowc_ngx_eval*);
typedef void (*gowc_ngx_release_fn)(void);
typedef void (*gowc_ngx_shutdown_fn)(ID3D12Device*);
typedef void (*gowc_ngx_set_preset_fn)(int);

#ifdef __cplusplus
}
#endif
