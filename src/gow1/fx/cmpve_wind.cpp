// SuperMedo God of War Collection PC - decompiled GOW1: CMPVEWind_modifierPV (vt 0x4d8b08).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CmpveWind {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x7fb7df9a vector
    SharedPtr<EvalBase> b;           // +0x0c  0x96904e6e float
};
GOWC_OFFSET(CmpveWind, a, 0x04);
GOWC_OFFSET(CmpveWind, b, 0x0c);
GOWC_SIZE(CmpveWind, 0x14);

void cmpve_wind_dtor(CmpveWind* self);
void cmpve_wind_destroy(CmpveWind* self);
void cmpve_wind_load(CmpveWind* self, EvalLoadCtx* ctx, u32 arg);
u32 cmpve_wind_serialize(CmpveWind* self, EvalBinWriter* w, void* helper);

// @gow1 004d8b08 @gow2 005137c8
const EvalVt g_cmpve_wind_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_wind_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_wind_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cmpve_wind_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_103abdfe),
        reinterpret_cast<EvalSlot>(cmpve_wind_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_pve_motion),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_vec_lerp_add),
    },
    reinterpret_cast<EvalSlot>(eval_base_ret0),
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CMPVEWind_modifierPV.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

static void bind_vector_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 0x10, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_vector_vt);
}

// @gow1 002879c4 @gow2 001a8214 @gow1 0028f744 @gow2 001aff94
void cmpve_wind_dtor(CmpveWind* self) {
    self->vt = reinterpret_cast<const void*>(&g_cmpve_wind_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 00287c70 @gow2 001a84c0
void cmpve_wind_destroy(CmpveWind* self) {
    cmpve_wind_dtor(self);
    mem::free_checked(self);
}

// @gow1 002af618 @gow2 001cfe68
void cmpve_wind_load(CmpveWind* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x7fb7df9a) {
            bind_vector_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x96904e6e) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029b6b8 @gow2 001bbf08
u32 cmpve_wind_serialize(CmpveWind* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x14, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
