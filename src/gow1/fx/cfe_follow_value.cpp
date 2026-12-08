// SuperMedo God of War Collection PC - decompiled GOW1: CFEFollowValue_float (vt 0x4d88f8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CfeFollowValue {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  property 0x19e91dd3
    SharedPtr<EvalBase> b;           // +0x0c  property 0xcee7d1f2
    u8 _14[8];                       // serialized as 0x1c-byte image
};
GOWC_OFFSET(CfeFollowValue, a, 0x04);
GOWC_OFFSET(CfeFollowValue, b, 0x0c);
GOWC_SIZE(CfeFollowValue, 0x1c);

void cfe_follow_value_dtor(CfeFollowValue* self);
void cfe_follow_value_destroy(CfeFollowValue* self);
void cfe_follow_value_load(CfeFollowValue* self, EvalLoadCtx* ctx, u32 arg);
u32 cfe_follow_value_serialize(CfeFollowValue* self, EvalBinWriter* w, void* helper);

// @gow1 004d88f8 @gow2 005135b8
const EvalVt g_cfe_follow_value_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cfe_follow_value_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cfe_follow_value_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cfe_follow_value_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_879cb96a),
        reinterpret_cast<EvalSlot>(cfe_follow_value_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_float),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_eval_stamp),
        reinterpret_cast<EvalSlot>(cfe_follow_value_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CFEFollowValue_float.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 002a5ac8 @gow2 001c6318 @gow1 002a5c74 @gow2 001c64c4
void cfe_follow_value_dtor(CfeFollowValue* self) {
    self->vt = reinterpret_cast<const void*>(&g_cfe_follow_value_vt);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 002bc21c @gow2 001dca6c
void cfe_follow_value_destroy(CfeFollowValue* self) {
    cfe_follow_value_dtor(self);
    mem::free_checked(self);
}

// @gow1 002aab60 @gow2 001cb3b0
void cfe_follow_value_load(CfeFollowValue* self, EvalLoadCtx* ctx, u32 arg) {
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
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xcee7d1f2) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00298dd8 @gow2 001b9628
u32 cfe_follow_value_serialize(CfeFollowValue* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x1c, w, helper);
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
