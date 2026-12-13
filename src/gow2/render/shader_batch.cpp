// SuperMedo God of War Collection PC - decompiled GOW2: batched drawing.
// GOW2's shader vtable has one more slot than GOW1's: 0x1c asks whether an entry may join the batch the one
// before it began (shader.h ShaderVt::can_batch; every later slot sits 4 bytes on). draw_entries uses it to
// draw up to 16 entries with one bind and one draw call; GOW1's draw_entries (0x1fd404, draw_list.cpp) binds
// and draws each entry alone.
#include "gow1/engine/stopwatch.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/mesh.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/gfx.h"
#include "gow1/render/shader.h"
#include "sdk/gcm_inline.h"

namespace gowc::render {

namespace {
const u8* entry_material(const DrawEntry* e) { return ptr<const u8>(u32(e->_08)); }
u32 word(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
f32 mesh_d4(const DrawEntry* e) { return f32(ptr<MeshNode>(u32(e->node->_10))->_d4); }

// one batch: [start, start + n) with one bind (slot 0x20) and one draw (slot 0x2c)
void draw_batch(DrawContext* c, Shader* s, DrawEntry* start, s32 n) {
    c->draws = u32(c->draws) + 1;
    s->vt->slot_1c(s, addr_of(start));
    s->vt->draw(s, start, n);
}
}  // namespace

// @gow2 003ce078  (slot 0x1c) never: each entry drawn alone
u32 shader_never_batch(Shader*, const DrawEntry*, const DrawEntry*) { return 0; }

// @gow2 0017f628  (BasicShader slot 0x1c) a previous entry, the same key but bits 37..52, the same material
// byte +0xcd and word +0x44
u32 basic_shader_can_batch(Shader*, const DrawEntry* prev, const DrawEntry* cur) {
    constexpr u64 kMask = 0xffe0001fffffffffull;
    if (!prev || (u64(prev->key) & kMask) != (u64(cur->key) & kMask)) return 0;
    const u8* a = entry_material(prev);
    const u8* b = entry_material(cur);
    if (a[0xcd] != b[0xcd]) return 0;
    return word(a, 0x44) == word(b, 0x44) ? 1 : 0;
}

void gcm_set_pass_state2(u32 blend_mode, u32, u32, u32 depth_mask, u32 alpha_sel, u32 separate, u32 depth_test,
                         s32 subpass);   // 0x181640 (model_shader2.cpp)

// @gow2 0017f9f0  (BasicShader slot 0x20; GOW1 basic_shader_bind 0x2131d0 and basic_shader_begin_pass 0x2133b0 in
// one) an entry with a material: the shader's technique, flat shading for key bit 11, positions + texcoord 0, the
// pass state from the material's first blend mode (+0x44; nothing two-sided), then one pass
void basic_shader_bind2(Shader* self, u32 entry) {
    const auto* item = ptr<const DrawEntry>(entry);
    const u32 mat = u32(item->_08);
    if (!mat) return;
    const u64 key = item->key;
    auto* out = reinterpret_cast<OutputState*>(g_gfx->_0bc.get());
    out->technique = ptr<CompiledTechnique>(u32(static_cast<BasicShader*>(self)->state));
    if ((key >> 11) & 1) cellGcmSetShadeMode(gCellGcmCurrentContext.get(), 1);   // method 0x1838
    shader_set_vertex_map(self, u64(5) << 32, 0x101);
    const u8* m = ptr<const u8>(mat);
    gcm_set_pass_state2(word(m, 0x44), word(m, 0), word(m, 4), 0, 0, 0, 0, -1);
    self->unk_34 = 1;
    self->pass_count = 1;
}

// @gow2 0017f74c  (ModelShader slot 0x1c; GOW1's slot 0x30 model_shader_can_merge) a previous entry with the
// same key, both one-record materials, the same bits 8..23 of +0xcc and blend mode (+0x44), the same mesh fade
u32 model_shader_can_batch(Shader*, const DrawEntry* prev, const DrawEntry* cur) {
    if (!prev || u64(prev->key) != u64(cur->key)) return 0;
    const u8* a = entry_material(prev);
    const u8* b = entry_material(cur);
    if (word(a, 0x08) != 1 || word(b, 0x08) != 1) return 0;
    if ((word(a, 0xcc) & 0x00ffff00u) != (word(b, 0xcc) & 0x00ffff00u)) return 0;
    if (word(a, 0x44) != word(b, 0x44)) return 0;
    return mesh_d4(prev) == mesh_d4(cur) ? 1 : 0;
}

// @gow2 0017ea64  (GowViewShader slot 0x1c) a previous entry with the same key
u32 gow_view_shader_can_batch(Shader*, const DrawEntry* prev, const DrawEntry* cur) {
    return prev && u64(prev->key) == u64(cur->key) ? 1 : 0;
}

// Entries [first, end) in batches: an entry joins the batch while the batch's shader (`shader`, else the
// batch's first entry's material) says it may and the batch has at most 16; the context's callbacks after
// (flags bit 2), each part timed.
// @gow2 00156a3c
void draw_entries(DrawContext* c, DrawEntry* entries, s32 first, s32 end, u32 flags, Shader* shader) {
    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    DrawEntry* e = entries + first;
    DrawEntry* const stop = entries + end;
    DrawEntry* start = e;
    const DrawEntry* prev = nullptr;
    s32 n = 0;
    bool cropped = false;
    auto flush_batch = [&](Shader* s, DrawEntry* st, s32 count) {
        const bool want = uw_crop_marked(addr_of(st->node.get()));
        if (want != cropped) {
            uw_crop_apply(want);
            cropped = want;
        }
        draw_batch(c, s, st, count);
    };
    for (; e < stop; prev = e, ++e) {
        Shader* s = shader ? shader : static_cast<Shader*>(start->node->material.get());
        const bool same_crop = !prev || uw_crop_marked(addr_of(prev->node.get())) == uw_crop_marked(addr_of(e->node.get()));
        if (same_crop && (s->vt->can_batch(s, prev, e) & 1) && u32(n) <= 15) {
            n++;
            continue;
        }
        if (n != 0) flush_batch(s, start, n);
        start = e;
        n = 1;
    }
    if (n != 0) flush_batch(shader ? shader : static_cast<Shader*>(start->node->material.get()), start, n);
    if (cropped) uw_crop_apply(false);
    c->draw_time = f32(c->draw_time) + engine::stopwatch_elapsed(&sw);
    if (!(flags & 4)) return;

    engine::Stopwatch cb;
    engine::stopwatch_construct(&cb);
    for (u32 i = 0; c->callbacks.first && i < c->callbacks.size(); ++i) call_delegate(c->callbacks.first.get()[i]);
    c->callback_time = f32(c->callback_time) + engine::stopwatch_elapsed(&cb);
}

}  // namespace gowc::render
