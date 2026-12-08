// SuperMedo God of War Collection PC - decompiled GOW1: CVEMathOperator_vector (vt 0x4d8868).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CveMathOperator {
    bep<const void> vt;              // +0x00
    be<u32> op;                      // +0x04  property 0x2ed0c5d7 → enum 0..5
    SharedPtr<VectorEval> lhs;       // +0x08  property 0xd3d99e8b
    SharedPtr<VectorEval> rhs;       // +0x10  property 0x4ad0cf31
};
GOWC_OFFSET(CveMathOperator, op, 0x04);
GOWC_OFFSET(CveMathOperator, lhs, 0x08);
GOWC_OFFSET(CveMathOperator, rhs, 0x10);
GOWC_SIZE(CveMathOperator, 0x18);

void cve_math_operator_load(CveMathOperator* self, EvalLoadCtx* ctx, u32 arg);
void cve_math_operator_dtor(CveMathOperator* self);
void cve_math_operator_destroy(CveMathOperator* self);
u32 cve_math_operator_serialize(CveMathOperator* self, EvalBinWriter* w, void* helper);

// @gow1 004d8868 @gow2 00513528
const EvalVt g_cve_math_operator_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cve_math_operator_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cve_math_operator_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cve_math_operator_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_0c_8_10),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_268b891a),
        reinterpret_cast<EvalSlot>(cve_math_operator_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_vector),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_two_1c_8_10),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_vec_binop),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CVEMathOperator_vector.\n";

static void bind_vector_child(SharedPtr<VectorEval>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = static_cast<VectorEval*>(factory_create_child(ctx, 0x10, u32(child_hash), size, arg));
    bind_shared_child(slot, child, &g_eval_shared_vector_vt);
}

static void load_op(CveMathOperator* self, core::Reader* r) {
    be<u32> name;
    core::reader_read(r, &name, 4);
    switch (u32(name)) {
    case 0x7bb843f2: self->op = 0; break;
    case 0xce564c19: self->op = 1; break;
    case 0xfeb877db: self->op = 2; break;
    case 0x7eed5862: self->op = 3; break;
    case 0x1bd4129c: self->op = 4; break;
    case 0x27d92dc5: self->op = 5; break;
    default: break;
    }
}

// @gow1 002890e4 @gow2 001a9934
void cve_math_operator_load(CveMathOperator* self, EvalLoadCtx* ctx, u32 arg) {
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
            bind_vector_child(self->rhs, ctx, u16(size), arg);
        } else if (u32(key) == 0xd3d99e8b) {
            bind_vector_child(self->lhs, ctx, u16(size), arg);
        } else if (u32(key) == 0x2ed0c5d7) {
            load_op(self, r);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0028cde8 @gow2 001ad638 @gow1 0028cf94 @gow2 001ad7e4
void cve_math_operator_dtor(CveMathOperator* self) {
    self->vt = reinterpret_cast<const void*>(&g_cve_math_operator_vt);
    release_eval(self->rhs);
    release_eval(self->lhs);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028cc30 @gow2 001ad480
void cve_math_operator_destroy(CveMathOperator* self) {
    cve_math_operator_dtor(self);
    mem::free_checked(self);
}

// @gow1 00298518 @gow2 001b8d68
u32 cve_math_operator_serialize(CveMathOperator* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x18, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->lhs.px.get()) {
        eval_write_be_u32(img + 8, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->rhs.px.get()) {
        eval_write_be_u32(img + 0x10, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx

