// SuperMedo God of War Collection PC - decompiled GOW1: render nodes of a mesh and the draw calls they make
// (see mesh.h).
#include <cstdio>
#include <cstring>

#include "sdk/cxxrt.h"
#include "gow1//assets/asset_handle.h"
#include "gow1/mem/heap.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "sdk/gcm_inline.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_006d3158[];    // the renderer's "none" handle
extern gowc::u8 g_00562688[];    // the 3x4 identity
}

namespace gowc::render {

// @gow1 00225fb8 @gow2 00175cf8  (slot 0x14) the node stamped with the frame number; returns 1
u32 node_stamp_frame(RenderNode* self) {
    reinterpret_cast<MeshNode*>(self)->_14 = s32(u32(g_gfx->frame));
    return 1;
}

namespace {

// mesh.h types slot 0x14 as void(RenderNode*); the PS3 slot returns 1 in r3
auto* const kStampFrame = reinterpret_cast<void (*)(RenderNode*)>(node_stamp_frame);

// @gow1 003c995c @gow2 003d2ec4
void node_base_destruct(RenderNode* self) {
    self->vt = &g_node_base_vt;
    transform_mid_destruct(reinterpret_cast<GfxTransform*>(self));
}

// @gow1 003c9918 @gow2 003d2e80
void node_base_destroy(RenderNode* self) {
    node_base_destruct(self);
    mem::free_checked(self);
}

}  // namespace

const RenderNodeVt g_node_base_vt = {   // @gow1 004d82c0 @gow2 005130e8
    node_base_destruct, node_base_destroy, reinterpret_cast<void (*)(RenderNode*, const u8*)>(gowc::sdk::pure_virtual_called),
    reinterpret_cast<be<f32>* (*)(RenderNode*)>(gowc::sdk::pure_virtual_called),
    reinterpret_cast<void (*)(RenderNode*, const be<f32>*)>(gowc::sdk::pure_virtual_called), kStampFrame,
};

namespace {

u32 none_handle() { return *reinterpret_cast<be<u32>*>(g_006d3158); }

// @gow1 00201da8 @gow2 00159dbc  a mesh node draws through its stream nodes
void mesh_node_draw(RenderNode*, const u8*) {}

}  // namespace

// (these two are outside the anonymous namespace, GOW2's GS packet table names them)
// @gow1 003b5480 @gow2 003da468 @gow2 003bf9a0
be<f32>* mesh_node_transform(RenderNode* self) {
    return static_cast<MeshNode*>(self)->transform;
}

// @gow1 003b548c @gow2 003da474 @gow2 003bf9ac
void mesh_node_set_transform(RenderNode* self, const be<f32>* m) {
    std::memcpy(static_cast<MeshNode*>(self)->transform, m, 0x30);
}

namespace {

// @gow1 003b5408 @gow2 003bf928  a stream node's transform is its mesh node's
be<f32>* stream_node_transform(RenderNode* self) {
    return reinterpret_cast<MeshNode*>(ptr<u8>(u32(self->_10)))->transform;
}

// @gow1 003b5418 @gow2 003bf938
void stream_node_set_transform(RenderNode* self, const be<f32>* m) {
    std::memcpy(reinterpret_cast<MeshNode*>(ptr<u8>(u32(self->_10)))->transform, m, 0x30);
}

void stream_node_draw(RenderNode* self, const u8* vertex_map);
void mesh_node_destruct(RenderNode* self);
void mesh_node_destroy(RenderNode* self);
void stream_node_destruct(RenderNode* self);
void stream_node_destroy(RenderNode* self);

const RenderNodeVt g_mesh_node_vt = {   // @gow1 004d7ed0 @gow2 00512ee0
    mesh_node_destruct, mesh_node_destroy, mesh_node_draw, mesh_node_transform, mesh_node_set_transform,
    kStampFrame,
};
const RenderNodeVt g_stream_node_vt = {   // @gow1 004d7eb0 @gow2 00512ec0
    stream_node_destruct, stream_node_destroy, stream_node_draw, stream_node_transform, stream_node_set_transform,
    nullptr,
};

// @gow1 002022ec @gow2 0015a300  @gow1 00202114 @gow2 0015a128  (0x202114 inlines the handle destructor) the mesh's handle released, the skinning buffer freed, then the node base
void mesh_node_destruct(RenderNode* self) {
    auto* n = static_cast<MeshNode*>(self);
    n->vt = &g_mesh_node_vt;
    assets::handle_destruct(&n->handle);
    vertex_buffer_release(reinterpret_cast<VertexBuffer*>(&n->skin));
    n->vt = &g_node_base_vt;
    transform_mid_destruct(reinterpret_cast<GfxTransform*>(n));
}

// @gow1 002021f4 @gow2 0015a208
void mesh_node_destroy(RenderNode* self) {
    mesh_node_destruct(self);
    mem::free_checked(self);
}

// @gow1 00201ac0 @gow2 00159ad4  @gow1 00201af0 @gow2 00159b04
void stream_node_destruct(RenderNode* self) {
    self->vt = &g_stream_node_vt;
    transform_mid_destruct(reinterpret_cast<GfxTransform*>(self));
}

// @gow1 00201a7c @gow2 00159a90
void stream_node_destroy(RenderNode* self) {
    stream_node_destruct(self);
    mem::free_checked(self);
}

// @gow1 00226014  @gow1 00225fd0 @gow2 00175d10 @gow2 00175d54
void node_base_construct(RenderNode* n) {
    transform_mid_construct(reinterpret_cast<GfxTransform*>(n), 2);
    n->vt = &g_node_base_vt;
    reinterpret_cast<MeshNode*>(n)->_14 = -1;
    n->_10 = addr_of(n);
}

}  // namespace

// @gow1 00216900 @gow2 001685fc  @gow1 00216954 @gow2 00168650
void skin_init(bep<GcmHeapBlock>* skin) {
    *skin = nullptr;
}

// @gow1 0021690c @gow2 00168608  a skin buffer of 'size' bytes from VRAM (4-byte aligned; no caller in this build)
void skin_alloc(bep<GcmHeapBlock>* skin, u32 size) {
    *skin = gfx_vram_alloc(g_gfx.get(), size, 4, 1, 0);
}

namespace {

// @gow1 00201f60 @gow2 00159f74  @gow1 00201dac @gow2 00159dc0
void mesh_node_construct(MeshNode* n, const assets::AssetHandle* handle, Mesh* mesh) {
    node_base_construct(n);
    n->vt = &g_mesh_node_vt;
    std::memcpy(n->transform, g_00562688, 0x30);
    skin_init(&n->skin);
    for (int i = 0; i < 16; ++i) n->matrix[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    for (auto& w : n->_8c) w = 0;
    n->_d4 = 1.0f;
    n->_d8 = 0;
    n->mesh = mesh;
    // a copy of the mesh's handle (as the base handle class)
    n->handle.vt = &assets::g_handle_base_vt;
    n->handle.locked = 0;
    assets::AssetEntry* e = handle->entry.get();
    n->handle.entry = e;
    e->refs = s32(e->refs) + 1;
    if (handle->locked) {
        assets::entry_lock(e);
        n->handle.locked = 1;
    }
}

// @gow1 00201cf4 @gow2 00159d08  @gow1 00201c40 @gow2 00159c54
void stream_node_construct(StreamNode* n, MeshNode* owner, const MeshStream* s) {
    transform_mid_construct(reinterpret_cast<GfxTransform*>(n), 2);
    n->vt = &g_stream_node_vt;
    n->_10 = addr_of(owner);
    n->stream = s;
    const s16 material = s->material;
    if (material != -1) {
        auto* materials = owner->mesh->materials.first.get();
        n->material = materials[material].px.get();
    }
    n->_24 = -1;
    n->_1c = 0;
    n->_18 = 0;
    n->_20 = -1;
}

}  // namespace

// @gow1 001fd2b8 @gow2 001568f0  the object kept under 'id' (draw_context_keep), or nullptr
void* draw_context_find_ref(DrawContext* c, u32 id) {
    for (DrawContextRef* r = c->_30.begin_ptr(); r != c->_30.end_ptr(); ++r) {
        if (u32(r->id) == id) return r->obj.px.get();
    }
    return nullptr;
}

// @gow1 001fd27c @gow2 001568b4  @gow1 001fca50 @gow2 00156088
RenderNode* draw_context_node(DrawContext* c, u32 handle) {
    if (handle == none_handle()) return nullptr;
    HandleSlot* slot = c->slots.begin_ptr() + (handle & 0xffff);
    return ptr<RenderNode>(u32(slot->_04));
}

// @gow1 001fce18 @gow2 00156450  a block of 'bytes' with 'count' pointer slots after it, under a free handle
u32 handles_alloc(DrawContext* c, u32 count, u32 bytes, NodeBlock* block) {
    u8* mem = static_cast<u8*>(sdk::memalign(0x80, count * 4 + bytes));
    HandleNode* head = c->free.list.get();
    if (head->next.get() != head) {
        HandleNode* first = c->free.next.get();
        HandleSlot* slot = (first && first != head) ? first->slot.get() : nullptr;
        const u32 index = slot->index;
        slot->_08 = bytes;
        slot->_04 = addr_of(mem);
        // unlink the slot's node from the free list
        HandleNode* n = c->nodes.begin_ptr()[index].get();
        HandleNode* prev = n->prev.get();
        n->list = n;
        prev->next = n->next.get();
        HandleNode* next = n->next.get();
        n->next = n;
        next->prev = prev;
        n->prev = n;
        if (index != 0xffffffff) {
            block->next = mem;
            block->slots_left = count;
            block->bytes_left = bytes;
            block->table = reinterpret_cast<be<u32>*>(mem + bytes);
            return (count & 0xffff) << 16 | (index & 0xffff);
        }
    }
    block->slots_left = 0;
    block->bytes_left = 0;
    block->table = nullptr;
    block->next = nullptr;
    sdk::free(mem);
    std::puts("CRENDERER WARNING: Out of render handles");
    return none_handle();
}

// @gow1 001fcce4 @gow2 0015631c  the handle's nodes destroyed, the slot back on the free list, the block freed
void handles_free(DrawContext* c, u32 handle) {
    if (handle == none_handle()) return;
    const u32 index = handle & 0xffff;
    const u32 count = handle >> 16;
    HandleSlot* slot = c->slots.begin_ptr() + index;
    HandleNode* n = c->nodes.begin_ptr()[index].get();
    const u32 mem_addr = slot->_04;
    const u32 bytes = slot->_08;
    slot->_04 = 0;
    slot->_08 = 0;

    HandleNode* prev = n->prev.get();
    HandleNode* next = n->next.get();
    prev->next = next;
    next->prev = prev;
    HandleNode* head = &c->free;
    n->list = head->list.get();
    n->next = head;
    HandleNode* last = head->prev.get();
    n->prev = last;
    head->prev = n;
    last->next = n;

    auto* table = ptr<be<u32>>(mem_addr + bytes);
    for (u32 i = 0; i < count; ++i) {
        auto* node = ptr<RenderNode>(u32(table[i]));
        node->vt->dtor(node);
    }
    sdk::free(ptr<void>(mem_addr));   // PS3: 0x32ced8
}

namespace {

// the next node of the block
u8* block_take(NodeBlock* b, u32 size) {
    u8* p = b->next;
    *b->table = addr_of(p);
    ++b->table;
    --b->slots_left;
    b->bytes_left -= size;
    b->next = p + size;
    return p;
}

}  // namespace

// @gow1 0021fb74 @gow2 0018156c  a render handle freed (its nodes destroyed) in the draw context
void render_handle_free(u32 handle) { handles_free(g_draw_context.get(), handle); }

// @gow1 0021fba4 @gow2 0018159c  a 0x130-byte GS/VU packet node under one handle
u32 gs_packet_handle_create() {
    NodeBlock block{};
    const u32 h = handles_alloc(g_draw_context.get(), 1, 0x130, &block);
    gs_packet_node_construct(block_take(&block, 0x130));
    return h;
}

// @gow1 001fdcc8 @gow2 001573fc  mesh_node_create's handle (returned in a struct on the PS3) written to *out
u32* draw_context_create_mesh_node(u32* out, DrawContext* c, assets::AssetHandle* lock, Mesh* mesh) {
    *out = mesh_node_create(c, lock, mesh);
    return out;
}

// @gow1 003b0d28 @gow2 003bbed8  a mesh node and one stream node per draw range, under one handle
// @gow1 003af034 @gow2 003ba1e4 (vector<u32>::push_back, ps3std::vector)
u32 mesh_node_create(DrawContext* c, assets::AssetHandle* handle, Mesh* mesh) {
    u32 streams = 0, count = 1, bytes = sizeof(MeshNode);
    if (mesh->streams.first) {
        streams = mesh->streams.size();
        count = streams + 1;
        bytes = streams * sizeof(StreamNode) + sizeof(MeshNode);
    }
    NodeBlock block{};
    const u32 h = handles_alloc(c, count, bytes & ~3u, &block);
    if (h == none_handle()) return h;

    ps3std::vector<be<u32>> nodes;
    nodes.construct();
    nodes.reserve(streams);
    for (u32 i = 0; i < streams; ++i) {
        be<u32> p;
        p = addr_of(block_take(&block, sizeof(StreamNode)));
        nodes.push_back(p);
    }
    auto* owner = reinterpret_cast<MeshNode*>(block_take(&block, sizeof(MeshNode)));
    mesh_node_construct(owner, handle, mesh);
    StreamNode* prev = nullptr;
    for (u32 i = 0; mesh->streams.first && i < mesh->streams.size(); ++i) {
        auto* n = ptr<StreamNode>(u32(nodes.begin_ptr()[i]));
        stream_node_construct(n, owner, mesh->streams.first.get() + i);
        if (prev) prev->next = n;
        prev = n;
    }
    if (nodes.first) mem::free_checked(nodes.first.get());
    return h;
}

// ---------------------------------------------------------------- the device's draw calls

// @gow1 0020c580 @gow2 001623f8  the colour masks of the bound targets and the antialiasing control
void output_state_apply(OutputState* s) {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    cellGcmReserveMethodSize(ctx, 6);
    Gfx* g = g_gfx.get();
    const RenderTargets& t = g->targets;
    u32 mask = 0;
    if (t.color[0] || !t.depth) {
        mask = (s->write_r ? 0x10000u : 0) | (s->write_g ? 0x100u : 0) | s->write_b |
               (s->write_a ? 0x1000000u : 0);
    }
    ctx = gCellGcmCurrentContext.get();
    gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_COLOR_MASK, mask);
    u32 mrt = 0;
    if (t.color[1])
        mrt = (s->write_r ? 0x20u : 0) | (s->write_g ? 0x40u : 0) | (s->write_b ? 0x80u : 0) |
              (s->write_a ? 0x10u : 0);
    if (t.color[2])
        mrt |= (s->write_r ? 0x200u : 0) | (s->write_g ? 0x400u : 0) | (s->write_b ? 0x800u : 0) |
               (s->write_a ? 0x100u : 0);
    if (t.color[3])
        mrt |= (s->write_r ? 0x2000u : 0) | (s->write_g ? 0x4000u : 0) | (s->write_b ? 0x8000u : 0) |
               (s->write_a ? 0x1000u : 0);
    ctx = gCellGcmCurrentContext.get();
    gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_COLOR_MASK_MRT, mrt);
    // {sample mask 0xffff, alpha to coverage, enable}
    u32 aa = 0xffff0000;
    if (u32(g->surface_aa) != 0 && !s->no_antialiasing) aa = s->alpha_to_coverage ? 0xffff0011 : 0xffff0001;
    ctx = gCellGcmCurrentContext.get();
    gcm::method1_unsafe(ctx, CELL_GCM_NV4097_SET_ANTI_ALIASING_CONTROL, aa);
    if (CellCgbFragmentProgramConfiguration* f = s->fragment.get()) cellGcmSetFragmentProgramLoad(ctx, f);
}

// @gow1 001f4d70 @gow2 0014e3a8  the vertex arrays the bound shader reads: vertex_map holds one stream index per
// attribute (a nibble each, attribute 0 lowest) and, at +8, the attributes the program reads (a bit each)
void gfx_bind_vertex_streams(Gfx* g, const u8* vertex_map, VertexFormat* f, u64 key_a, u64 key_b) {
    if (u64(g->_160) == key_a && u64(g->_168) == key_b) return;
    const u32 used = ~u32(*reinterpret_cast<const be<u16>*>(vertex_map + 8));   // 0 bits: read
    g->_160 = key_a;
    g->_168 = key_b;
    u64 map = *reinterpret_cast<const be<u64>*>(vertex_map);
    u32 bits = used;
    for (u32 i = 0; i < 16; ++i, bits >>= 1, map >>= 4) {
        if (bits & 1) continue;
        const VertexStream& s = f->streams[map & 0xf];
        const u16 stride = s.stride;
        if (stride == 0) {
            cellGcmSetVertexDataArray(gCellGcmCurrentContext.get(), u8(i), 0, 0, 0, 2 /* CELL_GCM_VERTEX_F */, 0, 0);
        } else {
            const VertexTypeGcm& t = g_vertex_type_gcm[u16(s.type)];
            cellGcmSetVertexDataArray(gCellGcmCurrentContext.get(), u8(i), 0, u8(stride), u8(u32(t.size)),
                                      u8(u32(t.type)), u8(u32(s.location)),
                                      stride * u32(f->base_vertex) + u32(s.offset) + u32(s.attr_offset));
        }
    }
    // the arrays the previous shader read and this one does not
    bits = used & ~u32(g->_170);
    for (u32 i = 0; bits && i < 16; ++i, bits >>= 1)
        if (bits & 1)
            cellGcmSetVertexDataArray(gCellGcmCurrentContext.get(), u8(i), 0, 0, 0, 2 /* CELL_GCM_VERTEX_F */, 0, 0);
    g->_170 = used;
    cellGcmSetInvalidateVertexCache(gCellGcmCurrentContext.get());
}

// @gow1 001f4b54 @gow2 0014e18c
void gfx_bind_indices(Gfx* g, IndexBuffer* ib) {
    GcmHeapBlock* b = ib->block.get();
    cellGcmAddressToOffset(b->address.get(), &g->_154);
    g->_158 = u32(b->location);
    g->_15c = u32(ib->type);
}

// @gow1 001f5b84 @gow2 0014f1bc
void gfx_draw_indexed(Gfx* g, u32 primitive, u32 first_vertex, u32 vertex_count, u32 first_index,
                      u32 index_count) {
    (void)first_vertex;
    (void)vertex_count;
    output_state_apply(reinterpret_cast<OutputState*>(g->_0bc.get()));
    const u32 type = g->_15c;
    u32 skip = 0;
    if (first_index != 0) {
        if (type == 0) skip = first_index * 4;
        else if (type == 1) skip = first_index * 2;
    }
    cellGcmSetDrawIndexArray(gCellGcmCurrentContext.get(), u8(u32(g_primitive_gcm[primitive])), index_count,
                             u8(type), u8(u32(g->_158)), skip + u32(g->_154));
}

namespace {

// @gow1 00201b20 @gow2 00159b34
void stream_node_draw(RenderNode* self, const u8* vertex_map) {
    auto* n = static_cast<StreamNode*>(self);
    auto* owner = reinterpret_cast<MeshNode*>(ptr<u8>(u32(n->_10)));
    VertexFormat* f = owner->mesh->format.get();
    // the cache key is the shader's stream map (the vertex map's first 8 bytes, `ld r6, 0(r28)` at GOW1
    // 0x201b94 / GOW2 0x159ba8) with the format: two shaders that read different streams of one mesh rebind it
    // (b130: a constant key here left the final pass without its texcoord array after a movie)
    const u64 key = u64(*reinterpret_cast<const be<u64>*>(vertex_map));
    if (owner->skin) {
        auto* skin = reinterpret_cast<VertexBuffer*>(&owner->skin);
        vertex_format_set_stream(f, 0, 0, 0x1c, 2, skin);
        vertex_format_set_stream(f, 1, 0x10, 0x1c, 1, skin);
    }
    gfx_bind_vertex_streams(g_gfx.get(), vertex_map, f, key, addr_of(f));
    gfx_bind_indices(g_gfx.get(), &f->indices);
    const MeshStream* s = n->stream.get();
    gfx_draw_indexed(g_gfx.get(), s32(u32(s->primitive)), s->first_vertex, s->vertex_count, s->first_index,
                     s->index_count);
}

}  // namespace

// ---- transform nodes: the GfxTransform base part (vt, kind, sibling link at +8) plus a payload.
// Each vtable is just {dtor, destroy}; the destructors reset to the base and run its destructor.
namespace {
struct TransformNode;
struct TransformNodeVt {
    void (*dtor)(TransformNode* self);      // 0x00
    void (*destroy)(TransformNode* self);   // 0x04
};
struct TransformNode {
    bep<const TransformNodeVt> vt;   // 0x00
    be<u32> kind;                    // 0x04
    bep<TransformNode> next;         // 0x08 the next sibling
};

// kind 0: a 0x68-byte state block (defaults from 0x267ef4)
struct StateNode : TransformNode {
    u8 state[0x68];   // 0x0c
};
static_assert(sizeof(StateNode) == 0x74);

// kind 1: bounds and a list of children (built by 0x3ae2c8)
struct BoundsNode : TransformNode {
    be<u32> _0c;                    // 0x0c
    be<f32> bounds[6];              // 0x10
    bep<TransformNode> children;    // 0x28 linked through 'next'
};
static_assert(sizeof(BoundsNode) == 0x2c);

GfxTransform* as_transform(TransformNode* n) { return reinterpret_cast<GfxTransform*>(n); }

void state_node_destruct(TransformNode* n);
void state_node_destroy(TransformNode* n);
void bounds_node_destruct(TransformNode* n);
void bounds_node_destroy(TransformNode* n);
const TransformNodeVt g_state_node_vt = {state_node_destruct, state_node_destroy};     // @gow1 004d7ea0
const TransformNodeVt g_bounds_node_vt = {bounds_node_destruct, bounds_node_destroy};  // @gow1 004d7ef0 @gow2 00512f00

// @gow1 002018b4 @gow2 0015979c @gow2 001597cc @gow2 001598c8  @gow1 002018e4 @gow2 001598f8
void state_node_destruct(TransformNode* n) {
    n->vt = &g_state_node_vt;
    transform_base_destruct(as_transform(n));
}
// @gow1 00201870 @gow2 00159758 @gow2 00159884
void state_node_destroy(TransformNode* n) {
    n->vt = &g_state_node_vt;
    transform_base_destruct(as_transform(n));
    mem::free_checked(n);
}
// @gow1 00202414 @gow2 0015a424  @gow1 00202444 @gow2 0015a454
void bounds_node_destruct(TransformNode* n) {
    n->vt = &g_bounds_node_vt;
    transform_base_destruct(as_transform(n));
}
// @gow1 002023d0 @gow2 0015a3e0
void bounds_node_destroy(TransformNode* n) {
    n->vt = &g_bounds_node_vt;
    transform_base_destruct(as_transform(n));
    mem::free_checked(n);
}
}  // namespace

// @gow1 00201914 @gow2 00159928  @gow1 00201970 @gow2 00159984  the state block copied from 'state'
void state_node_construct_copy(void* node, const void* state) {
    auto* n = static_cast<StateNode*>(node);
    transform_base_construct(as_transform(n), 0);
    n->vt = &g_state_node_vt;
    std::memcpy(n->state, state, sizeof(n->state));
}
// @gow1 00267ef4 @gow2 00188f0c @gow1 00267fa0 @gow2 00188fb8  a 0x68-byte state block at its defaults: the 3x4 identity (+0x00), -1 at +0x30 and +0x60,
// 1.0 at +0x40 and +0x44, the flag byte +0x48 set, the rest of +0x4c..+0x67 cleared (+0x34..+0x3f untouched)
void render_state_defaults(void* state) {
    u8* b = static_cast<u8*>(state);
    auto w = [b](u32 off) -> be<u32>& { return *reinterpret_cast<be<u32>*>(b + off); };
    w(0x30) = 0xffffffffu;
    for (u32 off = 0; off < 0x30; off += 4) w(off) = u32(*reinterpret_cast<be<u32>*>(g_00562688 + off));
    *reinterpret_cast<be<f32>*>(b + 0x44) = 1.0f;
    b[0x48] = 1;
    *reinterpret_cast<be<f32>*>(b + 0x40) = 1.0f;
    b[0x50] = 0;
    w(0x4c) = 0;
    w(0x54) = 0;
    w(0x58) = 0;
    w(0x64) = 0;
    w(0x5c) = 0;
    w(0x60) = 0xffffffffu;
}

// @gow1 002019cc @gow2 001599e0  @gow1 00201a24 @gow2 00159a38  the state block at its defaults
void state_node_construct(void* node) {
    auto* n = static_cast<StateNode*>(node);
    transform_base_construct(as_transform(n), 0);
    n->vt = &g_state_node_vt;
    render_state_defaults(n->state);
}
// @gow1 00202474 @gow2 0015a484  'child' appended to the end of the node's child list
void bounds_node_add_child(void* node, void* child) {
    auto* n = static_cast<BoundsNode*>(node);
    auto* c = static_cast<TransformNode*>(child);
    TransformNode* last = n->children.get();
    if (!last) {
        n->children = c;
        return;
    }
    while (last->next) last = last->next.get();
    last->next = c;
}

// @gow1 001fcf94 @gow2 001565cc  a default state node under one handle (the handle is not checked: a failed
// allocation stores through the empty block like the PS3 code)
u32* draw_context_create_state_node(u32* out, DrawContext* c) {
    NodeBlock block{};
    *out = handles_alloc(c, 1, sizeof(StateNode), &block);
    state_node_construct(block_take(&block, sizeof(StateNode)));
    return out;
}
namespace {

// a kind-1 node under the mesh node with the given bounds and no children yet
BoundsNode* bounds_node_init(u8* p, MeshNode* mesh_node, const be<f32>* bounds) {
    auto* n = reinterpret_cast<BoundsNode*>(p);
    transform_base_construct(as_transform(n), 1);
    n->vt = &g_bounds_node_vt;
    n->_0c = addr_of(mesh_node);
    std::memcpy(n->bounds, bounds_empty(), sizeof(n->bounds));
    std::memcpy(n->bounds, bounds, sizeof(n->bounds));
    n->children = nullptr;
    return n;
}

}  // namespace

// @gow1 003ae2c8 @gow2 003b9090  a mesh node under a bounds node with the mesh's bounds, its stream nodes the children;
// unless flat, with more than one stream each stream node sits in a bounds node of its own (the stream's
// bounds). All under one handle (in the order root, mesh node, then per stream [bounds node,] stream node).
u32* bounds_tree_create(u32* out, DrawContext* c, assets::AssetHandle* lock, Mesh* mesh, u32 flat) {
    s32 streams = 0;
    u32 count = 2, bytes = 0;
    if (mesh->streams.first) {
        streams = s32(mesh->streams.size());
        count = u32(streams) + 2;
        bytes = u32(streams) * sizeof(StreamNode);
    }
    bool grouped = false;
    u32 fixed = sizeof(BoundsNode) + sizeof(MeshNode);   // 0x118
    if (flat == 0 && streams > 1) {
        grouped = true;
        count += u32(streams);
        fixed += u32(streams) * sizeof(BoundsNode);
    }
    NodeBlock block{};
    *out = handles_alloc(c, count, (bytes + fixed) & ~3u, &block);
    if (*out == none_handle()) return out;

    // the root: the mesh's bounds; its _0c is the mesh node once that is built
    auto* root = reinterpret_cast<BoundsNode*>(block_take(&block, sizeof(BoundsNode)));
    transform_base_construct(as_transform(root), 1);
    root->_0c = 0u;
    root->vt = &g_bounds_node_vt;
    std::memcpy(root->bounds, bounds_empty(), sizeof(root->bounds));
    std::memcpy(root->bounds, &mesh->bounds, sizeof(root->bounds));
    auto* mesh_node = reinterpret_cast<MeshNode*>(block_take(&block, sizeof(MeshNode)));
    root->children = nullptr;
    mesh_node_construct(mesh_node, lock, mesh);
    root->_0c = addr_of(mesh_node);

    for (u32 i = 0; mesh->streams.first && i < mesh->streams.size(); ++i) {
        const MeshStream* st = mesh->streams.first.get() + i;
        if (grouped) {
            BoundsNode* group = bounds_node_init(block_take(&block, sizeof(BoundsNode)), mesh_node,
                                                 reinterpret_cast<const be<f32>*>(&st->bounds));
            auto* sn = reinterpret_cast<StreamNode*>(block_take(&block, sizeof(StreamNode)));
            stream_node_construct(sn, mesh_node, st);
            bounds_node_add_child(group, sn);
            bounds_node_add_child(root, group);
        } else {
            auto* sn = reinterpret_cast<StreamNode*>(block_take(&block, sizeof(StreamNode)));
            stream_node_construct(sn, mesh_node, st);
            bounds_node_add_child(root, sn);
        }
    }
    return out;
}

// @gow1 001fd034 @gow2 0015666c  0x3ae2c8's handle (returned in a struct) written to *out
u32* draw_context_create_bounds_tree(u32* out, DrawContext* c, void* lock, void* mesh, u32 flat) {
    u32 h;
    bounds_tree_create(&h, c, static_cast<assets::AssetHandle*>(lock), static_cast<Mesh*>(mesh), flat);
    *out = h;
    return out;
}

}  // namespace gowc::render
