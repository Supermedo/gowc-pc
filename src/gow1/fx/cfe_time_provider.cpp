// SuperMedo God of War Collection PC - decompiled GOW1: CFETimeProvider_float (vt 0x4d9348).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CfeTimeProvider {
    bep<const void> vt;   // +0x00
    be<u32> mode;         // +0x04  enum from property 0x2cecf817's payload
};
GOWC_OFFSET(CfeTimeProvider, mode, 0x04);
GOWC_SIZE(CfeTimeProvider, 0x08);

void cfe_time_provider_dtor(CfeTimeProvider* self);
void cfe_time_provider_destroy(CfeTimeProvider* self);
void cfe_time_provider_load(CfeTimeProvider* self, EvalLoadCtx* ctx, u32);
u32 cfe_time_provider_serialize(CfeTimeProvider* self, EvalBinWriter* w, void* helper);

// @gow1 004d9348 @gow2 00514008
const EvalVt g_cfe_time_provider_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_time_provider_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_time_provider_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_time_provider_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_time_nop),
        reinterpret_cast<EvalSlot>(::gowc::sound::cfe_time_provider_create_hash),
        reinterpret_cast<EvalSlot>(cfe_time_provider_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_time_nop),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_time_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 002845e0 @gow2 001a4e30 @gow1 002a9ff8 @gow2 001ca848
void cfe_time_provider_dtor(CfeTimeProvider* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_time_provider_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 002aa584 @gow2 001cadd4
void cfe_time_provider_destroy(CfeTimeProvider* self) {
    cfe_time_provider_dtor(self);
    mem::free_checked(self);
}

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CFETimeProvider_float.\n";

// @gow1 00288768 @gow2 001a8fb8
void cfe_time_provider_load(CfeTimeProvider* self, EvalLoadCtx* ctx, u32) {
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
        if (u32(key) == 0x2cecf817) {
            be<u32> mode;
            core::reader_read(r, &mode, 4);
            // payload is itself a name-hash selecting the provider mode
            if (u32(mode) == 0x64ed1294) {
                self->mode = 1;
            } else if (u32(mode) == 0x9dd50323) {
                self->mode = 0;
            } else if (u32(mode) == 0x54677195) {
                self->mode = 2;
            }
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 002a30a8 @gow2 001c38f8
u32 cfe_time_provider_serialize(CfeTimeProvider* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 0x08, w, helper) + u32(w->base);
}

}  // namespace gowc::fx
