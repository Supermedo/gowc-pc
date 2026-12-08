// SuperMedo God of War Collection PC - decompiled GOW1: CFESmoothStep_float (vt 0x4d88c8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CfeSmoothStep {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x19e91dd3
    SharedPtr<EvalBase> b;           // +0x0c  0x2d870a80
};
GOWC_OFFSET(CfeSmoothStep, a, 0x04);
GOWC_OFFSET(CfeSmoothStep, b, 0x0c);
GOWC_SIZE(CfeSmoothStep, 0x14);

void cfe_smooth_step_dtor(CfeSmoothStep* self);
void cfe_smooth_step_destroy(CfeSmoothStep* self);
void cfe_smooth_step_load(CfeSmoothStep* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_smooth_step_serialize(CfeSmoothStep* self, EvalBinWriter* w, void* helper);

// @gow1 004d88c8 @gow2 00513588
const EvalVt g_cfe_smooth_step_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_smooth_step_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_smooth_step_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_smooth_step_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_f4db3ba2),
        reinterpret_cast<EvalSlot>(cfe_smooth_step_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_smoothstep_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 002bb8b4 @gow2 001dc104 @gow1 002bae60 @gow2 001db6b0
void cfe_smooth_step_dtor(CfeSmoothStep* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_smooth_step_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 002ba93c @gow2 001db18c
void cfe_smooth_step_destroy(CfeSmoothStep* self) {
    cfe_smooth_step_dtor(self);
    mem::free_checked(self);
}

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CFESmoothStep_float.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 002ad7dc @gow2 001ce02c
void cfe_smooth_step_load(CfeSmoothStep* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x19e91dd3) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x2d870a80) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00298b48 @gow2 001b9398
u32 cfe_smooth_step_serialize(CfeSmoothStep* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x14, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
