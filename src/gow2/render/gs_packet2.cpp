// SuperMedo God of War Collection PC - decompiled GOW2: the GS/VU packet render node's and its shader's vtables
// (GOW1: src/gow1/render/gs_packet.cpp, not built for gow2). The shared node constructor and destructor
// (src/engine/render/gs_packet_node.cpp) name g_gs_packet_vt / g_gs_shader_vt; the gow2 instances of those names
// are GOW2's tables here.
#include "gow1/core/int_format.h"
#include "gow1/render/gs_packet.h"
#include "gow1/render/shader.h"
#include "gow1/render/shader_path.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/model_shader.h"
#include "sdk/gcm_inline.h"

namespace gowc::render {

// GOW2's own versions (src/gow2/render/model_shader2.cpp)
void gow_shader_use_combination2(u32 b0, u32 b1, u32 b2, u32 b3, u32 b4, u32 b5, u32 b6, u32 b7, u32 b8, u32 b9,
                                 u32 b10, u32 b11, u32 b12);   // 0x17ed34
void gcm_set_pass_state2(u32 blend_mode, u32, u32, u32 depth_mask, u32 alpha_sel, u32 separate, u32 depth_test,
                         s32 subpass);   // 0x181640

// the particle techniques' paths and their "made" bytes (GOW1 0x812028..0x812058, gs_packet.cpp)
u8 g_particle_path_ready2;        // @gow2 0083b380
u8 g_blur_particle_path_ready2;   // @gow2 0083b388
ShaderPath g_blur_particle_path2; // @gow2 0083b390
ShaderPath g_particle_path2;      // @gow2 0083b3b0

void gs_shader_bind2(Shader* self, u32 entry);   // 0x3da720 (below)

// GOW1 C++ that GOW2 has as it is (gs_packet.cpp, not built for gow2 yet: link stubs until it is)
void gs_packet_draw(RenderNode* self, const u8* vertex_map);   // GOW2 0x183610
void gs_shader_destruct(Shader* self);                         // GOW2 0x3da524
void gs_shader_destroy(Shader* self);                          // GOW2 0x3da4e0
void gs_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode, ConstWriter* w);   // 0x3da57c
u64 gs_shader_sort_key(Shader* self, u32 data, u64 value);     // GOW2 0x3da554
be<f32>* mesh_node_transform(RenderNode* self);                // GOW2 0x3da468 (render_node.cpp)
void mesh_node_set_transform(RenderNode* self, const be<f32>* m);   // GOW2 0x3da474

const RenderNodeVt g_gs_packet_vt = {   // (GOW2 0x513288, GOW1 0x4d7e48)
    gs_packet_node_destruct, gs_packet_node_destroy, gs_packet_draw, mesh_node_transform, mesh_node_set_transform,
    reinterpret_cast<void (*)(RenderNode*)>(node_stamp_frame),
};

const ShaderVt g_gs_shader_vt = {   // (GOW2 0x5132a8, GOW1 0x4d7e68)
    gs_shader_destruct, gs_shader_destroy, shader_write_no_parameters, gs_shader_set_constants,
    shader_slot_10_nothing, shader_begin_draw, shader_end_draw, GOWC_SHADER_CAN_BATCH(shader_never_batch) gs_shader_bind2,
    gs_shader_begin_pass, gs_shader_end_pass, shader_draw, gs_shader_sort_key,
};

namespace {

void method_or_skip(CellGcmContextData* ctx, u32 method, u32 value) {
    if (ctx->end.get() < ctx->current.get() + 2 && ctx->callback(ctx, 2) != 0) return;
    gcm::method1_unsafe(ctx, method, value);
}

// blending on with {source, destination} factors (one reservation of 5 words, its result not checked)
void blend_on(CellGcmContextData* ctx, u16 sfactor, u16 dfactor) {
    if (ctx->end.get() < ctx->current.get() + 5) ctx->callback(ctx, 5);
    cellGcmSetBlendEnableUnsafe(ctx, 1);
    cellGcmSetBlendFuncUnsafe(ctx, sfactor, dfactor, sfactor, dfactor);
}

constexpr u32 kFuncAdd = 0x80068006, kFuncReverseSubtract = 0x800b800b;   // {rgb, alpha} equations
constexpr u16 kOne = 1, kSrcAlpha = 0x302, kOneMinusSrcAlpha = 0x303;

// a particle technique: blend by pass_kind (0 over, 1 add, 2 subtract; others keep the states), no depth writes,
// alpha test GREATER 0
void particle_bind2(GsPacketShader* sh, ShaderPath* path, u8* ready, const char* fx, u16 over_src, u16 add_src,
                    u16 add_dst) {
    if (!*ready) {
        shader_path_construct(path, fx);
        *ready = 1;   // (the destructor is registered with atexit: not needed by the port)
    }
    shader_use_technique(sh, path,
                         core::int_format("TEXTURE=%d;TCC=%d;TFX=%d", u32(sh->extra_ptr) != 0 ? 1 : 0,
                                          s32(u32(sh->bit10)), s32(u32(sh->bit2))));
    shader_set_vertex_map(sh, u64(2) << 12 | u64(5) << 32, 0x109);   // 0 positions, 3 <- 2, 8 <- texcoord 0
    switch (s32(u32(sh->pass_kind))) {
    case 0:
        method_or_skip(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_BLEND_EQUATION, kFuncAdd);
        blend_on(gCellGcmCurrentContext.get(), over_src, kOneMinusSrcAlpha);
        break;
    case 1:
        method_or_skip(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_BLEND_EQUATION, kFuncAdd);
        blend_on(gCellGcmCurrentContext.get(), add_src, add_dst);
        break;
    case 2:
        method_or_skip(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_BLEND_EQUATION, kFuncReverseSubtract);
        blend_on(gCellGcmCurrentContext.get(), add_src, add_dst);
        break;
    default:
        break;
    }
    method_or_skip(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
    method_or_skip(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 1);
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (ctx->end.get() < ctx->current.get() + 3 && ctx->callback(ctx, 3) != 0) return;
    cellGcmSetAlphaFuncUnsafe(ctx, 0x204 /* GREATER */, 0);
}

}  // namespace

// @gow2 003da720  GOW1 gs_shader_bind 0x3b4a30 (slot 0x20; the same code, but GOW2's pass state takes the depth test,
// on): kind 0 a GOWShader.fx combination and the material pass state; kind 1 / 2 the Particle.fx / BlurParticle.fx
// technique and its blend states
void gs_shader_bind2(Shader* self, u32) {
    auto* sh = static_cast<GsPacketShader*>(self);
    switch (u32(sh->kind)) {
    case 0: {
        gow_shader_use_combination2(0, u32(sh->extra_ptr) != 0 ? 1 : 0, 0, 1, 0, 1, 0, sh->flag_108, sh->flag_109, 0, 0,
                                    u32(sh->pass_kind) == 3 ? 1 : 0, 0);
        // 0 positions, 2 <- stream 1, 3 <- stream 2, 8 <- texcoord 0
        shader_set_vertex_map(sh, u64(1) << 8 | u64(2) << 12 | u64(5) << 32, 0x10d);
        const u32 first = s32(u32(sh->slot)) == 0 ? 1 : 0;
        gcm_set_pass_state2(sh->pass_kind, sh->pass, sh->slot, first, first, 0, 1, -1);
        break;
    }
    case 1:
        particle_bind2(sh, &g_particle_path2, &g_particle_path_ready2, "$/EngineSupport/Shaders/Particle.fx", kOne, kOne,
                       kOne);
        break;
    case 2:
        particle_bind2(sh, &g_blur_particle_path2, &g_blur_particle_path_ready2,
                       "$/EngineSupport/Shaders/BlurParticle.fx", kSrcAlpha, kSrcAlpha, kOne);
        break;
    default:
        break;
    }
}

}  // namespace gowc::render
