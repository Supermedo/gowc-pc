// SuperMedo God of War Collection PC - decompiled GOW1: CCESpline_color (vt 0x4d8bf8).
// Registry factory (map 4, hash 0xb44a1b7c): allocate, clear four input slots, run the property loader.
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


struct CceSplineColor {
    bep<const void> vt;            // +0x00
    EvalInputSlot slots[4];        // +0x04, +0x24, +0x44, +0x64
    SharedPtr<EvalBase> extra;     // +0x84  0x19e91dd3 float
};
GOWC_OFFSET(CceSplineColor, extra, 0x84);
GOWC_SIZE(CceSplineColor, 0x8c);

void cce_spline_color_dtor(CceSplineColor* self);
void cce_spline_color_destroy(CceSplineColor* self);
void cce_spline_color_load(CceSplineColor* self, EvalLoadCtx* ctx, u32 arg);
u32 cce_spline_color_serialize(CceSplineColor* self, EvalBinWriter* w, void* helper);

// @gow1 004d8bf8 @gow2 005138b8
const EvalVt g_cce_spline_color_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_spline_color_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_spline_color_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_spline_color_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at84),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_b44a1b7c),
        reinterpret_cast<EvalSlot>(cce_spline_color_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_at84),
        reinterpret_cast<EvalSlot>(cce_spline_color_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CCESpline_color.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 002870b0 @gow2 001a7900
CceSplineColor* cce_spline_color_create(void* a, u32 key, void* b) {
    auto* self = static_cast<CceSplineColor*>(mem::alloc(0x8c));
    self->vt = reinterpret_cast<const void*>(&g_cce_spline_color_vt);
    component::eval_input_slot_construct(&self->slots[0], 0, nullptr, nullptr);
    component::eval_input_slot_construct(&self->slots[1], 0, nullptr, nullptr);
    component::eval_input_slot_construct(&self->slots[2], 0, nullptr, nullptr);
    component::eval_input_slot_construct(&self->slots[3], 0, nullptr, nullptr);
    self->extra.px = nullptr;
    self->extra.pn = nullptr;

    EvalLoadCtx ctx;
    ctx.reader = a;
    ctx.factories = b;
    ctx.flags = 0;
    cce_spline_color_load(self, &ctx, key);
    return self;
}

// @gow1 0029160c @gow2 001b1e5c @gow1 00291740 @gow2 001b1f90
void cce_spline_color_dtor(CceSplineColor* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_spline_color_vt);
    release_eval(self->extra);
    component::eval_input_slot_clear(&self->slots[3]);
    component::eval_input_slot_clear(&self->slots[2]);
    component::eval_input_slot_clear(&self->slots[1]);
    component::eval_input_slot_clear(&self->slots[0]);
    self->vt = &g_eval_base_vt;
}

// @gow1 002914cc @gow2 001b1d1c
void cce_spline_color_destroy(CceSplineColor* self) {
    cce_spline_color_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b104c @gow2 001d189c
void cce_spline_color_load(CceSplineColor* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x5767df55) {
            component::eval_input_slot_read_reuse(&self->slots[0], r);
        } else if (u32(key) == 0x3aba3bbe) {
            component::eval_input_slot_read_reuse(&self->slots[1], r);
        } else if (u32(key) == 0x4ad0cf31) {
            component::eval_input_slot_read_reuse(&self->slots[2], r);
        } else if (u32(key) == 0xd3d99e8b) {
            component::eval_input_slot_read_reuse(&self->slots[3], r);
        } else if (u32(key) == 0x19e91dd3) {
            bind_float_child(self->extra, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029ca60 @gow2 001bd2b0
u32 cce_spline_color_serialize(CceSplineColor* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x8c, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->extra.px.get()) {
        eval_write_be_u32(img + 0x84, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
