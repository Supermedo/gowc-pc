// SuperMedo God of War Collection PC - decompiled GOW1: the Flash shapes queued on the render server's slot
// list 4 (flash_text.cpp) drawn when the draw system builds the list. A colour entry sets the colour the
// following shapes are tinted with; a shape entry gets a fresh copy of the model's mesh node for the shape
// (its handle kept in the frame's packet handles), the shape's matrix and the packet's projection, then each
// of its stream nodes a one-layer draw slot (the part's texture or flat colour, tinted) and an opaque sort
// item.
#include <bit>
#include <cmath>
#include <cstring>

#include "gow1/engine/flash_player.h"
#include "gow1/engine/model_obj.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/mem/heap.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/gfx.h"
#include "gow1/render/mesh.h"
#include "gow1/render/model_instance.h"
#include "gow1/render/shader.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "platform/rsx/gcm_state.h"
#include "sdk/ps3std/vector.h"

#include "gow1/render/draw_list.h"

namespace gowc::render {
extern u8 g_renderer_state[0x134980];
extern ps3std::vector<be<u32>>& g_gs_packet_handles;   // 0x6983c8
extern DrawList& g_gs_draw_list;                       // 0x6583c0 the opaque sort list (gs_packet.cpp)
}

namespace gowc::engine {

namespace {

be<u32>& word(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }

// in the renderer state block (R = 0x563a78): the colour the shapes are tinted with (8.8) at R+0x134960
// (0x6983d8) and whether it is white at R+0x134968 (0x6983e0)
be<s16>* tint() { return reinterpret_cast<be<s16>*>(render::g_renderer_state + 0x134960); }
u8& tint_white() { return render::g_renderer_state[0x134968]; }

// a slot list 4 entry (flash_text.cpp's SlotColor / SlotShape)
struct FlashSlotEntry {
    be<u32> next;                  // 0x00
    be<u32> type;                  // 0x04 1: a colour; 0: a shape
    be<u32> player_or_cx01;        // 0x08 the player / colour 0, 1
    be<u32> matrix_or_cx23;        // 0x0c the matrix / colour 2, 3
    bep<const u8> shape;           // 0x10
    be<u32> flag;                  // 0x14
};

// the BasicShaders of the renderer state (R+0x30868, 0x80 each): their state word (+0x78)
u32 basic_shader_state(u32 i) { return word(render::g_renderer_state, 0x30868 + i * 0x80 + 0x78); }

// @gow1 0014d210  shapes 2 and 3 of a model whose +0x14c is 2: moved by a quarter of their x scale
void shape_fix_matrix(FlashSlotEntry* e, s32) {
    const u16 idx = *reinterpret_cast<const be<u16>*>(e->shape.get());
    auto* m = ptr<be<f32>>(u32(e->matrix_or_cx23));
    auto* model = reinterpret_cast<u8*>(ptr<FlashPlayer>(u32(e->player_or_cx01))->model.get());
    if (u16(idx - 2) > 1) return;
    if (s32(u32(word(model, 0x14c))) != 2) return;
    const f32 k = 0.0f;
    m[13] = f32(m[13]) + k;
    m[14] = f32(m[14]) + k;
    m[15] = f32(m[15]) + k;
    m[12] = std::fmaf(f32(m[0]), 0.25f, f32(m[12]));
}

// @gow1 0014d290  1: part i of the shape is drawn with the second shader set (a few shapes of particular
// models)
u32 shape_part_alt(FlashSlotEntry* e, s32 model, s32 i) {
    const u16 idx = *reinterpret_cast<const be<u16>*>(e->shape.get());
    switch (idx) {
        case 0xb6: return model == 0xcf7 && i > 1;
        case 0x59: return model == 0xcf8 && i > 1;
        case 0x56: return model == 0xe;
        case 0xa9: return model == 9;
        case 0xd8: return model == 0xc;
        case 0x10f: return model == 0x60;
        case 0x70: return model == 0xc;
        case 0x54: return model == 9;
        case 4: return model == 0xe;
        case 0x6d: return model == 0xe;
        default: return 0;
    }
}

// true if the shape spans the whole 16:9 stage (full-screen dimming veil or vignette) or is a full-width
// untextured horizontal bar/backdrop that should remain full-width in ultrawide
bool is_full_stage_veil(const render::RenderNode* node, const u8* parts, const render::Mesh* mesh_data,
                        const be<f32>* m, const be<f32>* P) {
    if (!node || !mesh_data) return false;
    bool all_untextured = true;
    u32 idx = 0;
    for (const render::RenderNode* s = node; s; s = s->next.get(), ++idx) {
        if (word(const_cast<u8*>(parts), idx * 8 + 4) != 0) all_untextured = false;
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

// @gow1 0015575c  one entry of slot list 4 (render::slot_list_each)
void flash_slot_draw(void* entry, s32 slot) {
    auto* e = static_cast<FlashSlotEntry*>(entry);
    if (u32(e->type) != 0) {
        const u8* c = reinterpret_cast<const u8*>(e) + 8;
        auto cx = [&](u32 i) { return s16(u16(c[i * 2] << 8 | c[i * 2 + 1])); };
        tint()[0] = cx(0);
        tint()[3] = cx(3);
        tint()[2] = cx(2);
        tint()[1] = cx(1);
        tint_white() = (cx(0) == 0x100 && cx(1) == 0x100 && cx(2) == 0x100) ? (cx(3) == 0x100 ? 1 : 0) : 0;
        return;
    }
    if (u32(e->flag) & 0x80000000u) return;   // PC feature: a button disc drawn as the PC's icon (pc_button_icons.cpp)
    const u8* shape = e->shape.get();
    FlashPlayer* p = ptr<FlashPlayer>(u32(e->player_or_cx01));
    auto* model = reinterpret_cast<ModelObj*>(p->model.get());
    const u32 h = mesh_handle(model, 0, s32(u32(*reinterpret_cast<const be<u16>*>(shape))), 0, 0);
    mem::heap_push(mem::g_heaps.bp.get());
    render::game_model_instance_basic_shaders(
        ptr<render::GameModelInstance>(u32(word(const_cast<ObjDef*>(model->def.get()), 0xa0))));
    mem::heap_pop();
    render::RenderNode* n0 = render::draw_context_node(render::g_draw_context.get(), h);
    if (!n0) return;
    auto* mesh0 = ptr<render::MeshNode>(u32(n0->_10));
    u32 copy;
    render::draw_context_create_mesh_node(&copy, render::g_draw_context.get(), &mesh0->handle, mesh0->mesh.get());
    render::g_gs_packet_handles.push_back(be<u32>(copy));
    render::RenderNode* node = render::draw_context_node(render::g_draw_context.get(), copy);
    if (!node) return;
    auto* mesh = ptr<render::MeshNode>(u32(node->_10));
    mesh->_d8 = u32(mesh0->_d8);
    const s32 mval = s32(u32(word(ptr<u8>(u32(word(mesh->mesh.get(), 4))), 0xf8)));
    shape_fix_matrix(e, mval);
    const auto* m = ptr<be<f32>>(u32(e->matrix_or_cx23));
    be<f32> m43[12];
    for (u32 r = 0; r < 4; ++r)
        for (u32 c = 0; c < 3; ++c) m43[r * 3 + c] = f32(m[r * 4 + c]);
    mesh->vt->set_transform(mesh, m43);
    render::gs_draw_projection(ptr<u8>(u32(p->packet)), 2, reinterpret_cast<Mat4*>(mesh->matrix));

    const u8* parts = ptr<u8>(u32(*reinterpret_cast<const be<u32>*>(shape + 4)));
    const bool uw_uncropped = (u32(e->flag) & 0x40000000u) != 0;
    if (rsx::hud_is_cropped() && (uw_uncropped || !is_full_stage_veil(node, parts, mesh->mesh.get(), m, mesh->matrix))) {
        mesh->matrix[0] = f32(mesh->matrix[0]) * rsx::game_hud_scale_x();
        if (!uw_uncropped) {
            for (render::RenderNode* s = node; s; s = s->next.get()) render::uw_crop_mark(addr_of(s));
        }
    }
    render::ModelDrawLayer layer;
    std::memset(&layer, 0, sizeof(layer));   // the PS3 leaves _00 of an untextured part from the stack
    render::DrawList& list = render::g_gs_draw_list;
    for (s32 i = 0;; ++i) {
        const u32 tex = word(const_cast<u8*>(parts), u32(i) * 8 + 4);
        f32 r, g, b, a;
        if (tex) {
            const f32 k = 0.00390625f;
            r = f32(s16(tint()[0])) * k;
            g = f32(s16(tint()[1])) * k;
            b = f32(s16(tint()[2])) * k;
            a = f32(s16(tint()[3])) * k;
        } else {
            const u32 col = word(const_cast<u8*>(parts), u32(i) * 8);
            const f32 k = 0.00390625f;
            const f32 c0 = f32(s16(tint()[0])) * k, c1 = f32(s16(tint()[1])) * k;
            const f32 c2 = f32(s16(tint()[2])) * k, c3 = f32(s16(tint()[3])) * k;
            r = (f32((col >> 16) & 0xff) / 255.0f) * c0;
            g = (f32((col >> 8) & 0xff) / 255.0f) * c1;
            a = (f32(col >> 24) / 255.0f) * c3;
            b = (f32(col & 0xff) / 255.0f) * c2;
        }
        layer._38 = 0;
        layer.axis_x[0] = 1.0f;
        layer.axis_y[1] = 1.0f;
        layer._54 = -1;
        layer._5d = 1;
        layer._04 = 0;
        for (u32 k = 0; k < 12; ++k) layer._08[k] = 0;
        layer.axis_x[1] = 0.0f;
        layer.axis_x[2] = 0.0f;
        layer.axis_y[0] = 0.0f;
        layer.axis_y[2] = 0.0f;
        layer._58 = 0;
        layer._5c = 0;
        u64 alt = 0;
        if (tex) {
            layer._04 = word(ptr<u8>(tex), 0x70);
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
        if (!tex) alt = u64(shape_part_alt(e, mval, i) & 1) << 11;

        mem::Arena* arena = render::g_video.arena.get();
        auto* ds = reinterpret_cast<render::ModelDrawSlot*>(arena->hi.get() - 0x130);
        arena->hi = reinterpret_cast<u8*>(ds);
        render::model_draw_slot_set_one(ds, &layer, slot == 0 ? 0 : 5);
        const u32 flag = u32(e->flag) & ~0x40000000u;
        const u32 idx = ((flag != 0 ? 2u : 0u) + (tex ? 1u : 0u)) * 2 + (tex ? 1u : 0u);
        word(node->material.get(), 0x78) = basic_shader_state(idx);
        const u32 c = u32(list.count) + 1;
        list.count = c;
        render::DrawEntry& it = list.entries[c - 1];
        const u64 base = flag != 0 ? 0x8060000000082000ull : 0x8060000000081000ull;
        const u64 key = (u64(c & 0xffff) << 37) | alt | (u64(u32(ds->_04) & 0xf) << 55) |
                        (u64(u32(ds->kind) & 7) << 60) | base | (u64(ds->_12c & 1) << 59);
        it.node = node;
        it._08 = addr_of(ds);
        it.key = key;
        node = node->next.get();
        if (!node) return;
    }
}

}  // namespace gowc::engine
