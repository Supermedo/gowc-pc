// SuperMedo God of War Collection PC - decompiled GOW1: CFEAccumulate_float (vt 0x4d8838).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CfeAccumulate {
    bep<const void> vt;              // +0x00
    SharedPtr<FloatEval> input;      // +0x04  property 0x19e91dd3
    be<f32> scale;                   // +0x0c  property 0x2d870a80
    be<f32> mid;                     // +0x10  property 0x0c087fe3
    be<f32> bias;                    // +0x14  property 0x5ea6cfe6
    u8 _18[8];                       // serialized as 0x20-byte image
};
GOWC_OFFSET(CfeAccumulate, input, 0x04);
GOWC_OFFSET(CfeAccumulate, bias, 0x14);
GOWC_SIZE(CfeAccumulate, 0x20);

void cfe_accumulate_dtor(CfeAccumulate* self);
void cfe_accumulate_destroy(CfeAccumulate* self);
void cfe_accumulate_load(CfeAccumulate* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_accumulate_serialize(CfeAccumulate* self, EvalBinWriter* w, void* helper);

// @gow1 004d8838 @gow2 005134f8
const EvalVt g_cfe_accumulate_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_accumulate_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_accumulate_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_accumulate_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_d2096b0d),
        reinterpret_cast<EvalSlot>(cfe_accumulate_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_reset_stamp),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_accumulate_evaluate),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CFEAccumulate_float.\n";

// @gow1 002b916c @gow2 001d99bc @gow1 002b9260 @gow2 001d9ab0
void cfe_accumulate_dtor(CfeAccumulate* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_accumulate_vt);
    release_eval(self->input);
    self->vt = &g_eval_base_vt;
}

// @gow1 002b9cbc @gow2 001da50c
void cfe_accumulate_destroy(CfeAccumulate* self) {
    cfe_accumulate_dtor(self);
    mem::free_checked(self);
}

// @gow1 002ad02c @gow2 001cd87c
void cfe_accumulate_load(CfeAccumulate* self, EvalLoadCtx* ctx, u32 arg) {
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
                auto* child = static_cast<FloatEval*>(
                    factory_create_child(ctx, 8, u32(child_hash), u16(size), arg));
                bind_shared_child(self->input, child, &g_eval_shared_float_vt);
            }
        } else if (u32(key) == 0x2d870a80) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->scale = v;
        } else if (u32(key) == 0x0c087fe3) {
            be<f32> v;
            core::reader_read(r, &v, 4);
            self->mid = v;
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

// @gow1 00298298 @gow2 001b8ae8
u32 cfe_accumulate_serialize(CfeAccumulate* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x20, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->input.px.get()) {
        eval_write_be_u32(img + 4, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
