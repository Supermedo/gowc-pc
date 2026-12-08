// SuperMedo God of War Collection PC - decompiled GOW1: CFERandom_float / CFEInitialRandom_float.
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {

extern "C" {

}

struct CfeRandom {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04
    SharedPtr<EvalBase> b;           // +0x0c
};
GOWC_OFFSET(CfeRandom, a, 0x04);
GOWC_OFFSET(CfeRandom, b, 0x0c);
GOWC_SIZE(CfeRandom, 0x14);

struct CfeInitialRandom {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04
    SharedPtr<EvalBase> b;           // +0x0c
    be<u32> _14;                     // +0x14
};
GOWC_OFFSET(CfeInitialRandom, a, 0x04);
GOWC_OFFSET(CfeInitialRandom, b, 0x0c);
GOWC_SIZE(CfeInitialRandom, 0x18);

void cfe_random_dtor(CfeRandom* self);
void cfe_random_destroy(CfeRandom* self);
void cfe_random_load(CfeRandom* self, EvalLoadCtx* ctx, u32 arg);
void cfe_initial_random_dtor(CfeInitialRandom* self);
void cfe_initial_random_destroy(CfeInitialRandom* self);
void cfe_initial_random_load(CfeInitialRandom* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_random_serialize(CfeRandom* self, EvalBinWriter* w, void* helper);
u32 cfe_initial_random_serialize(CfeInitialRandom* self, EvalBinWriter* w, void* helper);

// @gow1 004d93a8 @gow2 00514068
const EvalVt g_cfe_random_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_random_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_random_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_random_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::cfe_random_create_hash),
        reinterpret_cast<EvalSlot>(cfe_random_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c),
        reinterpret_cast<EvalSlot>(cfe_random_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 004d93d8 @gow2 00514098
const EvalVt g_cfe_initial_random_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_random_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_initial_random_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_initial_random_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::cfe_initial_random_create_hash),
        reinterpret_cast<EvalSlot>(cfe_initial_random_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_rand_lerp_write),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_load_float_14),
    },
    nullptr,
    nullptr,
    nullptr,
};

// @gow1 002aa0e4 @gow2 001ca934 @gow1 002ba838 @gow2 001db088
void cfe_random_dtor(CfeRandom* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_random_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 002aa070 @gow2 001ca8c0
void cfe_random_destroy(CfeRandom* self) {
    cfe_random_dtor(self);
    mem::free_checked(self);
}

// @gow1 002a56b0 @gow2 001c5f00 @gow1 002a570c @gow2 001c5f5c
void cfe_initial_random_dtor(CfeInitialRandom* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_initial_random_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 002aa140 @gow2 001ca990
void cfe_initial_random_destroy(CfeInitialRandom* self) {
    cfe_initial_random_dtor(self);
    mem::free_checked(self);
}

static const char kRandomUnknown[] =
    "Unknown property 0x%08x in evaluator loader CFERandom_float.\n";
static const char kInitialRandomUnknown[] =
    "Unknown property 0x%08x in evaluator loader CFEInitialRandom_float.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 002b8658 @gow2 001d8ea8
void cfe_random_load(CfeRandom* self, EvalLoadCtx* ctx, u32 arg) {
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
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xa53b6469) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kRandomUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 002ac484 @gow2 001cccd4
void cfe_initial_random_load(CfeInitialRandom* self, EvalLoadCtx* ctx, u32 arg) {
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
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xa53b6469) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kInitialRandomUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00297068 @gow2 001b78b8
u32 cfe_random_serialize(CfeRandom* self, EvalBinWriter* w, void* helper) {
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

// @gow1 002972f8 @gow2 001b7b48
u32 cfe_initial_random_serialize(CfeInitialRandom* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x18, w, helper);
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
