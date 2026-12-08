// SuperMedo God of War Collection PC - decompiled GOW1: CFESpline_float (vt 0x4d9318).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::component {
void eval_input_slot_serialize_vec(gowc::fx::EvalInputSlot* slot, gowc::fx::EvalBinWriter* w, u32 hdr_off);
void eval_input_slot_read_reuse(gowc::fx::EvalInputSlot* slot, gowc::core::Reader* r);
}

namespace gowc::component {
void eval_input_slot_clear(fx::EvalInputSlot* slot);   // 0x2eb064 / 0x2eb5ec
}

namespace gowc::fx {


struct CfeSplineFloat {
    bep<const void> vt;         // +0x00
    EvalInputSlot slot;         // +0x04  0x97c93f7c
    SharedPtr<EvalBase> child;  // +0x24  0x19e91dd3 float
};
GOWC_OFFSET(CfeSplineFloat, slot, 0x04);
GOWC_OFFSET(CfeSplineFloat, child, 0x24);
GOWC_SIZE(CfeSplineFloat, 0x2c);

void cfe_spline_float_dtor(CfeSplineFloat* self);
void cfe_spline_float_destroy(CfeSplineFloat* self);
void cfe_spline_float_load(CfeSplineFloat* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_spline_float_serialize(CfeSplineFloat* self, EvalBinWriter* w, void* helper);

// @gow1 004d9318 @gow2 00513fd8
const EvalVt g_cfe_spline_float_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_spline_float_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_spline_float_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_spline_float_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at24),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_1bb90d00),
        reinterpret_cast<EvalSlot>(cfe_spline_float_serialize),
        reinterpret_cast<EvalSlot>(cfe_spline_float_range),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_at24),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_spline_slot_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CFESpline_float.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 002bc3d4 @gow2 001dcc24 @gow1 002aa528 @gow2 001cad78
void cfe_spline_float_dtor(CfeSplineFloat* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_spline_float_vt);
    release_eval(self->child);
    component::eval_input_slot_clear(&self->slot);
    self->vt = &g_eval_base_vt;
}

// @gow1 002aa4b4 @gow2 001cad04
void cfe_spline_float_destroy(CfeSplineFloat* self) {
    cfe_spline_float_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b8380 @gow2 001d8bd0
void cfe_spline_float_load(CfeSplineFloat* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x97c93f7c) {
            component::eval_input_slot_read_reuse(&self->slot, r);
        } else if (u32(key) == 0x19e91dd3) {
            bind_float_child(self->child, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 002a2da0 @gow2 001c35f0
u32 cfe_spline_float_serialize(CfeSplineFloat* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x2c, w, helper);
    component::eval_input_slot_serialize_vec(&self->slot, w, start + 4);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->child.px.get()) {
        eval_write_be_u32(img + 0x24, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
