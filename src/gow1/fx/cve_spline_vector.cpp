// SuperMedo God of War Collection PC - decompiled GOW1: CVESpline_vector (vt 0x4d8da8).
// Registry factory (map 5, hash 0x9bd933c3): allocate, clear three input slots, run the property loader.
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::component {
void eval_input_slot_read_reuse(gowc::fx::EvalInputSlot* slot, gowc::core::Reader* r);
}

namespace gowc::component {
void eval_input_slot_clear(fx::EvalInputSlot* slot);   // 0x2eb064 / 0x2eb5ec
void eval_input_slot_construct(fx::EvalInputSlot* slot, u8 flag, void* a, void* b);   // 0x2ed3fc / 0x2ed428
}

namespace gowc::fx {


struct CveSplineVector {
    bep<const void> vt;            // +0x00
    EvalInputSlot slots[3];        // +0x04, +0x24, +0x44
    SharedPtr<EvalBase> extra;     // +0x64
};
GOWC_OFFSET(CveSplineVector, extra, 0x64);
GOWC_SIZE(CveSplineVector, 0x6c);

void cve_spline_vector_dtor(CveSplineVector* self);
void cve_spline_vector_destroy(CveSplineVector* self);
void cve_spline_vector_load(CveSplineVector* self, EvalLoadCtx* ctx, u32 arg);
u32 cve_spline_vector_serialize(CveSplineVector* self, EvalBinWriter* w, void* helper);

// @gow1 004d8da8 @gow2 00513a68
const EvalVt g_cve_spline_vector_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_spline_vector_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_spline_vector_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_spline_vector_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at64),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_9bd933c3),
        reinterpret_cast<EvalSlot>(cve_spline_vector_serialize),
        reinterpret_cast<EvalSlot>(cve_spline_vector_range),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_at64),
        reinterpret_cast<EvalSlot>(cve_spline_vector_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CVESpline_vector.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 00286fa4 @gow2 001a77f4
CveSplineVector* cve_spline_vector_create(void* a, u32 key, void* b) {
    auto* self = static_cast<CveSplineVector*>(mem::alloc(0x6c));
    self->vt = reinterpret_cast<const void*>(&g_cve_spline_vector_vt);
    component::eval_input_slot_construct(&self->slots[0], 0, nullptr, nullptr);
    component::eval_input_slot_construct(&self->slots[1], 0, nullptr, nullptr);
    component::eval_input_slot_construct(&self->slots[2], 0, nullptr, nullptr);
    self->extra.px = nullptr;
    self->extra.pn = nullptr;

    EvalLoadCtx ctx;
    ctx.reader = a;
    ctx.factories = b;
    ctx.flags = 0;
    cve_spline_vector_load(self, &ctx, key);
    return self;
}

// @gow1 0028d558 @gow2 001adda8 @gow1 0028d67c @gow2 001adecc
void cve_spline_vector_dtor(CveSplineVector* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_spline_vector_vt);
    release_eval(self->extra);
    component::eval_input_slot_clear(&self->slots[2]);
    component::eval_input_slot_clear(&self->slots[1]);
    component::eval_input_slot_clear(&self->slots[0]);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028d428 @gow2 001adc78
void cve_spline_vector_destroy(CveSplineVector* self) {
    cve_spline_vector_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b27e8 @gow2 001d3038
void cve_spline_vector_load(CveSplineVector* self, EvalLoadCtx* ctx, u32 arg) {
    auto* r = static_cast<core::Reader*>(ctx->reader.get());
    be<u16> count;
    core::reader_read(r, &count, 2);
    if (u16(count) == 0) return;
    u32 i = 0;
    do {
        be<u32> key;
        be<u16> size;
        core::reader_read(r, &key, 4);
        core::reader_read(r, &size, 2);
        if (u32(key) == 0xb7b2364b) {
            component::eval_input_slot_read_reuse(&self->slots[0], r);
        } else if (u32(key) == 0xc0b506dd) {
            component::eval_input_slot_read_reuse(&self->slots[1], r);
        } else if (u32(key) == 0x59bc5767) {
            component::eval_input_slot_read_reuse(&self->slots[2], r);
        } else if (u32(key) == 0x19e91dd3) {
            bind_float_child(self->extra, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029e200 @gow2 001bea50
u32 cve_spline_vector_serialize(CveSplineVector* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x6c, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->extra.px.get()) {
        eval_write_be_u32(img + 0x64, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
