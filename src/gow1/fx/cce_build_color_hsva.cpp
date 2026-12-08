// SuperMedo God of War Collection PC - decompiled GOW1: CCEBuildColorHSVA (vt 0x4d8b98).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceBuildColorHsva {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0xee581d0e
    SharedPtr<EvalBase> b;           // +0x0c  0x6577ae58
    SharedPtr<EvalBase> c;           // +0x14  0xdcb67730
    SharedPtr<EvalBase> d;           // +0x1c  0x1121166e
};
GOWC_OFFSET(CceBuildColorHsva, a, 0x04);
GOWC_OFFSET(CceBuildColorHsva, d, 0x1c);
GOWC_SIZE(CceBuildColorHsva, 0x24);

void cce_build_color_hsva_dtor(CceBuildColorHsva* self);
void cce_build_color_hsva_destroy(CceBuildColorHsva* self);
void cce_build_color_hsva_load(CceBuildColorHsva* self, EvalLoadCtx* ctx, u32 arg);
u32 cce_build_color_hsva_serialize(CceBuildColorHsva* self, EvalBinWriter* w, void* helper);

// @gow1 004d8b98 @gow2 00513858
const EvalVt g_cce_build_color_hsva_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_build_color_hsva_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_build_color_hsva_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_build_color_hsva_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_four_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_e49cbdeb),
        reinterpret_cast<EvalSlot>(cce_build_color_hsva_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_four_1c),
        reinterpret_cast<EvalSlot>(cce_build_color_hsva_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CCEBuildColorHSVA.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 00294fd8 @gow2 001b5828 @gow1 00290ee0 @gow2 001b1730
void cce_build_color_hsva_dtor(CceBuildColorHsva* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_build_color_hsva_vt);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 00292e0c @gow2 001b365c
void cce_build_color_hsva_destroy(CceBuildColorHsva* self) {
    cce_build_color_hsva_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b0b18 @gow2 001d1368
void cce_build_color_hsva_load(CceBuildColorHsva* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0xee581d0e) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x6577ae58) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xdcb67730) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else if (u32(key) == 0x1121166e) {
            bind_float_child(self->d, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029c470 @gow2 001bccc0
u32 cce_build_color_hsva_serialize(CceBuildColorHsva* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x24, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->c.px.get()) {
        eval_write_be_u32(img + 0x14, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->d.px.get()) {
        eval_write_be_u32(img + 0x1c, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
