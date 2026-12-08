// SuperMedo God of War Collection PC - decompiled GOW1: CVEInitialRandom_vector (vt 0x4d8e38).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CveInitialRandom {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> child;       // +0x04  0xb776ffa2 float
    u8 _0c[4];                       // serialized as 0x10-byte image
};
GOWC_OFFSET(CveInitialRandom, child, 0x04);
GOWC_SIZE(CveInitialRandom, 0x10);

void cve_initial_random_dtor(CveInitialRandom* self);
void cve_initial_random_destroy(CveInitialRandom* self);
void cve_initial_random_load(CveInitialRandom* self, EvalLoadCtx* ctx, u32 arg);
u32 cve_initial_random_serialize(CveInitialRandom* self, EvalBinWriter* w, void* helper);

// @gow1 004d8e38 @gow2 00513af8
const EvalVt g_cve_initial_random_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_initial_random_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_initial_random_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_initial_random_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_3b495042),
        reinterpret_cast<EvalSlot>(cve_initial_random_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_vector),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_rand_sphere_write),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_memcpy12),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CVEInitialRandom_vector.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 0028d8a0 @gow2 001ae0f0 @gow1 0028d994 @gow2 001ae1e4
void cve_initial_random_dtor(CveInitialRandom* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_initial_random_vt);
    release_eval(self->child);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028d7a0 @gow2 001adff0
void cve_initial_random_destroy(CveInitialRandom* self) {
    cve_initial_random_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b35ac @gow2 001d3dfc
void cve_initial_random_load(CveInitialRandom* self, EvalLoadCtx* ctx, u32 arg) {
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

// @gow1 0029ebe8 @gow2 001bf438
u32 cve_initial_random_serialize(CveInitialRandom* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x10, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->child.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
