// SuperMedo God of War Collection PC - decompiled GOW1: CCEScaleIA_color (vt 0x4d8c58).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceScaleIa {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0xf682af11 color
    SharedPtr<EvalBase> b;           // +0x0c  0xdf953f16 float
    SharedPtr<EvalBase> c;           // +0x14  0x0b2a1172 float
};
GOWC_OFFSET(CceScaleIa, a, 0x04);
GOWC_OFFSET(CceScaleIa, c, 0x14);
GOWC_SIZE(CceScaleIa, 0x1c);

void cce_scale_ia_dtor(CceScaleIa* self);
void cce_scale_ia_destroy(CceScaleIa* self);
void cce_scale_ia_load(CceScaleIa* self, EvalLoadCtx* ctx, u32 arg);
u32 cce_scale_ia_serialize(CceScaleIa* self, EvalBinWriter* w, void* helper);

// @gow1 004d8c58 @gow2 00513918
const EvalVt g_cce_scale_ia_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_scale_ia_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_scale_ia_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_scale_ia_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_218f68f5),
        reinterpret_cast<EvalSlot>(cce_scale_ia_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_1c),
        reinterpret_cast<EvalSlot>(cce_scale_ia_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CCEScaleIA_color.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

static void bind_color_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 0x14, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_color_vt);
}

// @gow1 00291fe8 @gow2 001b2838 @gow1 00293f60 @gow2 001b47b0
void cce_scale_ia_dtor(CceScaleIa* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_scale_ia_vt);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 00291d84 @gow2 001b25d4
void cce_scale_ia_destroy(CceScaleIa* self) {
    cce_scale_ia_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b13b4 @gow2 001d1c04
void cce_scale_ia_load(CceScaleIa* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0xf682af11) {
            bind_color_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xdf953f16) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0x0b2a1172) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029cf30 @gow2 001bd780
u32 cce_scale_ia_serialize(CceScaleIa* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x1c, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->c.px.get()) {
        eval_write_be_u32(img + 0x14, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
