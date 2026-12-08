// SuperMedo God of War Collection PC - decompiled GOW1: CCESplineCR3_color (vt 0x4d8b68).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceSplineCr3 {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> c[7];        // +0x04 .. +0x34
};
GOWC_OFFSET(CceSplineCr3, c[0], 0x04);
GOWC_SIZE(CceSplineCr3, 0x3c);

void cce_spline_cr3_dtor(CceSplineCr3* self);
void cce_spline_cr3_destroy(CceSplineCr3* self);
void cce_spline_cr3_load(CceSplineCr3* self, EvalLoadCtx* ctx, u32 arg);
u32 cce_spline_cr3_serialize(CceSplineCr3* self, EvalBinWriter* w, void* helper);

// @gow1 004d8b68 @gow2 00513828
const EvalVt g_cce_spline_cr3_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_spline_cr3_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_spline_cr3_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_spline_cr3_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_seven_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_82bd08bf),
        reinterpret_cast<EvalSlot>(cce_spline_cr3_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_seven_1c),
        reinterpret_cast<EvalSlot>(cce_spline_cr3_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CCESplineCR3_color.\n";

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

// @gow1 00295534 @gow2 001b5d84 @gow1 002909d8 @gow2 001b1228
void cce_spline_cr3_dtor(CceSplineCr3* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_spline_cr3_vt);
    for (int i = 6; i >= 0; --i) release_eval(self->c[i]);
    self->vt = &g_eval_base_vt;
}

// @gow1 002904c4 @gow2 001b0d14
void cce_spline_cr3_destroy(CceSplineCr3* self) {
    cce_spline_cr3_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b0358 @gow2 001d0ba8
void cce_spline_cr3_load(CceSplineCr3* self, EvalLoadCtx* ctx, u32 arg) {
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
        switch (u32(key)) {
        case 0x44c4e134: bind_float_child(self->c[0], ctx, u16(size), arg); break;
        case 0x5dc0e615: bind_color_child(self->c[1], ctx, u16(size), arg); break;
        case 0xddcdb08e: bind_float_child(self->c[2], ctx, u16(size), arg); break;
        case 0xc4c9b7af: bind_color_child(self->c[3], ctx, u16(size), arg); break;
        case 0xaaca8018: bind_float_child(self->c[4], ctx, u16(size), arg); break;
        case 0xb3ce8739: bind_color_child(self->c[5], ctx, u16(size), arg); break;
        case 0x19e91dd3: bind_float_child(self->c[6], ctx, u16(size), arg); break;
        default:
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
            break;
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029be70 @gow2 001bc6c0
u32 cce_spline_cr3_serialize(CceSplineCr3* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x3c, w, helper);
    u8* img = w->buf.get() + start;
    static const u32 kOff[] = {4, 0xc, 0x14, 0x1c, 0x24, 0x2c, 0x34};
    for (int i = 0; i < 7; ++i) {
        if (EvalBase* child = self->c[i].px.get()) {
            eval_write_be_u32(img + kOff[i], eval_serialize_child_tag(child, w, helper));
        }
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
