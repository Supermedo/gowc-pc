// SuperMedo God of War Collection PC - decompiled GOW1: the renderer's pass callbacks and FlashUI shaders
// (0x14e5e4). The renderer state block holds, per pass, a draw callback (three arguments) and a setup
// callback (five arguments), each stored as {function, invoker, 0}: the invoker (0x3827e0 / 0x382824)
// calls the function with the arguments that follow the callback pointer.
#include <cmath>

#include "gowc/game.h"
#include "gow1/core/crc32.h"
#include "gow1/core/int_format.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/camera.h"
#include "gow1/render/gfx.h"
#include "gow1/render/shader_path.h"
#include "gow1/render/view.h"
#include "sdk/gcm_inline.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/shader.h"
#include "gow1/render/mesh.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"

extern "C" {
namespace gowc::render { void shader_cache_get(); }
extern gowc::u8 g_007d7298[];   // the default shader's tables (shader_hashes.cpp)   // the shader cache's get (state cache, path, combination hash, error text)
// two light values side by side: +0 the light target's level / 128 (draw_system.cpp), +4 the screen
// warp's parameter (1 at first)
extern gowc::be<gowc::f32> g_0052b220[2];
}

namespace gowc::engine { u32 view_packet_new(render::View* v); }   // 0x1a5afc view_packet.cpp

namespace gowc::render {

extern u8 g_renderer_state[0x134980];
// draw_system.cpp
void resolve_bind(u32, Shader* shader, u32);
void resolve_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w);
void fade_bind(u32, Shader* shader, u32);
void fade_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w);
#if GOWC_GAME == 2
// GOW2 0x2411c0 (src/gow2/render/shadow_volume.cpp): its own code, GOW1's is below
void shadow_volume_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w);
#endif

namespace {

// A pass callback is stored as a MemberDelegate (shader.h) the CallbackShader copies: object = the pass
// function, function = the invoker (even: on the PS3 its descriptor, here the address of a cell holding the
// native invoker), adjust 0. call_delegate_with calls the invoker with this = the pass function and the
// shader's arguments; the invoker calls the function with them. 3 arguments: the on_bind/on_write shape
// (user_data, shader, entry); 5: on_constants (user_data, item, kind, mode, writer).
using Fn3 = void(u32, Shader*, u32);
using Fn5 = void(u32, const DrawEntry*, u32, u32, ConstWriter*);

struct Callback {
    be<u32> fn;        // +0x00 the pass function (exe image, below 4 GB)
    be<u32> invoke;    // +0x04 the invoker's cell
    be<u32> _08;       // +0x08 this adjust
};
static_assert(sizeof(Callback) == sizeof(MemberDelegate));

// @gow1 003827e0 @gow2 0041a2b8
void invoke3(void* fn, u32 a, Shader* b, u32 d) { reinterpret_cast<Fn3*>(fn)(a, b, d); }
// @gow1 00382824 @gow2 0041a2fc
void invoke5(void* fn, u32 a, const DrawEntry* b, u32 d, u32 e, ConstWriter* f) {
    reinterpret_cast<Fn5*>(fn)(a, b, d, e, f);
}
// the invokers' cells (the PS3's descriptors)
void (*const g_invoke3_cell)(void*, u32, Shader*, u32) = invoke3;
void (*const g_invoke5_cell)(void*, u32, const DrawEntry*, u32, u32, ConstWriter*) = invoke5;

u8* R(u32 off) { return g_renderer_state + 0x30000 + off; }

template <class F>
void set_callback(u32 off, F* fn, const void* cell) {
    auto* c = reinterpret_cast<Callback*>(R(off));
    c->fn = u32(reinterpret_cast<uintptr_t>(fn));
    c->invoke = u32(reinterpret_cast<uintptr_t>(cell));
    c->_08 = 0;
}
template <class F>
void set3(u32 off, F* fn) { set_callback(off, fn, &g_invoke3_cell); }
template <class F>
void set5(u32 off, F* fn) { set_callback(off, fn, &g_invoke5_cell); }

// ---- the pass callbacks. A bind callback picks the vertex streams the pass's strip uses, the pass's effect
// (the path built on first use in the renderer state, its destructor left to atexit on the PS3: not needed
// here) and a few render states written straight into the command buffer (each left out when the buffer
// cannot make room, as libgcm's inline writers do). A constants callback writes the effect's parameters,
// the name hashes made on first use (flag / hash pairs in the renderer state).

// room for `words` more command words (the context's callback asked when the buffer is full)
bool room(u32 words) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (ctx->end.get() < ctx->current.get() + words) return ctx->callback(ctx, words) == 0;
    return true;
}
void state(u32 method, u32 value) {
    if (room(2)) gcm::method1_unsafe(gCellGcmCurrentContext.get(), method, value);
}

// the effect at R+path_off, its path made on first use (flag at R+flag_off)
ShaderPath* pass_path(u32 flag_off, u32 path_off, const char* fx) {
    auto* path = reinterpret_cast<ShaderPath*>(R(path_off));
    if (*R(flag_off) == 0) {
        shader_path_construct(path, fx);
        *R(flag_off) = 1;
    }
    return path;
}

// a parameter's name hash, made on first use (flag at R+off, hash at R+off+8)
u32 name_hash(u32 off, const char* name) {
    auto* h = reinterpret_cast<be<u32>*>(R(off + 8));
    if (*R(off) == 0) {
        *h = crc::crc32_name(name);
        *R(off) = 1;
    }
    return *h;
}

Texture* rs_texture(u32 off) { return reinterpret_cast<bep<Texture>*>(R(off))->get(); }
f32 rs_float(u32 off) { return *reinterpret_cast<be<f32>*>(R(off)); }
s32 rs_int(u32 off) { return s32(u32(*reinterpret_cast<be<u32>*>(R(off)))); }

// {x, y, 0, 0} as the shader's float4
void put2(ConstWriter* w, u32 hash, f32 x, f32 y) {
    be<f32> v[4];
    v[0] = x;
    v[1] = y;
    *reinterpret_cast<be<u32>*>(&v[2]) = 0;
    *reinterpret_cast<be<u32>*>(&v[3]) = 0;
    const_writer_put16(w, hash, v);
}

// the vertex map of the screen strips: streams 5 (position, texcoord) and attributes 0 and 8
constexpr u64 kStripStreams = u64(5) << 32;
constexpr u16 kStripAttributes = 0x101;

// ==== Downsample.fx (init_passes_1, R+0x30128 / R+0x30140)

// @gow1 00151a70 @gow2 00244428
void downsample_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, kStripStreams, kStripAttributes);
    shader_use_technique(shader, pass_path(GOWC_PICK(0x4810, 0x4818), GOWC_PICK(0x4818, 0x4820), "$/EngineSupport/Shaders/Downsample.fx"), "");
    state(CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
}

// @gow1 0014f5ec @gow2 0024354c  the colour scale (R+0x30c70, two floats), the source (R+0x30c78) and the two pairs of
// tap offsets: one and three texels across, one and three down
void downsample_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w) {
    const u32 source = name_hash(GOWC_PICK(0x4550, 0x4660), "g_SourceTexture");
    const u32 offsets0 = name_hash(GOWC_PICK(0x4560, 0x4670), "g_UVOffsets[0]");
    const u32 offsets1 = name_hash(GOWC_PICK(0x4570, 0x4680), "g_UVOffsets[1]");
    const u32 scale = name_hash(GOWC_PICK(0x4580, 0x4690), "g_ColorScale");
    put2(w, scale, rs_float(GOWC_PICK(0xc70, 0xc80)), rs_float(GOWC_PICK(0xc74, 0xc84)));
    const_writer_put_texture(w, source, rs_texture(GOWC_PICK(0xc78, 0xc88)), 1, 1, 0);
    const s32 w_px = s32(texture_width(rs_texture(GOWC_PICK(0xc78, 0xc88))));
    const f32 height = f32(s32(texture_height(rs_texture(GOWC_PICK(0xc78, 0xc88)))));
    const f32 width = f32(w_px);
    const f32 three_x = 3.0f / width, three_y = 3.0f / height;
    const f32 one_x = 1.0f / width, one_y = 1.0f / height;
    be<f32> o0[4];
    o0[0] = one_x;
    o0[1] = one_y;
    o0[2] = three_x;
    o0[3] = one_y;
    const_writer_put16(w, offsets0, o0);
    be<f32> o1[4];
    o1[0] = one_x;
    o1[1] = three_y;
    o1[2] = three_x;
    o1[3] = three_y;
    const_writer_put16(w, offsets1, o1);
}

// ==== Upsample.fx (R+0x301d0 / R+0x301e8), COLORMOD from R+0x30c68

// @gow1 00151924 @gow2 002442dc
void upsample_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, kStripStreams, kStripAttributes);
    ShaderPath* path = pass_path(GOWC_PICK(0x47e8, 0x47f0), GOWC_PICK(0x47f0, 0x47f8), "$/EngineSupport/Shaders/Upsample.fx");
    shader_use_technique(shader, path, core::int_format("COLORMOD=%d", rs_int(GOWC_PICK(0xc68, 0x838))));
    state(CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
}

// @gow1 00150bd0 @gow2 0024385c  the source (R+0x30c6c), the colour modulation (R+0x3458c) and half a texel of the
// first render target (gfx targets.color[0])
void upsample_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w) {
    const u32 source = name_hash(GOWC_PICK(0x4668, 0x46c0), "g_SourceTexture");
    const u32 uv_offset = name_hash(GOWC_PICK(0x4678, 0x46d0), "g_UVOffset");
    const u32 color_mod = name_hash(GOWC_PICK(0x4688, 0x46e0), "g_ColorMod");
    const_writer_put_texture(w, source, rs_texture(GOWC_PICK(0xc6c, 0x83c)), 1, 1, 0);
    const_writer_put16(w, color_mod, R(GOWC_PICK(0x458c, 0xc70)));
    const Texture* target = g_gfx->targets.color[0].get();
    const s32 width = s32(texture_width(target));
    const f32 height = f32(s32(texture_height(target)));
    put2(w, uv_offset, 0.5f / f32(width), 0.5f / height);
}

// ==== Blur.fx (R+0x30278 / R+0x30290)

// @gow1 001517c0 @gow2 00244178
void blur_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, kStripStreams, kStripAttributes);
    shader_use_technique(shader, pass_path(GOWC_PICK(0x47c0, 0x47c8), GOWC_PICK(0x47c8, 0x47d0), "$/EngineSupport/Shaders/Blur.fx"), "");
    state(CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
}

// @gow1 00150f44 @gow2 0024376c  the tap offset (R+0x34630, two floats) and the source (R+0x3462c)
void blur_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w) {
    const u32 source = name_hash(GOWC_PICK(0x46c8, 0x46a0), "g_SourceTexture");
    const u32 offset = name_hash(GOWC_PICK(0x46d8, 0x46b0), "g_Offset");
    put2(w, offset, rs_float(GOWC_PICK(0x4630, 0xd10)), rs_float(GOWC_PICK(0x4634, 0xd14)));
    const_writer_put_texture(w, source, rs_texture(GOWC_PICK(0x462c, 0xd0c)), 1, 1, 0);
}

// ==== SkyboxBloom.fx (R+0x30320; its constants slot R+0x30338 is the empty 0x14d434)

// @gow1 00153154 @gow2 002452a4  (no vertex streams; attribute 0 only) the add blend equation, blending and alpha test off
void skybox_bloom_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, 0, 1);
    shader_use_technique(shader, pass_path(GOWC_PICK(0x4860, 0x48a0), GOWC_PICK(0x4868, 0x4880), "$/EngineSupport/Shaders/SkyboxBloom.fx"), "");
    state(CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);
    state(CELL_GCM_NV4097_SET_BLEND_ENABLE, 0);
    state(CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
}

// @gow1 0014d434 @gow2 0023fbd4  @gow1 0014d690 @gow2 0023fe30  (nothing: the passes without constants)
void no_constants(u32, const DrawEntry*, u32, u32, ConstWriter*) {}

// ==== Lensflare.fx (init_passes_2, R+0x307f8 / R+0x30810), MODE from R+0x34620

// @gow1 0014fba8 @gow2 002426a4
void lensflare_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, kStripStreams, kStripAttributes);
    ShaderPath* path = pass_path(GOWC_PICK(0x45f8, 0x45e0), GOWC_PICK(0x4600, 0x45e8), "$/EngineSupport/Shaders/Lensflare.fx");
    shader_use_technique(shader, path, core::int_format("MODE=%d", rs_int(GOWC_PICK(0x4620, 0x4608))));
}

// @gow1 0014eaa0 @gow2 002419d4  the flare texture (R+0x30cfc, else the default texture) and, when there is one, the
// brightness texture (R+0x30d00)
void lensflare_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w) {
    const u32 texture = name_hash(GOWC_PICK(0xce0, 0xd18), "g_Texture");
    const u32 brightness = name_hash(GOWC_PICK(0xcf0, 0xd28), "g_BrightnessTexture");
    const Texture* t = rs_texture(GOWC_PICK(0xcfc, 0xd34));
    if (!t) t = gfx_default_texture(g_gfx.get());
    const_writer_put_texture(w, texture, t, 1, 1, 0);
    if (const Texture* b = rs_texture(GOWC_PICK(0xd00, 0xd38))) const_writer_put_texture(w, brightness, b, 1, 1, 0);
}

// ==== Fog.fx (init_passes_3, R+0x303e8 / R+0x30400)

// @gow1 0015141c @gow2 00244014
void fog_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, kStripStreams, kStripAttributes);
    shader_use_technique(shader, pass_path(GOWC_PICK(0x4770, 0x47a0), GOWC_PICK(0x4778, 0x47a8), "$/EngineSupport/Shaders/Fog.fx"), "");
    state(CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
}

// @gow1 00150d60 @gow2 00242b00  the scene (R+0x346c4, else the default texture; unclamped), the fog texture
// (R+0x30774) and half a texel of it
void fog_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w) {
    const u32 texture = name_hash(GOWC_PICK(0x4698, 0x4618), "g_Texture");
    const u32 fog = name_hash(GOWC_PICK(0x46a8, 0x4628), "g_FogTexture");
    const u32 offset = name_hash(GOWC_PICK(0x46b8, 0x4638), "gFogScreenOffset");
    const Texture* t = rs_texture(GOWC_PICK(0x46c4, 0x4644));
    if (!t) t = gfx_default_texture(g_gfx.get());
    const_writer_put_texture(w, texture, t, 0, 0, 0);
    const_writer_put_texture(w, fog, rs_texture(0x774), 1, 1, 0);
    const s32 width = s32(texture_width(rs_texture(0x774)));
    const f32 height = f32(s32(texture_height(rs_texture(0x774))));
    put2(w, offset, 0.5f / f32(width), 0.5f / height);
}

// ==== FSWarp.fx (init_passes_4, R+0x30490 / R+0x304a8)

// @gow1 001512b8 @gow2 00243eb0
void fswarp_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, kStripStreams, kStripAttributes);
    shader_use_technique(shader, pass_path(GOWC_PICK(0x4748, 0x4778), GOWC_PICK(0x4750, 0x4780), "$/EngineSupport/Shaders/FSWarp.fx"), "");
    state(CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
}

// @gow1 0014f4b8 @gow2 002423ec  the warped texture (R+0x3454c, else the default texture) and {g_0052b224, 0, 0, 0}
void fswarp_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w) {
    const u32 texture = name_hash(GOWC_PICK(0x4530, 0x4568), "g_Texture");
    const u32 params = name_hash(GOWC_PICK(0x4540, 0x4578), "g_Parameters");
    const Texture* t = rs_texture(GOWC_PICK(0x454c, 0x4584));
    if (!t) t = gfx_default_texture(g_gfx.get());
    const_writer_put_texture(w, texture, t, 1, 1, 0);
    be<f32> v[4];
    v[0] = f32(g_0052b220[1]);
    *reinterpret_cast<be<u32>*>(&v[1]) = 0;
    *reinterpret_cast<be<u32>*>(&v[2]) = 0;
    *reinterpret_cast<be<u32>*>(&v[3]) = 0;
    const_writer_put16(w, params, v);
}

// ==== CameraFilter.fx (init_passes_5, R+0x30538; no constants callback)

// @gow1 00151580 @gow2 00243c70  (streams 0x2000, attributes 0 and 3) depth test, depth writes and alpha test off
void camera_filter_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, 0x2000, 9);
    shader_use_technique(shader, pass_path(GOWC_PICK(0x4798, 0x4750), GOWC_PICK(0x47a0, 0x4758), "$/EngineSupport/Shaders/CameraFilter.fx"), "");
    state(CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, 0);
    state(CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
    state(CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
}

// ==== ApplyShadow.fx / ShadowVolume.fx (init_passes_7)

// @gow1 0014fad8 @gow2 002425d4  MODE from R+0x345f0
void apply_shadow_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, 0, 1);
    ShaderPath* path = pass_path(GOWC_PICK(0x45c8, 0x45b0), GOWC_PICK(0x45d0, 0x45b8), "$/EngineSupport/Shaders/ApplyShadow.fx");
    shader_use_technique(shader, path, core::int_format("MODE=%d", rs_int(GOWC_PICK(0x45f0, 0x45d8))));
}

// @gow1 0014fa24 @gow2 00242520
void shadow_volume_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, 0, 1);
    shader_use_technique(shader, pass_path(GOWC_PICK(0x45a0, 0x4588), GOWC_PICK(0x45a8, 0x4590), "$/EngineSupport/Shaders/ShadowVolume.fx"), "");
}

#if GOWC_GAME == 1
// @gow1 0015046c  the viewport's GS projection (from a new view packet) and its first camera's world ->
// camera matrix: the camera's cached inverse (+0xb0) is rebuilt when its matrix is newer (+0x68 against
// +0xf0; dirty set). The matrix is the world one when the camera follows a joint (brought up to date
// first), else its local one. An empty camera ring reads a null camera, as the PS3 code does.
void shadow_volume_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w) {
    auto* viewport = static_cast<View*>(engine::find_named("The_Viewport"));
    const u32 packet = engine::view_packet_new(viewport);
    engine::Mat4 projection;
    gs_draw_projection(ptr<u8>(packet), 0, &projection);
    ViewLink* first = viewport->cameras.next.get();
    engine::Camera* cam = nullptr;
    if (reinterpret_cast<ViewRing*>(first) != &viewport->cameras) cam = first->camera.get();
    const engine::Mat4* m = &cam->local;
    if (s16(cam->joint) != engine::kJointNone) {
        if (u64(cam->stamp) != u64(engine::g_xform_stamp)) engine::node_update_world(cam, engine::g_xform_stamp);
        m = &cam->world;
    }
    const u64 stamp = cam->stamp;
    if (u64(cam->_f0) < stamp) {
        cam->_f0 = stamp;
        engine::Mat4 inv;
        mat4_inverse_rigid(&inv, m);
        cam->projection = inv;
        cam->dirty = 1;
    }
    const u32 proj_hash = name_hash(0x4638, "g_Projection");
    const_writer_put64(w, proj_hash, &projection);
    const u32 xform_hash = name_hash(0x4648, "g_Transform");
    const_writer_put64(w, xform_hash, &cam->projection);
}
#endif

// @gow1 0014d3fc @gow2 0023fb9c
void init_passes_0() {
    set3(0x080, resolve_bind);
    set5(0x098, resolve_constants);
}

// @gow1 0014d438 @gow2 0023fbd8
void init_passes_1() {
    set3(0x128, downsample_bind);
    set5(0x140, downsample_constants);
    set3(0x1d0, upsample_bind);
    set5(0x1e8, upsample_constants);
    set3(0x278, blur_bind);
    set5(0x290, blur_constants);
    set3(0x320, skybox_bloom_bind);
    set5(0x338, no_constants);
}

// the four small textures a pass uses (64, 16, 4 and 1 pixels square)
const u32 kPassTextureSizes[4] = {0x40, 0x10, 4, 1};   // @gow1 004781a0 @gow2 004be630

// @gow1 0014da44 @gow2 002401e4
void init_passes_2() {
    set3(0x7f8, lensflare_bind);
    set5(0x810, lensflare_constants);
    for (u32 i = 0; i < 4; ++i) {
        const s32 s = s32(kPassTextureSizes[i]);
        *reinterpret_cast<bep<Texture>*>(R(0x828 + i * 4)) = texture_create(s, s, 1, 0, 1, 0, 0, nullptr);
    }
}

// @gow1 0014d5c4 @gow2 0023fd64
void init_passes_3() {
    set3(0x3e8, fog_bind);
    set5(0x400, fog_constants);
}

// @gow1 0014d5fc @gow2 0023fd9c
void init_passes_4() {
    set3(0x490, fswarp_bind);
    set5(0x4a8, fswarp_constants);
}

// @gow1 0014d634 @gow2 0023fdd4
void init_passes_5() { set3(0x538, camera_filter_bind); }

// @gow1 0014d658 @gow2 0023fdf8
void init_passes_6() {
    set3(0x5e0, fade_bind);
    set5(0x5f8, fade_constants);
}

// @gow1 0014d694 @gow2 0023fe34
void init_passes_7() {
    set3(0x688, apply_shadow_bind);
    set5(0x6a0, no_constants);
    set3(0x730, shadow_volume_bind);
    set5(0x748, shadow_volume_constants);
}

}  // namespace

// the FlashUI shader for a combination of its UV options
// @gow1 0021349c @gow2 0017fb28
void* flash_ui_shader(u32 correct_uv, u32 clamp_u, u32 clamp_v) {
    // a function-local static in the default shader's table block (guard +0x2058, object +0x2060)
    u8* tables = g_007d7298;
    auto* path = reinterpret_cast<ShaderPath*>(tables + 0x2060);
    if (!tables[0x2058]) {
        shader_path_construct(path, "$/EngineSupport/Shaders/FlashUI.fx");
        tables[0x2058] = 1;   // (its destructor is registered with atexit: not needed by the port)
    }
    // uv_options[CORRECTUV][CLAMPU][CLAMPV]
    const u32 hash = *reinterpret_cast<be<u32>*>(tables + 0x2028 + ((correct_uv * 2 + clamp_u) * 2 + clamp_v) * 4);
    return shader_cache_get(g_gfx->_0bc.get(), path, hash,
        "[Unknown combination string, disable USE_PRECALCULATED_SHADER_CRCS in CGOWShader.cpp]");
}

// @gow1 0014e5e4 @gow2 00240e7c
void init_render_passes() {
    init_passes_0();
    init_passes_1();
    init_passes_2();
    init_passes_3();
    init_passes_4();
    init_passes_5();
    init_passes_6();
    init_passes_7();
    // eight FlashUI shaders, one per UV combination, at R+0x308e0 (GOW2 R+0x308e8; 0x80 apart)
    for (u32 a = 0; a < 2; ++a)
        for (u32 b = 0; b < 2; ++b)
            for (u32 c = 0; c < 2; ++c)
                *reinterpret_cast<bep<void>*>(R(GOWC_PICK(0x8e0, 0x8e8) + ((a * 4 + b * 2 + c) << 7))) = flash_ui_shader(a, b, c);
}

// =========================================================================================================
// the flare passes: a screen-space quad, the down-sample chain and the flare itself

void vertex_format_init(VertexFormat* f, u32 base_vertex);   // 0x216c04 (mesh.cpp)

namespace {

// one vertex of the pass quad (0x24 bytes): position, colour, texture coordinate
struct PassVertex {
    be<f32> pos[3];     // 0x00
    be<f32> color[4];   // 0x0c
    be<f32> uv[2];      // 0x1c
};
static_assert(sizeof(PassVertex) == 0x24);

void pass_vertex(PassVertex* v, f32 x, f32 y, f32 z, const be<f32>* color, f32 u, f32 t) {
    v->pos[0] = x; v->pos[1] = y; v->pos[2] = z;
    for (int i = 0; i < 4; ++i) v->color[i] = f32(color[i]);
    v->uv[0] = u; v->uv[1] = t;
}
}  // namespace

// @gow1 0014ebc0 @gow2 00241af4  a quad drawn with the pass shader R+0x30780: corners lo = (x0, y0, z) and hi = (x1, y1),
// texture rectangle uv = (u0, v0, u1, v1), one colour; a strip of four vertices (x0,y1) (x1,y1) (x0,y0) (x1,y0)
void pass_quad(const be<f32>* lo, const be<f32>* hi, const be<f32>* uv, const be<f32>* color) {
    VertexBuffer vb;
    skin_init(&vb.block);
    auto* p = reinterpret_cast<PassVertex*>(vertex_buffer_alloc(&vb, 0x24, 4));
    const f32 z = lo[2];
    pass_vertex(&p[0], lo[0], hi[1], z, color, uv[0], uv[1]);
    pass_vertex(&p[1], hi[0], hi[1], z, color, uv[2], uv[1]);
    pass_vertex(&p[2], lo[0], lo[1], z, color, uv[0], uv[3]);
    pass_vertex(&p[3], hi[0], lo[1], z, color, uv[2], uv[3]);
    VertexFormat format;
    vertex_format_init(&format, 0);
    vertex_format_set_stream(&format, 0, 0, 0x24, 1, &vb);      // position: float3
    vertex_format_set_stream(&format, 2, 0xc, 0x24, 2, &vb);    // colour: float4
    vertex_format_set_stream(&format, 5, 0x1c, 0x24, 0, &vb);   // texcoord: float2
    auto* shader = reinterpret_cast<Shader*>(R(0x780));
    shader->vt->slot_1c(shader, 0);   // the PS3 calls callback_shader_bind 0x211ec8 directly (file-local in shader.cpp)
    shader_begin_draw(shader);
    u8 map[0x0c];   // streams: attribute 0 <- 0, 3 <- 2, 8 <- 5; attributes 0, 3 and 8 read
    *reinterpret_cast<be<u64>*>(map) = 0x500002000ull;
    *reinterpret_cast<be<u16>*>(map + 8) = 0x109;
    gfx_bind_vertex_streams(g_gfx.get(), map, &format, 0x500002000ull, 0);
    gfx_forget_vertex_streams(g_gfx.get());
    gfx_draw_bound_arrays(g_gfx.get(), 1, 0, 4);
    shader_end_draw(shader);
    vertex_buffer_release(&vb);
}

// @gow1 0014e764 @gow2 0024112c  one down-sample step: `src` scaled by (sx, sy) into `dst` with the pass shader R+0x300b0
void pass_downsample(f32 sx, f32 sy, u32 src, u32 dst) {
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0xc78, 0xc88))) = src;
    *reinterpret_cast<be<f32>*>(R(GOWC_PICK(0xc74, 0xc84))) = sy;
    *reinterpret_cast<be<f32>*>(R(GOWC_PICK(0xc70, 0xc80))) = sx;
    RenderTargets t{};
    t.color[0] = ptr<Texture>(dst);
    t.zmin = 0.0f;
    t.zmax = 1.0f;
    gfx_set_targets(g_gfx.get(), &t);
    draw_with_shader(g_draw_context.get(), reinterpret_cast<Shader*>(R(0xb0)));
}

void resolve_strip(Shader* shader, u32 split, const be<f32>* u, const be<f32>* v, void* split_arg,
                   const be<f32>* color, f32 z);   // 0x14ddbc draw_system.cpp
#if GOWC_GAME == 2
void resolve_strip2(Shader* shader, u32 split, const be<f32>* u, const be<f32>* v, const be<f32>* split_arg,
                    const be<f32>* color, f32 z);   // GOW2 0x24055c (src/gow2/render/draw_system.cpp)
#endif

// `src` copied into `dst` with the colour pass R+0x30158 (COLORMOD 0)
// @gow1 0014e6d4 @gow2 00240fec
void pass_copy(u32 src, u32 dst) {
    RenderTargets t{};
    t.color[0] = ptr<Texture>(dst);
    t.zmax = 1.0f;
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0xc6c, 0x83c))) = src;
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0xc68, 0x838))) = 0;
    t.zmin = 0.0f;
    gfx_set_targets(g_gfx.get(), &t);
    draw_with_shader(g_draw_context.get(), reinterpret_cast<Shader*>(R(0x158)));
}

// the pass shader R+0x302a8 drawn into colour `color`, depth `depth`
// @gow1 0014f80c @gow2 00240f6c
void pass_draw_2a8(u32 color, u32 depth) {
    RenderTargets t{};
    t.color[0] = ptr<Texture>(color);
    t.zmax = 1.0f;
    t.depth = ptr<Texture>(depth);
    t.zmin = 0.0f;
    gfx_set_targets(g_gfx.get(), &t);
    draw_with_shader(g_draw_context.get(), reinterpret_cast<Shader*>(R(0x2a8)));
}

// `src` into `dst` with the colour pass (COLORMOD 2) as a resolve strip over the whole texture
// @gow1 0014f88c @gow2 00240a74
void pass_copy_strip(u32 src, u32 dst, void* split_arg, const be<f32>* color) {
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0xc6c, 0x83c))) = src;
    RenderTargets t{};
    t.color[0] = ptr<Texture>(dst);
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0xc68, 0x838))) = 2;
    t.zmin = 0.0f;
    t.zmax = 1.0f;
    gfx_set_targets(g_gfx.get(), &t);
    const be<f32> u[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    const be<f32> v[4] = {0.0f, 1.0f, 0.0f, 1.0f};
#if GOWC_GAME == 2
    resolve_strip2(reinterpret_cast<Shader*>(R(0x158)), 1, u, v, static_cast<const be<f32>*>(split_arg), color, 0.0f);
#else
    resolve_strip(reinterpret_cast<Shader*>(R(0x158)), 1, u, v, split_arg, color, 0.0f);
#endif
}

// `src` into `dst` with the colour pass in mode `mode`, modulated by `mod` (R+0x3458c)
// @gow1 0014f974 @gow2 0024107c
void pass_copy_modulated(u32 src, u32 dst, u32 mode, const be<f32>* mod) {
    RenderTargets t{};
    t.color[0] = ptr<Texture>(dst);
    t.zmax = 1.0f;
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0xc68, 0x838))) = mode;
    auto* m = reinterpret_cast<be<f32>*>(R(GOWC_PICK(0x458c, 0xc70)));
    m[0] = f32(mod[0]);
    m[1] = f32(mod[1]);
    m[2] = f32(mod[2]);
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0xc6c, 0x83c))) = src;
    m[3] = f32(mod[3]);
    t.zmin = 0.0f;
    gfx_set_targets(g_gfx.get(), &t);
    draw_with_shader(g_draw_context.get(), reinterpret_cast<Shader*>(R(0x158)));
}

// @gow1 0015289c @gow2 00246680  the flare's occlusion mask for the screen rectangle lo..hi (-1..1, y up): the rectangle
// is drawn black without the depth test and white with it into the current target, then the target is
// copied as a full-screen quad into R+0x30828's first target (texture coordinates the rectangle's) and
// down-sampled along the chain R+0x30828..0x30834
void flare_occlusion(const be<f32>* lo, const be<f32>* hi) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    cellGcmSetAlphaTestEnable(ctx, 0);
    cellGcmSetBlendEquation(ctx, 0x8006, 0x8006);   // FUNC_ADD
    cellGcmSetBlendEnable(gCellGcmCurrentContext.get(), 0);
    cellGcmSetDepthMask(gCellGcmCurrentContext.get(), 0);
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0x4620, 0x4608))) = 0;
    cellGcmSetDepthTestEnable(gCellGcmCurrentContext.get(), 0);
    be<f32> uv[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    be<f32> black[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    pass_quad(lo, hi, uv, black);
    cellGcmSetDepthTestEnable(gCellGcmCurrentContext.get(), 1);
    be<f32> white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    pass_quad(lo, hi, uv, white);
    cellGcmSetDepthTestEnable(gCellGcmCurrentContext.get(), 0);

    RenderTargets t{};
    t.color[0] = reinterpret_cast<bep<Texture>*>(R(0x828))->get();
    t.zmin = 0.0f;
    t.zmax = 1.0f;
    gfx_set_targets(g_gfx.get(), &t);
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0xcfc, 0xd34))) = u32(*reinterpret_cast<be<u32>*>(R(0x768)));
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0x4620, 0x4608))) = 1;
    const be<f32> screen_lo[4] = {-1.0f, 1.0f, 0.0f, 1.0f};
    const be<f32> screen_hi[4] = {1.0f, -1.0f, 0.0f, 1.0f};
    const be<f32> rect_uv[4] = {std::fmaf(lo[0], 0.5f, 0.5f), std::fmaf(lo[1], -0.5f, 0.5f),
                                std::fmaf(hi[0], 0.5f, 0.5f), std::fmaf(hi[1], -0.5f, 0.5f)};
    pass_quad(screen_lo, screen_hi, rect_uv, white);
    const auto* chain = reinterpret_cast<const be<u32>*>(R(0x828));
    for (int i = 0; i < 3; ++i) pass_downsample(1.0f, 1.0f, chain[i], chain[i + 1]);
}

// @gow1 00152de0 @gow2 00246bc4  a lens flare: its occlusion (flare_occlusion over lo..hi), then the flare texture
// (flare + 0x70) drawn additively over R+0x30768 (depth R+0x3076c) as a quad of half size (hw, hh) around
// `centre`, colour (1, 1, 1, alpha); R+0x30d00 gets the chain's last target (the occlusion amount)
void flare_draw(const u8* flare, const be<f32>* lo, const be<f32>* hi, f32 alpha, const be<f32>* centre,
                f32 hw, f32 hh) {
    flare_occlusion(lo, hi);
    RenderTargets t{};
    t.color[0] = reinterpret_cast<bep<Texture>*>(R(0x768))->get();
    t.depth = reinterpret_cast<bep<Texture>*>(R(0x76c))->get();
    t.zmin = 0.0f;
    t.zmax = 1.0f;
    gfx_set_targets(g_gfx.get(), &t);
    cellGcmSetDepthTestEnable(gCellGcmCurrentContext.get(), 0);
    cellGcmSetDepthMask(gCellGcmCurrentContext.get(), 0);
    cellGcmSetBlendEquation(gCellGcmCurrentContext.get(), 0x8006, 0x8006);
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    cellGcmReserveMethodSize(ctx, 5);
    cellGcmSetBlendEnableUnsafe(ctx, 1);
    cellGcmSetBlendFuncUnsafe(gCellGcmCurrentContext.get(), 1, 1, 1, 1);   // ONE, ONE
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0x4620, 0x4608))) = 2;
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0xcfc, 0xd34))) = u32(*reinterpret_cast<const be<u32>*>(flare + 0x70));
    *reinterpret_cast<be<u32>*>(R(GOWC_PICK(0xd00, 0xd38))) = u32(*reinterpret_cast<be<u32>*>(R(0x834)));
    const f32 cx = centre[0], cy = centre[1], cz = centre[2];
    const be<f32> qlo[4] = {cx - hw, cy - hh, cz, 1.0f};
    const be<f32> qhi[4] = {cx + hw, cy + hh, cz, 1.0f};
    const be<f32> uv[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    const be<f32> color[4] = {1.0f, 1.0f, 1.0f, alpha};
    pass_quad(qlo, qhi, uv, color);
}

}  // namespace gowc::render
