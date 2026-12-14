// SuperMedo God of War Collection PC - decompiled GOW1: views and draw lists (see draw_list.h), and the
// draw context's full-screen quad.
#include "gow1/render/draw_list.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_set>

#include "gow1/engine/stopwatch.h"
#include "gow1/mem/heap.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "gow1/render/shader.h"
#include "gow1/render/view.h"
#include "platform/rsx/gcm_state.h"
#include "sdk/ps3_api.h"

extern "C" {
extern gowc::u8 g_006d3158[];    // the renderer's "none" handle
extern gowc::u8 g_00562688[];    // the 3x4 identity
}

namespace gowc::render {

namespace {

u32 none_handle() { return *reinterpret_cast<be<u32>*>(g_006d3158); }

extern const SceneViewVt g_view_vt;

// @gow1 001ffe10 @gow2 00159508
void view_destroy(SceneView* v) {
    v->vt = &g_view_vt;
    mem::free_checked(v);
}

const SceneViewVt g_view_vt = {view_destruct, view_destroy};   // @gow1 004d7e18 @gow2 00512e80

std::unordered_set<u32> g_uw_crop_nodes;
std::unordered_set<u32> g_uw_uncropped_insts;
u16 g_uw_pass_scissor[4] = {0, 0, 0xfff, 0xfff};

}  // namespace

void uw_crop_clear() {
    g_uw_crop_nodes.clear();
    g_uw_uncropped_insts.clear();
}

void uw_crop_set_pass_scissor(u16 x, u16 y, u16 w, u16 h) {
    g_uw_pass_scissor[0] = x;
    g_uw_pass_scissor[1] = y;
    g_uw_pass_scissor[2] = w;
    g_uw_pass_scissor[3] = h;
}

void uw_crop_mark(u32 node_addr) {
    if (!node_addr) return;
    if (rsx::hud_is_cropped()) g_uw_crop_nodes.insert(node_addr);
}

bool uw_crop_marked(u32 node_addr) {
    return !g_uw_crop_nodes.empty() && g_uw_crop_nodes.count(node_addr) != 0;
}

void uw_uncropped_inst_mark(u32 inst_addr) {
    if (!inst_addr) return;
    if (rsx::hud_anchor_enabled()) g_uw_uncropped_insts.insert(inst_addr);
}

bool uw_uncropped_inst_marked(u32 inst_addr) {
    return !g_uw_uncropped_insts.empty() && g_uw_uncropped_insts.count(inst_addr) != 0;
}

void uw_crop_apply(bool crop) {
    ps3::CellGcmContextData* ctx = gCellGcmCurrentContext.get();
    if (!ctx) return;
    const s32 px = g_uw_pass_scissor[0];
    const s32 py = g_uw_pass_scissor[1];
    const s32 pw = g_uw_pass_scissor[2];
    const s32 ph = g_uw_pass_scissor[3];
    if (crop) {
        const f32 sx = rsx::game_hud_scale_x();
        if (sx < 1.0f - 1e-3f && g_gfx) {
            const s32 sw = s32(g_gfx->surface_width);
            const s32 sh = s32(g_gfx->surface_height);
            if (sw > 0 && sh > 0) {
                const s32 cw = std::clamp(s32(std::lround(f32(sw) * sx)), 1, sw);
                const s32 cx = (sw - cw) / 2;
                // Intersect the centred HUD box with the active pass scissor so inset scissors are preserved.
                const s32 x0 = std::max(cx, px);
                const s32 y0 = std::max(0, py);
                const s32 x1 = std::min(cx + cw, px + pw);
                const s32 y1 = std::min(sh, py + ph);
                ::cellGcmSetScissor(ctx, u16(std::max(0, x0)), u16(std::max(0, y0)),
                                    u16(std::max(0, x1 - x0)), u16(std::max(0, y1 - y0)));
                return;
            }
        }
    }
    ::cellGcmSetScissor(ctx, u16(px), u16(py), u16(pw), u16(ph));
}

// draw_with_shader's list (a function-local static: its guard, then the list)
u8 g_draw_list_guard;    // @gow1 00713170
DrawList g_draw_list;    // @gow1 00713178

// (named scene_view_construct so the name differs from view.cpp's View constructor, which GOW2 has as its own
// version; draw_list.h keeps view_construct(SceneView*) as an inline alias --)
// @gow1 001fff5c @gow2 00159550 @gow2 00159654  @gow1 001ffe58
void scene_view_construct(SceneView* v) {
    v->vt = &g_view_vt;
    v->targets.zmin = 0.0f;
    v->targets.zmax = 1.0f;
    std::memcpy(v->camera, g_00562688, 0x30);
    v->targets.depth = nullptr;
    v->targets.viewport_mode = 1;
    v->targets.scissor_inset = 0;
    for (auto& c : v->targets.color) c = nullptr;
    for (int i = 0; i < 16; ++i) v->projection[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    v->aspect = 1.33f;
    v->fov = 0.785398185f;
    v->znear = 1.0f;
    v->zfar = 10000.0f;
}

// @gow1 001ffe40 @gow2 00159538  @gow1 001ffe4c @gow2 00159544
void view_destruct(SceneView* v) {
    v->vt = &g_view_vt;
}

// @gow1 001fcab4 @gow2 001560ec  the debug ground grid's switch, extent and colours (no callers)
void draw_context_set_grid(DrawContext* c, u8 show, u32 extent, const be<u32>* dark, const be<u32>* mid,
                           const be<u32>* white) {
    c->show_grid = show;
    c->color_dark = u32(*dark);
    c->grid_extent = extent;
    c->color_mid = u32(*mid);
    c->color_white = u32(*white);
}

// @gow1 001fca94 @gow2 001560cc  the draw list's order
static bool entry_before(const DrawEntry& a, const DrawEntry& b) {
    return u64(a.key) < u64(b.key);
}

// @gow1 001fe668 @gow2 00157d98
// @gow1-inline 003b3de0 @gow2 003bef90 @gow1-inline 003b2dd0 @gow2-inline 003bdf80 @gow1-inline 003af7a0 @gow2-inline 003ba950 (std::stable_sort's merge sort, buffered merge sort and merge)
void draw_list_build(DrawContext* c, const DrawEntry* entries, s32 count, DrawList* list) {
    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    list->count = 0;
    if (count > 0) {
        for (s32 i = 0; i < count; ++i) {
            const DrawEntry& e = entries[i];
            const u64 key = e.key;
            const u32 n = u32(list->count) + 1;
            list->count = n;
            DrawEntry& out = list->entries[n - 1];
            out.key = key;
            out._08 = u32(e._08);
            out.node = e.node.get();
            auto* material = static_cast<Shader*>(e.node->material.get());
            if (material)
                out.key = key | material->vt->slot_2c(material, addr_of(&e), u64(2 * i + 1));
        }
        DrawEntry* first = list->entries;
        DrawEntry* last = list->entries + u32(list->count);
        if (first != last) {
            // std::stable_sort: a temporary buffer as large as it can get (halving on failure), then the
            // merge sort (insertion sort below 33 entries); the result of a stable sort is unique
            const s32 n = s32(last - first);
            void* buffer = nullptr;
            for (s32 cap = n; cap > 0; cap /= 2) {
                buffer = mem::alloc(u32(cap) * 0x10);
                if (buffer) break;
            }
            std::stable_sort(first, last, entry_before);
            if (buffer) mem::free_checked(buffer);
        }
    }
    c->sort_time = f32(c->sort_time) + engine::stopwatch_elapsed(&sw);
}

// @gow1 001fec84 @gow2 00158380
void draw_view(DrawContext* c, SceneView* v, const DrawEntry* entries, s32 count, DrawList* list) {
    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    c->view = v;
    gfx_set_camera(g_gfx, v->camera);
    if (!v->use_projection) {
        be<f32> fov;
        fov = f32(v->fov);
        gfx_set_perspective(g_gfx, &fov, v->aspect, v->znear, v->zfar);
    } else {
        gfx_set_matrix(g_gfx, v->projection);
    }
    draw_list_build(c, entries, count, list);
    c->view = nullptr;
    c->view_time = f32(c->view_time) + engine::stopwatch_elapsed(&sw);
}

#if GOWC_GAME == 1   // GOW2 has its own (src/gow2/render/shader_batch.cpp, batched)
// @gow1 001fd404  @gow1 001fd7e8 @gow2 00156f34
void draw_entries(DrawContext* c, DrawEntry* entries, s32 first, s32 end, u32 flags, Shader* shader) {
    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    bool cropped = false;
    for (DrawEntry* e = entries + first; e < entries + end; ++e) {
        const bool want = uw_crop_marked(addr_of(e->node.get()));
        if (want != cropped) {
            uw_crop_apply(want);
            cropped = want;
        }
        Shader* s = shader ? shader : static_cast<Shader*>(e->node->material.get());
        c->draws = u32(c->draws) + 1;
        s->vt->slot_1c(s, addr_of(e));
        s->vt->draw(s, e, 1);
    }
    if (cropped) uw_crop_apply(false);
    c->draw_time = f32(c->draw_time) + engine::stopwatch_elapsed(&sw);
    if (!(flags & 4)) return;

    engine::Stopwatch cb;
    engine::stopwatch_construct(&cb);
    for (u32 i = 0; c->callbacks.first && i < c->callbacks.size(); ++i) call_delegate(c->callbacks.first.get()[i]);
    c->callback_time = f32(c->callback_time) + engine::stopwatch_elapsed(&cb);
}
#endif

// @gow1 001fedb4 @gow2 001584b0  a quad over the whole screen in clip space, texture coordinates 0..1 (a triangle strip)
// @gow1 003af340 @gow2 003ba4f0 (vector<u32>::push_back, ps3std::vector)  @gow1-inline 003b1390 @gow2 003bc540 (vector<MeshStream>::_Insert_n)
void draw_context_make_quad(DrawContext* c) {
    if (u32(c->quad) != none_handle()) return;

    be<f32> tex[8];
    be<f32> pos[12];
    const f32 kPos[12] = {-1, 1, 0, 1, 1, 0, -1, -1, 0, 1, -1, 0};
    const f32 kTex[8] = {0, 0, 1, 0, 0, 1, 1, 1};
    for (int i = 0; i < 12; ++i) pos[i] = kPos[i];
    for (int i = 0; i < 8; ++i) tex[i] = kTex[i];
    VertexAttributes* attrs = vertex_attributes_create(2);
    vertex_attributes_add(attrs, fourcc('P', 'O', 'S', '0'), 1, 0, reinterpret_cast<u8*>(pos), sizeof(pos));
    vertex_attributes_add(attrs, fourcc('T', 'E', 'X', '0'), 0, 0, reinterpret_cast<u8*>(tex), sizeof(tex));

    ps3std::vector<be<u32>> indices;
    indices.construct();
    indices.reserve(4);
    for (u32 i = 0; i < 4; ++i) {
        be<u32> v;
        v = i;
        indices.push_back(v);
    }
    // the mesh gets a copy of the index list
    ps3std::vector<be<u32>> index_copy;
    index_copy.construct();
    if (indices.first) {
        const u32 n = indices.size();
        if (n != 0) {
            if (n > 0x3fffffff) ps3std::throw_length_error("vector<T> too long");
            index_copy.reserve(n);
            for (u32 i = 0; i < n; ++i) index_copy.push_back(indices.first.get()[i]);
        }
    }

    // one draw range: the strip of 4 indices
    ps3std::vector<MeshStream> streams;
    streams.construct();
    {
        ps3std::vector<be<u32>> no_bones;
        no_bones.construct();
        alignas(8) u8 raw[sizeof(MeshStream)];
        auto* s = reinterpret_cast<MeshStream*>(raw);
        mesh_stream_construct(s, bounds_infinite(), -1, 1, 0, 4, 0, 4, &no_bones);
        streams.push_back(*s);
        s->~MeshStream();
        if (no_bones.first) mem::free_checked(no_bones.first.get());
    }

    ps3std::vector<SharedPtr<void>> materials;
    materials.construct();
    auto* mesh = static_cast<Mesh*>(mem::alloc(sizeof(Mesh)));
    mesh_construct(mesh, attrs, &index_copy, &streams, &materials, 0, 0);
    auto* entry = static_cast<assets::AssetEntry*>(mem::alloc(sizeof(assets::AssetEntry)));
    assets::entry_construct(entry, reinterpret_cast<assets::AssetObject*>(mesh));
    assets::AssetHandle handle;
    handle.vt = &assets::g_handle_base_vt;
    handle.locked = 0;
    handle.entry = entry;
    entry->refs = s32(entry->refs) + 1;
    handle.vt = &g_handle_mesh_vt;
    // (the materials vector is empty: nothing to release)
    if (materials.first) mem::free_checked(materials.first.get());

    DrawContext* ctx = g_draw_context.get();
    if (!handle.locked) {
        assets::entry_lock(handle.entry.get());
        handle.locked = 1;
    }
    auto* object = reinterpret_cast<Mesh*>(assets::entry_get(handle.entry.get()));
    c->quad = mesh_node_create(ctx, &handle, object);
    if (attrs) {
        vertex_attributes_free_data(attrs);
        vertex_attributes_destroy(attrs);
    }
    assets::handle_destruct(&handle);

    for (MeshStream* s = streams.first.get(); s && s != streams.last.get(); ++s) s->~MeshStream();
    if (streams.first) mem::free_checked(streams.first.get());
    streams.construct();
    if (index_copy.first) mem::free_checked(index_copy.first.get());
    if (indices.first) mem::free_checked(indices.first.get());
}

// @gow1 001ff798 @gow2 00158e90  the full-screen quad drawn with 'shader' over the rectangle p0..p1 (clip space, two floats
// each): its transform is the rectangle's scale/offset composed with the quad's (-1, 1) corner, every product
// kept in the order the PS3 forms it (the zero terms included); otherwise as draw_with_shader (no callers)
void draw_rect_with_shader(DrawContext* c, const be<f32>* p0, const be<f32>* p1, Shader* shader) {
    draw_context_make_quad(c);
    RenderNode* quad = nullptr;
    if (u32(c->quad) != none_handle()) {
        HandleSlot* slot = c->slots.begin_ptr() + (u32(c->quad) & 0xffff);
        quad = ptr<RenderNode>(u32(slot->_04));
    }
    constexpr f32 z = 0.0f, one = 1.0f, minus_one = -1.0f;
    const f32 x0 = p0[0], y0 = p0[1];
    const f32 dy = f32(p1[1]) - y0;
    const f32 dx = f32(p1[0]) - x0;
    const f32 oy = (y0 + one) + z;
    const f32 ox = (x0 + minus_one) + z;
    const f32 sy = (dy + z) + z;                    // f8
    const f32 ry = std::fma(dy, z, z) + z;          // f13
    const f32 rx = std::fma(dx, z, z) + z;          // f10
    const f32 sx = (dx + z) + z;                    // f11
    const f32 sy0 = sy * z, ry0 = ry * z, rx0 = rx * z, sx0 = sx * z;
    be<f32> m[12];
    m[0] = (sx + ry0) + z;
    m[1] = (rx + sy0) + z;
    m[2] = (rx + ry0) + z;
    m[3] = (ry + sx0) + z;
    m[4] = (sy + rx0) + z;
    m[5] = (ry + rx0) + z;
    m[6] = (ry0 + sx0) + z;
    m[7] = (sy0 + rx0) + z;
    m[8] = (ry0 + rx0) + one;
    m[9] = ox + (sx + -ry);
    m[10] = oy + (rx - sy);
    m[11] = (rx + -ry) + z;
    quad->vt->set_transform(quad, m);

    SceneView view;
    view_construct(&view);
    view.use_projection = 1;   // as in draw_with_shader (read from the stack unset on the PS3)
    if (!g_draw_list_guard) {
        g_draw_list.count = 0;
        g_draw_list_guard = 1;
    }
    g_draw_list.count = 0;
    DrawEntry entry;
    entry.key = 0;   // the PS3 leaves the key unset
    entry._08 = 0;
    entry.node = quad;
    draw_view(c, &view, &entry, 1, &g_draw_list);

    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    c->view = &view;
    draw_entries(c, g_draw_list.entries, 0, s32(u32(g_draw_list.count)), 0, shader);
    c->view = nullptr;
    c->view_time = f32(c->view_time) + engine::stopwatch_elapsed(&sw);
    view_destruct(&view);
}

// @gow1 001ffa80 @gow2 00159178
void draw_with_shader(DrawContext* c, Shader* shader) {
    draw_context_make_quad(c);
    RenderNode* quad = nullptr;
    if (u32(c->quad) != none_handle()) {
        HandleSlot* slot = c->slots.begin_ptr() + (u32(c->quad) & 0xffff);
        quad = ptr<RenderNode>(u32(slot->_04));
    }
    quad->vt->set_transform(quad, reinterpret_cast<const be<f32>*>(g_00562688));

    SceneView view;
    view_construct(&view);
    // the PS3 reads use_projection from the stack without setting it; the port takes the identity
    // projection (the quad is in clip space and the shaders drawing it do not transform it)
    view.use_projection = 1;
    if (!g_draw_list_guard) {
        g_draw_list.count = 0;
        g_draw_list_guard = 1;
    }
    g_draw_list.count = 0;
    DrawEntry entry;
    entry.key = 0;
    entry._08 = 0;
    entry.node = quad;
    draw_view(c, &view, &entry, 1, &g_draw_list);

    engine::Stopwatch sw;
    engine::stopwatch_construct(&sw);
    c->view = &view;
    draw_entries(c, g_draw_list.entries, 0, s32(u32(g_draw_list.count)), 0, shader);
    c->view = nullptr;
    c->view_time = f32(c->view_time) + engine::stopwatch_elapsed(&sw);
    view_destruct(&view);
}

}  // namespace gowc::render
