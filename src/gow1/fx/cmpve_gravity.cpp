// SuperMedo God of War Collection PC - decompiled GOW1: CMPVEGravity_modifierPV (vt 0x4d8ad8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CmpveGravity {
    bep<const void> vt;              // +0x00
    SharedPtr<VectorEval> force;     // +0x04  property 0x95a01c3b
};
GOWC_OFFSET(CmpveGravity, force, 0x04);
GOWC_SIZE(CmpveGravity, 0x0c);

void cmpve_gravity_dtor(CmpveGravity* self);
void cmpve_gravity_destroy(CmpveGravity* self);
u32 cmpve_gravity_serialize(CmpveGravity* self, EvalBinWriter* w, void* helper);
void cmpve_gravity_load(CmpveGravity* self, EvalLoadCtx* ctx, u32 arg);

// @gow1 004d8ad8 @gow2 00513798
const EvalVt g_cmpve_gravity_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_gravity_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_gravity_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cmpve_gravity_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_f121806a),
        reinterpret_cast<EvalSlot>(cmpve_gravity_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_pve_motion),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_vec_scale_add),
    },
    reinterpret_cast<EvalSlot>(eval_base_ret0),
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CMPVEGravity_modifierPV.\n";

static void bind_vector_child(SharedPtr<VectorEval>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = static_cast<VectorEval*>(factory_create_child(ctx, 0x10, u32(child_hash), size, arg));
    bind_shared_child(slot, child, &g_eval_shared_vector_vt);
}

// @gow1 00287630 @gow2 001a7e80 @gow1 002878d0 @gow2 001a8120
void cmpve_gravity_dtor(CmpveGravity* self) {
    self->vt = reinterpret_cast<const void*>(&g_cmpve_gravity_vt);
    release_eval(self->force);
    self->vt = &g_eval_base_vt;
}

// @gow1 00287b70 @gow2 001a83c0
void cmpve_gravity_destroy(CmpveGravity* self) {
    cmpve_gravity_dtor(self);
    mem::free_checked(self);
}

// @gow1 002898b0 @gow2 001aa100
void cmpve_gravity_load(CmpveGravity* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x95a01c3b) {
            bind_vector_child(self->force, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029b4d8 @gow2 001bbd28
u32 cmpve_gravity_serialize(CmpveGravity* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0xc, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->force.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
