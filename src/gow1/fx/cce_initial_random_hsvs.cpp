// SuperMedo God of War Collection PC - decompiled GOW1: CCEInitialRandomHSVS_color (vt 0x4d8cb8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceInitialRandomHsvs {
    bep<const void> vt;   // +0x00
    be<f32> a;            // +0x04  0x48e306b6
    be<f32> b;            // +0x08  0x1e283747
    be<f32> c;            // +0x0c  0xc56d34b1
    be<f32> d;            // +0x10  0x128686f0
    be<f32> e;            // +0x14  0xd351fc03
    be<f32> f;            // +0x18  0x04ba4e42
    be<f32> g;            // +0x1c  0xf299831a
    be<f32> h;            // +0x20  0x2572315b
    u8 _24[4];            // serialized as 0x28-byte image
};
GOWC_OFFSET(CceInitialRandomHsvs, a, 0x04);
GOWC_OFFSET(CceInitialRandomHsvs, h, 0x20);
GOWC_SIZE(CceInitialRandomHsvs, 0x28);

void cce_initial_random_hsvs_load(CceInitialRandomHsvs* self, EvalLoadCtx* ctx, u32);
void cce_initial_random_hsvs_dtor(CceInitialRandomHsvs* self);
void cce_initial_random_hsvs_destroy(CceInitialRandomHsvs* self);
u32 cce_initial_random_hsvs_serialize(CceInitialRandomHsvs* self, EvalBinWriter* w, void* helper);

// @gow1 004d8cb8 @gow2 00513978
const EvalVt g_cce_initial_random_hsvs_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_initial_random_hsvs_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_initial_random_hsvs_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_initial_random_hsvs_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop11),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_809a4adc),
        reinterpret_cast<EvalSlot>(cce_initial_random_hsvs_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(cce_initial_random_hsvs_stamp),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_memcpy16_at24),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CCEInitialRandomHSVS_color.\n";

// @gow1 0028a1f8 @gow2 001aaa48
void cce_initial_random_hsvs_load(CceInitialRandomHsvs* self, EvalLoadCtx* ctx, u32) {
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
        be<f32>* dst = nullptr;
        switch (u32(key)) {
        case 0x48e306b6: dst = &self->a; break;
        case 0x1e283747: dst = &self->b; break;
        case 0xc56d34b1: dst = &self->c; break;
        case 0x128686f0: dst = &self->d; break;
        case 0xd351fc03: dst = &self->e; break;
        case 0x04ba4e42: dst = &self->f; break;
        case 0xf299831a: dst = &self->g; break;
        case 0x2572315b: dst = &self->h; break;
        default:
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
            ++i;
            continue;
        }
        be<f32> v;
        core::reader_read(r, &v, 4);
        *dst = v;
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029278c @gow2 001b2fdc @gow1 002927a0 @gow2 001b2ff0
void cce_initial_random_hsvs_dtor(CceInitialRandomHsvs* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_initial_random_hsvs_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 00292750 @gow2 001b2fa0
void cce_initial_random_hsvs_destroy(CceInitialRandomHsvs* self) {
    cce_initial_random_hsvs_dtor(self);
    mem::free_checked(self);
}

// @gow1 0029d500 @gow2 001bdd50
u32 cce_initial_random_hsvs_serialize(CceInitialRandomHsvs* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x28, w, helper);
    return start + u32(w->base);
}
}  // namespace gowc::fx
