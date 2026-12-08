// SuperMedo God of War Collection PC - GOW1 renderer: the shader object classes (see shader.h).
#include "sdk/cxxrt.h"
#include "gow1//render/shader.h"

#include <cstring>
#include <initializer_list>

#include "gow1/core/crc32.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gfx.h"
#include "gow1/render/model_file.h"
#include "gow1/render/model_shader.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/mesh.h"
#include "gow1/render/shader_hashes.h"
#include "gow1/render/shader_path.h"
#include "sdk/gcm_inline.h"
#include "sdk/libc.h"

// not decompiled yet
extern "C" {

extern gowc::u8 g_007d92e0;   // skip alpha test when set
extern gowc::u8 g_007d9468;   // a GOWShader option pair (two bits of the combination; engine 0x154024 sets it)
// the default shader's tables (shader_hashes.cpp): +0x08 the GOWShader.fx path (guard +0), +0x1048 the
// GOWShader combination hash, +0x204c..0x2054 the BasicShader parameter hashes, +0x20f0 g_Transforms[]
extern gowc::u8 g_007d7298[];
}

namespace gowc::render {

namespace {

// The base class leaves slots 0x1c, 0x20, 0x24 and 0x2c pure: they all point at __cxa_pure_virtual.
void pure_virtual_1c(Shader*, u32) { gowc::sdk::pure_virtual_called(); }
void pure_virtual_20(Shader*, s32, const DrawEntry*) { gowc::sdk::pure_virtual_called(); }
void pure_virtual_24(Shader*, s32, const DrawEntry*) { gowc::sdk::pure_virtual_called(); }
u64 pure_virtual_2c(Shader*, u32, u64) {
    gowc::sdk::pure_virtual_called();
    return 0;
}

void callback_shader_destruct(Shader* self) { destruct(static_cast<CallbackShader*>(self)); }
void callback_shader_destroy(Shader* self) { destroy(static_cast<CallbackShader*>(self)); }

}  // namespace

// @gow1 00212510  @gow1 0021250c
void gow_shader_end_pass(Shader*, s32, const DrawEntry*) {}

// @gow1 003b47e8  @gow1 003c3d60 @gow2 003da1dc @gow2 003da1e0 @gow2 003da1f4 @gow2 003da3d0 @gow2 003da4d8 @gow2 003da4dc
void gs_shader_begin_pass(Shader*, s32, const DrawEntry*) {}

// @gow1 003b47ec  @gow1 003c3d64
void gs_shader_end_pass(Shader*, s32, const DrawEntry*) {}

const ShaderVt g_shader_vt = {   // @gow1 004d7fd0 @gow2 00512fe0
    destruct, destroy, shader_write_no_parameters, shader_set_constants, shader_slot_10_nothing, shader_begin_draw,
    shader_end_draw, GOWC_SHADER_CAN_BATCH(shader_never_batch) pure_virtual_1c, pure_virtual_20, pure_virtual_24, shader_draw, pure_virtual_2c,
};

// @gow1 00211ec0 @gow2 0031f710  @gow1 00214420 @gow2 00167940  @gow1 00214fb0 @gow2 0031fd58  (slot 0x2c) the value as given
u64 shader_value_passthrough(Shader*, u32, u64 value) { return value; }

namespace {

void callback_shader_write(Shader* self, u32 a, u32 b);
void callback_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode, ConstWriter* w);
void callback_shader_bind(Shader* self, u32 entry);
u64 shader_value_load(Shader* self, u32 data, u64 value);
void basic_shader_destruct(Shader* self);
void basic_shader_destroy(Shader* self);
void gow_shader_destruct(Shader* self);
void gow_shader_destroy(Shader* self);

}  // namespace

const ShaderVt g_callback_shader_vt = {   // @gow1 004d8008 @gow2 00518430
    callback_shader_destruct, callback_shader_destroy, callback_shader_write, callback_shader_set_constants,
    shader_slot_10_nothing, shader_begin_draw, shader_end_draw, GOWC_SHADER_CAN_BATCH(shader_never_batch) callback_shader_bind, gs_shader_begin_pass,
    gs_shader_end_pass, shader_draw, shader_value_passthrough,
};

const ShaderVt g_basic_shader_vt = {   // @gow1 004d8040 @gow2 00513158
    basic_shader_destruct, basic_shader_destroy, shader_write_no_parameters, basic_shader_set_constants,
#if GOWC_GAME == 2
    // GOW2: the bind does GOW1's begin_pass work, the pass itself nothing
    shader_slot_10_nothing, shader_begin_draw, shader_end_draw, basic_shader_can_batch, basic_shader_bind2, gs_shader_begin_pass,
    basic_shader_end_pass, shader_draw, shader_value_load,   // (GOW2 names 0x3da1f8, the same code)
#else
    shader_slot_10_nothing, shader_begin_draw, shader_end_draw, GOWC_SHADER_CAN_BATCH(basic_shader_can_batch) basic_shader_bind, basic_shader_begin_pass,
    basic_shader_end_pass, shader_draw, shader_value_load,
#endif
};

const ShaderVt g_gow_shader_vt = {   // @gow1 004d8078
    gow_shader_destruct, gow_shader_destroy, shader_write_no_parameters, gow_shader_set_constants,
    shader_slot_10_nothing, shader_begin_draw, shader_end_draw, GOWC_SHADER_CAN_BATCH(shader_never_batch) gow_shader_bind, gow_shader_begin_pass,
    gow_shader_end_pass, shader_draw, shader_value_load,
};

namespace {

// The members both constructors set the same way: no parameter records, one pass, identity transform.
void init_params_and_transform(Shader* self) {
    self->pass_count = 1;
    self->unk_34 = 1;
    for (int i = 0; i < 16; ++i) self->world_view_projection[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    self->params_size[1] = 0;
    self->params[0] = nullptr;
    self->params[1] = nullptr;
    self->params_size[0] = 0;
}

void clear_vertex_map(Shader* self) {
    std::memset(self->vertex_map, 0, 8);           // the stream nibbles
    std::memset(self->vertex_map + 8, 0, 2);       // the attribute mask
}

}  // namespace

// @gow1 0020f7b0 @gow2 00165230  @gow1 0020fedc @gow2 0016595c
void construct(Shader* self) {
    self->vt = &g_shader_vt;
    clear_vertex_map(self);
    self->effect.pn = nullptr;
    self->effect.px = nullptr;
    init_params_and_transform(self);
}

// @gow1 0020fe28 @gow2 001658a8  @gow1 0020fd74 @gow2 001657f4
void construct(Shader* self, const SharedPtr<ShaderEffect>& effect) {
    self->vt = &g_shader_vt;
    self->effect.px = effect.px;
    clear_vertex_map(self);
    self->effect.pn = effect.pn;
    if (effect.pn) shared_add_ref(effect.pn);
    init_params_and_transform(self);
}

// @gow1 003ad3d0 @gow2 003b80e8  map<ShaderKey, weak_ptr<Shader>>::erase(where): the node unlinked and freed with its
// weak_ptr; the successor returned
ShaderCache::Node* shader_cache_erase_at(ShaderCache* c, ShaderCache::Node* where) {
    SharedCount* pn = where->value.second.pn.get();
    ShaderCache::Node* succ = c->erase(where);
    if (pn) weak_release(pn);
    return succ;
}

// @gow1 001f24d8 @gow2 0014bb18  the device's cache entries under the shader's effect key whose shader is gone are erased
// (the one being destroyed among them: its use count is already 0)
void gfx_drop_expired_shaders(Gfx* g, Shader* shader) {
    const ShaderEffect* effect = shader->effect.px.get();
    if (!effect) return;
    ShaderKey key;
    key.high = u64(effect->key_high);
    key.low = u64(effect->key_low);
    ShaderCache* cache = gfx_shader_cache(g);
    ShaderCache::Node* it = cache->lower_bound(key);
    ShaderCache::Node* last = cache->upper_bound(key);
    while (it != last) {
        SharedCount* pn = it->value.second.pn.get();
        if (!pn) {
            it = shader_cache_erase_at(cache, it);
            continue;
        }
        // weak_ptr<Shader> w = it->second; w.lock();
        atomic_add(&pn->weak_count, 1);
        if (s32(pn->use_count) != 0) {
            // a failed lock "throws" bad_weak_ptr through the game's no-op boost::throw_exception (0x10aa8c),
            // and the reference it did not take is released anyway
            if (!shared_add_ref_lock(pn)) boost_throw_exception(nullptr);
            shared_release(pn);
        }
        if (s32(pn->use_count) <= 0) {
            it = shader_cache_erase_at(cache, it);   // (the node's weak_ptr released with it)
        } else {
            it = ShaderCache::next(it);
        }
        weak_release(pn);
    }
}

// @gow1 002113d4 @gow2 00166e54 @gow1 0021127c @gow2 00166cfc
void destruct(Shader* self) {
    self->vt = &g_shader_vt;
    for (int i = 0; i < 2; ++i) {
        if (self->params[i]) {
            sdk::free(self->params[i]);
            self->params_size[i] = 0;
            self->params[i] = nullptr;
        }
    }
    gfx_drop_expired_shaders(g_gfx, self);
    if (SharedCount* pn = self->effect.pn) shared_release(pn);
}

// @gow1 00211100 @gow2 00166b80
void destroy(Shader* self) {
    destruct(self);
    mem::free_checked(self);
}

// @gow1 002123b8 @gow2 0031fab8 @gow2 0031fc08  @gow1 00212268
void construct(CallbackShader* self) {
    // The base is built from a temporary empty shared_ptr, which is then released (it holds nothing).
    SharedPtr<ShaderEffect> no_effect;
    no_effect.px = nullptr;
    no_effect.pn = nullptr;
    construct(static_cast<Shader*>(self), no_effect);
    if (SharedCount* pn = no_effect.pn) shared_release(pn);

    self->vt = &g_callback_shader_vt;
    self->on_bind.object = 0;
    self->on_bind.this_adjust = 0;
    self->on_bind.function = 0;
    self->on_write.this_adjust = 0;
    self->on_write.function = 0;
    self->on_constants.this_adjust = 0;
    self->on_constants.function = 0;
    self->on_write.object = 0;
    self->user_data = 0;
    self->enabled = 0;
    self->on_constants.object = 0;
}

// @gow1 00212208  @gow1 00212238 @gow2 0031fa58 @gow2 0031fa88
void destruct(CallbackShader* self) {
    self->vt = &g_callback_shader_vt;
    destruct(static_cast<Shader*>(self));
}

// @gow1 002121c4 @gow2 0031fa14
void destroy(CallbackShader* self) {
    self->vt = &g_callback_shader_vt;
    destruct(static_cast<Shader*>(self));
    mem::free_checked(self);
}

// @gow1 0021254c @gow2 0017eb4c @gow2 0017eb0c  @gow1 0021258c
void construct(BasicShader* self) {
    construct(static_cast<Shader*>(self));
    self->vt = &g_basic_shader_vt;
    self->state = 0;
}

// @gow1 002125cc @gow2 0017ec34 @gow2 0017ebfc @gow2 0017ebc4 @gow2 0017eb8c  @gow1 00212604
void construct(GOWShader* self) {
    construct(static_cast<Shader*>(self));
    self->vt = &g_gow_shader_vt;
}

namespace {

void method1_or_skip(CellGcmContextData* ctx, u32 method, u32 value) {
    if (ctx->end.get() < ctx->current.get() + 2 && ctx->callback(ctx, 2) != 0) return;
    gcm::method1_unsafe(ctx, method, value);
}

void blend_enable_func(CellGcmContextData* ctx, u16 sf_c, u16 df_c, u16 sf_a, u16 df_a) {
    if (ctx->end.get() < ctx->current.get() + 5) ctx->callback(ctx, 5);
    cellGcmSetBlendEnableUnsafe(ctx, 1);
    cellGcmSetBlendFuncUnsafe(ctx, sf_c, df_c, sf_a, df_a);
}

bool write_alpha_func(CellGcmContextData* ctx, u32 func, u32 ref) {
    if (ctx->end.get() < ctx->current.get() + 3 && ctx->callback(ctx, 3) != 0) return false;
    cellGcmSetAlphaFuncUnsafe(ctx, func, ref);
    return true;
}

}  // namespace

// @gow1 0020e180 @gow2 00163fdc
void output_state_use_hash(void* state, ShaderPath* path, u32 hash, const char* error) {
    CompiledTechnique* t = shader_cache_get(state, path, hash, error);
    reinterpret_cast<OutputState*>(state)->technique = t;
}

// @gow1 0021ff14
void gcm_set_pass_state(u32 blend_mode, u32 kind, u32, u32 depth_mask, u32 alpha_sel, u32 separate, s32 subpass) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    constexpr u16 kAdd = 0x8006, kRevSub = 0x800b, kOne = 1, kOneMinusSrcAlpha = 0x303;
    u16 eq = kAdd;
    u16 dst = kOne;
    if (blend_mode == 2) eq = kRevSub;
    else if (blend_mode != 1) dst = kOneMinusSrcAlpha;
    method1_or_skip(ctx, CELL_GCM_NV4097_SET_BLEND_EQUATION, u32(eq) | (u32(eq) << 16));
    if (separate == 0) blend_enable_func(ctx, kOne, dst, kOne, dst);
    else blend_enable_func(ctx, kOne, dst, 0, 0);

    if (kind == 4) {
        method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, 0);
        method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
        method1_or_skip(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 1);
        write_alpha_func(ctx, 0x204, 0);
        return;
    }
    if (subpass != 0) {
        if (subpass == 1) {
            method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, 1);
            method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_FUNC, 0x201);
            method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
            method1_or_skip(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 1);
            write_alpha_func(ctx, 0x201, 0xc0);
            return;
        }
        if (subpass != -1) return;
        method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, 1);
        method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_FUNC, 0x203);
        method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, depth_mask & 0xff);
        if (g_007d92e0) {
            method1_or_skip(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 0);
            return;
        }
        method1_or_skip(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 1);
        const u32 ref = u32((s32((alpha_sel & 0xff) - 1) >> 31) & 0xffffff41u) + 0xc0;
        write_alpha_func(ctx, 0x206, ref);
        return;
    }
    method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, 1);
    method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_FUNC, 0x203);
    method1_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 1);
    method1_or_skip(ctx, CELL_GCM_NV4097_SET_ALPHA_TEST_ENABLE, 1);
    write_alpha_func(ctx, 0x206, 0xc0);
}

namespace {

// @gow1 002120c8 @gow2 0031f918  (slot 0x08) the delegate, then the base's
void callback_shader_write(Shader* self, u32 a, u32 b) {
    auto* s = static_cast<CallbackShader*>(self);
    if (delegate_set(s->on_write)) call_delegate_with(s->on_write, u32(s->user_data), a, b);
    shader_write_no_parameters(self, a, b);
}

// @gow1 00211f8c @gow2 0031f7dc  (slot 0x0c) the delegate (without the pass), then the base's records
void callback_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode, ConstWriter* w) {
    auto* s = static_cast<CallbackShader*>(self);
    if (delegate_set(s->on_constants))
        call_delegate_with(s->on_constants, u32(s->user_data), item, kind, mode, w);
    shader_set_constants(self, pass, item, kind, mode, w);
}

// @gow1 00211ec8 @gow2 0031f718  (slot 0x1c) the delegate only
void callback_shader_bind(Shader* self, u32 entry) {
    auto* s = static_cast<CallbackShader*>(self);
    if (delegate_set(s->on_bind)) call_delegate_with(s->on_bind, u32(s->user_data), self, entry);
}

// @gow1 003c3d80  @gow1 003c3d78  @gow1 003c3d70  (slot 0x2c) the 64-bit word at data
u64 shader_value_load(Shader*, u32 data, u64) { return *ptr<be<u64>>(data); }

// @gow1 003c3f28 @gow2 003da3a0
void basic_shader_destruct(Shader* self) {
    self->vt = &g_basic_shader_vt;
    destruct(self);
}
// @gow1 003c3ee4 @gow2 003da35c
void basic_shader_destroy(Shader* self) {
    self->vt = &g_basic_shader_vt;
    destruct(self);
    mem::free_checked(self);
}
// @gow1 003c3eb4 @gow2 003da32c
void gow_shader_destruct(Shader* self) {
    self->vt = &g_gow_shader_vt;
    destruct(self);
}
// @gow1 003c3e70 @gow2 003da2e8
void gow_shader_destroy(Shader* self) {
    self->vt = &g_gow_shader_vt;
    destruct(self);
    mem::free_checked(self);
}

// a draw item's material (DrawEntry::_08): three passes of 0x60 bytes
struct DrawMaterialPass {
    be<u32> flags;             // 0x00 texture clamp bits (BasicShader: 20 s, 22 t)
    bep<Texture> texture;      // 0x04 null: the default texture
    be<f32> color[4];          // 0x08 g_MaterialColor
    u8 _18[0x20];              // 0x18 emissive, specular (model shader)
    be<u32> blend_mode;        // 0x38
    u8 _3c[0x24];              // 0x3c
};
static_assert(sizeof(DrawMaterialPass) == 0x60);
struct DrawMaterial {
    be<u32> kind;                    // 0x000 gcm_set_pass_state's kind
    be<u32> _04;                     // 0x004
    be<u32> _08;                     // 0x008
    DrawMaterialPass passes[3];      // 0x00c
    u8 two_sided;                    // 0x12c pass state 'separate' is its inverse
    u8 no_alpha_select;              // 0x12d GowViewShader: alpha select 0 instead of the depth mask
};
static_assert(offsetof(DrawMaterial, two_sided) == 0x12c);

u32 table_word(u32 off) { return *reinterpret_cast<const be<u32>*>(g_007d7298 + off); }

}  // namespace


// @gow1 002131d0  @gow1 00212530  (slot 0x1c) an entry with a technique: one pass (0x212530 stores the
// two words in the other order)
void basic_shader_bind(Shader* self, u32 entry) {
    if (!u32(*ptr<be<u32>>(entry + 8))) return;
    self->unk_34 = 1;
    self->pass_count = 1;
}

// @gow1 002133b0  the shader's technique, flat shading for key bit 11, positions + texcoord 0, the pass state
void basic_shader_begin_pass(Shader* self, s32 pass, const DrawEntry* items) {
    if (!u32(items->_08)) return;
    const u64 key = items->key;
    auto* out = reinterpret_cast<OutputState*>(g_gfx->_0bc.get());
    out->technique = ptr<CompiledTechnique>(u32(static_cast<BasicShader*>(self)->state));
    if ((key >> 11) & 1) cellGcmSetShadeMode(gCellGcmCurrentContext.get(), 1);   // method 0x1838
    shader_set_vertex_map(self, u64(5) << 32, 0x101);
    const auto* mat = ptr<DrawMaterial>(u32(items->_08));
    gcm_set_pass_state(mat->passes[pass].blend_mode, mat->kind, mat->_04, 0, 0, mat->two_sided ^ 1, -1);
}

// @gow1 002131ec @gow2 0017f82c  kind 1 (GOW2: any kind but 0): the node's 3x4 transform as a 4x4 g_Transforms[0], the
// mesh matrix as g_Projection, the pass's colour and texture
void basic_shader_set_constants(Shader*, s32 pass, const DrawEntry* item, u32 kind, u32, ConstWriter* w) {
    if (!u32(item->_08)) return;
#if GOWC_GAME == 2
    if (kind == 0) return;   // GOW2: cmpwi r6, 0; beq (GOW1: cmpwi r6, 1; bne)
#else
    if (kind != 1) return;
#endif
    const DrawMaterialPass* rec = &ptr<DrawMaterial>(u32(item->_08))->passes[0] + pass;
    auto* mesh = ptr<MeshNode>(u32(item->node->_10));
    const u32 transform_hash = table_word(0x204c);
    const be<f32>* m = mesh->vt->transform(mesh);
    const be<f32> m4[16] = {m[0], m[1], m[2],  0.0f, m[3],  m[4],  m[5],  0.0f,
                            m[6], m[7], m[8],  0.0f, m[9],  m[10], m[11], 1.0f};
    const_writer_put64(w, transform_hash, m4);
    const_writer_put64(w, g_007d3200.projection, mesh->matrix);
    const_writer_put16(w, table_word(0x2054), rec->color);
    const u32 flags = rec->flags;
    const u32 texture_hash = table_word(0x2050);
    Texture* tex = rec->texture.get();
    if (!tex) tex = gfx_default_texture(g_gfx);
    const_writer_put_texture(w, texture_hash, tex, (flags >> 20) & 1, (flags >> 22) & 1, 0);
}

// @gow1 00213190 @gow2 0017f7ec  key bit 11: the method back to 0
void basic_shader_end_pass(Shader*, s32, const DrawEntry* items) {
    if ((u64(items->key) >> 11) & 1) cellGcmSetShadeMode(gCellGcmCurrentContext.get(), 0);
}

// @gow1 00213758 @gow2 0017fd78  kind 1: the skin transforms (g_Transforms[i] = joints[bones[i]], or the joints block as
// g_Transforms[0] when the stream has no bone list), then the mesh matrix as g_Projection
void gow_shader_set_constants(Shader*, s32, const DrawEntry* item, u32 kind, u32, ConstWriter* w) {
    if (!u32(item->_08) || kind != 1) return;
    auto* node = static_cast<StreamNode*>(item->node.get());
    auto* mesh = ptr<MeshNode>(u32(node->_10));
    const u32 joints_off = 0x18 + u32(u64(item->key) >> 63) * 4;
    const u32 joints = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(node) + joints_off));
    if (joints) {
        const MeshStream* stream = node->stream.get();
        const be<u32>* first = stream->bones.first.get();
        if (!first || u32(addr_of(stream->bones.last.get()) - addr_of(first) + 3) <= 6) {
            const_writer_put64(w, table_word(0x20f0), ptr<void>(joints));
        } else {
            u32 i = 0;
            do {
                const u32 index = stream->bones.first.get()[i];
                const_writer_put64(w, table_word(0x20f0 + i * 4), ptr<u8>(joints) + index * 64);
                ++i;
                if (!stream->bones.first) break;
            } while (u32(s32(addr_of(stream->bones.last.get()) - addr_of(stream->bones.first.get())) >> 2) > i);
        }
    }
    const_writer_put64(w, g_007d3200.projection, mesh->matrix);
}

// @gow1 00212514 @gow2 0017eaf0  (slot 0x1c) an entry with a technique: one pass
void gow_shader_bind(Shader* self, u32 entry) {
    if (!u32(*ptr<be<u32>>(entry + 8))) return;
    self->pass_count = 1;
    self->unk_34 = 1;
}




// @gow1 0021fc48 @gow2 00181f88  once per instance: every mesh of the grid gets a new BasicShader in each material slot
void game_model_instance_basic_shaders(GameModelInstance* inst) {
    if (u32(inst->_14) != 0) return;
    GameModel* m = inst->model.get();
    for (s32 i = 0; i < s32(u32(m->dims[0])); ++i) {
        for (s32 j = 0; j < s32(u32(m->dims[1])); ++j) {
            for (s32 k = 0; k < s32(u32(m->dims[2])); ++k) {
                for (s32 l = 0; l < s32(u32(m->per_cell)); ++l) {
                    const s32 d1 = s32(u32(m->dims[1]));
                    const s32 d2 = s32(u32(m->dims[2]));
                    const s32 pc = s32(u32(m->per_cell));
                    const u32 idx = u32(d2 * pc * j + d2 * d1 * pc * i + k * pc + l);
                    Mesh* mesh = m->meshes.first.get()[idx].get();
                    for (s32 n = 0; n < s32(mesh->materials.size()); ++n) {
                        SharedPtr<void>& slot = mesh->materials.first.get()[n];
                        auto* shader = static_cast<BasicShader*>(mem::alloc(sizeof(BasicShader)));
                        construct(shader);
                        SharedCountPtr* c = shared_count_new(shader, &g_shared_count_ptr_vt8);
                        shared_reset(slot, static_cast<void*>(shader), c);
                    }
                }
            }
        }
    }
    inst->_14 = 1;
}

// ---- GowViewShader (vtable 0x4d80b0): a GOWShader whose skinned draws use the view's projection
// (Gfx::matrix_050) instead of the mesh matrix and pass 0's blend state. Nothing in GOW1 constructs one.

namespace {

void gow_view_shader_destruct(Shader* self);
void gow_view_shader_destroy(Shader* self);
void gow_view_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode,
                                   ConstWriter* w);
void gow_view_shader_begin_pass(Shader* self, s32 pass, const DrawEntry* items);

}  // namespace

const ShaderVt g_gow_view_shader_vt = {   // @gow1 004d80b0
    gow_view_shader_destruct, gow_view_shader_destroy, shader_write_no_parameters, gow_view_shader_set_constants,
    shader_slot_10_nothing, shader_begin_draw, shader_end_draw, GOWC_SHADER_CAN_BATCH(gow_view_shader_can_batch) basic_shader_bind, gow_view_shader_begin_pass,
    gow_shader_end_pass, shader_draw, shader_value_load,
};

// @gow1 0021263c  @gow1 00212674
void construct_gow_view_shader(Shader* self) {
    construct(self);
    self->vt = &g_gow_view_shader_vt;
}

// @gow1 00213574 @gow2 0017fad0  @gow1 002126ac @gow2 0017ec6c  the BasicShader parameter hashes (the table words at +0x204c)
void basic_shader_hashes_construct(be<u32>* out) {
    out[0] = crc::crc32_name("g_Transforms[0]");
    out[1] = crc::crc32_name("g_Texture");
    out[2] = crc::crc32_name("g_MaterialColor");
}

namespace {

// @gow1 003c3e40
void gow_view_shader_destruct(Shader* self) {
    self->vt = &g_gow_view_shader_vt;
    destruct(self);
}
// @gow1 003c3dfc
void gow_view_shader_destroy(Shader* self) {
    self->vt = &g_gow_view_shader_vt;
    destruct(self);
    mem::free_checked(self);
}

// @gow1 002135cc  kind 1: the skin transforms as in gow_shader_set_constants (hashes from +0x2080), then the
// view's projection as g_Projection
void gow_view_shader_set_constants(Shader*, s32, const DrawEntry* item, u32 kind, u32, ConstWriter* w) {
    if (!u32(item->_08) || kind != 1) return;
    auto* node = static_cast<StreamNode*>(item->node.get());
    const u32 joints_off = 0x18 + u32(u64(item->key) >> 63) * 4;
    const u32 joints = u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(node) + joints_off));
    if (joints) {
        const MeshStream* stream = node->stream.get();
        const be<u32>* first = stream->bones.first.get();
        if (!first || u32(addr_of(stream->bones.last.get()) - addr_of(first) + 3) <= 6) {
            const_writer_put64(w, table_word(0x2080), ptr<void>(joints));
        } else {
            u32 i = 0;
            do {
                const u32 index = stream->bones.first.get()[i];
                const_writer_put64(w, table_word(0x2080 + i * 4), ptr<u8>(joints) + index * 64);
                ++i;
                if (!stream->bones.first) break;
            } while (u32(s32(addr_of(stream->bones.last.get()) - addr_of(stream->bones.first.get())) >> 2) > i);
        }
    }
    const_writer_put64(w, g_007d3200.projection, g_gfx->matrix_050);
}

// @gow1 00213f50  as gow_shader_begin_pass, then pass 0's blend state (depth mask from its byte +0x5d; the
// alpha select too unless the material's byte +0x12d is set)
void gow_view_shader_begin_pass(Shader* self, s32, const DrawEntry* items) {
    const auto* mat = ptr<DrawMaterial>(u32(items->_08));
    if (!mat) return;
    shader_set_vertex_map(self, 0x90000000ull, 0x81);
    auto* path = reinterpret_cast<ShaderPath*>(g_007d7298 + 8);
    if (!g_007d7298[0]) {
        shader_path_construct(path, "$/EngineSupport/Shaders/GOWShader.fx");
        g_007d7298[0] = 1;   // (its destructor 0x2138e0 is registered with atexit: not needed by the port)
    }
    output_state_use_hash(g_gfx->_0bc.get(), path, table_word(0x1048),
                          "[Unknown combination string, disable USE_PRECALCULATED_SHADER_CRCS in CGOWShader.cpp]");
    const DrawMaterialPass& p0 = mat->passes[0];
    const u8 depth_mask = reinterpret_cast<const u8*>(&p0)[0x5d];
    const u8 alpha_sel = mat->no_alpha_select ? 0 : depth_mask;
    gcm_set_pass_state(p0.blend_mode, mat->kind, mat->_04, depth_mask, alpha_sel, mat->two_sided ^ 1, -1);
}

}  // namespace

// ---- ModelShader (vt 0x4d80e8, model_shader.cpp) slots

namespace {
// the item's mesh node (stream node +0x10)
MeshNode* item_mesh(const DrawEntry* item) { return ptr<MeshNode>(u32(item->node->_10)); }
}  // namespace

// (slot 0x1c) the passes a material takes: one per record, twice that for a one-record material that is not
// kind 1, has _04 set or key bits 53..54 == 1, and blends with mode 0 or 3; one pass when the alpha test is
// off; none without a material
// @gow1 002130e8
void model_shader_bind(Shader* self, u32 entry) {
    const auto* item = ptr<const DrawEntry>(entry);
    const auto* mat = ptr<const DrawMaterial>(u32(item->_08));
    self->unk_34 = 1;
    if (!mat) {
        self->pass_count = 0;
        return;
    }
    if (g_007d92e0) {
        self->pass_count = 1;
        return;
    }
    if (u32(mat->_08) == 1 && u32(mat->kind) != 1 &&
        (u32(mat->_04) != 0 || u32(u64(item->key) >> 53 & 3) == 1)) {
        const u32 blend = mat->passes[0].blend_mode;
        if (blend == 0 || blend == 3) self->unk_34 = 2;
    }
    self->pass_count = s32(u32(mat->_08) * u32(self->unk_34));
}


// (slot 0x30) two items drawn as one: same key, a one-record material, the same blend mode, the same fade
// @gow1 00213060
u32 model_shader_can_merge(Shader*, const DrawEntry* a, const DrawEntry* b) {
    if (!a || u64(a->key) != u64(b->key)) return 0;
    const auto* ma = ptr<const DrawMaterial>(u32(a->_08));
    if (u32(ma->_08) != 1) return 0;
    const auto* mb = ptr<const DrawMaterial>(u32(b->_08));
    if (u32(ma->passes[0].blend_mode) != u32(mb->passes[0].blend_mode)) return 0;
    return f32(item_mesh(b)->_d4) == f32(item_mesh(a)->_d4) ? 1 : 0;
}

// the parameter records freed (the start of shader_bake_parameters, out of line)
// @gow1 0020e704 @gow2 00164184
void shader_free_parameters(Shader* self) {
    for (int i = 0; i < 2; ++i) {
        if (!self->params[i]) continue;
        sdk::free(self->params[i].get());
        self->params_size[i] = 0;
        self->params[i] = nullptr;
    }
}

}  // namespace gowc::render
