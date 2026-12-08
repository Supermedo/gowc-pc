// SuperMedo God of War Collection PC - decompiled GOW1: renderer meshes built at run time.
//
// A mesh is made from a vertex attribute list (named arrays: 'POS0', 'COL0'-'COL2', 'TEX0'-'TEX2', 'NRM0',
// 'BONI'), an index list and a list of draw ranges (streams). Its vertex format copies the positions into
// one RSX buffer and interleaves every other attribute into a second one; the indices go to a third. A
// mesh is drawn through render nodes: a mesh node (the object, its transform and the mesh's asset handle)
// and one stream node per draw range, all carved out of one block whose handle the draw context hands
// out. The loading screen's full-screen quad (draw_list.cpp) is the mesh the boot builds first.
#pragma once
#include "gowc/types.h"
#include "gow1/assets/asset_handle.h"
#include "gow1/render/gcm_heap.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3std/vector.h"

namespace gowc::core {
struct Reader;
}

namespace gowc::render {

struct Gfx;
struct DrawContext;

// ---- vertex attribute lists (C heap, 16-byte aligned)
struct VertexAttribute {
    be<u32> name;      // 0x00 a four-character code ('POS0', ...)
    be<u16> type;      // 0x04 index into the vertex type tables
    be<u16> flags;     // 0x06 bit 2: the list owns 'data' (C heap)
    bep<u8> data;      // 0x08
    be<u32> size;      // 0x0c bytes
};
static_assert(sizeof(VertexAttribute) == 0x10);

struct VertexAttributes {
    be<u32> count;                // 0x00
    VertexAttribute attrs[1];     // 0x04 (as many as the list was made for)
};

constexpr u32 fourcc(char a, char b, char c, char d) {
    return u32(u8(a)) << 24 | u32(u8(b)) << 16 | u32(u8(c)) << 8 | u32(u8(d));
}

VertexAttributes* vertex_attributes_create(u32 capacity);   // 0x269330
void vertex_attributes_add(VertexAttributes* l, u32 name, u16 type, u16 flags, u8* data, u32 size);   // 0x269268
void vertex_attributes_free_data(VertexAttributes* l);      // 0x269398
void vertex_attributes_destroy(VertexAttributes* l);        // 0x269374
VertexAttribute* vertex_attributes_find(VertexAttributes* l, u32 name);   // 0x2692bc
u32 vertex_attribute_size(const VertexAttribute* a);        // 0x269254 bytes per vertex

// a mesh file's vertex attributes (mesh_attributes.cpp). Kind 2 (versions 7 and up): the list is stored
// in the file and used in place, its data fields hold offsets from the list (flag bit 1) and become
// pointers. Kind 1 (version 6): separate arrays, copied into a new list that owns them. Kind 0: none.
VertexAttributes* vertex_attributes_read(core::Reader* r, u32 kind);   // 0x26a050

// the vertex type tables: bytes per vertex, and the RSX {type, component count} of each type
extern const be<u32> g_vertex_type_bytes[10];   // 0x47973c
struct VertexTypeGcm {
    be<u32> type;    // CELL_GCM_VERTEX_*
    be<u32> size;    // components
};
extern const VertexTypeGcm g_vertex_type_gcm[10];   // 0x478f60
extern const be<u32> g_primitive_gcm[8];            // 0x478f40 CELL_GCM_PRIMITIVE_* by primitive kind

// ---- RSX buffers
struct VertexBuffer {
    bep<GcmHeapBlock> block;   // 0x00
};
struct IndexBuffer {
    be<u32> type;              // 0x00 0: 32-bit indices, 1: 16-bit
    bep<GcmHeapBlock> block;   // 0x04
};

// where one vertex attribute comes from
struct VertexStream {
    be<u32> offset;        // 0x00 the buffer's RSX offset
    be<u32> location;      // 0x04 the buffer's memory (CELL_GCM_LOCATION_*)
    be<u32> attr_offset;   // 0x08 the attribute's offset in a vertex
    be<u16> type;          // 0x0c the vertex type (0xffff: none)
    be<u16> stride;        // 0x0e 0: not set
};
static_assert(sizeof(VertexStream) == 0x10);

// the RSX side of a mesh (0xfc)
struct VertexFormat {
    be<u32> base_vertex;           // 0x00
    be<u32> stream_count;          // 0x04 10
    VertexStream streams[10];      // 0x08 position, normal, colour 0-2, texcoord 0-2, (8 unused), bone indices
    be<u32> flags;                 // 0xa8 bit 0: a stream past the normal is set
    be<u32> buffer_count;          // 0xac
    bep<VertexBuffer> buffers[16]; // 0xb0
    IndexBuffer indices;           // 0xf0
    be<u32> vertex_count;          // 0xf8
};
static_assert(sizeof(VertexFormat) == 0xfc);

// stream 'index' reads 'type' at 'attr_offset' in vertices of 'stride' bytes from vb (null: none)
void vertex_format_set_stream(VertexFormat* f, u32 index, u32 attr_offset, u32 stride, u16 type,
                              VertexBuffer* vb);   // 0x216afc
void vertex_format_construct(VertexFormat* f, VertexAttributes* attrs, ps3std::vector<be<u32>>* indices);   // 0x21a67c

// ---- bounding boxes
struct Bounds {
    be<f32> min[3];   // 0x00
    be<f32> max[3];   // 0x0c
};
static_assert(sizeof(Bounds) == 0x18);
const Bounds* bounds_empty();      // 0x2d2ce4 (min +FLT_MAX, max -FLT_MAX)
const Bounds* bounds_infinite();   // 0x2d2cf0
void bounds_add(Bounds* b, const Bounds* other);   // 0x2d3780

// ---- meshes
// one draw range (0x40)
struct MeshStream {
    Bounds bounds;                  // 0x00
    be<s16> material;               // 0x18 index into the mesh's materials, -1: none
    u8 _1a[2];
    be<u32> primitive;              // 0x1c index into g_primitive_gcm
    be<u32> first_vertex;           // 0x20
    be<u32> vertex_count;           // 0x24
    be<u32> first_index;            // 0x28
    be<u32> index_count;            // 0x2c
    ps3std::vector<be<u32>> bones;  // 0x30

    MeshStream() = default;
    MeshStream(const MeshStream& o);   // the member-wise copy (the bone list deep-copied)
    ~MeshStream();
    MeshStream& operator=(const MeshStream&) = delete;
};
static_assert(sizeof(MeshStream) == 0x40);

void mesh_stream_construct(MeshStream* s, const Bounds* bounds, s16 material, u32 primitive, u32 first_vertex,
                           u32 vertex_count, u32 first_index, u32 index_count,
                           const ps3std::vector<be<u32>>* bones);   // 0x219c14

struct Mesh;
struct MeshVt {
    void (*dtor)(Mesh* self);      // 0x00
    void (*destroy)(Mesh* self);   // 0x04
};
struct Mesh {
    bep<const MeshVt> vt;                               // 0x00 0x4d81b8
    bep<VertexFormat> format;                           // 0x04
    ps3std::vector<SharedPtr<void>> materials;          // 0x08
    ps3std::vector<MeshStream> streams;                 // 0x18
    Bounds bounds;                                      // 0x28 every stream's bounds together
    u8 _40, _41[3];                                     // 0x40
};
static_assert(sizeof(Mesh) == 0x44);

void mesh_construct(Mesh* m, VertexAttributes* attrs, ps3std::vector<be<u32>>* indices,
                    const ps3std::vector<MeshStream>* streams, const ps3std::vector<SharedPtr<void>>* materials,
                    u8 unused, u8 flag);   // 0x217b1c

extern const assets::AssetHandleVt g_handle_mesh_vt;   // 0x4d7db0

// ---- render nodes (the scene objects the draw lists point at)
struct RenderNode;
struct RenderNodeVt {
    void (*dtor)(RenderNode* self);                               // 0x00
    void (*destroy)(RenderNode* self);                            // 0x04
    void (*draw)(RenderNode* self, const u8* vertex_map);         // 0x08 the shader's attribute map (+8)
    be<f32>* (*transform)(RenderNode* self);                      // 0x0c
    void (*set_transform)(RenderNode* self, const be<f32>* m);    // 0x10 3x4
    void (*slot_14)(RenderNode* self);                            // 0x14
};
extern const RenderNodeVt g_node_base_vt;                          // 0x4d82c0
struct RenderNode {
    bep<const RenderNodeVt> vt;   // 0x00
    be<u32> kind;                 // 0x04 2
    bep<RenderNode> next;         // 0x08 the next stream node of a mesh node
    bep<void> material;           // 0x0c the shader that draws it (null: the caller's)
    be<u32> _10;                  // 0x10
};

// a stream node (0x28)
struct MeshNode;
struct StreamNode : RenderNode {
    // (_10 holds the mesh node)
    bep<const MeshStream> stream;   // 0x14
    be<u32> _18, _1c;               // 0x18
    be<s32> _20, _24;               // 0x20 -1
};
static_assert(sizeof(StreamNode) == 0x28);

// a mesh node (0xec)
struct MeshNode : RenderNode {
    be<s32> _14;                    // 0x14 -1
    be<f32> transform[12];          // 0x18 3x4, identity at first
    bep<GcmHeapBlock> skin;         // 0x48 skinning data (null: none)
    be<f32> matrix[16];             // 0x4c identity
    be<u32> _8c[18];                // 0x8c
    be<f32> _d4;                    // 0xd4 1
    be<u32> _d8;                    // 0xd8
    bep<Mesh> mesh;                 // 0xdc
    assets::AssetHandle handle;     // 0xe0 the mesh's asset
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(MeshNode, transform, 0x18);
GOWC_OFFSET(MeshNode, skin, 0x48);
GOWC_OFFSET(MeshNode, mesh, 0xdc);
GOWC_OFFSET(StreamNode, stream, 0x14);
#pragma clang diagnostic pop
static_assert(sizeof(MeshNode) == 0xec);

// a handle {u16 count, u16 slot}; the draw context's slot holds the block of nodes
struct NodeBlock {
    u8* next;          // the next node's bytes
    be<u32>* table;    // the next pointer slot
    u32 slots_left;
    u32 bytes_left;
};
u32 handles_alloc(DrawContext* c, u32 count, u32 bytes, NodeBlock* block);   // 0x1fce18
void handles_free(DrawContext* c, u32 handle);   // 0x1fcce4 the block back onto the free list
u32 mesh_node_create(DrawContext* c, assets::AssetHandle* handle, Mesh* mesh);   // 0x3b0d28
u32 gs_packet_handle_create();   // 0x21fba4 a 0x130-byte GS/VU packet node under one handle
void gs_packet_node_construct(void* node);   // 0x2015a4 / 0x200eec
GcmHeapBlock* gs_packet_scratch(Gfx* g, s32 count, be<u32>* size);   // 0x1f6d34 JUMP-to-self holes, RETURN last

RenderNode* draw_context_node(DrawContext* c, u32 handle);   // 0x1fd27c the inline slot lookup

// the graphics device's draw calls (gfx.h's device)
void gfx_bind_vertex_streams(Gfx* g, const u8* vertex_map, VertexFormat* f, u64 key_a, u64 key_b);   // 0x1f4d70
void gfx_bind_indices(Gfx* g, IndexBuffer* ib);   // 0x1f4b54
void gfx_draw_indexed(Gfx* g, u32 primitive, u32 first_vertex, u32 vertex_count, u32 first_index,
                      u32 index_count);   // 0x1f5b84

}  // namespace gowc::render
