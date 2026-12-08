// SuperMedo God of War Collection PC - decompiled GOW1: CVERandom_vector (vt 0x4d8e68).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CveRandom {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> child;       // +0x04  0xb776ffa2 float
};
GOWC_OFFSET(CveRandom, child, 0x04);
GOWC_SIZE(CveRandom, 0x0c);

void cve_random_dtor(CveRandom* self);
void cve_random_destroy(CveRandom* self);
void cve_random_load(CveRandom* self, EvalLoadCtx* ctx, u32 arg);
u32 cve_random_serialize(CveRandom* self, EvalBinWriter* w, void* helper);

// @gow1 004d8e68 @gow2 00513b28
const EvalVt g_cve_random_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_random_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_random_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_random_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_b8fe7652),
        reinterpret_cast<EvalSlot>(cve_random_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_vector),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_rand_sphere),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CVERandom_vector.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 0028db88 @gow2 001ae3d8 @gow1 0028dc7c @gow2 001ae4cc
void cve_random_dtor(CveRandom* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_random_vt);
    release_eval(self->child);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028da88 @gow2 001ae2d8
void cve_random_destroy(CveRandom* self) {
    cve_random_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b3860 @gow2 001d40b0
void cve_random_load(CveRandom* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0xb776ffa2) {
            bind_float_child(self->child, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029ede8 @gow2 001bf638
u32 cve_random_serialize(CveRandom* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0xc, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->child.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
