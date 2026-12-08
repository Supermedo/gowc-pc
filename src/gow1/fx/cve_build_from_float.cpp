// SuperMedo God of War Collection PC - decompiled GOW1: CVEBuildFromFloat_vector (vt 0x4d8d48).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CveBuildFromFloat {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> child;       // +0x04  0x19e91dd3 float
};
GOWC_OFFSET(CveBuildFromFloat, child, 0x04);
GOWC_SIZE(CveBuildFromFloat, 0x0c);

void cve_build_from_float_dtor(CveBuildFromFloat* self);
void cve_build_from_float_destroy(CveBuildFromFloat* self);
void cve_build_from_float_load(CveBuildFromFloat* self, EvalLoadCtx* ctx, u32 arg);
u32 cve_build_from_float_serialize(CveBuildFromFloat* self, EvalBinWriter* w, void* helper);

// @gow1 004d8d48 @gow2 00513a08
const EvalVt g_cve_build_from_float_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_build_from_float_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_build_from_float_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_build_from_float_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_29582bf),
        reinterpret_cast<EvalSlot>(cve_build_from_float_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_vector),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_float_to_vec),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CVEBuildFromFloat_vector.\n";

// @gow1 0028d240 @gow2 001ada90 @gow1 0028d334 @gow2 001adb84
void cve_build_from_float_dtor(CveBuildFromFloat* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_build_from_float_vt);
    release_eval(self->child);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028d140 @gow2 001ad990
void cve_build_from_float_destroy(CveBuildFromFloat* self) {
    cve_build_from_float_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b20d4 @gow2 001d2924
void cve_build_from_float_load(CveBuildFromFloat* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x19e91dd3) {
            if (u32(ctx->flags) & 1) {
            } else {
                be<u32> child_hash;
                core::reader_read(r, &child_hash, 4);
                auto* child = factory_create_child(ctx, 8, u32(child_hash), u16(size), arg);
                bind_shared_child(self->child, child, &g_eval_shared_float_vt);
            }
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029dca4 @gow2 001be4f4
u32 cve_build_from_float_serialize(CveBuildFromFloat* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0xc, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->child.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
