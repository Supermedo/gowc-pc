// SuperMedo God of War Collection PC - decompiled GOW1: model shaders and the device's shader cache (see
// model_shader.h).
#include "gow1/render/model_shader.h"

#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/gfx.h"
#include "gow1/render/shader_hashes.h"
#include "sdk/libc.h"

namespace gowc::render {

namespace {

// @gow1 003c3dcc @gow2 003da2b8 @gow2 003da244
void model_shader_destruct(Shader* self) {
    self->vt = &g_model_shader_vt;
    destruct(self);
}

// @gow1 003c3d88 @gow2 003da274 @gow2 003da200
void model_shader_destroy(Shader* self) {
    self->vt = &g_model_shader_vt;
    destruct(self);
    mem::free_checked(self);
}

}  // namespace

// @gow1 00212508 @gow2 0017ea60 @gow2 0017ea98  a model shader does nothing after a pass
void model_shader_end_pass(Shader*, s32, const DrawEntry*) {}

// @gow1 003c3d68 @gow2 003da1d4 @gow2 003da1e4 @gow2 003da1ec @gow2 003da1f8  a model shader adds nothing to a sort key: the key of the entry (the u64 at data)
u64 model_shader_sort_key(Shader*, u32 data, u64) { return u64(*ptr<be<u64>>(data)); }

// @gow1 0020e6e4 @gow2 00164164
void shader_write_no_parameters(Shader*, u32, u32) {}
// @gow1 0020e6e8 @gow2 00164168
void shader_slot_10_nothing(Shader*) {}

const ModelShaderVt g_model_shader_vt = {   // @gow1 004d80e8
    {model_shader_destruct, model_shader_destroy, shader_write_no_parameters, model_shader_set_constants,
     shader_slot_10_nothing, shader_begin_draw, shader_end_draw, GOWC_SHADER_CAN_BATCH(model_shader_can_batch) model_shader_bind, model_shader_begin_pass,
     model_shader_end_pass, shader_draw, model_shader_sort_key},
    model_shader_can_merge,
};

// @gow1 00212704 @gow2 0017ecfc @gow2 0017ecc4  @gow1 0021273c
void construct(ModelShader* self, const SharedPtr<ShaderEffect>& effect) {
    construct(static_cast<Shader*>(self), effect);
    self->vt = &g_model_shader_vt;
}

// @gow1 00210f48 @gow2 001669c8
void shader_bake_parameters(Shader* self) {
    for (int i = 0; i < 2; ++i) {
        if (!self->params[i]) continue;
        sdk::free(self->params[i].get());
        self->params_size[i] = 0;
        self->params[i] = nullptr;
    }
    // the shared scratch buffer right after the common parameter hashes
    u8* scratch = reinterpret_cast<u8*>(&g_007d3200) + 0x98;
    for (u32 kind = 0; kind < 2; ++kind) {
        ConstWriter w;
        const_writer_init(&w, scratch);
        self->vt->slot_08(self, kind, addr_of(&w));
        const u32 bytes = u32(w.cur.get() - w.start.get()) & ~3u;
        if (s32(bytes) <= 0) continue;
        self->params_size[kind] = bytes;
        self->params[kind] = static_cast<u8*>(sdk::memalign(0x10, (bytes + 0xf) & ~0xfu));
        std::memcpy(self->params[kind].get(), scratch, bytes);
    }
}

ShaderCache* gfx_shader_cache(Gfx* g) {
    return reinterpret_cast<ShaderCache*>(&g->_0c0);
}

// @gow1 001f1a68 @gow2 0014b0a8  (the temporaries of insert(make_pair(key, weak_ptr(shared_ptr copy))) count as the PS3's do)
void gfx_add_shader(Gfx* g, const SharedPtr<Shader>* shader) {
    Shader* s = shader->px.get();
    ShaderEffect* effect = s->effect.px.get();
    if (!effect) return;
    SharedCount* pn = shader->pn.get();
    ps3std::MapPair<ShaderKey, WeakPtr<Shader>> entry;
    entry.first.high = u64(effect->key_high);
    entry.first.low = u64(effect->key_low);
    entry.second.px = s;
    entry.second.pn = pn;
    if (pn) {
        shared_add_ref(pn);
        shared_add_ref(pn);
        atomic_add(&pn->weak_count, 1);
    }
    ShaderCache* cache = gfx_shader_cache(g);
    if (pn) atomic_add(&pn->weak_count, 1);   // the node's copy
    cache->insert_equal(entry);
    if (!pn) return;
    weak_release(pn);
    shared_release(pn);
    shared_release(pn);
}

}  // namespace gowc::render
