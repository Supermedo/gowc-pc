// SuperMedo God of War Collection PC - decompiled GOW1: the graphics device (0x310 bytes, at renderer state
// +0x134978 and in g_gfx). Its constructor sets up the RSX: libgcm, the two video-memory heaps (main memory
// mapped for the RSX and local video memory), the video output, three display buffers, and two SPURS
// tasksets that run the Renderer_SPU program.
#pragma once
#include "gow1/assets/asset_handle.h"
#include "gow1/assets/asset_manager.h"
#include "gow1/render/gcm_heap.h"
#include "sdk/gcm_inline.h"

namespace gowc::render {

// the per-output-mode screen layout
struct ScreenLayout {
    be<u32> enabled;            // 0x00 (in the table: 1 for 16:9 modes)
    be<f32> aspect;             // 0x04 16:9
    be<u32> width;              // 0x08 render width
    be<u32> safe_width;         // 0x0c title-safe width
    be<u32> ui_width;           // 0x10
    be<u32> height;             // 0x14
    be<u32> safe_height;        // 0x18
    be<u32> ui_height;          // 0x1c
};
static_assert(sizeof(ScreenLayout) == 0x20);

struct ScreenLayouts {
    bep<ScreenLayout> modes;    // 0x00 -> the array below
    be<u32> count, capacity;    // 0x04 4, 4
    be<u32> _0c;
    ScreenLayout mode[4];       // 0x10 720p, 1080p (960 wide), 480p, and a 480-line mode with a smaller UI
};
static_assert(sizeof(ScreenLayouts) == 0x90);

// a texture / render target (0x34 bytes; base vtable 0x4d7d70, then 0x4d7d90)
struct Texture;
struct TextureVt {
    void (*dtor)(Texture* self);      // 0x00 0x1fbfa4
    void (*destroy)(Texture* self);   // 0x04 0x1fc2d0 deleting destructor
    void (*bind)(Texture* self, u8 unit);                         // 0x08 0x1fbe78
    void (*lock)(Texture* self, bep<u8>* data, be<u32>* pitch);   // 0x0c 0x1fbda8 the pixels for writing
    void (*unlock)(Texture* self);                                // 0x10 0x1fbdc0
};
struct Texture {
    bep<const TextureVt> vt;    // 0x00
    be<u32> format_index;       // 0x04 into the format table 0x479018
    be<u32> _08;
    be<u32> kind;               // 0x0c 0 linear, 1 colour target, 2 depth target
    be<u32> flags;              // 0x10 bit 31 cleared by the constructor
    bep<GcmHeapBlock> block;    // 0x14
    ps3::CellGcmTexture tex;    // 0x18
    be<u32> target_flags;       // 0x30 bit 31 tiled, bits 29-30 the antialiasing mode
};
static_assert(sizeof(Texture) == 0x34);

// kind as above; aa 0 none, 1 2x horizontal, 2 2x2; zcull (depth targets) {enable, cull start}
struct ZcullOptions {
    u8 enable, _01[3];
    be<s32> cull_start;
};
Texture* texture_create(s32 width, s32 height, u32 unused, u32 format_index, u32 kind, u32 aa, u32 location,
                        const ZcullOptions* zcull);   // 0x1fc38c
// a linear texture in local memory
Texture* texture_create_linear(s32 width, s32 height, u32 unused, u32 format_index,
                               const ZcullOptions* zcull);   // 0x1f4754
// the device's 4x4 default textures: 0 white, 1 opaque black, 2 the flat normal (0x8080ffff)
u32 texture_aa(const Texture* t);              // 0x1fbe6c
s32 texture_surface_width(const Texture* t);   // 0x1fbe10 (halved for 2x and 4x AA)
s32 texture_surface_height(const Texture* t);  // 0x1fbe40 (halved for 4x AA)
u32 texture_color_format(const Texture* t);    // 0x1fbdc4 CELL_GCM_SURFACE_* color format
u32 texture_depth_format(const Texture* t);    // 0x1fbddc
u16 texture_width(const Texture* t);    // 0x1fbdf8
u16 texture_height(const Texture* t);   // 0x1fbe00
u16 texture_depth(const Texture* t);    // 0x1fbe08
Texture* texture_create_default(u32 which);   // 0x1fc038
const char* texture_format_name(s32 format_index);  // 0x1f46a8
Texture* texture_load_ctxr(const u8* data, u32 size);   // 0x1fc894

// a label the RSX writes when it is done with a frame, and a block of video memory near it
struct GfxReport {
    bep<GcmHeapBlock> block;    // 0x00 4 MB of local memory
    be<u32> offset;             // 0x04 its RSX offset
    bep<u8> report_area;        // 0x08 its last 0x200 bytes
    be<u32> label_index;        // 0x0c
    bep<be<u32>> label;         // 0x10 cellGcmGetLabelAddress
    be<u32> label_value;        // 0x14
};
static_assert(sizeof(GfxReport) == 0x18);

// the 0x44-byte object at +0x118 (vtables 0x4d7f00 -> 0x4d7e28 -> 0x4d7d50): a transform with a kind
struct GfxTransform {
    bep<const void> vt;         // 0x00
    be<u32> kind;               // 0x04 2
    be<u32> _08, _0c, _10;
    be<f32> matrix[12];         // 0x14 3x4, the identity (a copy of 0x562688)
};
static_assert(sizeof(GfxTransform) == 0x44);
void transform_base_construct(GfxTransform* t, u32 kind);   // 0x2024a8
void transform_mid_construct(GfxTransform* t, u32 kind);    // 0x200148 (also the render nodes' base)
void transform_base_destruct(GfxTransform* t);              // 0x202514
void transform_mid_destruct(GfxTransform* t);               // 0x2000d4

struct VertexBuffer;
void vertex_buffer_release(VertexBuffer* vb);   // 0x21682c the buffer's VRAM block freed
// 0x216868 a new main-memory block of stride * count (0x80 aligned) in place of the old one; its address
u8* vertex_buffer_alloc(VertexBuffer* vb, s32 stride, s32 count);
void skin_init(bep<GcmHeapBlock>* skin);        // 0x216900 an empty buffer / skin (render_node.cpp)
void skin_alloc(bep<GcmHeapBlock>* skin, u32 size);   // 0x21690c from VRAM (render_node.cpp)

struct Deletable;
struct DeletableVt {
    void (*dtor)(Deletable* self);
    void (*destroy)(Deletable* self);   // 0x04 deleting destructor
};
struct Deletable {
    bep<const DeletableVt> vt;
};

// what set_targets binds (0x24 bytes)
struct RenderTargets {
    bep<Texture> color[4];   // 0x00
    bep<Texture> depth;      // 0x10
    be<f32> zmin, zmax;      // 0x14
    be<u32> viewport_mode;   // 0x1c 1: the viewport covers the screen layout; 2: the selected size set
    be<u32> scissor_inset;   // 0x20 0: no scissor
};
static_assert(sizeof(RenderTargets) == 0x24);

struct CompiledTechnique;
// the colour/antialiasing state block at gfx+0xbc (0x2c bytes, 0x20c8a0), also the compiled-shader cache's
// owner and the technique being drawn
struct OutputState {
    u8 _00[0x10];
    bep<CompiledTechnique> technique;        // 0x10 the shader's current technique (0x20e1b0)
    u8 _14[0x0c];
    u8 write_r, write_g, write_b, write_a;   // 0x20
    u8 alpha_to_coverage;                    // 0x24
    u8 no_antialiasing;                      // 0x25
    u8 _26[2];
    bep<ps3::CellCgbFragmentProgramConfiguration> fragment;   // 0x28 (null: keep the loaded one)
};
static_assert(sizeof(OutputState) == 0x2c);

struct Gfx {
    bep<assets::PackageLoader> loader;   // 0x000
    bep<ScreenLayout> layouts;           // 0x004 a copy of the layouts header, the first two words cleared
    be<u32> layout_count;                // 0x008
    be<u32> layout_flags;                // 0x00c bit 2: flip on hsync
    be<u32> _010;
    ScreenLayout layout;                 // 0x014 the current one
    be<u32> _034;                        // 0x034 1
    be<f32> persp_znear, persp_zfar;  // 0x038 from gfx_set_perspective
    be<s32> surface_width, surface_height;   // 0x040 the bound surface's size (-1 at first)
    u8 _048, _049[3];
    be<f32> refresh_rate;                // 0x04c 60 (50 on 50 Hz outputs)
    be<f32> matrix_050[16];              // 0x050 identity
    be<f32> _090, _094;
    be<f32> color_098[4];                // 0x098 (1,1,1,1)
    be<u32> _0a8;                        // 0x0a8 2
    be<u32> _0ac, _0b0;
    SharedPtr<void> _0b4;                // 0x0b4
    bep<Deletable> _0bc;                 // 0x0bc a 0x2c-byte object (0x20c8a0)
    assets::RawTree _0c0;                // 0x0c0 (0x30-byte nodes)
    bep<void> _0cc;                      // 0x0cc a 4-byte object (vtable 0x4d8218)
    bep<Texture> default_textures[3];    // 0x0d0 4x4 textures (0x1fc038)
    assets::AssetHandle default_texture; // 0x0dc a texture handle on the null entry
    be<u32> font_count;                  // 0x0e8
    assets::AssetHandle fonts[1];        // 0x0ec
    // the frame's statistics (cleared by 0x1f01c4)
    be<u64> frame_stats_0f8;             // 0x0f8
    be<u32> _100;                        // 0x100
    be<f32> flip_wait;                   // 0x104 seconds the last flip waited for the display (gfx_flip)
    be<s32> const_ring_peak;             // 0x108 the most bytes of the shader-constant ring in use
    be<u32> const_ring_wait_us;          // 0x10c microseconds waited for the SPU to free ring space
    be<u64> frame_stats_110;             // 0x110
    bep<GfxTransform> transform;         // 0x118
    be<u32> frame;                       // 0x11c frames ended (0x1f1910)
    be<f64> _120;                        // 0x120 0.0
    u8 _128, force_targets, _12a[2];     // 0x129 1: set_targets rebinds even when nothing changed
    be<u32> surface_aa;                  // 0x12c
    RenderTargets targets;               // 0x130 (zmax 1, viewport_mode 1 at first)
    be<u32> _154, _158, _15c;
    be<u64> _160, _168;
    be<u32> _170;
    bep<u8> gcm_memory;                  // 0x174 48 MB of main memory, mapped for the RSX
    bep<GcmHeap> main_heap;              // 0x178 the RSX-mapped main memory after the command buffer
    bep<GcmHeap> local_heap;             // 0x17c local video memory
    be<u32> flip_semaphore;              // 0x180
    bep<Texture> display[3];             // 0x184
    be<u32> display_index;               // 0x190 the display buffer drawn to
    bep<GcmHeapBlock> tiles[15];         // 0x194
    bep<GcmHeapBlock> zculls[15];        // 0x1d0 (the slots of 0x1f6e6c)
    bep<u8> frag_taskset;                // 0x20c CellSpursTaskset (0x2900 bytes)
    bep<u8> frag_context;                // 0x210 the task's context save area
    bep<u8> frag_queue;                  // 0x214 CellSpursLFQueue
    bep<u8> frag_buffer;                 // 0x218 its 0x800 entries of 0xe0 bytes
    bep<u8> particle_taskset;            // 0x21c
    bep<u8> particle_context;            // 0x220
    bep<u8> particle_queue;              // 0x224
    bep<u8> particle_buffer;             // 0x228
    bep<GfxReport> report;               // 0x22c
    be<u32> next_label;                  // 0x230 0x41
    be<u32> _234;                        // 0x234 0x40
    be<u32> _238;                        // 0x238 1
    u8 _23c, _23d[3];
    be<f32> clear_color[4];              // 0x240 (0,0,0,1)
    be<f32> matrix_250[16];              // 0x250 identity
    be<f32> matrix_290[16];              // 0x290 identity
    be<f32> matrix_2d0[16];              // 0x2d0 identity
};
GOWC_SIZE(Gfx, 0x310);

extern bep<Gfx> g_gfx;   // 0x6d3150

}  // namespace gowc::render
namespace gowc::assets { struct AssetFactoryParams; }
namespace gowc::render {
// the asset manager's ctxr factory (texture_load_ctxr on the file)
void texture_factory(const assets::AssetFactoryParams* p, bep<assets::AssetObject>* result);   // 0x1f478c

// a render target texture: kind 1 (tiled when large or antialiased)
Texture* gfx_render_target(Gfx* g, s32 width, s32 height, u32 aa, u32 format_index, u32 location);   // 0x1f00f0
void gfx_set_targets(Gfx* g, const RenderTargets* t);   // 0x1f4f90
void output_state_apply(OutputState* s);                // 0x20c580
void gfx_reset_frame_stats(Gfx* g);                     // 0x1f01c4
void gfx_flip_handler(u32 head);                        // 0x1f4958
void gfx_end_draw(Gfx* g);                              // 0x1f48b8 (empty)
void gfx_end_frame_state(Gfx* g);                       // 0x1f1910
void gfx_flip(Gfx* g);                                  // 0x1f6838
Texture* gfx_default_texture(Gfx* g);                   // 0x1f0048 default texture 0 (white)
Texture* gfx_fallback_texture(Gfx* g);                  // 0x1f019c default texture 1 (a shader without one)
Texture* gfx_default_texture_2(Gfx* g);                 // 0x1f0194 default texture 2
f32 gfx_refresh_rate(const Gfx* g);                     // 0x1f0014
bool gfx_is_low_resolution(const Gfx* g);               // 0x1f001c layout width <= 1279
bool gfx_is_narrow(const Gfx* g);                       // 0x1f01a4 layout aspect < 1.77
u8 gfx_flag_048(const Gfx* g);                          // 0x1f0038
void* gfx_chunk_context(const Gfx* g);                  // 0x1f0040 (+0xcc)
void* gfx_default_texture_asset(Gfx* g);                // 0x1f0050
Texture* gfx_create_depth_target(Gfx* g, s32 width, s32 height, u32 aa, u32 location);   // 0x1f00a8
void gfx_font_handle(assets::AssetHandle* out, const Gfx* g, s32 index);                 // 0x1f0204
void gfx_frame_state(Gfx* g);                           // 0x1f5a40 the frame's default RSX state
void gfx_forget_vertex_streams(Gfx* g);                 // 0x1f48cc
u32 gfx_wait_particle_queue(Gfx* g);                    // 0x1f6230 until the particle job queue is empty
void gfx_release_pending_frees(Gfx* g);                 // 0x1f74e4 heaps' end_frame until nothing is pending
// a video-memory block back to its heap in 3 frames (local or main)
void gfx_vram_free(Gfx* g, GcmHeapBlock* b);            // 0x1f4c24
void gfx_apply_state(Gfx* g);                           // 0x1f4d48 the bound output state
void gfx_count_draw(Gfx* g);                            // 0x1f48f8
void gfx_draw_bound_arrays(Gfx* g, s32 primitive, u32 first, u32 count);   // 0x1f5af4 already-bound vertices
void gfx_call_block(Gfx* g, GcmHeapBlock* b);            // 0x1f6118 CELL_GCM CALL into the block
// the 2D projection: matrix_050 from the surface size, then the 3x4 identity camera
void gfx_set_2d(Gfx* g);                                // 0x1fab84
// a 2D projection of the unit square (y flipped), then the identity camera
void gfx_set_ndc(Gfx* g);                               // 0x1fb5a0
// immediate vertices: copy into a main-memory RSX buffer, bind the attributes, draw
void gfx_draw_arrays(Gfx* g, u32 primitive, u64 streams, u16 attributes, const void* verts,
                     u32 count);                        // 0x1f5c48
u32 rgba_to_argb(const be<u32>* rgba);                  // 0x2670fc
// the 2D transform: matrix_050 = m, matrix_2d0 = matrix_290 * m
void gfx_set_matrix(Gfx* g, const be<f32>* m);          // 0x1fa8c8
// the perspective projection from fov (radians): matrix_050, then matrix_2d0 = matrix_290 * matrix_050
void gfx_set_perspective(Gfx* g, const be<f32>* fov, f32 aspect, f32 znear, f32 zfar);   // 0x1fae8c
// the camera from a 4x3 affine transform (12 floats): matrix_250, its z-flipped inverse matrix_290, matrix_2d0
void gfx_set_camera(Gfx* g, const be<f32>* affine);     // 0x1f97e4
// the console font (fonts[font], locked): text at (x, y) in surface pixels
void gfx_draw_text(Gfx* g, const char* text, f32 x, f32 y, u32 font, const be<u32>* color,
                   u32 flags);   // 0x1f0530
// the console font's measure of 'text' (style 100%/100%): out[0] widest line, out[1] height. Returns out
be<f32>* gfx_measure_text(be<f32>* out, Gfx* g, const game::StdString* text, u32 font);   // 0x1f03cc
// fonts[font]'s size field (Font+4) as a float
f32 gfx_font_size(Gfx* g, u32 font);   // 0x1f04b0
// a filled axis-aligned rectangle (debug boxes): corners in surface pixels, two colours
void gfx_fill_rect(Gfx* g, const be<f32>* corner0, const be<f32>* corner1, const be<u32>* color0,
                   u32 a, const be<u32>* color1, u32 b);   // 0x1fa374
// a 2D line in surface pixels (debug overlay): the same font shader as gfx_fill_rect
void gfx_draw_line(Gfx* g, const be<f32>* a, const be<f32>* b, const be<u32>* color);   // 0x1fb86c
// the named render target in the state cache's map<string, Texture*>
Texture* gfx_named_target(OutputState* cache, const char* name);   // 0x203530
// the state cache's (Gfx::_0bc) named-target map<string, shared_ptr<Texture>>: a counted copy of the entry
// for `name` (false: none), and a new entry (0x3cd428 _Insert)
bool gfx_named_target_share(Deletable* cache, const game::StdString* name, SharedPtr<Texture>* out);
void gfx_named_target_add(Deletable* cache, const game::StdString* name, const SharedPtr<Texture>* texture);
// flags: 1 colour, 2 depth, 4 stencil
void gfx_clear(Gfx* g, u32 flags, u32 color, f32 depth, u32 unused, u8 stencil);   // 0x1f585c
void create_screen_targets();   // 0x14db1c
void init_render_passes();      // 0x14e5e4
void gfx_construct(Gfx* g, assets::PackageLoader* loader, const ScreenLayouts* layouts);   // 0x1f7c68
void gfx_destruct(Gfx* g);   // 0x1f94f4 / 0x1f9204
// each named render target in the state cache bound and colour-cleared
void state_cache_clear_targets(Deletable* cache);   // 0x202608
// kind 0: local memory, 1: main; fallback: the other location to try (0 / 1, -1 none); null (and a report)
// when nothing fits
GcmHeapBlock* gfx_vram_alloc(Gfx* g, u32 size, u32 align, u32 kind, s32 fallback);   // 0x1f6a2c
// tiled memory for a render target in a free tile slot (and a zcull slot for depth); *pitch and *height
// come back as the tiled pitch and the height rounded up to 64; null when no slot or memory is free
GcmHeapBlock* gfx_tile_alloc(Gfx* g, bool depth, u32 aa, u32 location, s32 width, be<u32>* height,
                             be<u32>* pitch, bool zcull, s32 cull_start);   // 0x1f6e6c
// the RSX idle, then this block's zcull and tile slots unbound and the block freed in 3 frames
void gfx_tile_free(Gfx* g, GcmHeapBlock* b);   // 0x1f76e0
void gfx_wait_idle(Gfx* g);                    // 0x1f7590
u32 gfx_wait_fragment_queue(Gfx* g);           // 0x1f5ee4
void gfx_set_154(Gfx* g, u32 a, u32 b, u32 c); // 0x1f48bc
u32 swap16(u32 v);                             // 0x1f4908
u32 gfx_take_label(Gfx* g);                    // 0x1f4984
Texture* gfx_current_display(Gfx* g);          // 0x1f499c
Texture* gfx_previous_display(Gfx* g);         // 0x1f60dc
void gfx_set_fog(Gfx* g, s32 mode, f32 start, f32 end, const be<f32>* color);   // 0x1f49b8
u32 gfx_wait_back_end(Gfx* g);                 // 0x1f4a60
u32 gfx_flip_and_wait(Gfx* g);                 // 0x1f7650
be<u32>* gfx_put_jump_hole();                  // 0x1f4bb8
struct GcmHeapStats;
void gfx_heap_stats(Gfx* g, u32 location, GcmHeapStats* s);   // 0x1f4cd8
void gfx_flip_black(Gfx* g);                   // 0x1f6988
struct GfxReport;
void gfx_report_construct(GfxReport* r);       // 0x1f737c
void gfx_report_destruct(GfxReport* r);        // 0x1f7ae8
void texture_destruct(Texture* t);             // 0x1fbfa4 / 0x1fc23c
void texture_destroy(Texture* t);              // 0x1fc2d0 deleting destructor

}  // namespace gowc::render
