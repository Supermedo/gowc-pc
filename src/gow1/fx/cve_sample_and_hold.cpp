// SuperMedo God of War Collection PC - decompiled GOW1: CVESampleAndHold_vector (vt 0x4d8d78).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CveSampleAndHold {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0xf6a773f5 vector
    SharedPtr<EvalBase> b;           // +0x0c  0xbff8a239 float
    SharedPtr<EvalBase> c;           // +0x14  0x19e91dd3 float
    u8 _1c[8];                       // serialized as 0x24-byte image
};
GOWC_OFFSET(CveSampleAndHold, a, 0x04);
GOWC_OFFSET(CveSampleAndHold, c, 0x14);
GOWC_SIZE(CveSampleAndHold, 0x24);

void cve_sample_and_hold_dtor(CveSampleAndHold* self);
void cve_sample_and_hold_destroy(CveSampleAndHold* self);
void cve_sample_and_hold_load(CveSampleAndHold* self, EvalLoadCtx* ctx, u32 arg);
u32 cve_sample_and_hold_serialize(CveSampleAndHold* self, EvalBinWriter* w, void* helper);

// @gow1 004d8d78 @gow2 00513a38
const EvalVt g_cve_sample_and_hold_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_sample_and_hold_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_sample_and_hold_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_sample_and_hold_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_887537e1),
        reinterpret_cast<EvalSlot>(cve_sample_and_hold_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_vector),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_vec_stamp_write),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_vec_sample_hold),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CVESampleAndHold_vector.\n";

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

// @gow1 002b9ec4 @gow2 001da714 @gow1 002bac08 @gow2 001db458
void cve_sample_and_hold_dtor(CveSampleAndHold* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_sample_and_hold_vt);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 0029605c @gow2 001b68ac
void cve_sample_and_hold_destroy(CveSampleAndHold* self) {
    cve_sample_and_hold_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b2388 @gow2 001d2bd8
void cve_sample_and_hold_load(CveSampleAndHold* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0xf6a773f5) {
            bind_vector_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xbff8a239) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0x19e91dd3) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029de80 @gow2 001be6d0
u32 cve_sample_and_hold_serialize(CveSampleAndHold* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x24, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->c.px.get()) {
        eval_write_be_u32(img + 0x14, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
