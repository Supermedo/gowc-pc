// SuperMedo God of War Collection PC - decompiled GOW1: CFETimeStep_float (vt 0x4d8730).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CfeTimeStep {
    bep<const void> vt;   // +0x00
    be<f32> scale;        // +0x04  property 0x2d870a80
    be<f32> bias;         // +0x08  property 0x5ea6cfe6
    u8 _0c[4];            // +0x0c  serialized as 0x10-byte image
};
GOWC_OFFSET(CfeTimeStep, scale, 0x04);
GOWC_OFFSET(CfeTimeStep, bias, 0x08);
GOWC_SIZE(CfeTimeStep, 0x10);

void cfe_timestep_dtor(CfeTimeStep* self);
void cfe_timestep_destroy(CfeTimeStep* self);
void cfe_timestep_load(CfeTimeStep* self, EvalLoadCtx* ctx, u32);
u32 cfe_timestep_serialize(CfeTimeStep* self, EvalBinWriter* w, void* helper);

// @gow1 004d8730 @gow2 005133f0
const EvalVt g_cfe_timestep_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_timestep_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_timestep_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_timestep_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop13),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_885478a7),
        reinterpret_cast<EvalSlot>(cfe_timestep_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_blend_store),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_blend_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 002a5aa0 @gow2 001c62f0 @gow1 002a5ab4 @gow2 001c6304
void cfe_timestep_dtor(CfeTimeStep* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_timestep_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 002a5a64 @gow2 001c62b4
void cfe_timestep_destroy(CfeTimeStep* self) {
    cfe_timestep_dtor(self);
    mem::free_checked(self);
}

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CFETimeStep_float.\n";

// @gow1 00288258 @gow2 001a8aa8
void cfe_timestep_load(CfeTimeStep* self, EvalLoadCtx* ctx, u32) {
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
        if (u32(key) == 0x2d870a80) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->scale = v;
        } else if (u32(key) == 0x5ea6cfe6) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->bias = v;
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 002975a8 @gow2 001b7df8
u32 cfe_timestep_serialize(CfeTimeStep* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 0x10, w, helper) + u32(w->base);
}

}  // namespace gowc::fx
