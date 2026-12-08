// SuperMedo God of War Collection PC - decompiled GOW1: CMPVEAttractor_modifierPV (vt 0x4d8a48).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CmpveAttractor {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> a;           // +0x04  0x2fcf838e float
    SharedPtr<EvalBase> b;           // +0x0c  0x73523e97 vector
    be<u32> mode;                    // +0x14  0x2b8063ce enum
    SharedPtr<EvalBase> c;           // +0x18  0xc0d49ccb float
};
GOWC_OFFSET(CmpveAttractor, a, 0x04);
GOWC_OFFSET(CmpveAttractor, c, 0x18);
GOWC_SIZE(CmpveAttractor, 0x20);

void cmpve_attractor_dtor(CmpveAttractor* self);
void cmpve_attractor_destroy(CmpveAttractor* self);
void cmpve_attractor_load(CmpveAttractor* self, EvalLoadCtx* ctx, u32 arg);
u32 cmpve_attractor_serialize(CmpveAttractor* self, EvalBinWriter* w, void* helper);

// @gow1 004d8a48 @gow2 00513708
const EvalVt g_cmpve_attractor_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_attractor_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cmpve_attractor_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cmpve_attractor_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_4_c_18),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_45440ae0),
        reinterpret_cast<EvalSlot>(cmpve_attractor_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_pve_motion),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_4_c_18),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_attract_force_add),
    },
    reinterpret_cast<EvalSlot>(eval_base_ret0),
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CMPVEAttractor_modifierPV.\n";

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

static void load_mode(CmpveAttractor* self, core::Reader* r) {
    be<u32> name;
    core::reader_read(r, &name, 4);
    switch (u32(name)) {
    case 0xc543f368: self->mode = 0; break;
    case 0x37d38be8: self->mode = 1; break;
    case 0x08115bf2: self->mode = 2; break;
    case 0x20915f7b: self->mode = 3; break;
    case 0x1f538f61: self->mode = 4; break;
    default: break;
    }
}

// @gow1 0028b490 @gow2 001abce0 @gow1 0028e018 @gow2 001ae868
void cmpve_attractor_dtor(CmpveAttractor* self) {
    self->vt = reinterpret_cast<const void*>(&g_cmpve_attractor_vt);
    release_eval(self->c);
    release_eval(self->b);
    release_eval(self->a);
    self->vt = &g_eval_base_vt;
}

// @gow1 00294c74 @gow2 001b54c4
void cmpve_attractor_destroy(CmpveAttractor* self) {
    cmpve_attractor_dtor(self);
    mem::free_checked(self);
}

// @gow1 002ae614 @gow2 001cee64
void cmpve_attractor_load(CmpveAttractor* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x2fcf838e) {
            bind_float_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0x73523e97) {
            bind_vector_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0xc0d49ccb) {
            bind_float_child(self->c, ctx, u16(size), arg);
        } else if (u32(key) == 0x2b8063ce) {
            load_mode(self, r);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029aa08 @gow2 001bb258
u32 cmpve_attractor_serialize(CmpveAttractor* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x20, w, helper);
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
    return start + u32(w->base);
}

}  // namespace gowc::fx
