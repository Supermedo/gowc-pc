// SuperMedo God of War Collection PC - decompiled GOW1: model files (see model_file.h).
#include "gow1/render/model_file.h"

#include "gow1/component/type_reader.h"
#include "gow1/core/reader.h"
#include "gow1/game/std_string.h"
#include "gow1/mem/heap.h"
#include "gow1/render/game_model.h"
#include "gow1/render/gfx.h"
#include "gow1/render/model_shader.h"

namespace gowc::render {

namespace {

// shared_ptr<T>(const shared_ptr&): copy and count
void shared_copy(SharedPtr<void>* d, const SharedPtr<void>& s) {
    d->px = s.px.get();
    d->pn = s.pn.get();
    if (SharedCount* pn = s.pn.get()) shared_add_ref(pn);
}
void shared_drop(SharedPtr<void>* p) {
    if (SharedCount* pn = p->pn.get()) shared_release(pn);
}

// vector<shared_ptr>::push_back (the copy counts; moving the old elements to a new buffer counts up and
// down again, so a member-wise move is the same)
// @gow1-inline 003c4ff0 @gow2 003ce660 (vector<shared_ptr>::_Insert_n)
void push_material(ps3std::vector<SharedPtr<void>>* v, const SharedPtr<void>& m) {
    v->push_back(m);
    if (SharedCount* pn = m.pn.get()) shared_add_ref(pn);
}

// @gow1 0022c620 @gow2 0017e8d8  a material for an effect (a null one: the default), handed to the device
void material_make(SharedPtr<void>* out, const SharedPtr<void>* effect) {
    out->pn = nullptr;
    out->px = nullptr;
    auto* m = static_cast<ModelShader*>(mem::alloc(sizeof(ModelShader)));
    construct(m, *reinterpret_cast<const SharedPtr<ShaderEffect>*>(effect));
    shared_reset<void>(*out, m, shared_count_new(m, &g_shared_count_ptr_vt6));
    shader_bake_parameters(static_cast<Shader*>(out->px.get()));
    gfx_add_shader(g_gfx.get(), reinterpret_cast<const SharedPtr<Shader>*>(out));
}

// a version 4 file: a material block whose first effect makes the material (the block goes again)
void read_material_v4(ps3std::vector<SharedPtr<void>>* materials, core::Reader* r) {
    void* block = component::type_node_read(r, ptr<component::TypeSource>(addr_of(gfx_chunk_context(g_gfx.get()))));
    SharedCountPtr* holder = shared_count_new(block, &g_shared_count_ptr_vt5);
    auto* effects = reinterpret_cast<ps3std::vector<SharedPtr<void>>*>(static_cast<u8*>(block) + 0x34);
    if (effects->first && effects->size() != 0) {
        SharedPtr<void> effect;
        shared_copy(&effect, effects->first.get()[0]);
        SharedPtr<void> m;
        material_make(&m, &effect);
        push_material(materials, m);
        shared_drop(&m);
        shared_drop(&effect);
    }
    shared_release(holder);
}

// later versions: the default material
void read_material_default(ps3std::vector<SharedPtr<void>>* materials) {
    SharedPtr<void> none;
    none.px = nullptr;
    none.pn = nullptr;
    SharedPtr<void> m;
    material_make(&m, &none);
    push_material(materials, m);
    shared_drop(&m);
    shared_drop(&none);
}

// ~vector<shared_ptr>()
void materials_destroy(ps3std::vector<SharedPtr<void>>* v) {
    if (SharedPtr<void>* p = v->first.get()) {
        for (; p != v->last.get(); ++p) shared_drop(p);
        mem::free_checked(v->first.get());
    }
    v->construct();
}

// ~vector<MeshStream>()
void streams_destroy(ps3std::vector<MeshStream>* v) {
    if (MeshStream* s = v->first.get()) {
        for (; s != v->last.get(); ++s) s->~MeshStream();
        mem::free_checked(v->first.get());
    }
    v->construct();
}

}  // namespace

// @gow1 002c0d94 @gow2 001e3f6c
void asset_result_init(bep<assets::AssetObject>* r) { *r = nullptr; }
// @gow1 002c0da4 @gow2 001e3f7c
void asset_result_destruct(bep<assets::AssetObject>*) {}

// @gow1 002d2d50 @gow2 001f57f0
void bounds_read(Bounds* b, core::Reader* r) {
    core::read_vec3(b->min, r);
    core::read_vec3(b->max, r);
}

// a count, then that many words
// @gow1 0026790c @gow2 00188924  @gow1-inline 003b12a0 @gow2 003bc450 (vector<u32>::_Xlen)
void read_index_list(ps3std::vector<be<u32>>* v, core::Reader* r) {
    v->construct();
    const u32 n = core::read_be<be<u32>>(r);
    v->reserve(n);
    for (s32 i = 0; i < s32(n); ++i) v->push_back(core::read_be<be<u32>>(r));
}

// @gow1 0021a1ac @gow2 0016beac
void mesh_stream_read(MeshStream* s, core::Reader* r) {
    bounds_read(&s->bounds, r);
    s->material = s16(core::read_be<be<s16>>(r));
    s->primitive = core::read_be<u8>(r);
    s->first_vertex = core::read_be<be<u32>>(r);
    s->vertex_count = core::read_be<be<u32>>(r);
    s->first_index = core::read_be<be<u32>>(r);
    s->index_count = core::read_be<be<u32>>(r);
    read_index_list(&s->bones, r);
}

// @gow1 00218544 @gow2 0016a244  'cmdl'
// @gow1-inline 003b1390 (vector<MeshStream>::_Insert_n)
void mesh_factory(const assets::AssetFactoryParams* p, bep<assets::AssetObject>* result) {
    core::Reader r;
    core::mem_reader_construct(&r, p->data.get(), p->size, 0);
    core::read_be<be<u32>>(&r);   // the header (not checked)
    const s32 version = s32(core::read_be<be<u32>>(&r));

    // versions 7 and up keep their attribute list (the mesh's vertex format points into it)
    bool keep_attrs = false;
    u32 attr_kind = 1;
    if (version != 6) {
        keep_attrs = version > 6;
        attr_kind = version > 6 ? 2 : 0;
    }
    VertexAttributes* attrs = vertex_attributes_read(&r, attr_kind);

    ps3std::vector<be<u32>> indices;
    read_index_list(&indices, &r);

    ps3std::vector<SharedPtr<void>> materials;
    materials.construct();
    const u32 material_count = core::read_be<be<u32>>(&r);
    materials.reserve(material_count);
    for (s32 i = 0; i < s32(material_count); ++i) {
        if (version == 4) read_material_v4(&materials, &r);
        else if (version > 4) read_material_default(&materials);
        // (older versions have no materials)
    }

    ps3std::vector<MeshStream> streams;
    streams.construct();
    const u32 stream_count = core::read_be<be<u32>>(&r);
    streams.reserve(stream_count);
    for (s32 i = 0; i < s32(stream_count); ++i) {
        MeshStream s;
        mesh_stream_read(&s, &r);
        streams.push_back(s);
    }

    if (indices.first && indices.size() != 0) {
        auto* m = static_cast<Mesh*>(mem::alloc(sizeof(Mesh)));
        mesh_construct(m, attrs, &indices, &streams, &materials, 0, version > 7);
        *result = reinterpret_cast<assets::AssetObject*>(m);
    }
    if (!keep_attrs && attrs) {
        vertex_attributes_free_data(attrs);
        vertex_attributes_destroy(attrs);
    }
    streams_destroy(&streams);
    materials_destroy(&materials);
    if (indices.first) mem::free_checked(indices.first.get());
    indices.construct();
    core::mem_reader_destruct(&r);
}

// @gow1 00215ee8 @gow2 00184600  'cgmd'
// @gow1-inline 003c43a0 @gow2 003db528 (vector<Mesh*>::resize(n, v): ps3std::vector::resize)
void game_model_factory(const assets::AssetFactoryParams* p, bep<assets::AssetObject>* result) {
    core::Reader r;
    core::mem_reader_construct(&r, p->data.get(), p->size, 0);
    core::read_be<be<u32>>(&r);   // the header
    core::read_be<be<u32>>(&r);   // the version (not checked)

    auto* gm = static_cast<GameModel*>(mem::alloc(sizeof(GameModel)));
    gm->vt = &g_game_model_vt;
    gm->per_cell = 0;
    gm->meshes.construct();
    for (be<u32>& d : gm->dims) d = 0;
    for (be<u32>& d : gm->dims) d = core::read_be<be<u32>>(&r);
    gm->per_cell = core::read_be<be<u32>>(&r);
    const u32 cells = u32(gm->dims[0]) * u32(gm->dims[1]) * u32(gm->dims[2]);
    gm->meshes.resize(u32(gm->per_cell) * cells, nullptr);

    // each cell: an offset (from the file's start) to a 'cmdl', 0 for none
    for (u32 i = 0; gm->meshes.first && i < gm->meshes.size(); ++i) {
        const u32 offset = core::read_be<be<u32>>(&r);
        if (offset == 0) continue;
        assets::AssetFactoryParams sub = *p;
        sub.data = p->data.get() + offset;
        bep<assets::AssetObject> mesh;
        asset_result_init(&mesh);
        mesh_factory(&sub, &mesh);
        gm->meshes.first.get()[i] = reinterpret_cast<Mesh*>(mesh.get());
        asset_result_destruct(&mesh);
    }
    *result = reinterpret_cast<assets::AssetObject*>(gm);
    core::mem_reader_destruct(&r);
}

// @gow1 0021f96c @gow2 00181364
GameModelInstance* game_model_instance_new(GameModel* m) {
    auto* g = static_cast<GameModelInstance*>(mem::alloc(sizeof(GameModelInstance)));
    for (be<u32>& d : g->dims) d = 0;
    g->per_cell = 0;
    g->_14 = 0;
    g->model = m;
    for (u32 i = 0; i < 3; ++i) g->dims[i] = u32(m->dims[i]);
    g->per_cell = u32(m->per_cell);
    return g;
}

// @gow1 0021fab4 @gow2 001814ac
u32 game_model_load(u8* data, s32 size) {
    // the name is an empty string, destroyed before the factory runs (the factory never reads it)
    game::StdString name;
    game::construct(&name, "");
    assets::AssetFactoryParams params;
    params.name = &name;
    params.data = data;
    params.size = u32(size);
    params._0c = 0;
    params.loader = assets::g_package_loader.get();
    game::destruct(&name);

    bep<assets::AssetObject> model;
    asset_result_init(&model);
    game_model_factory(&params, &model);
    const u32 result = addr_of(model.get());
    asset_result_destruct(&model);
    return result;
}

}  // namespace gowc::render
