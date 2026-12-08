// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2 (same code): class slots the frame runs (update_all,
// the render sets' frame begin / end, deactivate_pending). Moved from gow1/engine/world_class.cpp, level_sets.cpp,
// material_pages.cpp and camera.cpp so gow2 builds them.
#include "gowc/types.h"
#include "gow1/engine/object.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/world_level.h"
#include "gow1/mem/heap.h"

extern gowc::be<gowc::u32> g_006a2508;   // the class being updated (1 once an animation player ran)

namespace gowc::engine {

// @gow1 00135c54 @gow2 0022867c
void class3_update_all(ObjClass* c) {
    reinterpret_cast<Class3Set*>(c)->late_count = 0;
    g_006a2508 = 1;
    world_update_all(c);
}


ObjClass* base_level(ObjClass* c);   // class_set.cpp
// @gow1 001d7adc @gow2 002d0d08  class 30's update_all: the class being updated is noted (30; GOW2 25, its number
// for the same class), then its default level's
void c30_set_update_all(ObjClass* c) {
    g_006a2508 = GOWC_PICK(30u, 0x19u);
    ObjClass* l = base_level(c);
    l->vt->update_all(l);
}

// @gow1 0018780c @gow2 0027ca80
void render_level_frame_begin(ObjClass* level) {
    for (ObjLink* l = level->active.get(); l;) {
        ObjHdr* h = obj_from_active_link(l);
        l = l->next.get();
        if (u16(h->state) & (kObjStateKill | kObjStateDestroy)) {
            level->vt->deactivate(level, h);
            continue;
        }
        ObjClass* sub = sub_of_hdr(h);
        if (u32(sub->active_count) != 0) static_cast<const RenderServerVt*>(sub->vt.get())->frame_begin(sub);
    }
}
// @gow1 001878f4 @gow2 0027c9e8  (no state check here)
void render_level_frame_end(ObjClass* level) {
    for (ObjLink* l = level->active.get(); l;) {
        ObjClass* sub = sub_of_hdr(obj_from_active_link(l));
        l = l->next.get();
        if (u32(sub->active_count) != 0) static_cast<const RenderServerVt*>(sub->vt.get())->frame_end(sub);
    }
}

// @gow1 00187aa0 @gow2 0027cda0  (moved from gow1/engine/level_sets.cpp; GOW2 differs only in world_class()) each live sub-level's update_all, run inside the world level it was made in and as its
// class's current level (entered through slot 0x40, left through 0x44 when it was not already)
void render_level_update_all(ObjClass* level) {
    ObjClass* world = world_class();
    bool entered = false;
    u32 cur = world->vt->slot_48(world);
    for (ObjLink* l = level->active.get(); l;) {
        ObjHdr* h = obj_from_active_link(l);
        l = l->next.get();
        auto* sub = static_cast<LevelObj*>(sub_of_hdr(h));
        if (u32(sub->active_count) == 0) continue;
        ObjClass* parent = sub->parent.get();
        if (cur != addr_of(parent)) {
            if (entered) world->vt->slot_44(world);   // the previous world level left
            entered = true;
            ObjClass* pm = g_006cffd0[obj_class(parent->hdr.id)];
            pm->vt->slot_40(pm, &parent->hdr);
        }
        ObjClass* m = g_006cffd0[obj_class(h->id)];
        if (m->vt->slot_48(m) == addr_of(sub)) {
            sub->vt->update_all(sub);
        } else {
            m->vt->slot_40(m, h);
            sub->vt->update_all(sub);
            m->vt->slot_44(m);
        }
        cur = addr_of(parent);
    }
    if (entered) world->vt->slot_44(world);
}
// @gow1 0038946c @gow2 00421c0c
void render_set_frame_begin(ObjClass* c) { render_level_frame_begin(sub_at(set(c), lset(c)->base_slot)); }
// @gow1 0038955c @gow2 00421cfc
void render_set_frame_end(ObjClass* c) { render_level_frame_end(sub_at(set(c), lset(c)->base_slot)); }

ModelPass g_model_pass;   // @gow1 006a20e8 @gow2 007f3f70

// @gow1 00191a2c @gow2 00287ca4  class 15's update_all: the model pass reset (its scratch the frame scratch, the class being
// updated 2), then its server's update_all
void c0f_set_update_all(ObjClass* c) {
    g_model_pass._00 = 0;
    g_006a2508 = 2;
    g_model_pass.scratch = static_cast<u8*>(mem::g_mem.scratch.get());
    ObjClass* sub = sub_at(set(c), lset(c)->base_slot);
    sub->vt->update_all(sub);
}


// @gow1 0018c490 @gow2 00281950  class 8's default level update_all: each live sub-level's objects (no parent switching)
void c8_level_update_all(ObjClass* c) {
    for (ObjLink* l = c->active.get(); l;) {
        ObjHdr* h = obj_from_active_link(l);
        l = l->next.get();
        const u16 st = h->state;
        if (st & kObjStatePaused) continue;
        if (st & (kObjStateKill | kObjStateDestroy)) {
            c->vt->deactivate(c, h);
            continue;
        }
        ObjClass* sub = sub_of_hdr(h);
        if (u32(sub->active_count) != 0) sub->vt->update_all(sub);
    }
}


// @gow1 0016f464 @gow2 00265054
// (identical copies: @gow1 00185df0 @gow2 0027b968  @gow1 00188b14 @gow2 0027dcd8  @gow1 001d1cf0 @gow2 002be16c  @gow1 001e71a0 @gow2 002e01f0  @gow1 001de5fc @gow2 002d7600)
void obj_class_deactivate_pending(ObjClass* c) {
    // the active list links point at each object's ObjHdr::next
    u8* link = reinterpret_cast<u8*>(c->active.get());
    while (link) {
        auto* o = reinterpret_cast<ObjHdr*>(link - 8);
        link = reinterpret_cast<u8*>(o->next.get());
        u16 st = o->state;
        if (!(st & 0x10) && (st & 3)) c->vt->deactivate(c, o);
    }
}

}  // namespace gowc::engine
