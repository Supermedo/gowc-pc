// SuperMedo God of War Collection PC - decompiled GOW1: CFETimeProviderEx_float (vt 0x4d9048).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CfeTimeProviderEx {
    bep<const void> vt;   // +0x00
    be<u32> _04;          // +0x04 unused by this loader
    be<f32> a;            // +0x08  property 0x2d870a80
    be<f32> b;            // +0x0c  property 0x0c087fe3
    be<f32> c;            // +0x10  property 0x5ea6cfe6
};
GOWC_OFFSET(CfeTimeProviderEx, a, 0x08);
GOWC_OFFSET(CfeTimeProviderEx, b, 0x0c);
GOWC_OFFSET(CfeTimeProviderEx, c, 0x10);
GOWC_SIZE(CfeTimeProviderEx, 0x14);

void cfe_time_provider_ex_dtor(CfeTimeProviderEx* self);
void cfe_time_provider_ex_destroy(CfeTimeProviderEx* self);
void cfe_time_provider_ex_load(CfeTimeProviderEx* self, EvalLoadCtx* ctx, u32);
u32 cfe_time_provider_ex_serialize(CfeTimeProviderEx* self, EvalBinWriter* w, void* helper);

// @gow1 004d9048 @gow2 00513d08
const EvalVt g_cfe_time_provider_ex_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_time_provider_ex_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_time_provider_ex_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_time_provider_ex_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop8),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_e4f12dcb),
        reinterpret_cast<EvalSlot>(cfe_time_provider_ex_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop8),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_scaled_time_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 002a94c8 @gow2 001c9d18 @gow1 002a94dc @gow2 001c9d2c
void cfe_time_provider_ex_dtor(CfeTimeProviderEx* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_time_provider_ex_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 002a948c @gow2 001c9cdc
void cfe_time_provider_ex_destroy(CfeTimeProviderEx* self) {
    cfe_time_provider_ex_dtor(self);
    mem::free_checked(self);
}

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CFETimeProviderEx_float.\n";

// @gow1 0028a728 @gow2 001aaf78
void cfe_time_provider_ex_load(CfeTimeProviderEx* self, EvalLoadCtx* ctx, u32) {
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
            // mode payload is read and discarded (same shape as CFETimeProvider, no store here)
            be<u32> discard;
            core::reader_read(r, &discard, 4);
        } else if (u32(key) == 0x0c087fe3) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->b = v;
        } else if (u32(key) == 0x2d870a80) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->a = v;
        } else if (u32(key) == 0x5ea6cfe6) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->c = v;
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 002a0c78 @gow2 001c14c8
u32 cfe_time_provider_ex_serialize(CfeTimeProviderEx* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 0x14, w, helper) + u32(w->base);
}

}  // namespace gowc::fx
