// SuperMedo God of War Collection PC - decompiled GOW1: CCEKeepInitial_color (vt 0x4d8bc8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CceKeepInitial {
    bep<const void> vt;           // +0x00
    SharedPtr<ColorEval> child;   // +0x04  property 0xdcb67730
    u8 _0c[4];                   // serialized as 0x10-byte image
};
GOWC_OFFSET(CceKeepInitial, child, 0x04);
GOWC_SIZE(CceKeepInitial, 0x10);

void cce_keep_initial_load(CceKeepInitial* self, EvalLoadCtx* ctx, u32 arg);
void cce_keep_initial_dtor(CceKeepInitial* self);
void cce_keep_initial_destroy(CceKeepInitial* self);
u32 cce_keep_initial_serialize(CceKeepInitial* self, EvalBinWriter* w, void* helper);

// @gow1 004d8bc8 @gow2 00513888
const EvalVt g_cce_keep_initial_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cce_keep_initial_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cce_keep_initial_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cce_keep_initial_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_2b968578),
        reinterpret_cast<EvalSlot>(cce_keep_initial_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_color),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_color_eval_write),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_memcpy16),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] = "Unknown property 0x%08x in evaluator loader CCEKeepInitial_color.\n";

static void bind_color_child(SharedPtr<ColorEval>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = static_cast<ColorEval*>(factory_create_child(ctx, 0x14, u32(child_hash), size, arg));
    bind_shared_child(slot, child, &g_eval_shared_color_vt);
}

// @gow1 00289b60 @gow2 001aa3b0
void cce_keep_initial_load(CceKeepInitial* self, EvalLoadCtx* ctx, u32 arg) {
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
        if (u32(key) == 0xdcb67730) {
            bind_color_child(self->child, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 002912e4 @gow2 001b1b34 @gow1 002913d8 @gow2 001b1c28
void cce_keep_initial_dtor(CceKeepInitial* self) {
    self->vt = reinterpret_cast<const void*>(&g_cce_keep_initial_vt);
    release_eval(self->child);
    self->vt = &g_eval_base_vt;
}

// @gow1 002911e4 @gow2 001b1a34
void cce_keep_initial_destroy(CceKeepInitial* self) {
    cce_keep_initial_dtor(self);
    mem::free_checked(self);
}

// @gow1 0029c860 @gow2 001bd0b0
u32 cce_keep_initial_serialize(CceKeepInitial* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0x10, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->child.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
