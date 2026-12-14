// SuperMedo God of War Collection PC - decompiled GOW2: the Flash shapes queued on the slot lists (flash_display2.cpp
// flash_shape_draw2) drawn when the draw system builds kind 4 (GOW1 src/gow1/engine/flash_draw.cpp flash_slot_draw).
// GOW2 does what GOW1 does with its own layouts: the tint and its "white" flag at R+0x134968 / R+0x134970 of the
// renderer state (GOW1 +0x134960 / +0x134968), the packet handles at R+0x134958, the basic shaders 8 bytes later, a
// 0xd0-byte draw slot (two layers), the shape's mesh index at +4 and its parts at +0; the second slot list's sort keys
// get bits 0x0280000000000000; the key takes only the slot's kind (GOW1 also its +4 and +0x12c).
#include <bit>
#include <cmath>
#include <cstring>

#include "engine/mem/heap.h"
#include "gow1/engine/model_obj.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "gow1/render/model_instance.h"
#include "gow1/render/shader.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "platform/rsx/gcm_state.h"
#include "sdk/ps3std/vector.h"

namespace gowc::render {
extern u8 g_renderer_state[];   // renderer_state.cpp (GOW2 0x6ba098)
}

namespace gowc::engine {

u32 mesh_handle2(ModelObj* o, s32 part, s32 group, s32 level, s32 entry);   // 0x283124 (model_draw2.cpp)

namespace {

u32 w32(u32 a) { return *ptr<be<u32>>(a); }
be<u32>& word(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }

be<s16>* tint2() { return reinterpret_cast<be<s16>*>(render::g_renderer_state + 0x134968); }
u8& tint_white2() { return render::g_renderer_state[0x134970]; }
ps3std::vector<be<u32>>& packet_handles2() {
    return *reinterpret_cast<ps3std::vector<be<u32>>*>(render::g_renderer_state + 0x134958);
}
render::DrawList& opaque_list2() { return *reinterpret_cast<render::DrawList*>(render::g_renderer_state + 0xf4950); }
// the BasicShaders (R+0x30870, 0x80 each): their state word (+0x78)
u32 basic_shader_state2(u32 i) { return word(render::g_renderer_state, 0x30870 + i * 0x80 + 0x78); }

// a slot list entry (flash_display2.cpp): +4 type (1 a colour: +8 four 8.8 halfwords; 0 a shape: +8 the player, +0xc
// the matrix, +0x10 the shape, +0x14 the flag)
u32 entry_shape(u32 e) { return w32(e + 0x10); }
u32 shape_index(u32 e) { return *ptr<be<u16>>(entry_shape(e) + 4); }

// @gow2 0023fa08  (GOW1 shape_fix_matrix 0x14d210) shape 0xa9 of a model whose +0x150 is 1, drawn with mesh value
// 4: moved by a quarter of its x scale
void shape_fix_matrix2(u32 e, s32 mval) {
    const u32 model = w32(w32(e + 8) + 0xc64);
    auto* m = ptr<be<f32>>(w32(e + 0xc));
    if (shape_index(e) != 0xa9 || mval != 4) return;
    if (w32(model + 0x150) != 1) return;
    const f32 k = 0.0f;
    m[13] = f32(m[13]) + k;
    m[14] = f32(m[14]) + k;
    m[15] = f32(m[15]) + k;
    m[12] = std::fmaf(f32(m[0]), 0.25f, f32(m[12]));
}

// @gow2 0023fa88  (GOW1 shape_part_alt 0x14d290) 1: an untextured part i of the shape is drawn with the second shader
// set (a few shapes of particular models)
u32 shape_part_alt2(u32 e, s32 model, s32 i) {
    switch (s16(u16(shape_index(e)))) {
    case 0xf8:
    case 0x96: return model == 0xcf9 && i > 1;
    case 0x18b: return model == 0xe;
    case 0x18c: return model == 9;
    case 0x18e: return model == 0xc;
    case 0x18d: return model == 0x60;
    case 0xab: return model == 9;
    case 0xaa: return model == 0xe;
    default: return 0;
    }
}

// true if the shape spans the whole 16:9 stage (full-screen dimming veil or vignette) or is a full-width
// untextured horizontal bar/backdrop that should remain full-width in ultrawide
bool is_full_stage_veil2(const render::RenderNode* node, u32 parts, const render::Mesh* mesh_data,
                         const be<f32>* m, const be<f32>* P) {
    if (!node || !mesh_data) return false;
    bool all_untextured = true;
    u32 idx = 0;
    for (const render::RenderNode* s = node; s; s = s->next.get(), ++idx) {
        if (w32(parts + idx * 8 + 4) != 0) all_untextured = false;
    }
    const f32 bx0 = mesh_data->bounds.min[0], by0 = mesh_data->bounds.min[1];
    const f32 bx1 = mesh_data->bounds.max[0], by1 = mesh_data->bounds.max[1];
    if (!std::isfinite(bx0) || !std::isfinite(by0) || !std::isfinite(bx1) || !std::isfinite(by1) ||
        !(bx1 > bx0) || !(by1 > by0))
        return false;
    f32 x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int k = 0; k < 4; ++k) {
        const f32 x = (k & 1) ? bx1 : bx0;
        const f32 y = (k & 2) ? by1 : by0;
        const f32 X = x * f32(m[0]) + y * f32(m[4]) + f32(m[12]);
        const f32 Y = x * f32(m[1]) + y * f32(m[5]) + f32(m[13]);
        const f32 Z = x * f32(m[2]) + y * f32(m[6]) + f32(m[14]);
        const f32 W = -Z;
        if (!(W > 1e-4f)) return false;
        const f32 sx = (f32(P[0]) * X / W) * 0.5f + 0.5f;
        const f32 sy = 0.5f - (f32(P[5]) * Y / W) * 0.5f;
        if (!std::isfinite(sx) || !std::isfinite(sy)) return false;
        x0 = std::fmin(x0, sx);
        y0 = std::fmin(y0, sy);
        x1 = std::fmax(x1, sx);
        y1 = std::fmax(y1, sy);
    }
    const bool full_w = x0 <= 0.02f && x1 >= 0.98f;
    const bool full_h = y0 <= 0.02f && y1 >= 0.98f;
    return full_w && (full_h || all_untextured);
}

}  // namespace

// @gow2 001810fc  (GOW1 model_draw_slot_set_one 0x21f704) a GOW2 draw slot (0xd0 bytes) from one layer: kind = its
// _54, +4 = w04, one layer, +0xcc = 1
void model_draw_slot_set_one2(u8* s, const render::ModelDrawLayer* layer, u32 w04) {
    word(s, 8) = 1;
    std::memcpy(s + 0xc, layer, 0x5e);
    word(s, 0) = u32(layer->_54);
    s[0xcc] = 1;
    word(s, 4) = w04;
}

// @gow2 002496b4  (GOW1 flash_slot_draw 0x15575c) one entry of a flash slot list (render::slot_list_each2, list 0 / 1)
void flash_slot_draw2(u8* entry, s32 list) {
    const u32 e = addr_of(entry);
    if (w32(e + 4) != 0) {   // a colour
        const auto* c = ptr<be<u16>>(e + 8);
        tint2()[0] = s16(u16(c[0]));
        tint2()[3] = s16(u16(c[3]));
        tint2()[2] = s16(u16(c[2]));
        tint2()[1] = s16(u16(c[1]));
        tint_white2() = (u16(c[0]) == 0x100 && u16(c[1]) == 0x100 && u16(c[2]) == 0x100) ? (u16(c[3]) == 0x100) : 0;
        return;
    }
    if (w32(e + 0x14) & 0x80000000u) return;   // PC feature: a PS button icon shown by the PC (pc_button_icons.cpp)
    const u32 shape = entry_shape(e);
    auto* model = ptr<ModelObj>(w32(w32(e + 8) + 0xc64));
    const u32 h = mesh_handle2(model, 0, s32(u32(*ptr<be<u16>>(shape + 4))), 0, 0);
    mem::heap_push(mem::g_heaps.bp.get());
    render::game_model_instance_basic_shaders(ptr<render::GameModelInstance>(w32(w32(addr_of(model) + 0x1c) + 0xb4)));
    mem::heap_pop();
    render::RenderNode* n0 = render::draw_context_node(render::g_draw_context.get(), h);
    if (!n0) return;
    auto* mesh0 = ptr<render::MeshNode>(u32(n0->_10));
    u32 copy;
    render::draw_context_create_mesh_node(&copy, render::g_draw_context.get(), &mesh0->handle, mesh0->mesh.get());
    packet_handles2().push_back(be<u32>(copy));
    render::RenderNode* node = render::draw_context_node(render::g_draw_context.get(), copy);
    if (!node) return;
    auto* mesh = ptr<render::MeshNode>(u32(node->_10));
    mesh->_d8 = u32(mesh0->_d8);
    const s32 mval = s32(u32(word(ptr<u8>(u32(word(mesh->mesh.get(), 4))), 0xf8)));
    shape_fix_matrix2(e, mval);
    const auto* m = ptr<be<f32>>(w32(e + 0xc));
    be<f32> m43[12];
    for (u32 r = 0; r < 4; ++r)
        for (u32 c = 0; c < 3; ++c) m43[r * 3 + c] = f32(m[r * 4 + c]);
    mesh->vt->set_transform(mesh, m43);
    render::gs_draw_projection(ptr<u8>(w32(w32(e + 8) + 0xc68)), 2, reinterpret_cast<Mat4*>(mesh->matrix));

    const u32 parts = w32(shape);
    const bool uw_uncropped = (w32(e + 0x14) & 0x40000000u) != 0;
    if (rsx::hud_is_cropped() && (uw_uncropped || !is_full_stage_veil2(node, parts, mesh->mesh.get(), m, mesh->matrix))) {
        mesh->matrix[0] = f32(mesh->matrix[0]) * rsx::game_hud_scale_x();
        if (!uw_uncropped) {
            for (render::RenderNode* s = node; s; s = s->next.get()) render::uw_crop_mark(addr_of(s));
        }
    }
    render::ModelDrawLayer layer;
    std::memset(&layer, 0, sizeof(layer));   // the PS3 leaves _00 of an untextured part from the stack
    render::DrawList& dl = opaque_list2();
    const f32 k = 0.00390625f;
    for (s32 i = 0;; ++i) {
        const u32 tex = w32(parts + u32(i) * 8 + 4);
        f32 r, g, b, a;
        if (tex) {
            r = f32(s16(tint2()[0])) * k;
            g = f32(s16(tint2()[1])) * k;
            b = f32(s16(tint2()[2])) * k;
            a = f32(s16(tint2()[3])) * k;
        } else {
            const u32 col = w32(parts + u32(i) * 8);
            const f32 c0 = f32(s16(tint2()[0])) * k, c1 = f32(s16(tint2()[1])) * k;
            const f32 c2 = f32(s16(tint2()[2])) * k, c3 = f32(s16(tint2()[3])) * k;
            r = (f32((col >> 16) & 0xff) / 255.0f) * c0;
            g = (f32((col >> 8) & 0xff) / 255.0f) * c1;
            a = (f32(col >> 24) / 255.0f) * c3;
            b = (f32(col & 0xff) / 255.0f) * c2;
        }
        layer.axis_x[0] = 1.0f;
        layer.axis_y[1] = 1.0f;
        layer._54 = -1;
        layer._5d = 1;
        layer._04 = 0;
        for (u32 j = 0; j < 12; ++j) layer._08[j] = 0;
        layer._38 = 0;
        layer.axis_x[1] = 0.0f;
        layer.axis_x[2] = 0.0f;
        layer.axis_y[0] = 0.0f;
        layer.axis_y[2] = 0.0f;
        layer._58 = 0;
        layer._5c = 0;
        u64 alt = 0;
        if (tex) {
            layer._04 = w32(tex + 0x70);
            layer._00 = u32(u64(*ptr<be<u64>>(tex + 0x20)) & 0x500000u);
        } else {
            layer._04 = 0;
            layer._38 = 0;
        }
        layer._08[0] = std::bit_cast<u32>(r);
        layer._08[1] = std::bit_cast<u32>(g);
        layer._08[2] = std::bit_cast<u32>(b);
        layer._08[3] = std::bit_cast<u32>(a);
        layer._5d = 0;
        layer._54 = 4;
        if (!tex) alt = u64(shape_part_alt2(e, mval, i) & 1) << 11;

        mem::DoubleArenaStats* arena = render::g_video.arena.get();
        u8* ds = arena->hi.get() - 0xd0;
        arena->hi = ds;
        const u64 second = list == 0 ? 0 : 0x0280000000000000ull;
        model_draw_slot_set_one2(ds, &layer, list == 0 ? 0 : 5);
        const u32 flag = w32(e + 0x14) & ~0x40000000u;
        const u32 idx = ((flag != 0 ? 2u : 0u) + (tex ? 1u : 0u)) * 2 + (tex ? 1u : 0u);
        word(node->material.get(), 0x78) = basic_shader_state2(idx);
        const u32 c = u32(dl.count) + 1;
        dl.count = c;
        render::DrawEntry& it = dl.entries[c - 1];
        const u64 base = flag != 0 ? 0x8000000000082000ull : 0x8000000000081000ull;
        it.node = node;
        it._08 = addr_of(ds);
        it.key = (u64(word(ds, 0) & 7) << 60) | base | (u64(c & 0xffff) << 37) | alt | second;
        node = node->next.get();
        if (!node) return;
    }
}

}  // namespace gowc::engine
