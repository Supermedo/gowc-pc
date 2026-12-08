// SuperMedo God of War Collection PC - decompiled GOW1: CFE*RandomS / *RandomVS float family.
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CfeRandomS {
    bep<const void> vt;   // +0x00
    be<f32> min_v;        // +0x04
    be<f32> max_v;        // +0x08
    u8 _0c[4];            // present so Initial* serializers can write a 0x10-byte image
};
GOWC_OFFSET(CfeRandomS, min_v, 0x04);
GOWC_OFFSET(CfeRandomS, max_v, 0x08);
GOWC_SIZE(CfeRandomS, 0x10);

void cfe_random_s_load(CfeRandomS* self, EvalLoadCtx* ctx, u32);
void cfe_initial_random_s_load(CfeRandomS* self, EvalLoadCtx* ctx, u32);
void cfe_gaussian_random_s_load(CfeRandomS* self, EvalLoadCtx* ctx, u32);
void cfe_initial_gaussian_random_s_load(CfeRandomS* self, EvalLoadCtx* ctx, u32);
void cfe_random_vs_load(CfeRandomS* self, EvalLoadCtx* ctx, u32);
void cfe_initial_random_vs_load(CfeRandomS* self, EvalLoadCtx* ctx, u32);
void cfe_gaussian_random_s_dtor(CfeRandomS* self);
void cfe_gaussian_random_s_destroy(CfeRandomS* self);
void cfe_initial_gaussian_random_s_dtor(CfeRandomS* self);
void cfe_initial_gaussian_random_s_destroy(CfeRandomS* self);
void cfe_random_vs_dtor(CfeRandomS* self);
void cfe_random_vs_destroy(CfeRandomS* self);
void cfe_initial_random_vs_dtor(CfeRandomS* self);
void cfe_initial_random_vs_destroy(CfeRandomS* self);
void cfe_random_s_dtor(CfeRandomS* self);
void cfe_random_s_destroy(CfeRandomS* self);
void cfe_initial_random_s_dtor(CfeRandomS* self);
void cfe_initial_random_s_destroy(CfeRandomS* self);
u32 cfe_random_s_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper);
u32 cfe_initial_random_s_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper);
u32 cfe_gaussian_random_s_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper);
u32 cfe_initial_gaussian_random_s_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper);
u32 cfe_random_vs_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper);
u32 cfe_initial_random_vs_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper);

// @gow1 004d9228 @gow2 00513ee8
const EvalVt g_cfe_random_s_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_random_s_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_random_s_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_random_s_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop3),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_27ade674),
        reinterpret_cast<EvalSlot>(cfe_random_s_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop3),
        reinterpret_cast<EvalSlot>(cfe_random_s_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 004d9258 @gow2 00513f18
const EvalVt g_cfe_initial_random_s_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_random_s_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_random_s_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_initial_random_s_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop2),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_a41ac064),
        reinterpret_cast<EvalSlot>(cfe_initial_random_s_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(cfe_initial_random_s_stamp),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_load_float_0c),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 004d9108 @gow2 00513dc8
const EvalVt g_cfe_gaussian_random_s_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_gaussian_random_s_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_gaussian_random_s_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_gaussian_random_s_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop7),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_b4855225),
        reinterpret_cast<EvalSlot>(cfe_gaussian_random_s_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop7),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_rand_range_apply),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 004d9138 @gow2 00513df8
const EvalVt g_cfe_initial_gaussian_random_s_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_gaussian_random_s_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_gaussian_random_s_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_initial_gaussian_random_s_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop6),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_95da8627),
        reinterpret_cast<EvalSlot>(cfe_initial_gaussian_random_s_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_rand_write_ctx),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_load_float_0c),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 002a9cd8 @gow2 001ca528 @gow1 002a9cec @gow2 001ca53c
void cfe_gaussian_random_s_dtor(CfeRandomS* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_gaussian_random_s_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 002a9c9c @gow2 001ca4ec
void cfe_gaussian_random_s_destroy(CfeRandomS* self) {
    cfe_gaussian_random_s_dtor(self);
    mem::free_checked(self);
}

// @gow1 002a9d3c @gow2 001ca58c @gow1 002a9d50 @gow2 001ca5a0
void cfe_initial_gaussian_random_s_dtor(CfeRandomS* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_initial_gaussian_random_s_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 002a9d00 @gow2 001ca550
void cfe_initial_gaussian_random_s_destroy(CfeRandomS* self) {
    cfe_initial_gaussian_random_s_dtor(self);
    mem::free_checked(self);
}

// @gow1 004d9168 @gow2 00513e28
const EvalVt g_cfe_random_vs_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_random_vs_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_random_vs_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_random_vs_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop5),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_1b3e0c4f),
        reinterpret_cast<EvalSlot>(cfe_random_vs_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop5),
        reinterpret_cast<EvalSlot>(cfe_random_vs_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 004d9198 @gow2 00513e58
const EvalVt g_cfe_initial_random_vs_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_random_vs_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_random_vs_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_initial_random_vs_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_nop4),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_60aab0d),
        reinterpret_cast<EvalSlot>(cfe_initial_random_vs_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(cfe_initial_random_vs_stamp),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_load_float_0c),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 002a9da0 @gow2 001ca5f0 @gow1 002a9db4 @gow2 001ca604
void cfe_random_vs_dtor(CfeRandomS* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_random_vs_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 002a9d64 @gow2 001ca5b4
void cfe_random_vs_destroy(CfeRandomS* self) {
    cfe_random_vs_dtor(self);
    mem::free_checked(self);
}

// @gow1 002a9e04 @gow2 001ca654 @gow1 002a9e18 @gow2 001ca668
void cfe_initial_random_vs_dtor(CfeRandomS* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_initial_random_vs_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 002a9dc8 @gow2 001ca618
void cfe_initial_random_vs_destroy(CfeRandomS* self) {
    cfe_initial_random_vs_dtor(self);
    mem::free_checked(self);
}

// @gow1 002a9f94 @gow2 001ca7e4 @gow1 002a9fa8 @gow2 001ca7f8
void cfe_random_s_dtor(CfeRandomS* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_random_s_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 002a9f58 @gow2 001ca7a8
void cfe_random_s_destroy(CfeRandomS* self) {
    cfe_random_s_dtor(self);
    mem::free_checked(self);
}

// @gow1 002aa1b4 @gow2 001caa04 @gow1 002aa1c8 @gow2 001caa18
void cfe_initial_random_s_dtor(CfeRandomS* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_initial_random_s_vt);
    self->vt = &g_eval_base_vt;
}

// @gow1 002a9fbc @gow2 001ca80c
void cfe_initial_random_s_destroy(CfeRandomS* self) {
    cfe_initial_random_s_dtor(self);
    mem::free_checked(self);
}

static void load_random_s(CfeRandomS* self, EvalLoadCtx* ctx, const char* unknown_fmt) {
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
        if (u32(key) == 0x99365b30) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->min_v = v;
        } else if (u32(key) == 0xa53b6469) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->max_v = v;
        } else {
            assets::debug_log(unknown_fmt, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00288df0 @gow2 001a9640
void cfe_random_s_load(CfeRandomS* self, EvalLoadCtx* ctx, u32) {
    load_random_s(self, ctx, "Unknown property 0x%08x in evaluator loader CFERandomS_float.\n");
}

// @gow1 00288f6c @gow2 001a97bc
void cfe_initial_random_s_load(CfeRandomS* self, EvalLoadCtx* ctx, u32) {
    load_random_s(self, ctx, "Unknown property 0x%08x in evaluator loader CFEInitialRandomS_float.\n");
}

static void load_gaussian_s(CfeRandomS* self, EvalLoadCtx* ctx, const char* unknown_fmt) {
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
        if (u32(key) == 0xbbb90070) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->max_v = v;
        } else if (u32(key) == 0xd0ca408e) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->min_v = v;
        } else {
            assets::debug_log(unknown_fmt, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0028a950 @gow2 001ab1a0
void cfe_gaussian_random_s_load(CfeRandomS* self, EvalLoadCtx* ctx, u32) {
    load_gaussian_s(self, ctx, "Unknown property 0x%08x in evaluator loader CFEGaussianRandomS_float.\n");
}

// @gow1 0028aac8 @gow2 001ab318
void cfe_initial_gaussian_random_s_load(CfeRandomS* self, EvalLoadCtx* ctx, u32) {
    load_gaussian_s(self, ctx, "Unknown property 0x%08x in evaluator loader CFEInitialGaussianRandomS_float.\n");
}

static void load_random_vs(CfeRandomS* self, EvalLoadCtx* ctx, const char* unknown_fmt) {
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
        if (u32(key) == 0x2aa88bcf) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->min_v = v;
        } else if (u32(key) == 0xde09f15b) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->max_v = v;
        } else {
            assets::debug_log(unknown_fmt, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0028ac40 @gow2 001ab490
void cfe_random_vs_load(CfeRandomS* self, EvalLoadCtx* ctx, u32) {
    load_random_vs(self, ctx, "Unknown property 0x%08x in evaluator loader CFERandomVS_float.\n");
}

// @gow1 0028adbc @gow2 001ab60c
void cfe_initial_random_vs_load(CfeRandomS* self, EvalLoadCtx* ctx, u32) {
    load_random_vs(self, ctx, "Unknown property 0x%08x in evaluator loader CFEInitialRandomVS_float.\n");
}

// @gow1 002a1ff8 @gow2 001c2848
u32 cfe_random_s_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 0x0c, w, helper) + u32(w->base);
}
// @gow1 002a2144 @gow2 001c2994
u32 cfe_initial_random_s_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 0x10, w, helper) + u32(w->base);
}
// @gow1 002a1540 @gow2 001c1d90
u32 cfe_gaussian_random_s_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 0x0c, w, helper) + u32(w->base);
}
// @gow1 002a168c @gow2 001c1edc
u32 cfe_initial_gaussian_random_s_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 0x10, w, helper) + u32(w->base);
}
// @gow1 002a17fc @gow2 001c204c
u32 cfe_random_vs_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 0x0c, w, helper) + u32(w->base);
}
// @gow1 002a194c @gow2 001c219c
u32 cfe_initial_random_vs_serialize(CfeRandomS* self, EvalBinWriter* w, void* helper) {
    return eval_serialize_header(self, 0x10, w, helper) + u32(w->base);
}

}  // namespace gowc::fx
