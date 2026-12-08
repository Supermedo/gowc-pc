// SuperMedo God of War Collection PC - decompiled GOW2: the ModelShader pass (GOW1 src/gow1/render/shader_gow1.cpp
// model_shader_begin_pass 0x21406c) and its blend / depth / alpha state (GOW1 gcm_set_pass_state 0x21ff14, shader.cpp).
// GOW2's material has two passes (two_sided / no_alpha_select at +0xcc / +0xcd, GOW1 three: +0x12c / +0x12d); its pass
// state takes the depth-test enable as an argument (the model shader passes 1) and drops GOW1's kind 4 (no depth) case
// and the alpha-test skip of subpass -1.
#include "gow1/render/shader.h"

#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include <initializer_list>

#include "gow1/render/mesh.h"
#include "gow1/render/model_shader.h"
#include "gow1/render/shader_path.h"
#include "sdk/gcm_inline.h"

extern "C" {
// GOWShader.fx's tables (GOW1 0x7d7298, the shared shader_hashes.cpp fills them): the combination hashes from +0x1028
extern gowc::u8 g_006b6490[];
extern gowc::u8 g_006b84d8[];   // set: the shaders skip the alpha test (GOW1 0x7d92e0 = the tables + 0x2048)
extern gowc::u8 g_006b8660[];   // the pass's two GOWShader option bits (GOW1 0x7d9468 = the tables + 0x21d0)
}

namespace gowc::render {

namespace {

// a draw item's material (DrawEntry::_08): two passes of 0x60 bytes (GOW1 three)
struct DrawMaterialPass2 {
    be<u32> flags;             // 0x00
    be<u32> texture;           // 0x04 the texture (null: the default one)
    be<f32> color[4];          // 0x08
    u8 _18[0x20];              // 0x18
    be<u32> blend_mode;        // 0x38
    u8 _3c[0x1c];              // 0x3c
    be<f32> frozen;            // 0x58 > 0: FROZEN_EFFECT
    u8 options;                // 0x5c the record's option bits (ANDed with the sort key's)
    u8 depth_write;            // 0x5d
    u8 _5e[2];
};
static_assert(sizeof(DrawMaterialPass2) == 0x60);
struct DrawMaterial2 {
    be<u32> kind;                    // 0x000
    be<u32> _04;                     // 0x004
    be<u32> _08;                     // 0x008
    DrawMaterialPass2 passes[2];     // 0x00c
    u8 two_sided;                    // 0x0cc pass state 'separate' is its inverse
    u8 no_alpha_select;              // 0x0cd alpha select 0 instead of the depth mask
};
static_assert(offsetof(DrawMaterial2, two_sided) == 0xcc);

u32 table_word2(u32 off) { return *reinterpret_cast<const be<u32>*>(g_006b6490 + off); }

void method1_or_skip2(CellGcmContextData* ctx, u32 method, u32 value) {
    if (ctx->end.get() < ctx->current.get() + 2 && ctx->callback(ctx, 2) != 0) return;
    gcm::method1_unsafe(ctx, method, value);
}

bool alpha_func2(CellGcmContextData* ctx, u32 func, u32 ref) {
    if (ctx->end.get() < ctx->current.get() + 3 && ctx->callback(ctx, 3) != 0) return false;
    cellGcmSetAlphaFuncUnsafe(ctx, func, ref);
    return true;
}

}  // namespace

// @gow2 00181640  GOW1 gcm_set_pass_state 0x21ff14: blend (1 FUNC_ADD over ONE, 2 REVERSE_SUBTRACT, else ADD with
// ONE_MINUS_SRC_ALPHA; 'separate' keeps the alpha factors 0), then by subpass: 0 depth LEQUAL with writes and the
// alpha test GEQUAL 0xc0; 1 depth LESS without writes, alpha LESS 0xc0; -1 depth LEQUAL, writes per depth_mask, the
// alpha test GEQUAL 0xc0 (0x01 when alpha_sel is 0). The depth test is 'depth_test' in every case; kind and _04 unused.
void gcm_set_pass_state2(u32 blend_mode, u32, u32, u32 depth_mask, u32 alpha_sel, u32 separate, u32 depth_test,
                         s32 subpass) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    constexpr u16 kAdd = 0x8006, kRevSub = 0x800b, kOne = 1, kOneMinusSrcAlpha = 0x303;
    u16 eq = kAdd;
    u16 dst = kOne;
    if (blend_mode == 2) eq = kRevSub;
    else if (blend_mode != 1) dst = kOneMinusSrcAlpha;
    method1_or_skip2(ctx, CELL_GCM_NV4097_SET_BLEND_EQUATION, u32(eq) | (u32(eq) << 16));
    if (ctx->end.get() < ctx->current.get() + 5) ctx->callback(ctx, 5);
    cellGcmSetBlendEnableUnsafe(ctx, 1);
    if (separate == 0) cellGcmSetBlendFuncUnsafe(ctx, kOne, dst, kOne, dst);
    else cellGcmSetBlendFuncUnsafe(ctx, kOne, dst, 0, 0);

    const u32 test = depth_test & 0xff;
    if (subpass == 0) {
        method1_or_skip2(ctx, CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, test);
        method1_or_skip2(ctx, CELL_GCM_NV4097_SET_DEPTH_FUNC, 0x203);
        method1_or_skip2(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 1);
        method1_or_skip2(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 1);
        alpha_func2(ctx, 0x206, 0xc0);
        return;
    }
    if (subpass == 1) {
        method1_or_skip2(ctx, CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, test);
        method1_or_skip2(ctx, CELL_GCM_NV4097_SET_DEPTH_FUNC, 0x201);
        method1_or_skip2(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
        method1_or_skip2(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 1);
        alpha_func2(ctx, 0x201, 0xc0);
        return;
    }
    if (subpass != -1) return;
    method1_or_skip2(ctx, CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, test);
    method1_or_skip2(ctx, CELL_GCM_NV4097_SET_DEPTH_FUNC, 0x203);
    method1_or_skip2(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, depth_mask & 0xff);
    method1_or_skip2(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 1);
    alpha_func2(ctx, 0x206, u32((s32((alpha_sel & 0xff) - 1) >> 31) & 0xffffff41u) + 0xc0);
}

// @gow2 0017ed34  GOW1 gow_shader_use_combination 0x212774 (the same code; GOW2 keeps the path at the tables' +0 and its
// "made" byte at +0x20, the port GOW1's layout as above): the GOWShader.fx technique of an option combination, eleven
// 0/1 options (b7 / b8 are passed but not part of it), the first the highest bit, indexing the hashes at +0x28
void gow_shader_use_combination2(u32 b0, u32 b1, u32 b2, u32 b3, u32 b4, u32 b5, u32 b6, u32 /*b7*/, u32 /*b8*/, u32 b9,
                                 u32 b10, u32 b11, u32 b12) {
    auto* path = reinterpret_cast<ShaderPath*>(g_006b6490 + 8);
    if (!g_006b6490[0]) {
        shader_path_construct(path, "$/EngineSupport/Shaders/GOWShader.fx");
        g_006b6490[0] = 1;   // (its destructor 0x17ea9c is registered with atexit: not needed by the port)
    }
    u32 index = b0;
    for (u32 b : {b1, b2, b3, b4, b5, b6, b9, b10, b11, b12}) index = index * 2 + b;
    output_state_use_hash(g_gfx->_0bc.get(), path, table_word2(0x28 + 4 * index),
                          "[Unknown combination string, disable USE_PRECALCULATED_SHADER_CRCS in CGOWShader.cpp]");
}

// @gow2 0018065c  GOW1 model_shader_begin_pass 0x21406c (GOW1's name: the shared model_shader.cpp vtable points here):
// the record's GOWShader.fx combination, its vertex streams and its blend / depth state. As GOW1 but for the two-pass
// material and the pass state (depth test on).
void model_shader_begin_pass(Shader* self, s32 pass, const DrawEntry* items) {
    const auto* mat = ptr<const DrawMaterial2>(u32(items->_08));
    if (!mat) return;
    const s32 per_record = self->unk_34;
    const s32 rec_i = pass / per_record;
    const MeshNode* mesh = ptr<MeshNode>(u32(items->node->_10));
    const u64 key = items->key;
    const DrawMaterialPass2& rec = mat->passes[rec_i];
    const u64 flags = (u64(rec.options) & (key >> 20 & 0xfffffffffffull)) | (key >> 28 & 0x1ff);
    const u32 envmap = (flags & 2) != 0;
    const u32 textured = u32(rec.texture) != 0 && !envmap;
    const u32 apply_material = (flags >> 2) & 1, lit = (flags >> 3) & 1, vertex_color = (flags >> 4) & 1;
    const u32 specular = (flags >> 7) & 1;
    const u32 blend = rec.blend_mode;
    const f32 frozen = rec.frozen;

    // vertex streams by attribute (a nibble each) and the attribute mask
    u64 streams = 0;
    u16 mask = 1;
    if (vertex_color) {
        streams = u64(u32(rec_i + 2)) << 12 & 0x00000ffffffff000ull;   // attribute 3: the record's colours
        mask = 9;
    }
    if (textured) {
        streams = (streams & ~(0xfull << 32)) | u64(u32(rec_i + 5)) << 32;   // attribute 8: its texcoords
        mask |= 0x100;
    }
    streams = (streams & ~(0xfull << 28)) | 0x90000000ull;   // attribute 7 from stream 9
    mask |= 0x80;
    if (lit | specular | envmap) {
        streams = (streams & ~(0xfull << 8)) | 0x100;   // attribute 2 (normals) from stream 1
        mask |= 0x84;
    }
    shader_set_vertex_map(self, streams, mask);

    // GOW2 keeps the path at the tables' +0 and its "made" byte at +0x20; the port keeps GOW1's layout (byte +0, path
    // +8: the shared shader.cpp uses the same storage), both below the hashes at +0x28
    auto* path = reinterpret_cast<ShaderPath*>(g_006b6490 + 8);
    if (!g_006b6490[0]) {
        shader_path_construct(path, "$/EngineSupport/Shaders/GOWShader.fx");
        g_006b6490[0] = 1;   // (its destructor 0x17ea9c is registered with atexit: not needed by the port)
    }
    u32 combo = textured * 2 + envmap;
    combo = combo * 2 + apply_material;
    combo = combo * 2 + lit;
    combo = combo * 2 + vertex_color;
    combo = combo * 2 + specular;
    combo = combo * 4 + g_006b8660[0];
    combo = combo * 2 + (blend == 3 ? 1 : 0);
    combo = combo * 2 + (frozen > 0.0f ? 1 : 0);
    output_state_use_hash(g_gfx->_0bc.get(), path, table_word2(0x1028 + combo * 4),
                          "[Unknown combination string, disable USE_PRECALCULATED_SHADER_CRCS in CGOWShader.cpp]");

    const bool no_alpha_test = g_006b84d8[0] != 0;
    u8 depth_mask = no_alpha_test ? 1 : rec.depth_write;
    u8 alpha_sel;
    const f32 fade = mesh->_d4;
    if (mat->no_alpha_select || no_alpha_test) {
        alpha_sel = 0;
        if (!(fade >= 1.0f)) depth_mask = 0;
    } else {
        alpha_sel = depth_mask;
        if (fade < 1.0f) depth_mask = alpha_sel = 0;
    }
    const s32 subpass = per_record > 1 ? pass - rec_i * per_record : -1;
    gcm_set_pass_state2(blend, mat->kind, mat->_04, depth_mask, alpha_sel, mat->two_sided ^ 1, 1, subpass);
}

// @gow2 00180520  the plain GOWShader pass of a draw item's material: one pass per record (+0x30 / +0x34
// 1), streams 9 for attributes 0 and 7, the technique of hash +0x1048, then the first pass's blend and depth write
// (alpha select 0 when the material says so), the depth test on
void gow_shader_plain_pass2(Shader* self, const DrawEntry* items) {
    const auto* mat = ptr<const DrawMaterial2>(u32(items->_08));
    if (!mat) return;
    self->pass_count = 1;
    self->unk_34 = 1;
    shader_set_vertex_map(self, 0x90000000ull, 0x81);
    auto* path = reinterpret_cast<ShaderPath*>(g_006b6490 + 8);   // (the port's layout, as above)
    if (!g_006b6490[0]) {
        shader_path_construct(path, "$/EngineSupport/Shaders/GOWShader.fx");
        g_006b6490[0] = 1;   // (its destructor 0x17ea9c is registered with atexit: not needed by the port)
    }
    output_state_use_hash(g_gfx->_0bc.get(), path, table_word2(0x1048),
                          "[Unknown combination string, disable USE_PRECALCULATED_SHADER_CRCS in CGOWShader.cpp]");
    const DrawMaterialPass2& rec = mat->passes[0];
    const u8 depth_mask = rec.depth_write;
    const u8 alpha_sel = mat->no_alpha_select ? 0 : depth_mask;
    gcm_set_pass_state2(rec.blend_mode, mat->kind, mat->_04, depth_mask, alpha_sel, mat->two_sided ^ 1, 1, -1);
}

}  // namespace gowc::render
