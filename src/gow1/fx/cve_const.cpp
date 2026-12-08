// SuperMedo God of War Collection PC - decompiled GOW1: CVEConst_vector (vt 0x4d8ec8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CveConst {
    bep<const void> vt;   // +0x00
    be<f32> x;            // +0x04
    be<f32> y;            // +0x08
    be<f32> z;            // +0x0c  property 0x1cc24d6d = vec3
};
GOWC_OFFSET(CveConst, x, 0x04);
GOWC_SIZE(CveConst, 0x10);

void cve_const_load(CveConst* self, EvalLoadCtx* ctx, u32);
void cve_const_dtor(CveConst* self);
void cve_const_destroy(CveConst* self);
u32 cve_const_serialize(CveConst* self, EvalBinWriter* w, void* helper);

// @gow1 004d8ec8 @gow2 00513b88
const EvalVt g_cve_const_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_const_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_const_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_const_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop9),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_ae2fe58e),
        reinterpret_cast<EvalSlot>(cve_const_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_vector),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop9),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_copy3),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CVEConst_vector.\n";

// @gow1 0028a5d8 @gow2 001aae28
void cve_const_load(CveConst* self, EvalLoadCtx* ctx, u32) {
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
        if (u32(key) == 0x1cc24d6d) {
            be<f32> v[3];
            core::read_vec3(v, r);
            self->x = v[0];
            self->y = v[1];
            self->z = v[2];
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0028e004 @gow2 001ae854 @gow1 00284608 @gow2 001a4e58
void cve_const_dtor(CveConst* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_const_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028dfc8 @gow2 001ae818
void cve_const_destroy(CveConst* self) {
    cve_const_dtor(self);
    mem::free_checked(self);
}

// @gow1 0029f308 @gow2 001bfb58
u32 cve_const_serialize(CveConst* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x10, w, helper);
    return start + u32(w->base);
}
}  // namespace gowc::fx
