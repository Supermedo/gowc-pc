// SuperMedo God of War Collection PC - decompiled GOW1: CVEGaussianRandom_vector (vt 0x4d8760).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CveGaussianRandom {
    bep<const void> vt;              // +0x00
    SharedPtr<VectorEval> mean;      // +0x04  property 0xd0ca408e
    SharedPtr<VectorEval> sigma;     // +0x0c  property 0xbbb90070
};
GOWC_OFFSET(CveGaussianRandom, mean, 0x04);
GOWC_OFFSET(CveGaussianRandom, sigma, 0x0c);
GOWC_SIZE(CveGaussianRandom, 0x14);

void cve_gaussian_random_load(CveGaussianRandom* self, EvalLoadCtx* ctx, u32 arg);
void cve_gaussian_random_dtor(CveGaussianRandom* self);
void cve_gaussian_random_destroy(CveGaussianRandom* self);
u32 cve_gaussian_random_serialize(CveGaussianRandom* self, EvalBinWriter* w, void* helper);

// @gow1 004d8760 @gow2 00513420
const EvalVt g_cve_gaussian_random_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_gaussian_random_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_gaussian_random_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_gaussian_random_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_2bd6c203),
        reinterpret_cast<EvalSlot>(cve_gaussian_random_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_vector),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_vec_rand_range),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CVEGaussianRandom_vector.\n";

static void bind_vector_child(SharedPtr<VectorEval>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    // first word of the property payload is the child type hash passed to the factory
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = static_cast<VectorEval*>(factory_create_child(ctx, 0x10, u32(child_hash), size, arg));
    bind_shared_child(slot, child, &g_eval_shared_vector_vt);
}

// @gow1 002883d4 @gow2 001a8c24
void cve_gaussian_random_load(CveGaussianRandom* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0xbbb90070) {
            bind_vector_child(self->sigma, ctx, u16(size), arg);
        } else if (u32(key) == 0xd0ca408e) {
            bind_vector_child(self->mean, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0028c8d8 @gow2 001ad128 @gow1 0028ca84 @gow2 001ad2d4
void cve_gaussian_random_dtor(CveGaussianRandom* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_gaussian_random_vt);
    release_eval(self->sigma);
    release_eval(self->mean);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028c720 @gow2 001acf70
void cve_gaussian_random_destroy(CveGaussianRandom* self) {
    cve_gaussian_random_dtor(self);
    mem::free_checked(self);
}

// @gow1 00297714 @gow2 001b7f64
u32 cve_gaussian_random_serialize(CveGaussianRandom* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x14, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->mean.px.get()) {
        eval_write_be_u32(img + 4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->sigma.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx

