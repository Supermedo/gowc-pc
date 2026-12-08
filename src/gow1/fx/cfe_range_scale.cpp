// SuperMedo God of War Collection PC - decompiled GOW1: CFERangeScale_float (vt 0x4d8928).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CfeRangeScale {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x19e91dd3
    SharedPtr<EvalBase> b;           // +0x0c  0x3043e680
    SharedPtr<EvalBase> c;           // +0x14  0xc4ed9d9
    SharedPtr<EvalBase> d;           // +0x1c  0xa38f6423
    SharedPtr<EvalBase> e;           // +0x24  0x9f825b7a
    u8 flag;                         // +0x2c  0x7ec92266
    u8 _2d[3];
};
GOWC_OFFSET(CfeRangeScale, a, 0x04);
GOWC_OFFSET(CfeRangeScale, e, 0x24);
GOWC_SIZE(CfeRangeScale, 0x30);

void cfe_range_scale_dtor(CfeRangeScale* self);
void cfe_range_scale_destroy(CfeRangeScale* self);
void cfe_range_scale_load(CfeRangeScale* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_range_scale_serialize(CfeRangeScale* self, EvalBinWriter* w, void* helper);

// @gow1 004d8928 @gow2 005135e8
const EvalVt g_cfe_range_scale_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_range_scale_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_range_scale_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_range_scale_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_five_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_e0b17143),
        reinterpret_cast<EvalSlot>(cfe_range_scale_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_five_1c),
        reinterpret_cast<EvalSlot>(cfe_range_scale_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 002bb1f4 @gow2 001dba44 @gow1 002bbb68 @gow2 001dc3b8
void cfe_range_scale_dtor(CfeRangeScale* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_range_scale_vt);
    release_eval(self->e);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 002ba47c @gow2 001daccc
void cfe_range_scale_destroy(CfeRangeScale* self) {
    cfe_range_scale_dtor(self);
    mem::free_checked(self);
}

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CFERangeScale_float.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 002aaef4 @gow2 001cb744
void cfe_range_scale_load(CfeRangeScale* self, EvalLoadCtx* ctx, u32 arg) {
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
        } else if (u32(key) == 0x3043e680) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xc4ed9d9) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else if (u32(key) == 0xa38f6423) {
            bind_float_child(self->d, ctx, u16(size), arg);
        } else if (u32(key) == 0x9f825b7a) {
            bind_float_child(self->e, ctx, u16(size), arg);
        } else if (u32(key) == 0x7ec92266) {
            u8 b = 0;
            core::reader_read(r, &b, 1);
            self->flag = b != 0 ? 1 : 0;
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 002990a8 @gow2 001b98f8
u32 cfe_range_scale_serialize(CfeRangeScale* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x30, w, helper);
    u8* img = w->buf.get() + start;
    static const u32 kOff[] = {4, 0xc, 0x14, 0x1c, 0x24};
    SharedPtr<EvalBase>* slots[] = {&self->a, &self->b, &self->c, &self->d, &self->e};
    for (int i = 0; i < 5; ++i) {
        if (EvalBase* child = slots[i]->px.get()) {
            eval_write_be_u32(img + kOff[i], eval_serialize_child_tag(child, w, helper));
        }
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
