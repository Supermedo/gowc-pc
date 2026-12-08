// SuperMedo God of War Collection PC - decompiled GOW1: CFEDistance_float (vt 0x4d8700).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CfeDistance {
    bep<const void> vt;              // +0x00
    SharedPtr<VectorEval> a;         // +0x04  property 0xd3d99e8b
    SharedPtr<VectorEval> b;         // +0x0c  property 0x4ad0cf31
};
GOWC_OFFSET(CfeDistance, a, 0x04);
GOWC_OFFSET(CfeDistance, b, 0x0c);
GOWC_SIZE(CfeDistance, 0x14);

void cfe_distance_dtor(CfeDistance* self);
void cfe_distance_destroy(CfeDistance* self);
void cfe_distance_load(CfeDistance* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_distance_serialize(CfeDistance* self, EvalBinWriter* w, void* helper);

// @gow1 004d8700 @gow2 005133c0
const EvalVt g_cfe_distance_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_distance_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_distance_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_distance_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_c2d64126),
        reinterpret_cast<EvalSlot>(cfe_distance_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_vec_distance),
    },
    nullptr,
    nullptr,
    nullptr,
};

// Expanded SharedCount release twin of the primary dtor at 0x2b95b8.
// @gow1 002a58b8 @gow2 001c6108 @gow1 002b95b8 @gow2 001d9e08
void cfe_distance_dtor(CfeDistance* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_distance_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 002b8cb0 @gow2 001d9500
void cfe_distance_destroy(CfeDistance* self) {
    cfe_distance_dtor(self);
    mem::free_checked(self);
}

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CFEDistance_float.\n";

static void bind_vector_child(SharedPtr<VectorEval>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = static_cast<VectorEval*>(factory_create_child(ctx, 0x10, u32(child_hash), size, arg));
    bind_shared_child(slot, child, &g_eval_shared_vector_vt);
}

// @gow1 00288a60 @gow2 001a92b0
void cfe_distance_load(CfeDistance* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x4ad0cf31) {
            bind_vector_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xd3d99e8b) {
            bind_vector_child(self->a, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00296ddc @gow2 001b762c
u32 cfe_distance_serialize(CfeDistance* self, EvalBinWriter* w, void* helper) {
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
