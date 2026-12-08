// SuperMedo God of War Collection PC - decompiled GOW1: CMPVEVelocityDamp_modifierPV (vt 0x4d8a18).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CmpveVelocityDamp {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x30115bb3 float
    SharedPtr<EvalBase> b;           // +0x0c  0x2fa856c4 float
    u8 flag0;                        // +0x14  0x1682fa23
    u8 flag1;                        // +0x15  0xda8f812c
    u8 _16[2];
    SharedPtr<EvalBase> c;           // +0x18  0xed84fb1e float
    SharedPtr<EvalBase> d;           // +0x20  0x21898011 float
};
GOWC_OFFSET(CmpveVelocityDamp, a, 0x04);
GOWC_OFFSET(CmpveVelocityDamp, d, 0x20);
GOWC_SIZE(CmpveVelocityDamp, 0x28);

void cmpve_velocity_damp_dtor(CmpveVelocityDamp* self);
void cmpve_velocity_damp_destroy(CmpveVelocityDamp* self);
void cmpve_velocity_damp_load(CmpveVelocityDamp* self, EvalLoadCtx* ctx, u32 arg);
u32 cmpve_velocity_damp_serialize(CmpveVelocityDamp* self, EvalBinWriter* w, void* helper);

// @gow1 004d8a18 @gow2 005136d8
const EvalVt g_cmpve_velocity_damp_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_velocity_damp_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_velocity_damp_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cmpve_velocity_damp_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_4_c_18_20),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_44fb1d59),
        reinterpret_cast<EvalSlot>(cmpve_velocity_damp_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_pve_motion),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_4_c_18_20),
        reinterpret_cast<EvalSlot>(cmpve_velocity_damp_apply),
    },
    reinterpret_cast<EvalSlot>(eval_base_ret0),
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CMPVEVelocityDamp_modifierPV.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 0028f8f0 @gow2 001b0140 @gow1 0028e6cc @gow2 001aef1c
void cmpve_velocity_damp_dtor(CmpveVelocityDamp* self) {
    self->vt = reinterpret_cast<const void*>(&g_cmpve_velocity_damp_vt);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 0028bfa8 @gow2 001ac7f8
void cmpve_velocity_damp_destroy(CmpveVelocityDamp* self) {
    cmpve_velocity_damp_dtor(self);
    mem::free_checked(self);
}

// @gow1 002adfc8 @gow2 001ce818
void cmpve_velocity_damp_load(CmpveVelocityDamp* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x30115bb3) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x2fa856c4) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xed84fb1e) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else if (u32(key) == 0x21898011) {
            bind_float_child(self->d, ctx, u16(size), arg);
        } else if (u32(key) == 0x1682fa23) {
            u8 b = 0;
            core::reader_read(r, &b, 1);
            self->flag0 = b != 0 ? 1 : 0;
        } else if (u32(key) == 0xda8f812c) {
            u8 b = 0;
            core::reader_read(r, &b, 1);
            self->flag1 = b != 0 ? 1 : 0;
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029a5f8 @gow2 001bae48
u32 cmpve_velocity_damp_serialize(CmpveVelocityDamp* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x28, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 4, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0xc, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->c.px.get()) {
        eval_write_be_u32(img + 0x18, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->d.px.get()) {
        eval_write_be_u32(img + 0x20, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
