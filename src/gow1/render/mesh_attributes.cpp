// SuperMedo God of War Collection PC - decompiled GOW1: reading a mesh file's vertex attributes (see mesh.h).
#include <cstring>

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"
#include "gow1/render/mesh.h"
#include "gow1/render/model_file.h"
#include "sdk/libc.h"

namespace gowc::render {

namespace {

struct Float2 { be<f32> v[2]; };
struct Float3 { be<f32> v[3]; };
struct Float4 { be<f32> v[4]; };

// ~vector<T>() of a vector of plain values
template <class T>
void release(ps3std::vector<T>* v) {
    if (v->first) mem::free_checked(v->first.get());
    v->construct();
}

// a count, then that many elements
// @gow1 003fd720 @gow2 003de808 (vector<Float3>)  @gow1 003fe648 @gow2 003df730 (vector<Float2>)
template <class T, void (*Read)(be<f32>*, core::Reader*)>
void read_elements(ps3std::vector<T>* v, core::Reader* r) {
    v->construct();
    const u32 count = core::read_be<be<u32>>(r);
    v->reserve(count);
    for (s32 i = 0; i < s32(count); ++i) {
        T e;
        Read(e.v, r);
        v->push_back(e);
    }
}

// @gow1 002695c8 @gow2 0018a5e0  the positions with w = 1
void positions_to_float4(const ps3std::vector<Float3>* src, ps3std::vector<Float4>* dst) {
    if (dst->last.get() != dst->first.get()) dst->last = dst->first.get();
    dst->reserve(src->size());
    for (u32 i = 0; src->first && i < src->size(); ++i) {
        const Float3& p = src->first.get()[i];
        Float4 e;
        e.v[0] = f32(p.v[0]);
        e.v[1] = f32(p.v[1]);
        e.v[2] = f32(p.v[2]);
        e.v[3] = 1.0f;
        dst->push_back(e);
    }
}

// @gow1 002699f8 @gow2 0018aa10  packed colours (0xRRGGBBAA) as four floats 0..1
void colours_to_float4(const ps3std::vector<be<u32>>* src, ps3std::vector<Float4>* dst) {
    if (dst->last.get() != dst->first.get()) dst->last = dst->first.get();
    dst->reserve(src->size());
    for (u32 i = 0; src->first && i < src->size(); ++i) {
        const u32 c = src->first.get()[i];
        Float4 e;
        e.v[0] = f32(c >> 24) / 255.0f;
        e.v[1] = f32((c >> 16) & 0xff) / 255.0f;
        e.v[2] = f32((c >> 8) & 0xff) / 255.0f;
        e.v[3] = f32(c & 0xff) / 255.0f;
        dst->push_back(e);
    }
}

// a copy of the elements as attribute 'name' (the list owns it); nothing for an empty vector
// @gow1 003fd5fc @gow2 003de6e4 (Float4)  @gow1 003fd4d8 @gow2 003de5c0 (Float2)
template <class T>
void add_copy(u32 name, u16 type, const ps3std::vector<T>* v, VertexAttributes* l) {
    if (!v->first) return;
    const u32 n = v->size();
    if (n == 0) return;
    const u32 bytes = n * u32(sizeof(T));
    auto* data = static_cast<u8*>(sdk::memalign(0x10, bytes));
    std::memcpy(data, v->first.get(), bytes);
    vertex_attributes_add(l, name, type, 4, data, bytes);
}

// version 6: positions, normals, three colour sets, bone indices, weights and three texture coordinate sets
VertexAttributes* read_arrays(core::Reader* r) {
    ps3std::vector<Float3> positions3;
    read_elements<Float3, core::read_vec3>(&positions3, r);
    ps3std::vector<Float4> positions;
    positions.construct();
    positions_to_float4(&positions3, &positions);
    ps3std::vector<Float3> normals;
    read_elements<Float3, core::read_vec3>(&normals, r);

    ps3std::vector<Float4> colours[3];
    for (ps3std::vector<Float4>& c : colours) {
        c.construct();
        ps3std::vector<be<u32>> packed;
        read_index_list(&packed, r);   // (0x3c7600, the same code)
        colours_to_float4(&packed, &c);
        release(&packed);
    }

    ps3std::vector<be<u32>> bones;
    bones.construct();
    const u32 bone_count = core::read_be<be<u32>>(r);
    bones.reserve(bone_count);
    for (s32 i = 0; i < s32(bone_count); ++i) {
        be<u32> b;
        core::read_u32(&b, r);
        bones.push_back(b);
    }

    // only each weight's first value is kept, as the position's w (not checked against the positions)
    ps3std::vector<Float4> weights;
    weights.construct();
    const u32 weight_count = core::read_be<be<u32>>(r);
    weights.reserve(weight_count);
    for (s32 i = 0; i < s32(weight_count); ++i) {
        Float4 w;
        core::read_vec4(w.v, r);
        weights.push_back(w);
    }
    for (u32 i = 0; weights.first && i < weights.size(); ++i)
        positions.first.get()[i].v[3] = f32(weights.first.get()[i].v[0]);
    release(&weights);

    ps3std::vector<Float2> texcoords[3];
    for (ps3std::vector<Float2>& t : texcoords) read_elements<Float2, core::read_vec2>(&t, r);

    VertexAttributes* l = vertex_attributes_create(9);
    add_copy(fourcc('P', 'O', 'S', '0'), 2, &positions, l);
    add_copy(fourcc('N', 'R', 'M', '0'), 1, &normals, l);
    add_copy(fourcc('C', 'O', 'L', '0'), 2, &colours[0], l);
    add_copy(fourcc('C', 'O', 'L', '1'), 2, &colours[1], l);
    add_copy(fourcc('C', 'O', 'L', '2'), 2, &colours[2], l);
    add_copy(fourcc('T', 'E', 'X', '0'), 0, &texcoords[0], l);
    add_copy(fourcc('T', 'E', 'X', '1'), 0, &texcoords[1], l);
    add_copy(fourcc('T', 'E', 'X', '2'), 0, &texcoords[2], l);
    add_copy(fourcc('B', 'O', 'N', 'I'), 4, &bones, l);

    release(&texcoords[2]);
    release(&texcoords[1]);
    release(&texcoords[0]);
    release(&bones);
    release(&colours[2]);
    release(&colours[1]);
    release(&colours[0]);
    release(&normals);
    release(&positions);
    release(&positions3);
    return l;
}

}  // namespace

// @gow1 0026a050 @gow2 0018b068
// @gow1-inline 003fe4e0 @gow2 003df5c8 (vector<Float4>::reserve)  @gow1-inline 003fe110 @gow2 003df1f8 (vector<Float4>::_Xlen)
// @gow1-inline 003fefa8 @gow2 003e0090 (vector<u32>::_Xlen)
VertexAttributes* vertex_attributes_read(core::Reader* r, u32 kind) {
    if (kind == 1) return read_arrays(r);
    if (kind != 2) return nullptr;
    const u32 size = core::read_be<be<u32>>(r);
    auto* l = reinterpret_cast<VertexAttributes*>(core::reader_take(r, size));
    for (u32 i = 0; i < u32(l->count); ++i) {
        VertexAttribute& a = l->attrs[i];
        a.data = ptr<u8>(addr_of(a.data.get()) + addr_of(l));
        a.flags = u16(u16(a.flags) & ~2u);
    }
    return l;
}

}  // namespace gowc::render
