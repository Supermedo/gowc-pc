// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the GS/VU packet shader's slots and the
// packet's draw (moved from src/gow1/render/gs_packet.cpp).
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/gs_packet.h"
#include "gow1/render/mesh.h"
#include "gow1/render/shader.h"
#include "gow1/render/shader_hashes.h"

extern "C" {
extern gowc::u8 g_00753180[];            // current scene target in the first word, the shader hashes after
}

namespace gowc::render {

// @gow1 003b4834 @gow2 003da524
void gs_shader_destruct(Shader* self) {
    self->vt = &g_gs_shader_vt;
    destruct(self);
}

// @gow1 003b47f0 @gow2 003da4e0
void gs_shader_destroy(Shader* self) {
    gs_shader_destruct(self);
    mem::free_checked(self);
}

// @gow1 003b4864 @gow2 003da554  the draw-list sort key: pass in bits 60..62, slot in bits 55..58
u64 gs_shader_sort_key(Shader* self, u32, u64) {
    auto* sh = static_cast<GsPacketShader*>(self);
    return (u64(u32(sh->pass)) & 7) << 60 | 0x0000080000080000ull | (u64(u32(sh->slot)) & 0xf) << 55;
}

// @gow1 003b488c @gow2 003da57c  one item's records: the projection and the target texture; a kind-0 shader also the
// default shader's transform, colours and UV transforms
void gs_shader_set_constants(Shader* self, s32, const DrawEntry*, u32 kind, u32, ConstWriter* w) {
    if (kind != 1) return;
    auto* sh = static_cast<GsPacketShader*>(self);
    const auto* h = reinterpret_cast<const ShaderParamHashes*>(g_00753180 + 4);
    const_writer_put64(w, g_007d3200.projection, &sh->projection);
    if (u32 tex = sh->extra_ptr)
        const_writer_put_texture(w, h->texture, ptr<Texture>(tex), sh->flag_108, sh->flag_109, 0);
    if (u32(sh->kind) != 0) return;
    const_writer_put64(w, h->transforms[0], &sh->extra);
    const_writer_put16(w, h->material_color, sh->ones);
    const_writer_put16(w, h->specular, sh->ones);
    const be<f32> zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    const_writer_put16(w, h->emissive, zero);
    const be<f32> uv0[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    const_writer_put16(w, h->uv_transform[0], uv0);
    const be<f32> uv1[4] = {0.0f, 1.0f, 0.0f, 1.0f};
    const_writer_put16(w, h->uv_transform[1], uv1);
}

// @gow1 00200d70 @gow2 00183610  extra bit 4: indexed; else CALL the scratch buffer, or draw arrays from vb_info
void gs_packet_draw(RenderNode* self, const u8* vertex_map) {
    auto* p = reinterpret_cast<GsDrawPacket*>(self);
    auto* fmt = reinterpret_cast<VertexFormat*>(reinterpret_cast<u8*>(p) + 0x48);
    const u64 key = u64(*reinterpret_cast<const be<u64>*>(vertex_map));
    Gfx* g = g_gfx.get();
    if (u32(p->extra) & 0x10) {
        be<u32>* info = p->vb_info.get();
        if (u32(info[0]) && u32(info[1])) {
            gfx_bind_vertex_streams(g, vertex_map, fmt, key, addr_of(p));
            gfx_bind_indices(g, reinterpret_cast<IndexBuffer*>(&p->ib.type));
            gfx_draw_indexed(g, 0, 0, u32(info[0]), 0, u32(info[1]));
        }
        return;
    }
    gfx_bind_vertex_streams(g, vertex_map, fmt, key, addr_of(p));
    if (p->scratch) {
        gfx_apply_state(g);
        gfx_call_block(g, p->scratch.get());
        gfx_count_draw(g);
        gfx_vram_free(g, p->scratch.get());
        p->scratch = nullptr;
        return;
    }
    be<u32>* info = p->vb_info.get();
    if (u32(info[0])) gfx_draw_bound_arrays(g, s32(u32(p->primitive)), 0, u32(info[0]));
}

// @gow1 001f4944 @gow2 0014df7c
u32 primitive_gcm(s32 kind) { return u32(g_primitive_gcm[kind]); }

}  // namespace gowc::render
