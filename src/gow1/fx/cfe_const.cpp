// SuperMedo God of War Collection PC - decompiled GOW1: CFEConst_float (vt 0x4d9378).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CfeConst {
    bep<const void> vt;   // +0x00
    be<f32> value;        // +0x04  property 0xdcb67730
};
GOWC_OFFSET(CfeConst, value, 0x04);
GOWC_SIZE(CfeConst, 0x08);

void cfe_const_dtor(CfeConst* self);
void cfe_const_destroy(CfeConst* self);
void cfe_const_load(CfeConst* self, EvalLoadCtx* ctx, u32);
u32 cfe_const_serialize(CfeConst* self, EvalBinWriter* w, void* helper);

// @gow1 004d9378 @gow2 00514038
const EvalVt g_cfe_const_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_const_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_const_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_const_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop),
        reinterpret_cast<EvalSlot>(::gowc::sound::cfe_const_create_hash),
        reinterpret_cast<EvalSlot>(cfe_const_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_const_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 002aa048 @gow2 001ca898 @gow1 002aa05c @gow2 001ca8ac
void cfe_const_dtor(CfeConst* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_const_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 002aa00c @gow2 001ca85c
void cfe_const_destroy(CfeConst* self) {
    cfe_const_dtor(self);
    mem::free_checked(self);
}

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CFEConst_float.\n";

// @gow1 0028891c @gow2 001a916c
void cfe_const_load(CfeConst* self, EvalLoadCtx* ctx, u32) {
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
        if (u32(key) == 0xdcb67730) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->value = v;
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029311c @gow2 001b396c
u32 cfe_const_serialize(CfeConst* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 8, w, helper) + u32(w->base);
}

}  // namespace gowc::fx

