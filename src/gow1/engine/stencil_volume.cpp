// SuperMedo God of War Collection PC - decompiled GOW1: class 39's stencil volumes (see stencil_volume.h)
// and the alloc / free slots of class 28, the VU batches they draw through.
#include "gow1/engine/stencil_volume.h"

#include <bit>
#include <cmath>
#include <cstring>
#include <initializer_list>

#include "gow1/engine/c13_part.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/heap_array.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/model.h"
#include "gow1/engine/model_obj.h"
#include "gow1/engine/view_camera.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/render/video.h"
#include "gow1/mem/heap.h"
#include "gow1/render/material.h"
#include "gow1/render/vu_batch.h"

extern gowc::be<gowc::f32> g_006a24d4[3];   // the level sets' three distances (level_sets.cpp: 0, 16, 30)
extern "C" {
extern gowc::be<gowc::u32> g_006a2508;   // the class being updated
extern gowc::u8 g_006a0fe4[];               // the viewport list head {next, prev}
extern gowc::bep<gowc::render::View> g_006a0fe0;   // the view being drawn (server_class.cpp)
}

namespace gowc::engine {

void stencil_volume_blob_records(StencilVolume* v, s32 part);
void stencil_volume_plane_records(StencilVolume* v, s32 part);
void stencil_volume_ground_records(StencilVolume* v, s32 part);

namespace {

be<u32>& word(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }

// a link of the viewport list (0x6a0fe4)
struct ViewLink {
    bep<ViewLink> next;   // 0x00
    bep<ViewLink> prev;   // 0x04
    bep<u8> view;         // 0x08
};

// struct StencilBatchDef moved to stencil_volume.h

// g_empty_class8 moved to src/engine/engine/stencil_volume_make.cpp

// cone_plane_circle (0x19e364) moved to src/engine/engine/stencil_volume_frame.cpp (GOW2 shares it)

}  // namespace

// stencil_volume_counts (0x19d060) moved to src/engine/engine/stencil_volume_make.cpp (GOW2 shares it)
void stencil_volume_counts(const u8* def, be<s32>* first, be<s32>* second);

// stencil_volume_batch (0x19d15c) moved to src/engine/engine/stencil_volume_make.cpp (GOW2 shares it)
render::VuBatch* stencil_volume_batch(StencilVolume*, s32 per_batch, s32 batches);

// stencil_volume_construct (0x19d474) moved to src/engine/engine/stencil_volume_make.cpp (GOW2 shares it)
void stencil_volume_construct(StencilVolume* v, const ObjDef* def);

// @gow1 0019d79c @gow2 00294eec @gow1 0019d3bc @gow2 00294b0c  the batch and its definition go (the definition's class8 array first)
void stencil_volume_destruct(StencilVolume* v) {
    if (render::VuBatch* b = v->batch.get()) {
        render::vu_batch_destruct(b);
        mem::free(b);
    }
    if (auto* d = reinterpret_cast<StencilBatchDef*>(v->info.get())) {
        heap_array_destruct(&d->class8);
        mem::free_checked(d);
    }
    obj_detach(reinterpret_cast<Obj*>(v));
}

// c27_record_load (0x19ee1c) moved to src/engine/engine/c27_record.cpp

// c27_alloc (0x38d544) moved to src/engine/engine/stencil_volume_make.cpp (GOW2 shares it)
ObjHdr* c27_alloc(ObjClass*, const ObjDef* def);

// @gow1 0038d4fc @gow2 00426558
void c27_free(ObjClass*, ObjHdr* o) {
    if (!o) return;
    stencil_volume_destruct(reinterpret_cast<StencilVolume*>(o));
    mem::free(o);
}

// @gow1 0019d908 @gow2 00295044
void c27_destroy(ObjClass* c, ObjHdr* o) { obj_class_destroy(c, o); }

// c27_can_deactivate (0x19d854) moved to src/engine/engine/c27_record.cpp (GOW2 shares it)
bool c27_can_deactivate(ObjClass*, ObjHdr* o);

// c27_can_activate (0x19d8f4) moved to src/engine/engine/c27_record.cpp (GOW2 shares it)
bool c27_can_activate(ObjClass*, ObjHdr* o);

// c1c_alloc (0x1de440) moved to src/engine/engine/stencil_volume_make.cpp (GOW2 shares them)
ObjHdr* c1c_alloc(ObjClass*, const ObjDef* def);

// c1c_free (0x1de3f8) moved to src/engine/engine/stencil_volume_make.cpp (GOW2 shares them)
void c1c_free(ObjClass*, ObjHdr* o);

// stencil_volume_far (0x19d0d8) and stencil_volume_base (0x19d0fc) moved to src/engine/engine/stencil_volume_frame.cpp
// (GOW2 shares them)

// stencil_volume_frame (0x19e660) and c27_frame_begin (0x19ed60) moved to src/engine/engine/stencil_volume_frame.cpp
// (GOW2 shares them; GOW2 0x295db0 / 0x2964b0)

// @gow1 0019ef9c  class 39's update (the render frame): with the drawn view (0x6a0fe0) showing the class
// (+0x48) and having a camera, each volume in the view (mask), not a missed shape test (mode 1), with a
// shadow (+0xf8), room for its chain in the frame arena and its sphere inside the view's depth range and
// side planes is drawn once a frame: its batch woken, a new chain, each part's records built by the
// mode's builder, the record count put in the chain's tag, the arena moved on. Volumes not drawn have
// their batch put to sleep.
void c27_update_all(ObjClass* c) {
    render::View* view = g_006a0fe0.get();
    auto* vb = reinterpret_cast<u8*>(view);
    const u32 first = word(vb, 0x360);
    if (first == addr_of(vb + 0x360)) return;
    auto* cam = ptr<Camera>(word(ptr<u8>(first), 8));
    if (!cam) return;
    if (!(word(vb, 0x3b0) & word(c, 0x48))) return;
    const Mat4& iv = *camera_view(cam);
    const f32 a0 = iv.m[0], a1 = iv.m[1], a2 = iv.m[2];
    const f32 b0 = iv.m[4], b1 = iv.m[5], b2 = iv.m[6];
    const f32 c0 = iv.m[8], c1 = iv.m[9], c2 = iv.m[10];
    const f32 d0 = iv.m[12], d1 = iv.m[13], d2 = iv.m[14];
    auto* vf = reinterpret_cast<be<f32>*>(vb);
    for (ObjLink* l = c->active.get(); l; l = l->next.get()) {
        auto* v = reinterpret_cast<StencilVolume*>(obj_from_active_link(l));
        auto* batch = v->batch.get();
        auto* bh = reinterpret_cast<ObjHdr*>(batch);
        const s32 reserved = std::bit_cast<s32>(u32(*reinterpret_cast<be<u32>*>(g_006a24d4)));
        do {
            if (!(word(vb, 0x3b0) & u32(v->mask))) break;
            if (u32(v->mode) == 1 && !(u32(v->_138) & 1)) break;
            s32 need = 0;
            if (u32(batch->info->flags) & 0x20) need = s32((u32(batch->chain_bytes) + 0xf) >> 4);
            mem::Arena* arena = render::g_video.arena.get();
            const s32 room = (s32(addr_of(arena->hi.get()) - addr_of(arena->lo_start.get())) >> 4) - reserved;
            if (room < need) break;
            const f32 r = v->sphere[3];
            if (r == 0.0f) break;
            const f32 x = v->sphere[0], y = v->sphere[1], z = v->sphere[2];
            const f32 vz = d2 + std::fmaf(c2, z, std::fmaf(a2, x, y * b2));
            if (vz - r >= f32(vf[0x388 / 4])) break;
            if (r + vz <= f32(vf[0x38c / 4])) break;
            const f32 vx = std::fabs((std::fmaf(c0, z, std::fmaf(a0, x, y * b0)) + d0) * f32(vf[0x2c0 / 4])) - r;
            if (vz * f32(vf[0x2c8 / 4]) <= vx) break;
            const f32 vy = std::fabs((d1 + std::fmaf(c1, z, std::fmaf(a1, x, y * b1))) * f32(vf[0x2d4 / 4])) - r;
            if (vz * f32(vf[0x2d8 / 4]) <= vy) break;
            if (u32(v->_124)) break;
            v->rec_qword = 0;
            v->_124 = 1;
            v->rec = 0;
            if (!(u16(bh->state) & kObjStateActive)) {
                ObjClass* bc = g_006cffd0[u32(bh->id) & 0xffff].get();
                bc->vt->activate(bc, bh);
            }
            render::vu_batch_new_chain(batch);
            const s32 parts = s32(word(const_cast<ObjDef*>(v->def.get()), 0x10));
            const u32 mode = v->mode;
            for (s32 i = 0; i < parts; ++i) {
                if (mode == 1) stencil_volume_plane_records(v, i);
                else if (mode == 2 && (u32(v->_138) & 1)) stencil_volume_ground_records(v, i);
                else if (mode == 2 || mode == 0) stencil_volume_blob_records(v, i);
            }
            const u32 slot = batch->single == 0 ? 1u : 0u;
            batch->slot = u8(slot);
            render::VuRecord& rec = batch->record.get()[s32(v->rec)];
            rec.start[slot].get()[s32(rec.head_words)] = u32(v->rec_qword) | 0x8000;
            render::vu_batch_commit(batch);
        } while (false);
        if (!u32(v->_124) && (u16(bh->state) & kObjStateActive)) {
            ObjClass* bc = g_006cffd0[u32(bh->id) & 0xffff].get();
            bc->vt->deactivate(bc, bh);
        }
    }
}

// ---- a volume's records (0x38d71c / 0x38e538 / 0x38ef9c): moved to src/engine/engine/stencil_volume_records.cpp
// (shared with GOW2)

}  // namespace gowc::engine
