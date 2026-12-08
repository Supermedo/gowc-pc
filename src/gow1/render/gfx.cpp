// SuperMedo God of War Collection PC - decompiled GOW1: the graphics device constructor (see gfx.h).
#include "gowc/game.h"
#include "gow1/render/gfx.h"

#include <cmath>
#include <cstring>

#include "gow1/assets/embedded_asset.h"
#include "gow1/core/log.h"
#include "gow1/core/reader.h"
#include "gow1/engine/lazy_registry.h"
#include "gow1/engine/stopwatch.h"
#include "gow1/mem/heap.h"
#include "gow1/render/effect_file.h"
#include "gow1/render/font.h"
#include "gow1/render/mesh.h"
#include "gow1/render/model_shader.h"
#include "gow1/render/shader_maps.h"
#include "gow1/render/view.h"
#include "sdk/gcm_inline.h"
#include "sdk/libc.h"
#include "sdk/ps3_api.h"
#include "sdk/cxxrt.h"
#include "sdk/spurs.h"

// not decompiled yet
extern "C" {
extern gowc::u8 g_00562688[];             // the 3x4 identity
extern gowc::bep<void> g_00810340;        // the SPURS manager (+8 BP_RenFrag, +0xc the particle instance)
// gzip files built into the executable, and their sizes
extern gowc::u8 g_0050f988[0xef0], g_0050f980[4];      // console.ctxr
extern gowc::u8 g_0050e920[0x5ef], g_0050e918[4];      // console.cfon
extern gowc::u8 g_00524298[0x4ca2], g_00524290[4];     // legalscreen720.ctxr
extern gowc::u8 g_0050ef18[0x2f6], g_0050ef10[4];
extern gowc::u8 g_0050f218[0x1d7], g_0050f210[4];
extern gowc::u8 g_0050f3f8[0x40a], g_0050f3f0[4];
extern gowc::u8 g_0050f810[0x169], g_0050f808[4];
extern gowc::u8 g_00510880[0x456], g_00510878[4];
extern gowc::u8 g_005291d0[0x87b], g_005291c8[4];
extern gowc::u8 g_00510ce0[0x26c], g_00510cd8[4];
extern gowc::u8 g_00510f58[0x2f7], g_00510f50[4];
extern gowc::u8 g_00511258[0x340], g_00511250[4];
extern gowc::u8 g_005115a0[0x245], g_00511598[4];
extern gowc::u8 g_005117f0[0x1df], g_005117e8[4];
extern gowc::u8 g_005119d8[0x128b5], g_005119d0[4];
extern gowc::u8 g_00528f48[0x27c], g_00528f40[4];
extern gowc::u8 g_00529a58[0x458], g_00529a50[4];
extern gowc::u8 g_00529eb8[0x977], g_00529eb0[4];
extern gowc::u8 g_0052a9f0[0x164], g_0052a9e8[4];
extern gowc::u8 g_0052ab60[0x2a4], g_0052ab58[4];
extern gowc::u8 g_0052a838[0x1ad], g_0052a830[4];
extern gowc::u8 g_005626fc[];             // the null asset entry (0x30 bytes) that empty handles point at

// the effect-evaluator registry (fx/), what the chunk reader hands its handlers
extern gowc::u8 g_00810380[];
extern gowc::engine::LazyRegistry g_007fd4d0;   // the render chunk-handler registry (render_registry.cpp)
}

namespace gowc::render {

using core::game_log;
using core::log_printf;

bep<Gfx> g_gfx;   // @gow1 006d3150 @gow2 0058e378

namespace {

// the Gfx's chunk reader at +0xcc (4 bytes, vtable 0x4d8218; base vtable 0x4d7d28 is all pure)
struct ChunkReader;
struct ChunkReaderVt {
    void (*dtor)(ChunkReader* self);                       // 0x00
    void (*destroy)(ChunkReader* self);                    // 0x04
    u32 (*read)(ChunkReader* self, core::Reader* r);       // 0x08 one chunk: u32 id, u16 size, body
    void* (*slot_0c)();                                    // 0x0c
    void* (*slot_10)();                                    // 0x10
    void* (*slot_14)();                                    // 0x14
    void* (*context)(ChunkReader* self);                   // 0x18 what the handlers get
};
struct ChunkReader {
    bep<const ChunkReaderVt> vt;
};

// what a chunk handler is called with
struct ChunkArgs {
    bep<core::Reader> reader;   // 0x00
    bep<void> context;          // 0x04
    be<u32> _08;                // 0x08 0
};

void chunk_reader_base_dtor(ChunkReader* self);
void chunk_reader_base_destroy(ChunkReader* self);
[[noreturn]] void chunk_reader_pure(ChunkReader*) { sdk::pure_virtual_called(); }
[[noreturn]] u32 chunk_reader_pure_read(ChunkReader*, core::Reader*) { sdk::pure_virtual_called(); }
[[noreturn]] void* chunk_reader_pure_slot() { sdk::pure_virtual_called(); }
[[noreturn]] void* chunk_reader_pure_context(ChunkReader*) { sdk::pure_virtual_called(); }
const ChunkReaderVt g_chunk_reader_base_vt = {chunk_reader_base_dtor, chunk_reader_base_destroy, chunk_reader_pure_read,
                                              chunk_reader_pure_slot, chunk_reader_pure_slot, chunk_reader_pure_slot,
                                              chunk_reader_pure_context};   // @gow1 004d7d28 @gow2 00512d90

// @gow1 003ac5bc @gow2 003b701c
void chunk_reader_base_dtor(ChunkReader* self) { self->vt = &g_chunk_reader_base_vt; }
// @gow1 003ac58c @gow2 003b6fec
void chunk_reader_base_destroy(ChunkReader* self) {
    self->vt = &g_chunk_reader_base_vt;
    mem::free_checked(self);
}

// @gow1 0021f078 @gow2 00170d78  @gow1 0021f080 @gow2 00170d80  @gow1 0021f088 @gow2 00170d88
void* gfx_vt_null() { return nullptr; }

// @gow1 003c81d0 @gow2 003d1840
void gfx_chunk_reader_dtor(ChunkReader* self) { self->vt = &g_chunk_reader_base_vt; }
// @gow1 003c81dc @gow2 003d184c
void gfx_chunk_reader_destroy(ChunkReader* self) {
    self->vt = &g_chunk_reader_base_vt;
    mem::free_checked(self);
}

// @gow1 0021f12c @gow2 00170e2c  the effect-evaluator registry
void* gfx_chunk_reader_context(ChunkReader*) { return g_00810380; }

// @gow1 0021f154 @gow2 00170e54  the handler registered for the chunk's id reads it; an id nobody registered is skipped
u32 gfx_chunk_reader_read(ChunkReader* self, core::Reader* r) {
    be<u32> id;
    be<u16> size;
    core::reader_read(r, &id, 4);
    core::reader_read(r, &size, 2);
    ChunkArgs args;
    args.context = self->vt->context(self);
    args._08 = 0;
    args.reader = r;
    const u32 result = engine::registry_call(&g_007fd4d0, u32(id), &args);
    if (result == 0 && !engine::registry_contains(&g_007fd4d0, u32(id))) core::reader_read(r, nullptr, u16(size));
    return result;
}

const ChunkReaderVt g_vt_004d8218 = {gfx_chunk_reader_dtor, gfx_chunk_reader_destroy, gfx_chunk_reader_read,
                                     gfx_vt_null, gfx_vt_null, gfx_vt_null,
                                     gfx_chunk_reader_context};   // @gow1 004d8218 @gow2 005130c0

// the transform's vtables: base 0x4d7f00, mid 0x4d7e28 (slots 2..4 pure), the Gfx's 0x4d7d50
struct TransformBaseVt {
    void (*dtor)(GfxTransform* self);       // 0x00
    void (*destroy)(GfxTransform* self);    // 0x04
};
struct TransformMidVt : TransformBaseVt {
    void (*slot_08)(GfxTransform* self);          // 0x08
    be<f32>* (*matrix)(GfxTransform* self);       // 0x0c
    void (*slot_10)(GfxTransform* self);          // 0x10
};
struct TransformVt : TransformMidVt {
    u32 (*slot_14)(GfxTransform* self);           // 0x14
};

void transform_base_destroy(GfxTransform* t);
void transform_mid_destroy(GfxTransform* t);
void transform_destruct(GfxTransform* t);
void transform_destroy(GfxTransform* t);
[[noreturn]] void transform_pure(GfxTransform*) { sdk::pure_virtual_called(); }
[[noreturn]] be<f32>* transform_pure_matrix(GfxTransform*) { sdk::pure_virtual_called(); }
// @gow1 003ac570 @gow2 003b6fb0 @gow2 003b6fc8  @gow1 003ac588
void transform_nop(GfxTransform*) {}
// @gow1 003ac57c @gow2 003b6fbc
be<f32>* transform_matrix(GfxTransform* t) { return t->matrix; }
// @gow1 003ac574 @gow2 003b6fb4
u32 transform_zero(GfxTransform*) { return 0; }

const TransformBaseVt g_transform_base_vt = {transform_base_destruct, transform_base_destroy};   // @gow1 004d7f00 @gow2 00512f10
const TransformMidVt g_transform_mid_vt = {{transform_mid_destruct, transform_mid_destroy}, transform_pure,
                                           transform_pure_matrix, transform_pure};   // @gow1 004d7e28
const TransformVt g_transform_vt = {{{transform_destruct, transform_destroy}, transform_nop, transform_matrix,
                                     transform_nop},
                                    transform_zero};   // @gow1 004d7d50 @gow2 00512db8

const u8 kRendererPriorityFrag[8] = {0x0f, 0x0e, 0x0e, 0x0e, 0x0e, 0x0e, 0x0e, 0x0e};       // @gow1 00478fb0
const u8 kRendererPriorityParticle[8] = {0x0e, 0x0f, 0x0e, 0x0e, 0x0e, 0x0e, 0x0e, 0x0e};   // @gow1 00478fc8
const ps3::CellSpursTaskLsPattern kRendererLsPattern = {{0x03ffffff, 0xffffffff, 0xffffffff, 0xffffffff}};   // @gow1 00478fb8

void set_identity(be<f32>* m) {
    for (u32 i = 0; i < 16; ++i) m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}

}  // namespace

// @gow1 002024a8 @gow2 0015a4b8  @gow1 002024c0 @gow2 0015a4d0
void transform_base_construct(GfxTransform* t, u32 kind) {
    t->kind = kind;
    t->_08 = 0;
    t->vt = &g_transform_base_vt;
}

// @gow1 00200148 @gow2 001597fc @gow2 00159840  @gow1 00200104
void transform_mid_construct(GfxTransform* t, u32 kind) {
    transform_base_construct(t, kind);
    t->vt = &g_transform_mid_vt;
    t->_10 = 0;
    t->_0c = 0;
}

// @gow1 00202514 @gow2 0015a524  @gow1 00202508 @gow2 0015a518
void transform_base_destruct(GfxTransform* t) {
    t->vt = &g_transform_base_vt;
}

// @gow1 002000d4  @gow1 002000a4
void transform_mid_destruct(GfxTransform* t) {
    t->vt = &g_transform_mid_vt;
    transform_base_destruct(t);
}

namespace {

// @gow1 002024d8 @gow2 0015a4e8
void transform_base_destroy(GfxTransform* t) {
    t->vt = &g_transform_base_vt;
    mem::free_checked(t);
}

// @gow1 00200060
void transform_mid_destroy(GfxTransform* t) {
    t->vt = &g_transform_mid_vt;
    transform_base_destruct(t);
    mem::free_checked(t);
}

// @gow1 003ac6a4 @gow2 003b714c
void transform_destruct(GfxTransform* t) {
    t->vt = &g_transform_vt;
    transform_mid_destruct(t);
}

// @gow1 003ac660 @gow2 003b7108
void transform_destroy(GfxTransform* t) {
    t->vt = &g_transform_vt;
    transform_mid_destruct(t);
    mem::free_checked(t);
}

}  // namespace

namespace {

void gfx_rebake_shaders(Gfx* g);

// the base class constructor
// @gow1 001f0d00 @gow2 0014a340
// @gow1 001f08a4 @gow2 00149ee4  unused clone
void gfx_base_construct(Gfx* g, assets::PackageLoader* loader, const ScreenLayouts* layouts) {
    g->layouts = layouts->modes.get();
    g->layout_count = u32(layouts->count);
    g->layout_flags = u32(layouts->capacity);
    g->_010 = u32(layouts->_0c);
    g->layout = {1, 16.0f / 9.0f, 0x500, 0x500, 0x500, 0x2d0, 0x2d0, 0x2d0};
    g->_048 = 0;
    g->loader = loader;
    g->_034 = 1;
    g->refresh_rate = 60.0f;
    g->surface_height = -1;
    g->surface_width = -1;
    set_identity(g->matrix_050);
    g->_090 = 0.0f;
    g->_094 = 0.0f;
    g->_0a8 = 2;
    g->_0b4.pn = nullptr;   // a shared_ptr reset of the fresh (null) one
    g->_0b4.px = nullptr;
    g->_0ac = 0;
    g->_0b0 = 0;
    for (auto& c : g->color_098) c = 1.0f;
    g->_0bc = nullptr;

    // the map at +0xc0 (0x30-byte nodes; color and isnil at 0x28)
    u8* head = static_cast<u8*>(mem::alloc_aligned(0x30, 8));
    auto* links = reinterpret_cast<bep<u8>*>(head);
    links[0] = nullptr;
    links[1] = nullptr;
    links[2] = nullptr;
    head[0x28] = 1;   // black
    g->_0c0.head = head;
    head[0x29] = 1;   // isnil
    g->_0c0.size = 0;
    links[1] = head;
    links[0] = head;
    links[2] = head;

    auto* obj = static_cast<bep<const void>*>(mem::alloc(4));
    *obj = &g_vt_004d8218;
    g->_0cc = obj;
    for (auto& t : g->default_textures) t = nullptr;

    assets::handle_init(&g->default_texture, &assets::g_handle_ctxr_vt,
                        reinterpret_cast<assets::AssetEntry*>(g_005626fc));
    g->font_count = 0;
    auto* words = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(g) + 0xf8);
    for (u32 i = 0; i < 8; ++i) words[i] = 0;

    auto* t = static_cast<GfxTransform*>(mem::alloc(0x44));
    transform_mid_construct(t, 2);
    t->vt = &g_transform_vt;
    std::memcpy(t->matrix, g_00562688, 0x30);
    g->_120 = 0.0;
    g->transform = t;
    g->frame = 0;
    g->layout_count = 0;
    g->layouts = nullptr;
    g_gfx = g;

    assets::AssetDirectory* dir = loader->vt->directory(loader);
    if (dir && dir->vt->type(dir) == assets::kDirectorySimple) {
        assets::DirectoryListener l;
        l.object = g;
        l.fn = reinterpret_cast<void (*)()>(gfx_rebake_shaders);
        l.extra = 0;
        assets::asset_directory_add_listener(dir, l);
    }
}

// @gow1 003ac6d8 @gow2 003b7180  map<ShaderKey, weak_ptr<Shader>>::_Erase(subtree)
void shader_cache_erase(ShaderCache::Node* n) {
    while (!n->isnil) {
        shader_cache_erase(n->right.get());
        ShaderCache::Node* left = n->left.get();
        if (SharedCount* pn = n->value.second.pn.get()) weak_release(pn);
        mem::free_checked(n);
        n = left;
    }
}

// @gow1 001f115c @gow2 0014a79c  the asset-directory listener: every cached shader still alive rebakes its parameters.
// weak_ptr::lock inlined: an expired entry is skipped; one that expires between the check and the lock
// bakes a null shader; a failed add_ref_lock "throws" bad_weak_ptr through the game's no-op
// boost::throw_exception (0x10aa8c, then the exception's destructor 0x333e7c), bakes anyway and releases
// the reference it did not take.
void gfx_rebake_shaders(Gfx* g) {
    ShaderCache* cache = gfx_shader_cache(g);
    ShaderCache::Node* n = cache->head->left.get();
    while (n != cache->head.get()) {
        SharedCount* pn = n->value.second.pn.get();
        if (pn && s32(pn->use_count) > 0) {
            if (s32(pn->use_count) == 0) {
                shader_bake_parameters(nullptr);
            } else {
                if (!shared_add_ref_lock(pn)) boost_throw_exception(nullptr);
                shader_bake_parameters(n->value.second.px.get());
                shared_release(pn);
            }
        }
        n = ShaderCache::next(n);
    }
}

// @gow1 001f1524 @gow2 0014ab64  every cached shader of the effect 'key' reloads its effect from data (a memory reader
// in an archive {reader, version, loading 1}: the effect's slot 2 loads into effect + 0x38, slot 3 finishes)
// and rebakes its parameters; weak_ptr::lock as in gfx_rebake_shaders, minus the use-count pre-check. No
// callers; returns 1
u32 gfx_reload_shaders(Gfx* g, const ShaderKey* key, u8* data, u32 size, u32 version) {
    struct LoadArchive {
        bep<core::Reader> reader;
        be<u32> version;
        be<u32> loading;
    };
    struct LoadableVt {
        void (*dtor)(void* self);
        void (*destroy)(void* self);
        void (*load)(void* self, LoadArchive* ar, void* dst);   // 0x08
        void (*loaded)(void* self);                              // 0x0c
    };
    ShaderCache* cache = gfx_shader_cache(g);
    ShaderCache::Node* end = cache->upper_bound(*key);
    for (ShaderCache::Node* n = cache->lower_bound(*key); n != end; n = ShaderCache::next(n)) {
        core::Reader reader;
        core::mem_reader_construct(&reader, data, size, 0);
        SharedCount* pn = n->value.second.pn.get();
        if (!pn || !shared_add_ref_lock(pn)) boost_throw_exception(nullptr);
        Shader* shader = n->value.second.px.get();
        LoadArchive ar;
        ar.reader = &reader;
        ar.loading = 1u;
        ar.version = version;
        auto* effect = reinterpret_cast<u8*>(shader->effect.px.get());
        const LoadableVt* vt = *reinterpret_cast<bep<const LoadableVt>*>(effect);
        vt->load(effect, &ar, effect + 0x38);
        (*reinterpret_cast<bep<const LoadableVt>*>(effect))->loaded(effect);
        shader_bake_parameters(shader);
        if (pn) shared_release(pn);
        core::mem_reader_destruct(&reader);
    }
    return 1;
}

// the base class destructor (the shader-cache walk is Tree::_Erase with weak_ptr::~weak_ptr).
// 0x1f28d0 inlines the right-subtree erase; 0x1f3324 calls 0x3ac6d8 for it - same function.
// @gow1 001f28d0 @gow2 0014bf10  @gow1 001f3324 @gow2 0014c958
void gfx_base_destruct(Gfx* g) {
    assets::PackageLoader* loader = assets::g_package_loader.get();
    if (loader) {
        assets::AssetDirectory* dir = loader->vt->directory(loader);
        if (dir && dir->vt->type(dir) == assets::kDirectorySimple) {
            assets::DirectoryListener l;
            l.object = g;
            l.fn = reinterpret_cast<void (*)()>(gfx_rebake_shaders);
            l.extra = 0;
            assets::asset_directory_remove_listener(dir, &l);
        }
    }
    if (GfxTransform* t = g->transform.get()) {
        reinterpret_cast<const DeletableVt*>(t->vt.get())->destroy(reinterpret_cast<Deletable*>(t));
    }
    for (u32 i = 0; i < u32(g->font_count); ++i) assets::handle_destruct(&g->fonts[i]);
    assets::handle_destruct(&g->default_texture);
    for (u32 i = 3; i-- > 0;) {
        if (Texture* t = g->default_textures[i].get()) t->vt->destroy(t);
    }
    if (auto* o = static_cast<Deletable*>(g->_0cc.get())) o->vt->destroy(o);

    ShaderCache* cache = gfx_shader_cache(g);
    ShaderCache::Node* head = cache->head.get();
    shader_cache_erase(head->parent.get());
    head->parent = head;
    head->left = head;
    head->right = head;
    mem::free_checked(head);
    cache->head = nullptr;
    cache->size = 0;

    if (Deletable* c = g->_0bc.get()) c->vt->destroy(c);
    if (SharedCount* pn = g->_0b4.pn.get()) shared_release(pn);
}

// one "Renderer" taskset with its job queue and a Renderer_SPU task reading it
void create_renderer_task(ps3::CellSpurs* spurs, const u8* priority, bep<u8>& taskset, bep<u8>& context,
                          bep<u8>& queue, bep<u8>& buffer) {
    alignas(8) ps3::CellSpursTasksetAttribute attr;
    _cellSpursTasksetAttributeInitialize(&attr, 1, 0x280001, 0, priority, 1);
    cellSpursTasksetAttributeSetName(&attr, "Renderer");
    cellSpursTasksetAttributeSetTasksetSize(&attr, 0x2900);
    u8* old = taskset.get();
    taskset = static_cast<u8*>(sdk::memalign(0x80, 0x2900));
    mem::free_checked(old);
    auto* ts = reinterpret_cast<ps3::CellSpursTaskset*>(taskset.get());
    s32 r = cellSpursCreateTasksetWithAttribute(spurs, ts, &attr);
    if (r != 0) {
        log_printf("cellSpursCreateTasksetWithAttribute error: %d\n", r);
        return;
    }
    old = buffer.get();
    buffer = static_cast<u8*>(sdk::memalign(0x10, 0x70000));
    mem::free_checked(old);
    old = queue.get();
    queue = static_cast<u8*>(sdk::memalign(0x80, 0x80));
    mem::free_checked(old);
    std::memset(queue.get(), 0, 0x80);
    auto* q = reinterpret_cast<ps3::CellSpursLFQueue*>(queue.get());
    if (ts && (reinterpret_cast<uintptr_t>(ts) & 0x7f) == 0)
        _cellSpursLFQueueInitialize(ts, q, buffer.get(), 0xe0, 0x800, 2);
    cellSpursLFQueueAttachLv2EventQueue(q);
    old = context.get();
    context = static_cast<u8*>(sdk::memalign(0x80, 0x3d400));
    mem::free_checked(old);
    be<u32> id;
    ps3::CellSpursTaskArgument arg = {};
    arg.u32v[1] = addr_of(queue.get());
    // the binary passes the taskset as the context save area
    r = cellSpursCreateTask(ts, &id, &ps3::spu_renderer, ts, 0x3d400, &kRendererLsPattern, &arg);
    if (r != 0) log_printf("cellSpursCreateTask error: %d\n", r);
}

// the SPU side of the renderer: tasksets on the "BP_RenFrag" and particle SPURS instances
// @gow1 001f62a4 @gow2 0014f8dc
void gfx_create_spu_tasks(Gfx* g) {
    auto* manager = reinterpret_cast<bep<ps3::CellSpurs>*>(g_00810340.get());
    create_renderer_task(manager[2].get(), kRendererPriorityFrag, g->frag_taskset, g->frag_context, g->frag_queue,
                         g->frag_buffer);
    create_renderer_task(manager[3].get(), kRendererPriorityParticle, g->particle_taskset, g->particle_context,
                         g->particle_queue, g->particle_buffer);
}

// @gow1 001f6750 @gow2 0014fd88  a type-2 (quit) job on each Renderer_SPU queue, then the taskset is joined
void gfx_shutdown_spu_tasks(Gfx* g) {
    alignas(16) u8 quit[0xe0]{};
    *reinterpret_cast<be<u32>*>(quit) = 2;
    auto* frag_q = reinterpret_cast<ps3::CellSpursLFQueue*>(g->frag_queue.get());
    _cellSpursLFQueuePushBody(frag_q, quit, 3);
    cellSpursShutdownTaskset(reinterpret_cast<ps3::CellSpursTaskset*>(g->frag_taskset.get()));
    cellSpursJoinTaskset(reinterpret_cast<ps3::CellSpursTaskset*>(g->frag_taskset.get()));
    cellSpursLFQueueDetachLv2EventQueue(frag_q);

    auto* part_q = reinterpret_cast<ps3::CellSpursLFQueue*>(g->particle_queue.get());
    const s32 rc = _cellSpursLFQueuePushBody(part_q, quit, 3);
    if (rc != 0) log_printf("cellSpursLFQueuePush error: %8.8x\n", rc);
    cellSpursShutdownTaskset(reinterpret_cast<ps3::CellSpursTaskset*>(g->particle_taskset.get()));
    cellSpursJoinTaskset(reinterpret_cast<ps3::CellSpursTaskset*>(g->particle_taskset.get()));
    cellSpursLFQueueDetachLv2EventQueue(part_q);
}

void print_heap(const char* fmt, GcmHeap* h) {
    GcmHeapStats s;
    gcm_heap_stats(h, &s);
    const f32 k = 1.0f / (1024.0f * 1024.0f);
    game_log(fmt, f64(f32(s32(s.total)) * k), s32(s.max_blocks), f64(f32(s32(s.allocated)) * k),
             s32(s.blocks_used), f64(f32(s32(s.pending_free)) * k), s32(s.pending_blocks),
             f64(f32(s32(u32(s.total) - u32(s.allocated))) * k), s32(u32(s.max_blocks) - u32(s.blocks_used)));
}

void replace_display(Gfx* g, u32 i) {
    const ScreenLayout& l = g->layout;
    Texture* t = texture_create(s32(l.width), s32(l.height), 1, 0, 1, 0, 0, nullptr);
    Texture* old = g->display[i].get();
    g->display[i] = t;
    if (old) old->vt->destroy(old);
    t = g->display[i].get();
    cellGcmSetDisplayBuffer(u8(i), t->tex.offset, t->tex.pitch, t->tex.width, t->tex.height);
}

}  // namespace

// @gow1 001f7590 @gow2 00150bc8  a back-end label the CPU then waits for (the RSX is idle)
void gfx_wait_idle(Gfx* g) {
    const u8 index = u8(u32(g->_234));
    auto* ctx = gCellGcmCurrentContext.get();
    cellGcmSetWriteBackEndLabel(ctx, index, g->_238);
    cellGcmSetWaitLabel(ctx, index, g->_238);
    g->_238 = u32(g->_238) + 1;
    cellGcmSetWriteBackEndLabel(ctx, index, g->_238);
    cellGcmFlush(ctx);
    be<u32>* label = cellGcmGetLabelAddress(index);
    while (u32(*label) != u32(g->_238)) sys_timer_usleep(0x1e);
    g->_238 = u32(g->_238) + 1;
}

namespace {

// the built-in effects, in the order they are registered
struct BuiltinEffect {
    const u8* size;   // the gzip file's size (a word)
    const u8* data;
    const char* name;
};
const BuiltinEffect kBuiltinEffects[18] = {
    {g_0050ef10, g_0050ef18, "$/enginesupport/shaders/ps3/applyshadow.cfx"},
    {g_0050f210, g_0050f218, "$/enginesupport/shaders/ps3/blur.cfx"},
    {g_0050f3f0, g_0050f3f8, "$/enginesupport/shaders/ps3/blurparticle.cfx"},
    {g_0050f808, g_0050f810, "$/enginesupport/shaders/ps3/camerafilter.cfx"},
    {g_00510878, g_00510880, "$/enginesupport/shaders/ps3/default.cfx"},
    {g_005291c8, g_005291d0, "$/enginesupport/shaders/ps3/movie.cfx"},
    {g_00510cd8, g_00510ce0, "$/enginesupport/shaders/ps3/downsample.cfx"},
    {g_00510f50, g_00510f58, "$/enginesupport/shaders/ps3/fade.cfx"},
    {g_00511250, g_00511258, "$/enginesupport/shaders/ps3/flashui.cfx"},
    {g_00511598, g_005115a0, "$/enginesupport/shaders/ps3/fog.cfx"},
    {g_005117e8, g_005117f0, "$/enginesupport/shaders/ps3/fswarp.cfx"},
    {g_005119d0, g_005119d8, "$/enginesupport/shaders/ps3/gowshader.cfx"},
    {g_00528f40, g_00528f48, "$/enginesupport/shaders/ps3/lensflare.cfx"},
    {g_00529a50, g_00529a58, "$/enginesupport/shaders/ps3/particle.cfx"},
    {g_00529eb0, g_00529eb8, "$/enginesupport/shaders/ps3/resolve.cfx"},
    {g_0052a9e8, g_0052a9f0, "$/enginesupport/shaders/ps3/skyboxbloom.cfx"},
    {g_0052ab58, g_0052ab60, "$/enginesupport/shaders/ps3/upsample.cfx"},
    {g_0052a830, g_0052a838, "$/enginesupport/shaders/ps3/shadowvolume.cfx"},
};

// the object at +0xbc (0x2c bytes): two maps and four flags (what it caches is not decoded yet)
struct GfxStateCache {
    bep<const DeletableVt> vt;   // 0x00
    assets::RawTree a;           // 0x04 (0x34-byte nodes)
    be<u32> _10;
    assets::RawTree b;           // 0x14 (0x20-byte nodes)
    u8 flags[4];                 // 0x20 1, 1, 1, 1
    u8 _24, _25, _26[2];
    be<u32> _28;
};
static_assert(sizeof(GfxStateCache) == 0x2c);

void state_cache_destruct(Deletable* self);
void state_cache_destroy(Deletable* self);
void state_cache_base_dtor(Deletable* self);
void state_cache_base_destroy(Deletable* self);
const DeletableVt g_state_cache_base_vt = {state_cache_base_dtor, state_cache_base_destroy};   // @gow1 004d7f10 @gow2 00512f20
const DeletableVt g_state_cache_vt = {state_cache_destruct, state_cache_destroy};   // @gow1 004d7fc0 @gow2 00512fd0

// @gow1 00202520 @gow2 0015a530  @gow1 002027f8 @gow2 0015a808
void state_cache_base_construct(GfxStateCache* c) {
    c->vt = &g_state_cache_base_vt;
    assets::raw_tree_construct(&c->a, 0x34, 0x30);
}

// @gow1 0020c8a0 @gow2 00162718  @gow1 0020c7d8 @gow2 00162650
void state_cache_construct(GfxStateCache* c) {
    state_cache_base_construct(c);
    c->vt = &g_state_cache_vt;
    c->_10 = 0;
    assets::raw_tree_construct(&c->b, 0x20, 0x1c);
    for (auto& f : c->flags) f = 1;
    c->_28 = 0;
    c->_24 = 0;
    c->_25 = 0;
}

u32 word(const u8* p) { return *reinterpret_cast<const be<u32>*>(p); }
assets::AssetFactoryFn factory(void (*fn)()) { return reinterpret_cast<assets::AssetFactoryFn>(fn); }

template <class T>
void replace_owned(bep<T>& slot, T* obj) {
    T* old = slot.get();
    if (obj != old && old) old->vt->destroy(old);
    slot = obj;
}

assets::AssetEntry* new_entry(assets::AssetObject* obj) {
    auto* e = static_cast<assets::AssetEntry*>(mem::alloc(sizeof(assets::AssetEntry)));
    assets::entry_construct(e, obj);
    return e;
}

// registers a built-in asset with the package loader (and, if `directory`, with its directory)
void register_builtin(assets::AssetHandle* h, const assets::AssetHandleVt* vt, const u8* gz, u32 gz_size,
                      void (*fn)(), assets::PackageLoader* loader, game::StdString* name, bool directory) {
    assets::AssetObject* obj = assets::create_embedded_asset(gz, gz_size, factory(fn), loader, name);
    assets::handle_init(h, vt, new_entry(obj));
    assets::PackageLoader* l = assets::g_package_loader.get();
    l->vt->add_asset(l, name, h);
    if (!directory) return;
    l = assets::g_package_loader.get();
    assets::AssetDirectory* dir = l->vt->directory(l);
    dir->vt->add(dir, h, name);
}

// the device's built-in resources: default textures, the console font, the legal screen and the engine
// effects, all from gzip files in the executable
// @gow1 001f3804 @gow2 0014ce3c
void gfx_init_resources(Gfx* g) {
    auto* cache = static_cast<GfxStateCache*>(mem::alloc(sizeof(GfxStateCache)));
    state_cache_construct(cache);
    replace_owned(g->_0bc, reinterpret_cast<Deletable*>(cache));
    for (u32 i = 0; i < 3; ++i) replace_owned(g->default_textures[i], texture_create_default(i));

    game::StdString font_name, texture_name;
    game::construct(&font_name, "$/enginesupport/fonts/console.cfon");
    game::construct(&texture_name, "$/enginesupport/fonts/****/console.ctxr");
    assets::AssetHandle texture, font, legal;
    register_builtin(&texture, &assets::g_handle_ctxr_vt, g_0050f988, word(g_0050f980), reinterpret_cast<void (*)()>(texture_factory),
                     assets::g_package_loader.get(), &texture_name, false);
    register_builtin(&font, &assets::g_handle_cfon_vt, g_0050e920, word(g_0050e918), reinterpret_cast<void (*)()>(reinterpret_cast<void (*)()>(render::font_factory)),
                     assets::g_package_loader.get(), &font_name, true);
    game::StdString legal_name;
    game::construct(&legal_name, "$/CP2/Legal_Screen/****/legalscreen720.ctxr");
    register_builtin(&legal, &assets::g_handle_ctxr_vt, g_00524298, word(g_00524290), reinterpret_cast<void (*)()>(texture_factory),
                     assets::g_package_loader.get(), &legal_name, true);

    struct Effect {
        const u8* size;
        const u8* data;
        game::StdString name;
    } effects[18];
    for (u32 i = 0; i < 18; ++i) {
        effects[i].size = kBuiltinEffects[i].size;
        effects[i].data = kBuiltinEffects[i].data;
        game::construct(&effects[i].name, kBuiltinEffects[i].name);
    }
    for (u32 i = 0; i < 18; ++i) {
        assets::AssetHandle h;
        register_builtin(&h, &assets::g_handle_cfx_vt, effects[i].data, word(effects[i].size), reinterpret_cast<void (*)()>(render::effect_factory),
                         nullptr, &effects[i].name, true);
        assets::handle_destruct(&h);
    }

    // the console font goes on the device's font list, locked
    assets::PackageLoader* l = assets::g_package_loader.get();
    assets::AssetHandle found, f;
    l->vt->find(&found, l, &font_name);
    assets::handle_copy(&f, &assets::g_handle_font_vt, found);
    if (!f.locked) {
        assets::entry_lock(f.entry.get());
        f.locked = 1;
    }
    const u32 n = g->font_count;
    assets::handle_copy(&g->fonts[n], &assets::g_handle_font_vt, f);
    g->font_count = n + 1;
    assets::handle_destruct(&f);
    assets::handle_destruct(&found);

    for (u32 i = 18; i-- > 0;) game::destruct(&effects[i].name);
    assets::handle_destruct(&legal);
    game::destruct(&legal_name);
    assets::handle_destruct(&font);
    assets::handle_destruct(&texture);
    game::destruct(&texture_name);
    game::destruct(&font_name);
}

// map<string, Texture*> node on GfxStateCache.a (0x34 bytes, color at 0x30, isnil at 0x31)
struct NamedTargetNode {
    bep<NamedTargetNode> left, parent, right;   // 0x00
    game::StdString name;                       // 0x0c
    bep<Texture> texture;                       // 0x28
    bep<SharedCount> pn;                        // 0x2c
    u8 color, isnil;                            // 0x30, 0x31
};
static_assert(sizeof(NamedTargetNode) == 0x34);

// GfxStateCache.b is the compiled-shader cache's ShaderMap (shader_maps.h: crc -> technique id ->
// CompiledTechnique, 0x20-byte outer / 0x18-byte inner nodes)
static_assert(sizeof(ShaderMap) == sizeof(assets::RawTree));

s32 named_target_cmp(const game::StdString* a, const game::StdString* b) {
    const u32 na = a->size, nb = b->size;
    const s32 r = std::memcmp(a->myptr(), b->myptr(), na < nb ? na : nb);
    if (r != 0) return r;
    return na < nb ? -1 : (na != nb ? 1 : 0);
}

// the same map as a ps3std::Tree (for inserting): value pair<const string, shared_ptr<Texture>>
struct NamedTarget {
    game::StdString name;          // 0x00
    SharedPtr<Texture> texture;    // 0x1c
    NamedTarget(const game::StdString* n, const SharedPtr<Texture>& t) : texture(t) {
        game::copy_construct(&name, n);
        if (SharedCount* pn = texture.pn.get()) shared_add_ref(pn);
    }
    NamedTarget(const NamedTarget& o) : NamedTarget(&o.name, o.texture) {}
    ~NamedTarget() {
        if (SharedCount* pn = texture.pn.get()) shared_release(pn);
        game::destruct(&name);
    }
};
struct NamedTargetKey {
    const game::StdString& operator()(const NamedTarget& v) const { return v.name; }
};
struct NamedTargetLess {
    bool operator()(const game::StdString& a, const game::StdString& b) const { return named_target_cmp(&a, &b) < 0; }
};
using NamedTargetMap = ps3std::Tree<NamedTarget, NamedTargetKey, NamedTargetLess>;
static_assert(sizeof(NamedTargetMap::Node) == sizeof(NamedTargetNode));
static_assert(sizeof(NamedTargetMap) == sizeof(assets::RawTree));

NamedTargetNode* named_target_next(NamedTargetNode* n) {
    if (n->isnil) return n;
    if (!n->right->isnil) {
        n = n->right.get();
        while (!n->left->isnil) n = n->left.get();
        return n;
    }
    NamedTargetNode* p = n->parent.get();
    while (!p->isnil && n == p->right.get()) {
        n = p;
        p = n->parent.get();
    }
    return p;
}

// (0x3b54f0 is the out-of-line _Erase with the recursion partly unrolled: the same order of releases)
// @gow1 003b54f0 @gow2 003bfa10
void named_target_erase(NamedTargetNode* n) {
    while (!n->isnil) {
        named_target_erase(n->right.get());
        NamedTargetNode* left = n->left.get();
        if (SharedCount* pn = n->pn.get()) shared_release(pn);
        game::destruct(&n->name);
        mem::free_checked(n);
        n = left;
    }
}

// @gow1 003b5c18 @gow2 003c0138  the named-target map's _Tidy: every node, then the head
void named_target_tree_clear(assets::RawTree* t) {
    auto* head = reinterpret_cast<NamedTargetNode*>(t->head.get());
    named_target_erase(head->parent.get());
    t->size = 0;
    head->parent = head;
    head->left = head;
    head->right = head;
    mem::free_checked(head);
    t->head = nullptr;
    t->size = 0;
}

// @gow1 00203318 @gow2 0015b328  the named-target map (tree a): shared_ptr + string, then the head (0x3b5c18 inlined)
void state_cache_base_destruct(GfxStateCache* c) {
    c->vt = &g_state_cache_base_vt;
    named_target_tree_clear(&c->a);
}

// @gow1 00203d68 @gow2 0015bd78  (vtable slot 0) the same with 0x3b5c18 called
void state_cache_base_dtor(Deletable* self) {
    auto* c = reinterpret_cast<GfxStateCache*>(self);
    c->vt = &g_state_cache_base_vt;
    named_target_tree_clear(&c->a);
}

// @gow1 00203d18 @gow2 0015bd28
void state_cache_base_destroy(Deletable* self) {
    auto* c = reinterpret_cast<GfxStateCache*>(self);
    c->vt = &g_state_cache_base_vt;
    named_target_tree_clear(&c->a);
    mem::free_checked(c);
}

// @gow1 002271a4 @gow2 0017907c  @gow1 00226134 @gow2 0017800c  a heap vector of POD (no element dtors)
void cache_vec_destruct(void* v) {
    auto* vec = static_cast<ps3std::vector<u8>*>(v);
    mem::free_checked(vec->first.get());
    vec->end = nullptr;
    vec->first = nullptr;
    vec->last = nullptr;
}

ShaderMap* shader_map_of(GfxStateCache* c) { return reinterpret_cast<ShaderMap*>(&c->b); }

// @gow1 0020c968 @gow2 001627e0  the compiled-shader cache (tree b): every CompiledTechnique destroyed and freed, each inner
// map cleared (erase(begin(), end()): 0x3c1888 on the root's right subtrees), then the outer nodes (0x3c2fc8)
// and the current technique
// @gow1 0020cc48 @gow2 00162ac0  tail branch to 0x20c968
void state_cache_erase_b(GfxStateCache* c) {
    ShaderMap* m = shader_map_of(c);
    for (ShaderMap::Node* o = m->head->left.get(); o != m->head.get(); o = ShaderMap::next(o)) {
        TechniqueMap* inner = &o->value.second;
        TechniqueTree::Node* ih = inner->head.get();
        for (TechniqueTree::Node* i = ih->left.get(); i != ih; i = TechniqueTree::next(i)) {
            if (CompiledTechnique* t = i->value.second.get()) {
                cache_vec_destruct(t);
                mem::free_checked(t);
            }
        }
        technique_map_erase(inner, ih->parent.get());
        inner->size = 0;
        ih->parent = ih;
        ih->left = ih;
        ih->right = ih;
    }
    shader_map_erase(m, m->head->parent.get());
    c->_10 = 0;
    m->size = 0;
    ShaderMap::Node* h = m->head.get();
    h->parent = h;
    h->left = h;
    h->right = h;
}

// @gow1 0020cdd8 @gow2 00162c50  @gow1 0020cc4c @gow2 00162ac4  then the (now empty) map's destructor (0x3c3690; inlined in 0x20cc4c)
void state_cache_destruct(Deletable* self) {
    auto* c = reinterpret_cast<GfxStateCache*>(self);
    c->vt = &g_state_cache_vt;
    state_cache_erase_b(c);
    shader_map_destruct(shader_map_of(c));
    state_cache_base_destruct(c);
}

// @gow1 0020cd6c @gow2 00162be4
void state_cache_destroy(Deletable* self) {
    state_cache_destruct(self);
    mem::free_checked(self);
}

}  // namespace

// @gow1 00203530 @gow2 0015b540  the named render target in the state cache's first map
Texture* gfx_named_target(OutputState* cache, const char* name) {
    game::StdString key;
    game::construct(&key, name);
    auto* head = reinterpret_cast<bep<NamedTargetNode>*>(reinterpret_cast<u8*>(cache) + 8)->get();
    NamedTargetNode* node = head->parent.get();
    NamedTargetNode* where = head;
    while (!node->isnil) {
        if (named_target_cmp(&node->name, &key) < 0) node = node->right.get();
        else {
            where = node;
            node = node->left.get();
        }
    }
    Texture* tex = nullptr;
    if (where != head && named_target_cmp(&key, &where->name) == 0) tex = where->texture.get();
    game::destruct(&key);
    return tex;
}

// the named target as a shared_ptr (a counted copy) when the state cache's map has `name` (the lookup the
// effect compiler's fragment_sampler 0x227c44 inlines)
bool gfx_named_target_share(Deletable* cache, const game::StdString* name, SharedPtr<Texture>* out) {
    auto* map = reinterpret_cast<NamedTargetMap*>(&reinterpret_cast<GfxStateCache*>(cache)->a);
    NamedTargetMap::Node* where = map->lower_bound(*name);
    if (where == map->head.get() || named_target_cmp(name, &where->value.name) < 0) return false;
    SharedCount* pn = where->value.texture.pn.get();
    if (pn) shared_add_ref(pn);
    shared_reset(*out, where->value.texture.px.get(), pn);
    return true;
}

// @gow1 003cd428 @gow2 003d6da8  (the map's out-of-line _Insert; insert(value) is inlined around it in 0x227c44)
// a new named target in the state cache's map (nothing when the name is there already)
void gfx_named_target_add(Deletable* cache, const game::StdString* name, const SharedPtr<Texture>* texture) {
    auto* map = reinterpret_cast<NamedTargetMap*>(&reinterpret_cast<GfxStateCache*>(cache)->a);
    const NamedTarget value(name, *texture);
    map->insert_unique(value);
}

// @gow1 00202608 @gow2 0015a618  each named target bound and colour-cleared, then the previous targets restored
void state_cache_clear_targets(Deletable* cache) {
    RenderTargets saved = g_gfx->targets;
    auto* head = reinterpret_cast<bep<NamedTargetNode>*>(reinterpret_cast<u8*>(cache) + 8)->get();
    for (NamedTargetNode* n = head->left.get(); n != head; n = named_target_next(n)) {
        RenderTargets t{};
        t.color[0] = n->texture;
        t.zmax = 1.0f;
        gfx_set_targets(g_gfx, &t);
        gfx_clear(g_gfx, 1, 0xff000000u, 1.0f, 0, 0);
    }
    gfx_set_targets(g_gfx, &saved);
}

// @gow1 001f6a2c @gow2 00150064
GcmHeapBlock* gfx_vram_alloc(Gfx* g, u32 size, u32 align, u32 kind, s32 fallback) {
    GcmHeapBlock* b = nullptr;
    if (kind == 0) {
        b = gcm_heap_alloc(g->local_heap.get(), size, align);
        if (!b && fallback == 1) b = gcm_heap_alloc(g->main_heap.get(), size, align);
    } else if (kind == 1) {
        b = gcm_heap_alloc(g->main_heap.get(), size, align);
        if (!b && fallback == 0) b = gcm_heap_alloc(g->local_heap.get(), size, align);
    } else if (fallback == 0) {
        b = gcm_heap_alloc(g->local_heap.get(), size, align);
    } else if (fallback == 1) {
        b = gcm_heap_alloc(g->main_heap.get(), size, align);
    }
    if (!b) {
        game_log("Failed to allocate %d bytes (alignment: %d) in AllocFixed\n", s32(size), s32(align));
        print_heap("RSX Main: %0.2f MB (%d) Total / %0.2f MB (%d) Allocated / %0.2f MB (%d) Pending Free / %0.2f MB "
                   "(%d) Free\n",
                   g_gfx->main_heap.get());
        print_heap("RSX Local: %0.2f MB (%d) Total / %0.2f MB (%d) Allocated / %0.2f MB (%d) Pending Free / %0.2f "
                   "MB (%d) Free\n",
                   g_gfx->local_heap.get());
    }
    return b;
}

// @gow1 001f7c68 @gow2 001512a0  @gow1 001f8618 @gow2 00151c50
void gfx_construct(Gfx* g, assets::PackageLoader* loader, const ScreenLayouts* layouts) {
    gfx_base_construct(g, loader, layouts);
    g->force_targets = 1;
    g->surface_aa = 0;
    for (auto& c : g->targets.color) c = nullptr;
    g->targets.depth = nullptr;
    g->targets.zmin = 0.0f;
    g->targets.zmax = 1.0f;
    g->targets.viewport_mode = 1;
    g->targets.scissor_inset = 0;
    g->_154 = 0;
    g->_158 = 0;
    g->_15c = 0;
    g->_160 = 0;
    g->_168 = 0;
    g->_170 = 0;
    g->gcm_memory = nullptr;
    for (auto& d : g->display) d = nullptr;
    g->display_index = 0;
    for (auto& t : g->tiles) t = nullptr;
    for (auto& z : g->zculls) z = nullptr;
    g->frag_taskset = nullptr;
    g->frag_context = nullptr;
    g->frag_queue = nullptr;
    g->frag_buffer = nullptr;
    g->particle_taskset = nullptr;
    g->particle_context = nullptr;
    g->particle_queue = nullptr;
    g->particle_buffer = nullptr;
    g->report = nullptr;
    const f32 inv255 = 1.0f / 255.0f;
    g->clear_color[0] = inv255 * 0.0f;
    g->clear_color[1] = inv255 * 0.0f;
    g->clear_color[2] = inv255 * 0.0f;
    g->clear_color[3] = inv255 * 255.0f;
    g->_23c = 0;
    g->next_label = 0x41;
    g->_234 = 0x40;
    g->_238 = 1;
    set_identity(g->matrix_250);
    set_identity(g->matrix_290);
    set_identity(g->matrix_2d0);

    gfx_create_spu_tasks(g);

    // 48 MB of main memory for the RSX: 3 MB of command buffer (GOW2: 2 MB), the rest a heap
    constexpr u32 kCommandBuffer = GOWC_PICK(0x300000, 0x200000);
    u8* mem = static_cast<u8*>(sdk::memalign(0x100000, 0x3000000));
    g->gcm_memory = mem;
    cellGcmInit(kCommandBuffer, 0x3000000, mem);
    ps3::sys_semaphore_attribute_t sem = {};
    sem.protocol = 2;
    sem.pshared = 0x200;
    sem.flags = 0;
    sem.name[0] = 0;
    sys_semaphore_create(&g->flip_semaphore, &sem, 2, 3);
    cellGcmSetFlipHandler(gfx_flip_handler);

    auto* main_heap = static_cast<GcmHeap*>(mem::alloc(sizeof(GcmHeap)));
    gcm_heap_construct(main_heap, g->gcm_memory.get() + kCommandBuffer, 0x2fffc00 - kCommandBuffer, 0x2000, 1);
    g->main_heap = main_heap;
    ps3::CellGcmConfig config;
    cellGcmGetConfiguration(&config);
    auto* local_heap = static_cast<GcmHeap*>(mem::alloc(sizeof(GcmHeap)));
    gcm_heap_construct(local_heap, config.localAddress.get(), config.localSize, 0x2000, 0);
    g->local_heap = local_heap;

    // the report area: 4 MB of local memory and a label
    auto* report = static_cast<GfxReport*>(mem::alloc(sizeof(GfxReport)));
    gfx_report_construct(report);
    GfxReport* old = g->report.get();
    g->report = report;
    if (old) {
        gfx_report_destruct(old);
        mem::free_checked(old);
    }

    // the video output
    ps3::CellVideoOutState state;
    cellVideoOutGetState(0, 0, &state);
    if (state.displayMode.resolutionId == 1) state.displayMode.resolutionId = 0xd;   // 1080p: render 960x1080
    ps3::CellVideoOutResolution res;
    cellVideoOutGetResolution(state.displayMode.resolutionId, &res);
    const u32 w = res.width, h = res.height;
    g->layout.ui_height = s32(f32(s32(w)) * 9.0f * 0.0625f);
    g->layout.safe_height = w;
    g->layout.height = h;
    g->layout.ui_width = h;
    g->layout.safe_width = w;
    g->layout.width = w;
    g->layout.enabled = 1;
    g->layout.aspect = 16.0f / 9.0f;
    const u32 wide = state.displayMode.aspect != 1 ? 1 : 0;
    for (u32 i = 0; i < u32(layouts->count); ++i) {
        const ScreenLayout& m = layouts->modes.get()[i];
        if (u32(m.enabled) == wide && u32(m.width) == w && u32(m.height) == h) {
            g->layout = m;
            break;
        }
    }
    ps3::CellVideoOutConfiguration vc = {};
    vc.resolutionId = state.displayMode.resolutionId;
    vc.format = 0;
    vc.pitch = cellGcmGetTiledPitchSize(u32(g->layout.width) * 4);
    cellVideoOutConfigure(0, &vc, nullptr, 0);
    cellVideoOutGetState(0, 0, &state);
    game_log("CellVideoOutState: refresh rate flags 0x%x\n", u32(state.displayMode.refreshRates));
    if (state.displayMode.refreshRates == 2) {
        game_log("CellVideoOutState: refresh rate set to 50hz\n");
        g->refresh_rate = 50.0f;
    }
    cellGcmSetFlipMode((u32(g->layout_flags) & 4) ? 2 : 1);
    game_log("gfxInitGraphics::GCM Initialized, Width: %d Height: %d A:%f Host Size: %d Local Size: %d\n",
             s32(g->layout.width), s32(g->layout.height), f64(f32(g->layout.aspect)), s32(g->main_heap->size),
             s32(g->local_heap->size));

    for (u32 i = 0; i < 3; ++i) replace_display(g, i);
    gfx_init_resources(g);
}

// @gow1 001f94f4 @gow2 00152b2c  SPU tasks, the flip handler, the display buffers, the report, then the base
// @gow1 001f9204 @gow2 0015283c  unused clone
void gfx_destruct(Gfx* g) {
    gfx_shutdown_spu_tasks(g);
    sys_semaphore_destroy(g->flip_semaphore);
    cellGcmSetFlipHandler(nullptr);
    gfx_wait_idle(g);
    for (auto& d : g->display) {
        Texture* t = d.get();
        d = nullptr;
        if (t) t->vt->destroy(t);
    }
    g->_0bc = nullptr;
    if (GfxReport* r = g->report.get()) {
        if (GcmHeapBlock* b = r->block.get()) gfx_vram_free(g_gfx.get(), b);
        mem::free_checked(r);
    }
    mem::free_checked(g->particle_buffer.get());
    mem::free_checked(g->particle_queue.get());
    mem::free_checked(g->particle_context.get());
    mem::free_checked(g->particle_taskset.get());
    mem::free_checked(g->frag_buffer.get());
    mem::free_checked(g->frag_queue.get());
    mem::free_checked(g->frag_context.get());
    mem::free_checked(g->frag_taskset.get());
    gfx_base_destruct(g);
}

// @gow1 001f01c4 @gow2 00149804
void gfx_reset_frame_stats(Gfx* g) {
    g->frame_stats_0f8 = 0;
    g->_100 = 0;
    g->flip_wait = 0.0f;
    g->const_ring_peak = 0;
    g->const_ring_wait_us = 0;
    g->frame_stats_110 = 0;
}

// @gow1 001f0048 @gow2 00149688
Texture* gfx_default_texture(Gfx* g) { return g->default_textures[0]; }

// @gow1 001f019c @gow2 001497dc
Texture* gfx_fallback_texture(Gfx* g) { return g->default_textures[1]; }

// @gow1 001f0194 @gow2 001497d4
Texture* gfx_default_texture_2(Gfx* g) { return g->default_textures[2]; }

// @gow1 001f0014 @gow2 0008854c @gow2 00149654
f32 gfx_refresh_rate(const Gfx* g) { return g->refresh_rate; }

// @gow1 001f001c @gow2 0014965c  the current layout renders at most 1279 pixels wide
bool gfx_is_low_resolution(const Gfx* g) { return s32(u32(g->layout.width)) <= 0x4ff; }

// @gow1 001f01a4 @gow2 001497e4  the current layout's aspect ratio is below 1.77 (not 16:9)
bool gfx_is_narrow(const Gfx* g) { return f32(g->layout.aspect) < 1.77f; }

// @gow1 001f0038 @gow2 00149678
u8 gfx_flag_048(const Gfx* g) { return g->_048; }

// @gow1 001f0040 @gow2 00149680  the chunk-reader context object (vtable 0x4d8218)
void* gfx_chunk_context(const Gfx* g) { return g->_0cc.get(); }

// @gow1 001f0050 @gow2 00149690  the default texture handle's asset (locked on first use)
void* gfx_default_texture_asset(Gfx* g) {
    assets::AssetHandle* h = &g->default_texture;
    if (!h->locked) {
        assets::entry_lock(h->entry.get());
        h->locked = 1;
    }
    return assets::entry_get(h->entry.get());
}

// @gow1 001f00a8 @gow2 001496e8  a depth target (format 3, kind 2); the device is not used
Texture* gfx_create_depth_target(Gfx*, s32 width, s32 height, u32 aa, u32 location) {
    return texture_create(width, height, 1, 3, 2, aa, location, nullptr);
}

// @gow1 001f0204 @gow2 00149844  a copy of font handle `index` (taking its lock when the original holds one)
void gfx_font_handle(assets::AssetHandle* out, const Gfx* g, s32 index) {
    assets::handle_copy(out, &assets::g_handle_cfon_vt, g->fonts[index]);
    out->vt = &assets::g_handle_font_vt;
}

// @gow1 001f4958 @gow2 0014df90  (cellGcmSetFlipHandler) a flip is on screen: one more display buffer may be drawn
void gfx_flip_handler(u32 /*head*/) { sys_semaphore_post(g_gfx->flip_semaphore, 1); }

// @gow1 001f48b8 @gow2 0014def0  (nothing)  @gow1 001f48a8 @gow2 0014dee0  @gow1 001f48ac @gow2 0014dee4  @gow1 001f48b0 @gow2 0014dee8  @gow1 001f48b4 @gow2 0014deec  @gow1 001f491c @gow2 0014df54
void gfx_end_draw(Gfx*) {}

// @gow1 001f1910 @gow2 0014af50  the frame's per-draw state back to its defaults: the shared pointer at +0xb4 released,
// the parameter mode 0, the colour white
void gfx_end_frame_state(Gfx* g) {
    SharedCount* pn = g->_0b4.pn.get();
    g->frame = u32(g->frame) + 1;
    g->_0b4.pn = nullptr;
    g->_0a8 = 2;
    g->_0b4.px = nullptr;
    g->_0ac = 0;
    g->_0b0 = 0;
    if (pn) shared_release(pn);
    g->color_098[0] = 1.0f;
    g->color_098[3] = 1.0f;
    g->color_098[2] = 1.0f;
    g->color_098[1] = 1.0f;
}

// @gow1 001f59b8 @gow2 0014eff0  the commands flushed, then wait for a free display buffer (the flip semaphore); the
// wait goes to flip_wait (no callers)
void gfx_wait_flip(Gfx* g) {
    cellGcmFlush(gCellGcmCurrentContext);
    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    while (sys_semaphore_wait(g->flip_semaphore, 1000) != 0) {}
    g->flip_wait = engine::stopwatch_elapsed(&sw);
}

// @gow1 001f6838 @gow2 0014fe70  shows the display buffer drawn: the flip after the previous one is on screen, then wait
// until a buffer is free (the flip semaphore, 3 buffers), release what the heaps freed this frame and move
// to the next buffer with the cached RSX state forgotten
void gfx_flip(Gfx* g) {
    gfx_end_frame_state(g);
    cellGcmSetWaitFlip(gCellGcmCurrentContext);
    if (cellGcmSetFlip(gCellGcmCurrentContext, u8(u32(g->display_index))) != 0) return;
    cellGcmFlush(gCellGcmCurrentContext);
    cellGcmFlush(gCellGcmCurrentContext);
    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    s32 r;
    do {
        r = sys_semaphore_wait(g->flip_semaphore, 1000);
    } while (r != 0);
    g->flip_wait = engine::stopwatch_elapsed(&sw);
    gcm_heap_end_frame(g->local_heap);
    gcm_heap_end_frame(g->main_heap);
    g->force_targets = 1;
    g->_170 = u32(r);
    g->_154 = u32(r);
    g->_158 = u32(r);
    g->_15c = u32(r);
    g->_160 = 0xdeadbeefu;
    g->_168 = 0xfee7c0deu;
    g->display_index = (u32(g->display_index) + 1) % 3;
}

// @gow1 001f48cc @gow2 0014df04  the bound vertex arrays forgotten: the next gfx_bind_vertex_streams sets them all
void gfx_forget_vertex_streams(Gfx* g) {
    g->_160 = 0xdeadbeefull;
    g->_170 = 0;
    g->_168 = 0xfee7c0deull;
}

// @gow1 001f6230 @gow2 0014f868  waits (10 us at a time) until the particle job queue is empty; returns 10 (the last
// sleep's argument, left in r3)
u32 gfx_wait_particle_queue(Gfx* g) {
    for (;;) {
        be<u32> size = 0;
        ps3::cellSyncLFQueueSize(reinterpret_cast<ps3::CellSyncLFQueue*>(g->particle_queue.get()), &size);
        if (u32(size) == 0) return 10;
        sys_timer_usleep(10);
    }
}

// @gow1 001f74e4 @gow2 00150b1c  every pending video-memory free released (frames are ended until none is left)
void gfx_release_pending_frees(Gfx* g) {
    GcmHeapStats main_stats, local_stats;
    s32 main_pending, local_pending;
    do {
        gcm_heap_end_frame(g->local_heap.get());
        gcm_heap_end_frame(g->main_heap.get());
        // (the PS3 reads the stats of g_gfx's heaps into one buffer)
        gcm_heap_stats(g_gfx->main_heap.get(), &main_stats);
        main_pending = s32(u32(main_stats.pending_blocks));
        gcm_heap_stats(g_gfx->local_heap.get(), &local_stats);
        local_pending = s32(u32(local_stats.pending_blocks));
    } while (local_pending > 0 || main_pending > 0);
}

// @gow1 001f5a40 @gow2 0014f078  no dither, counter-clockwise front faces, back faces culled, depth test LESS, no alpha test
void gfx_frame_state(Gfx* g) {
    gfx_reset_frame_stats(g);
    cellGcmSetDitherEnable(gCellGcmCurrentContext, 0);
    cellGcmSetFrontFace(gCellGcmCurrentContext, 0x900);
    cellGcmSetCullFace(gCellGcmCurrentContext, 0x405);
    cellGcmSetCullFaceEnable(gCellGcmCurrentContext, 1);
    cellGcmSetDepthTestEnable(gCellGcmCurrentContext, 1);
    cellGcmSetDepthFunc(gCellGcmCurrentContext, 0x203);
    cellGcmSetAlphaTestEnable(gCellGcmCurrentContext, 0);
    cellGcmSetAlphaFunc(gCellGcmCurrentContext, 0x204, 0);
}

// @gow1 001f0530 @gow2 00149b70  the font at fonts[font], locked, then the string at (x, y)
void gfx_draw_text(Gfx* g, const char* text, f32 x, f32 y, u32 font, const be<u32>* color, u32 flags) {
    assets::AssetHandle* h = &g->fonts[font];
    if (!h->locked) {
        assets::entry_lock(h->entry.get());
        h->locked = 1;
    }
    auto* f = reinterpret_cast<Font*>(assets::entry_get(h->entry.get()));
    font_draw_text(f, x, y, u32(*color), text, flags);
}

// @gow1 001f03cc @gow2 00149a0c
be<f32>* gfx_measure_text(be<f32>* out, Gfx* g, const game::StdString* text, u32 font) {
    assets::AssetHandle* h = &g->fonts[font];
    if (!h->locked) {
        assets::entry_lock(h->entry.get());
        h->locked = 1;
    }
    bep<Font> fonts[1];
    fonts[0] = reinterpret_cast<Font*>(assets::entry_get(h->entry.get()));
    FontTextStyle style;
    font_style_init(&style, 100, 100);
    const char* s = u32(text->res) > 0xf ? text->bx.ptr.get() : text->bx.buf;
    font_measure_text(s, out, fonts, &style);
    return out;
}

// @gow1 001f04b0 @gow2 00149af0
f32 gfx_font_size(Gfx* g, u32 font) {
    assets::AssetHandle* h = &g->fonts[font];
    if (!h->locked) {
        assets::entry_lock(h->entry.get());
        h->locked = 1;
    }
    auto* f = reinterpret_cast<Font*>(assets::entry_get(h->entry.get()));
    return f32(s32(u32(f->_04)));
}

namespace {

// @gow1 00271c88 @gow2 00190ca0  perspective from fov (radians): cot(fov/2) on the diagonal, w = z. The PS3's tan is 0x319fc4.
void mat4_perspective(engine::Mat4* out, f32 fov, f32 aspect, f32 znear, f32 zfar) {
    for (int i = 0; i < 16; ++i) out->m[i] = 0.0f;
    const f32 cot = 1.0f / std::tan(fov * 0.5f);
    out->m[0] = cot / aspect;
    out->m[5] = cot;
    const f32 d = zfar - znear;
    out->m[10] = zfar / d;
    out->m[11] = 1.0f;
    out->m[14] = -(znear * zfar) / d;
}

// @gow1 00271dc4 @gow2 00190ddc  a 2D projection: x in 0..width -> -1..1 with xoff, y in 0..height -> clip with yoff,
// z in zmin..zmax -> 0..1. Row-vector, translation in row 3.
void mat4_ortho(engine::Mat4* out, f32 width, f32 height, f32 xoff, f32 yoff, f32 zmin, f32 zmax) {
    for (int i = 0; i < 16; ++i) out->m[i] = 0.0f;
    out->m[0] = 2.0f / width;
    out->m[5] = 2.0f / height;
    out->m[10] = 1.0f / (zmax - zmin);
    out->m[12] = xoff;
    out->m[13] = yoff;
    out->m[14] = zmin / (zmin - zmax);
    out->m[15] = 1.0f;
}

// the other projections of this math file (single precision throughout; stores in the PS3's order)
// @gow1 00271d50 @gow2 00190d68  centred orthographic with a translation: depth znear..zfar -> 0..-1 (right-handed)
void mat4_ortho_offset_rh(engine::Mat4* out, f32 width, f32 height, f32 x, f32 y, f32 znear, f32 zfar) {
    const f32 d = zfar - znear;
    out->m[11] = 0.0f;
    out->m[12] = x;
    out->m[13] = y;
    out->m[15] = 1.0f;
    out->m[1] = out->m[2] = out->m[3] = out->m[4] = 0.0f;
    out->m[6] = out->m[7] = out->m[8] = out->m[9] = 0.0f;
    out->m[10] = -1.0f / d;
    out->m[0] = 2.0f / width;
    out->m[14] = -zfar / d;
    out->m[5] = 2.0f / height;
}

// @gow1 00271e34 @gow2 00190e4c  centred orthographic, right-handed depth (no caller in this build)
void mat4_ortho_rh(engine::Mat4* out, f32 width, f32 height, f32 znear, f32 zfar) {
    const f32 d = zfar - znear;
    out->m[13] = 0.0f;
    out->m[15] = 1.0f;
    out->m[1] = out->m[2] = out->m[3] = out->m[4] = 0.0f;
    out->m[6] = out->m[7] = out->m[8] = out->m[9] = 0.0f;
    out->m[11] = out->m[12] = 0.0f;
    out->m[0] = 2.0f / width;
    out->m[10] = -1.0f / d;
    out->m[14] = -zfar / d;
    out->m[5] = 2.0f / height;
}

// @gow1 00271ea8 @gow2 00190ec0  centred orthographic, depth znear..zfar -> 0..1 (gfx_set_ortho)
void mat4_ortho_lh(engine::Mat4* out, f32 width, f32 height, f32 znear, f32 zfar) {
    const f32 nd = znear - zfar;
    const f32 d = zfar - znear;
    out->m[15] = 1.0f;
    out->m[13] = 0.0f;
    out->m[1] = out->m[2] = out->m[3] = out->m[4] = 0.0f;
    out->m[6] = out->m[7] = out->m[8] = out->m[9] = 0.0f;
    out->m[11] = out->m[12] = 0.0f;
    out->m[0] = 2.0f / width;
    out->m[10] = 1.0f / d;
    out->m[14] = znear / nd;
    out->m[5] = 2.0f / height;
}

// @gow1 00271f18 @gow2 00190f30  right-handed perspective from *fov (radians), w = -z (no caller in this build)
void mat4_perspective_rh(engine::Mat4* out, const f32* fov, f32 aspect, f32 znear, f32 zfar) {
    const f32 t = std::tan(*fov * 0.5f);
    const f32 d = zfar - znear;
    const f32 cot = 1.0f / t;
    out->m[15] = 0.0f;
    out->m[1] = out->m[2] = out->m[3] = out->m[4] = 0.0f;
    out->m[6] = out->m[7] = out->m[8] = out->m[9] = 0.0f;
    out->m[12] = out->m[13] = 0.0f;
    out->m[11] = -1.0f;
    out->m[5] = cot;
    out->m[0] = cot / aspect;
    out->m[10] = -znear / d;
    out->m[14] = (zfar * -znear) / d;
}

}  // namespace

// @gow1 001fa374 @gow2 001539ac  an axis-aligned quad in surface pixels, filled with color0 (ARGB). color1 and the two
// extra words are unused. The 2D projection is written through matrix_050; the camera is the 3x4 identity.
void gfx_fill_rect(Gfx* g, const be<f32>* corner0, const be<f32>* corner1, const be<u32>* color0, u32 a,
                   const be<u32>* color1, u32 b) {
    (void)a;
    (void)color1;
    (void)b;
    engine::Mat4 ortho{};
    mat4_ortho(&ortho, f32(s32(g->surface_width)), f32(-s32(g->surface_height)), -1.0f, 1.0f, -1.0f, 1.0f);
    gfx_set_matrix(g, ortho.m);
    gfx_set_camera(g, reinterpret_cast<const be<f32>*>(g_00562688));

    FontShader shader;
    font_shader_construct(&shader);
    const u32 c = *color0;
    const f32 scale = 1.0f / 255.0f;
    shader.has_7c = 1;
    shader.color[0] = f32((c >> 16) & 0xff) * scale;
    shader.color[1] = f32((c >> 8) & 0xff) * scale;
    shader.color[2] = f32(c & 0xff) * scale;
    shader.color[3] = f32(c >> 24) * scale;
    shader._98 = 0;
    shader._94 = 1;
    font_shader_bind(&shader, 0);
    shader_begin_draw(&shader);

    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    cellGcmSetVertexDataArray(ctx, 0, 0, 12, 2, 2, 0, 0);
    for (u32 i = 1; i < 16; ++i) cellGcmSetVertexDataArray(ctx, u8(i), 0, 0, 0, 2, 0, 0);

    const f32 x0 = corner0[0], y0 = corner0[1], x1 = corner1[0], y1 = corner1[1];
    const f32 xy[8] = {x0, y0, x1, y0, x1, y1, x0, y1};
    output_state_apply(reinterpret_cast<OutputState*>(g->_0bc.get()));
    cellGcmSetDrawInlineArray(ctx, CELL_GCM_PRIMITIVE_QUADS, 8, xy);
    g->_100 = u32(g->_100) + 1;
    shader_end_draw(&shader);
    g->_170 = 0;
    g->_160 = 0xdeadbeefu;
    g->_168 = 0xfee7c0deu;
    font_shader_destruct(&shader);
}

// @gow1 001fb86c @gow2 00154ea4  a 2D line in surface pixels, the same font shader and 2D projection as gfx_fill_rect
void gfx_draw_line(Gfx* g, const be<f32>* a, const be<f32>* b, const be<u32>* color) {
    engine::Mat4 ortho{};
    mat4_ortho(&ortho, f32(s32(g->surface_width)), f32(-s32(g->surface_height)), -1.0f, 1.0f, -1.0f, 1.0f);
    gfx_set_matrix(g, ortho.m);
    gfx_set_camera(g, reinterpret_cast<const be<f32>*>(g_00562688));

    FontShader shader;
    font_shader_construct(&shader);
    const u32 c = *color;
    const f32 scale = 1.0f / 255.0f;
    shader.has_7c = 1;
    shader.color[0] = f32((c >> 16) & 0xff) * scale;
    shader.color[1] = f32((c >> 8) & 0xff) * scale;
    shader.color[2] = f32(c & 0xff) * scale;
    shader.color[3] = f32(c >> 24) * scale;
    shader._98 = 0;
    shader._94 = 1;
    font_shader_bind(&shader, 0);
    shader_begin_draw(&shader);

    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    cellGcmSetVertexDataArray(ctx, 0, 0, 12, 2, 2, 0, 0);
    for (u32 i = 1; i < 16; ++i) cellGcmSetVertexDataArray(ctx, u8(i), 0, 0, 0, 2, 0, 0);

    const f32 xy[4] = {a[0], a[1], b[0], b[1]};
    output_state_apply(reinterpret_cast<OutputState*>(g->_0bc.get()));
    cellGcmSetDrawInlineArray(ctx, CELL_GCM_PRIMITIVE_LINES, 4, xy);
    g->_100 = u32(g->_100) + 1;
    shader_end_draw(&shader);
    g->_170 = 0;
    g->_160 = 0xdeadbeefu;
    g->_168 = 0xfee7c0deu;
    font_shader_destruct(&shader);
}

// @gow1 001f4920 @gow2 0014df58  round two sizes up to 64
void align64_pair(be<u32>* a, be<u32>* b) {
    *a = (u32(*a) + 0x3f) & ~0x3fu;
    *b = (u32(*b) + 0x3f) & ~0x3fu;
}

// @gow1 001f4c24 @gow2 0014e25c  the block's heap (local or main) frees it in 3 frames
void gfx_vram_free(Gfx* g, GcmHeapBlock* b) {
    be<u32> offset;
    cellGcmAddressToOffset(b->address.get(), &offset);
    (void)offset;
    if (u32(b->location) == 0) gcm_heap_free_deferred(g->local_heap.get(), b, 3);
    else if (u32(b->location) == 1) gcm_heap_free_deferred(g->main_heap.get(), b, 3);
}

// @gow1 00216868 @gow2 00168564  a new main-memory buffer of stride * count (0x80 aligned); the old one is freed
u8* vertex_buffer_alloc(VertexBuffer* vb, s32 stride, s32 count) {
    if (vb->block) gfx_vram_free(g_gfx.get(), vb->block.get());
    vb->block = gfx_vram_alloc(g_gfx.get(), u32(stride * count), 0x80, 1, 0);
    return vb->block->address.get();
}

// @gow1 0021682c @gow2 00168528  @gow1 002167f0 @gow2 001684ec
void vertex_buffer_release(VertexBuffer* vb) {
    if (GcmHeapBlock* b = vb->block.get()) gfx_vram_free(g_gfx.get(), b);
}

// @gow1 001fab84 @gow2 001541bc  orthographic projection of the bound surface, then the identity camera
void gfx_set_2d(Gfx* g) {
    engine::Mat4 ortho{};
    mat4_ortho(&ortho, f32(s32(g->surface_width)), f32(-s32(g->surface_height)), -1.0f, 1.0f, -1.0f, 1.0f);
    gfx_set_matrix(g, ortho.m);
    gfx_set_camera(g, reinterpret_cast<const be<f32>*>(g_00562688));
}

// @gow1 001fb5a0 @gow2 00154bd8
void gfx_set_ndc(Gfx* g) {
    engine::Mat4 ortho{};
    mat4_ortho(&ortho, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f);
    gfx_set_matrix(g, ortho.m);
    gfx_set_camera(g, reinterpret_cast<const be<f32>*>(g_00562688));
}

// @gow1 001f4d48 @gow2 0014e380
void gfx_apply_state(Gfx* g) {
    output_state_apply(reinterpret_cast<OutputState*>(g->_0bc.get()));
}

// @gow1 001f48f8 @gow2 0014df30
void gfx_count_draw(Gfx* g) {
    g->_100 = u32(g->_100) + 1;
}

// @gow1 001f5af4 @gow2 0014f12c  already-bound vertex arrays
void gfx_draw_bound_arrays(Gfx* g, s32 primitive, u32 first, u32 count) {
    output_state_apply(reinterpret_cast<OutputState*>(g->_0bc.get()));
    cellGcmSetDrawArrays(gCellGcmCurrentContext.get(), u8(u32(g_primitive_gcm[primitive])), first, count);
    g->_100 = u32(g->_100) + 1;
}

// @gow1 001f6118 @gow2 0014f750  CELL_GCM CALL into a main-memory command buffer
void gfx_call_block(Gfx* g, GcmHeapBlock* b) {
    (void)g;
    be<u32> offset;
    cellGcmAddressToOffset(b->address.get(), &offset);
    cellGcmSetCallCommand(gCellGcmCurrentContext.get(), u32(offset));
}

// @gow1 001f5c48 @gow2 0014f280  copy 'count' interleaved vertices into RSX main memory and draw them
void gfx_draw_arrays(Gfx* g, u32 primitive, u64 streams, u16 attributes, const void* verts, u32 count) {
    output_state_apply(reinterpret_cast<OutputState*>(g->_0bc.get()));
    u32 stride = 0;
    if (attributes & 1) stride += 12;
    if (attributes & 4) stride += 12;
    if (attributes & 8) stride += 4;
    if (attributes & 0x100) stride += 8;
    VertexBuffer vb;
    vb.block = nullptr;
    u8* dst = vertex_buffer_alloc(&vb, s32(stride), s32(count));
    std::memcpy(dst, verts, (count * stride) & ~3u);

    VertexFormat f;
    f.base_vertex = 0;
    f.stream_count = 10;
    for (VertexStream& s : f.streams) {
        s.offset = 0;
        s.location = 0;
        s.attr_offset = 0;
        s.type = 0xffff;
        s.stride = 0;
    }
    f.flags = 0;
    const u32 packed = stride & 0xfc;
    u32 off = 0;
    if (attributes & 1) {
        vertex_format_set_stream(&f, 0, 0, packed, 1, &vb);
        off = 12;
    }
    if (attributes & 4) {
        vertex_format_set_stream(&f, 1, off, packed, 1, &vb);
        off += 12;
    }
    if (attributes & 8) {
        vertex_format_set_stream(&f, 2, off, packed, 3, &vb);
        off += 4;
    }
    if (attributes & 0x100) vertex_format_set_stream(&f, 5, off, packed, 0, &vb);

    u8 vertex_map[12];
    const be<u64> st = streams;
    const be<u16> at = attributes;
    std::memcpy(vertex_map, &st, 8);
    std::memcpy(vertex_map + 8, &at, 2);
    gfx_bind_vertex_streams(g, vertex_map, &f, streams, addr_of(dst));
    cellGcmSetDrawArrays(gCellGcmCurrentContext.get(), u8(u32(g_primitive_gcm[primitive])), 0, count);
    g->_100 = u32(g->_100) + 1;
    vertex_buffer_release(&vb);
}

// @gow1 001fa8c8 @gow2 00153f00
void gfx_set_matrix(Gfx* g, const be<f32>* m) {
    for (int i = 0; i < 16; ++i) g->matrix_050[i] = m[i];
    mat4_mul(reinterpret_cast<engine::Mat4*>(g->matrix_2d0), reinterpret_cast<const engine::Mat4*>(g->matrix_290),
             reinterpret_cast<const engine::Mat4*>(g->matrix_050));
}

// @gow1 001f8fc8 @gow2 00152600  matrix_2d0 = matrix_290 * matrix_050 (mat4_mul inlined; no callers)
void gfx_update_view_proj(Gfx* g) {
    mat4_mul(reinterpret_cast<engine::Mat4*>(g->matrix_2d0), reinterpret_cast<const engine::Mat4*>(g->matrix_290),
             reinterpret_cast<const engine::Mat4*>(g->matrix_050));
}

// @gow1 001fb2a0 @gow2 001548d8  an orthographic projection of width x height (a negative size: the bound surface's) into
// matrix_050, then matrix_2d0 = matrix_290 * matrix_050 (inlined; no callers)
void gfx_set_ortho(Gfx* g, f32 width, f32 height, f32 znear, f32 zfar) {
    g->persp_znear = znear;
    g->persp_zfar = zfar;
    if (width < 0.0f) width = f32(s32(g->surface_width));
    if (height < 0.0f) height = f32(s32(g->surface_height));
    engine::Mat4 p;
    mat4_ortho_lh(&p, width, height, znear, zfar);
    for (int i = 0; i < 16; ++i) g->matrix_050[i] = p.m[i];
    gfx_update_view_proj(g);
}

// @gow1 001fae8c @gow2 001544c4  perspective into matrix_050 (column 0/1 offset by _090/_094 * column 3), then view * proj
void gfx_set_perspective(Gfx* g, const be<f32>* fov, f32 aspect, f32 znear, f32 zfar) {
    g->persp_znear = znear;
    g->persp_zfar = zfar;
    engine::Mat4 p;
    mat4_perspective(&p, f32(*fov), aspect, znear, zfar);
    const f32 ox = g->_090, oy = g->_094;
    for (int i = 0; i < 4; ++i) {
        const f32 w = p.m[i * 4 + 3];
        p.m[i * 4 + 0] = f32(p.m[i * 4 + 0]) + ox * w;
        p.m[i * 4 + 1] = f32(p.m[i * 4 + 1]) + oy * w;
    }
    gfx_set_matrix(g, p.m);
}

namespace {

// the general 4x4 inverse by cofactors (2x2 minors of rows 0-1 and 2-3; inlined in 0x1f97e4). A singular
// matrix is left as it is.
void mat4_inverse(engine::Mat4* out, const engine::Mat4* in) {
    f32 a[16];
    for (int i = 0; i < 16; ++i) a[i] = in->m[i];
    const f32 s0 = a[0] * a[5] - a[4] * a[1], s1 = a[0] * a[6] - a[4] * a[2], s2 = a[0] * a[7] - a[4] * a[3];
    const f32 s3 = a[1] * a[6] - a[5] * a[2], s4 = a[1] * a[7] - a[5] * a[3], s5 = a[2] * a[7] - a[6] * a[3];
    const f32 c0 = a[8] * a[13] - a[12] * a[9], c1 = a[8] * a[14] - a[12] * a[10];
    const f32 c2 = a[8] * a[15] - a[12] * a[11], c3 = a[9] * a[14] - a[13] * a[10];
    const f32 c4 = a[9] * a[15] - a[13] * a[11], c5 = a[10] * a[15] - a[14] * a[11];
    const f32 det = s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
    if (det == 0.0f) {
        *out = *in;
        return;
    }
    const f32 r = 1.0f / det;
    const f32 b[16] = {
        a[5] * c5 - a[6] * c4 + a[7] * c3,    -a[1] * c5 + a[2] * c4 - a[3] * c3,
        a[13] * s5 - a[14] * s4 + a[15] * s3, -a[9] * s5 + a[10] * s4 - a[11] * s3,
        -a[4] * c5 + a[6] * c2 - a[7] * c1,   a[0] * c5 - a[2] * c2 + a[3] * c1,
        -a[12] * s5 + a[14] * s2 - a[15] * s1, a[8] * s5 - a[10] * s2 + a[11] * s1,
        a[4] * c4 - a[5] * c2 + a[7] * c0,    -a[0] * c4 + a[1] * c2 - a[3] * c0,
        a[12] * s4 - a[13] * s2 + a[15] * s0, -a[8] * s4 + a[9] * s2 - a[11] * s0,
        -a[4] * c3 + a[5] * c1 - a[6] * c0,   a[0] * c3 - a[1] * c1 + a[2] * c0,
        -a[12] * s3 + a[13] * s1 - a[14] * s0, a[8] * s3 - a[9] * s1 + a[10] * s0,
    };
    for (int i = 0; i < 16; ++i) out->m[i] = r * b[i];
}

engine::Mat4* as_mat4(be<f32>* m) { return reinterpret_cast<engine::Mat4*>(m); }

}  // namespace

// @gow1 001f97e4 @gow2 00152e1c  the camera: matrix_250 is the 4x3 affine transform (rows x, y, z, position) as a 4x4,
// matrix_290 its inverse with z negated (the view matrix, right- to left-handed), matrix_2d0 = matrix_290 *
// matrix_050. (The PS3's expanded arithmetic differs from this only in the sign of zero results.)
void gfx_set_camera(Gfx* g, const be<f32>* affine) {
    engine::Mat4* cam = as_mat4(g->matrix_250);
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 3; ++c) cam->m[r * 4 + c] = affine[r * 3 + c];
        cam->m[r * 4 + 3] = r == 3 ? 1.0f : 0.0f;
    }
    engine::Mat4 inv;
    mat4_inverse(&inv, cam);
    engine::Mat4 flip_z{};
    flip_z.m[0] = 1.0f;
    flip_z.m[5] = 1.0f;
    flip_z.m[10] = -1.0f;
    flip_z.m[15] = 1.0f;
    mat4_mul(as_mat4(g->matrix_290), &inv, &flip_z);
    mat4_mul(as_mat4(g->matrix_2d0), as_mat4(g->matrix_290), as_mat4(g->matrix_050));
}

// @gow1 001f5ee4 @gow2 0014f51c  waits (10 us at a time) until the fragment job queue is empty; returns 10 like 0x1f6230
u32 gfx_wait_fragment_queue(Gfx* g) {
    for (;;) {
        be<u32> size = 0;
        ps3::cellSyncLFQueueSize(reinterpret_cast<ps3::CellSyncLFQueue*>(g->frag_queue.get()), &size);
        if (u32(size) == 0) return 10;
        sys_timer_usleep(10);
    }
}

// @gow1 001f48bc @gow2 0014def4
void gfx_set_154(Gfx* g, u32 a, u32 b, u32 c) {
    g->_15c = c;
    g->_154 = a;
    g->_158 = b;
}

// @gow1 001f4908 @gow2 0014df40  the two bytes of a 16-bit value swapped
u32 swap16(u32 v) { return ((v << 8) & 0xff00) | ((v & 0xffff) >> 8); }

// @gow1 001f4984 @gow2 0014dfbc  a fresh label index
u32 gfx_take_label(Gfx* g) {
    const u32 l = g->next_label;
    g->next_label = l + 1;
    return l;
}

// @gow1 001f499c @gow2 0014dfd4  the display buffer being drawn
Texture* gfx_current_display(Gfx* g) { return g->display[u32(g->display_index)].get(); }

// @gow1 001f60dc @gow2 0014f714  the display buffer drawn before the current one
Texture* gfx_previous_display(Gfx* g) { return g->display[(u32(g->display_index) + 2) % 3].get(); }

// @gow1 001f49b8 @gow2 0014dff0  linear fog from 'start' to 'end' (mode: CELL_GCM_FOG_MODE_* from 0x478f54, the words
// after the primitive table), its colour kept at +0x240
void gfx_set_fog(Gfx* g, s32 mode, f32 start, f32 end, const be<f32>* color) {
    const f32 inv = 1.0f / (end - start);
    for (u32 i = 0; i < 4; ++i) g->clear_color[i] = color[i];
    cellGcmSetFogMode(gCellGcmCurrentContext.get(), u32((&g_primitive_gcm[5])[mode]));
    cellGcmSetFogParams(gCellGcmCurrentContext.get(), std::fma(end, inv, 1.0f), -inv);
}

// @gow1 001f4a60 @gow2 0014e098  the CPU waits until the RSX back end passes a new label value; returns the sleep argument
u32 gfx_wait_back_end(Gfx* g) {
    const u8 index = u8(u32(g->_234));
    cellGcmSetWriteBackEndLabel(gCellGcmCurrentContext.get(), index, g->_238);
    cellGcmFlush(gCellGcmCurrentContext.get());
    while (u32(*cellGcmGetLabelAddress(index)) != u32(g->_238)) sys_timer_usleep(0x1e);
    g->_238 = u32(g->_238) + 1;
    return 0x1e;
}

// @gow1 001f7650 @gow2 00150c88  the frame flipped, then wait for the RSX back end
u32 gfx_flip_and_wait(Gfx* g) {
    gfx_flip(g);
    return gfx_wait_back_end(g);
}

// @gow1 001f4bb8 @gow2 0014e1f0  a JUMP to its own word written into the command buffer (to be patched later); returns
// the word's address
be<u32>* gfx_put_jump_hole() {
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    cellGcmReserveMethodSize(ctx, 1);
    be<u32>* at = gCellGcmCurrentContext->current.get();
    be<u32> offset;
    cellGcmAddressToOffset(at, &offset);
    cellGcmSetJumpCommandUnsafe(gCellGcmCurrentContext.get(), offset);
    return at;
}

// @gow1 001f4cd8 @gow2 0014e310  a heap's statistics by location (0 local, 1 main; others: nothing)
void gfx_heap_stats(Gfx* g, u32 location, GcmHeapStats* s) {
    if (location == 0) gcm_heap_stats(g->local_heap.get(), s);
    else if (location == 1) gcm_heap_stats(g->main_heap.get(), s);
}

// @gow1 001f6988 @gow2 0014ffc0  a black frame: default states, no targets bound, the screen cleared, flipped
void gfx_flip_black(Gfx* g) {
    gfx_frame_state(g);
    RenderTargets t;
    for (auto& c : t.color) c = nullptr;
    t.depth = nullptr;
    t.zmin = 0.0f;
    t.zmax = 1.0f;
    t.viewport_mode = 1;
    t.scissor_inset = 0;
    gfx_set_targets(g, &t);
    cellGcmSetClearColor(gCellGcmCurrentContext.get(), 0xff000000u);
    cellGcmSetClearSurface(gCellGcmCurrentContext.get(), 0xf0);
    gfx_flip(g);
}

// @gow1 001f737c @gow2 001509b4  @gow1 001f7430 @gow2 00150a68  4 MB of local memory (the last 0x200 bytes the report area) and a fresh label
void gfx_report_construct(GfxReport* r) {
    GcmHeapBlock* block = gfx_vram_alloc(g_gfx.get(), 0x400000, 0x80, 0, -1);
    r->block = block;
    Gfx* gfx = g_gfx.get();
    const u32 label = gfx->next_label;
    gfx->next_label = label + 1;
    r->report_area = block->address.get() + 0x400000 - 0x200;
    r->label_index = label;
    be<u32>* label_addr = cellGcmGetLabelAddress(u8(label));
    r->label = label_addr;
    r->label_value = u32(*label_addr);
    cellGcmAddressToOffset(r->block->address.get(), &r->offset);
}

// @gow1 001f7ae8 @gow2 00151120  @gow1 001f7ba8 @gow2 001511e0  the block freed in 3 frames by its heap (its offset is looked up, unused)
void gfx_report_destruct(GfxReport* r) {
    Gfx* owner = g_gfx.get();
    GcmHeapBlock* b = r->block.get();
    be<u32> offset;
    cellGcmAddressToOffset(b->address.get(), &offset);
    if (u32(b->location) == 0) gcm_heap_free_deferred(owner->local_heap.get(), b, 3);
    else if (u32(b->location) == 1) gcm_heap_free_deferred(owner->main_heap.get(), b, 3);
}

}  // namespace gowc::render
