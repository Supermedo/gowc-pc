// SuperMedo God of War Collection PC - decompiled GOW1: CEPVEDisc_emitterPV (vt 0x4d8958).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CepveDisc {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x3cd06b6c float
    SharedPtr<EvalBase> b;           // +0x0c  0x47aeb4ff float
    SharedPtr<EvalBase> c;           // +0x14  0xc1406a0d float
    SharedPtr<EvalBase> d;           // +0x1c  0xd91ef443 float
    SharedPtr<EvalBase> e;           // +0x24  0x102a2ef0 vector
    SharedPtr<EvalBase> f;           // +0x2c  0x73523e97 vector
};
GOWC_OFFSET(CepveDisc, a, 0x04);
GOWC_OFFSET(CepveDisc, f, 0x2c);
GOWC_SIZE(CepveDisc, 0x34);

void cepve_disc_dtor(CepveDisc* self);
void cepve_disc_destroy(CepveDisc* self);
void cepve_disc_load(CepveDisc* self, EvalLoadCtx* ctx, u32 arg);
u32 cepve_disc_serialize(CepveDisc* self, EvalBinWriter* w, void* helper);

// @gow1 004d8958 @gow2 00513618
const EvalVt g_cepve_disc_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cepve_disc_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cepve_disc_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cepve_disc_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_six_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_6edecc96),
        reinterpret_cast<EvalSlot>(cepve_disc_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_pve_emit),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_six_1c),
        reinterpret_cast<EvalSlot>(cepve_disc_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CEPVEDisc_emitterPV.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

static void bind_vector_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 0x10, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_vector_vt);
}

// @gow1 0028e270 @gow2 001aeac0 @gow1 002941b8 @gow2 001b4a08
void cepve_disc_dtor(CepveDisc* self) {
    self->vt = reinterpret_cast<const void*>(&g_cepve_disc_vt);
    release_eval(self->f);
    release_eval(self->e);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028f2dc @gow2 001afb2c
void cepve_disc_destroy(CepveDisc* self) {
    cepve_disc_dtor(self);
    mem::free_checked(self);
}

// @gow1 002ab570 @gow2 001cbdc0
void cepve_disc_load(CepveDisc* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x3cd06b6c) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x47aeb4ff) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xc1406a0d) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else if (u32(key) == 0xd91ef443) {
            bind_float_child(self->d, ctx, u16(size), arg);
        } else if (u32(key) == 0x102a2ef0) {
            bind_vector_child(self->e, ctx, u16(size), arg);
        } else if (u32(key) == 0x73523e97) {
            bind_vector_child(self->f, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00299568 @gow2 001b9db8
u32 cepve_disc_serialize(CepveDisc* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x34, w, helper);
    u8* img = w->buf.get() + start;
    static const u32 kOff[] = {4, 0xc, 0x14, 0x1c, 0x24, 0x2c};
    SharedPtr<EvalBase>* slots[] = {&self->a, &self->b, &self->c, &self->d, &self->e, &self->f};
    for (int i = 0; i < 6; ++i) {
        if (EvalBase* child = slots[i]->px.get()) {
            eval_write_be_u32(img + kOff[i], eval_serialize_child_tag(child, w, helper));
        }
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
