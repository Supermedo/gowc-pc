// SuperMedo God of War Collection PC - decompiled GOW1: CCESplineCR4_color (vt 0x4d8b38).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceSplineCr4 {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> c[9];        // +0x04 .. +0x44
};
GOWC_OFFSET(CceSplineCr4, c[0], 0x04);
GOWC_SIZE(CceSplineCr4, 0x4c);

void cce_spline_cr4_dtor(CceSplineCr4* self);
void cce_spline_cr4_destroy(CceSplineCr4* self);
void cce_spline_cr4_load(CceSplineCr4* self, EvalLoadCtx* ctx, u32 arg);
u32 cce_spline_cr4_serialize(CceSplineCr4* self, EvalBinWriter* w, void* helper);

// @gow1 004d8b38 @gow2 005137f8
const EvalVt g_cce_spline_cr4_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_spline_cr4_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_spline_cr4_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_spline_cr4_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_nine_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_471a3631),
        reinterpret_cast<EvalSlot>(cce_spline_cr4_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_nine_1c),
        reinterpret_cast<EvalSlot>(cce_spline_cr4_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CCESplineCR4_color.\n";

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

// @gow1 00294614 @gow1 002947a0 @gow1 002936a8 @gow2 001b3ef8 @gow2 001b4e64
void cce_spline_cr4_dtor(CceSplineCr4* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_spline_cr4_vt);
    for (int i = 8; i >= 0; --i) release_eval(self->c[i]);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028fe58 @gow2 001b06a8
void cce_spline_cr4_destroy(CceSplineCr4* self) {
    cce_spline_cr4_dtor(self);
    mem::free_checked(self);
}

// @gow1 002af9a4 @gow2 001d01f4
void cce_spline_cr4_load(CceSplineCr4* self, EvalLoadCtx* ctx, u32 arg) {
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
        case 0x34ae15bb: bind_float_child(self->c[6], ctx, u16(size), arg); break;
        case 0x2daa129a: bind_color_child(self->c[7], ctx, u16(size), arg); break;
        case 0x19e91dd3: bind_float_child(self->c[8], ctx, u16(size), arg); break;
        default:
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
            break;
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029b948 @gow2 001bc198
u32 cce_spline_cr4_serialize(CceSplineCr4* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x4c, w, helper);
    u8* img = w->buf.get() + start;
    static const u32 kOff[] = {4, 0xc, 0x14, 0x1c, 0x24, 0x2c, 0x34, 0x3c, 0x44};
    for (int i = 0; i < 9; ++i) {
        if (EvalBase* child = self->c[i].px.get()) {
            eval_write_be_u32(img + kOff[i], eval_serialize_child_tag(child, w, helper));
        }
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
