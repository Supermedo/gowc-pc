// SuperMedo God of War Collection PC - decompiled GOW1: CCEMathOperator_color (vt 0x4d8c28).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceMathOperator {
    bep<const void> vt;            // +0x00
    be<u32> op;                    // +0x04  property 0x2ed0c5d7 → enum 0..2
    SharedPtr<ColorEval> lhs;      // +0x08  property 0xd3d99e8b
    SharedPtr<ColorEval> rhs;      // +0x10  property 0x4ad0cf31
};
GOWC_OFFSET(CceMathOperator, op, 0x04);
GOWC_OFFSET(CceMathOperator, lhs, 0x08);
GOWC_OFFSET(CceMathOperator, rhs, 0x10);
GOWC_SIZE(CceMathOperator, 0x18);

void cce_math_operator_load(CceMathOperator* self, EvalLoadCtx* ctx, u32 arg);
void cce_math_operator_dtor(CceMathOperator* self);
void cce_math_operator_destroy(CceMathOperator* self);
u32 cce_math_operator_serialize(CceMathOperator* self, EvalBinWriter* w, void* helper);

// @gow1 004d8c28 @gow2 005138e8
const EvalVt g_cce_math_operator_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_math_operator_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_math_operator_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_math_operator_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c_8_10),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_5b02de8c),
        reinterpret_cast<EvalSlot>(cce_math_operator_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c_8_10),
        reinterpret_cast<EvalSlot>(cce_math_operator_eval),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CCEMathOperator_color.\n";

static void bind_color_child(SharedPtr<ColorEval>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = static_cast<ColorEval*>(factory_create_child(ctx, 0x14, u32(child_hash), size, arg));
    bind_shared_child(slot, child, &g_eval_shared_color_vt);
}

static void load_op(CceMathOperator* self, core::Reader* r) {
    be<u32> name;
    core::reader_read(r, &name, 4);
    switch (u32(name)) {
    case 0x7bb843f2: self->op = 0; break;
    case 0xce564c19: self->op = 1; break;
    case 0xfeb877db: self->op = 2; break;
    default: break;
    }
}

// @gow1 00289e10 @gow2 001aa660
void cce_math_operator_load(CceMathOperator* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x4ad0cf31) {
            bind_color_child(self->rhs, ctx, u16(size), arg);
        } else if (u32(key) == 0xd3d99e8b) {
            bind_color_child(self->lhs, ctx, u16(size), arg);
        } else if (u32(key) == 0x2ed0c5d7) {
            load_op(self, r);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 00291a2c @gow2 001b227c @gow1 00291bd8 @gow2 001b2428
void cce_math_operator_dtor(CceMathOperator* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_math_operator_vt);
    release_eval(self->rhs);
    release_eval(self->lhs);
    self->vt = &g_eval_base_vt;
}

// @gow1 00291874 @gow2 001b20c4
void cce_math_operator_destroy(CceMathOperator* self) {
    cce_math_operator_dtor(self);
    mem::free_checked(self);
}

// @gow1 0029cc84 @gow2 001bd4d4
u32 cce_math_operator_serialize(CceMathOperator* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x18, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->lhs.px.get()) {
        eval_write_be_u32(img + 0x8, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->rhs.px.get()) {
        eval_write_be_u32(img + 0x10, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx

