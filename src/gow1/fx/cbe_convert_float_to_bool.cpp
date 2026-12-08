// SuperMedo God of War Collection PC - decompiled GOW1: CBEConvertFloatToBool_bool (vt 0x4d8ef8).
#include "gow1/fx/eval.h"
#include "gow1/assets/asset_path.h"
#include "gow1/fx/sound_params.h"
#include "gow1/fx/fx_vtables.h"

#include "gow1/core/reader.h"
#include "gow1/mem/heap.h"

namespace gowc::fx {


struct CbeConvertFloatToBool {
    bep<const void> vt;              // +0x00
    SharedPtr<EvalBase> input;       // +0x04  0x19e91dd3 float
};
GOWC_OFFSET(CbeConvertFloatToBool, input, 0x04);
GOWC_SIZE(CbeConvertFloatToBool, 0x0c);

void cbe_convert_float_to_bool_dtor(CbeConvertFloatToBool* self);
void cbe_convert_float_to_bool_destroy(CbeConvertFloatToBool* self);
void cbe_convert_float_to_bool_load(CbeConvertFloatToBool* self, EvalLoadCtx* ctx, u32 arg);
u32 cbe_convert_float_to_bool_serialize(CbeConvertFloatToBool* self, EvalBinWriter* w, void* helper);

// @gow1 004d8ef8 @gow2 00513bb8
const EvalVt g_cbe_convert_float_to_bool_vt = {
    {
        reinterpret_cast<void (*)(EvalBase*)>(cbe_convert_float_to_bool_dtor),
        reinterpret_cast<void (*)(EvalBase*)>(cbe_convert_float_to_bool_destroy),
        reinterpret_cast<void (*)(EvalBase*, EvalLoadCtx*, u32)>(cbe_convert_float_to_bool_load),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_0c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_hash_63ebd56a),
        reinterpret_cast<EvalSlot>(cbe_convert_float_to_bool_serialize),
        reinterpret_cast<EvalSlot>(gowc::fx::eval_range_bool),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_call_1c_at04),
        reinterpret_cast<EvalSlot>(::gowc::sound::param_thresh_half),
    },
    nullptr,
    nullptr,
    nullptr,
};

static const char kUnknown[] =
    "Unknown property 0x%08x in evaluator loader CBEConvertFloatToBool_bool.\n";

static void bind_float_child(SharedPtr<EvalBase>& slot, EvalLoadCtx* ctx, u16 size, u32 arg) {
    if (u32(ctx->flags) & 1) {
        return;
    }
    be<u32> child_hash;
    core::reader_read(static_cast<core::Reader*>(ctx->reader.get()), &child_hash, 4);
    auto* child = factory_create_child(ctx, 8, u32(child_hash), size, arg);
    bind_shared_child(slot, child, &g_eval_shared_float_vt);
}

// @gow1 002871d8 @gow2 001a7a28 @gow1 0028b6e8 @gow2 001abf38
void cbe_convert_float_to_bool_dtor(CbeConvertFloatToBool* self) {
    self->vt = reinterpret_cast<const void*>(&g_cbe_convert_float_to_bool_vt);
    release_eval(self->input);
    self->vt = &g_eval_base_vt;
}

// @gow1 00294ed8 @gow2 001b5728
void cbe_convert_float_to_bool_destroy(CbeConvertFloatToBool* self) {
    cbe_convert_float_to_bool_dtor(self);
    mem::free_checked(self);
}

// @gow1 002b3f68 @gow2 001d47b8
void cbe_convert_float_to_bool_load(CbeConvertFloatToBool* self, EvalLoadCtx* ctx, u32 arg) {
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
            bind_float_child(self->input, ctx, u16(size), arg);
        } else {
            assets::debug_log(kUnknown, u32(key));
            core::reader_read(r, nullptr, u16(size));
        }
        ++i;
    } while (u16(count) != i);
}

// @gow1 0029f474 @gow2 001bfcc4
u32 cbe_convert_float_to_bool_serialize(CbeConvertFloatToBool* self, EvalBinWriter* w, void* helper) {
    u32 start = eval_serialize_header(self, 0xc, w, helper);
    u8* img = w->buf.get() + start;
    if (EvalBase* child = self->input.px.get()) {
        eval_write_be_u32(img + 0x4, eval_serialize_child_tag(child, w, helper));
    }
    return start + u32(w->base);
}
}  // namespace gowc::fx
