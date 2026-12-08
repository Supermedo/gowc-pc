// SuperMedo God of War Collection PC - decompiled GOW1: CUDEBranch2_userData (vt 0x4d8790).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/eval_run.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/game/std_string.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CudeBranch2 {
    bep<const void> vt;         // +0x00
    game::StdString name;       // +0x04  property 0x387380ba
    SharedPtr<EvalBase> a;      // +0x20  property 0x6c062cb8
    SharedPtr<EvalBase> b;      // +0x28  property 0xf50f7d02
};
GOWC_OFFSET(CudeBranch2, name, 0x04);
GOWC_OFFSET(CudeBranch2, a, 0x20);
GOWC_OFFSET(CudeBranch2, b, 0x28);
GOWC_SIZE(CudeBranch2, 0x30);

void cude_branch2_ctor(CudeBranch2* self);
void cude_branch2_dtor(CudeBranch2* self);
void cude_branch2_destroy(CudeBranch2* self);
void cude_branch2_load(CudeBranch2* self, EvalLoadCtx* ctx, u32 arg);
u32 cude_branch2_serialize(CudeBranch2* self, EvalBinWriter* w, void* helper);

// @gow1 004d8790 @gow2 00513450
const EvalVt g_cude_branch2_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cude_branch2_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cude_branch2_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cude_branch2_load),
        reinterpret_cast<EvalSlot>(cude_branch2_slot0c),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_b4d0a522),
        reinterpret_cast<EvalSlot>(cude_branch2_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_ude),
        reinterpret_cast<EvalSlot>(cude_branch2_stamp),
        reinterpret_cast<EvalSlot>(cude_branch2_eval),
    },
    reinterpret_cast<EvalSlot>(::gowc::sound::param_const_seven),
    reinterpret_cast<EvalSlot>(cude_branch2_children),
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CUDEBranch2_userData.\n";

static void reader_assign_string(game::StdString* dst, core::Reader* r) {
    u32 length = 0;
    u32 shift = 0;
    for (;;) {
        u8 b = 0;
        core::reader_read(r, &b, 1);
        length |= u32(b & 0x7f) << (shift & 31);
        shift += 7;
        if (!(b & 0x80)) break;
    }
    game::StdString tmp;
    game::construct(&tmp, "");
    if (length != 0) {
        game::grow(&tmp, length, false);
        core::reader_read(r, tmp.myptr(), length);
        game::eos(&tmp, length);
    }
    game::assign(dst, &tmp);
    game::destruct(&tmp);
}

static void bind_bool_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 0x20, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_bool_vt);
}

// @gow1 002a4820 @gow2 001c5070
void cude_branch2_ctor(CudeBranch2* self) {
    self->vt = reinterpret_cast<const void*>(&g_cude_branch2_vt);
    game::construct(&self->name, "Branch2");
    self->a.px = nullptr;
    self->a.pn = nullptr;
    self->b.px = nullptr;
    self->b.pn = nullptr;
}

// @gow1 002a31d4 @gow2 001c3a24
CudeBranch2* cude_branch2_create(void* reader, u32 key, void* factories) {
    auto* self = static_cast<CudeBranch2*>(mem::alloc(0x30));
    self->vt = reinterpret_cast<const void*>(&g_cude_branch2_vt);
    game::construct(&self->name, "_Branch2");
    self->a.px = nullptr;
    self->a.pn = nullptr;
    self->b.px = nullptr;
    self->b.pn = nullptr;
    EvalLoadCtx ctx;
    ctx.reader = reader;
    ctx.factories = factories;
    ctx.flags = 0;
    cude_branch2_load(self, &ctx, key);
    return self;
}

// @gow1 00287e28 @gow2 001a8678 @gow1 00288040 @gow2 001a8890
void cude_branch2_dtor(CudeBranch2* self) {
    self->vt = reinterpret_cast<const void*>(&g_cude_branch2_vt);
    release_eval(self->b);
    release_eval(self->a);
    game::destruct(&self->name);
    self->vt = &g_eval_base_vt;
}

// @gow1 00296938 @gow2 001b7188 @gow1 002aa880 @gow2 001cb0d0
void cude_branch2_destroy(CudeBranch2* self) {
    cude_branch2_dtor(self);
    mem::free_checked(self);
}

// @gow1 002a4b00 @gow2 001c5350
void cude_branch2_load(CudeBranch2* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0x6c062cb8) {
            bind_bool_child(self->a, ctx, u16(size), arg);
        } else if (u32(key) == 0xf50f7d02) {
            bind_bool_child(self->b, ctx, u16(size), arg);
        } else if (u32(key) == 0x387380ba) {
            reader_assign_string(&self->name, r);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 002979a0 @gow2 001b81f0
u32 cude_branch2_serialize(CudeBranch2* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x30, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->a.px.get()) {
        eval_write_be_u32(img + 0x20, eval_serialize_child_tag(child, w, helper));
    }
    if (EvalBase* child = self->b.px.get()) {
        eval_write_be_u32(img + 0x28, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}

}  // namespace gowc::fx
