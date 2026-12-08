// SuperMedo God of War Collection PC - decompiled GOW1: CEPVESphere_emitterPV (vt 0x4d89e8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CepveSphere {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x3cd06b6c float
    SharedPtr<EvalBase> b;           // +0x0c  0x47aeb4ff float
    SharedPtr<EvalBase> c;           // +0x14  0x73523e97 vector
};
GOWC_OFFSET(CepveSphere, a, 0x04);
GOWC_OFFSET(CepveSphere, c, 0x14);
GOWC_SIZE(CepveSphere, 0x1c);

void cepve_sphere_dtor(CepveSphere* self);
void cepve_sphere_destroy(CepveSphere* self);
void cepve_sphere_load(CepveSphere* self, EvalLoadCtx* ctx, u32 arg);
u32 cepve_sphere_serialize(CepveSphere* self, EvalBinWriter* w, void* helper);

// @gow1 004d89e8 @gow2 005136a8
const EvalVt g_cepve_sphere_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cepve_sphere_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cepve_sphere_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cepve_sphere_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_ba288e1c),
        reinterpret_cast<EvalSlot>(cepve_sphere_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_pve_emit),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_rand_dir_scales),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CEPVESphere_emitterPV.\n";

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

// @gow1 002952dc @gow2 001b5b2c @gow1 0028b238 @gow2 001aba88
void cepve_sphere_dtor(CepveSphere* self) {
    self->vt = reinterpret_cast<const void*>(&g_cepve_sphere_vt);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028ba40 @gow2 001ac290
void cepve_sphere_destroy(CepveSphere* self) {
    cepve_sphere_dtor(self);
    mem::free_checked(self);
}

// @gow1 002adb6c @gow2 001ce3bc
void cepve_sphere_load(CepveSphere* self, EvalLoadCtx* ctx, u32 arg) {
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
        } else if (u32(key) == 0x73523e97) {
            bind_vector_child(self->c, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029a2b8 @gow2 001bab08
u32 cepve_sphere_serialize(CepveSphere* self, EvalBinWriter* w, void* helper) {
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
