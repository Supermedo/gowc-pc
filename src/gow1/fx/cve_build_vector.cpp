// SuperMedo God of War Collection PC - decompiled GOW1: CVEBuildVector (vt 0x4d8e98).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CveBuildVector {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0xb7b2364b float
    SharedPtr<EvalBase> b;           // +0x0c  0xc0b506dd float
    SharedPtr<EvalBase> c;           // +0x14  0x59bc5767 float
};
GOWC_OFFSET(CveBuildVector, a, 0x04);
GOWC_OFFSET(CveBuildVector, c, 0x14);
GOWC_SIZE(CveBuildVector, 0x1c);

void cve_build_vector_dtor(CveBuildVector* self);
void cve_build_vector_destroy(CveBuildVector* self);
void cve_build_vector_load(CveBuildVector* self, EvalLoadCtx* ctx, u32 arg);
u32 cve_build_vector_serialize(CveBuildVector* self, EvalBinWriter* w, void* helper);

// @gow1 004d8e98 @gow2 00513b58
const EvalVt g_cve_build_vector_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_build_vector_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_build_vector_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_build_vector_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_50be592d),
        reinterpret_cast<EvalSlot>(cve_build_vector_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_vector),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_three_1c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_build_vec3),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CVEBuildVector.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 0028e9d0 @gow2 001af220 @gow1 0028dd70 @gow2 001ae5c0
void cve_build_vector_dtor(CveBuildVector* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_build_vector_vt);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028fbf4 @gow2 001b0444
void cve_build_vector_destroy(CveBuildVector* self) {
    cve_build_vector_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b3b10 @gow2 001d4360
void cve_build_vector_load(CveBuildVector* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0xb7b2364b) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xc0b506dd) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0x59bc5767) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029efc8 @gow2 001bf818
u32 cve_build_vector_serialize(CveBuildVector* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x1c, w, helper);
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
