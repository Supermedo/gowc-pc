// SuperMedo God of War Collection PC - decompiled GOW1: bitmap fonts (see font.h).
#include "gow1/render/font.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "gow1/assets/asset_manager.h"
#include "gow1/core/crc32.h"
#include "gow1/core/int_format.h"
#include "gow1/core/reader.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/shader_path.h"
#include "sdk/gcm_inline.h"
#include "gow1/mem/heap.h"
#include "gow1/render/gfx.h"
#include "gow1/render/model_shader.h"

// not decompiled yet
extern "C" {
// the default shader's path, its parameter hashes (+0x20 g_ColorTexture, +0x24 g_Color, set by the static
// initializer in shader_hashes.cpp) and the path's construction guard (+0x28)
extern gowc::u8 g_007d9470[0x2c];
extern gowc::u8 g_007d94a0[0x2c];   // Movie.fx path + hashes + construction guard (+0x28)

extern gowc::u8 g_007d94d0[0x24000];   // the font's immediate vertex scratch
}

namespace gowc::render {

extern const ShaderVt g_font_shader_vt;
extern const ShaderVt g_movie_shader_vt;
void movie_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode, ConstWriter* w);
void movie_shader_bind(Shader* self, u32 entry);
void font_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode, ConstWriter* w);
void font_destruct(Font* f);
void font_destroy(Font* f);

namespace {

// @gow1 003c3f58
void font_shader_begin_pass(Shader*, s32, const DrawEntry*) {}
// @gow1 003c3f5c
void font_shader_end_pass(Shader*, s32, const DrawEntry*) {}

}  // namespace

// @gow1 0021484c @gow2 00167d6c  @gow1 0021447c @gow2 0016799c
void font_shader_destruct(Shader* self) {
    auto* s = static_cast<FontShader*>(self);
    s->vt = &g_font_shader_vt;
    if (s->has_7c) s->has_7c = 0;
    destruct(static_cast<Shader*>(s));
}

namespace {

// @gow1 002147ec @gow2 00167d0c
void font_shader_destroy(Shader* self) {
    font_shader_destruct(self);
    mem::free_checked(self);
}

}  // namespace

const ShaderVt g_font_shader_vt = {   // @gow1 004d8128 @gow2 00513020
    font_shader_destruct, font_shader_destroy, shader_write_no_parameters, font_shader_set_constants,
    shader_slot_10_nothing, shader_begin_draw,
    shader_end_draw, GOWC_SHADER_CAN_BATCH(shader_never_batch) font_shader_bind, font_shader_begin_pass, font_shader_end_pass, shader_draw, shader_value_passthrough,
};

const FontVt g_font_vt = {font_destruct, font_destroy};   // @gow1 004d81e8 @gow2 00513090

namespace {

// @gow1 003c3f68
void movie_shader_begin_pass(Shader*, s32, const DrawEntry*) {}
// @gow1 003c3f6c
void movie_shader_end_pass(Shader*, s32, const DrawEntry*) {}

// @gow1 002153ec @gow2 00320194  @gow1 0021500c @gow2 0031fdb4
void movie_shader_destruct(Shader* self) {
    auto* s = static_cast<FontShader*>(self);
    s->vt = &g_movie_shader_vt;
    if (s->has_7c) s->has_7c = 0;
    destruct(static_cast<Shader*>(s));
}

// @gow1 0021538c @gow2 00320134
void movie_shader_destroy(Shader* self) {
    movie_shader_destruct(self);
    mem::free_checked(self);
}

}  // namespace

const ShaderVt g_movie_shader_vt = {   // @gow1 004d8160 @gow2 00518470
    movie_shader_destruct, movie_shader_destroy, shader_write_no_parameters, movie_shader_set_constants,
    shader_slot_10_nothing, shader_begin_draw, shader_end_draw, GOWC_SHADER_CAN_BATCH(shader_never_batch) movie_shader_bind, movie_shader_begin_pass,
    movie_shader_end_pass, shader_draw, shader_value_passthrough,
};

// @gow1 0020e6ec @gow2 0016416c  the shader's vertex attribute map: one stream per attribute (a nibble each) and the
// attributes its program reads
void shader_set_vertex_map(Shader* s, u64 streams, u16 attributes) {
    const be<u64> st = streams;
    const be<u16> at = attributes;
    const be<u16> pad = 0;   // (the PS3 copies two bytes of stack garbage here)
    std::memcpy(s->vertex_map, &st, 8);
    std::memcpy(s->vertex_map + 8, &at, 2);
    std::memcpy(s->vertex_map + 10, &pad, 2);
}

// @gow1 0020e1b0 @gow2 0016400c  the technique of 'path' built with 'defines' becomes the output state's current one
void output_state_use(u8* state, ShaderPath* path, const char* defines) {
    const u32 hash = crc::crc32_name_table(defines);
    CompiledTechnique* t = shader_cache_get(state, path, hash, defines);
    *reinterpret_cast<be<u32>*>(state + 0x10) = addr_of(t);
}

// @gow1 0020f780 @gow2 00165200
void shader_use_technique(Shader*, ShaderPath* path, const char* defines) {
    output_state_use(reinterpret_cast<u8*>(g_gfx->_0bc.get()), path, defines);
}

namespace {

// one inlined libgcm method: when the words do not fit and the callback fails, it is not written
void method_or_skip(CellGcmContextData* ctx, u32 method, u32 value) {
    if (ctx->end.get() < ctx->current.get() + 2 && ctx->callback(ctx, 2) != 0) return;
    gcm::method1_unsafe(ctx, method, value);
}

// blending on with {source, destination} factors (one reservation of 5 words, its result not checked)
void blend_on(CellGcmContextData* ctx, u16 sfactor, u16 dfactor) {
    if (ctx->end.get() < ctx->current.get() + 5) ctx->callback(ctx, 5);
    cellGcmSetBlendEnableUnsafe(ctx, 1);
    cellGcmSetBlendFuncUnsafe(ctx, sfactor, dfactor, sfactor, dfactor);
}

}  // namespace

// @gow1 00214a40 @gow2 00167f60  (slot 0x1c) the render states of the blend mode, and the Default.fx technique for the
// shader's options
void font_shader_bind(Shader* self, u32 /*entry*/) {
    auto* s = static_cast<FontShader*>(self);
    auto* path = reinterpret_cast<ShaderPath*>(g_007d9470);
    u8& guard = g_007d9470[0x28];
    if (!guard) {
        shader_path_construct(path, "$/enginesupport/shaders/Default.fx");
        guard = 1;
        // (its destructor 0x214428 is registered with atexit: not needed by the port)
    }
    shader_set_vertex_map(s, u64(5) << 32, 0x101);   // attribute 0 <- positions, attribute 8 <- texcoord 0
    // blend modes: 0 opaque, 1 alpha, 2 additive, 3 premultiplied alpha (others: the states stay)
    constexpr u16 kOne = 1, kSrcAlpha = 0x302, kOneMinusSrcAlpha = 0x303;
    const s32 mode = s32(u32(s->_94));
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    switch (mode) {
    case 0:
        method_or_skip(ctx, CELL_GCM_NV4097_SET_BLEND_ENABLE, 0);
        method_or_skip(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_DEPTH_MASK, 1);
        break;
    case 1:
        blend_on(ctx, kSrcAlpha, kOneMinusSrcAlpha);
        method_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
        break;
    case 2:
        blend_on(ctx, kOne, kOne);
        method_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
        break;
    case 3:
        blend_on(ctx, kOne, kOneMinusSrcAlpha);
        method_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
        break;
    default:
        break;
    }
    method_or_skip(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, s->_98);
    // CONSTCOLOR: the optional constant colour is set (the PS3 tests a function descriptor's address: 1)
    const char* defines = core::int_format("TEXTURE=%d;CONSTCOLOR=%d;HASCOLOR=%d;TRANSFORM=%d", s->texture ? 1 : 0,
                                           s->has_7c ? 1 : 0, s->has_90, s->_99);
    shader_use_technique(s, path, defines);
}

// @gow1 002155f0 @gow2 00320398  (slot 0x1c) Movie.fx: the same blend modes as the font shader, plus IS448
void movie_shader_bind(Shader* self, u32 /*entry*/) {
    auto* s = static_cast<FontShader*>(self);
    auto* path = reinterpret_cast<ShaderPath*>(g_007d94a0);
    u8& guard = g_007d94a0[0x28];
    if (!guard) {
        shader_path_construct(path, "$/enginesupport/shaders/Movie.fx");
        guard = 1;
    }
    shader_set_vertex_map(s, u64(5) << 32, 0x101);
    constexpr u16 kOne = 1, kSrcAlpha = 0x302, kOneMinusSrcAlpha = 0x303;
    const s32 mode = s32(u32(s->_94));
    CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    switch (mode) {
    case 0:
        method_or_skip(ctx, CELL_GCM_NV4097_SET_BLEND_ENABLE, 0);
        method_or_skip(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_DEPTH_MASK, 1);
        break;
    case 1:
        blend_on(ctx, kSrcAlpha, kOneMinusSrcAlpha);
        method_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
        break;
    case 2:
        blend_on(ctx, kOne, kOne);
        method_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
        break;
    case 3:
        blend_on(ctx, kOne, kOneMinusSrcAlpha);
        method_or_skip(ctx, CELL_GCM_NV4097_SET_DEPTH_MASK, 0);
        break;
    default:
        break;
    }
    method_or_skip(gCellGcmCurrentContext.get(), CELL_GCM_NV4097_SET_DEPTH_TEST_ENABLE, s->_98);
    const char* defines =
        core::int_format("TEXTURE=%d;CONSTCOLOR=%d;HASCOLOR=%d;TRANSFORM=%d;IS448=%d", s->texture ? 1 : 0,
                         s->has_7c ? 1 : 0, s->has_90, s->_99, s->_91[0]);
    shader_use_technique(s, path, defines);
}

namespace {

// the texture (clamped) and the colour (white unless set; squared in the linear mode 1) under the shader's
// {g_ColorTexture, g_Color} hashes, then the base class's records
void textured_set_constants(Shader* self, const be<u32>* hashes, s32 pass, const DrawEntry* item, u32 kind,
                            u32 mode, ConstWriter* w) {
    auto* s = static_cast<FontShader*>(self);
    auto* texture = reinterpret_cast<Texture*>(s->texture.get());
    if (!texture) texture = gfx_fallback_texture(g_gfx);
    const_writer_put_texture(w, hashes[0], texture, 1, 1, 0);   // g_ColorTexture
    f32 r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    // (the PS3 also tests the address of the colour optional's is_initialized descriptor, never null)
    if (s->has_7c) {
        r = s->color[0];
        g = s->color[1];
        b = s->color[2];
        a = s->color[3];
    }
    if (mode == 1) {
        r = r * r;
        g = g * g;
        b = b * b;
    }
    const be<f32> color[4] = {r, g, b, a};
    const_writer_put16(w, hashes[1], color);   // g_Color
    shader_set_constants(self, pass, item, kind, mode, w);
}

}  // namespace

// @gow1 0021467c @gow2 00167b9c  (slot 0x0c) the font shader's records (hashes at g_007d9470 +0x20)
void font_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode, ConstWriter* w) {
    textured_set_constants(self, reinterpret_cast<const be<u32>*>(g_007d9470 + 0x20), pass, item, kind, mode, w);
}

// @gow1 0021521c @gow2 0031ffc4  (slot 0x0c) the movie shader's records (hashes at g_007d94a0 +0x20)
void movie_shader_set_constants(Shader* self, s32 pass, const DrawEntry* item, u32 kind, u32 mode, ConstWriter* w) {
    textured_set_constants(self, reinterpret_cast<const be<u32>*>(g_007d94a0 + 0x20), pass, item, kind, mode, w);
}

// @gow1 002145ec @gow2 00167b0c  @gow1 00214634 @gow2 00167b54  the font shader's hashes; @gow1 0021518c @gow2 0031ff34  @gow1 002151d4 @gow2 0031ff7c  the movie shader's
// (the same two names)
void textured_shader_hashes_construct(be<u32>* out) {
    out[0] = crc::crc32_name("g_ColorTexture");
    out[1] = crc::crc32_name("g_Color");
}

// @gow1 003c3f60 @gow2 003ce088  the colour optional's is_initialized (only its descriptor's address is tested)
bool optional_is_initialized(const u8* optional) { return *optional != 0; }

// The function-local static shader paths' destructors (registered with atexit; the port never runs them):
// @gow1 002138e0  GOWShader.fx (g_007d7298 +8)  @gow1 00213934 @gow2 0017ff00  FlashUI.fx (+0x2060)
// @gow1 00214428 @gow2 00167948  Default.fx (g_007d9470)       @gow1 00214fb8 @gow2 0031fd60  Movie.fx (g_007d94a0)
// @gow1 00200594 @gow2 00182e34  blur particle path (g_00812038)  @gow2 0017ea9c  (g_006b6490 +4)  @gow1 002011b4 @gow2 00183a54  particle path (g_00812058)
// and the render passes' effects in the renderer state (render_passes.cpp pass_path, R = g_renderer_state +
// 0x30000): @gow1 001553ec ShadowVolume.fx (R+0x45a8)  @gow1 00155444 ApplyShadow.fx (R+0x45d0)
// @gow1 0015549c CameraFilter.fx (R+0x47a0)  @gow1 001554f4 FSWarp.fx (R+0x4750)  @gow1 0015554c @gow2 00244fe4 Fade.fx (R+0x4840)
// @gow1 001555a4 Fog.fx (R+0x4778)  @gow1 001555fc Lensflare.fx (R+0x4600)  @gow1 00155654 SkyboxBloom.fx (R+0x4868)
// @gow1 001556ac Blur.fx (R+0x47c8)  @gow1 00155704 Resolve.fx (R+0x4890)  @gow1 00151bd4 Upsample.fx (R+0x47f0)
// @gow1 00151c2c Downsample.fx (R+0x4818)
// GOW2's other copies (the path's R offset, +0x30000): @gow2 0024458c (R+0x47a8) @gow2 002445e4 (R+0x47f8)
// @gow2 00244f34 (R+0x4590) @gow2 00244f8c (R+0x45b8) @gow2 0024503c (R+0x4820) @gow2 00245094 (R+0x45e8)
// @gow2 002450ec (R+0x4860) @gow2 00245144 (R+0x4780) @gow2 0024519c (R+0x47d0) @gow2 002451f4 (R+0x4758)
// @gow2 0024524c (R+0x4880)
void static_shader_path_destruct(ShaderPath* path) { game::tidy(&path->path, true); }

// @gow1 00215438 @gow2 003201e0  @gow1 00215058 @gow2 0031fe00  the movie shader: a font shader with its own vtable and the IS448 option
void movie_shader_construct(FontShader* s, u8 is_448) {
    SharedPtr<ShaderEffect> no_effect;
    no_effect.px = nullptr;
    no_effect.pn = nullptr;
    construct(static_cast<Shader*>(s), no_effect);
    if (SharedCount* pn = no_effect.pn) shared_release(pn);
    s->vt = &g_movie_shader_vt;
    s->_99 = 1;
    s->_91[0] = is_448;
    s->_98 = 0;
    s->texture = nullptr;
    s->has_7c = 0;
    s->has_90 = 0;
    s->_94 = 0;
}

// @gow1 00214898 @gow2 00167db8  @gow1 002144c8 @gow2 001679e8
void font_shader_construct(FontShader* s) {
    SharedPtr<ShaderEffect> no_effect;
    no_effect.px = nullptr;
    no_effect.pn = nullptr;
    construct(static_cast<Shader*>(s), no_effect);
    if (SharedCount* pn = no_effect.pn) shared_release(pn);
    s->vt = &g_font_shader_vt;
    s->_99 = 1;
    s->_98 = 0;
    s->texture = nullptr;
    s->has_7c = 0;
    s->has_90 = 0;
    s->_94 = 0;
}

// @gow1 00105044 @gow2 001dfd7c @gow1 0010589c @gow2 001e05d4
void read_string(game::StdString* out, core::Reader* r) {
    u32 length = 0;
    u32 shift = 0;
    for (;;) {
        u8 b;
        core::reader_read(r, &b, 1);
        length |= u32(b & 0x7f) << (shift & 31);
        shift += 7;
        if (!(b & 0x80)) break;
    }
    std::string text(length, ' ');
    for (u32 i = 0; i < length; ++i) core::reader_read(r, &text[i], 1);
    game::construct(out, text.c_str());
}

namespace {

// a count, then the elements (0x3c7c40 for u16, 0x3c7600 for u32; inlined for the first two tables)
// @gow1 003c7c40 @gow2 003d12b0  @gow1 003c7600 @gow2 003d0c70
template <class T>
void read_vector(ps3std::vector<T>* v, core::Reader* r) {
    const u32 count = core::read_be<be<u32>>(r);
    v->reserve(count);
    for (u32 i = 0; i < count; ++i) v->push_back(core::read_be<T>(r));
}

}  // namespace

// @gow1 0021e56c @gow2 0017026c  @gow1 0021dcc4 @gow2 0016f9c4
void font_construct(Font* f, core::Reader* r) {
    f->vt = &g_font_vt;
    f->_04 = core::read_be<be<u32>>(r);
    f->_08 = core::read_be<be<u32>>(r);
    f->_0c = core::read_be<be<f32>>(r);
    f->_10.construct();
    read_vector(&f->_10, r);
    f->_20.construct();
    read_vector(&f->_20, r);
    f->_30.construct();
    read_vector(&f->_30, r);
    f->_40.construct();
    read_vector(&f->_40, r);
    f->_50.construct();
    read_vector(&f->_50, r);
    f->_60.construct();
    read_vector(&f->_60, r);
    f->_70.construct();
    read_vector(&f->_70, r);
    f->_80.construct();
    read_vector(&f->_80, r);
    f->_90.construct();
    read_vector(&f->_90, r);
    f->_a0.construct();
    read_vector(&f->_a0, r);

    // the texture page, by name through the renderer's package loader
    game::StdString name;
    read_string(&name, r);
    assets::PackageLoader* loader = g_gfx->loader.get();
    assets::AssetHandle found;
    loader->vt->find(&found, loader, &name);
    assets::handle_copy(&f->texture, &assets::g_handle_ctxr_vt, found);
    assets::handle_destruct(&found);
    game::destruct(&name);

    auto* shader = static_cast<FontShader*>(mem::alloc(sizeof(FontShader)));
    font_shader_construct(shader);
    f->shader.pn = nullptr;
    f->shader.px = shader;
    f->shader.pn = shared_count_new(shader, &g_shared_count_ptr_vt3);

    assets::AssetEntry* e = f->texture.entry.get();
    if (!f->texture.locked) {
        assets::entry_lock(e);
        f->texture.locked = 1;
    }
    f->texture_width = texture_width(reinterpret_cast<Texture*>(assets::entry_get(e)));
    f->texture_height = texture_height(reinterpret_cast<Texture*>(assets::entry_get(e)));
    shader->_98 = 0;
    shader->_94 = 1;
    shader->texture = assets::entry_get(e);
}

namespace {
template <class T>
void vec_dtor(ps3std::vector<T>* v) {
    if (v->first) mem::free_checked(v->first.get());
    v->construct();
}
}  // namespace

// @gow1 0021d9b8 @gow2 0016f6b8  @gow1 0021ca3c @gow2 0016e73c  shader, the texture handle, then the glyph tables last to first
void font_destruct(Font* f) {
    f->vt = &g_font_vt;
    if (SharedCount* pn = f->shader.pn.get()) shared_release(pn);
    f->texture.vt = &assets::g_handle_ctxr_vt;
    assets::handle_destruct(&f->texture);
    vec_dtor(&f->_a0);
    vec_dtor(&f->_90);
    vec_dtor(&f->_80);
    vec_dtor(&f->_70);
    vec_dtor(&f->_60);
    vec_dtor(&f->_50);
    vec_dtor(&f->_40);
    vec_dtor(&f->_30);
    vec_dtor(&f->_20);
    vec_dtor(&f->_10);
}

// @gow1 0021d6a0 @gow2 0016f3a0
void font_destroy(Font* f) {
    font_destruct(f);
    mem::free_checked(f);
}

// @gow1 0021efac @gow2 00170cac
void font_factory(const assets::AssetFactoryParams* p, bep<assets::AssetObject>* result) {
    core::Reader r;
    core::mem_reader_construct(&r, p->data.get(), p->size, 0);
    core::read_be<be<u32>>(&r);   // the header (not checked)
    core::read_be<be<u32>>(&r);
    auto* f = static_cast<Font*>(mem::alloc(sizeof(Font)));
    font_construct(f, &r);
    *result = reinterpret_cast<assets::AssetObject*>(f);
    core::mem_reader_destruct(&r);
}

namespace {

template <class Key>
void lookup_code(const ps3std::vector<Key>& keys, const ps3std::vector<be<u16>>& values, u32 key, be<u16>* out) {
    const Key* first = keys.first.get();
    const Key* last = keys.last.get();
    u32 n = first ? u32(last - first) : 0;
    const Key* it = first;
    while (n) {
        const u32 half = n / 2;
        if (u32(it[half]) < key) {
            it += half + 1;
            n -= half + 1;
        } else {
            n = half;
        }
    }
    if (!first || it == last || u32(*it) != key) {
        *out = 0x3f;
        return;
    }
    *out = values.first.get()[it - first];
}

// one glyph as two triangles (0x18-byte vertices: xyz, packed colour, uv)
struct FontVert {
    be<f32> x, y, z;
    be<u32> color;
    be<f32> u, v;
};

void emit_glyph(FontVert* v, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    v[0] = {x0, y1, 0.0f, color, u0, v1};
    v[1] = {x0, y0, 0.0f, color, u0, v0};
    v[2] = {x1, y1, 0.0f, color, u1, v1};
    v[3] = {x1, y0, 0.0f, color, u1, v0};
    v[4] = {x1, y1, 0.0f, color, u1, v1};
    v[5] = {x0, y0, 0.0f, color, u0, v0};
}

// 3D: the 2D y axis is world Z, Y is 0
void emit_glyph_xz(FontVert* v, f32 x0, f32 z0, f32 x1, f32 z1, f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    v[0] = {x0, 0.0f, z0, color, u0, v1};
    v[1] = {x0, 0.0f, z1, color, u0, v0};
    v[2] = {x1, 0.0f, z0, color, u1, v1};
    v[3] = {x1, 0.0f, z1, color, u1, v0};
    v[4] = {x1, 0.0f, z0, color, u1, v1};
    v[5] = {x0, 0.0f, z1, color, u0, v0};
}

void lock_bind_font_texture(Font* font) {
    assets::AssetHandle* h = &font->texture;
    if (!h->locked) {
        assets::entry_lock(h->entry.get());
        h->locked = 1;
    }
    auto* tex = reinterpret_cast<Texture*>(assets::entry_get(h->entry.get()));
    tex->vt->bind(tex, 0);
}

}  // namespace

// @gow1 0021bbcc @gow2 0016d8cc
u8 font_next_code(Font* font, const char* text, be<u16>* code, be<u32>* advance) {
    const u8 b0 = u8(text[0]);
    if (b0 == 0) return 1;
    if (s8(b0) >= 0) {
        if (b0 == '#') {
            const char* p = text + 1;
            if (u8(*p) == 0) return 1;
            if (u8(*p) != '#') {
                do {
                    ++p;
                } while (u8(*p) != '#' && u8(*p) != 0);
                if (u8(*p) == 0) return 1;
            }
            const s32 n = s32(p - text);
            *advance = u32(n + 1);
            if (n + 1 == 2) {
                *code = 0x23;
                return 0;
            }
            if (u32(n - 3) > 2) {
                *code = 0x3f;
                return 0;
            }
            const u8 cmd = u8(text[1]);
            u16 tag = 0;
            if (cmd == 'w') tag = 0xa100;
            else if (cmd == 'x') tag = 0xa200;
            else if (cmd == 'f') tag = 0xa000;
            else {
                *code = 0x3f;
                return 0;
            }
            char buf[8] = {};
            const u32 digits = u32(*advance) - 3;
            std::strncpy(buf, text + 2, digits);
            buf[digits] = 0;
            *code = u16(s32(std::strtol(buf, nullptr, 10)) + s32(tag));
            return 0;
        }
        *advance = 1;
        *code = font->_30.first.get()[b0];
        return 0;
    }

    u32 avail = 1;
    if (text[1] != 0) {
        avail = 2;
        if (text[2] != 0) avail = 3 + u32(text[3] != 0);
    }
    if (b0 > 0xdf) {
        if (b0 <= 0xef) {
            *advance = 3;
            if (avail <= 2) return 1;
            const u32 key = u32(b0) << 16 | u32(u8(text[1])) << 8 | u32(u8(text[2]));
            lookup_code(font->_70, font->_60, key, code);
            return 0;
        }
        if (b0 <= 0xf4) {
            *advance = 4;
            if (avail <= 3) return 1;
            const u32 key =
                u32(b0) << 24 | u32(u8(text[1])) << 16 | u32(u8(text[2])) << 8 | u32(u8(text[3]));
            lookup_code(font->_90, font->_80, key, code);
            return 0;
        }
        if (b0 != 0xff) return 1;
        *advance = 2;
        if (avail <= 1) return 1;
        const s32 i = (s32(u8(text[1])) - 0x20) >> 2;
        *code = font->_a0.first.get()[i];
        return 0;
    }
    if (b0 > 0xc1) {
        *advance = 2;
        if (avail <= 1) return 1;
        const u32 key = u32(b0) << 8 | u32(u8(text[1]));
        lookup_code(font->_50, font->_40, key, code);
        return 0;
    }
    return 1;
}

// @gow1 0021bb64 @gow2 0016d864  @gow1 0021bb10 @gow2 0016d810
void font_style_init(FontTextStyle* s, s32 scale_pct, u32 line_pct) {
    s->_14 = 0;
    s->font = 0;
    const f32 scale = f32(scale_pct) / 100.0f;
    s->x_scale = 1.0f;
    s->width = scale;
    s->scale = scale;
    s->line = f32(line_pct) / 100.0f;
}

// @gow1 0021c058 @gow2 0016dd58  #f switches font, #w the width scale, #x the x scale; a line counts once it has a glyph
s32 font_measure_text(const char* text, be<f32>* size, bep<Font>* fonts, const FontTextStyle* style) {
    if (!text) return 0;
    const f32 line = style->line;
    f32 x_scale = style->x_scale;
    f32 width = style->width;
    const f32 scale = style->scale;
    u32 font_i = u32(style->font);
    f32 widest = 0.0f;
    f32 cur = 0.0f;
    f32 height = 0.0f;
    bool first = true;
    for (;;) {
        Font* font = fonts[font_i].get();
        be<u16> code = 0;
        be<u32> step = 0;
        if (font_next_code(font, text, &code, &step)) break;
        const u16 c = code;
        const u16 tag = c & 0xff00;
        text += u32(step);
        if (tag == 0xa100) {
            width = scale * (f32(c & 0xff) / 100.0f);
        } else if (tag == 0xa200) {
            x_scale = f32(c & 0xff) / 100.0f;
        } else if (tag == 0xa000) {
            font_i = c & 0xff;
        } else if (c == 0x0a) {
            cur = 0.0f;
            height = std::fma(line, f32(font->_0c), height);   // PPU fmadds
        } else if (c > 0x1f) {
            if (first) height = std::fma(line, f32(font->_0c), height);
            first = false;
            const be<f32>* g = font->_10.first.get() + u32(c) * 4;
            const f32 gw = (f32(g[2]) - f32(g[0])) * f32(u32(font->texture_width)) - f32(u32(font->_08) << 1);
            cur = std::fma(width * gw, x_scale, cur);
            if (!(widest >= cur)) widest = cur;
        }
    }
    size[1] = height;
    size[0] = widest;
    return 1;
}

// @gow1 0021c2f8 @gow2 0016dff8  (no callers)
void font_measure_world(const char* text, be<f32>* out, be<f32>* size, bep<Font>* fonts, u32 flags, s32 scale_pct,
                        u32 line_pct) {
    FontTextStyle style;
    out[1] = 0.0f;
    out[0] = 0.0f;
    size[1] = 0.0f;
    size[0] = 0.0f;
    style._14 = 0;   // the inlined font_style_init
    style.font = 0;
    style.x_scale = 1.0f;
    const f32 scale = f32(scale_pct) / 100.0f;
    style.width = scale;
    style.scale = scale;
    style.line = f32(line_pct) / 100.0f;
    font_measure_text(text, size, fonts, &style);
    if (flags & 1) out[0] = f32(size[0]) / 10.0f * 0.5f;
    if (flags & 2) {
        out[1] = f32(size[1]) / -10.0f * 0.5f;
    } else if (flags & 8) {
        out[1] = f32(size[1]) / 10.0f;
    } else {
        out[1] = 0.0f;
    }
}

// @gow1 0021c460 @gow2 0016e160
s32 font_draw_text(Font* font, f32 x, f32 y, u32 color, const char* text, u32 flags) {
    if (text[0] == 0) return 1;
    be<u32> rgba = color;
    const u32 argb = rgba_to_argb(&rgba);
    font->shader.px->has_90 = 1;
    gfx_set_2d(g_gfx.get());
    Shader* shader = font->shader.px.get();
    shader->vt->slot_1c(shader, 0);
    shader->vt->slot_14(shader);

    auto glyph_width = [&](u16 c) -> f32 {
        const be<f32>* g = font->_10.first.get() + u32(c) * 4;
        return (f32(g[2]) - f32(g[0])) * f32(u32(font->texture_width)) - f32(u32(font->_08) << 1);
    };

    if (flags & 1) {
        f32 width = 0.0f;
        const char* p = text;
        for (;;) {
            be<u16> code = 0;
            be<u32> step = 0;
            if (font_next_code(font, p, &code, &step)) break;
            p += u32(step);
            if ((u16(code) & 0xff00) == 0xa000) break;
            width += glyph_width(code);
        }
        x = (f32(s32(g_gfx->surface_width)) - width) * 0.5f;
    }
    if (flags & 2) y = (f32(s32(g_gfx->surface_height)) - f32(font->_0c)) * 0.5f;
    x -= f32(u32(font->_08));
    const f32 x0 = x;

    auto* verts = reinterpret_cast<FontVert*>(g_007d94d0);
    FontVert* out = verts;
    u32 triangles = 0;
    auto flush = [&]() {
        const u32 n = triangles * 3;
        gfx_draw_arrays(g_gfx.get(), 0, (u64(5) << 32) | 0x2000, 0x109, verts, n);
        out = verts;
        triangles = 0;
    };

    for (;;) {
        be<u16> code = 0;
        be<u32> step = 0;
        if (font_next_code(font, text, &code, &step)) break;
        text += u32(step);
        const u16 c = code;
        if ((c & 0xff00) == 0xa000) break;
        if (c == '\n') {
            y += f32(font->_0c);
            x = x0;
            continue;
        }
        if (c <= 0x1f) continue;
        const be<f32>* g = font->_10.first.get() + u32(c) * 4;
        const f32 u0 = g[0], v0 = g[1], u1 = g[2], v1 = g[3];
        const f32 gw = (u1 - u0) * f32(u32(font->texture_width));
        const f32 gh = (v1 - v0) * f32(u32(font->texture_height));
        if (c != ' ') {
            emit_glyph(out, x, y, x + gw, y + gh, u0, v0, u1, v1, argb);
            out += 6;
            triangles += 2;
            if (triangles * 3 > 0x17fa) flush();
        }
        x += gw - f32(u32(font->_08) << 1);
    }
    if (triangles) flush();
    shader->vt->slot_18(shader);
    return 1;
}

// @gow1 0021cd48 @gow2 0016ea48
void font_draw_scaled(const char* text, const f32* pos, u32, Font** fonts, u32 flags, s32 scale_x_pct,
                     s32 scale_y_pct) {
    constexpr f32 kPx = 10.0f;
    constexpr f32 k100 = 100.0f;
    constexpr u32 kArgb = 0xffffffffu;
    Font* font = fonts[0];
    lock_bind_font_texture(font);
    const f32 scale_x = f32(scale_x_pct) / k100;
    const f32 scale_y = f32(scale_y_pct) / k100;
    const f32 x0 = pos[0] + f32(u32(font->_08)) / kPx;
    f32 x = x0;
    f32 z = pos[1];

    std::vector<u16> codes(std::strlen(text) + 1);
    u16* out = codes.data();
    u32 font_off = 0;
    const char* p = text;
    for (;;) {
        be<u16> code = 0;
        be<u32> step = 0;
        if (font_next_code(fonts[font_off / 4], p, &code, &step)) break;
        p += u32(step);
        const u16 c = code;
        if ((c & 0xff00) == 0xa000) font_off = (c & 0xff) << 2;
        if (c <= 0x1f && c != '\n') continue;
        *out++ = c;
    }
    *out = 0;

    std::vector<FontVert> verts(0x17fa + 6);
    FontVert* vout = verts.data();
    u32 triangles = 0;
    auto flush = [&]() {
        gfx_draw_arrays(g_gfx.get(), 0, (u64(5) << 32) | 0x2000, 0x109, verts.data(), triangles * 3);
        vout = verts.data();
        triangles = 0;
    };
    auto switch_font = [&](u32 i) {
        Font* next = fonts[i];
        if (next == font) return;
        if (triangles) flush();
        font = next;
        lock_bind_font_texture(font);
    };

    const bool measure_lines = (flags & 0x14) != 0;
    bool need_measure = measure_lines;
    f32 sy_tag = 1.0f;
    f32 sx = scale_x;
    u32 font_i = 0;
    const u16* cur = codes.data();

    auto glyph_uv = [&](Font* f, u16 c, f32& u0, f32& v0, f32& u1, f32& v1) {
        const be<f32>* g = f->_10.first.get() + u32(c) * 4;
        u0 = g[0];
        v0 = g[1];
        u1 = g[2];
        v1 = g[3];
    };

    for (;;) {
        u16 c = *cur;
        if (c == 0) break;
        if (need_measure) {
            need_measure = false;
            f32 width = 0.0f;
            f32 m_sx = scale_x;
            f32 m_sy = 1.0f;
            u32 m_i = font_i;
            for (const u16* q = cur; *q && *q != '\n'; ++q) {
                const u16 t = *q;
                const u16 tag = t & 0xff00;
                if (tag == 0xa100) {
                    m_sx = scale_x * (f32(t & 0xff) / k100);
                    continue;
                }
                if (tag == 0xa200) {
                    m_sy = f32(t & 0xff) / k100;
                    continue;
                }
                if (tag == 0xa000) {
                    m_i = t & 0xff;
                    continue;
                }
                Font* mf = fonts[m_i];
                if (flags & 0x20) {
                    width += f32(mf->_0c) / kPx * m_sx;
                } else {
                    f32 u0, v0, u1, v1;
                    glyph_uv(mf, t, u0, v0, u1, v1);
                    const f32 gw = (u1 - u0) * f32(u32(mf->texture_width)) / kPx * m_sx;
                    const f32 pad = f32(u32(mf->_08) << 1) / -kPx;
                    width += (gw + pad) * m_sy;
                }
            }
            if (flags & 0x10) x = (x - (128.0f - width)) * 0.5f;
            else x += width;
        }

        const u16 tag = c & 0xff00;
        if (tag == 0xa100) {
            sx = scale_x * (f32(c & 0xff) / k100);
            switch_font(font_i);
            ++cur;
            continue;
        }
        if (tag == 0xa200) {
            sy_tag = f32(c & 0xff) / k100;
            switch_font(font_i);
            ++cur;
            continue;
        }
        if (tag == 0xa000) {
            font_i = c & 0xff;
            switch_font(font_i);
            ++cur;
            continue;
        }
        if (c == '\n') {
            x = x0;
            z += scale_y * (f32(font->_0c) / -kPx);
            need_measure = measure_lines;
            ++cur;
            continue;
        }
        if (c <= 0x1f) {
            ++cur;
            continue;
        }

        f32 u0, v0, u1, v1;
        glyph_uv(font, c, u0, v0, u1, v1);
        const f32 gw = (u1 - u0) * f32(u32(font->texture_width)) / kPx * sy_tag;
        f32 advance;
        if (flags & 0x20) advance = f32(font->_0c) / kPx * sx;
        else advance = gw * sx - f32(u32(font->_08) << 1) / kPx * sy_tag;
        if (c != ' ') {
            const f32 gh = (v1 - v0) * f32(u32(font->texture_height)) / kPx;
            const s16 bearing = s16(font->_20.first.get()[c]);
            const f32 z_base = z + (f32(font->_0c) / kPx - gh) * 0.5f - f32(bearing) / kPx;
            emit_glyph_xz(vout, x, z_base, x - gw, z_base + gh, u0, v0, u1, v1, kArgb);
            vout += 6;
            triangles += 2;
            if (triangles * 3 > 0x17fa) {
                x -= advance;
                flush();
                ++cur;
                continue;
            }
        }
        x -= advance;
        ++cur;
    }
    if (triangles) flush();
}

}  // namespace gowc::render
