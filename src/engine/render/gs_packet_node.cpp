// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the GS/VU packet render node's
// constructor and destructor, its index buffer and the kind-0 shader fill (moved from src/gow1/render/gs_packet.cpp; the index
// blocks' constructors).
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/render/gfx.h"
#include "gow1/render/gs_packet.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3std/vector.h"

extern "C" {
extern gowc::u8 g_00562688[];            // the 3x4 identity
}

namespace gowc::render {

namespace {
void set_identity4(be<f32>* m) {
    for (u32 i = 0; i < 16; ++i) m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}
}  // namespace

const be<u32> g_index_stride[2] = {4, 2};   // @gow1 0047903c @gow2 004ba070 bytes per index (0: 32-bit, 1: 16-bit)


// @gow1 003c4a20 @gow2 003ce080 @gow2 003ce084
void gs_index_nop() {}

// @gow1 00216348  @gow1 00216418 @gow2 00180b88 @gow2 00180c58
void gs_index_block_construct(GsIndexBuffer* ib, s32 type, s32 count) {
    s32 bytes = 0;
    if (type == 0) bytes = count * 4;
    else if (type == 1) bytes = count * 2;
    ib->block = gfx_vram_alloc(g_gfx.get(), u32(bytes), 4, 0, 1);
    ib->type = type;
}

// @gow1 002164c4 @gow1 00216710 @gow2 00180f50 @gow2 00180d04  16-bit indices copied from a vector (an odd byte count rounded down)
void gs_index_block_construct_copy(GsIndexBuffer* ib, const ps3std::vector<be<u16>>* indices) {
    const auto* begin = reinterpret_cast<const u8*>(indices->first.get());
    const u32 bytes = begin ? u32(reinterpret_cast<const u8*>(indices->last.get()) - begin) & ~1u : 0;
    ib->block = gfx_vram_alloc(g_gfx.get(), bytes, 4, 0, 1);
    ib->type = 1;
    if (bytes) std::memcpy(ib->block->address.get(), begin, bytes);
}

// @gow1 002163f4 @gow2 00180b64 @gow2 00180c34  @gow1 00216324
void gs_index_construct(GsIndexBuffer* ib) {
    ib->vt = &g_gs_index_vt;
    ib->type = -1;
    ib->block = nullptr;
    ib->bytes = 0;
}

// @gow1 00216244 @gow2 00180a84  @gow1 00216208 @gow2 00180a48  the RSX block (PS3 calls this with ib+4, past the vtable)
void gs_index_release(GsIndexBuffer* ib) {
    if (ib->block) gfx_vram_free(g_gfx.get(), ib->block.get());
}

// @gow1 00216280 @gow2 00180ac0  a main-memory RSX index buffer of stride[type] * count (0x80 aligned)
u8* gs_index_create(GsIndexBuffer* ib, u32 type, s32 count) {
    ib->type = s32(type);
    ib->bytes = s32(u32(g_index_stride[type]) * u32(count));
    if (ib->block) gfx_vram_free(g_gfx.get(), ib->block.get());
    ib->block = gfx_vram_alloc(g_gfx.get(), u32(ib->bytes), 0x80, 1, 0);
    return ib->block->address.get();
}

// @gow1 002015a4 @gow2 00183e44  @gow1 00200eec @gow2 0018378c  a 0x130-byte GS/VU packet node: identity transform, empty format, a 0x128-byte shader
void gs_packet_node_construct(void* node) {
    auto* p = static_cast<GsDrawPacket*>(node);
    transform_mid_construct(reinterpret_cast<GfxTransform*>(p), 2);
    p->unused_14 = -1;
    p->node._10 = addr_of(p);
    p->node.vt = &g_gs_packet_vt;
    std::memcpy(p->transform, g_00562688, 0x30);

    auto* f = reinterpret_cast<VertexFormat*>(reinterpret_cast<u8*>(p) + 0x48);
    f->base_vertex = 0;
    f->stream_count = 10;
    for (VertexStream& s : f->streams) {
        s.offset = 0;
        s.location = 0;
        s.attr_offset = 0;
        s.type = 0xffff;
        s.stride = 0;
    }
    f->flags = 0;
    p->vb.block = nullptr;
    gs_index_construct(&p->ib);
    p->primitive = u32(-1);
    p->attr_flags = 0x27;
    p->scratch = nullptr;

    auto* sh = static_cast<GsPacketShader*>(mem::alloc(sizeof(GsPacketShader)));
    SharedPtr<ShaderEffect> no_effect;
    no_effect.px = nullptr;
    no_effect.pn = nullptr;
    construct(static_cast<Shader*>(sh), no_effect);
    if (SharedCount* pn = no_effect.pn) shared_release(pn);

    sh->vt = &g_gs_shader_vt;
    sh->kind = 0;
    set_identity4(sh->projection.m);
    set_identity4(sh->extra.m);
    sh->pass_kind = 0;
    sh->pass = 0;
    sh->slot = 0;
    sh->flag_108 = 0;
    sh->flag_109 = 0;
    sh->extra_ptr = 0;
    sh->ones[0] = 1.0f;
    sh->ones[1] = 1.0f;
    sh->ones[2] = 1.0f;
    sh->ones[3] = 1.0f;
    sh->bit10 = 1;
    sh->bit2 = 0;
    p->node.material = sh;

    be<u32>* info = static_cast<be<u32>*>(mem::alloc(0x14));
    info[0] = 0;
    info[1] = 0;
    info[2] = 0;
    info[3] = 0;
    info[4] = 0;
    p->vb_info = info;
}

// @gow1 002014c0 @gow2 00183d60  @gow1 002012ec @gow2 00183b8c  scratch, vb_info, shader, index/vertex buffers, then the node base
void gs_packet_node_destruct(RenderNode* self) {
    auto* p = reinterpret_cast<GsDrawPacket*>(self);
    p->node.vt = &g_gs_packet_vt;
    if (p->scratch) gfx_vram_free(g_gfx.get(), p->scratch.get());
    mem::free_checked(p->vb_info.get());
    if (Shader* sh = static_cast<Shader*>(p->node.material.get())) sh->vt->destroy(sh);
    p->ib.vt = &g_gs_index_vt;
    gs_index_release(&p->ib);
    if (GcmHeapBlock* b = p->vb.block.get()) gfx_vram_free(g_gfx.get(), b);
    p->node.vt = &g_node_base_vt;
    transform_mid_destruct(reinterpret_cast<GfxTransform*>(self));
}

// @gow1 002013d0 @gow2 00183c70
void gs_packet_node_destroy(RenderNode* self) {
    gs_packet_node_destruct(self);
    mem::free_checked(self);
}

const GsIndexVt g_gs_index_vt = {   // @gow1 004d81a8 @gow2 00513258
    gs_index_create, gs_index_nop, nullptr, nullptr,
};

// (moved from src/gow1/render/gs_packet.cpp)
// @gow1 00200790 @gow2 00183030  shader kind 0: projection and extra matrices, pass kind / pass / slot, flags bits 20
// and 22, an extra pointer and a colour
void gs_shader_fill_kind0(GsDrawPacket* p, const engine::Mat4* proj, const engine::Mat4* extra, u32 extra_ptr,
                          u64 flags, u32 pass_kind, u32 pass, u32 slot, const be<f32>* colour) {
    auto* sh = static_cast<GsPacketShader*>(p->node.material.get());
    sh->kind = 0;
    std::memcpy(&sh->projection, proj, sizeof(engine::Mat4));
    std::memcpy(&sh->extra, extra, sizeof(engine::Mat4));
    sh->pass_kind = pass_kind;
    sh->pass = pass;
    sh->slot = slot;
    for (u32 i = 0; i < 4; ++i) sh->ones[i] = colour[i];
    sh->flag_108 = u8((flags >> 20) & 1);
    sh->flag_109 = u8((flags >> 22) & 1);
    sh->extra_ptr = extra_ptr;
}

}  // namespace gowc::render
