// SuperMedo God of War Collection PC - decompiled GOW1: renderer meshes built at run time (see mesh.h).
#include "gow1/render/mesh.h"

#include <cstring>

#include "gow1/assets/asset_handle.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gfx.h"
#include "sdk/libc.h"

extern "C" {
extern gowc::u8 g_00810638[];   // the asset unit's bounds record: +0x18 the empty box, +0x30 the infinite one
}

namespace gowc::render {

const be<u32> g_vertex_type_bytes[10] = {8, 12, 16, 4, 4, 4, 8, 4, 8, 4};   // @gow1 0047973c @gow2 004ba08c
// {CELL_GCM_VERTEX_*, components}: F2, F3, F4, UB4, UB256x4, SF2, SF4, S1x2, S1x4, CMP
const VertexTypeGcm g_vertex_type_gcm[10] = {   // @gow1 00478f60 @gow2 004b9bd8
    {2, 2}, {2, 3}, {2, 4}, {4, 4}, {7, 4}, {3, 2}, {3, 4}, {1, 2}, {1, 4}, {6, 1},
};
// triangles, triangle strip, triangle fan, lines, points, quads, lines?, line strip
const be<u32> g_primitive_gcm[8] = {5, 6, 7, 2, 1, 0x2601, 0x800, 0x801};   // @gow1 00478f40 @gow2 004b9bb8

void mesh_destruct(Mesh* m);
void mesh_destroy(Mesh* m);
const MeshVt g_mesh_vt = {mesh_destruct, mesh_destroy};   // @gow1 004d81b8 @gow2 00513060
const assets::AssetHandleVt g_handle_mesh_vt = {assets::handle_derived_destruct, assets::handle_derived_delete};   // @gow1 004d7db0 @gow2 00512e18

// ---------------------------------------------------------------- vertex attribute lists

// @gow1 00269330 @gow2 0018a348
VertexAttributes* vertex_attributes_create(u32 capacity) {
    auto* l = static_cast<VertexAttributes*>(sdk::memalign(0x10, capacity * 0x10 + 4));
    l->count = 0;
    return l;
}

// @gow1 00269268 @gow2 0018a280
void vertex_attributes_add(VertexAttributes* l, u32 name, u16 type, u16 flags, u8* data, u32 size) {
    VertexAttribute& a = l->attrs[u32(l->count)];
    a.name = name;
    a.data = data;
    a.type = type;
    a.flags = flags;
    a.size = size;
    l->count = u32(l->count) + 1;
}

// @gow1 00269398 @gow2 0018a3b0  the data the list owns
void vertex_attributes_free_data(VertexAttributes* l) {
    for (u32 i = 0; i < u32(l->count); ++i)
        if (u16(l->attrs[i].flags) & 4) sdk::free(l->attrs[i].data.get());
}

// @gow1 00269374 @gow2 0018a38c
void vertex_attributes_destroy(VertexAttributes* l) {
    sdk::free(l);
}

// @gow1 002692bc @gow2 0018a2d4
VertexAttribute* vertex_attributes_find(VertexAttributes* l, u32 name) {
    for (u32 i = 0; i < u32(l->count); ++i)
        if (u32(l->attrs[i].name) == name) return &l->attrs[i];
    return nullptr;
}

// @gow1 00269254 @gow2 0018a26c
u32 vertex_attribute_size(const VertexAttribute* a) {
    return g_vertex_type_bytes[u16(a->type)];
}

// ---------------------------------------------------------------- RSX buffers

namespace {

// @gow1 00216960 @gow2 0016865c @gow1 002169d8 @gow2 001686d4
void vertex_buffer_create(VertexBuffer* vb, const u8* data, u32 size) {
    GcmHeapBlock* b = gfx_vram_alloc(g_gfx, size, 4, 1, 0);
    vb->block = b;
    std::memcpy(b->address.get(), data, size);
}

// @gow1 00216a50 @gow2 0016874c
void vertex_buffer_alloc(VertexBuffer* vb, u32 size) {
    vb->block = gfx_vram_alloc(g_gfx, size, 4, 1, 0);
}

// @gow1 002167e4 @gow2 001684e0
u8* vertex_buffer_data(VertexBuffer* vb) {
    return vb->block->address.get();
}

// @gow1 00216588 @gow1 0021664c @gow2 00180dc8 @gow2 00180e8c  32-bit indices
void index_buffer_create(IndexBuffer* ib, const ps3std::vector<be<u32>>* indices) {
    const u32 bytes = indices->first ? u32(indices->last.get() - indices->first.get()) * 4 : 0;
    ib->block = gfx_vram_alloc(g_gfx, bytes, 4, 0, 1);
    ib->type = 0;
    std::memcpy(ib->block->address.get(), indices->first.get(), bytes);
}

}  // namespace

// @gow1 00216c04 @gow2 00168904 @gow1 00216d60 @gow2 00168a60  (an identical copy at 0x216d60)
void vertex_format_init(VertexFormat* f, u32 base_vertex) {
    f->base_vertex = base_vertex;
    f->stream_count = 10;
    for (VertexStream& s : f->streams) {
        s.offset = 0;
        s.location = 0;
        s.attr_offset = 0;
        s.type = 0xffff;
        s.stride = 0;
    }
    f->flags = 0;
}
namespace {

// copies one attribute of every vertex into the interleaved buffer
void interleave(u8* dst, const u8* src, u32 bytes, u32 stride, s32 vertices) {
    for (s32 i = 0; i < vertices; ++i) {
        std::memcpy(dst, src, bytes);
        dst += stride;
        src += bytes;
    }
}

}  // namespace

// @gow1 00216afc @gow2 001687fc  stream 'index' reads 'type' at 'attr_offset' in vertices of 'stride' bytes from vb
void vertex_format_set_stream(VertexFormat* f, u32 index, u32 attr_offset, u32 stride, u16 type, VertexBuffer* vb) {
    be<u32> offset;
    offset = 0;
    u32 location = 0;
    const u32 bit = index > 1 ? 1 : 0;
    if (vb) {
        GcmHeapBlock* b = vb->block.get();
        cellGcmAddressToOffset(b->address.get(), &offset);
        location = u32(b->location);
        f->flags = u32(f->flags) | bit;
    } else {
        f->flags = u32(f->flags) & ~bit;
    }
    VertexStream& s = f->streams[index];
    s.location = location;
    s.type = type;
    s.offset = u32(offset);
    s.attr_offset = attr_offset & 0xff;
    s.stride = u16(stride & 0xff);
}

// @gow1 0021a67c @gow2 0016c37c @gow2 0016cdc8  (the PS3 function takes a fourth argument it never reads)
void vertex_format_construct(VertexFormat* f, VertexAttributes* attrs, ps3std::vector<be<u32>>* indices) {
    vertex_format_init(f, 0);
    f->buffer_count = 0;
    index_buffer_create(&f->indices, indices);
    f->vertex_count = 0;
    VertexAttribute* pos = vertex_attributes_find(attrs, fourcc('P', 'O', 'S', '0'));
    VertexAttribute* col0 = vertex_attributes_find(attrs, fourcc('C', 'O', 'L', '0'));
    VertexAttribute* col1 = vertex_attributes_find(attrs, fourcc('C', 'O', 'L', '1'));
    VertexAttribute* col2 = vertex_attributes_find(attrs, fourcc('C', 'O', 'L', '2'));
    VertexAttribute* tex0 = vertex_attributes_find(attrs, fourcc('T', 'E', 'X', '0'));
    VertexAttribute* tex1 = vertex_attributes_find(attrs, fourcc('T', 'E', 'X', '1'));
    VertexAttribute* tex2 = vertex_attributes_find(attrs, fourcc('T', 'E', 'X', '2'));
    VertexAttribute* nrm = vertex_attributes_find(attrs, fourcc('N', 'R', 'M', '0'));
    VertexAttribute* boni = vertex_attributes_find(attrs, fourcc('B', 'O', 'N', 'I'));

    // the positions: a buffer of their own (a mesh always has them)
    {
        const u32 size = u32(pos->size);
        auto* vb = static_cast<VertexBuffer*>(mem::alloc(4));
        vertex_buffer_create(vb, pos->data.get(), size);
        f->buffers[u32(f->buffer_count)] = vb;
        f->buffer_count = u32(f->buffer_count) + 1;
    }
    const u32 pos_size = vertex_attribute_size(pos);
    vertex_format_set_stream(f, 0, 0, pos_size & 0xff, u16(pos->type), f->buffers[u32(f->buffer_count) - 1].get());
    const s32 vertices = s32(u32(pos->size) / vertex_attribute_size(pos));
    f->vertex_count = u32(vertices);

    const u32 nrm_size = nrm ? vertex_attribute_size(nrm) : 0;
    const u32 col0_size = col0 ? vertex_attribute_size(col0) : 0;
    const u32 col1_size = col1 ? vertex_attribute_size(col1) : 0;
    const u32 col2_size = col2 ? vertex_attribute_size(col2) : 0;
    const u32 tex0_size = tex0 ? vertex_attribute_size(tex0) : 0;
    const u32 tex1_size = tex1 ? vertex_attribute_size(tex1) : 0;
    const u32 tex2_size = tex2 ? vertex_attribute_size(tex2) : 0;
    const u32 boni_size = boni ? vertex_attribute_size(boni) : 0;
    const u32 stride = tex2_size + tex0_size + col0_size + col1_size + boni_size + tex1_size + nrm_size + col2_size;
    if (s32(stride) <= 0) return;

    // everything else interleaved in a second buffer
    auto* vb = static_cast<VertexBuffer*>(mem::alloc(4));
    vertex_buffer_alloc(vb, u32(vertices) * stride);
    f->buffers[u32(f->buffer_count)] = vb;
    f->buffer_count = u32(f->buffer_count) + 1;
    u8* base = vertex_buffer_data(vb);
    const u32 s8 = stride & 0xff;

    u32 at = 0;
    if (nrm) {
        interleave(base, nrm->data.get(), vertex_attribute_size(nrm), stride, vertices);
        vertex_format_set_stream(f, 1, 0, s8, u16(nrm->type), vb);
        at = vertex_attribute_size(nrm);
    }
    // a missing second/third colour (texture coordinate) repeats the last one present
    u32 last_type = 0xffffffff, last_size = 0;
    if (col0) {
        last_size = vertex_attribute_size(col0);
        last_type = u16(col0->type);
        interleave(base + at, col0->data.get(), last_size & 0xff, stride, vertices);
        vertex_format_set_stream(f, 2, at & 0xff, s8, u16(last_type), vb);
        at += last_size & 0xff;
    }
    if (col1) {
        last_size = vertex_attribute_size(col1);
        last_type = u16(col1->type);
        interleave(base + at, col1->data.get(), last_size & 0xff, stride, vertices);
        vertex_format_set_stream(f, 3, at & 0xff, s8, u16(last_type), vb);
        at += last_size & 0xff;
    } else if (last_type != 0xffffffff) {
        vertex_format_set_stream(f, 3, (at - last_size) & 0xff, s8, u16(last_type), vb);
    }
    if (col2) {
        const u32 size = vertex_attribute_size(col2) & 0xff;
        interleave(base + at, col2->data.get(), size, stride, vertices);
        vertex_format_set_stream(f, 4, at & 0xff, s8, u16(col2->type), vb);
        at += size;
    } else if (last_type != 0xffffffff) {
        vertex_format_set_stream(f, 4, (at - last_size) & 0xff, s8, u16(last_type), vb);
    }
    last_type = 0xffffffff;
    last_size = 0;
    if (tex0) {
        last_size = vertex_attribute_size(tex0);
        last_type = u16(tex0->type);
        interleave(base + at, tex0->data.get(), last_size & 0xff, stride, vertices);
        vertex_format_set_stream(f, 5, at & 0xff, s8, u16(last_type), vb);
        at += last_size & 0xff;
    }
    if (tex1) {
        last_size = vertex_attribute_size(tex1);
        last_type = u16(tex1->type);
        interleave(base + at, tex1->data.get(), last_size & 0xff, stride, vertices);
        vertex_format_set_stream(f, 6, at & 0xff, s8, u16(last_type), vb);
        at += last_size & 0xff;
    } else if (last_type != 0xffffffff) {
        vertex_format_set_stream(f, 6, (at - last_size) & 0xff, s8, u16(last_type), vb);
    }
    if (tex2) {
        const u32 size = vertex_attribute_size(tex2) & 0xff;
        interleave(base + at, tex2->data.get(), size, stride, vertices);
        vertex_format_set_stream(f, 7, at & 0xff, s8, u16(tex2->type), vb);
        at += size;
    } else if (last_type != 0xffffffff) {
        vertex_format_set_stream(f, 7, (at - last_size) & 0xff, s8, u16(last_type), vb);
    }
    if (boni) {
        interleave(base + at, boni->data.get(), vertex_attribute_size(boni), stride, vertices);
        vertex_format_set_stream(f, 9, at & 0xff, s8, u16(boni->type), vb);
        vertex_attribute_size(boni);
    }
}

// ---------------------------------------------------------------- bounds

// @gow1 002d2ce4 @gow2 001f5784
const Bounds* bounds_empty() {
    return reinterpret_cast<const Bounds*>(g_00810638 + 0x18);
}

// @gow1 002d2cf0 @gow2 001f5790
const Bounds* bounds_infinite() {
    return reinterpret_cast<const Bounds*>(g_00810638 + 0x30);
}

// @gow1 002d3780 @gow2 001f6220  the box grown by both corners of another
void bounds_add(Bounds* b, const Bounds* o) {
    auto grow = [b](const be<f32>* p) {
        for (int i = 0; i < 3; ++i) {
            const f32 v = p[i];
            if (v < f32(b->min[i])) b->min[i] = v;
        }
        for (int i = 0; i < 3; ++i) {
            const f32 v = p[i];
            if (f32(b->max[i]) < v) b->max[i] = v;
        }
    };
    grow(o->min);
    grow(o->max);
}

// ---------------------------------------------------------------- meshes

namespace {

// vector<T>(const vector<T>&): exactly size() elements (none allocated for an empty one)
template <class T, class Copy>
void vector_copy(ps3std::vector<T>* dst, const ps3std::vector<T>* src, Copy copy) {
    dst->construct();
    if (!src->first) return;
    const u32 n = u32(src->last.get() - src->first.get());
    if (n == 0) return;
    if (n > ps3std::max_size<T>()) ps3std::throw_length_error("vector<T> too long");
    T* buf = ps3std::allocate<T>(n);
    dst->first = buf;
    dst->end = buf + n;
    dst->last = buf;
    T* d = buf;
    for (const T* s = src->first.get(); s != src->last.get(); ++s, ++d) copy(d, *s);
    dst->last = d;
}

void copy_u32s(ps3std::vector<be<u32>>* dst, const ps3std::vector<be<u32>>* src) {
    vector_copy(dst, src, [](be<u32>* d, const be<u32>& s) { *d = s; });
}

}  // namespace

// @gow1 003c5e58 @gow2 003cf4c8  (the out-of-line copy constructor)
MeshStream::MeshStream(const MeshStream& o) {
    std::memcpy(&bounds, &o.bounds, sizeof(bounds));
    material = o.material;
    primitive = o.primitive;
    first_vertex = o.first_vertex;
    vertex_count = o.vertex_count;
    first_index = o.first_index;
    index_count = o.index_count;
    copy_u32s(&bones, &o.bones);
}

MeshStream::~MeshStream() {
    if (bones.first) mem::free_checked(bones.first.get());
    bones.construct();
}

// @gow1 00219c14 @gow2 0016b914
void mesh_stream_construct(MeshStream* s, const Bounds* bounds, s16 material, u32 primitive, u32 first_vertex,
                           u32 vertex_count, u32 first_index, u32 index_count,
                           const ps3std::vector<be<u32>>* bones) {
    std::memcpy(&s->bounds, bounds, sizeof(Bounds));
    s->material = material;
    s->primitive = primitive;
    s->first_vertex = first_vertex;
    s->vertex_count = vertex_count;
    s->first_index = first_index;
    s->index_count = index_count;
    copy_u32s(&s->bones, bones);
}

// ---------------------------------------------------------------- destruction

struct GsIndexBuffer;
void gs_index_release(GsIndexBuffer* ib);   // 0x216244 gs_packet.cpp (called with the index buffer less 4)

// @gow1 0021a50c @gow2 0016c20c @gow1 0021a5c4 @gow2 0016c2c4  the vertex buffers (VRAM, then the objects) and the index block
void vertex_format_destruct(VertexFormat* f) {
    for (s32 i = 0; i < s32(f->buffer_count); ++i) {
        if (VertexBuffer* vb = f->buffers[i].get()) {
            vertex_buffer_release(vb);
            mem::free_checked(vb);
        }
    }
    f->buffer_count = 0;
    gs_index_release(reinterpret_cast<GsIndexBuffer*>(reinterpret_cast<u8*>(&f->indices) - 4));
}

// @gow1 00216ec0 @gow2 00168bc0  @gow1 002170d4 @gow2 00168dd4 (an identical copy)
void mesh_destruct(Mesh* m) {
    m->vt = &g_mesh_vt;
    if (MeshStream* first = m->streams.first.get()) {
        for (MeshStream* s = first; s != m->streams.last.get(); ++s) s->~MeshStream();
        mem::free_checked(m->streams.first.get());
    }
    m->streams.construct();
    if (SharedPtr<void>* first = m->materials.first.get()) {
        for (SharedPtr<void>* p = first; p != m->materials.last.get(); ++p) {
            if (SharedCount* pn = p->pn.get()) shared_release(pn);
        }
        mem::free_checked(m->materials.first.get());
    }
    m->materials.construct();
    if (VertexFormat* f = m->format.get()) {
        vertex_format_destruct(f);
        mem::free_checked(f);
    }
}

// @gow1 002172e4 @gow2 00168fe4
void mesh_destroy(Mesh* m) {
    mesh_destruct(m);
    mem::free_checked(m);
}

// @gow1 00217b1c @gow2 0016981c  (unused goes to the vertex format constructor, which ignores it)
// @gow1 00217510 @gow2 00169210  the same constructor; 0x217b1c inlines more of the stream/bounds copies
// @gow1-inline 003c4ab8 @gow2 003ce128 (the materials vector's _Xlen)
void mesh_construct(Mesh* m, VertexAttributes* attrs, ps3std::vector<be<u32>>* indices,
                    const ps3std::vector<MeshStream>* streams, const ps3std::vector<SharedPtr<void>>* materials,
                    u8 unused, u8 flag) {
    (void)unused;
    m->vt = &g_mesh_vt;
    auto* f = static_cast<VertexFormat*>(mem::alloc(sizeof(VertexFormat)));
    vertex_format_construct(f, attrs, indices);
    m->format = f;
    vector_copy(&m->materials, materials, [](SharedPtr<void>* d, const SharedPtr<void>& s) {
        d->px = s.px.get();
        d->pn = s.pn.get();
        if (SharedCount* pn = s.pn.get()) atomic_add(&pn->use_count, 1);
    });
    vector_copy(&m->streams, streams, [](MeshStream* d, const MeshStream& s) { new (d) MeshStream(s); });
    std::memcpy(&m->bounds, bounds_empty(), sizeof(Bounds));
    m->_40 = flag;
    if (!m->streams.first) return;
    for (u32 i = 0; m->streams.first && i < m->streams.size(); ++i)
        bounds_add(&m->bounds, &m->streams.first.get()[i].bounds);
}

}  // namespace gowc::render
