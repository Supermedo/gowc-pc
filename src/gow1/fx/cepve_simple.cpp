// SuperMedo God of War Collection PC - decompiled GOW1: CEPVESimple_emitterPV (vt 0x4d8988).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CepveSimple {
    bep<const void> vt;              // +0x00
    SharedPtr<VectorEval> a;         // +0x04  property 0xbf5a86a3
    SharedPtr<VectorEval> b;         // +0x0c  property 0x47aeb4ff
};
GOWC_OFFSET(CepveSimple, a, 0x04);
GOWC_OFFSET(CepveSimple, b, 0x0c);
GOWC_SIZE(CepveSimple, 0x14);

void cepve_simple_dtor(CepveSimple* self);
void cepve_simple_destroy(CepveSimple* self);
void cepve_simple_load(CepveSimple* self, EvalLoadCtx* ctx, u32 arg);
u32 cepve_simple_serialize(CepveSimple* self, EvalBinWriter* w, void* helper);

// @gow1 004d8988 @gow2 00513648
const EvalVt g_cepve_simple_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cepve_simple_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cepve_simple_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cepve_simple_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_409a437a),
        reinterpret_cast<EvalSlot>(cepve_simple_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_pve_emit),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_eval_two_vecs),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CEPVESimple_emitterPV.\n";

static void bind_vector_child(SharedPtr<VectorEval>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = static_cast<VectorEval*>(factory_create_child(ctx, 0x10, u32(child_hash), size, arg));
    bind_shared_child(slot, child, &g_eval_shared_vector_vt);
}

// @gow1 00287724 @gow2 001a7f74 @gow1 002872cc @gow2 001a7b1c
void cepve_simple_dtor(CepveSimple* self) {
    self->vt = reinterpret_cast<const void*>(&g_cepve_simple_vt);
    // PS3 releases pn at +0x10 then +0x08 (b then a)
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 00287478 @gow2 001a7cc8
void cepve_simple_destroy(CepveSimple* self) {
    cepve_simple_dtor(self);
    mem::free_checked(self);
}

// @gow1 0028951c @gow2 001a9d6c
void cepve_simple_load(CepveSimple* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x47aeb4ff) {
            bind_vector_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xbf5a86a3) {
            bind_vector_child(self->a, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00299ab8 @gow2 001ba308
u32 cepve_simple_serialize(CepveSimple* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x14, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx

