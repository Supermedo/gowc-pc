// SuperMedo God of War Collection PC - decompiled GOW1: CMPVETurbulence_modifierPV (vt 0x4d8a78).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CmpveTurbulence {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x2fcf838e
    SharedPtr<EvalBase> b;           // +0x0c  0xa48e3ab0
    SharedPtr<EvalBase> c;           // +0x14  0xcfa6377b
};
GOWC_OFFSET(CmpveTurbulence, a, 0x04);
GOWC_OFFSET(CmpveTurbulence, c, 0x14);
GOWC_SIZE(CmpveTurbulence, 0x1c);

void cmpve_turbulence_dtor(CmpveTurbulence* self);
void cmpve_turbulence_destroy(CmpveTurbulence* self);
void cmpve_turbulence_load(CmpveTurbulence* self, EvalLoadCtx* ctx, u32 arg);
u32 cmpve_turbulence_serialize(CmpveTurbulence* self, EvalBinWriter* w, void* helper);

// @gow1 004d8a78 @gow2 00513738
const EvalVt g_cmpve_turbulence_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_turbulence_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_turbulence_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cmpve_turbulence_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_f2204526),
        reinterpret_cast<EvalSlot>(cmpve_turbulence_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_pve_motion),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_noise_accum),
    },
    reinterpret_cast<EvalSlot>(eval_base_ret0),
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CMPVETurbulence_modifierPV.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 00293d08 @gow2 001b4558 @gow1 0028f084 @gow2 001af8d4
void cmpve_turbulence_dtor(CmpveTurbulence* self) {
    self->vt = reinterpret_cast<const void*>(&g_cmpve_turbulence_vt);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028b7dc @gow2 001ac02c
void cmpve_turbulence_destroy(CmpveTurbulence* self) {
    cmpve_turbulence_dtor(self);
    mem::free_checked(self);
}

// @gow1 002aeb2c @gow2 001cf37c
void cmpve_turbulence_load(CmpveTurbulence* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x2fcf838e) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xa48e3ab0) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xcfa6377b) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029ad68 @gow2 001bb5b8
u32 cmpve_turbulence_serialize(CmpveTurbulence* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x1c, w, helper);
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
    return start + u32(w->base);
}
}  // namespace gowc::fx
