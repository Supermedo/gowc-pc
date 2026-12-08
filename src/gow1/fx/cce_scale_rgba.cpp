// SuperMedo God of War Collection PC - decompiled GOW1: CCEScaleRGBA_color (vt 0x4d8c88).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceScaleRgba {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0xf682af11 color
    SharedPtr<EvalBase> b;           // +0x0c  0x2d870a80 float
};
GOWC_OFFSET(CceScaleRgba, a, 0x04);
GOWC_OFFSET(CceScaleRgba, b, 0x0c);
GOWC_SIZE(CceScaleRgba, 0x14);

void cce_scale_rgba_dtor(CceScaleRgba* self);
void cce_scale_rgba_destroy(CceScaleRgba* self);
void cce_scale_rgba_load(CceScaleRgba* self, EvalLoadCtx* ctx, u32 arg);
u32 cce_scale_rgba_serialize(CceScaleRgba* self, EvalBinWriter* w, void* helper);

// @gow1 004d8c88 @gow2 00513948
const EvalVt g_cce_scale_rgba_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_scale_rgba_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_scale_rgba_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_scale_rgba_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_b44fb946),
        reinterpret_cast<EvalSlot>(cce_scale_rgba_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c),
        reinterpret_cast<EvalSlot>(cce_scale_rgba_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CCEScaleRGBA_color.\n";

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

// @gow1 002923f8 @gow2 001b2c48 @gow1 002925a4 @gow2 001b2df4
void cce_scale_rgba_dtor(CceScaleRgba* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_scale_rgba_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 00292240 @gow2 001b2a90
void cce_scale_rgba_destroy(CceScaleRgba* self) {
    cce_scale_rgba_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b1810 @gow2 001d2060
void cce_scale_rgba_load(CceScaleRgba* self, EvalLoadCtx* ctx, u32 arg) {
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
        } else if (u32(key) == 0x2d870a80) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029d270 @gow2 001bdac0
u32 cce_scale_rgba_serialize(CceScaleRgba* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x14, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
