// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the trail's object slots (moved from
// src/gow1/engine/trail.cpp). GOW2's are the same code with its Trail layout (trail.h); each game's
// g_trail_vt (GOW1 0x4d49e0 in trail.cpp, GOW2 0x5156d8 in src/gow2/engine/trail2.cpp) and trail_reset (GOW1
// 0x149808, GOW2 0x23bff0) are its own.
#include "gow1/engine/trail.h"
#include "gow1/engine/c30_factory.h"
#include "gow1/mem/heap.h"
#include "gow1/render/vu_batch.h"

namespace gowc::engine {

extern const C30ObjVt g_trail_vt;

namespace {
ObjClass* batch_class(render::VuBatch* b) { return obj_class_of(reinterpret_cast<ObjHdr*>(b)); }
bool batch_active(render::VuBatch* b) { return (u16(reinterpret_cast<ObjHdr*>(b)->state) & kObjStateActive) != 0; }
}  // namespace

// @gow1 00149d44 @gow2 0023c5e4  slot 8: the batch activated with the trail
void trail_on_activate(u8* o) {
    auto* t = reinterpret_cast<Trail*>(o);
    render::VuBatch* b = t->batch.get();
    if (batch_active(b)) return;
    ObjClass* c = batch_class(b);
    c->vt->activate(c, reinterpret_cast<ObjHdr*>(b));
}

// @gow1 0014a0e8 @gow2 0023c56c  slot 0xc: emptied, and the batch deactivated
void trail_on_deactivate(u8* o) {
    auto* t = reinterpret_cast<Trail*>(o);
    trail_reset(t);
    render::VuBatch* b = t->batch.get();
    if (!batch_active(b)) return;
    ObjClass* c = batch_class(b);
    c->vt->deactivate(c, reinterpret_cast<ObjHdr*>(b));
}

// @gow1 0014af78 @gow1 0014a700 @gow2 0023d7ec @gow2 0023cf90  the batch deactivated (when active) and destroyed, its definition and the trail's buffers
// freed, then the base class
void trail_dtor(u8* o) {
    auto* t = reinterpret_cast<Trail*>(o);
    t->vt = &g_trail_vt;
    render::VuBatch* b = t->batch.get();
    auto* def = reinterpret_cast<TrailBatchDef*>(b->info.get());
    if (batch_active(b)) {
        ObjClass* c = batch_class(b);
        c->vt->deactivate(c, reinterpret_cast<ObjHdr*>(b));
        b = t->batch.get();
    }
    ObjClass* c = batch_class(b);
    c->vt->destroy(c, reinterpret_cast<ObjHdr*>(b));
    if (def) {
        heap_array_destruct(&def->class8);
        mem::free_checked(def);
    }
    if (t->ages) mem::free_checked(t->ages.get());
    trail_ring_free(&t->ring);
    t->vt = &g_c30_obj_base_vt;
    c30_obj_base_dtor(o);
}

// @gow1 0014a860 @gow2 0023d0f0  the destructor, then freed
void trail_destroy(u8* o) {
    trail_dtor(o);
    mem::free(o);
}

}  // namespace gowc::engine
