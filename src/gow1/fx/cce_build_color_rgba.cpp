// SuperMedo God of War Collection PC - decompiled GOW1: CCEBuildColorRGBA (vt 0x4d8ce8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceBuildColorRgba {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x5767df55
    SharedPtr<EvalBase> b;           // +0x0c  0x3aba3bbe
    SharedPtr<EvalBase> c;           // +0x14  0x4ad0cf31
    SharedPtr<EvalBase> d;           // +0x1c  0xd3d99e8b
};
GOWC_OFFSET(CceBuildColorRgba, a, 0x04);
GOWC_OFFSET(CceBuildColorRgba, d, 0x1c);
GOWC_SIZE(CceBuildColorRgba, 0x24);

void cce_build_color_rgba_dtor(CceBuildColorRgba* self);
void cce_build_color_rgba_destroy(CceBuildColorRgba* self);
void cce_build_color_rgba_load(CceBuildColorRgba* self, EvalLoadCtx* ctx, u32 arg);
u32 cce_build_color_rgba_serialize(CceBuildColorRgba* self, EvalBinWriter* w, void* helper);

// @gow1 004d8ce8 @gow2 005139a8
const EvalVt g_cce_build_color_rgba_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_build_color_rgba_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_build_color_rgba_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_build_color_rgba_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_four_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_eeb9d6e9),
        reinterpret_cast<EvalSlot>(cce_build_color_rgba_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_four_1c),
        reinterpret_cast<EvalSlot>(cce_build_color_rgba_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CCEBuildColorRGBA.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 002927b4 @gow2 001b3004 @gow1 00292ab8 @gow2 001b3308
void cce_build_color_rgba_dtor(CceBuildColorRgba* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_build_color_rgba_vt);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 00295d4c @gow2 001b659c
void cce_build_color_rgba_destroy(CceBuildColorRgba* self) {
    cce_build_color_rgba_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b1ba0 @gow2 001d23f0
void cce_build_color_rgba_load(CceBuildColorRgba* self, EvalLoadCtx* ctx, u32 arg) {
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
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x3aba3bbe) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0x4ad0cf31) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else if (u32(key) == 0xd3d99e8b) {
            bind_float_child(self->d, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029d72c @gow2 001bdf7c
u32 cce_build_color_rgba_serialize(CceBuildColorRgba* self, EvalBinWriter* w, void* helper) {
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
