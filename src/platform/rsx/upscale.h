// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): DLSS / FSR upscaling.
//
// settings.ini Upscaler=Off|DLSS|FSR, UpscaleMode=Native|Quality|Balanced|Performance|UltraPerformance, Sharpness=0..10
// (also on the controls screen, F1). With an upscaler on, the picture is made at the window's size (the letterboxed
// picture: RenderScale is not used then) and the game's 3D scene, everything up to its antialias resolve, at the
// mode's lower size (Native: the same size, DLAA / FSR Native AA). Right after the resolve draw (the first draw of a
// frame into a large non-antialiased target that samples an antialiased target drawn this frame: both games' scene
// resolve) the resolved picture is upscaled by NVIDIA DLSS or AMD FSR and drawn back into the game's target at the
// window's size, so all that follows (glow, rain, the HUD, menus, the display copy) is drawn at full size, sharp.
//
// Scene draws (the draws into the depth buffer the resolve's antialiased picture was drawn with) use variants of
// their shaders: the vertex shader runs the game's vertex program a second time with the vertex constants of the
// same draw in the previous frame (matched by program, geometry and order), so every object, moving or skinned,
// gets its own motion vector; the scene is jittered by a Halton(2,3) sequence (draws with depth test only).
// PC: the resolved picture's alpha is carried to the output too (the upscalers give colors only; GOW2 darkens
// its character shadows by 1 - the target's alpha after the resolve, so k5 lost them), the jittered draws' textures
// get a mip LOD bias, the history is reset when the camera jumps (camera() below) and DLSS's sharpening no longer
// amplifies its frame-to-frame noise.
// Changes apply at once (all render targets are made again at the new sizes). Without the DLLs, without a
// suitable GPU, or when a call fails, it falls back to Off (the reason is in gowc.log).
//
// The renderer (d3d12.cpp) calls this module from the RSX thread; available() may be called from any thread.
#pragma once
#include <cstdint>
#include <string>

struct ID3D12Device;
struct ID3D12GraphicsCommandList;
struct ID3D12Resource;

namespace gowc::rsx::ups {

enum Which { kOff = 0, kDLSS = 1, kFSR = 2 };
// the upscaler can be used on this PC (DLSS: an NVIDIA RTX GPU with gowc_ngx.dll + nvngx_dlss.dll beside the exe;
// FSR: the FidelityFX DLLs beside the exe, any Direct3D 12 GPU)
bool available(int which);

// ---------------------------------------------------------------- renderer side (RSX thread)
using WaitIdle = void (*)(void* ctx);   // the renderer waits until the GPU is idle
// timestamp_freq: the queue's GPU timestamp frequency (the upscaling's GPU time in the GOWC_UPS_LOG lines)
void init(ID3D12Device* dev, WaitIdle wait_idle, void* ctx, uint64_t timestamp_freq = 0);
// sets the initial display aspect during backend init without advancing frame state or jitter
void set_initial_aspect(float aspect);

// after each flip: the window's client size, the display buffer's size and the video output's aspect; frame: the
// renderer's frame counter (selects the constant snapshot slot); flips: the flips done (PC: the number of the
// frame about to be drawn, as the game side counts them in flip_written)
void next_frame(uint64_t frame, uint32_t win_w, uint32_t win_h, uint32_t disp_w, uint32_t disp_h, float aspect, uint64_t flips);

bool active();                 // an upscaler is on this frame
bool scene_phase();            // the 3D scene is being drawn at the render size (before the resolve)
void target_scale_xy(int render_scale_setting, float& sx, float& sy);   // targets of at least 600x300: their X/Y scales now
uint32_t scale_gen(int render_scale_setting);    // render targets made under another value are made again
void output_scale_xy(float& sx, float& sy);

// ---- scene draws
bool mv_draw(uint32_t depth_addr);                // a draw into the scene's depth buffer: the motion-vector variant
// (PC) the texture mip LOD bias of the jittered scene draws: log2(render / output size) while the scene is
// drawn at the render size (DLSS Quality -0.58, Performance -1; 0 for DLAA / FSR Native AA), so textures keep the
// output size's detail (the DLSS / FSR guides); test aid GOWC_UPS_MIPBIAS=off (none) or =<n> (n added)
float mip_bias();
void count_mip(bool biased);   // (GOWC_UPS_LOG) a jittered draw's game texture: with mipmaps (biased) or without
// (test aid GOWC_UPS_CUTTEST) the frame `flip` (its number) is to be shot: it is one of the frames after a camera cut
bool cut_shot(uint64_t flip);
std::string vs_variant(const std::string& hlsl);  // shader text of the variants ("" when the text is not as expected)
std::string ps_variant(const std::string& hlsl);
// pc_ups x, y (jitter in clip space), z (reactive: the source alpha weights the color), w (0)
void draw_constants(float* pc_ups, bool depth_test, bool src_alpha);
// the motion-vector target (RGBA16F at least w x h; content w_drawn x h_drawn): its RTV (CPU handle), in the
// render-target state, cleared at the first scene draw of the frame
uint64_t mv_rtv(ID3D12GraphicsCommandList* cl, uint32_t w, uint32_t h, uint32_t w_drawn, uint32_t h_drawn);
// vertex constants: a copy kept for the next frame (false: no room this frame, use the frame's upload arena)
bool snapshot(const void* vconst, uint32_t bytes, uint64_t* gpu);
// the constants the same draw used last frame (`cur` when there is no match); records this draw's for the next frame
uint64_t prev_constants(uint64_t key, uint64_t cur, bool cur_kept, bool writes_depth);

// ---- the resolve
void resolve_seen(uint32_t scene_depth_addr);     // (any phase) the frame has the insertion point
struct Tex { ID3D12Resource* res; void* state; uint32_t srv_fmt; };   // state: the renderer's D3D12_RESOURCE_STATES
// the resolved picture and depth (render size rw x rh at 0, 0) through DLSS / FSR to an output-size picture
bool upscale(ID3D12GraphicsCommandList* cl, Tex color, Tex depth, uint32_t rw, uint32_t rh, uint32_t ow, uint32_t oh);
// the upscaled picture into the game's color target (rtv) and the depth, nearest, into its depth target (dsv;
// stencil cleared to `stencil`), both at the output size
void composite(ID3D12GraphicsCommandList* cl, Tex color, uint64_t rtv, uint32_t rtv_fmt, Tex depth, uint64_t dsv, uint32_t dsv_fmt,
               uint8_t stencil, uint32_t ow, uint32_t oh);

// ---------------------------------------------------------------- game side (PC: the history reset at cuts)
// The game thread reports each frame's camera; the RSX thread compares it with the previous frame's at the upscale and
// resets the history when the camera jumped (a cut). Cameras are tagged with the flips written before them, so the
// RSX thread takes the one of the frame it draws, not whatever the game thread reached meanwhile.
void flip_written();   // (sdk gcm write_flip) a flip was written into the command buffer
// a live view that draws the world, once its matrices are current: its camera -> world matrix (row vectors: rows 0-2
// the camera's axes, row 3 its position), tan of half its horizontal field of view, its viewport's share of the
// screen. The frame's largest such view is its camera. tan_y, z_near and z_far (positive distances in the games'
// units) go to FSR's depth heuristics; 0 leaves its defaults.
void camera(const float m[16], float tan_x, float area, float tan_y = 0, float z_near = 0, float z_far = 0);

}  // namespace gowc::rsx::ups
