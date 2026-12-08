// SuperMedo God of War Collection PC - decompiled GOW1: CMPVESwirl_modifierPV (vt 0x4d8aa8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CmpveSwirl {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x102a2ef0 vector
    SharedPtr<EvalBase> b;           // +0x0c  0x2fcf838e float
    SharedPtr<EvalBase> c;           // +0x14  0xcd770255 float
    be<u32> mode;                    // +0x1c  0x2b8063ce enum
    u8 flag0;                        // +0x20  0xe61b2a03
    u8 flag1;                        // +0x21  0x4194b252
    u8 _22[2];
    SharedPtr<EvalBase> d;           // +0x24  0xc0d49ccb float
};
GOWC_OFFSET(CmpveSwirl, a, 0x04);
GOWC_OFFSET(CmpveSwirl, d, 0x24);
GOWC_SIZE(CmpveSwirl, 0x2c);

void cmpve_swirl_dtor(CmpveSwirl* self);
void cmpve_swirl_destroy(CmpveSwirl* self);
void cmpve_swirl_load(CmpveSwirl* self, EvalLoadCtx* ctx, u32 arg);
u32 cmpve_swirl_serialize(CmpveSwirl* self, EvalBinWriter* w, void* helper);

// @gow1 004d8aa8 @gow2 00513768
const EvalVt g_cmpve_swirl_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_swirl_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_swirl_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cmpve_swirl_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_4_c_14_24),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_6ab7de9b),
        reinterpret_cast<EvalSlot>(cmpve_swirl_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_pve_motion),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_4_c_14_24),
        reinterpret_cast<EvalSlot>(cmpve_swirl_apply),
    },
    reinterpret_cast<EvalSlot>(eval_base_ret0),
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CMPVESwirl_modifierPV.\n";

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

static void load_mode(CmpveSwirl* self, core::Reader* r) {
    be<u32> name;
    core::reader_read(r, &name, 4);
    switch (u32(name)) {
    case 0x3abcf368: self->mode = 0; break;
    case 0x37d38be8: self->mode = 1; break;
    case 0x08115bf2: self->mode = 2; break;
    default: break;
    }
}

// @gow1 0028af34 @gow2 001ab784 @gow1 0028bca4 @gow2 001ac4f4
void cmpve_swirl_dtor(CmpveSwirl* self) {
    self->vt = reinterpret_cast<const void*>(&g_cmpve_swirl_vt);
    release_eval(self->d);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 00295a3c @gow2 001b628c
void cmpve_swirl_destroy(CmpveSwirl* self) {
    cmpve_swirl_dtor(self);
    mem::free_checked(self);
}

// @gow1 002aef84 @gow2 001cf7d4
void cmpve_swirl_load(CmpveSwirl* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x102a2ef0) {
            bind_vector_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x2fcf838e) {
            bind_float_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xcd770255) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else if (u32(key) == 0xc0d49ccb) {
            bind_float_child(self->d, ctx, u16(size), arg);
        } else if (u32(key) == 0x2b8063ce) {
            load_mode(self, r);
        } else if (u32(key) == 0xe61b2a03) {
            u8 b = 0;
            core::reader_read(r, &b, 1);
            self->flag0 = b != 0 ? 1 : 0;
        } else if (u32(key) == 0x4194b252) {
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

// @gow1 0029b0a8 @gow2 001bb8f8
u32 cmpve_swirl_serialize(CmpveSwirl* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x2c, w, helper);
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
    if (EvalBase* child = self->d.px.get()) {
        eval_write_be_u32(img + 0x24, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
