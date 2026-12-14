// SuperMedo God of War Collection PC - decompiled GOW2: class 0x17's (GOW1 28's) update_all, the VU batches drawn
// for the view (GOW1 c1c_server_update_all 0x1deba8 in engine/pooled_server.cpp). The same steps as GOW1's, with:
//   - the view being drawn at 0x7f2e4c (its level bits at +0x3b4, its packet word at +0x3b8);
//   - the camera's inverse made here, from the shadow camera when its switch (0x7f0790) is on (as in the model
//     server's c0f_server_update_all2);
//   - the frame scratch at 0x7f2e60 / 0x7f2e64;
//   - the lights call takes a second flag (bit 53 of the part's bits);
//   - the sort lists at R+0x748c0 (volumes) / R+0xf4950 (opaque), key 0x8040000000000000 and word 8 zero.
#include <bit>
#include <cmath>

#include "gow1/engine/c13_part.h"
#include "gow1/engine/camera.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/light.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/pooled_server.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/render/draw_context.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/material.h"
#include "gow1/render/mesh.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/render/vu_batch.h"

extern "C" {
extern gowc::be<gowc::u32> g_007f2e4c;   // the view being drawn (GOW1 0x6a0fe0)
extern gowc::be<gowc::u32> g_007f0790;   // the shadow camera switch (shadow_volume.cpp)
extern gowc::be<gowc::u32> g_007f2e60;   // the render server's frame scratch (GOW1 0x6a0fd8) ...
extern gowc::be<gowc::u32> g_007f2e64;   // ... and the bytes of it used this frame (GOW1 0x6a0fdc)
}

namespace gowc::render {
void shadow_camera(engine::Mat4* M);   // src/gow2/render/shadow_volume.cpp
extern u8 g_renderer_state[];
struct GsDrawPacket;
void gs_shader_fill_kind0(GsDrawPacket* p, const engine::Mat4* proj, const engine::Mat4* extra, u32 extra_ptr,
                          u64 flags, u32 pass_kind, u32 pass, u32 slot, const be<f32>* colour);   // 0x183030
u64 gs_packet_begin_strip(GsDrawPacket* p, u32 count);                                            // 0x18319c
void gs_strip_emit_positions(GsDrawPacket* p, s32 count, const be<f32>* in);                      // 0x182b00
void gs_packet_bind_positions(GsDrawPacket* p);                                                   // 0x183aa8
u32 gs_packet_set_vertices(GsDrawPacket* p, s32 count, u32 primitive, u32 extra);                  // 0x183288
void gs_strip_emit_vertices(GsDrawPacket* p, s32 count, const be<s32>* pos, const be<s32>* a, const be<s32>* b,
                            const be<s32>* c);                                                    // 0x182c18
void gs_packet_bind_streams(GsDrawPacket* p);                                                     // 0x18344c
}  // namespace gowc::render

namespace gowc::engine {
LightsBlock* lights_on_sphere2(LightsLevel* L, Vec4* dominant, Vec4 sphere, u32 desaturate, u32 skip_40);   // 0x27e664 (model_draw2.cpp)

void* lights_default_level();   // class 6's default level (0x7f2e38; src/engine/engine/gow2_bridge.cpp)

// @gow2 002d792c  GOW1 c1c_server_update_all 0x1deba8: each batch whose mask the view takes (and, with info flag
// 0x10, whose sphere the view sees; one outside ends the whole pass, as on the PS3) gets a draw record (its matrix
// in the camera's space, twice, from the frame arena; the lights at its position when bits_c0 has 0x800), its
// chain's material's first layer made into a colour and pass for its GS packet node, then its records of the slot
// it built last emitted as strips: positions only when _148 is set (the volume list), else the vertex streams of
// info flags 2 / 4 / 8 (the opaque list). (The PS3 also divides a copy of the layer's _10 by 128 that nothing reads.)
void c1c_update_all2(ObjClass* cl) {
    auto* view = ptr<render::View>(u32(g_007f2e4c));
    auto* ring = reinterpret_cast<render::ViewLink*>(&view->cameras);
    render::ViewLink* first = view->cameras.next.get();
    if (first == ring) return;
    Camera* cam = first->camera.get();
    if (!cam) return;
    const u32 view_bits = view->_3b0;   // (+0x3b4)
    if (!(view_bits & u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(cl) + 0x48)))) return;
    for (ObjLink* l = cl->active.get(); l; l = l->next.get()) {
        auto* b = reinterpret_cast<render::VuBatch*>(obj_from_active_link(l));
        auto* part = reinterpret_cast<C13Part*>(b);   // the render part prefix (colour, bits, materials, mask)
        const s32 slot = s8(b->slot);
        b->single = u8(slot);
        render::VuChain* chain = b->chain[slot].get();
        if (!chain) continue;
        if (!(u32(part->mask) & view_bits)) continue;

        // the camera's inverse, made again when it moved
        const Mat4* cworld = &cam->local;
        if (s16(cam->joint) != kJointNone) {
            if (u64(cam->stamp) != u64(g_xform_stamp)) node_update_world(cam, g_xform_stamp);
            cworld = &cam->world;
        }
        Mat4 cm = *cworld;
        if (u64(cam->_f0) < u64(cam->stamp)) {
            if (u32(g_007f0790) != 0) render::shadow_camera(&cm);
            cam->_f0 = u64(cam->stamp);
            Mat4 inv;
            render::mat4_inverse_rigid(&inv, &cm);
            cam->projection = inv;
            cam->dirty = u32(cam->dirty) | 1;
        }

        const Mat4* world = &part->local;
        if (s16(part->joint) != kJointNone) {
            if (u64(part->stamp) != u64(g_xform_stamp)) node_update_world(part, g_xform_stamp);
            world = &part->world;
        }
        Mat4 mv;
        render::mat4_mul(&mv, world, &cam->projection);
        if (u32(b->info->flags) & 0x10) {
            const f32 sx = b->_dc[0], sy = b->_dc[1], sz = b->_dc[2];
            const be<f32>* m = mv.m;
            const f32 x = std::fmaf(sz, m[8], std::fmaf(sx, m[0], sy * f32(m[4]))) + f32(m[12]);
            const f32 y = std::fmaf(sz, m[9], std::fmaf(sx, m[1], sy * f32(m[5]))) + f32(m[13]);
            const f32 z = std::fmaf(sz, m[10], std::fmaf(sx, m[2], sy * f32(m[6]))) + f32(m[14]);
            if (sphere_in_view(x, y, z, b->_dc[3], view) == 0x80000000u) return;
        }

        const u32 used = g_007f2e64;
        g_007f2e64 = used + sizeof(ModelDrawRec);
        auto* rec = ptr<ModelDrawRec>(used + u32(g_007f2e60));
        rec->packet = &view->_3b4;   // (+0x3b8)
        rec->obj = reinterpret_cast<ModelObj*>(b);
        mem::Arena* arena = render::g_video.arena.get();
        auto* mats = reinterpret_cast<Mat4*>(arena->hi.get()) - 2;
        arena->hi = reinterpret_cast<u8*>(mats);
        rec->joints = mats;
        mats[1] = mv;
        mats[0] = mats[1];
        u32 lights = 0;
        const u64 bits = part->bits_c0;
        if (bits & 0x800) {
            Vec4 s;
            s.x = world->m[12];
            s.y = world->m[13];
            s.z = world->m[14];
            s.w = 1.0f;
            lights = addr_of(lights_on_sphere2(static_cast<LightsLevel*>(lights_default_level()), nullptr, s,
                                               u32(bits >> 3) & 1, u32(bits >> 53) & 1));
        }
        rec->lights = lights;

        // the material named by the chain, its animation player run late when it plays
        auto* list = static_cast<HeapArray*>(part->class8.get());
        auto* mat = ptr<render::Material>(
            u32(reinterpret_cast<be<u32>*>(list->data.get())[u32(chain->_08)]));
        if (Obj* anim = reinterpret_cast<Obj*>(mat->linked.get()); anim && (u16(anim->state) & 4))
            class3_late_push(anim);
        u32 mflags = mat->flags;
        if (f32(part->color[3]) != 1.0f || (u64(part->bits_c0) & 0x80000)) mflags |= 0x8000;
        const u32 records = b->built;
        const u32 per_record = b->info->block_qwords;
        auto* node = reinterpret_cast<render::GsDrawPacket*>(
            render::draw_context_node(render::g_draw_context.get(), b->handle));
        if (!node) continue;
        Mat4 proj;
        render::gs_draw_projection(ptr<u8>(u32(view->_3b4)), 0, &proj);
        if (f32(view->aspect) > 0.0f && !render::uw_uncropped_inst_marked(addr_of(part->owner.get())))
            render::uw_crop_mark(addr_of(node));
        const u32 slot_id = (mflags & 0x8000) ? u32(mat->_3e) : 0u;
        render::MaterialLayer* layer = mat->layers[0].get();
        auto* p = reinterpret_cast<render::LayerParams*>(arena->hi.get() - 0x40);
        arena->hi = reinterpret_cast<u8*>(p);
        p->flags = 0;
        const f32 tint[4] = {part->color[0], part->color[1], part->color[2], part->color[3]};
        const u64 lflags = layer->flags;
        render::layer_params_make(mat, p, layer, lflags, layer->flags2, tint);
        u32 pass_kind = 0;
        if ((lflags & 0xff000000u) == 0x42000000u) pass_kind = 2;
        else if ((lflags & 0xff000000u) == 0x48000000u) pass_kind = 1;
        be<f32> colour[4];
        colour[0] = p->color[0];
        colour[1] = p->color[1];
        colour[2] = p->color[2];
        colour[3] = f32(p->alpha) * f32(part->color[3]);
        u32 tex_ptr = 0;
        u64 tex_bits = 0;
        if (const u32 tex = layer->texture) {
            tex_bits = u64(*ptr<be<u64>>(tex + 0x20)) & 0x500000u;
            tex_ptr = *ptr<be<u32>>(tex + 0x70);
        }
        const u32 field = u32(lflags >> 32) & 0x1f;
        const s32 lg = 31 - s32(std::countl_zero(field));
        render::gs_shader_fill_kind0(node, &proj, &mv, tex_ptr, tex_bits, pass_kind, u32(lg < 0 ? 0 : lg), slot_id,
                                     colour);

        const u32 kinds = u32(b->info->flags);
        auto count_of = [&](u32 r) {   // the qwords the record holds (its head's count word)
            render::VuRecord& rr = b->record.get()[r];
            return s32(u32(rr.start[slot].get()[s32(rr.head_words)]) & ~0x8000u);
        };
        if (u32(b->_148)) {
            render::gs_packet_begin_strip(node, records * per_record);
            for (u32 r = 0; r < records; ++r) {
                const s32 n = count_of(r);
                render::gs_strip_emit_positions(
                    node, n, reinterpret_cast<const be<f32>*>(render::vu_batch_data(b, 0, 0, s32(r), slot)));
            }
            render::gs_packet_bind_positions(node);
        } else {
            const u32 attrs = (kinds & 0xf) | 0x10;
            render::gs_packet_set_vertices(node, s32(records * per_record), 0, attrs & 0x1f);
            for (u32 r = 0; r < records; ++r) {
                const s32 n = count_of(r);
                auto data = [&](s32 kind) {
                    return reinterpret_cast<const be<s32>*>(render::vu_batch_data(b, kind, 0, s32(r), slot));
                };
                const be<s32>* pos = data(0);
                const be<s32>* a = (attrs & 4) ? data(2) : nullptr;
                const be<s32>* c1 = (attrs & 2) ? data(1) : nullptr;
                const be<s32>* c3 = (attrs & 8) ? data(3) : nullptr;
                render::gs_strip_emit_vertices(node, n, pos, a, c1, c3);
            }
            render::gs_packet_bind_streams(node);
        }
        // the shadow volumes' list (R+0x748c0, 0x72e958) or the opaque one (R+0xf4950, 0x7ae9e8)
        auto* out = reinterpret_cast<render::DrawList*>(render::g_renderer_state + (u32(b->_148) ? 0x748c0 : 0xf4950));
        const u32 i = u32(out->count) + 1;
        out->count = i;
        render::DrawEntry& e = out->entries[i - 1];
        e.key = 0x8040000000000000ull;
        e._08 = 0;
        e.node = reinterpret_cast<render::RenderNode*>(node);
    }
}

}  // namespace gowc::engine
