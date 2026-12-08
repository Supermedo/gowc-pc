// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the resolve and fade passes' shader
// callbacks (moved from src/gow1/render/draw_system.cpp; the renderer-state offsets by GOWC_PICK).
#include "gowc/game.h"
#include "gow1/core/crc32.h"
#include "gow1/core/int_format.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "gow1/render/shader.h"
#include "gow1/render/shader_path.h"
#include "gow1/render/view.h"
#include "sdk/gcm_inline.h"

extern "C" {
extern gowc::be<gowc::f32> g_0052b220;   // the light level / 128 (GOW2 0x56b8a8)
}

namespace gowc::render {

extern u8 g_renderer_state[];

namespace {
// a command left out when the command buffer cannot make room (as libgcm's inline writers do)
bool gcm_room_sp(u32 words) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (ctx->end.get() < ctx->current.get() + words) return ctx->callback(ctx, words) == 0;
    return true;
}
}  // namespace

// @gow1 0015339c @gow2 002475b8  the resolve shader's bind (its on_bind, R+0x30080, set by init_passes_0): positions,
// colour and texcoord streams; the Resolve.fx technique for mode 3 with the pass's fog flags (R+0x30838,
// R+0x30864); alpha test and depth writes off, blending added but off. The path is made on first use
// (R+0x34888 / R+0x34890; the PS3 registers its destructor 0x155704 at exit).
void resolve_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, u64(5) << 32 | 0x2000, 0x109);
    u8* r = g_renderer_state;
    auto* path = reinterpret_cast<ShaderPath*>(r + GOWC_PICK(0x34890, 0x34860));
    if (r[GOWC_PICK(0x34888, 0x348b0)] == 0) {
        shader_path_construct(path, "$/EngineSupport/Shaders/Resolve.fx");
        r[GOWC_PICK(0x34888, 0x348b0)] = 1;
    }
    shader_use_technique(shader, path,
                         core::int_format("RESOLVEMODE=%d;FOGONLYRESOLVE=%d;SEP_FOGBACKPLANE=%d", 3,
                                          u32(r[GOWC_PICK(0x30838, 0x30840)]), u32(r[GOWC_PICK(0x30864, 0x3086c)])));
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (gcm_room_sp(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
    if (gcm_room_sp(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 1);
    if (gcm_room_sp(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);
    if (gcm_room_sp(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_BLEND_ENABLE, 0);
}

// @gow1 0014e7f8 @gow2 002415d0  the resolve shader's constants (its on_constants, R+0x30098): the scene colour as both
// source textures (when there is one), the depth target, the fog parameters from the viewport's depth
// scale with the light level (0x52b220) last, and the texel sizes resolve_pass filled. The name hashes are
// made on first use (flag / hash pairs at R+0x30c80..0x30cd8).
void resolve_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w) {
    u8* r = g_renderer_state + 0x30000;
    auto hash = [r](u32 off, const char* name) -> u32 {
        auto* h = reinterpret_cast<be<u32>*>(r + off + 8);
        if (r[off] == 0) {
            *h = crc::crc32_name(name);
            r[off] = 1;
        }
        return *h;
    };
    const u32 source = hash(GOWC_PICK(0xc80, 0xcb0), "g_SourceTexture");
    const u32 source2 = hash(GOWC_PICK(0xc90, 0xcc0), "g_SourceTexture2");
    const u32 depth = hash(GOWC_PICK(0xca0, 0xcd0), "g_DepthBuffer");
    const u32 fog = hash(GOWC_PICK(0xcb0, 0xce0), "g_FogParameters");
    const u32 width = hash(GOWC_PICK(0xcc0, 0xcf0), "g_ResolveParametersWidth");
    const u32 height = hash(GOWC_PICK(0xcd0, 0xd00), "g_ResolveParametersHeight");
    auto texture = [r](u32 off) { return reinterpret_cast<bep<Texture>*>(r + off)->get(); };
    if (texture(GOWC_PICK(0x83c, 0x844))) {
        const_writer_put_texture(w, source, texture(GOWC_PICK(0x83c, 0x844)), 1, 1, 0);
        const_writer_put_texture(w, source2, texture(GOWC_PICK(0x83c, 0x844)), 1, 1, 0);
    }
    const_writer_put_texture(w, depth, texture(GOWC_PICK(0x840, 0x848)), 1, 1, 0);
    auto* viewport = static_cast<View*>(engine::find_named("The_Viewport"));
    const f32 fog_near = 32767.0f / (f32(viewport->zscale) * -16.0f) + 1.0f;
    be<f32> params[4];
    params[0] = fog_near;
    params[1] = 1.0f - fog_near;
    *reinterpret_cast<be<u32>*>(&params[2]) = 0;
    params[3] = f32(g_0052b220);
    const_writer_put16(w, fog, params);
    const_writer_put16(w, width, r + GOWC_PICK(0x844, 0x84c));
    const_writer_put16(w, height, r + GOWC_PICK(0x854, 0x85c));
}

// @gow1 0014d3f8 @gow2 0023fb98  told when a level is unloaded (the level queue): nothing
void level_unloaded_nop(engine::ObjClass*) {}

// ==== the fade pass (its callbacks at R+0x305e0 / R+0x305f8, set by init_passes_6): Fade.fx in mode
// R+0x3450c over the screen, blending the fade colour with the last frame

// @gow1 0015257c @gow2 002454ec  the fade shader's bind: the Fade.fx technique (path made on first use, R+0x34838 /
// R+0x34840; the PS3 registers its destructor 0x15554c at exit); depth test and writes and alpha test off,
// blending added but off
void fade_bind(u32, Shader* shader, u32) {
    shader_set_vertex_map(shader, u64(5) << 32, 0x101);
    u8* r = g_renderer_state;
    auto* path = reinterpret_cast<ShaderPath*>(r + GOWC_PICK(0x34840, 0x348b0));
    if (r[GOWC_PICK(0x34838, 0x348a8)] == 0) {
        shader_path_construct(path, "$/EngineSupport/Shaders/Fade.fx");
        r[GOWC_PICK(0x34838, 0x348a8)] = 1;
    }
    shader_use_technique(shader, path, core::int_format("MODE=%d", s32(*reinterpret_cast<be<s32>*>(r + GOWC_PICK(0x3450c, 0x34544)))));
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (gcm_room_sp(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, 0);
    if (gcm_room_sp(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
    if (gcm_room_sp(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
    if (gcm_room_sp(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_BLEND_EQUATION, 0x80068006);
    if (gcm_room_sp(2)) gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_BLEND_ENABLE, 0);
}

// @gow1 00151034 @gow2 002439ec  the fade shader's constants: the fade colour (R+0x34654) and source texture (R+0x30768),
// the last frame's colour (R+0x34510), the previous display buffer and its zoom (R+0x34520), and half a
// texel of the current layout (full or safe size, by gfx +0x34) as the UV offset. Name hashes on first
// use (flag / hash pairs at R+0x346e8..0x34740).
void fade_constants(u32, const DrawEntry*, u32, u32, ConstWriter* w) {
    u8* r = g_renderer_state + 0x30000;
    auto hash = [r](u32 off, const char* name) -> u32 {
        auto* h = reinterpret_cast<be<u32>*>(r + off + 8);
        if (r[off] == 0) {
            *h = crc::crc32_name(name);
            r[off] = 1;
        }
        return *h;
    };
    const u32 color = hash(GOWC_PICK(0x46e8, 0x46f0), "g_Color");
    const u32 source = hash(GOWC_PICK(0x46f8, 0x4700), "g_Source");
    const u32 last_color = hash(GOWC_PICK(0x4708, 0x4710), "g_LastFrameColor");
    const u32 last_source = hash(GOWC_PICK(0x4718, 0x4720), "g_LastFrameSource");
    const u32 last_zoom = hash(GOWC_PICK(0x4728, 0x4730), "g_LastFrameZoom");
    const u32 uv_offset = hash(GOWC_PICK(0x4738, 0x4740), "g_UVOffset");
    const_writer_put16(w, color, r + GOWC_PICK(0x4654, 0x4648));
    const_writer_put_texture(w, source, reinterpret_cast<bep<Texture>*>(r + 0x768)->get(), 1, 1, 0);
    const_writer_put16(w, last_color, r + GOWC_PICK(0x4510, 0x4548));
    const_writer_put_texture(w, last_source, gfx_previous_display(g_gfx.get()), 1, 1, 0);
    const_writer_put16(w, last_zoom, r + GOWC_PICK(0x4520, 0x4558));
    Gfx* g = g_gfx.get();
    const u32 i = g->_034;   // 0: the full layout size, 1: the title-safe one
    be<f32> uv[4];
    uv[0] = 0.5f / f32(s32(u32((&g->layout.width)[i])));
    uv[1] = 0.5f / f32(s32(u32((&g->layout.height)[i])));
    *reinterpret_cast<be<u32>*>(&uv[2]) = 0;
    *reinterpret_cast<be<u32>*>(&uv[3]) = 0;
    const_writer_put16(w, uv_offset, uv);
}

}  // namespace gowc::render
