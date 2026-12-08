// SuperMedo God of War Collection PC - decompiled GOW1: CCEInterpolateSpeed_color (vt 0x4d8898).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceInterpolateSpeed {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x5eb87a8b color
    SharedPtr<EvalBase> b;           // +0x0c  0x38b17551 color
    SharedPtr<EvalBase> c;           // +0x14  0xcee7d1f2 float
    u8 _1c[8];                       // serialized as 0x24-byte image
};
GOWC_OFFSET(CceInterpolateSpeed, a, 0x04);
GOWC_OFFSET(CceInterpolateSpeed, c, 0x14);
GOWC_SIZE(CceInterpolateSpeed, 0x24);

void cce_interpolate_speed_dtor(CceInterpolateSpeed* self);
void cce_interpolate_speed_destroy(CceInterpolateSpeed* self);
void cce_interpolate_speed_load(CceInterpolateSpeed* self, EvalLoadCtx* ctx, u32 arg);
u32 cce_interpolate_speed_serialize(CceInterpolateSpeed* self, EvalBinWriter* w, void* helper);

// @gow1 004d8898 @gow2 00513558
const EvalVt g_cce_interpolate_speed_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_interpolate_speed_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_interpolate_speed_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_interpolate_speed_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_d07a7e67),
        reinterpret_cast<EvalSlot>(cce_interpolate_speed_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_color_stamp_write),
        reinterpret_cast<EvalSlot>(cce_interpolate_speed_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CCEInterpolateSpeed_color.\n";

static void bind_color_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 0x14, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_color_vt);
}

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 002962c0 @gow2 001b6b10 @gow1 002ba11c @gow2 001da96c
void cce_interpolate_speed_dtor(CceInterpolateSpeed* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_interpolate_speed_vt);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 002b9354 @gow2 001d9ba4
void cce_interpolate_speed_destroy(CceInterpolateSpeed* self) {
    cce_interpolate_speed_dtor(self);
    mem::free_checked(self);
}

// @gow1 002ad37c @gow2 001cdbcc
void cce_interpolate_speed_load(CceInterpolateSpeed* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x5eb87a8b) {
            bind_color_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x38b17551) {
            bind_color_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xcee7d1f2) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 002987c8 @gow2 001b9018
u32 cce_interpolate_speed_serialize(CceInterpolateSpeed* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x24, w, helper);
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
