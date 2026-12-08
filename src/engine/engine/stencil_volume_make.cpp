// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: a stencil volume (class 39, GOW2 class
// 0x22's level objects) made with its VU batch (moved from src/gow1/engine/stencil_volume.cpp;
// GOW2 asks class 0x17 for the batch where GOW1 asks class 28).
#include "gow1/engine/stencil_volume.h"

#include <initializer_list>

#include "gow1/engine/c13_part.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/heap_array.h"
#include "gow1/mem/heap.h"
#include "gow1/render/vu_batch.h"
#include "gowc/game.h"

extern "C" gowc::be<gowc::f32> g_006a24d4[3];   // the level sets' three distances (level_sets.cpp: 0, 16, 30)

namespace gowc::engine {

namespace {
be<u32>& word(void* p, u32 off) { return *reinterpret_cast<be<u32>*>(static_cast<u8*>(p) + off); }
}  // namespace

// The PS3 hands c13_part_base an empty array on the stack and destroys it right after, so the volume's
// class8 points at a dead stack slot (which nothing reads for this class). A host stack address does not
// fit the 32-bit field, so an empty array that stays alive stands in for it.
HeapArray g_empty_class8;

// @gow1 0019d060 @gow2 002947b0  the parts of the packed record set: the sums of their +0x1a and +0x1c counts
void stencil_volume_counts(const u8* def, be<s32>* first, be<s32>* second) {
    const s32 n = s32(u32(*reinterpret_cast<const be<u32>*>(def + 0x10)));
    const auto* table = reinterpret_cast<const be<u32>*>(def + u32(*reinterpret_cast<const be<u32>*>(def + 0x14)));
    s32 a = 0, b = 0;
    for (s32 i = 0; i < n; ++i) {
        const u8* e = def + u32(table[i]);
        b += u16(*reinterpret_cast<const be<u16>*>(e + 0x1c));
        a += u16(*reinterpret_cast<const be<u16>*>(e + 0x1a));
    }
    if (first) *first = a;
    if (second) *second = b;
}

// @gow1 0019d15c @gow2 002948ac  a class 28 batch with the "MAT_stencil" material: `per_batch` qwords per block, `batches`
// records; drawn after the opaque pass (bits 0x804 of both masks cleared)
render::VuBatch* stencil_volume_batch(StencilVolume*, s32 per_batch, s32 batches) {
    void* material = find_named("MAT_stencil");
    auto* d = static_cast<StencilBatchDef*>(mem::alloc(sizeof(StencilBatchDef)));
    d->def.id = GOWC_PICK(0x1c, 0x17);   // class 28 (GOW2 0x17), the VU batches
    d->def._04 = 0;
    heap_array_init(&d->class8, &g_class8_array_vt, 1);
    d->def.joint = 0;
    d->def.sub = 0x31;
    d->def.xform = 5;
    d->head_field = 0x44;
    d->_2c = 0x10;
    d->block_qwords = per_batch;
    d->records = batches;
    heap_array_push(&d->class8, addr_of(material));
    ObjClass* c = g_006cffd0[u16(u32(d->def.id) & 0xffff)].get();
    auto* b = reinterpret_cast<u8*>(c->vt->create(c, &d->def));
    word(b, 0x148) = 1;
    for (u32 off : {0xc0u, 0xc8u}) {
        auto* m = reinterpret_cast<be<u64>*>(b + off);
        *m = u64(*m) & ~0x804ull;
    }
    return reinterpret_cast<render::VuBatch*>(b);
}

// @gow1 0019d474 @gow2 00294bc4 @gow1 0019d608 @gow2 00294d58
void stencil_volume_construct(StencilVolume* v, const ObjDef* def) {
    heap_array_init(&g_empty_class8, &g_class8_array_vt, 0);
    c13_part_base(reinterpret_cast<C13Part*>(v), def, &g_empty_class8);
    heap_array_destruct(&g_empty_class8);
    be<s32> first = 0, second = 0;
    stencil_volume_counts(reinterpret_cast<const u8*>(def), &first, &second);
    const s32 records = s32(first) * 3;
    const s32 batches = records / 244 + 1;
    const s32 per_batch = records / batches;
    render::VuBatch* b = stencil_volume_batch(v, per_batch, batches);
    v->batch = b;
    v->per_batch = per_batch;
    v->info = ptr<render::VuBatchInfo>(word(b, 0x1c));
    v->batches = batches;
    v->lit = 0;
    v->_130 = f32(g_006a24d4[1]);
    v->_138 = 2;
    v->mode = 0;
    v->base[0] = 1.0f;
    v->base[3] = 0.0f;
    v->base[1] = 0.0f;
    v->base[2] = 0.0f;
    v->model = nullptr;
    v->_140 = 2.4f;
    v->_144 = 1.6f;
}

// @gow1 0038d544 @gow2 004265a0
ObjHdr* c27_alloc(ObjClass*, const ObjDef* def) {
    auto* v = static_cast<StencilVolume*>(mem::heap_alloc(mem::heap_current(), sizeof(StencilVolume), 0x10));
    stencil_volume_construct(v, def);
    return reinterpret_cast<ObjHdr*>(v);
}

// @gow1 001de440 @gow2 002d7444
ObjHdr* c1c_alloc(ObjClass*, const ObjDef* def) {
    auto* b = static_cast<render::VuBatch*>(mem::heap_alloc(mem::heap_current(), 0x150, 0x10));
    render::vu_batch_construct(b, reinterpret_cast<const render::VuBatchInfo*>(def));
    return reinterpret_cast<ObjHdr*>(b);
}

// @gow1 001de3f8 @gow2 002d73fc
void c1c_free(ObjClass*, ObjHdr* o) {
    if (!o) return;
    render::vu_batch_destruct(reinterpret_cast<render::VuBatch*>(o));
    mem::free(o);
}

}  // namespace gowc::engine
