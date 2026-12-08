// SuperMedo God of War Collection PC - decompiled GOW2: class 0x27's update (the stencil volumes' render frame).
// GOW1 c27_update_all 0x19ef9c (src/gow1/engine/stencil_volume.cpp) with GOW2's drawn view (0x7f2e4c), its level
// bits at +0x3b4 and the shadow camera (render::shadow_camera) folded into the camera's inverse. The three record
// builders differ from GOW1's and are not decompiled yet.
#include <bit>
#include <cmath>

#include "gow1/engine/camera.h"
#include "gow1/engine/stencil_volume.h"
#include "gow1/mem/frame_arena.h"
#include "gow1/render/video.h"
#include "gow1/render/view.h"
#include "gow1/render/vu_batch.h"

extern "C" {
extern gowc::be<gowc::u32> g_007f2e4c;   // the view being drawn (GOW1 0x6a0fe0)
extern gowc::be<gowc::u32> g_007f0790;   // the shadow camera switch (shadow_volume.cpp)
}
extern gowc::be<gowc::f32> g_007f43b8[3];   // the level sets' three distances (GOW1 0x6a24d4)

namespace gowc::render { void shadow_camera(engine::Mat4* M); }   // src/gow2/render/shadow_volume.cpp

namespace gowc::engine {
void stencil_volume_ground_records(StencilVolume* v, s32 part);   // 0x427ff8 (src/engine/engine/stencil_volume_records.cpp)
void stencil_volume_plane_records(StencilVolume* v, s32 part);    // 0x426778 (same file)
void stencil_volume_blob_records(StencilVolume* v, s32 part);     // 0x427594 (same file)

namespace {
be<u32>& word(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }
}  // namespace

// @gow2 00296668  class 0x27's update (GOW1 c27_update_all 0x19ef9c): with the drawn view showing the class (+0x48)
// and having a camera (its inverse refreshed when it moved, through the shadow camera when that is on), each
// volume in the view, not a missed shape test (mode 1), with room for its chain in the frame arena and its sphere
// inside the view's depth range and side planes is drawn once a frame; volumes not drawn put their batch to sleep
void c27_update_all2(ObjClass* c) {
    auto* vb = ptr<u8>(u32(g_007f2e4c));
    const u32 first = word(vb, 0x360);
    if (first == addr_of(vb + 0x360)) return;
    auto* cam = ptr<Camera>(word(ptr<u8>(first), 8));
    if (!cam) return;
    if (!(word(vb, 0x3b4) & word(c, 0x48))) return;
    const Mat4* world = &cam->local;
    if (s16(cam->joint) != kJointNone) {
        if (u64(cam->stamp) != u64(g_xform_stamp)) node_update_world(cam, g_xform_stamp);
        world = &cam->world;
    }
    Mat4 m = *world;
    if (u64(cam->_f0) < u64(cam->stamp)) {
        if (u32(g_007f0790) != 0) render::shadow_camera(&m);
        cam->_f0 = u64(cam->stamp);
        Mat4 inv;
        render::mat4_inverse_rigid(&inv, &m);
        cam->projection = inv;
        cam->dirty = u32(cam->dirty) | 1;
    }
    const Mat4& iv = cam->projection;
    const f32 a0 = iv.m[0], a1 = iv.m[1], a2 = iv.m[2];
    const f32 b0 = iv.m[4], b1 = iv.m[5], b2 = iv.m[6];
    const f32 c0 = iv.m[8], c1 = iv.m[9], c2 = iv.m[10];
    const f32 d0 = iv.m[12], d1 = iv.m[13], d2 = iv.m[14];
    auto* vf = reinterpret_cast<be<f32>*>(vb);
    for (ObjLink* l = c->active.get(); l; l = l->next.get()) {
        auto* v = reinterpret_cast<StencilVolume*>(obj_from_active_link(l));
        auto* batch = v->batch.get();
        auto* bh = reinterpret_cast<ObjHdr*>(batch);
        const s32 reserved = std::bit_cast<s32>(u32(*reinterpret_cast<be<u32>*>(g_007f43b8)));
        do {
            if (!(word(vb, 0x3b4) & u32(v->mask))) break;
            if (u32(v->mode) == 1 && !(u32(v->_138) & 1)) break;
            s32 need = 0;
            if (u32(batch->info->flags) & 0x20) need = s32((u32(batch->chain_bytes) + 0xf) >> 4);
            mem::Arena* arena = render::g_video.arena.get();
            const s32 room = (s32(addr_of(arena->hi.get()) - addr_of(arena->lo_start.get())) >> 4) - reserved;
            if (room < need) break;
            const f32 r = v->sphere[3];
            if (r == 0.0f) break;
            const f32 x = v->sphere[0], y = v->sphere[1], z = v->sphere[2];
            const f32 vz = std::fmaf(z, c2, std::fmaf(x, a2, y * b2)) + d2;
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
                ObjClass* bc = obj_class_by_index(u32(bh->id) & 0xffff);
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
            ObjClass* bc = obj_class_by_index(u32(bh->id) & 0xffff);
            bc->vt->deactivate(bc, bh);
        }
    }
}

}  // namespace gowc::engine
