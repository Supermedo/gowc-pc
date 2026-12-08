// SuperMedo God of War Collection PC - decompiled GOW1: the member-ring managers' own pause / resume: like obj_class_pause_all / resume_all, over the ring at +0x24 (server_class.cpp's Server::members)
// instead of the active list; the pooled manager base's destructor; and a render server piece with
// no caller left in GOW1: every view of the viewport list zoomed about the screen centre.
#include <cmath>

#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/view.h"

extern "C" gowc::u8 g_006a0fe4[8];   // the viewport list head {next, prev} (game_init.cpp)

namespace gowc::engine {

namespace {
ObjLink* ring_of(ObjClass* c) { return reinterpret_cast<ObjLink*>(reinterpret_cast<u8*>(c) + 0x24); }
ObjHdr* hdr_at(ObjLink* l) { return l ? reinterpret_cast<ObjHdr*>(reinterpret_cast<u8*>(l) - 8) : nullptr; }
}  // namespace

// @gow1 0038b780 @gow2 00423924  every member resumed (kObjStatePaused cleared)
void ring_resume_all(ObjClass* c) {
    ObjLink* head = ring_of(c);
    for (ObjLink* l = head->next.get(); l != head; l = l->next.get()) {
        ObjHdr* o = hdr_at(l);   // (a null link is read through as on the PS3)
        o->state = u16(u16(o->state) & ~kObjStatePaused);
    }
}

// @gow1 0038b7c4 @gow2 00423968  every member still new (0x20) paused
void ring_pause_all(ObjClass* c) {
    ObjLink* head = ring_of(c);
    for (ObjLink* l = head->next.get(); l != head; l = l->next.get()) {
        ObjHdr* o = hdr_at(l);
        const u16 s = o->state;
        o->state = u16(s | ((s >> 1) & kObjStatePaused));
    }
}

// @gow1 0037fb44 @gow2 00411270  the pooled manager base 0x4d4380's destructor: its ring (+0x3c) of 12-byte nodes back to
// pool_12, the ring empty, then the root table
void pooled_dtor(ObjClass* c) {
    const u32 head = addr_of(c) + 0x3c;
    for (u32 n = *ptr<be<u32>>(head); n != head;) {
        const u32 next = *ptr<be<u32>>(n);
        mem::pool_free(mem::g_heaps.pool_12.get(), ptr<void>(n));
        n = next;
    }
    *ptr<be<u32>>(head + 4) = head;
    *ptr<be<u32>>(head) = head;
    c->vt = &g_obj_class_root_vt;
}

// @gow1 0037faa8 @gow2 004111d4  and freed
void pooled_destroy(ObjClass* c) {
    pooled_dtor(c);
    mem::free_checked(c);
}

namespace {
struct ViewportLink {
    bep<ViewportLink> next;     // 0x00
    bep<ViewportLink> prev;     // 0x04
    bep<render::View> view;     // 0x08
};
}  // namespace

// Each listed view's viewport scaled by `scale` about the screen centre (0.5, 0.5) with aspect scale 1,
// and its +0x3a4 word set to `tag`
// @gow1 0018a59c
void viewports_scale(f32 scale, u32 tag) {
    auto* head = reinterpret_cast<ViewportLink*>(g_006a0fe4);
    for (ViewportLink* l = head->next.get(); l != head; l = l->next.get()) {
        render::View* v = l->view.get();
        const f32 x0 = std::fmaf(f32(v->vp_x0) - 0.5f, scale, 0.5f);
        const f32 y0 = std::fmaf(scale, f32(v->vp_y0) - 0.5f, 0.5f);
        const f32 x1 = std::fmaf(scale, f32(v->vp_x1) - 0.5f, 0.5f);
        const f32 y1 = std::fmaf(scale, f32(v->vp_y1) - 0.5f, 0.5f);
#if GOWC_GAME == 2
        render::view_set_viewport(x0, y0, x1, y1, v->fov_scale, 1.0f, v);   // (GOW2 partner not found yet)
#else
        render::view_set_viewport(x0, y0, x1, y1, 1.0f, v);
#endif
        v->_3a4 = tag;
    }
}

}  // namespace gowc::engine
